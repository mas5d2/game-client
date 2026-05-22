#include "CharacterAnimInstance.h"
#include "GameClient/Player/ServerDrivenPawn.h"

void UCharacterAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);

    const AServerDrivenPawn* Pawn = Cast<AServerDrivenPawn>(TryGetPawnOwner());
    if (!Pawn) return;

    Speed  = Pawn->GetCurrentSpeed();
    bInAir = false;  // deferred until jump (C1.3)
}
