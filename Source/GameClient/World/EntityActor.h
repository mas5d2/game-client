#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EntityActor.generated.h"

UENUM(BlueprintType)
enum class EEntityType : uint8
{
    Player      UMETA(DisplayName="Player"),
    NpcCombat   UMETA(DisplayName="NPC Combat"),
    NpcAmbient  UMETA(DisplayName="NPC Ambient"),
    NpcVendor   UMETA(DisplayName="NPC Vendor"),
    Unknown     UMETA(DisplayName="Unknown"),
};

UCLASS()
class GAMECLIENT_API AEntityActor : public AActor
{
    GENERATED_BODY()

public:
    AEntityActor();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    void InitEntity(const FString& InEntityId, EEntityType InType);
    void SetServerPosition(FVector ServerPos, float YawDegrees);

    UPROPERTY(BlueprintReadOnly, Category="Entity")
    FString EntityId;

    UPROPERTY(BlueprintReadOnly, Category="Entity")
    EEntityType EntityType = EEntityType::Unknown;

private:
    UPROPERTY()
    UStaticMeshComponent* MeshComponent;

    // Interpolation targets — updated every server tick, consumed every frame
    FVector TargetPositionUE  = FVector::ZeroVector;
    float   TargetYaw         = 0.f;
    bool    bHasTarget        = false;

    // Snap instead of lerp when the server correction exceeds this distance (cm)
    static constexpr float SnapThresholdSq = 500.f * 500.f;

    void ApplyTypeVisuals();
};
