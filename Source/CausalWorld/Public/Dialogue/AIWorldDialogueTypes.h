// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "AIWorldTypes.h"
#include "AIWorldDialogueTypes.generated.h"

class AAIWorldNPCCharacter;
class APawn;
class USpecialStatsComponent;

/**
 * FDialogueChoice
 * A branching decision item presented to the player under a dialogue node.
 * Supports conditions (items, SPECIAL stats), interaction channels, and event side-effects.
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FDialogueChoice
{
	GENERATED_BODY()

	/** Unique choice identifier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FName ChoiceID = NAME_None;

	/** Display text on the choice button (e.g. "【凭证出示】出示领主银质烛台") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FText ChoiceText;

	/** Target node ID to transition to when selected */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FName TargetNodeID = NAME_None;

	/** Associated channel (Channel 1: Routine, Channel 2: Stat Check, Channel 3: Evidence Leverage) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	EInteractionChannel Channel = EInteractionChannel::Channel1_NativeDirect;

	/** Optional required inventory ItemID in Player_Inventory to select this option */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FName RequiredItemID = NAME_None;

	/** Optional required minimum stat value (e.g. Strength >= 6) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	int32 RequiredMinStatValue = 0;

	/** Attribute name for the required check ("Strength", "Charisma", "Agility", "Speech") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FName RequiredStatName = NAME_None;

	/** Event tag to emit upon selection (e.g. "Act.Gate.Open", "Quest.Stage.Cleared") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FName EventOnSelect = NAME_None;

	/** If true, this option can only be taken once per session or lifetime */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	bool bOneShot = false;

	/** If true, selecting this option directly closes the dialogue modal */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	bool bIsExit = false;
};

/**
 * FDialogueNode
 * Represents an atomic conversation step (Speaker Line with optional choices).
 * Seamlessly integrates the A+B+C segmented dialogue model (A: Attitude Prefix, B: Core, C: Tail).
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FDialogueNode
{
	GENERATED_BODY()

	/** Unique node identifier within the script (e.g. "Greeting", "ExplainMartialLaw") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FName NodeID = NAME_None;

	/** Speaker display name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FText SpeakerName;

	/** Segment A: NPC Emotional attitude posture */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	EEmotion Emotion = EEmotion::Calm;

	/** Custom attitude prefix override. If empty, auto-derived from Emotion via A+B+C rules */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FString CustomAttitudePrefix;

	/** Segment B: Core dialogue / narrative text */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FText DialogueText;

	/** Segment C: Personality tail remark */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FText TailText;

	/** List of choices available when this node is active */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	TArray<FDialogueChoice> Choices;

	/** If true, this node represents a conversation terminus (shows close button or [E]/[Esc] hint) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	bool bIsExitNode = false;

	/** Optional event to emit automatically when this node is entered */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FName EventOnEnter = NAME_None;

	/** Assemble the complete text adhering to the A+B+C segmented paradigm */
	FString GetFullDialogueText(bool bIncludeTail = true) const;

	/** Get segment A posture prefix string based on Emotion or Custom prefix */
	FString GetAttitudePrefixA() const;
};

/**
 * UDialogueScriptAsset
 * Holds parsed dialogue nodes loaded from an external script (.dialogue or .sud file).
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UDialogueScriptAsset : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName ScriptID;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName DefaultStartNodeID = FName(TEXT("Greeting"));

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TMap<FName, FDialogueNode> Nodes;

	/** Loads and parses a dialogue script from an absolute or relative project file path */
	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool LoadFromFile(const FString& FilePath);

	/** Parses a script from raw string contents (SUDS-like syntax) */
	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool ParseScriptText(const FString& ScriptContent);

	/** Look up a node by ID */
	const FDialogueNode* FindNode(FName NodeID) const;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDialogueNodeChanged, const FDialogueNode&, CurrentNode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDialogueSessionEnded);

/**
 * UDialogueSession
 * Runtime stateful execution machine for an active conversation.
 * Manages node transitions, choices, conditional evaluations, single-writer events, and refreshing.
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UDialogueSession : public UObject
{
	GENERATED_BODY()

public:
	UDialogueSession();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	TObjectPtr<UDialogueScriptAsset> ActiveScript;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	FName CurrentNodeID;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	TSet<FName> ChoicesTaken;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	bool bIsEnded;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	bool bPlayedTailInSession;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	FString LastPlayedTailText;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	int32 TailCooldownTurns = 0;

	UPROPERTY(BlueprintAssignable, Category = "Dialogue|Runtime")
	FOnDialogueNodeChanged OnNodeChanged;

	UPROPERTY(BlueprintAssignable, Category = "Dialogue|Runtime")
	FOnDialogueSessionEnded OnSessionEnded;

	/** Initializes and starts dialogue from a given entry point */
	UFUNCTION(BlueprintCallable, Category = "Dialogue|Runtime")
	void StartSession(
		UDialogueScriptAsset* InScript,
		FName EntryNodeID,
		AAIWorldNPCCharacter* InNPC,
		APawn* InPlayer);

	/** Checks if a specific choice is selectable based on player inventory and stats */
	UFUNCTION(BlueprintPure, Category = "Dialogue|Runtime")
	bool CanChooseOption(const FDialogueChoice& Choice, FString& OutDisabledReason) const;

	/** Selects a choice by index and advances the state machine */
	UFUNCTION(BlueprintCallable, Category = "Dialogue|Runtime")
	bool ChooseOption(int32 OptionIndex);

	/** Get current active node */
	const FDialogueNode* GetCurrentNode() const;

	/** Get list of currently valid/visible choices */
	TArray<FDialogueChoice> GetAvailableChoices() const;

	/** Get the assembled A+B+C text of the active node */
	UFUNCTION(BlueprintPure, Category = "Dialogue|Runtime")
	FString GetCurrentDialogueFullText() const;

	/** Terminates current session */
	UFUNCTION(BlueprintCallable, Category = "Dialogue|Runtime")
	void EndSession();

private:
	TWeakObjectPtr<AAIWorldNPCCharacter> CachedNPC;
	TWeakObjectPtr<APawn> CachedPlayer;

	void AdvanceToNode(FName NextNodeID);
	void DispatchEvent(FName EventTag);
};
