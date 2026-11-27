// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "GameplayTagContainer.h"
#include "Core/CWTypes.h"
#include "CWDeclarativeQuestSubsystem.generated.h"

class UCWTagMatcher;

/**
 * @struct FCWPredicateNode
 * @brief 结构化合同 DSL 谓词树节点
 *
 * 支撑谓词逻辑与同义闭包展开，不依赖单一硬编码字符串：
 * - VerbTag: 谓词动词标签（如 Act.Combat.Eliminated）；
 * - ValueTag: 目标状态值标签（如 Mod.Verified）；
 * - SubjectScope / ObjectScope: 主体与客体作用域限定；
 * - bAllowAlternative: 是否允许基于同义语义树的代用方案。
 */
USTRUCT(BlueprintType)
struct FCWPredicateNode
{
	GENERATED_BODY()

	/** @brief 动作谓词核心标签 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	FGameplayTag VerbTag;

	/** @brief 状态目标值标签 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	FGameplayTag ValueTag;

	/** @brief 主体作用域标签 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	FGameplayTag SubjectScope;

	/** @brief 客体作用域标签 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	FGameplayTag ObjectScope;

	/** @brief 是否允许同义或上位替代载荷 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	bool bAllowAlternative = false;

	/** @brief 子谓词节点列表（省略 UPROPERTY 以规避 UHT 递归结构体限制） */
	TArray<FCWPredicateNode> Children;
};

/**
 * @struct FCWStructuredContractDSL
 * @brief 任务前置准入准出契约 DSL 结构体
 *
 * 定义进入任务收束节点所需的声明式条件：
 * - AllowedIntents: 允许触发此节点的意图集合（如 Intent.Accuse, Intent.Substitute）；
 * - RequiredPredicateTag: 必须满足的先验动作标签；
 * - TargetRelationScope: 目标关系域限制；
 * - RequiredStateMod: 必须具备的状态修饰符（如 Mod.Signed_Original, Mod.Verified）；
 * - RawPredicateDSL: 去具象化原始文本表达式（供 5-Slot 微图解析）。
 */
USTRUCT(BlueprintType)
struct FCWStructuredContractDSL
{
	GENERATED_BODY()

	/** @brief 允许的意图标签容器 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contract")
	FGameplayTagContainer AllowedIntents;

	/** @brief 必须满足的核心动作谓词 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contract")
	FGameplayTag RequiredPredicateTag;

	/** @brief 目标关系域 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contract")
	FGameplayTag TargetRelationScope;

	/** @brief 必须具备的状态修饰词 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contract")
	FGameplayTag RequiredStateMod;

	/** @brief 原始 DSL 声明文本 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contract")
	FString RawPredicateDSL;

	/** @brief 解析生成的谓词节点树 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Contract")
	TArray<FCWPredicateNode> PredicateTree;
};

/**
 * @struct FCWQuestCandidateNode
 * @brief 声明式任务图谱中的候选节点
 *
 * 承载抢占式跳步收束逻辑 (Preemptive Jump Arbitration)：
 * - NodeID: 节点唯一名；
 * - TargetNPCID: 关联的主责 NPC；
 * - JumpablePolicy: 跳步策略（Full: 干净跳过并自动补全默认事实；Partial: 转化为追赶补述叙事锚点；Forbidden: 剧情危机锚点，严禁越级跨越）；
 * - OnSkippedDefaultStateMutation: 节点被自动跳过时，由单写者模拟器注入的世界默认事实（规避因果悬空依赖）。
 */
USTRUCT(BlueprintType)
struct FCWQuestCandidateNode
{
	GENERATED_BODY()

	/** @brief 节点唯一命名标识 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FName NodeID;

	/** @brief 关联的目标 NPC 标识（若为 Any 或 None 则代表全局开放） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FName TargetNPCID;

	/** @brief 有效激活的阶段跨度区间 [MinStage, MaxStage] */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FInt32Interval ValidStageRange = FInt32Interval(0, 10);

	/** @brief 抢占式跳步处理策略 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	ECWJumpablePolicy JumpablePolicy = ECWJumpablePolicy::Full;

	/** @brief 转化为叙事追赶补述时的重写对白 ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FName AnchorRewriteDialogueID;

	/** @brief 准入结构化契约 DSL */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FCWStructuredContractDSL ContractDSL;

