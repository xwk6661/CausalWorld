// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "AIWorldTypes.h"
#include "InteractionFlowDispatcher.generated.h"

class USpecialStatsComponent;
class UAIWorldSmartObjectComponent;
class UTagMatcher;

/**
 * UInteractionFlowDispatcher
 * Implements Architecture §2.3: Three-channel interaction routing and negotiation arbitrator.
 * Channel 1: Native deterministic / routine interaction (0 AI overhead)
 * Channel 2: SPECIAL attribute numeric check (0 AI overhead)
 * Channel 3: Composite leverage & 3-zone critical negotiation game
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UInteractionFlowDispatcher : public UObject
{
	GENERATED_BODY()

public:
	UInteractionFlowDispatcher();

	/**
	 * Dispatches an interaction through the specified channel.
	 */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Interaction")
	static FNegotiationTurnResult DispatchInteraction(
		EInteractionChannel Channel,
		USpecialStatsComponent* PlayerStats,
		USpecialStatsComponent* NPCStats,
		UAIWorldSmartObjectComponent* SmartComp,
		FName OfferedPayloadID,
		FName QuestNodeID,
		int64 SaveGameSeed,
		int32 CustomBaseDifficulty = 60);

	/**
	 * Pre-calculates transparent threshold, delta, and success probability for Channel 3 UI preview.
	 */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Interaction")
	static void PreviewChannel3Odds(
		USpecialStatsComponent* PlayerStats,
		USpecialStatsComponent* NPCStats,
		int32 LeveragePower,
		int32 BaseDifficulty,
		int32 BreakthroughMod,
		int32& OutFinalThreshold,
		int32& OutDeltaNorm,
		float& OutSuccessProbability,
		ENegotiationBand& OutBand);
};
