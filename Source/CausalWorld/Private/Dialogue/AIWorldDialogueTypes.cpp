// Copyright AIWorld Project. All Rights Reserved.

#include "AIWorldDialogueTypes.h"
#include "SpecialStatsComponent.h"
#include "WorldState.h"
#include "WorldSimulation.h"
#include "Character/AIWorldNPCCharacter.h"
#include "Framework/AIWorldGameModeBase.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "AIWorldLog.h"

FString FDialogueNode::GetAttitudePrefixA() const
{
	if (!CustomAttitudePrefix.IsEmpty())
	{
		return CustomAttitudePrefix;
	}

	switch (Emotion)
	{
	case EEmotion::Rage:
		return TEXT("（双目赤红，握紧腰间武器）");
	case EEmotion::Alert:
		return TEXT("（手按在剑柄上，警惕地环顾四周）");
	case EEmotion::Suspicious:
		return TEXT("（双眼微眯，反复审视着手中的物证）");
	case EEmotion::Panic:
		return TEXT("（脸色煞白，冷汗顺着额角滑落）");
	case EEmotion::Greed:
		return TEXT("（眼神闪烁，贪婪地打量着四周）");
	default:
		return TEXT("（神情平静地打量了你一眼）");
	}
}

FString FDialogueNode::GetFullDialogueText(bool bIncludeTail) const
{
	FString A_Prefix = GetAttitudePrefixA();
	FString B_Core = DialogueText.ToString();
	FString C_Tail = (bIncludeTail && !TailText.IsEmpty()) ? TailText.ToString() : TEXT("");

	if (C_Tail.IsEmpty())
	{
		return FString::Printf(TEXT("%s %s"), *A_Prefix, *B_Core);
	}
	return FString::Printf(TEXT("%s %s %s"), *A_Prefix, *B_Core, *C_Tail);
}

// ---------------------------------------------------------------------------
// UDialogueScriptAsset
// ---------------------------------------------------------------------------

bool UDialogueScriptAsset::LoadFromFile(const FString& FilePath)
{
	FString FullPath = FilePath;
	if (FPaths::IsRelative(FullPath))
	{
		FullPath = FPaths::ProjectContentDir() / FilePath;
	}

	FString FileContent;
	if (!FFileHelper::LoadFileToString(FileContent, *FullPath))
	{
		UE_LOG(LogAIWorld, Warning, TEXT("[Dialogue] Failed to load dialogue script from: %s"), *FullPath);
		return false;
	}

	ScriptID = FName(*FPaths::GetBaseFilename(FilePath));
	return ParseScriptText(FileContent);
}

