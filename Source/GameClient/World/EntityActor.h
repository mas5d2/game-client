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

    void InitEntity(const FString& InEntityId, EEntityType InType);
    void SetServerPosition(FVector Position, float YawDegrees);

    UPROPERTY(BlueprintReadOnly, Category="Entity")
    FString EntityId;

    UPROPERTY(BlueprintReadOnly, Category="Entity")
    EEntityType EntityType = EEntityType::Unknown;

private:
    UPROPERTY()
    UStaticMeshComponent* MeshComponent;

    void ApplyTypeVisuals();
};
