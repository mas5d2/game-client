#include "EntitySubsystem.h"
#include "GameClient/Network/Proto/ProtobufIncludes.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogEntitySubsystem, Log, All);

// ─────────────────────────────────────────────────────────────────────────────

EEntityType UEntitySubsystem::ParseEntityType(const FString& TypeStr)
{
    if (TypeStr == TEXT("player"))      return EEntityType::Player;
    if (TypeStr == TEXT("npc_combat"))  return EEntityType::NpcCombat;
    if (TypeStr == TEXT("npc_ambient")) return EEntityType::NpcAmbient;
    if (TypeStr == TEXT("npc_vendor"))  return EEntityType::NpcVendor;
    return EEntityType::Unknown;
}

// ─────────────────────────────────────────────────────────────────────────────

void UEntitySubsystem::HandleSnapshot(const game::ZoneSnapshot& Snap)
{
    ClearAll();

    for (int i = 0; i < Snap.entities_size(); ++i)
    {
        const auto& E = Snap.entities(i);
        const auto& P = E.position();

        FString EntityId = UTF8_TO_TCHAR(E.entity_id().c_str());
        FString TypeStr  = UTF8_TO_TCHAR(E.entity_type().c_str());
        FVector Pos(P.x(), P.y(), P.z());

        SpawnEntity(EntityId, TypeStr, Pos, E.yaw());
    }

    UE_LOG(LogEntitySubsystem, Log, TEXT("Snapshot: spawned %d entities"), Entities.Num());
}

void UEntitySubsystem::HandleUpdate(const game::EntityUpdate& Update)
{
    FString EntityId = UTF8_TO_TCHAR(Update.entity_id().c_str());
    const auto& P    = Update.position();
    FVector Pos(P.x(), P.y(), P.z());

    if (AEntityActor** Found = Entities.Find(EntityId))
    {
        (*Found)->SetServerPosition(Pos, Update.yaw());
    }
    else
    {
        // Entity appeared after snapshot — spawn it now
        FString TypeStr = UTF8_TO_TCHAR(Update.entity_type().c_str());
        SpawnEntity(EntityId, TypeStr, Pos, Update.yaw());
    }
}

void UEntitySubsystem::HandleRemove(const game::EntityRemove& Remove)
{
    FString EntityId = UTF8_TO_TCHAR(Remove.entity_id().c_str());

    if (AEntityActor** Found = Entities.Find(EntityId))
    {
        (*Found)->Destroy();
        Entities.Remove(EntityId);
        UE_LOG(LogEntitySubsystem, Log, TEXT("Removed entity %s"), *EntityId);
    }
}

void UEntitySubsystem::ClearAll()
{
    for (auto& Pair : Entities)
    {
        if (Pair.Value && IsValid(Pair.Value))
        {
            Pair.Value->Destroy();
        }
    }
    Entities.Empty();
}

AEntityActor* UEntitySubsystem::SpawnEntity(
    const FString& EntityId,
    const FString& TypeStr,
    FVector        Position,
    float          Yaw)
{
    // Don't spawn an actor for the local player — the pawn represents them
    if (EntityId == LocalEntityId) return nullptr;

    UWorld* World = GetGameInstance()->GetWorld();
    if (!World) return nullptr;

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride =
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    FVector SpawnPos  = Position * 100.0f; // server units → UE cm
    FRotator SpawnRot(0.f, Yaw, 0.f);

    AEntityActor* Actor = World->SpawnActor<AEntityActor>(
        AEntityActor::StaticClass(), SpawnPos, SpawnRot, Params);

    if (Actor)
    {
        Actor->InitEntity(EntityId, ParseEntityType(TypeStr));
        Entities.Add(EntityId, Actor);
        UE_LOG(LogEntitySubsystem, Verbose, TEXT("Spawned %s [%s] at (%s)"),
            *TypeStr, *EntityId, *SpawnPos.ToString());
    }

    return Actor;
}
