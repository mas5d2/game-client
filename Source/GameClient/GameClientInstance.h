#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Network/GameNetworkManager.h"
#include "World/EntitySubsystem.h"
#include "Tickable.h"
#include "GameClientInstance.generated.h"

UCLASS(Config=Game)
class GAMECLIENT_API UGameClientInstance : public UGameInstance, public FTickableGameObject
{
    GENERATED_BODY()

public:
    virtual void Init() override;
    virtual void Shutdown() override;

    // FTickableGameObject — dispatches incoming network messages on game thread
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UGameClientInstance, STATGROUP_Tickables); }
    virtual bool IsTickable() const override { return NetworkManager != nullptr; }

    UFUNCTION(BlueprintCallable, Category="Network")
    bool ConnectToGateway(const FString& Host, int32 Port);

    UFUNCTION(BlueprintCallable, Category="Network")
    bool IsConnected() const;

    UFUNCTION(BlueprintCallable, Category="Network")
    void Login(const FString& Token, const FString& ServerId);

    UFUNCTION(BlueprintCallable, Category="Network")
    void SelectCharacter(const FString& CharacterId);

    UPROPERTY(BlueprintReadOnly, Category="Network")
    TArray<FString> PendingCharacterList;

    FGameNetworkManager* GetNetworkManager()  { return NetworkManager.Get(); }
    const FString&       GetStoredSessionId() const { return StoredSessionId; }

private:
    // ── Config — read from DefaultGame.ini [/Script/GameClient.GameClientInstance] ──
    UPROPERTY(Config)
    FString GatewayHost = TEXT("127.0.0.1");

    UPROPERTY(Config)
    int32 GatewayPort = 7001;

    UPROPERTY(Config)
    FString DevToken;

    // ── Runtime state ─────────────────────────────────────────────────────────
    TUniquePtr<FGameNetworkManager> NetworkManager;
    FString StoredToken;
    FString StoredSessionId;
    FString StoredServerId;
    FString LocalEntityId;

    void OnEnvelopeReceived(const game::Envelope& Envelope);
};
