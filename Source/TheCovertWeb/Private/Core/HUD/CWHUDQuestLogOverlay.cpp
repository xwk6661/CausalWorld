// Copyright TheCovertWeb Project. All Rights Reserved.

/**
 * @file CWHUDQuestLogOverlay.cpp
 * @brief 任务图谱状态角标与生命周期文案格式化实现
 *
 * 架构说明：
 * - Phase 3 UMG 收口后，任务图谱视觉渲染已统一由 UCWHUDRootWidget（CWHUDRootWidget_QuestLog.cpp）承担；
 * - 本文件仅保留无状态的中文角标映射纯函数，供 UMG 视图层与遥测/诊断模块复用。
 */

#include "Core/HUD/CWHUDQuestLogOverlay.h"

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
