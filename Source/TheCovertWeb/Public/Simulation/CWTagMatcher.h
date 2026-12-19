// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "GameplayTagContainer.h"
#include "Core/CWTypes.h"
#include "CWTagMatcher.generated.h"

/**
 * 复合标签等价映射规则 (Compound tag equivalence rule)
 * 允许由多个组合标签推导出一个宏观事实标签（例如：专属私人物品 + 沾染血迹 == 目标已被击杀消除）。
 */
USTRUCT(BlueprintType)
struct FCWEquivalenceRule
{
	GENERATED_BODY()

	/** 触发等价推导的前置必要输入标签容器 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equivalence")
	FGameplayTagContainer RequiredInputTags;

	/** 满足前置条件后自动派生导出的等价因果标签 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equivalence")
	FGameplayTag EquivalentOutputTag;
};

/**
 * UCWTagMatcher
 * 确定性标签匹配与等价闭包解析器（纯 C++ 运行时，0 AI 开销）。
 * 
 * 核心职能：
 * 1. 负责执行单标签匹配、层次树继承判定（Parent-Child GameplayTag Matching）；
 * 2. 基于规则库执行等价语义闭包展开（Equivalence Closure Expansion）；
 * 3. 快速重叠判定（Overlap Test），无交集时立即短路驳回，彻底规避无意义的大模型调用。
 */
UCLASS(BlueprintType)
class THECOVERTWEB_API UCWTagMatcher : public UObject
{
	GENERATED_BODY()

public:
	UCWTagMatcher();

	/** 初始化系统内置的默认等价规则（如血衣证明死亡） */
	void InitializeDefaultRules();

	/** 注册生效的等价规则清单 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TagMatcher")
	TArray<FCWEquivalenceRule> EquivalenceRules;

	/** 动态追加一条等价推导规则 */
	void AddEquivalenceRule(const FGameplayTagContainer& InputTags, const FGameplayTag& EquivalentTag);

	/**
	 * 快速判定语义条目（道具/线索）是否与目标节点/NPC关注标签存在交集
	 * @param Payload    玩家呈递的语义载荷
	 * @param TargetTags 目标对象关心的标签集合
	 * @return 存在任何交集返回 true；无交集时可立即短路拦截
	 */
	bool HasOverlap(const FCWSemanticEntry& Payload, const FGameplayTagContainer& TargetTags) const;

	/**
	 * 基于等价规则库展开语义条目的全量标签闭包
	 * @param Payload 原始语义条目
	 * @return 展开后的全量标签容器（包含原子元组派生标签与规则推导标签）
	 */
	FGameplayTagContainer ExpandTagsWithEquivalence(const FCWSemanticEntry& Payload) const;

	/**
	 * 判定语义条目是否精准满足前置谓词标签的要求（支持 GameplayTag 继承）
	 * @param Payload     玩家呈递的语义载荷
	 * @param RequiredTag 所需的前置谓词标签
	 * @return 满足要求返回 true
	 */
	bool MatchesRequirement(const FCWSemanticEntry& Payload, const FGameplayTag& RequiredTag) const;
};
