#include "ServerDrivenPawn.h"
#include "GameClientPlayerController.h"
#include "UObject/ConstructorHelpers.h"
#include "GameClient/GameClientInstance.h"
#include "GameClient/World/CoordConvert.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameClient/Network/Proto/ProtobufIncludes.h"
#include "Animation/AnimInstance.h"  // UAnimInstance for StaticLoadClass
#include "Animation/AnimBlueprint.h" // UAnimBlueprint for GeneratedClass lookup

DEFINE_LOG_CATEGORY_STATIC(LogPlayerPawn, Log, All);

AServerDrivenPawn::AServerDrivenPawn()
{
    PrimaryActorTick.bCanEverTick = true;

    // USceneComponent as root: actor rotation drives facing without touching
    // the mesh's own relative rotation (-90° yaw correction on the mesh below).
    USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(SceneRoot);

    MeshComponent = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
    MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MeshComponent->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));  // SKM_Manny native forward is local +Y; -90° aligns it to actor forward (+X)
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
    UE_LOG(LogPlayerPawn, Log, TEXT("BeginPlay: resolving anim class"));

    // Load the Animation Blueprint asset and pull its generated class.
    // This is more reliable than StaticLoadClass with _C path suffixes.
    // Priority: ABP_Character (custom) → ABP_Manny (built-in fallback).
    if (!AnimBlueprintClass)
    {
        struct FAnimBPPath { const TCHAR* Asset; const TCHAR* Label; };
        static const FAnimBPPath Candidates[] = {
            { TEXT("/Game/Animation/ABP_Character"),                              TEXT("ABP_Character")  },
            { TEXT("/Game/Characters/Mannequins/Animations/ABP_Manny"),           TEXT("ABP_Manny")      },
        };
        for (const FAnimBPPath& C : Candidates)
        {
            if (UAnimBlueprint* ABP = LoadObject<UAnimBlueprint>(nullptr, C.Asset))
            {
                if (UClass* Cls = ABP->GeneratedClass)
                {
                    AnimBlueprintClass = Cls;
                    UE_LOG(LogPlayerPawn, Log, TEXT("Anim class resolved: %s"), C.Label);
                    break;
                }
                UE_LOG(LogPlayerPawn, Warning, TEXT("Asset loaded but GeneratedClass is null: %s"), C.Asset);
            }
            else
            {
                UE_LOG(LogPlayerPawn, Warning, TEXT("Asset not found: %s"), C.Asset);
            }
        }
    }

    if (AnimBlueprintClass)
    {
        MeshComponent->SetAnimInstanceClass(AnimBlueprintClass);
        UE_LOG(LogPlayerPawn, Log, TEXT("SetAnimInstanceClass: %s"), *AnimBlueprintClass->GetName());
    }
    else
    {
        UE_LOG(LogPlayerPawn, Warning, TEXT("No anim class found — mesh will use bind pose"));
    }
}

void AServerDrivenPawn::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bSessionReady) return;

    AGameClientPlayerController* PC = Cast<AGameClientPlayerController>(GetController());
    if (!PC) return;

    const bool bRMB = PC->IsRMBHeld();

    // Movement direction follows the CHARACTER facing (CurrentYaw), matching WoW-style:
    // W moves where the character looks, camera can orbit freely without redirecting movement.
    // When RMB is held, SetFacingYaw keeps CurrentYaw = controllerYaw, so W follows camera then.
    const FVector Forward  = FRotationMatrix(FRotator(0.f, CurrentYaw, 0.f)).GetUnitAxis(EAxis::X);
    const FVector Right    = FRotationMatrix(FRotator(0.f, CurrentYaw, 0.f)).GetUnitAxis(EAxis::Y);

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

    // Smooth speed for the animation instance: target is full walk speed or 0.
    const float TargetSpeed = DirUE.IsNearlyZero() ? 0.f : (MoveSpeed * 100.f);
    CurrentSpeedCmSec = FMath::FInterpTo(CurrentSpeedCmSec, TargetSpeed, DeltaSeconds, 10.f);

    TimeSinceLastSend += DeltaSeconds;
    if (TimeSinceLastSend >= SendInterval)
    {
        TimeSinceLastSend = 0.f;
        SendMoveIntent();
    }

    // Client-side prediction: drive XY from the locally-accumulated position every
    // frame for smooth movement at full FPS.  Z is authoritative from the server
    // (terrain height) and is smoothly interpolated so slope transitions don't pop.
    const float SmoothedZ = FMath::FInterpTo(
        GetActorLocation().Z, DesiredPositionUE.Z, DeltaSeconds, 8.f);
    FVector DisplayPos = DesiredPositionUE;
    DisplayPos.Z = SmoothedZ;
    SetActorLocation(DisplayPos, false, nullptr, ETeleportType::None);
}

void AServerDrivenPawn::SetFacingYaw(float NewYaw)
{
    CurrentYaw = NewYaw;
    SetActorRotation(FRotator(0.f, NewYaw, 0.f));
}

FVector AServerDrivenPawn::GetVelocity() const
{
    // ABP_Manny (and any velocity-driven anim blueprint) reads this to determine
    // blend space position.  We synthesise a velocity vector in the current movement
    // direction at the smoothed speed so idle→walk→run blending works correctly
    // without a CharacterMovementComponent.
    if (FMath::IsNearlyZero(CurrentSpeedCmSec))
        return FVector::ZeroVector;

    // Use the actor's forward direction so the velocity aligns with the mesh facing.
    return GetActorForwardVector() * CurrentSpeedCmSec;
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
    const FVector UEPos = CoordConvert::ToUE(ServerPos);
    CurrentYaw = Yaw;

    // Snap threshold uses XY distance only: a terrain height correction from the server
    // should never trigger a hard teleport for a player standing nearby.
    constexpr float SnapThresholdSq = 150.f * 150.f;  // 1.5 m in XY
    const float XYDistSq = FMath::Square(UEPos.X - DesiredPositionUE.X)
                         + FMath::Square(UEPos.Y - DesiredPositionUE.Y);
    if (XYDistSq > SnapThresholdSq)
    {
        DesiredPositionUE = UEPos;
        SetActorLocationAndRotation(
            UEPos,
            FRotator(0.f, Yaw, 0.f),
            false, nullptr, ETeleportType::TeleportPhysics);
    }
    else
    {
        // Gentle reconcile: update all three axes.  XY corrects prediction drift;
        // Z carries the server-authoritative terrain height for the next Tick.
        DesiredPositionUE = UEPos;
    }
}

void AServerDrivenPawn::OnSessionReady(const FString& InEntityId, FVector SpawnPos)
{
    EntityId          = InEntityId;
    DesiredPositionUE = CoordConvert::ToUE(SpawnPos);
    bSessionReady     = true;

    SetActorLocation(DesiredPositionUE, false, nullptr, ETeleportType::TeleportPhysics);

    // Align initial facing to camera direction so character faces away from camera at spawn.
    if (AGameClientPlayerController* PC = Cast<AGameClientPlayerController>(GetController()))
    {
        CurrentYaw = PC->GetControlRotation().Yaw;
        SetActorRotation(FRotator(0.f, CurrentYaw, 0.f));
    }

    UE_LOG(LogPlayerPawn, Log, TEXT("Pawn ready — entity=%s UE spawn=(%s)"),
        *EntityId, *DesiredPositionUE.ToString());
}
