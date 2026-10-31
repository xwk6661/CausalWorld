// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "GameplayTagContainer.h"
#include "AIWorldTypes.h"
#include "TagMatcher.generated.h"

/** Equivalence rule representing compound tag equivalents (e.g. Bloodstained Personal Gear == Dead) */
USTRUCT(BlueprintType)
struct FEquivalenceRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equivalence")
	FGameplayTagContainer RequiredInputTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equivalence")
	FGameplayTag EquivalentOutputTag;
};

/**
 * UTagMatcher
 * Pure C++ deterministic tag matcher and equivalence resolver.
 * Handles single-tag queries, equivalence closures, and no-overlap short-circuiting (0 AI cost).
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UTagMatcher : public UObject
{
	GENERATED_BODY()

public:
	UTagMatcher();

	void InitializeDefaultRules();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TagMatcher")
	TArray<FEquivalenceRule> EquivalenceRules;

	void AddEquivalenceRule(const FGameplayTagContainer& InputTags, const FGameplayTag& EquivalentTag);

	/** Check whether Payload tags have any intersection with Candidate node / NPC tags */
	bool HasOverlap(const FSemanticEntry& Payload, const FGameplayTagContainer& TargetTags) const;

	/** Expand semantic entry tags through equivalence rules */
	FGameplayTagContainer ExpandTagsWithEquivalence(const FSemanticEntry& Payload) const;

	/** Fast match checking whether entry satisfies a required predicate */
	bool MatchesRequirement(const FSemanticEntry& Payload, const FGameplayTag& RequiredTag) const;
};
