#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "CharacterAnimInstance.generated.h"

/**
 * Animation instance base class for the local player and remote player entities.
 *
 * Create an Animation Blueprint (ABP_Character) with this as the parent class and
 * SKM_Manny_Simple's skeleton.  Wire Speed into a 1D blend space (idle/walk/run)
 * and use bInAir to switch to a fall state.
 *
 * Expected content path: /Game/Animation/ABP_Character
 */
UCLASS()
class GAMECLIENT_API UCharacterAnimInstance : public UAnimInstance
{
    GENERATED_BODY()

public:
    /** Ground speed in cm/s.  Drives idle → walk → run blend space. */
    UPROPERTY(BlueprintReadOnly, Category = "Animation|Locomotion")
    float Speed = 0.f;

    /** True when the character is airborne.  Switches to a fall/jump pose. */
    UPROPERTY(BlueprintReadOnly, Category = "Animation|Locomotion")
    bool bInAir = false;

protected:
    virtual void NativeUpdateAnimation(float DeltaSeconds) override;
};
