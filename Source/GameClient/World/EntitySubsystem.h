#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "EntityActor.h"
#include "EntitySubsystem.generated.h"

// Forward declare proto types
namespace game
{
    class ZoneSnapshot;
    class EntityUpdate;
    class EntityRemove;
}

UCLASS()
class GAMECLIENT_API UEntitySubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    void HandleSnapshot(const game::ZoneSnapshot& Snap);
    void HandleUpdate(const game::EntityUpdate& Update);
    void HandleRemove(const game::EntityRemove& Remove);
    void ClearAll();

    // Tell the subsystem which entity ID belongs to the local player.
    // That entity will not get an actor — the pawn represents it.
    void SetLocalEntityId(const FString& EntityId) { LocalEntityId = EntityId; }

    UFUNCTION(BlueprintCallable, Category="Entities")
    int32 GetEntityCount() const { return Entities.Num(); }

private:
    UPROPERTY()
    TMap<FString, AEntityActor*> Entities;

    FString LocalEntityId; // skip spawning an actor for this entity — pawn represents it

    AEntityActor* SpawnEntity(const FString& EntityId,
                               const FString& TypeStr,
                               FVector Position,
                               float   Yaw);

    static EEntityType ParseEntityType(const FString& TypeStr);
};
