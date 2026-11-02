// Copyright AIWorld Project. All Rights Reserved.

#include "TagMatcher.h"

UTagMatcher::UTagMatcher()
{
}

void UTagMatcher::InitializeDefaultRules()
{
	EquivalenceRules.Empty();

	// Default Equivalence Rule: Bloodstained personal item == target eliminated
	FGameplayTagContainer BloodGear;
	BloodGear.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Cat.Gear.Personal_Unique")));
	BloodGear.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Mod.State_Bloodstained")));
	AddEquivalenceRule(BloodGear, FGameplayTag::RequestGameplayTag(TEXT("Act.Combat.Eliminated")));
}

void UTagMatcher::AddEquivalenceRule(const FGameplayTagContainer& InputTags, const FGameplayTag& EquivalentTag)
{
	FEquivalenceRule Rule;
	Rule.RequiredInputTags = InputTags;
	Rule.EquivalentOutputTag = EquivalentTag;
	EquivalenceRules.Add(Rule);
}

FGameplayTagContainer UTagMatcher::ExpandTagsWithEquivalence(const FSemanticEntry& Payload) const
{
	FGameplayTagContainer Container;
	Container.AppendTags(Payload.NativeFuncTags);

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

	// Apply Equivalence rules
	for (const FEquivalenceRule& Rule : EquivalenceRules)
	{
		if (Container.HasAll(Rule.RequiredInputTags))
		{
			Container.AddTag(Rule.EquivalentOutputTag);
		}
	}

	return Container;
}

bool UTagMatcher::HasOverlap(const FSemanticEntry& Payload, const FGameplayTagContainer& TargetTags) const
{
	FGameplayTagContainer Expanded = ExpandTagsWithEquivalence(Payload);
	return Expanded.HasAny(TargetTags);
}

bool UTagMatcher::MatchesRequirement(const FSemanticEntry& Payload, const FGameplayTag& RequiredTag) const
{
	FGameplayTagContainer Expanded = ExpandTagsWithEquivalence(Payload);
	return Expanded.HasTag(RequiredTag);
}
