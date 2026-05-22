#include "ServerDrivenPawn.h"
#include "GameClientPlayerController.h"
#include "UObject/ConstructorHelpers.h"
#include "GameClient/GameClientInstance.h"
#include "GameClient/World/CoordConvert.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameClient/Network/Proto/ProtobufIncludes.h"

DEFINE_LOG_CATEGORY_STATIC(LogPlayerPawn, Log, All);

AServerDrivenPawn::AServerDrivenPawn()
{
    PrimaryActorTick.bCanEverTick = true;

    // USceneComponent as root: actor rotation changes this without touching
    // the mesh's own relative rotation (the -90° yaw correction below).
    USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(SceneRoot);

    MeshComponent = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
    MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    // 90° makes the mannequin face the actor's forward (+X) when actor yaw = 0.
    MeshComponent->SetRelativeRotation(FRotator(0.f, 90.f, 0.f));
    MeshComponent->SetupAttachment(GetRootComponent());

    // UE5.1+ path when Third Person feature pack is added to an existing project
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> MannequinA(
        TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));

    if (MannequinA.Succeeded())
        MeshComponent->SetSkeletalMesh(MannequinA.Object);
    // If this fails: right-click SKM_Manny_Simple in Content Browser > Copy Reference.

    SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
    SpringArm->SetupAttachment(GetRootComponent());
    SpringArm->TargetArmLength         = 600.f;
    SpringArm->bUsePawnControlRotation = true;
    SpringArm->bDoCollisionTest        = true;
    // Pivot at roughly chest height for a ~180 cm mannequin
    SpringArm->SetRelativeLocation(FVector(0.f, 0.f, 120.f));

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
    Camera->bUsePawnControlRotation = false;

    bUseControllerRotationYaw = false;
}

void AServerDrivenPawn::BeginPlay()
{
    Super::BeginPlay();

    // Mesh is assigned in the constructor via ConstructorHelpers::FObjectFinder.
}

void AServerDrivenPawn::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bSessionReady) return;

    AGameClientPlayerController* PC = Cast<AGameClientPlayerController>(GetController());
    if (!PC) return;

    const bool bRMB = PC->IsRMBHeld();

    // Movement direction follows the CAMERA (controller yaw), not the character
    // mesh facing.  This matches WoW-style movement: W always moves toward where
    // the camera is looking, regardless of which way the character is turned.
    const float MoveYaw    = PC->GetControlRotation().Yaw;
    const FVector Forward  = FRotationMatrix(FRotator(0.f, MoveYaw, 0.f)).GetUnitAxis(EAxis::X);
    const FVector Right    = FRotationMatrix(FRotator(0.f, MoveYaw, 0.f)).GetUnitAxis(EAxis::Y);

    FVector DirUE = FVector::ZeroVector;

    // W/S: forward / back (autorun counts as W)
    if (bAutoRun || PC->IsInputKeyDown(EKeys::W)) DirUE += Forward;
    if (PC->IsInputKeyDown(EKeys::S))              DirUE -= Forward;

    // Q/E: always strafe
    if (PC->IsInputKeyDown(EKeys::Q)) DirUE -= Right;
    if (PC->IsInputKeyDown(EKeys::E)) DirUE += Right;

    // A/D: strafe when RMB held; keyboard turn is handled by the controller
    if (bRMB)
    {
        if (PC->IsInputKeyDown(EKeys::A)) DirUE -= Right;
        if (PC->IsInputKeyDown(EKeys::D)) DirUE += Right;
    }

    if (!DirUE.IsNearlyZero())
    {
        DirUE.Normalize();
        DirUE.Z = 0.f;  // server owns vertical
        DesiredPositionUE += DirUE * MoveSpeed * 100.f * DeltaSeconds;
    }

    TimeSinceLastSend += DeltaSeconds;
    if (TimeSinceLastSend >= SendInterval)
    {
        TimeSinceLastSend = 0.f;
        SendMoveIntent();
    }
}

void AServerDrivenPawn::SetFacingYaw(float NewYaw)
{
    CurrentYaw = NewYaw;
    SetActorRotation(FRotator(0.f, CurrentYaw, 0.f));
}

void AServerDrivenPawn::SendMoveIntent()
{
    UGameClientInstance* GCI = Cast<UGameClientInstance>(GetGameInstance());
    if (!GCI || !GCI->GetNetworkManager()) return;

    // Convert UE5 position (cm) to server coords (metres)
    FVector ServerPos = CoordConvert::ToServer(DesiredPositionUE);
    std::string SessionStr(TCHAR_TO_UTF8(*GCI->GetStoredSessionId()));

    game::Envelope Env;
    auto* Intent = Env.mutable_move_intent();
    Intent->set_session_id(SessionStr);
    auto* Pos = Intent->mutable_position();
    Pos->set_x(ServerPos.X);
    Pos->set_y(ServerPos.Y);
    Pos->set_z(ServerPos.Z);
    Intent->set_yaw(CurrentYaw);

    GCI->GetNetworkManager()->Send(Env);
}

void AServerDrivenPawn::ApplyServerPosition(FVector ServerPos, float Yaw)
{
    FVector UEPos = CoordConvert::ToUE(ServerPos);
    DesiredPositionUE = UEPos;
    CurrentYaw = Yaw;

    SetActorLocationAndRotation(
        UEPos,
        FRotator(0.f, Yaw, 0.f),
        false, nullptr, ETeleportType::TeleportPhysics);
}

void AServerDrivenPawn::OnSessionReady(const FString& InEntityId, FVector SpawnPos)
{
    EntityId          = InEntityId;
    DesiredPositionUE = CoordConvert::ToUE(SpawnPos);
    bSessionReady     = true;

    SetActorLocation(DesiredPositionUE, false, nullptr, ETeleportType::TeleportPhysics);

    // Align initial facing to camera direction so character faces away from camera at spawn.
    // Actor yaw = controllerYaw - 90° so that mesh world yaw (actor + 90° relative) = controllerYaw.
    if (AGameClientPlayerController* PC = Cast<AGameClientPlayerController>(GetController()))
    {
        CurrentYaw = PC->GetControlRotation().Yaw;
        SetActorRotation(FRotator(0.f, CurrentYaw - 90.f, 0.f));
    }

    UE_LOG(LogPlayerPawn, Log, TEXT("Pawn ready — entity=%s UE spawn=(%s)"),
        *EntityId, *DesiredPositionUE.ToString());
}