bool UDialogueScriptAsset::ParseScriptText(const FString& ScriptContent)
{
	Nodes.Empty();

	TArray<FString> Lines;
	ScriptContent.ParseIntoArrayLines(Lines, false);

	FDialogueNode* CurrentNode = nullptr;
	FDialogueChoice* CurrentChoice = nullptr;

	for (int32 LineIdx = 0; LineIdx < Lines.Num(); ++LineIdx)
	{
		FString RawLine = Lines[LineIdx];
		FString Trimmed = RawLine.TrimStartAndEnd();

		if (Trimmed.IsEmpty() || Trimmed.StartsWith(TEXT("#")) || Trimmed.StartsWith(TEXT("//")))
		{
			continue;
		}

		// 1. Node Label declaration: ":NodeID"
		if (Trimmed.StartsWith(TEXT(":")))
		{
			FString NodeNameStr = Trimmed.Mid(1).TrimStartAndEnd();
			FName NodeName(*NodeNameStr);

			FDialogueNode NewNode;
			NewNode.NodeID = NodeName;
			Nodes.Add(NodeName, NewNode);
			CurrentNode = Nodes.Find(NodeName);
			CurrentChoice = nullptr;

			if (DefaultStartNodeID.IsNone())
			{
				DefaultStartNodeID = NodeName;
			}
			continue;
		}

		if (!CurrentNode)
		{
			continue;
		}

		// 2. Choice bullet line: "* Choice Text"
		if (Trimmed.StartsWith(TEXT("*")))
		{
			FString ChoiceText = Trimmed.Mid(1).TrimStartAndEnd();

			FDialogueChoice NewChoice;
			NewChoice.ChoiceText = FText::FromString(ChoiceText);
			NewChoice.ChoiceID = FName(*FString::Printf(TEXT("%s_Choice_%d"), *CurrentNode->NodeID.ToString(), CurrentNode->Choices.Num()));

			int32 Index = CurrentNode->Choices.Add(NewChoice);
			CurrentChoice = &CurrentNode->Choices[Index];
			continue;
		}

		// 3. Node or Choice Instructions: "[instruction]"
		if (Trimmed.StartsWith(TEXT("[")) && Trimmed.EndsWith(TEXT("]")))
		{
			FString Directive = Trimmed.Mid(1, Trimmed.Len() - 2).TrimStartAndEnd();

			if (CurrentChoice)
			{
				if (Directive.StartsWith(TEXT("goto ")) || Directive.StartsWith(TEXT("target ")))
				{
					int32 SpaceIdx = INDEX_NONE;
					Directive.FindChar(TEXT(' '), SpaceIdx);
					FString TargetStr = (SpaceIdx != INDEX_NONE) ? Directive.Mid(SpaceIdx + 1).TrimStartAndEnd() : TEXT("");
					if (TargetStr.Equals(TEXT("end"), ESearchCase::IgnoreCase))
					{
						CurrentChoice->bIsExit = true;
						CurrentChoice->TargetNodeID = FName(TEXT("end"));
					}
					else
					{
						CurrentChoice->TargetNodeID = FName(*TargetStr);
					}
				}
				else if (Directive.StartsWith(TEXT("channel ")))
				{
					int32 ChNum = FCString::Atoi(*Directive.Mid(8).TrimStartAndEnd());
					if (ChNum == 2) CurrentChoice->Channel = EInteractionChannel::Channel2_AttributeCheck;
					else if (ChNum == 3) CurrentChoice->Channel = EInteractionChannel::Channel3_EvidenceLeverage;
					else CurrentChoice->Channel = EInteractionChannel::Channel1_NativeDirect;
				}
				else if (Directive.StartsWith(TEXT("require ")) || Directive.StartsWith(TEXT("item ")))
				{
					int32 SpaceIdx = INDEX_NONE;
					Directive.FindChar(TEXT(' '), SpaceIdx);
					FString ItemStr = (SpaceIdx != INDEX_NONE) ? Directive.Mid(SpaceIdx + 1).TrimStartAndEnd() : TEXT("");
					CurrentChoice->RequiredItemID = FName(*ItemStr);
				}
				else if (Directive.StartsWith(TEXT("stat ")))
				{
					TArray<FString> Parts;
					Directive.ParseIntoArrayWS(Parts);
					if (Parts.Num() >= 3)
					{
						CurrentChoice->RequiredStatName = FName(*Parts[1]);
						CurrentChoice->RequiredMinStatValue = FCString::Atoi(*Parts[2]);
					}
				}
				else if (Directive.StartsWith(TEXT("event ")))
				{
					FString EvtStr = Directive.Mid(6).TrimStartAndEnd();
					CurrentChoice->EventOnSelect = FName(*EvtStr);
				}
				else if (Directive.Equals(TEXT("oneshot"), ESearchCase::IgnoreCase))
				{
					CurrentChoice->bOneShot = true;
				}
				else if (Directive.Equals(TEXT("exit"), ESearchCase::IgnoreCase))
				{
					CurrentChoice->bIsExit = true;
				}
			}
			else
			{
				// Node-level directives
				if (Directive.StartsWith(TEXT("event ")))
				{
					CurrentNode->EventOnEnter = FName(*Directive.Mid(6).TrimStartAndEnd());
				}
				else if (Directive.Equals(TEXT("exit"), ESearchCase::IgnoreCase))
				{
					CurrentNode->bIsExitNode = true;
				}
			}
			continue;
		}

		// 4. Key-Value properties for CurrentNode
		if (Trimmed.StartsWith(TEXT("Speaker:")))
		{
			CurrentNode->SpeakerName = FText::FromString(Trimmed.Mid(8).TrimStartAndEnd());
		}
		else if (Trimmed.StartsWith(TEXT("Emotion:")))
		{
			FString EmoStr = Trimmed.Mid(8).TrimStartAndEnd().ToUpper();
			if (EmoStr == TEXT("RAGE")) CurrentNode->Emotion = EEmotion::Rage;
			else if (EmoStr == TEXT("ALERT")) CurrentNode->Emotion = EEmotion::Alert;
			else if (EmoStr == TEXT("SUSPICIOUS")) CurrentNode->Emotion = EEmotion::Suspicious;
			else if (EmoStr == TEXT("PANIC")) CurrentNode->Emotion = EEmotion::Panic;
			else if (EmoStr == TEXT("GREED")) CurrentNode->Emotion = EEmotion::Greed;
			else CurrentNode->Emotion = EEmotion::Calm;
		}
		else if (Trimmed.StartsWith(TEXT("AttitudePrefix:")))
		{
			CurrentNode->CustomAttitudePrefix = Trimmed.Mid(15).TrimStartAndEnd();
		}
		else if (Trimmed.StartsWith(TEXT("Text:")))
		{
			CurrentNode->DialogueText = FText::FromString(Trimmed.Mid(5).TrimStartAndEnd());
		}
		else if (Trimmed.StartsWith(TEXT("Tail:")))
		{
			CurrentNode->TailText = FText::FromString(Trimmed.Mid(5).TrimStartAndEnd());
		}
	}

	// Auto-mark nodes with no choices as exit nodes
	for (auto& Pair : Nodes)
	{
		if (Pair.Value.Choices.Num() == 0)
		{
			Pair.Value.bIsExitNode = true;
		}
	}

	UE_LOG(LogAIWorld, Log, TEXT("[Dialogue] Successfully parsed script '%s' with %d nodes."), *ScriptID.ToString(), Nodes.Num());
	return Nodes.Num() > 0;
}

