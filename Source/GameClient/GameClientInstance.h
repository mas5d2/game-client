#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Network/GameNetworkManager.h"
#include "Tickable.h"
#include "GameClientInstance.generated.h"

UCLASS()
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

    // Connect to gateway — sends ServerList immediately on connect.
    UFUNCTION(BlueprintCallable, Category="Network")
    bool ConnectToGateway(const FString& Host, int32 Port);

    UFUNCTION(BlueprintCallable, Category="Network")
    bool IsConnected() const;

    // Send login request after server selection.
    UFUNCTION(BlueprintCallable, Category="Network")
    void Login(const FString& Token, const FString& ServerId);

    // Select a character to enter the world with.
    UFUNCTION(BlueprintCallable, Category="Network")
    void SelectCharacter(const FString& CharacterId);

    // Characters received from server after login — IDs available for selection.
    UPROPERTY(BlueprintReadOnly, Category="Network")
    TArray<FString> PendingCharacterList;

    FGameNetworkManager* GetNetworkManager() { return NetworkManager.Get(); }

private:
    TUniquePtr<FGameNetworkManager> NetworkManager;
    FString                         StoredToken;
    FString                         StoredSessionId;

    void OnEnvelopeReceived(const game::Envelope& Envelope);
};
