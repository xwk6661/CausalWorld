// Copyright CausalWorld Project. All Rights Reserved.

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
 * @brief 交互流分发器与三通道交涉 / Step 2 通用 7-Slot 语义仲裁中枢
 *
 * 职责覆盖：
 * - Channel 1 (Native Direct): 原生直觉式交互（日常寒暄、告示阅读，0 AI 模型开销）；
 * - Channel 2 (Attribute Check): SPECIAL 核心属性确定性数值检定（威慑、口才，0 AI 模型开销）；
 * - Channel 3 (Evidence Leverage): 复合筹码施压与三区段临界博弈，及 Step 2 异步 7-Slot 调度与两拍结算。
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UCWInteractionFlowDispatcher : public UObject
{
	GENERATED_BODY()

	friend class UCWSemanticNegotiationService;

public:
	UCWInteractionFlowDispatcher();

	/**
	 * @brief 仲裁并分发一次指定通道的交互请求
	 * @param Channel 交互通道枚举
	 * @param PlayerStats 玩家 SPECIAL 属性组件
	 * @param NPCStats 目标 NPC SPECIAL 属性组件
	 * @param SmartComp 关联的智能对象组件
	 * @param OfferedPayloadID 出示的物品/物证 ID
	 * @param QuestNodeID 关联的任务节点 ID
	 * @param SaveGameSeed 存档随机种子（用于防 S/L 确定性随机）
	 * @param CustomBaseDifficulty 基础交涉难度阈值（DC，默认 60）
	 * @return 交涉回合仲裁结果结构体 FCWNegotiationTurnResult
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|Interaction")
	static FCWNegotiationTurnResult DispatchInteraction(
		ECWInteractionChannel Channel,
		UCWSpecialStatsComponent* PlayerStats,
		UCWSpecialStatsComponent* NPCStats,
		UCWSmartObjectComponent* SmartComp,
		FName OfferedPayloadID,
		FName QuestNodeID,
		int64 SaveGameSeed,
		int32 CustomBaseDifficulty = 60);

	/**
	 * @brief 预先测算 Channel 3 的透明化阈值、净差值与成功胜率，用于 HUD 选项悬浮预览
	 * @param PlayerStats 玩家属性组件
	 * @param NPCStats 目标 NPC 属性组件
	 * @param LeveragePower 出示筹码的杠杆强度
	 * @param BaseDifficulty 基础难度
	 * @param BreakthroughMod 突围修正
	 * @param OutFinalThreshold 输出最终难度阈值
	 * @param OutDeltaNorm 输出净差值
	 * @param OutSuccessProbability 输出胜率概率 (0.0 ~ 1.0)
	 * @param OutBand 输出归属区段 (Green, Stalemate, Red, Floor)
	 */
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
		float& OutNotificationDuration);

	/**
	 * @brief 收起/禁用北门拒马物理路障碰撞与显示（门开启或守卫妥协时统一调用）
	 */
	static void RetractNorthGateBarriers(UWorld* World);

	/**
	 * @brief 实机驱动 UCWAgentMind::RouteInteraction + DeclarativeQuestSubsystem 抢占式跃迁
	 */
	static FCWRouterOutput EvaluateLiveSemanticRoute(
		UWorld* World,
		ACWNPCCharacter* TargetNPC,
		const FGameplayTag& PlayerIntent,
		FName OfferedItemID,
		FString& OutControlledFeedback);

	// ==========================================
	// Step 2 双向反扒窃塞入 + 7-Slot 异步调度 + 后置执行 + Two-Beat 结算
	// ==========================================

	/** @brief 反向扒窃塞入：潜行状态下将背包道具 Plant 至目标 NPC 随身口袋 */
	static FCWPickpocketAttemptResult ExecutePlantItemAttempt(
		UWorld* World,
		ACWNPCCharacter* TargetNPC,
		int32 PlayerInvIndex);

	/** @brief 同步执行通用筹码组合盘提案（经 Post-Gate 门禁与 TextAssembler 输出最终裁决） */
	static FCWPostGateVerdict ExecuteOfferTraySync(
		UWorld* World,
		ACWNPCCharacter* TargetNPC,
		const FCWSemanticQueryContext& RawContext,
		FString& OutControlledDialogue);

	/** @brief 将 PostGateVerdict 落地为世界状态变更、Two-Beat 启动与受控台词组装 */
	static FCWPostGateVerdict ApplyPostGateVerdict(
		UWorld* World,
		ACWNPCCharacter* TargetNPC,
		const FCWSemanticQueryContext& Context,
		const FCWPostGateVerdict& Verdict,
		FString& OutControlledDialogue,
		const FString& InPolishedDialogueOverride = FString());

	/** @brief 异步提交通用筹码组合盘请求（含 Beat 0 沉吟与 Esc 中途取消保护） */
	FGuid SubmitOfferTrayAsync(
		UWorld* World,
		ACWNPCCharacter* TargetNPC,
		const FCWSemanticQueryContext& RawContext,
		TFunction<void(const FCWPostGateVerdict&, const FString&)> OnResolved);

	/** @brief 取消挂起中的异步语义路由请求并终止 Beat 0 沉吟 */
	void CancelPendingOfferTray(ACWNPCCharacter* TargetNPC);

	/** @brief Two-Beat 抵达目标点后执行 Beat 2 物理真相校验与世界结算 */
	void SettleTwoBeatAction(ACWNPCCharacter* ActingNPC, ECWWorldVerb Verb, FName TargetID);

	/** @brief 立即触发或到期处理商队多恩诱饵校验计时器 (TC-07 45秒后识别空木匣翻脸) */
	void TriggerDecoyBoxInspection(UWorld* World);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Step2")
	FGuid PendingSemanticRequestId;

	UPROPERTY()
	TWeakObjectPtr<ACWNPCCharacter> PendingTargetNPC;

	FTimerHandle DecoyInspectTimerHandle;
};
