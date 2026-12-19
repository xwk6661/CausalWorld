// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "Core/CWTypes.h"
#include "CWInteractionFlowDispatcher.generated.h"

class UCWSpecialStatsComponent;
class UCWSmartObjectComponent;
class UCWTagMatcher;
class ACWNPCCharacter;
class APawn;
class UWorld;

/** 背包物品使用结算结果（供 HUD / UI 仅承担表现反馈） */
USTRUCT(BlueprintType)
struct FCWInventoryUseResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	bool bHandled = false;

	UPROPERTY(BlueprintReadOnly)
	bool bConsumed = false;

	UPROPERTY(BlueprintReadOnly)
	bool bOpenDocument = false;

	UPROPERTY(BlueprintReadOnly)
	FText DocumentTitle;

	UPROPERTY(BlueprintReadOnly)
	FText DocumentContent;

	UPROPERTY(BlueprintReadOnly)
	bool bShowFloatingHeal = false;

	UPROPERTY(BlueprintReadOnly)
	float HealAmount = 0.0f;

	UPROPERTY(BlueprintReadOnly)
	FVector FloatingLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly)
	FString NotificationMsg;

	UPROPERTY(BlueprintReadOnly)
	FLinearColor NotificationColor = FLinearColor::White;

	UPROPERTY(BlueprintReadOnly)
	float NotificationDuration = 3.5f;
};

/** 活体扒窃结算结果（供 HUD 仅承担弹窗关闭与提示表现） */
USTRUCT(BlueprintType)
struct FCWPickpocketAttemptResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	bool bValidAttempt = false;

	UPROPERTY(BlueprintReadOnly)
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly)
	bool bShouldCloseModal = false;

	UPROPERTY(BlueprintReadOnly)
	FString NotificationMsg;

	UPROPERTY(BlueprintReadOnly)
	FLinearColor NotificationColor = FLinearColor::White;

	UPROPERTY(BlueprintReadOnly)
	FString SecondaryNotificationMsg;

	UPROPERTY(BlueprintReadOnly)
	FLinearColor SecondaryNotificationColor = FLinearColor::White;
};

/**
 * @class UCWInteractionFlowDispatcher
 * @brief 交互流分发器与两拍动作结算中枢（承接背包、顺手牵羊、内容包规则事件与两拍行动）
 */
UCLASS(BlueprintType)
class THECOVERTWEB_API UCWInteractionFlowDispatcher : public UObject
{
	GENERATED_BODY()

public:
	UCWInteractionFlowDispatcher();

	/** @brief 预先测算临界阈值与胜率公式辅助（供 UI/基准验证） */
	UFUNCTION(BlueprintCallable, Category = "CW|Interaction")
	static void PreviewChannel3Odds(
		UCWSpecialStatsComponent* PlayerStats,
		UCWSpecialStatsComponent* NPCStats,
		int32 LeveragePower,
		int32 BaseDifficulty,
		int32 BreakthroughMod,
		int32& OutFinalThreshold,
		int32& OutDeltaNorm,
		float& OutSuccessProbability,
		ECWNegotiationBand& OutBand);

	/**
	 * @brief 执行玩家背包物品消耗或线索阅读业务（经由单写者 WorldSimulation 修改生命与事实，HUD 仅做展示）
	 */
	static FCWInventoryUseResult ExecuteUseInventoryItem(UWorld* World, int32 ItemIndex);

	/**
	 * @brief 执行活体背身扒窃概率掷骰、原子物品转移、悬赏犯罪与守卫联防调度（HUD 仅做通知）
	 */
	static FCWPickpocketAttemptResult ExecutePickpocketAttempt(UWorld* World, ACWNPCCharacter* TargetNPC, int32 ItemIndex);

	/**
	 * @brief 统一承接对白 DSL 派发的世界因果/库存/悬赏/NPC 行为包变更事务
	 */
	static bool HandleDialogueWorldEvent(
		UWorld* World,
		FName EventTag,
		ACWNPCCharacter* SourceNPC,
		APawn* PlayerPawn,
		FName CurrentDialogueNode,
		FString& OutNotificationMsg,
		FLinearColor& OutNotificationColor,
		float& OutNotificationDuration,
		int32 CoinCostOverride = 0);

	/**
	 * @brief 收起/禁用场景物理路障碰撞与显示（门开启或守卫妥协时统一调用）
	 */
	static void RetractSceneBarriers(UWorld* World);

	/** @brief 反向扒窃塞入：潜行状态下将背包道具 Plant 至目标 NPC 随身口袋 */
	static FCWPickpocketAttemptResult ExecutePlantItemAttempt(
		UWorld* World,
		ACWNPCCharacter* TargetNPC,
		int32 PlayerInvIndex);

	/** @brief Two-Beat 抵达目标点后执行 Beat 2 物理真相校验与世界结算 */
	void SettleTwoBeatAction(ACWNPCCharacter* ActingNPC, ECWTwoBeatActionType ActionType, FName TargetID);

	/** @brief 到期触发假木匣验货拆穿检查 */
	void TriggerDecoyBoxInspection(UWorld* World);

	FTimerHandle DecoyInspectTimerHandle;
};
