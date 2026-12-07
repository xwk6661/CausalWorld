// Copyright CausalWorld Project. All Rights Reserved.

#include "Dialogue/CWDialogueSession.h"
#include "Dialogue/CWTextAssembler.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWCausalOntologyLibrary.h"
#include "Simulation/CWContentRegistrySubsystem.h"
#include "Simulation/Quest/CWQuestWebSubsystem.h"
#include "Interaction/CWTwoBeatExecutionService.h"
#include "Interaction/CWWorldActionService.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "Character/CWNPCCharacter.h"
#include "AI/CWAIController.h"
#include "AI/CWNPCCognitiveComponent.h"
#include "AI/CWNPCStrategyService.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWLog.h"

namespace CWDialogueHelper
{
	static int32 EvaluateSkillOrStatScore(const UCWSpecialStatsComponent* Stats, FName StatOrSkillName)
	{
		if (!Stats || StatOrSkillName.IsNone())
		{
			return 0;
		}
		const FString S = StatOrSkillName.ToString();
		if (S.Equals(TEXT("Strength"), ESearchCase::IgnoreCase)) return Stats->Strength * 10;
		if (S.Equals(TEXT("Perception"), ESearchCase::IgnoreCase)) return Stats->Perception * 10;
		if (S.Equals(TEXT("Endurance"), ESearchCase::IgnoreCase)) return Stats->Endurance * 10;
		if (S.Equals(TEXT("Charisma"), ESearchCase::IgnoreCase)) return Stats->Charisma * 10;
		if (S.Equals(TEXT("Intelligence"), ESearchCase::IgnoreCase)) return Stats->Intelligence * 10;
		if (S.Equals(TEXT("Agility"), ESearchCase::IgnoreCase)) return Stats->Agility * 10;
		if (S.Equals(TEXT("Luck"), ESearchCase::IgnoreCase)) return Stats->Luck * 10;
		return Stats->GetDerivedSkill(StatOrSkillName);
	}

	static void ApplyAnchorPredicateEffect(
		const FCWStructuredPredicate& Pred,
		FName DefaultTargetNPCID,
		UCWWorldSimulation* Sim)
	{
		if (!Sim)
		{
			return;
		}
		switch (Pred.Op)
		{
		case ECWPredicateOp::GlobalFactPresent:
			if (!Pred.TagOrKey.IsNone())
			{
				FCWSemanticEntry Fact;
				Fact.EntryID = Pred.TagOrKey;
				Fact.PayloadType = ECWPayloadType::WorldFact;
				Sim->AddGlobalFact(Fact);
			}
			break;
		case ECWPredicateOp::EntityStateEquals:
			Sim->SetEntityStateFlag(
				Pred.SubjectID.IsNone() ? DefaultTargetNPCID : Pred.SubjectID,
				Pred.TagOrKey,
				Pred.ExpectedValue.IsEmpty() ? TEXT("true") : Pred.ExpectedValue);
			break;
		case ECWPredicateOp::ZoneControlledBy:
			Sim->SetZoneControl(Pred.SubjectID, !Pred.TargetID.IsNone() ? Pred.TargetID : Pred.TagOrKey);
			break;
		case ECWPredicateOp::ZoneFlagEquals:
			Sim->SetZoneFlag(Pred.SubjectID, Pred.TagOrKey, Pred.ExpectedValue);
			break;
		case ECWPredicateOp::FactionRelationGE:
			Sim->ModifyFactionReputation(Pred.SubjectID, Pred.Threshold != 0 ? Pred.Threshold : 15);
			break;
		case ECWPredicateOp::NPCBeliefMatches:
			if (!Pred.SubjectID.IsNone() && !Pred.TagOrKey.IsNone())
			{
				Sim->SetIsolatedNPCBelief(
					Pred.SubjectID,
					Pred.TagOrKey,
					Pred.ExpectedValue.IsEmpty() ? TEXT("true") : Pred.ExpectedValue,
					0.9f,
					ECWBeliefSource::PlayerClaim,
					FName(TEXT("Player")));
			}
			break;
		default:
			if (!Pred.TagOrKey.IsNone())
			{
				FCWSemanticEntry Fact;
				Fact.EntryID = Pred.TagOrKey;
				Fact.PayloadType = ECWPayloadType::WorldFact;
				Sim->AddGlobalFact(Fact);
			}
			break;
		}
	}
}

UCWDialogueSession::UCWDialogueSession()
{
	bIsEnded = true;
}

void UCWDialogueSession::StartSession(ACWNPCCharacter* InNPC, APawn* InPlayer)
{
	if (CachedNPC.Get() != InNPC)
	{
		ChoicesTaken.Empty();
	}
	CachedNPC = InNPC;
	CachedPlayer = InPlayer;
	bIsEnded = false;
	ActiveTopicEmotion = ECWEmotion::Calm;
	ConversationHistory.Reset();

	ActiveTopicResponseText = ResolveDynamicOpeningText();
	bHasActiveTopicResponse = !ActiveTopicResponseText.IsEmpty();
	AppendHistoryEntry(
		(InNPC && !InNPC->DisplayName.IsEmpty()) ? InNPC->DisplayName.ToString() : TEXT("对方"),
		ActiveTopicResponseText,
		ECWEmotion::Calm,
		false);
}

void UCWDialogueSession::AppendHistoryEntry(const FString& SpeakerName, const FString& LineText, ECWEmotion Emotion, bool bIsPlayerLine)
{
	const FString Trimmed = LineText.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return;
	}

	FCWDialogueHistoryEntry Entry;
	Entry.SpeakerName = SpeakerName.IsEmpty() ? TEXT("旁白") : SpeakerName;
	Entry.LineText = Trimmed;
	Entry.Emotion = Emotion;
	Entry.bIsPlayerLine = bIsPlayerLine;
	ConversationHistory.Add(MoveTemp(Entry));
}

