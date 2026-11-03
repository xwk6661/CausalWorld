// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "GameplayTagContainer.h"
#include "AIWorldTypes.h"
#include "DeclarativeQuestSubsystem.generated.h"

class UTagMatcher;

/** Predicate node for parsed structured contract DSL */
USTRUCT(BlueprintType)
struct FPredicateNode
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	FGameplayTag VerbTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	FGameplayTag ValueTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	FGameplayTag SubjectScope;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	FGameplayTag ObjectScope;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	bool bAllowAlternative = false;

	// Note: Omit UPROPERTY here to bypass UHT recursive struct limitation
	TArray<FPredicateNode> Children;
};

/** Structured contract DSL for quest entry gates */
USTRUCT(BlueprintType)
struct FStructuredContractDSL
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contract")
	FGameplayTagContainer AllowedIntents;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contract")
	FGameplayTag RequiredPredicateTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contract")
	FGameplayTag TargetRelationScope;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contract")
	FGameplayTag RequiredStateMod;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contract")
	FString RawPredicateDSL;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Contract")
	TArray<FPredicateNode> PredicateTree;
};

/** Candidate quest node in the declarative quest graph */
USTRUCT(BlueprintType)
struct FQuestCandidateNode
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FName NodeID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FName TargetNPCID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FInt32Interval ValidStageRange = FInt32Interval(0, 10);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	EJumpablePolicy JumpablePolicy = EJumpablePolicy::Full;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FName AnchorRewriteDialogueID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FStructuredContractDSL ContractDSL;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FText NodeHintText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	int32 BaseCheckDifficulty = 50;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FGameplayTag CheckSkillTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FGameplayTag BreakthroughConditionTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FName LinkedActionPackageID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	FName DedicatedDialogueID;

	/** P1-6: Default facts automatically injected into WorldSimulation when this node is auto-skipped (Full jump) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestNode")
	TArray<FSemanticEntry> OnSkippedDefaultStateMutation;
};

/**
 * UDeclarativeQuestSubsystem
 * Declarative quest system managing quest graph nodes,
 * preemptive jump transitions (ExecutePreemptiveJump), and state mutations.
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UDeclarativeQuestSubsystem : public UObject
{
	GENERATED_BODY()

public:
	UDeclarativeQuestSubsystem();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QuestState")
	TWeakObjectPtr<class UWorldSimulation> WorldSimulation;

	void Initialize(class UWorldSimulation* InWorldSimulation);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestState")
	FName CurrentActiveNodeID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestState")
	int32 CurrentStage = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestState")
	TMap<FName, FQuestCandidateNode> RegisteredNodes;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QuestState")
	TMap<FName, EQuestNodeState> NodeStates;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "QuestState")
	TMap<FName, FName> OverriddenDialogues;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuestState")
	TArray<FName> LinearNodeOrder;

	void RegisterNode(const FQuestCandidateNode& Node);

	/** Preemptive cross-stage jump arbitration */
	UFUNCTION(BlueprintCallable, Category = "Quest|Transitions")
	bool ExecutePreemptiveJump(FName TargetNodeID, const FRouterOutput& AIOut);

	/** Get candidate nodes applicable for a given NPC */
	TArray<FQuestCandidateNode> GetNodesForNPC(FName NPCID) const;

	/** Query intermediate nodes between current node and target node */
	TArray<FQuestCandidateNode> GetIntermediateNodes(FName StartNodeID, FName TargetNodeID) const;

	bool IsNodeSkipped(FName NodeID) const;
	bool IsNodeActive(FName NodeID) const;
};
