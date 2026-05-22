#include "EntityActor.h"
#include "CoordConvert.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

AEntityActor::AEntityActor()
{
    PrimaryActorTick.bCanEverTick = true;

    MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    SetRootComponent(MeshComponent);
    MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AEntityActor::BeginPlay()
{
    Super::BeginPlay();
    ApplyTypeVisuals(); // Load mesh here — constructor is too early for engine assets
}

void AEntityActor::InitEntity(const FString& InEntityId, EEntityType InType)
{
    EntityId   = InEntityId;
    EntityType = InType;
    // ApplyTypeVisuals will be called from BeginPlay after InitEntity
    // If already past BeginPlay (late spawn), apply immediately
    if (HasActorBegunPlay())
    {
        ApplyTypeVisuals();
    }
}

void AEntityActor::SetServerPosition(FVector ServerPos, float YawDegrees)
{
    const FVector NewTargetUE = CoordConvert::ToUE(ServerPos);

    if (!bHasTarget || FVector::DistSquared(NewTargetUE, GetActorLocation()) > SnapThresholdSq)
    {
        // First update or large correction (teleport / respawn) — snap immediately
        SetActorLocationAndRotation(
            NewTargetUE,
            FRotator(0.f, YawDegrees, 0.f),
            false, nullptr, ETeleportType::TeleportPhysics);
        TargetYaw = YawDegrees;
        bHasTarget = true;
    }
    else
    {
        TargetYaw = YawDegrees;
    }

    TargetPositionUE = NewTargetUE;
}

void AEntityActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (!bHasTarget) return;

    const FVector  CurrentPos = GetActorLocation();
    const FRotator CurrentRot = GetActorRotation();

    const FVector  NewPos = FMath::VInterpTo(CurrentPos, TargetPositionUE, DeltaSeconds, 15.f);
    const FRotator NewRot = FMath::RInterpTo(CurrentRot, FRotator(0.f, TargetYaw, 0.f), DeltaSeconds, 10.f);

    SetActorLocationAndRotation(NewPos, NewRot, false, nullptr, ETeleportType::None);
}

void AEntityActor::ApplyTypeVisuals()
{
    const TCHAR* MeshPath = nullptr;
    switch (EntityType)
    {
        case EEntityType::Player:     MeshPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder"); break;
        case EEntityType::NpcCombat:  MeshPath = TEXT("/Engine/BasicShapes/Cone.Cone");         break;
        case EEntityType::NpcAmbient: MeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");         break;
        case EEntityType::NpcVendor:  MeshPath = TEXT("/Engine/BasicShapes/Sphere.Sphere");     break;
        default:                      MeshPath = TEXT("/Engine/BasicShapes/Sphere.Sphere");     break;
    }

    UStaticMesh* Mesh = Cast<UStaticMesh>(
        StaticLoadObject(UStaticMesh::StaticClass(), nullptr, MeshPath));
    if (Mesh)
    {
        MeshComponent->SetStaticMesh(Mesh);
    }

    // Scale so entities are human-ish sized (~180cm tall)
    SetActorScale3D(FVector(0.5f, 0.5f, 1.8f));
}
