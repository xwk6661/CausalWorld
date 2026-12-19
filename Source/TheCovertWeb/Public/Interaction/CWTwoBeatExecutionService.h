// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Core/CWTypes.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "CWTwoBeatExecutionService.generated.h"

class ACWNPCCharacter;
class UWorld;
class UCWInteractionFlowDispatcher;

/**
 * @class UCWTwoBeatExecutionService
 * @brief 通用两拍动作启动、结算、反向栽赃（PlantItem）与延时诱饵拆穿执行服务
 *
 * 作为独立无状态执行服务，承接自然语境对话/任务钩子触发的 Two-Beat 物理走位与查验结算。
 */
UCLASS()
class THECOVERTWEB_API UCWTwoBeatExecutionService : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** @brief 直接启动指定 NPC 的两拍动作（InspectTarget / DispatchMove / EngageHostile），输出 Beat-1 台词 */
	static bool StartTwoBeatActionForNPC(
		UWorld* World,
		ACWNPCCharacter* ActingNPC,
		ECWTwoBeatActionType ActionType,
		FName TargetID,
		FString& OutBeat1Dialogue);

	/** @brief 潜行背身反向栽赃塞物 */
	static FCWPickpocketAttemptResult ExecutePlantItemAttempt(
		UWorld* World,
		ACWNPCCharacter* TargetNPC,
		int32 PlayerInvIndex);

	/** @brief Two-Beat 抵达目标点后执行 Beat 2 物理真相校验与世界结算 */
	static void SettleTwoBeatAction(
		UCWInteractionFlowDispatcher* Dispatcher,
		ACWNPCCharacter* ActingNPC,
		ECWTwoBeatActionType ActionType,
		FName TargetID);

	/** @brief 到期触发假木匣验货拆穿检查 */
	static void TriggerDecoyBoxInspection(
		UCWInteractionFlowDispatcher* Dispatcher,
		UWorld* World);
};
