// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "GameplayTagContainer.h"
#include "AIWorldTypes.h"
#include "PreemptiveFactTracker.generated.h"

class USpecialStatsComponent;

/**
 * UPreemptiveFactTracker
 * Implements Module 3 §3.4: Captures stealth, combat, and theft events during exploration,
 * automatically synthesizing 5D atomic FSemanticEntry world facts for leverage negotiation.
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UPreemptiveFactTracker : public UObject
{
	GENERATED_BODY()

public:
	UPreemptiveFactTracker();

	/** Synthesize a structured 5D atomic WorldFact semantic entry */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|PreemptiveFacts")
	static FSemanticEntry SynthesizeFact(
		FName FactID,
		const FText& DisplayName,
		const FGameplayTag& CategoryTag,
		FName SubjectID,
		const FGameplayTag& ActionTag,
		FName ObjectID,
		const FGameplayTag& StateOrAuthTag,
		int32 LeveragePower = 25);

	/** Registers an illicit theft fact when player steals owned property */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|PreemptiveFacts")
	static FSemanticEntry CaptureTheftFact(
		USpecialStatsComponent* PlayerStats,
		FName ItemID,
		FName OriginalOwnerID);

	/** Registers an elimination / clear fact when a bandit or target is neutralized */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|PreemptiveFacts")
	static FSemanticEntry CaptureEliminationFact(
		USpecialStatsComponent* PlayerStats,
		FName TargetEntityID,
		const FText& TargetName);

	/** Registers a stealth break-in / safe unlock fact */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|PreemptiveFacts")
	static FSemanticEntry CaptureBreakInFact(
		USpecialStatsComponent* PlayerStats,
		FName ContainerID,
		const FText& ContainerName);
};