const FDialogueNode* UDialogueScriptAsset::FindNode(FName NodeID) const
{
	return Nodes.Find(NodeID);
}

// ---------------------------------------------------------------------------
// UDialogueSession
// ---------------------------------------------------------------------------

UDialogueSession::UDialogueSession()
{
	CurrentNodeID = NAME_None;
	bIsEnded = true;
	bPlayedTailInSession = false;
	LastPlayedTailText.Empty();
	TailCooldownTurns = 0;
}

void UDialogueSession::StartSession(
	UDialogueScriptAsset* InScript,
	FName EntryNodeID,
	AAIWorldNPCCharacter* InNPC,
	APawn* InPlayer)
{
	ActiveScript = InScript;
	CachedNPC = InNPC;
	CachedPlayer = InPlayer;
	bIsEnded = false;
	bPlayedTailInSession = false;

	if (!ActiveScript || ActiveScript->Nodes.Num() == 0)
	{
		UE_LOG(LogAIWorld, Warning, TEXT("[DialogueSession] Cannot start: invalid script asset."));
		bIsEnded = true;
		return;
	}

	FName TargetStart = EntryNodeID.IsNone() ? ActiveScript->DefaultStartNodeID : EntryNodeID;
	if (!ActiveScript->FindNode(TargetStart))
	{
		TargetStart = ActiveScript->DefaultStartNodeID;
	}

	AdvanceToNode(TargetStart);
}

const FDialogueNode* UDialogueSession::GetCurrentNode() const
{
	if (!ActiveScript || CurrentNodeID.IsNone())
	{
		return nullptr;
	}
	return ActiveScript->FindNode(CurrentNodeID);
}

TArray<FDialogueChoice> UDialogueSession::GetAvailableChoices() const
{
	TArray<FDialogueChoice> Result;
	const FDialogueNode* Node = GetCurrentNode();
	if (!Node)
	{
		return Result;
	}

	for (const FDialogueChoice& Choice : Node->Choices)
	{
		// Filter out one-shot options that have already been taken
		if (Choice.bOneShot && ChoicesTaken.Contains(Choice.ChoiceID))
		{
			continue;
		}
		Result.Add(Choice);
	}
	return Result;
}

