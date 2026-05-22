#include "EntityActor.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AEntityActor::AEntityActor()
{
    PrimaryActorTick.bCanEverTick = false;

    MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    SetRootComponent(MeshComponent);
    MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AEntityActor::InitEntity(const FString& InEntityId, EEntityType InType)
{
    EntityId   = InEntityId;
    EntityType = InType;
    ApplyTypeVisuals();
}

void AEntityActor::SetServerPosition(FVector Position, float YawDegrees)
{
    // Server units → UE5 centimetres (scale by 100).
    // Coordinate mapping: server X→UE X, server Y→UE Y, server Z→UE Z (up).
    SetActorLocationAndRotation(
        Position * 100.0f,
        FRotator(0.f, YawDegrees, 0.f),
        false, nullptr, ETeleportType::TeleportPhysics);
}

void AEntityActor::ApplyTypeVisuals()
{
    // Use engine built-in shapes so no content needed.
    const TCHAR* MeshPath = nullptr;

    switch (EntityType)
    {
        case EEntityType::Player:
            MeshPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
            break;
        case EEntityType::NpcCombat:
            MeshPath = TEXT("/Engine/BasicShapes/Cone.Cone");
            break;
        case EEntityType::NpcAmbient:
            MeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");
            break;
        case EEntityType::NpcVendor:
            MeshPath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
            break;
        default:
            MeshPath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
            break;
    }

    UStaticMesh* Mesh = Cast<UStaticMesh>(
        StaticLoadObject(UStaticMesh::StaticClass(), nullptr, MeshPath));
    if (Mesh)
    {
        MeshComponent->SetStaticMesh(Mesh);
    }

    // Tint by type using a dynamic material on the default element.
    UMaterialInterface* BaseMat = MeshComponent->GetMaterial(0);
    if (BaseMat)
    {
        UMaterialInstanceDynamic* DynMat =
            UMaterialInstanceDynamic::Create(BaseMat, this);

        FLinearColor Color;
        switch (EntityType)
        {
            case EEntityType::Player:     Color = FLinearColor(0.1f, 0.4f, 1.0f); break; // blue
            case EEntityType::NpcCombat:  Color = FLinearColor(1.0f, 0.2f, 0.1f); break; // red
            case EEntityType::NpcAmbient: Color = FLinearColor(0.2f, 0.8f, 0.2f); break; // green
            case EEntityType::NpcVendor:  Color = FLinearColor(1.0f, 0.8f, 0.1f); break; // gold
            default:                      Color = FLinearColor::White;             break;
        }

        DynMat->SetVectorParameterValue(TEXT("Color"), Color);
        MeshComponent->SetMaterial(0, DynMat);
    }
}
