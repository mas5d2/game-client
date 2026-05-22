#include "ServerDrivenPawn.h"
#include "GameClient/GameClientInstance.h"
#include "GameClient/World/CoordConvert.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameClient/Network/Proto/ProtobufIncludes.h"

DEFINE_LOG_CATEGORY_STATIC(LogPlayerPawn, Log, All);

AServerDrivenPawn::AServerDrivenPawn()
{
    PrimaryActorTick.bCanEverTick = true;

    MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    SetRootComponent(MeshComponent);
    MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
    SpringArm->SetupAttachment(RootComponent);
    SpringArm->TargetArmLength        = 600.f;
    SpringArm->bUsePawnControlRotation = true;
    SpringArm->SetRelativeLocation(FVector(0.f, 0.f, 150.f));

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
    Camera->bUsePawnControlRotation = false;

    bUseControllerRotationYaw = false;
}

void AServerDrivenPawn::BeginPlay()
{
    Super::BeginPlay();

    // Load mesh here — constructor is too early for engine assets
    UStaticMesh* Mesh = Cast<UStaticMesh>(
        StaticLoadObject(UStaticMesh::StaticClass(), nullptr,
            TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
    if (Mesh)
    {
        MeshComponent->SetStaticMesh(Mesh);
        SetActorScale3D(FVector(0.5f, 0.5f, 1.8f));
    }

    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        PC->bShowMouseCursor   = false;
        PC->bEnableClickEvents = false;
        PC->SetInputMode(FInputModeGameOnly());
    }
}

void AServerDrivenPawn::SetupPlayerInputComponent(UInputComponent* InputComponent)
{
    Super::SetupPlayerInputComponent(InputComponent);
    InputComponent->BindAxis("Turn",   this, &APawn::AddControllerYawInput);
    InputComponent->BindAxis("LookUp", this, &APawn::AddControllerPitchInput);
}

void AServerDrivenPawn::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bSessionReady) return;

    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC) return;

    bool bW = PC->IsInputKeyDown(EKeys::W);
    bool bS = PC->IsInputKeyDown(EKeys::S);
    bool bA = PC->IsInputKeyDown(EKeys::A);
    bool bD = PC->IsInputKeyDown(EKeys::D);

    if (bW || bS || bA || bD)
    {
        // Build movement in UE5 space from controller yaw
        float   ControlYaw = PC->GetControlRotation().Yaw;
        FVector Forward    = FRotationMatrix(FRotator(0.f, ControlYaw, 0.f)).GetUnitAxis(EAxis::X);
        FVector Right      = FRotationMatrix(FRotator(0.f, ControlYaw, 0.f)).GetUnitAxis(EAxis::Y);

        FVector DirUE = FVector::ZeroVector;
        if (bW) DirUE += Forward;
        if (bS) DirUE -= Forward;
        if (bD) DirUE += Right;
        if (bA) DirUE -= Right;

        if (!DirUE.IsNearlyZero())
        {
            DirUE.Normalize();
            DirUE.Z = 0.f; // flat movement — server owns vertical

            // Accumulate desired position in UE5 cm
            DesiredPositionUE += DirUE * MoveSpeed * 100.f * DeltaSeconds;
        }
    }

    TimeSinceLastSend += DeltaSeconds;
    if (TimeSinceLastSend >= SendInterval)
    {
        TimeSinceLastSend = 0.f;
        SendMoveIntent();
    }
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
    // Sync desired position so client doesn't fight the server
    DesiredPositionUE = UEPos;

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

    UE_LOG(LogPlayerPawn, Log, TEXT("Pawn ready — entity=%s UE spawn=(%s)"),
        *EntityId, *DesiredPositionUE.ToString());
}
