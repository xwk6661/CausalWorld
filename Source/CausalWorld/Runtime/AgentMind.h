// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "GameplayTagContainer.h"
#include "AIWorldTypes.h"
#include "DeclarativeQuestSubsystem.h"
#include "AgentMind.generated.h"

class USpecialStatsComponent;
class UTagMatcher;
class UDeclarativeQuestSubsystem;
class UWorldState;

/**
 * UAgentMind
 * NPC reasoning and routing layer.
 * Implements M-0.5 deterministic 5-slot routing, A+B+C controlled dialogue assembly,
 * and integration with quest and behaviour dispatchers.
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UAgentMind : public UObject
{
	GENERATED_BODY()

public:
	UAgentMind();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mind")
	UTagMatcher* TagMatcher;

	void Initialize(UTagMatcher* InMatcher);

	/** Assemble 5-segment de-lexicalized micrograph DSL string (TDD §3.2) */
	static FString AssembleMicrographDSL(
		const FString& QuestStage,
		const FString& NPCRole,
		const FString& NPCGoal,
		const FString& WorldFacts,
		const FGameplayTag& PlayerIntent,
		const TArray<FSemanticEntry>& Payloads,
		const TArray<FQuestCandidateNode>& CandidateNodes);

	/**
	 * Route semantic interaction
	 * First checks UTagMatcher (0 AI cost), then routes through 5-slot protocol.
	 */
	FRouterOutput RouteInteraction(
		const USpecialStatsComponent* TargetNPC,
		const FGameplayTag& PlayerIntent,
		const TArray<FSemanticEntry>& Payloads,
		const TArray<FQuestCandidateNode>& Candidates,
		const UWorldState* WorldState);

	/** Assemble A+B+C controlled feedback text (TDD §3.1) */
	static FString AssembleControlledFeedback(
		const FRouterOutput& AIOut,
		const FSemanticEntry& PrimaryPayload,
		const FQuestCandidateNode& TargetNode,
		USpecialStatsComponent* NPCComp);

	/** Parse raw 5-slot string into structured FRouterOutput */
	static bool Parse5SlotString(const FString& InStr, FRouterOutput& OutResult);
};
