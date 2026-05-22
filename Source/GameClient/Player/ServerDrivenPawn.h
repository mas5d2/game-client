#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "ServerDrivenPawn.generated.h"

class USpringArmComponent;
class UCameraComponent;
class USkeletalMeshComponent;
class USceneComponent;
class UAnimInstance;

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

    /** Returns smoothed ground speed in cm/s for the animation instance. */
    float GetCurrentSpeed() const { return CurrentSpeedCmSec; }

    /** Returns velocity so ABP_Manny (and any velocity-driven ABP) works correctly. */
    virtual FVector GetVelocity() const override;

    UPROPERTY(BlueprintReadOnly, Category="Entity")
    FString EntityId;

    /**
     * Animation Blueprint class to drive the skeletal mesh.
     * After creating ABP_Character in the editor, either:
     *   a) Place this pawn in a Blueprint subclass and assign it here, or
     *   b) Save ABP_Character at /Game/Animation/ABP_Character — it will be
     *      auto-loaded by path in BeginPlay.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Animation")
    TSubclassOf<UAnimInstance> AnimBlueprintClass;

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
    float   CurrentSpeedCmSec    = 0.f;  // smoothed, fed to CharacterAnimInstance
    float   TimeSinceLastSend    = 0.f;
    bool    bSessionReady        = false;
    bool    bAutoRun             = false;

    static constexpr float MoveSpeed    = 6.f;   // metres/sec — normal MMO run speed
    static constexpr float SendInterval = 0.05f; // 20 Hz

    void SendMoveIntent();
};