bool UDialogueSession::CanChooseOption(const FDialogueChoice& Choice, FString& OutDisabledReason) const
{
	OutDisabledReason.Empty();

	// 1. OneShot check
	if (Choice.bOneShot && ChoicesTaken.Contains(Choice.ChoiceID))
	{
		OutDisabledReason = TEXT("该事项已办结");
		return false;
	}

	// 2. Required Item in Player_Inventory check
	if (!Choice.RequiredItemID.IsNone())
	{
		bool bHasItem = false;
		if (APawn* Player = CachedPlayer.Get())
		{
			if (UWorld* World = Player->GetWorld())
			{
				if (AAIWorldGameModeBase* GM = World->GetAuthGameMode<AAIWorldGameModeBase>())
				{
					if (GM->WorldState)
					{
						bHasItem = GM->WorldState->GetItemCount(FName(TEXT("Player_Inventory")), Choice.RequiredItemID) > 0;
					}
				}
			}
		}

		if (!bHasItem)
		{
			OutDisabledReason = FString::Printf(TEXT("缺少必要信物: %s"), *Choice.RequiredItemID.ToString());
			return false;
		}
	}

	// 3. Required SPECIAL stat check
	if (Choice.RequiredMinStatValue > 0 && !Choice.RequiredStatName.IsNone())
	{
		int32 CurrentVal = 0;
		if (APawn* Player = CachedPlayer.Get())
		{
			if (USpecialStatsComponent* Stats = Player->FindComponentByClass<USpecialStatsComponent>())
			{
				if (Choice.RequiredStatName == FName(TEXT("Strength"))) CurrentVal = Stats->Strength;
				else if (Choice.RequiredStatName == FName(TEXT("Perception"))) CurrentVal = Stats->Perception;
				else if (Choice.RequiredStatName == FName(TEXT("Endurance"))) CurrentVal = Stats->Endurance;
				else if (Choice.RequiredStatName == FName(TEXT("Charisma"))) CurrentVal = Stats->Charisma;
				else if (Choice.RequiredStatName == FName(TEXT("Intelligence"))) CurrentVal = Stats->Intelligence;
				else if (Choice.RequiredStatName == FName(TEXT("Agility"))) CurrentVal = Stats->Agility;
				else if (Choice.RequiredStatName == FName(TEXT("Luck"))) CurrentVal = Stats->Luck;
				else if (Choice.RequiredStatName == FName(TEXT("Speech"))) CurrentVal = Stats->GetSpeech();
			}
		}

		if (CurrentVal < Choice.RequiredMinStatValue)
		{
			OutDisabledReason = FString::Printf(TEXT("%s不足 (需 %d, 当前 %d)"), *Choice.RequiredStatName.ToString(), Choice.RequiredMinStatValue, CurrentVal);
			return false;
		}
	}

	return true;
}

bool UDialogueSession::ChooseOption(int32 OptionIndex)
{
	TArray<FDialogueChoice> Available = GetAvailableChoices();
	if (!Available.IsValidIndex(OptionIndex))
	{
		return false;
	}

	const FDialogueChoice& Choice = Available[OptionIndex];
	FString Reason;
	if (!CanChooseOption(Choice, Reason))
	{
		UE_LOG(LogAIWorld, Display, TEXT("[DialogueSession] Choice rejected: %s"), *Reason);
		return false;
	}

	// Record one-shot
	if (Choice.bOneShot)
	{
		ChoicesTaken.Add(Choice.ChoiceID);
	}

	// Trigger side-effect event
	if (!Choice.EventOnSelect.IsNone())
	{
		DispatchEvent(Choice.EventOnSelect);
	}

	// Check exit
	if (Choice.bIsExit || Choice.TargetNodeID.IsNone() || Choice.TargetNodeID == FName(TEXT("end")))
	{
		EndSession();
		return true;
	}

	// Advance to next node and refresh
	AdvanceToNode(Choice.TargetNodeID);
	return true;
}

