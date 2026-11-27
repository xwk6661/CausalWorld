// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CWSceneSetupSubsystem.generated.h"

class ACWGameModeBase;

/** @brief 关卡沙盒场景装配世界子系统 */
UCLASS()
class CAUSALWORLD_API UCWSceneSetupSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	void SetupTownSandbox(ACWGameModeBase* GM);
	void SetupCombatArena(ACWGameModeBase* GM);
	void SetupMirehavenAbbey(ACWGameModeBase* GM);
};
