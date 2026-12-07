// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Core/CWGameplayTypes.h"
#include "CWHUDQuestLogOverlay.generated.h"

class ACWHUD;
class UCWQuestWebSubsystem;
class UCWWorldState;

/**
 * @class UCWHUDQuestLogOverlay
 * @brief Canvas 原生任务图谱与动态目标追踪渲染叠加层（直连第三层 UCWQuestWebSubsystem）
 */
UCLASS()
class CAUSALWORLD_API UCWHUDQuestLogOverlay : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** @brief 在右上角情势简报卡内绘制当前活跃任务与目标进度摘要 */
	static void DrawQuestSummaryStrip(
		ACWHUD* HUD,
		float CardX,
		float& InOutY,
		float CardW,
		const UCWQuestWebSubsystem* QuestWeb,
		const UCWWorldState* WS);

	/** @brief 绘制完整任务图谱详情面板（含动态目标、生命周期、Epoch 与决策历史） */
	static void DrawQuestLogPanel(ACWHUD* HUD, float ScreenWidth, float ScreenHeight);

	/** @brief 将任务目标状态枚举映射为中文角标文本 */
	static FString FormatObjectiveStateBadge(ECWQuestObjectiveState State);

	/** @brief 将任务生命周期枚举映射为中文状态文本 */
	static FString FormatLifecycleBadge(ECWQuestLifecycle Lifecycle);
};