FString UDialogueSession::GetCurrentDialogueFullText() const
{
	const FDialogueNode* Node = GetCurrentNode();
	if (!Node)
	{
		return TEXT("");
	}

	// Segment C Tail remark is included only if not played repeatedly back-to-back (P1-5 cooldown)
	bool bIncludeTail = false;
	if (!Node->TailText.IsEmpty())
	{
		bIncludeTail = (TailCooldownTurns == 0);
	}
	return Node->GetFullDialogueText(bIncludeTail);
}

void UDialogueSession::AdvanceToNode(FName NextNodeID)
{
	if (!ActiveScript)
	{
		EndSession();
		return;
	}

	const FDialogueNode* Node = ActiveScript->FindNode(NextNodeID);
	if (!Node)
	{
		UE_LOG(LogAIWorld, Warning, TEXT("[DialogueSession] Node '%s' not found! Ending session."), *NextNodeID.ToString());
		EndSession();
		return;
	}

	CurrentNodeID = NextNodeID;

	// P1-5: Manage Segment C Tail repetition cooldown
	const FString CurrentTail = Node->TailText.ToString();
	if (!CurrentTail.IsEmpty())
	{
		if (!LastPlayedTailText.IsEmpty() && CurrentTail == LastPlayedTailText)
		{
			TailCooldownTurns = 1;
		}
		else
		{
			TailCooldownTurns = 0;
		}
		LastPlayedTailText = CurrentTail;
		bPlayedTailInSession = true;
	}
	else if (TailCooldownTurns > 0)
	{
		TailCooldownTurns--;
	}

	// Trigger entry event if defined
	if (!Node->EventOnEnter.IsNone())
	{
		DispatchEvent(Node->EventOnEnter);
	}

	UE_LOG(LogAIWorld, Log, TEXT("[DialogueSession] Advanced to node: %s"), *CurrentNodeID.ToString());
	OnNodeChanged.Broadcast(*Node);
}

void UDialogueSession::DispatchEvent(FName EventTag)
{
	if (EventTag.IsNone())
	{
		return;
	}

	UWorld* World = nullptr;
	if (AAIWorldNPCCharacter* NPC = CachedNPC.Get())
	{
		World = NPC->GetWorld();
	}
	else if (APawn* Player = CachedPlayer.Get())
	{
		World = Player->GetWorld();
	}

	if (World)
	{
		if (AAIWorldGameModeBase* GM = World->GetAuthGameMode<AAIWorldGameModeBase>())
		{
			if (GM->WorldSimulation)
			{
				FName InstigatorID = CachedPlayer.IsValid() ? FName(TEXT("Player")) : FName(TEXT("System"));
				FName TargetID = CachedNPC.IsValid() ? CachedNPC->NPCID : FName(TEXT("Target"));

				GM->WorldSimulation->EmitEvent(
					FGameplayTag::RequestGameplayTag(EventTag, false),
					InstigatorID,
					TargetID,
					FString::Printf(TEXT("{\"TriggeredByDialogueNode\":\"%s\"}"), *CurrentNodeID.ToString())
				);
			}
		}
	}

	// Special gameplay event hooks: Gate opening or state advancement
	if (EventTag == FName(TEXT("Act.Gate.Open")) || EventTag == FName(TEXT("Act.Door.Unlock")))
	{
		if (AAIWorldNPCCharacter* NPC = CachedNPC.Get())
		{
			// Advance NPC memory state to already open!
			NPC->BaseNegotiationDifficulty = 0;
			NPC->SetCurrentDialogueNode(FName(TEXT("GateAlreadyOpen")));
			// P1-4: Trigger Yield_OpenGate action package
			NPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Yield_OpenGate);
			UE_LOG(LogAIWorld, Log, TEXT("[DialogueSession] Act.Gate.Open dispatched! NPC state updated and Yield_OpenGate dispatched."));
		}
	}
}

void UDialogueSession::EndSession()
{
	bIsEnded = true;
	UE_LOG(LogAIWorld, Log, TEXT("[DialogueSession] Session ended for node: %s"), *CurrentNodeID.ToString());
	OnSessionEnded.Broadcast();
}
