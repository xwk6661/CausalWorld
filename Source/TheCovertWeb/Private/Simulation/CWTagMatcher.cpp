// Copyright TheCovertWeb Project. All Rights Reserved.

#include "Simulation/CWTagMatcher.h"

UCWTagMatcher::UCWTagMatcher()
{
}

void UCWTagMatcher::InitializeDefaultRules()
{
	EquivalenceRules.Empty();

	// 注册默认等价规则：专属私人物品 + 沾染血迹 == 目标已被击杀消除 (Act.Combat.Eliminated)
	FGameplayTagContainer BloodGear;
	BloodGear.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Cat.Gear.Personal_Unique")));
	BloodGear.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Mod.State_Bloodstained")));
	AddEquivalenceRule(BloodGear, FGameplayTag::RequestGameplayTag(TEXT("Act.Combat.Eliminated")));
}

void UCWTagMatcher::AddEquivalenceRule(const FGameplayTagContainer& InputTags, const FGameplayTag& EquivalentTag)
{
	FCWEquivalenceRule Rule;
	Rule.RequiredInputTags = InputTags;
	Rule.EquivalentOutputTag = EquivalentTag;
	EquivalenceRules.Add(Rule);
}

FGameplayTagContainer UCWTagMatcher::ExpandTagsWithEquivalence(const FCWSemanticEntry& Payload) const
{
	FGameplayTagContainer Container;
	// 1. 继承条目原生功能标签
	Container.AppendTags(Payload.NativeFuncTags);

	// 2. 融入 5 维原子元组中的细粒度标签
	if (Payload.AtomicTuple.CategoryTag.IsValid())
	{
		Container.AddTag(Payload.AtomicTuple.CategoryTag);
	}
	if (Payload.AtomicTuple.ActionOrEffectTag.IsValid())
	{
		Container.AddTag(Payload.AtomicTuple.ActionOrEffectTag);
	}
	if (Payload.AtomicTuple.StateOrAuthTag.IsValid())
	{
		Container.AddTag(Payload.AtomicTuple.StateOrAuthTag);
	}

	// 3. 应用等价规则库进行闭包展开推导（不动点迭代，支持传递闭包 A=>B=>C）
	bool bAddedNewTag = true;
	int32 IterationCount = 0;
	const int32 MaxIterations = 16;
	while (bAddedNewTag && IterationCount < MaxIterations)
	{
		bAddedNewTag = false;
		IterationCount++;
		for (const FCWEquivalenceRule& Rule : EquivalenceRules)
		{
			if (Container.HasAll(Rule.RequiredInputTags))
			{
				if (!Container.HasTagExact(Rule.EquivalentOutputTag))
				{
					Container.AddTag(Rule.EquivalentOutputTag);
					bAddedNewTag = true;
				}
			}
		}
	}

	return Container;
}

bool UCWTagMatcher::HasOverlap(const FCWSemanticEntry& Payload, const FGameplayTagContainer& TargetTags) const
{
	FGameplayTagContainer Expanded = ExpandTagsWithEquivalence(Payload);
	// 只要存在任意交集标签即返回 true
	return Expanded.HasAny(TargetTags);
}

bool UCWTagMatcher::MatchesRequirement(const FCWSemanticEntry& Payload, const FGameplayTag& RequiredTag) const
{
	FGameplayTagContainer Expanded = ExpandTagsWithEquivalence(Payload);
	// 利用 GameplayTag 原生层级树判定（父标签可匹配子标签）
	return Expanded.HasTag(RequiredTag);
}
