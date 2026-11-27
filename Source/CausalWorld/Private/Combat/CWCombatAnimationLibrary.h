// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Core/CWTypes.h"
#include "Combat/CWCombatTypes.h"
#include "AI/CWAIPackageTypes.h"
#include "CWCombatAnimationLibrary.generated.h"

class UCWCombatComponent;
class AActor;
class UAnimSequenceBase;

/** @brief 战斗戒备待机更新与编辑器 BlendSpace 校准工具库 */
UCLASS()
class CAUSALWORLD_API UCWCombatAnimationLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	static void RefreshCombatStance(UCWCombatComponent* Combat, float Duration);
	static void ExitCombatStance(UCWCombatComponent* Combat);
	static void UpdateWeaponIdleAnimation(UCWCombatComponent* Combat, float DeltaTime);
#if WITH_EDITOR
	static bool FixupLocomotionBlendSpaces();
#endif
};