FString UCWDialogueSession::ResolveDynamicOpeningText() const
{
	ACWNPCCharacter* NPC = CachedNPC.Get();
	if (!NPC)
	{
		return TEXT("对方正打量着你，等待你开口。");
	}

	if (UCWNPCCognitiveComponent* Cog = NPC->GetCognitiveComponent())
	{
		const FString Brief = Cog->GetValidGreetingBrief();
		if (!Brief.IsEmpty())
		{
			return Brief;
		}
	}

	if (UWorld* World = NPC->GetWorld())
	{
		if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
		{
			if (!GM->TextAssembler)
			{
				GM->TextAssembler = NewObject<UCWTextAssembler>(GM);
			}
			const int32 Rel = GM->WorldState ? GM->WorldState->GetRelation(NPC->NPCID, FName(TEXT("Player")), 0) : 0;
			FString Tag = TEXT("OpeningPrompt");
			if (Rel <= -50 || NPC->IsCombatActive())
			{
				Tag = TEXT("Greeting_Hostile");
			}
			else if (Rel <= -10)
			{
				Tag = TEXT("Greeting_Suspicious");
			}
			return GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, Tag, Rel, NPC->DialogueState);
		}
	}
	return TEXT("有话请直说吧。");
}

TArray<FCWDialogueChoice> UCWDialogueSession::GetAvailableChoices() const
{
	TArray<FCWDialogueChoice> Result;
	ACWNPCCharacter* NPC = CachedNPC.Get();
	if (!NPC || NPC->IsDead())
	{
		return Result;
	}

	UWorld* World = NPC->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	const UCWWorldState* WS = GM ? GM->WorldState : nullptr;
	const UCWContentRegistrySubsystem* Reg = UCWContentRegistrySubsystem::Get(World);
	const UCWQuestWebSubsystem* QuestWeb = UCWQuestWebSubsystem::Get(World);
	const FName NPCID = NPC->NPCID;
	const FName PlayerInv(TEXT("Player_Inventory"));

	// 1. 询问近况与局势
	{
		FCWDialogueChoice AskStatus;
		AskStatus.ChoiceID = FName(TEXT("Dyn_AskStatus"));
		AskStatus.ChoiceText = FText::FromString(TEXT("探询近况与当前局势"));
		Result.Add(AskStatus);
	}

	// 2. 策划关键叙事锚点（KeyAnchors，按 ConditionGroups 实时求值）
	if (Reg)
	{
		if (const FCWSceneNPCSpec* Spec = Reg->FindNPCSpec(NPCID))
		{
			for (const FCWContentDialogueAnchorSpec& Anchor : Spec->KeyAnchors)
			{
				if (Anchor.AnchorID.IsNone())
				{
					continue;
				}
				const FName AnchorChoiceID(*FString::Printf(TEXT("Anchor_%s"), *Anchor.AnchorID.ToString()));
				if (Anchor.bOneShot && ChoicesTaken.Contains(AnchorChoiceID))
				{
					continue;
				}
				if (Anchor.ConditionGroups.Num() > 0 &&
					!UCWQuestWebSubsystem::EvaluatePredicateGroups(Anchor.ConditionGroups, WS, NPCID, Reg))
				{
					continue;
				}

				FCWDialogueChoice C;
				C.ChoiceID = AnchorChoiceID;
				C.RequiredStatName = Anchor.RequiredSkillName;
				C.RequiredMinStatValue = Anchor.SkillCheckDC;
				C.bOneShot = Anchor.bOneShot;
				C.ChoiceText = (!Anchor.RequiredSkillName.IsNone() && Anchor.SkillCheckDC > 0)
					? FText::FromString(FString::Printf(TEXT("[%s %d] %s"), *Anchor.RequiredSkillName.ToString(), Anchor.SkillCheckDC, *Anchor.PlayerOptionLabel))
					: FText::FromString(Anchor.PlayerOptionLabel);
				Result.Add(C);
			}
		}
	}

	// 3. 任务中枢动态交互钩子（CollectActiveHooksForTarget 实时过滤 InvalidationPredicateGroups 与存活态）
	if (QuestWeb && WS)
	{
		const TArray<FCWDynamicInteractionHook> Hooks = QuestWeb->CollectActiveHooksForTarget(NPCID, WS, Reg);
		for (const FCWDynamicInteractionHook& Hook : Hooks)
		{
			FCWDialogueChoice C;
			C.ChoiceID = FName(*FString::Printf(TEXT("Hook_%s"), *Hook.HookID.ToString()));
			C.RequiredStatName = Hook.RequiredSkillName;
			C.RequiredMinStatValue = 0; // 允许玩家尝试检定并由 ExecuteHookSelection 判定成败
			C.bOneShot = Hook.bOneShot;
			if (!Hook.RequiredSkillName.IsNone() && Hook.SkillCheckDC > 0)
			{
				C.ChoiceText = FText::FromString(FString::Printf(TEXT("[%s >= %d] %s"),
					*Hook.RequiredSkillName.ToString(), Hook.SkillCheckDC, *Hook.PlayerOptionLabel.ToString()));
			}
			else
			{
				C.ChoiceText = Hook.PlayerOptionLabel;
			}
			Result.Add(C);
		}
	}

	// 4. 出示背包物证/信物
	if (WS)
	{
		if (const FCWItemStackContainer* PlayerBag = WS->FindContainer(PlayerInv))
		{
			TSet<FName> SeenItems;
			for (const FCWItemStack& Stk : PlayerBag->Stacks)
			{
				if (Stk.Count <= 0 || Stk.ItemID == FName(TEXT("Item_PlayerCoins")) ||
					Stk.ItemID == FName(TEXT("Item_Ration")) || Stk.ItemID == FName(TEXT("Item_Potion_Health")))
				{
					continue;
				}
				if (SeenItems.Contains(Stk.ItemID))
				{
					continue;
				}
				SeenItems.Add(Stk.ItemID);

				const FName ChoiceID(*FString::Printf(TEXT("Dyn_Present_%s_%s"), *NPCID.ToString(), *Stk.ItemID.ToString()));
				if (ChoicesTaken.Contains(ChoiceID))
				{
					continue;
				}
				const FString DisplayName = Reg ? Reg->ResolveEntityDisplayName(Stk.ItemID) : Stk.ItemID.ToString();
				FCWDialogueChoice Pres;
				Pres.ChoiceID = ChoiceID;
				Pres.RequiredItemID = Stk.ItemID;
				Pres.ChoiceText = FText::FromString(FString::Printf(TEXT("[出示：%s]"), *DisplayName));
				Result.Add(Pres);
			}
		}
	}

	// 5. 告知线索发现（从 ContentPack Dyn_ClaimCandidate 规则与 Truth.ItemPlanted.* 动态扫描）
	if (WS)
	{
		struct FClaimCandidate { FName FactOrTruthKey; FName ClaimKey; FString Label; };
		TArray<FClaimCandidate> Candidates;
		if (Reg)
		{
			for (const FCWContentInteractionRule& IR : Reg->GetAllInteractionRules())
			{
				if (IR.TriggerAction == FName(TEXT("Dyn_ClaimCandidate")) && !IR.TargetID.IsNone())
				{
					Candidates.Add({ IR.RequiredItemOrFactID, IR.TargetID, IR.NotificationMessage });
				}
			}
		}

		for (const TPair<FName, FString>& TruthPair : WS->GetWorldTruthMap())
		{
			const FString TruthKeyStr = TruthPair.Key.ToString();
			if (TruthKeyStr.StartsWith(TEXT("Truth.ItemPlanted.")) && TruthPair.Value.Equals(TEXT("true"), ESearchCase::IgnoreCase))
			{
				TArray<FString> Parts;
				TruthKeyStr.ParseIntoArray(Parts, TEXT("."), true);
				if (Parts.Num() >= 4)
				{
					const FName TargetNPCID(*Parts.Last());
					const FName ClaimKey(*FString::Printf(TEXT("Belief.PlayerClaim.%s_CarriesContraband"), *TargetNPCID.ToString()));
					const bool bAlreadyAdded = Candidates.ContainsByPredicate([&ClaimKey](const FClaimCandidate& C) { return C.ClaimKey == ClaimKey; });
					if (!bAlreadyAdded)
					{
						FString DisplayName = TargetNPCID.ToString();
						if (Reg)
						{
							if (const FCWSceneNPCSpec* Spec = Reg->FindNPCSpec(TargetNPCID))
							{
								if (!Spec->DisplayName.IsEmpty())
								{
									DisplayName = Spec->DisplayName.ToString();
								}
							}
						}
						Candidates.Insert({ FName(TEXT("")), ClaimKey, FString::Printf(TEXT("%s随身藏有可疑违禁物证"), *DisplayName) }, 0);
					}
				}
			}
		}

		for (const FClaimCandidate& Cand : Candidates)
		{
			const bool bPlayerKnows = Cand.FactOrTruthKey.IsNone() ||
				WS->HasGlobalFact(Cand.FactOrTruthKey) ||
				WS->IsWorldTruthTrue(Cand.FactOrTruthKey);
			if (!bPlayerKnows || WS->HasIsolatedBelief(NPCID, Cand.ClaimKey))
			{
				continue;
			}
			const FName ClaimChoiceID(*FString::Printf(TEXT("Dyn_Claim_%s_%s"), *NPCID.ToString(), *Cand.ClaimKey.ToString()));
			if (ChoicesTaken.Contains(ClaimChoiceID))
			{
				continue;
			}
			FCWDialogueChoice ClaimChoice;
			ClaimChoice.ChoiceID = ClaimChoiceID;
			ClaimChoice.ChoiceText = FText::FromString(FString::Printf(TEXT("[告知：%s]"), *Cand.Label));
			Result.Add(ClaimChoice);
		}
	}

	// 6. NPC 能力上下文服务与执法指证动作
	const TArray<ECWNPCCapability> Caps = UCWCausalOntologyLibrary::GetEffectiveNPCCapabilities(NPCID, NPC->ActionRuleSet);
	if (Caps.Contains(ECWNPCCapability::AnalyzeSubstance) && WS)
	{
		const FName PlayerPoisonBeliefKey = Reg ? FName(*Reg->GetMetadataString(TEXT("AnalyzedPoisonPlayerBeliefKey"), TEXT("Belief.Player.PoisonIsAconite"))) : FName(TEXT("Belief.Player.PoisonIsAconite"));
		bool bHasUnknownOrToxic = false;
		if (const FCWItemStackContainer* PlayerBag = WS->FindContainer(PlayerInv))
		{
			for (const FCWItemStack& Stk : PlayerBag->Stacks)
			{
				if (Stk.Count > 0 && Reg && (Reg->ItemHasCausalTag(Stk.ItemID, TEXT("UnknownSubstance")) || Reg->ItemHasCausalTag(Stk.ItemID, TEXT("Toxic"))))
				{
					bHasUnknownOrToxic = true;
					break;
				}
			}
		}
		if (bHasUnknownOrToxic && !WS->IsNPCBeliefTrue(FName(TEXT("Player")), PlayerPoisonBeliefKey))
		{
			FCWDialogueChoice Svc;
			Svc.ChoiceID = FName(TEXT("Dyn_Action_AnalyzePoison"));
			Svc.ChoiceText = FText::FromString(FString::Printf(TEXT("[委托化验：请%s检验残余毒物成分]"), *NPC->DisplayName.ToString()));
			Result.Add(Svc);
		}
		if (!WS->HasItem(PlayerInv, FName(TEXT("Item_LockpickSet")), 1) &&
			Reg && Reg->FindItemSpec(FName(TEXT("Item_LockpickSet"))) != nullptr)
		{
			FCWDialogueChoice BuyTools;
			BuyTools.ChoiceID = FName(TEXT("Dyn_Action_BuyLockpick"));
			BuyTools.ChoiceText = FText::FromString(TEXT("[交易：花 25 枚银币购买撬锁器具]"));
			BuyTools.RequiredMinCoins = 25;
			Result.Add(BuyTools);
		}
		const FString VentGateStr = Reg ? Reg->GetMetadataString(TEXT("VentGateID")) : FString();
		const FName VentUnlockedKey = Reg ? FName(*Reg->GetMetadataString(TEXT("VentUnlockedTruthKey"), TEXT("Truth.Vent.Unlocked"))) : FName(TEXT("Truth.Vent.Unlocked"));
		if (!VentGateStr.IsEmpty() && !WS->IsWorldTruthTrue(VentUnlockedKey))
		{
			FCWDialogueChoice VentBribe;
			VentBribe.ChoiceID = FName(TEXT("Dyn_Action_OpenVent"));
			VentBribe.ChoiceText = FText::FromString(TEXT("[交易：花 15 枚银币买通潜行通风铁栅]"));
			VentBribe.RequiredMinCoins = 15;
			Result.Add(VentBribe);
		}
	}
	if (Caps.Contains(ECWNPCCapability::EnforceLaw) && Reg)
	{
		for (const TPair<FName, FCWSceneNPCSpec>& Pair : Reg->GetNPCSpecMap())
		{
			const FCWSceneNPCSpec& OtherSpec = Pair.Value;
			if (OtherSpec.NPCID == NPCID || (WS && WS->IsEntityDead(OtherSpec.NPCID)))
			{
				continue;
			}
			const TArray<ECWNPCCapability> OtherCaps = UCWCausalOntologyLibrary::GetNPCCapabilities(OtherSpec.NPCID);
			if (OtherCaps.Contains(ECWNPCCapability::EnforceLaw))
			{
				continue;
			}
			if (OtherCaps.Contains(ECWNPCCapability::BlackmailTarget) || OtherCaps.Contains(ECWNPCCapability::HostileRival))
			{
				FCWDialogueChoice InspectChoice;
				InspectChoice.ChoiceID = FName(*FString::Printf(TEXT("Dyn_Action_InspectTarget_%s"), *OtherSpec.NPCID.ToString()));
				const FString TargetLabel = OtherSpec.DisplayName.IsEmpty() ? OtherSpec.NPCID.ToString() : OtherSpec.DisplayName.ToString();
				InspectChoice.ChoiceText = FText::FromString(FString::Printf(TEXT("[指证：请%s当场搜查%s]"), *NPC->DisplayName.ToString(), *TargetLabel));
				Result.Add(InspectChoice);
			}
		}
	}
	if (Caps.Contains(ECWNPCCapability::HostileRival) && WS && !ChoicesTaken.Contains(FName(TEXT("Dyn_Action_ProvokeRival"))))
	{
		FString LawName = TEXT("执法官");
		if (Reg)
		{
			for (const TPair<FName, FCWSceneNPCSpec>& Pair : Reg->GetNPCSpecMap())
			{
				const FCWSceneNPCSpec& OtherSpec = Pair.Value;
				if (UCWCausalOntologyLibrary::GetNPCCapabilities(OtherSpec.NPCID).Contains(ECWNPCCapability::EnforceLaw) && !OtherSpec.DisplayName.IsEmpty())
				{
					LawName = OtherSpec.DisplayName.ToString();
					break;
				}
			}
		}
		FCWDialogueChoice Provoke;
		Provoke.ChoiceID = FName(TEXT("Dyn_Action_ProvokeRival"));
		Provoke.ChoiceText = FText::FromString(FString::Printf(TEXT("[挑拨：暗示%s已盯上商队准备没收货物]"), *LawName));
		Result.Add(Provoke);
	}

	// 7. 离开对话
	FCWDialogueChoice LeaveChoice;
	LeaveChoice.ChoiceID = FName(TEXT("Topic_Leave"));
	LeaveChoice.ChoiceText = FText::FromString(TEXT("暂且告辞，稍后再谈"));
	LeaveChoice.bIsExit = true;
	Result.Add(LeaveChoice);

	return Result;
}

