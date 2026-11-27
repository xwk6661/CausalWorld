// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CWVisualProbeSubsystem.generated.h"

class ACWGameModeBase;

/** @brief 视口多机位视觉校准探针子系统（Combat / L_Town / L_MirehavenAbbey） */
UCLASS()
class CAUSALWORLD_API UCWVisualProbeSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void RunCombatVisualProbe(ACWGameModeBase* GM);
	void RunSandboxVisualProbe(ACWGameModeBase* GM);
	void RunMirehavenVisualProbe(ACWGameModeBase* GM);
};
