// Copyright TheCovertWeb Project. All Rights Reserved.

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
class THECOVERTWEB_API UCWHUDQuestLogOverlay : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** @brief 将任务目标状态枚举映射为中文角标文本 */
	static FString FormatObjectiveStateBadge(ECWQuestObjectiveState State);

	/** @brief 将任务生命周期枚举映射为中文状态文本 */
	static FString FormatLifecycleBadge(ECWQuestLifecycle Lifecycle);
};
