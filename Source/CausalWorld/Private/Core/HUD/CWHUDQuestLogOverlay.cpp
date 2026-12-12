// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/HUD/CWHUDQuestLogOverlay.h"
#include "Core/CWHUD.h"
#include "Core/CWGameModeBase.h"
#include "Simulation/Quest/CWQuestWebSubsystem.h"
#include "Simulation/CWWorldState.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "UI/CWUIKitMap.h"
#include "UI/CWUITheme.h"

FString UCWHUDQuestLogOverlay::FormatObjectiveStateBadge(ECWQuestObjectiveState State)
{
	switch (State)
	{
	case ECWQuestObjectiveState::Active:                        return TEXT("[进行中]");
	case ECWQuestObjectiveState::Completed:                     return TEXT("[已完成]");
	case ECWQuestObjectiveState::Invalidated:                   return TEXT("[前提已破坏]");
	case ECWQuestObjectiveState::SkippedResolved:               return TEXT("[已跳过收束]");
	case ECWQuestObjectiveState::ActivePendingNarrativeCatchup: return TEXT("[待叙事补述]");
	default:                                                    return TEXT("[未激活]");
	}
}

FString UCWHUDQuestLogOverlay::FormatLifecycleBadge(ECWQuestLifecycle Lifecycle)
{
	switch (Lifecycle)
	{
	case ECWQuestLifecycle::Active:   return TEXT("活跃");
	case ECWQuestLifecycle::Resolved: return TEXT("已解决");
	case ECWQuestLifecycle::Failed:   return TEXT("已失败");
	default:                          return TEXT("潜伏");
	}
}
