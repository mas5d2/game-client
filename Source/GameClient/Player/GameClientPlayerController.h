#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "GameClientPlayerController.generated.h"

class AServerDrivenPawn;
class UInputAction;
class UInputMappingContext;

/**
 * WoW-style camera controller.
 *
 *  LMB held        — mouse orbits camera; character facing unchanged
 *  RMB held        — mouse orbits camera + character yaw tracks camera; A/D strafes
 *  LMB + RMB held  — character auto-runs forward in camera direction
 *  Neither         — cursor free; A/D keyboard-turns character + camera
 *  Scroll wheel    — zoom spring arm (ZoomMin … ZoomMax cm)
 */
UCLASS()
class GAMECLIENT_API AGameClientPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    AGameClientPlayerController();

    virtual void BeginPlay() override;
    virtual void PlayerTick(float DeltaTime) override;

    /** Pawn reads this to decide whether A/D strafes or is handled as keyboard turn. */
    bool IsRMBHeld() const { return bRMBHeld; }

private:
    bool bLMBHeld = false;
    bool bRMBHeld = false;

    // Enhanced Input: created programmatically in BeginPlay (no data assets needed)
    UPROPERTY() TObjectPtr<UInputAction>        IA_Look;
    UPROPERTY() TObjectPtr<UInputMappingContext> DefaultIMC;

    // Zoom target; actual spring arm length lerps toward this each tick
    float TargetZoomLength = 600.f;

    // Spring arm zoom limits and step (cm)
    static constexpr float ZoomMin  =  100.f;
    static constexpr float ZoomMax  = 2000.f;
    static constexpr float ZoomStep =  100.f;

    // Keyboard turn rate when no mouse button is held (degrees / second)
    static constexpr float KeyTurnRate = 120.f;

    void OnLook(const FInputActionValue& Value);
    void UpdateMouseCapture();
    AServerDrivenPawn* GetGamePawn() const;
};
