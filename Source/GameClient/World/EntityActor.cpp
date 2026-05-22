#include "EntityActor.h"
#include "CoordConvert.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

AEntityActor::AEntityActor()
{
    PrimaryActorTick.bCanEverTick = false;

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
    SetActorLocationAndRotation(
        CoordConvert::ToUE(ServerPos),
        FRotator(0.f, YawDegrees, 0.f),
        false, nullptr, ETeleportType::TeleportPhysics);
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
