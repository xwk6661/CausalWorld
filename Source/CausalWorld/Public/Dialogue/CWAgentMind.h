// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "GameplayTagContainer.h"
#include "Core/CWTypes.h"
#include "Simulation/Quest/CWDeclarativeQuestSubsystem.h"
#include "CWAgentMind.generated.h"

class UCWSpecialStatsComponent;
class UCWTagMatcher;
class UCWDeclarativeQuestSubsystem;
class UCWWorldState;

/**
 * @class UCWAgentMind
 * @brief NPC 推理与意图路由中枢
 *
 * 承担因果世界与 AI 接入的核心桥梁职责：
 * 1. 0 开销原生前置判定：优先通过 UCWTagMatcher 验证语义载荷与目标合同的等价闭包，无交集时 0 AI 成本直接 Reject；
 * 2. 5-Slot 语义微图契约：将上下文组装为标准化去具象化 DSL，支持 M-0.5 确定性基准推演与本地 0.5B 小模型解析；
 *    - [T:ECWTier] 分级评定（DECISIVE, LEVERAGE, PARTIAL, REJECT）；
 *    - [M:Alias] 任务候选图谱节点映射（N1, N2, STAY）；
 *    - [E:ECWEmotion] 心理情绪状态机变化（RAGE, ALERT, SUSPICIOUS, PANIC, CALM）；
 *    - [F:ECWFeedback] 结构化反馈码（FB_01 ~ FB_05, FB_WRONG_NPC）；
 *    - [G:ECWGapReason] 证据链缺口原因（MISS_AUTH_SEAL, REASON_RANK_FEAR 等）；
 * 3. A+B+C 受控台词拼装：驱动（A:姿态前缀 + B:双轨事实核心 + C:会话级抑制语尾），杜绝幻觉。
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UCWAgentMind : public UObject
{
	GENERATED_BODY()

public:
	UCWAgentMind();

	/** @brief 语义标签匹配器指针（0 成本闭包交集比对） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mind")
	TObjectPtr<UCWTagMatcher> TagMatcher;

	/** @brief 初始化推理中枢，注入标签匹配器 */
	void Initialize(UCWTagMatcher* InMatcher);

	/**
	 * @brief 组装 5 段式去具象化微图 DSL 字符串（遵循 TDD §3.2 规范）
	 * @param QuestStage 当前任务所处阶段
	 * @param NPCRole NPC 身份职能角色
	 * @param NPCGoal NPC 核心动机与防卫目标
	 * @param WorldFacts 世界记忆事实库
	 * @param PlayerIntent 玩家动作意图标签
	 * @param Payloads 玩家出示的物理/口头事实载荷
	 * @param CandidateNodes 任务前置候选收束节点
	 */
	static FString AssembleMicrographDSL(
		const FString& QuestStage,
		const FString& NPCRole,
		const FString& NPCGoal,
		const FString& WorldFacts,
		const FGameplayTag& PlayerIntent,
		const TArray<FCWSemanticEntry>& Payloads,
		const TArray<FCWQuestCandidateNode>& CandidateNodes);

	/**
	 * @brief 路由语义交互请求
	 * @details 优先执行 UCWTagMatcher 快速拒绝门控，命中后依基准规范进行 5-Slot 状态派发
	 * @param TargetNPC 目标 NPC 的属性组件指针
	 * @param PlayerIntent 玩家交互意图
	 * @param Payloads 出示物证与言语载荷列表
	 * @param Candidates 任务候选收束节点列表
	 * @param WorldState 世界真理源只读指针
	 * @return 5-Slot 结构化路由结果
	 */
	FCWRouterOutput RouteInteraction(
		const UCWSpecialStatsComponent* TargetNPC,
		const FGameplayTag& PlayerIntent,
		const TArray<FCWSemanticEntry>& Payloads,
		const TArray<FCWQuestCandidateNode>& Candidates,
		const UCWWorldState* WorldState);

	/**
	 * @brief 组装 A+B+C 受控反馈文本（遵循 TDD §3.1 规范）
	 * @param AIOut 5-Slot 路由决策结构
	 * @param PrimaryPayload 主物证或核心事实载荷
	 * @param TargetNode 目标任务节点
	 * @param NPCComp NPC 属性组件（用于维护会话级语尾冷却状态）
	 */
	static FString AssembleControlledFeedback(
		const FCWRouterOutput& AIOut,
		const FCWSemanticEntry& PrimaryPayload,
		const FCWQuestCandidateNode& TargetNode,
		UCWSpecialStatsComponent* NPCComp);

	/**
	 * @brief 从原始 5-Slot 字符串中解析出结构化 FCWRouterOutput
	 * @param InStr 形如 "[T:DECISIVE][M:N1][E:RAGE][F:FB_01][G:NONE]" 的字符串
	 * @param OutResult 输出的路由结果结构
	 * @return 是否成功提取所有 5 个槽位
	 */
	static bool Parse5SlotString(const FString& InStr, FCWRouterOutput& OutResult);

	/**
	 * @brief 从 7-Slot 紧凑字符串中解析结构化 FCWSevenSlotOutput
	 * @param InStr 形如 "[T:DECISIVE][M:Q1_CaseVerdict][E:HOSTILE][F:F_EXPOSE_LIE][R:R_CONTRADICTS_BELIEF][A:Verb.None][X:Item_FakePlagueNote]"
	 * @param OutResult 输出的 7-Slot 结果结构
	 * @return 是否成功提取全部 7 个槽位（[R] 与 [G] 均兼容）
	 */
	static bool Parse7SlotString(const FString& InStr, FCWSevenSlotOutput& OutResult);
};