	/** @brief 任务日志与提示文本 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FText NodeHintText;

	/** @brief 基础检定难度阈值（DC，默认 50） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	int32 BaseCheckDifficulty = 50;

	/** @brief 关联检定的技能标签（如 Skill.Speech） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FGameplayTag CheckSkillTag;

	/** @brief 突围成功条件标签 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FGameplayTag BreakthroughConditionTag;

	/** @brief 关联的 NPC 响应行为包 ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FName LinkedActionPackageID;

	/** @brief 节点专属专属对白脚本 ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FName DedicatedDialogueID;

	/** @brief 当该节点被全跳过 (Full Jump) 时，自动向 WorldSimulation 注入的保底状态突变事实（杜绝悬空断链） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	TArray<FCWSemanticEntry> OnSkippedDefaultStateMutation;
};

/**
 * @class UCWDeclarativeQuestSubsystem
 * @brief 声明式任务图谱与抢占式跳步收束子系统
 *
 * 遵循《系统架构总纲》与 TDD 规约：
 * 1. 声明式节点注册：将任务分解为具有契约约束的有向图；
 * 2. 抢占式跨阶段跳跃仲裁 (ExecutePreemptiveJump)：
 *    - 扫描中途节点是否存在 Forbidden 叙事危机锚点（若存在则打断跳步并停驻在此）；
 *    - 对 Full 节点执行清洁跳过并注入 OnSkippedDefaultStateMutation；
 *    - 对 Partial 节点保留追赶补述叙事锚点 (Active_PendingNarrativeCatchup)；
 * 3. 单写者契约安全：所有跳步带来的世界状态变更均派发至 UCWWorldSimulation。
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UCWDeclarativeQuestSubsystem : public UObject
{
	GENERATED_BODY()

public:
	UCWDeclarativeQuestSubsystem();

	/** @brief 单写者世界模拟器弱引用 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QuestState")
	TWeakObjectPtr<class UCWWorldSimulation> WorldSimulation;

	/** @brief 注入初始化世界模拟器引用 */
	void Initialize(class UCWWorldSimulation* InWorldSimulation);

	/** @brief 当前活跃的任务节点 ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestState")
	FName CurrentActiveNodeID;

	/** @brief 当前任务主线阶段号 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestState")
	int32 CurrentStage = 0;

	/** @brief 已注册的任务节点字典表 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestState")
	TMap<FName, FCWQuestCandidateNode> RegisteredNodes;

	/** @brief 各任务节点的当前生命周期状态 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QuestState")
	TMap<FName, ECWQuestNodeState> NodeStates;

	/** @brief 追赶补述重写的对白脚本映射表 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QuestState")
	TMap<FName, FName> OverriddenDialogues;

	/** @brief 线性主线节点标准顺序列表 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestState")
	TArray<FName> LinearNodeOrder;

	/** @brief 向图谱注册一个新的任务候选节点 */
	void RegisterNode(const FCWQuestCandidateNode& Node);

	/**
	 * @brief 执行抢占式跳步跃迁仲裁
	 * @param TargetNodeID 目标跳步目标节点
	 * @param AIOut 5-Slot 智能体决策输出
	 * @return 若跳步成功转入目标节点返回 true；若被 Forbidden 叙事危机锚点阻截则返回 false
	 */
	UFUNCTION(BlueprintCallable, Category = "Quest|Transitions")
	bool ExecutePreemptiveJump(FName TargetNodeID, const FCWRouterOutput& AIOut);

	/** @brief 获取指定 NPC 在当前阶段适用的候选节点列表 */
	TArray<FCWQuestCandidateNode> GetNodesForNPC(FName NPCID) const;

	/** @brief 查询两个节点之间的所有线性中途节点 */
	TArray<FCWQuestCandidateNode> GetIntermediateNodes(FName StartNodeID, FName TargetNodeID) const;

	/** @brief 判定指定节点是否已被标记为跳过办结 */
	bool IsNodeSkipped(FName NodeID) const;

	/** @brief 判定指定节点是否处于活跃执行或追赶状态 */
	bool IsNodeActive(FName NodeID) const;
};
