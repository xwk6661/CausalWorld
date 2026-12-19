// Copyright TheCovertWeb Project. All Rights Reserved.

#include "Character/CWCharacterAnimInstance.h"
#include "Character/CWCharacter.h"
#include "GameFramework/Character.h"

void UCWCharacterAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	const ACharacter* Char = Cast<ACharacter>(TryGetPawnOwner());
	if (!Char)
	{
		bCWIsCrouching = false;
		CWCrouchSpeed = 0.0f;
		CWCrouchDirection = 0.0f;
		return;
	}

	const ACWCharacter* CWChar = Cast<ACWCharacter>(Char);
	bCWIsCrouching = Char->bIsCrouched || (CWChar && CWChar->IsInStealthMode());

	const FVector Vel = Char->GetVelocity();
	CWCrouchSpeed = Vel.Size2D();
	if (CWCrouchSpeed > 5.0f)
	{
		const float TargetYaw = Vel.Rotation().Yaw;
		CWCrouchDirection = FMath::FindDeltaAngleDegrees(Char->GetActorRotation().Yaw, TargetYaw);
	}
	else
	{
		CWCrouchDirection = 0.0f;
	}
}

