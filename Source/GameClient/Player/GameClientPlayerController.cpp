#include "GameClientPlayerController.h"
#include "ServerDrivenPawn.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerInput.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"

DEFINE_LOG_CATEGORY_STATIC(LogCameraCtrl, Log, All);

AGameClientPlayerController::AGameClientPlayerController()
{
    bShowMouseCursor    = true;
    bEnableClickEvents  = false;
    PrimaryActorTick.bCanEverTick = true;
}

void AGameClientPlayerController::BeginPlay()
{
    Super::BeginPlay();

    SetInputMode(FInputModeGameOnly());
    SetShowMouseCursor(true);

    if (PlayerCameraManager)
    {
        PlayerCameraManager->ViewPitchMin = -75.f;
        PlayerCameraManager->ViewPitchMax =  75.f;
    }

    // ── Enhanced Input: create look action + mapping context in code ──────────
    // Mouse2D gives a combined (deltaX, deltaY) Axis2D value each frame the
    // mouse moves — no data assets or editor setup required.
    IA_Look = NewObject<UInputAction>(this, TEXT("IA_Look"));
    IA_Look->ValueType = EInputActionValueType::Axis2D;

    DefaultIMC = NewObject<UInputMappingContext>(this, TEXT("IMC_Camera"));
    DefaultIMC->MapKey(IA_Look, EKeys::Mouse2D);

    if (ULocalPlayer* LP = GetLocalPlayer())
    {
        if (auto* Sub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
        {
            // Don't add the IMC here — it's added/removed in PlayerTick on button
            // transitions so Mouse2D only fires when LMB or RMB is actually held.
            (void)Sub;
        }
    }

    // Bind to the already-created InputComponent (SetupInputComponent ran earlier)
    if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent))
    {
        EIC->BindAction(IA_Look, ETriggerEvent::Triggered, this,
                        &AGameClientPlayerController::OnLook);
    }
}

void AGameClientPlayerController::PlayerTick(float DeltaTime)
{
    Super::PlayerTick(DeltaTime);

    // ── Track mouse button state; update capture on transitions ──────────────
    const bool bWasAnyHeld = bLMBHeld || bRMBHeld;
    bLMBHeld = IsInputKeyDown(EKeys::LeftMouseButton);
    bRMBHeld = IsInputKeyDown(EKeys::RightMouseButton);
    const bool bIsAnyHeld  = bLMBHeld || bRMBHeld;

    if (bWasAnyHeld != bIsAnyHeld)
    {
        UpdateMouseCapture();

        // Add/remove the Mouse2D mapping context so orbit only fires while a
        // button is held.  This avoids timing races with IsInputKeyDown inside
        // the Enhanced Input callback.
        if (ULocalPlayer* LP = GetLocalPlayer())
        {
            if (auto* Sub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
            {
                if (bIsAnyHeld)
                    Sub->AddMappingContext(DefaultIMC, 0);
                else
                    Sub->RemoveMappingContext(DefaultIMC);
            }
        }
    }

    // ── Mouse orbit: handled by OnLook (Enhanced Input Mouse2D callback) ─────

    // ── Scroll zoom ──────────────────────────────────────────────────────────
    const float ScrollDelta = PlayerInput ? PlayerInput->GetKeyValue(EKeys::MouseWheelAxis) : 0.f;
    if (!FMath::IsNearlyZero(ScrollDelta))
    {
        TargetZoomLength = FMath::Clamp(TargetZoomLength - ScrollDelta * ZoomStep, ZoomMin, ZoomMax);
    }

    // ── Smooth zoom lerp ─────────────────────────────────────────────────────
    if (AServerDrivenPawn* ZoomPawn = GetGamePawn())
    {
        if (USpringArmComponent* Arm = ZoomPawn->FindComponentByClass<USpringArmComponent>())
        {
            Arm->TargetArmLength = FMath::FInterpTo(
                Arm->TargetArmLength, TargetZoomLength, DeltaTime, 12.f);
        }
    }

    AServerDrivenPawn* Pawn = GetGamePawn();
    if (!Pawn) return;

    // ── RMB: pawn facing tracks camera direction ─────────────────────────────
    if (bRMBHeld)
    {
        Pawn->SetFacingYaw(GetControlRotation().Yaw);
    }

    // ── Keyboard turning: A/D when no mouse button held ──────────────────────
    // (A/D strafe when RMB held is handled in pawn Tick)
    if (!bRMBHeld)
    {
        float TurnDelta = 0.f;
        if (IsInputKeyDown(EKeys::A)) TurnDelta -= KeyTurnRate * DeltaTime;
        if (IsInputKeyDown(EKeys::D)) TurnDelta += KeyTurnRate * DeltaTime;

        if (!FMath::IsNearlyZero(TurnDelta))
        {
            FRotator Rot = GetControlRotation();
            Rot.Yaw += TurnDelta;
            SetControlRotation(Rot);
            Pawn->SetFacingYaw(Rot.Yaw);
        }
    }

    // ── Auto-run when both buttons held ──────────────────────────────────────
    Pawn->SetAutoRun(bLMBHeld && bRMBHeld);
}

// ─────────────────────────────────────────────────────────────────────────────

void AGameClientPlayerController::UpdateMouseCapture()
{
    // Input mode stays FInputModeGameOnly throughout (keyboard + mouse always
    // routed to game).  We only toggle cursor visibility.
    SetShowMouseCursor(!(bLMBHeld || bRMBHeld));
}

void AGameClientPlayerController::OnLook(const FInputActionValue& Value)
{
    // IMC is only active while LMB or RMB is held (added/removed in PlayerTick),
    // so no button check needed here.
    const FVector2D Delta = Value.Get<FVector2D>();
    AddYawInput(Delta.X);
    AddPitchInput(-Delta.Y);  // invert: mouse up → camera tilts up
}

AServerDrivenPawn* AGameClientPlayerController::GetGamePawn() const
{
    return Cast<AServerDrivenPawn>(GetPawn());
}
