#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "ServerDrivenPawn.generated.h"

class USpringArmComponent;
class UCameraComponent;
class USkeletalMeshComponent;
class USceneComponent;

UCLASS()
class GAMECLIENT_API AServerDrivenPawn : public APawn
{
    GENERATED_BODY()

public:
    AServerDrivenPawn();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    // Called by EntitySubsystem when our EntityUpdate arrives from server.
    void ApplyServerPosition(FVector ServerPos, float Yaw);

    // Called by GameClientInstance when SessionReady is received.
    void OnSessionReady(const FString& InEntityId, FVector SpawnPos);

    /** Called by GameClientPlayerController each frame when RMB held. */
    void SetFacingYaw(float NewYaw);

    /** Called by GameClientPlayerController to engage/disengage auto-run. */
    void SetAutoRun(bool bEnable) { bAutoRun = bEnable; }

    UPROPERTY(BlueprintReadOnly, Category="Entity")
    FString EntityId;

private:
    UPROPERTY(VisibleAnywhere, Category="Visuals")
    USkeletalMeshComponent* MeshComponent;

    UPROPERTY()
    USpringArmComponent* SpringArm;

    UPROPERTY()
    UCameraComponent* Camera;

    // Desired position in UE5 cm, accumulated from input, converted to server coords on send.
    FVector DesiredPositionUE    = FVector::ZeroVector;
    float   CurrentYaw           = 0.f;
    float   TimeSinceLastSend    = 0.f;
    bool    bSessionReady        = false;
    bool    bAutoRun             = false;

    static constexpr float MoveSpeed    = 50.f;  // metres/sec — fast for testing, tune later
    static constexpr float SendInterval = 0.05f; // 20 Hz

    void SendMoveIntent();
};