bool UCWDialogueSession::CanChooseOption(const FCWDialogueChoice& Choice, FString& OutDisabledReason) const
{
	OutDisabledReason.Empty();

	if (Choice.bOneShot && ChoicesTaken.Contains(Choice.ChoiceID))
	{
		OutDisabledReason = TEXT("该事项已办结");
		return false;
	}

	UCWWorldState* WS = nullptr;
	if (APawn* Player = CachedPlayer.Get())
	{
		if (UWorld* World = Player->GetWorld())
		{
			if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
			{
				WS = GM->WorldState;
			}
		}
	}

	if (!Choice.RequiredItemID.IsNone())
	{
		const bool bHasItem = WS && (WS->GetItemCount(FName(TEXT("Player_Inventory")), Choice.RequiredItemID) > 0);
		if (!bHasItem)
		{
			const UCWContentRegistrySubsystem* Reg = UCWContentRegistrySubsystem::Get(CachedNPC.Get());
			const FString FriendlyName = Reg ? Reg->ResolveEntityDisplayName(Choice.RequiredItemID) : Choice.RequiredItemID.ToString();
			OutDisabledReason = FString::Printf(TEXT("缺少必要信物: 【%s】"), *FriendlyName);
			return false;
		}
	}

	if (!Choice.RequiredFactID.IsNone() && (!WS || !WS->HasGlobalFact(Choice.RequiredFactID)))
	{
		OutDisabledReason = TEXT("尚未掌握对应线索事实");
		return false;
	}

	if (!Choice.RequiredTruthKey.IsNone() && (!WS || !WS->IsWorldTruthTrue(Choice.RequiredTruthKey)))
	{
		OutDisabledReason = TEXT("世界状态尚未达成");
		return false;
	}

	if (!Choice.ForbiddenTruthKey.IsNone() && WS && WS->IsWorldTruthTrue(Choice.ForbiddenTruthKey))
	{
		OutDisabledReason = TEXT("当前情境下不再适用");
		return false;
	}

	if (!Choice.RequiredBeliefKey.IsNone())
	{
		const FName ScopeNPC = Choice.RequiredBeliefKey.ToString().StartsWith(TEXT("Belief.Player."))
			? FName(TEXT("Player"))
			: (CachedNPC.IsValid() ? CachedNPC->NPCID : FName(TEXT("Player")));
		if (!WS || !WS->IsNPCBeliefTrue(ScopeNPC, Choice.RequiredBeliefKey))
		{
			OutDisabledReason = TEXT("尚未印证对应认知");
			return false;
		}
	}

	if (!Choice.ForbiddenBeliefKey.IsNone())
	{
		const FName ScopeNPC = Choice.ForbiddenBeliefKey.ToString().StartsWith(TEXT("Belief.Player."))
			? FName(TEXT("Player"))
			: (CachedNPC.IsValid() ? CachedNPC->NPCID : FName(TEXT("Player")));
		if (WS && WS->IsNPCBeliefTrue(ScopeNPC, Choice.ForbiddenBeliefKey))
		{
			OutDisabledReason = TEXT("相关认知已经查明");
			return false;
		}
	}

	if (Choice.RequiredMinCoins > 0)
	{
		const int32 Coins = WS ? WS->GetItemCount(FName(TEXT("Player_Inventory")), FName(TEXT("Item_PlayerCoins"))) : 0;
		if (Coins < Choice.RequiredMinCoins)
		{
			OutDisabledReason = FString::Printf(TEXT("随身银币不足 (需 %d 枚，当前 %d 枚)"), Choice.RequiredMinCoins, Coins);
			return false;
		}
	}

	if (Choice.RequiredMinStatValue > 0 && !Choice.RequiredStatName.IsNone())
	{
		int32 CurrentVal = 0;
		if (APawn* Player = CachedPlayer.Get())
		{
			if (const UCWSpecialStatsComponent* Stats = Player->FindComponentByClass<UCWSpecialStatsComponent>())
			{
				CurrentVal = CWDialogueHelper::EvaluateSkillOrStatScore(Stats, Choice.RequiredStatName);
			}
		}
		if (CurrentVal < Choice.RequiredMinStatValue)
		{
			OutDisabledReason = FString::Printf(TEXT("%s 不足 (%d/%d)"),
				*Choice.RequiredStatName.ToString(), CurrentVal, Choice.RequiredMinStatValue);
			return false;
		}
	}

	return true;
}

bool UCWDialogueSession::ChooseOption(int32 OptionIndex)
{
	if (bIsEnded)
	{
		return false;
	}

	const TArray<FCWDialogueChoice> Choices = GetAvailableChoices();
	if (!Choices.IsValidIndex(OptionIndex))
	{
		return false;
	}

	const FCWDialogueChoice& Choice = Choices[OptionIndex];
	FString DisabledReason;
	if (!CanChooseOption(Choice, DisabledReason))
	{
		UE_LOG(LogCW, Warning, TEXT("[DialogueSession] 选项 '%s' 条件不满足: %s"), *Choice.ChoiceID.ToString(), *DisabledReason);
		return false;
	}

	if (Choice.bIsExit)
	{
		EndSession();
		return true;
	}

	ACWNPCCharacter* NPC = CachedNPC.Get();
	UWorld* World = NPC ? NPC->GetWorld() : nullptr;
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	UCWQuestWebSubsystem* QuestWeb = UCWQuestWebSubsystem::Get(World);
	const UCWContentRegistrySubsystem* Reg = UCWContentRegistrySubsystem::Get(World);
	UCWSpecialStatsComponent* PlayerStats = CachedPlayer.IsValid() ? CachedPlayer->FindComponentByClass<UCWSpecialStatsComponent>() : nullptr;

	const FString NPCSpeakerName = (NPC && !NPC->DisplayName.IsEmpty()) ? NPC->DisplayName.ToString() : TEXT("对方");
	AppendHistoryEntry(TEXT("你"), Choice.ChoiceText.ToString(), ECWEmotion::Calm, true);

	if (GM && !GM->TextAssembler)
	{
		GM->TextAssembler = NewObject<UCWTextAssembler>(GM);
	}
	const int32 RelScore = (GM && GM->WorldState && NPC) ? GM->WorldState->GetRelation(NPC->NPCID, FName(TEXT("Player")), 0) : 0;

	FString ReactionLine;
	ECWEmotion ReactionMood = ECWEmotion::Calm;
	const FString ChoiceIDStr = Choice.ChoiceID.ToString();

	if (Choice.ChoiceID == FName(TEXT("Dyn_AskStatus")))
	{
		ReactionLine = ResolveDynamicOpeningText();
	}
	else if (ChoiceIDStr.StartsWith(TEXT("Anchor_")) && Reg && NPC)
	{
		const FName AnchorID(*ChoiceIDStr.RightChop(7));
		ChoicesTaken.Add(Choice.ChoiceID);
		if (const FCWSceneNPCSpec* Spec = Reg->FindNPCSpec(NPC->NPCID))
		{
			for (const FCWContentDialogueAnchorSpec& Anchor : Spec->KeyAnchors)
			{
				if (Anchor.AnchorID == AnchorID)
				{
					ReactionLine = Anchor.NPCLine;
					if (GM && GM->WorldSimulation)
					{
						for (const FCWStructuredPredicate& Eff : Anchor.OnSelectPredicates)
						{
							CWDialogueHelper::ApplyAnchorPredicateEffect(Eff, NPC->NPCID, GM->WorldSimulation);
						}
					}
					break;
				}
			}
		}
		ReactionMood = ECWEmotion::Cooperative;
	}
	else if (ChoiceIDStr.StartsWith(TEXT("Hook_")) && QuestWeb && GM && GM->WorldSimulation)
	{
		const FName HookID(*ChoiceIDStr.RightChop(5));
		bool bSkillPassed = true;
		if (QuestWeb->ExecuteHookSelection(HookID, FName(TEXT("Player")), GM->WorldSimulation, PlayerStats, ReactionLine, bSkillPassed))
		{
			ReactionMood = bSkillPassed ? ECWEmotion::Cooperative : ECWEmotion::Defensive;
		}
	}
	else if (ChoiceIDStr.StartsWith(TEXT("Dyn_Present_")) && NPC)
	{
		ChoicesTaken.Add(Choice.ChoiceID);
		const FName ItemID = Choice.RequiredItemID;
		const FName PlayerInv(TEXT("Player_Inventory"));

		const TArray<ECWNPCCapability> NPCCaps = UCWCausalOntologyLibrary::GetEffectiveNPCCapabilities(NPC->NPCID, NPC->ActionRuleSet);
		const bool bIsFake = Reg && Reg->ItemHasCausalTag(ItemID, TEXT("Fake"));
		const bool bIsOfficialSeal = Reg && Reg->ItemHasCausalTag(ItemID, TEXT("OfficialSeal"));
		const bool bIsHighValue = Reg && Reg->ItemHasCausalTag(ItemID, TEXT("HighValue"));
		const bool bIsSmugglingRecord = Reg && Reg->ItemHasCausalTag(ItemID, TEXT("SmugglingRecord"));
		const bool bIsDecoy = Reg && Reg->ItemHasCausalTag(ItemID, TEXT("Decoy"));

		const FName PassItemID = Reg ? FName(*Reg->GetMetadataString(TEXT("OfficialPassItemID"), TEXT("Item_RoyalPass"))) : FName(TEXT("Item_RoyalPass"));
		const FName BlackmailRewardID = Reg ? FName(*Reg->GetMetadataString(TEXT("BlackmailRewardItemID"), TEXT("Item_BlackmailReward"))) : FName(TEXT("Item_BlackmailReward"));
		const FName RivalRewardID = Reg ? FName(*Reg->GetMetadataString(TEXT("RivalRewardItemID"), TEXT("Item_StableKey"))) : FName(TEXT("Item_StableKey"));
		const FName InspectPoisonKey = Reg ? FName(*Reg->GetMetadataString(TEXT("InspectPoisonBeliefKey"), TEXT("Belief.Law.SuspectsPoison"))) : FName(TEXT("Belief.Law.SuspectsPoison"));

		if (NPCCaps.Contains(ECWNPCCapability::EnforceLaw) && bIsFake && GM && GM->WorldState && GM->WorldSimulation)
		{
			const bool bSuspectsPoison = !InspectPoisonKey.IsNone() && GM->WorldState->IsNPCBeliefTrue(NPC->NPCID, InspectPoisonKey);
			GM->WorldSimulation->RemoveItemStack(PlayerInv, ItemID, 1);
			if (bSuspectsPoison)
			{
				GM->WorldSimulation->AddBounty(FName(TEXT("Player")), 15);
				ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, FString::Printf(TEXT("Present_%s_Suspect"), *ItemID.ToString()), RelScore, NPC->DialogueState);
				ReactionMood = ECWEmotion::Hostile;
			}
			else
			{
				GM->WorldSimulation->AddItemStack(PlayerInv, FCWItemStack(PassItemID, 1, false, NPC->NPCID, 0.1f, 150));
				ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, FString::Printf(TEXT("Present_%s_Clean"), *ItemID.ToString()), RelScore, NPC->DialogueState);
				ReactionMood = ECWEmotion::Cooperative;
			}
		}
		else if (NPCCaps.Contains(ECWNPCCapability::EnforceLaw) && bIsOfficialSeal && bIsHighValue && GM && GM->WorldSimulation)
		{
			GM->WorldSimulation->MoveItem(PlayerInv, NPC->GetPocketContainerID(), ItemID, 1);
			GM->WorldSimulation->AddItemStack(PlayerInv, FCWItemStack(PassItemID, 1, false, NPC->NPCID, 0.1f, 150));
			ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, FString::Printf(TEXT("Present_%s"), *ItemID.ToString()), RelScore, NPC->DialogueState);
			ReactionMood = ECWEmotion::Cooperative;
		}
		else if (NPCCaps.Contains(ECWNPCCapability::BlackmailTarget) && (bIsSmugglingRecord || (bIsOfficialSeal && bIsHighValue)) && GM && GM->WorldSimulation)
		{
			if (bIsOfficialSeal && bIsHighValue)
			{
				GM->WorldSimulation->MoveItem(PlayerInv, NPC->GetPocketContainerID(), ItemID, 1);
			}
			GM->WorldSimulation->AddItemStack(PlayerInv, FCWItemStack(BlackmailRewardID, 1, false, NPC->NPCID, 0.2f, 80));
			ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, FString::Printf(TEXT("Present_%s"), *ItemID.ToString()), RelScore, NPC->DialogueState);
			ReactionMood = ECWEmotion::Fearful;
		}
		else if (NPCCaps.Contains(ECWNPCCapability::HostileRival) && ((bIsOfficialSeal && bIsHighValue) || bIsDecoy) && GM && GM->WorldSimulation)
		{
			GM->WorldSimulation->MoveItem(PlayerInv, NPC->GetPocketContainerID(), ItemID, 1);
			GM->WorldSimulation->AddItemStack(PlayerInv, FCWItemStack(RivalRewardID, 1, false, NPC->NPCID, 0.2f, 90));
			if (bIsDecoy && Reg)
			{
				const FString TimerTruthStr = Reg->GetMetadataString(FName(TEXT("DecoyTimerTruthKey")));
				if (!TimerTruthStr.IsEmpty())
				{
					GM->WorldSimulation->SetWorldTruth(FName(*TimerTruthStr), TEXT("Active"));
				}
			}
			ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, FString::Printf(TEXT("Present_%s"), *ItemID.ToString()), RelScore, NPC->DialogueState);
			ReactionMood = ECWEmotion::Cooperative;
		}
		else
		{
			ReactionLine = GM->TextAssembler
				? GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, FString::Printf(TEXT("Present_%s"), *ItemID.ToString()), RelScore, NPC->DialogueState)
				: TEXT("把东西拿来我仔细瞧瞧。");
		}

		if (UCWNPCStrategyService* StrategySvc = World ? World->GetSubsystem<UCWNPCStrategyService>() : nullptr)
		{
			const FName EvClaimKey(*FString::Printf(TEXT("Belief.Presented.%s"), *ItemID.ToString()));
			StrategySvc->NotifyPlayerClaimOrEvidence(NPC->NPCID, EvClaimKey, TEXT("true"), 0.9f, ItemID,
				FString::Printf(TEXT("Player presented %s to %s"), *ItemID.ToString(), *NPC->NPCID.ToString()));
		}
	}
	else if (ChoiceIDStr.StartsWith(TEXT("Dyn_Claim_")) && NPC)
	{
		ChoicesTaken.Add(Choice.ChoiceID);
		const FString Prefix = FString::Printf(TEXT("Dyn_Claim_%s_"), *NPC->NPCID.ToString());
		const FName ClaimKey(*ChoiceIDStr.RightChop(Prefix.Len()));

		FString RuleTag = TEXT("Action_ClaimReceived");
		if (ClaimKey.ToString().EndsWith(TEXT("_CarriesContraband")))
		{
			RuleTag = TEXT("Claim_SuspectContraband");
		}
		else if (Reg)
		{
			for (const FCWContentInteractionRule& IR : Reg->GetAllInteractionRules())
			{
				if (IR.TriggerAction == FName(TEXT("Dyn_ClaimCandidate")) && IR.TargetID == ClaimKey && !IR.FeedbackRuleKey.IsNone())
				{
					RuleTag = IR.FeedbackRuleKey.ToString();
					break;
				}
			}
		}

		ReactionLine = GM->TextAssembler
			? GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, RuleTag, RelScore, NPC->DialogueState)
			: TEXT("这说法倒有几分蹊跷，我亲自去核查！");

		if (UCWNPCStrategyService* StrategySvc = World ? World->GetSubsystem<UCWNPCStrategyService>() : nullptr)
		{
			StrategySvc->NotifyPlayerClaimOrEvidence(NPC->NPCID, ClaimKey, TEXT("true"), 0.75f, NAME_None,
				FString::Printf(TEXT("Player claimed %s to %s"), *ClaimKey.ToString(), *NPC->NPCID.ToString()));
		}
	}
	else if (Choice.ChoiceID == FName(TEXT("Dyn_Action_AnalyzePoison")) && GM && GM->WorldSimulation && GM->WorldState && NPC)
	{
		const FName PlayerBeliefKey = Reg ? FName(*Reg->GetMetadataString(TEXT("AnalyzedPoisonPlayerBeliefKey"), TEXT("Belief.Player.PoisonIsAconite"))) : FName(TEXT("Belief.Player.PoisonIsAconite"));
		const FName SelfBeliefKey = Reg ? FName(*Reg->GetMetadataString(TEXT("AnalyzedPoisonSelfBeliefKey"), TEXT("Belief.Apothecary.ConfirmedPoison"))) : FName(TEXT("Belief.Apothecary.ConfirmedPoison"));
		GM->WorldSimulation->SetIsolatedNPCBelief(FName(TEXT("Player")), PlayerBeliefKey, TEXT("true"), 1.0f, ECWBeliefSource::PhysicalInspection, NPC->NPCID);
		GM->WorldSimulation->SetIsolatedNPCBelief(NPC->NPCID, SelfBeliefKey, TEXT("true"), 1.0f, ECWBeliefSource::PhysicalInspection, NPC->NPCID);
		ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, TEXT("Service_AnalyzePoison"), RelScore, NPC->DialogueState);
		ReactionMood = ECWEmotion::Cooperative;
	}
	else if (Choice.ChoiceID == FName(TEXT("Dyn_Action_BuyLockpick")) && GM && GM->WorldSimulation && NPC)
	{
		if (GM->WorldSimulation->RemoveItemStack(FName(TEXT("Player_Inventory")), FName(TEXT("Item_PlayerCoins")), 25))
		{
			GM->WorldSimulation->AddItemStack(FName(TEXT("Player_Inventory")), FCWItemStack(FName(TEXT("Item_LockpickSet")), 1, false, NPC->NPCID, 0.3f, 25));
			ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, TEXT("Trade_BuyLockpick"), RelScore, NPC->DialogueState);
			ReactionMood = ECWEmotion::Cooperative;
		}
	}
	else if (Choice.ChoiceID == FName(TEXT("Dyn_Action_OpenVent")) && GM && GM->WorldSimulation && NPC)
	{
		if (GM->WorldSimulation->RemoveItemStack(FName(TEXT("Player_Inventory")), FName(TEXT("Item_PlayerCoins")), 15))
		{
			const FName VentUnlockedKey = Reg ? FName(*Reg->GetMetadataString(TEXT("VentUnlockedTruthKey"), TEXT("Truth.Vent.Unlocked"))) : FName(TEXT("Truth.Vent.Unlocked"));
			const FName VentGateID = Reg ? FName(*Reg->GetMetadataString(TEXT("VentGateID"), TEXT("Gate_EscapeVent"))) : FName(TEXT("Gate_EscapeVent"));
			GM->WorldSimulation->SetWorldTruth(VentUnlockedKey, TEXT("true"));
			GM->WorldSimulation->EmitEvent(FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Gate.Open")), false), NPC->NPCID, VentGateID, TEXT("{\"Reason\":\"DynAction\"}"));
			ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, TEXT("Access_EscapeVent"), RelScore, NPC->DialogueState);
			ReactionMood = ECWEmotion::Cooperative;
		}
	}
	else if (ChoiceIDStr.StartsWith(TEXT("Dyn_Action_InspectTarget_")) && NPC)
	{
		const FName SuspectID(*ChoiceIDStr.RightChop(FString(TEXT("Dyn_Action_InspectTarget_")).Len()));
		UCWTwoBeatExecutionService::StartTwoBeatActionForNPC(World, NPC, ECWTwoBeatActionType::InspectTarget, SuspectID, ReactionLine);
		ReactionMood = ECWEmotion::Alert;
	}
	else if (Choice.ChoiceID == FName(TEXT("Dyn_Action_ProvokeRival")) && GM && GM->WorldSimulation && NPC)
	{
		ChoicesTaken.Add(Choice.ChoiceID);
		const FString ProvokeRuleKey = Reg ? Reg->GetMetadataString(TEXT("ProvokeRivalRuleKey"), TEXT("Claim_LawTargetsRival")) : TEXT("Claim_LawTargetsRival");
		const FName ProvokeBeliefKey = Reg ? FName(*Reg->GetMetadataString(TEXT("ProvokeRivalBeliefKey"), TEXT("Belief.Rival.LawTargetsCargo"))) : FName(TEXT("Belief.Rival.LawTargetsCargo"));
		ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, ProvokeRuleKey, RelScore, NPC->DialogueState);
		ReactionMood = ECWEmotion::Hostile;
		FName LawNPCID;
		if (Reg)
		{
			for (const TPair<FName, FCWSceneNPCSpec>& Pair : Reg->GetNPCSpecMap())
			{
				const FCWSceneNPCSpec& OtherSpec = Pair.Value;
				if (UCWCausalOntologyLibrary::GetNPCCapabilities(OtherSpec.NPCID).Contains(ECWNPCCapability::EnforceLaw))
				{
					LawNPCID = OtherSpec.NPCID;
					break;
				}
			}
		}
		if (!LawNPCID.IsNone())
		{
			GM->WorldSimulation->ModifyRelation(NPC->NPCID, LawNPCID, -60, false);
		}
		if (UCWNPCStrategyService* StrategySvc = World ? World->GetSubsystem<UCWNPCStrategyService>() : nullptr)
		{
			StrategySvc->NotifyPlayerClaimOrEvidence(NPC->NPCID, ProvokeBeliefKey, TEXT("true"), 0.85f, NAME_None, TEXT("Player provoked rival against law authority"));
		}
	}

	if (QuestWeb)
	{
		QuestWeb->EvaluateAllActiveQuests();
	}

	if (ReactionLine.IsEmpty())
	{
		ReactionLine = TEXT("我明白了，容我自行斟酌处理。");
	}
	ActiveTopicResponseText = ReactionLine;
	ActiveTopicEmotion = ReactionMood;
	bHasActiveTopicResponse = true;
	AppendHistoryEntry(NPCSpeakerName, ReactionLine, ReactionMood, false);
	return true;
}

FString UCWDialogueSession::GetCurrentDialogueFullText() const
{
	return !ActiveTopicResponseText.IsEmpty()
		? ActiveTopicResponseText
		: ResolveDynamicOpeningText();
}

void UCWDialogueSession::EndSession()
{
	bIsEnded = true;
	UE_LOG(LogCW, Log, TEXT("[DialogueSession] 统一语境对话会话结束。"));
	OnSessionEnded.Broadcast();
}
