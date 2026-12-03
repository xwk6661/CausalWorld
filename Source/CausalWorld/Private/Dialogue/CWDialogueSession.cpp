// Copyright CausalWorld Project. All Rights Reserved.

#include "Dialogue/CWDialogueSession.h"
#include "Dialogue/CWDialogueScriptAsset.h"
#include "Dialogue/CWTopicCardDataAsset.h"
#include "Dialogue/CWTextAssembler.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWCausalOntologyLibrary.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Interaction/CWActionValidator.h"
#include "Character/CWNPCCharacter.h"
#include "AI/CWAIController.h"
#include "AI/CWNPCCognitiveComponent.h"
#include "AI/CWCognitiveScheduler.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWHUD.h"
#include "Core/CWLog.h"

UCWDialogueSession::UCWDialogueSession()
{
	CurrentNodeID = NAME_None;
	bIsEnded = true;
	bPlayedTailInSession = false;
	LastPlayedTailText.Empty();
	TailCooldownTurns = 0;
}

void UCWDialogueSession::SetTopicCardAsset(UCWTopicCardDataAsset* InTopicCards)
{
	ActiveTopicCards = InTopicCards;
}

void UCWDialogueSession::SetDynamicContextMode(bool bEnabled)
{
	bUseDynamicContextMode = bEnabled;
	if (bUseDynamicContextMode && CachedNPC.IsValid())
	{
		ActiveTopicResponseText = ResolveDynamicOpeningText();
		bHasActiveTopicResponse = !ActiveTopicResponseText.IsEmpty();
	}
}

FString UCWDialogueSession::ResolveDynamicOpeningText() const
{
	ACWNPCCharacter* NPC = CachedNPC.Get();
	if (!NPC)
	{
		return TEXT("对方正打量着你，等待你开口。");
	}

	// 1. 优先 0ms 读取随上一次异步认知规划预烘焙的 GreetingBrief
	if (UCWNPCCognitiveComponent* Cog = NPC->GetCognitiveComponent())
	{
		const FString Brief = Cog->GetValidGreetingBrief();
		if (!Brief.IsEmpty())
		{
			return Brief;
		}
	}

	// 2. 若 Epoch 已更新或离线熔断，无缝降级读取扁平加权规则库
	if (UWorld* World = NPC->GetWorld())
	{
		if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
		{
			if (!GM->TextAssembler)
			{
				GM->TextAssembler = NewObject<UCWTextAssembler>(GM);
			}
			const int32 Rel = GM->WorldState ? GM->WorldState->GetRelation(NPC->NPCID, FName(TEXT("Player")), 0) : 0;
			FString Tag = TEXT("Greeting_Default");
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
	return TEXT("修道院封锁期间各司其职，有话直说吧。");
}

bool UCWDialogueSession::IsUsingFlatTopicCards() const
{
	return !bUseDynamicContextMode && ActiveTopicCards != nullptr && ActiveTopicCards->Cards.Num() > 0 &&
		CurrentNodeID == FName(TEXT("Greeting"));
}

void UCWDialogueSession::StartSession(
	UCWDialogueScriptAsset* InScript,
	FName EntryNodeID,
	ACWNPCCharacter* InNPC,
	APawn* InPlayer)
{
	if (ActiveScript != InScript)
	{
		ChoicesTaken.Empty();
		VisitedNodes.Empty();
	}
	ActiveScript = InScript;
	CachedNPC = InNPC;
	CachedPlayer = InPlayer;
	bIsEnded = false;
	bPlayedTailInSession = false;
	bIsRevisitToCurrentNode = false;
	ActiveTopicResponseText.Empty();
	bHasActiveTopicResponse = false;
	ActiveTopicEmotion = ECWEmotion::Calm;
	ActiveTopicBranchID = NAME_None;
	ConversationHistory.Reset();

	if (InNPC && InNPC->TopicCardAsset)
	{
		ActiveTopicCards = InNPC->TopicCardAsset;
	}

	if (bUseDynamicContextMode)
	{
		CurrentNodeID = FName(TEXT("Greeting"));
		ActiveTopicResponseText = ResolveDynamicOpeningText();
		bHasActiveTopicResponse = !ActiveTopicResponseText.IsEmpty();
		AppendHistoryEntry(
			(InNPC && !InNPC->DisplayName.IsEmpty()) ? InNPC->DisplayName.ToString() : TEXT("对方"),
			ActiveTopicResponseText,
			ECWEmotion::Calm,
			false);
		return;
	}

	if (!ActiveScript || ActiveScript->Nodes.Num() == 0)
	{
		UE_LOG(LogCW, Warning, TEXT("[DialogueSession] 启动失败：对白脚本资源无效或为空。"));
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

const FCWDialogueNode* UCWDialogueSession::GetCurrentNode() const
{
	if (!ActiveScript || CurrentNodeID.IsNone())
	{
		return nullptr;
	}
	return ActiveScript->FindNode(CurrentNodeID);
}

bool UCWDialogueSession::IsSubHubExhausted(const FCWDialogueChoice& Choice, TSet<FName>& VisitedCheckSet) const
{
	if (!ActiveScript || Choice.bIsExit || Choice.TargetNodeID.IsNone() || Choice.TargetNodeID == FName(TEXT("end")))
	{
		return false;
	}
	const FString TargetStr = Choice.TargetNodeID.ToString();
	if (Choice.TargetNodeID == FName(TEXT("Greeting")) ||
		Choice.TargetNodeID == CurrentNodeID ||
		(TargetStr.StartsWith(TEXT("Open")) && TargetStr.EndsWith(TEXT("Tray"))))
	{
		return false;
	}

	// 只有在该子话题节点已经被玩家亲耳听取过（VisitedNodes）时，才判断其是否可自动收拢
	if (!VisitedNodes.Contains(Choice.TargetNodeID))
	{
		return false;
	}
	if (VisitedCheckSet.Contains(Choice.TargetNodeID))
	{
		return true;
	}
	VisitedCheckSet.Add(Choice.TargetNodeID);

	const FCWDialogueNode* TargetNode = ActiveScript->FindNode(Choice.TargetNodeID);
	if (!TargetNode)
	{
		return true;
	}

	// 若目标节点内仍有未完结、未消费的非导航/非退出口子分支（或受银币门槛暂锁的未购买项），保留该子枢纽入口
	FString IgnoredReason;
	for (const FCWDialogueChoice& SubChoice : TargetNode->Choices)
	{
		if (SubChoice.bIsExit || SubChoice.TargetNodeID.IsNone() || SubChoice.TargetNodeID == FName(TEXT("end")))
		{
			continue;
		}
		const FString SubTargetStr = SubChoice.TargetNodeID.ToString();
		if (SubChoice.TargetNodeID == FName(TEXT("Greeting")) ||
			SubChoice.TargetNodeID == CurrentNodeID ||
			SubChoice.TargetNodeID == Choice.TargetNodeID ||
			(SubTargetStr.StartsWith(TEXT("Open")) && SubTargetStr.EndsWith(TEXT("Tray"))))
		{
			continue;
		}

		if (SubChoice.bOneShot && ChoicesTaken.Contains(SubChoice.ChoiceID))
		{
			continue;
		}
		// 若仅因暂缺银币被前置门槛拦下（尚未买断/执行），仍允许玩家存够钱后折返该话题
		if (SubChoice.RequiredMinCoins > 0 && !CanChooseOption(SubChoice, IgnoredReason))
		{
			return false;
		}
		if (CanChooseOption(SubChoice, IgnoredReason) && !IsSubHubExhausted(SubChoice, VisitedCheckSet))
		{
			return false;
		}
	}

	return true;
}

void UCWDialogueSession::AppendHistoryEntry(const FString& SpeakerName, const FString& LineText, ECWEmotion Emotion, bool bIsPlayerLine)
{
	const FString Trimmed = LineText.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return;
	}

	FCWDialogueHistoryEntry Entry;
	Entry.SpeakerName = SpeakerName.IsEmpty() ? TEXT("对方") : SpeakerName;
	Entry.LineText = Trimmed;
	Entry.Emotion = Emotion;
	Entry.bIsPlayerLine = bIsPlayerLine;
	ConversationHistory.Add(MoveTemp(Entry));
}

bool UCWDialogueSession::HasEligibleChildTopics(FName ParentTopicID) const
{
	if (!IsUsingFlatTopicCards() || ParentTopicID.IsNone())
	{
		return false;
	}

	const UCWWorldState* WS = nullptr;
	const UCWSpecialStatsComponent* Stats = nullptr;
	if (APawn* Player = CachedPlayer.Get())
	{
		Stats = Player->FindComponentByClass<UCWSpecialStatsComponent>();
		if (UWorld* World = Player->GetWorld())
		{
			if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
			{
				WS = GM->WorldState;
			}
		}
	}

	for (const FCWDialogueTopicCard& Card : ActiveTopicCards->Cards)
	{
		if (Card.ParentTopicID != ParentTopicID)
		{
			continue;
		}
		if (Card.ConsumeMode == ECWTopicConsumeMode::Once && ChoicesTaken.Contains(Card.TopicID))
		{
			continue;
		}
		if (Card.ConsumeMode == ECWTopicConsumeMode::RepeatableUntilFact && !Card.ConsumeUntilKey.IsNone() && WS)
		{
			const FString KeyStr = Card.ConsumeUntilKey.ToString();
			const bool bReached = KeyStr.StartsWith(TEXT("Truth.")) ? WS->IsWorldTruthTrue(Card.ConsumeUntilKey)
				: (KeyStr.StartsWith(TEXT("Belief.")) ? WS->IsNPCBeliefTrue(Card.ConsumeUntilKey)
				: WS->HasGlobalFact(Card.ConsumeUntilKey));
			if (bReached)
			{
				continue;
			}
		}
		if (!UCWTopicCardDataAsset::EvaluateConditionFormula(Card.ConditionFormula, WS, Stats, ChoicesTaken))
		{
			continue;
		}
		return true;
	}
	return false;
}

TArray<FCWDialogueChoice> UCWDialogueSession::GetAvailableChoices() const
{
	TArray<FCWDialogueChoice> Result;

	// v3.0 动态语境选项生成器：0 分支树、0 填表、依据三项状态实时生成 2~4 个自然 RPG 选项
	if (bUseDynamicContextMode && CachedNPC.IsValid())
	{
		ACWNPCCharacter* NPC = CachedNPC.Get();
		UWorld* World = NPC->GetWorld();
		ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
		const UCWWorldState* WS = GM ? GM->WorldState : nullptr;
		const FName NPCID = NPC->NPCID;
		const FName PlayerInv(TEXT("Player_Inventory"));

		// ① 常驻试探近况 / 询问看法 (非敌对态)
		if (!NPC->IsCombatActive() && (!WS || WS->GetRelation(NPCID, FName(TEXT("Player")), 0) > -50))
		{
			FCWDialogueChoice AskStatus;
			AskStatus.ChoiceID = FName(TEXT("Dyn_AskStatus"));
			AskStatus.ChoiceText = FText::FromString(TEXT("试探近况，询问眼下局势的看法"));
			AskStatus.Channel = ECWInteractionChannel::Channel1_NativeDirect;
			Result.Add(AskStatus);
		}

		// ② 出示物证：[出示：<物品名>] (背包内具线索/物证属性且尚未向该 NPC 出示过)
		if (WS)
		{
			if (const FCWItemStackContainer* Inv = WS->FindContainer(PlayerInv))
			{
				for (const FCWItemStack& Stk : Inv->Stacks)
				{
					if (Stk.Count <= 0 || Stk.ItemID == FName(TEXT("Item_PlayerCoins")) ||
						Stk.ItemID == FName(TEXT("Item_Ration")) || Stk.ItemID == FName(TEXT("Item_Potion_Health")))
					{
						continue;
					}
					const FName ShowID(*FString::Printf(TEXT("Dyn_Present_%s_%s"), *NPCID.ToString(), *Stk.ItemID.ToString()));
					if (ChoicesTaken.Contains(ShowID))
					{
						continue;
					}
					const TArray<ECWCausalProperty> Props = UCWCausalOntologyLibrary::GetEntityProperties(Stk.ItemID);
					if (Props.Num() == 0)
					{
						continue;
					}
					FCWDialogueChoice PresentChoice;
					PresentChoice.ChoiceID = ShowID;
					PresentChoice.ChoiceText = FText::FromString(FString::Printf(TEXT("[出示：%s]"), *FCWItemUtils::GetItemDisplayName(Stk.ItemID).ToString()));
					PresentChoice.RequiredItemID = Stk.ItemID;
					PresentChoice.Channel = ECWInteractionChannel::Channel3_EvidenceLeverage;
					Result.Add(PresentChoice);
				}
			}
		}

		// ③ 提及发现：[告知：<线索简述>] (玩家已调查获取但目标 NPC 局部认知尚未包含)
		if (WS)
		{
			struct FClaimCandidate { FName FactOrTruthKey; FName ClaimKey; FString Label; };
			TArray<FClaimCandidate> Candidates = {
				{ FName(TEXT("Fact_Mirehaven_CorpseExamined")), FName(TEXT("Belief.PlayerClaim.CorpsePoisoned")), TEXT("信使口唇发青疑似中毒而非疫病") },
				{ FName(TEXT("Fact_Mirehaven_DornCrateExamined")), FName(TEXT("Belief.PlayerClaim.DornHasAconite")), TEXT("商队药箱内藏有乌头碱残粉") },
				{ FName(TEXT("Fact_Mirehaven_CellarExamined")), FName(TEXT("Belief.PlayerClaim.CorvusSmuggling")), TEXT("地窖暗箱留有院长私酒印鉴") },
				{ FName(TEXT("Truth.CipherBox.Destroyed")), FName(TEXT("Belief.PlayerClaim.CipherBurned")), TEXT("王室加密铁匣已在壁炉中烧毁") }
			};

			// 若玩家已在背身栽赃了物品给多恩/科沃斯，动态解锁指向性举报选项！
			if (WS->IsWorldTruthTrue(FName(TEXT("Truth.ItemPlanted.Item_AconiteResidue.NPC_CaravanMasterDorn"))) ||
				WS->IsWorldTruthTrue(FName(TEXT("Truth.ItemPlanted.Item_SedativeVial.NPC_CaravanMasterDorn"))))
			{
				Candidates.Insert({ FName(TEXT("")), FName(TEXT("Belief.PlayerClaim.DornCarriesContraband")), TEXT("多恩贴身口袋里藏着可疑违禁剧毒") }, 0);
			}
			if (WS->IsWorldTruthTrue(FName(TEXT("Truth.ItemPlanted.Item_CipherBox.NPC_AbbotCorvus"))) ||
				WS->IsWorldTruthTrue(FName(TEXT("Truth.ItemPlanted.Item_SedativeVial.NPC_AbbotCorvus"))))
			{
				Candidates.Insert({ FName(TEXT("")), FName(TEXT("Belief.PlayerClaim.CorvusCarriesContraband")), TEXT("科沃斯院长怀里藏着违禁物证") }, 0);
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
				ClaimChoice.Channel = ECWInteractionChannel::Channel1_NativeDirect;
				Result.Add(ClaimChoice);
			}
		}

		// ④ 职能/语境动作 (依据 NPC 能力动态出现)
		const TArray<ECWNPCCapability> Caps = UCWCausalOntologyLibrary::GetEffectiveNPCCapabilities(NPCID, NPC->ActionRuleSet);
		if (Caps.Contains(ECWNPCCapability::AnalyzeSubstance) && WS)
		{
			const bool bHasVial = WS->HasItem(PlayerInv, FName(TEXT("Item_SedativeVial")), 1);
			const bool bHasResidue = WS->HasItem(PlayerInv, FName(TEXT("Item_AconiteResidue")), 1);
			if ((bHasVial || bHasResidue) && !WS->IsNPCBeliefTrue(FName(TEXT("Belief.Player.PoisonIsAconite"))))
			{
				FCWDialogueChoice Svc;
				Svc.ChoiceID = FName(TEXT("Dyn_Action_AnalyzePoison"));
				Svc.ChoiceText = FText::FromString(TEXT("[委托化验：请涅拉检验残余毒物成分]"));
				Result.Add(Svc);
			}
			if (!WS->HasItem(PlayerInv, FName(TEXT("Item_LockpickSet")), 1))
			{
				FCWDialogueChoice BuyTools;
				BuyTools.ChoiceID = FName(TEXT("Dyn_Action_BuyLockpick"));
				BuyTools.ChoiceText = FText::FromString(TEXT("[交易：花 25 枚银币购买撬锁器具]"));
				BuyTools.RequiredMinCoins = 25;
				Result.Add(BuyTools);
			}
			if (!WS->IsWorldTruthTrue(FName(TEXT("Truth.Vent.Unlocked"))))
			{
				FCWDialogueChoice VentBribe;
				VentBribe.ChoiceID = FName(TEXT("Dyn_Action_OpenVent"));
				VentBribe.ChoiceText = FText::FromString(TEXT("[交易：花 15 枚银币买通地窖通风铁栅]"));
				VentBribe.RequiredMinCoins = 15;
				Result.Add(VentBribe);
			}
		}
		if (Caps.Contains(ECWNPCCapability::EnforceLaw))
		{
			FCWDialogueChoice InspectDorn;
			InspectDorn.ChoiceID = FName(TEXT("Dyn_Action_InspectDorn"));
			InspectDorn.ChoiceText = FText::FromString(TEXT("[指证：请裁判官当场搜查商队领队多恩]"));
			Result.Add(InspectDorn);

			FCWDialogueChoice InspectCorvus;
			InspectCorvus.ChoiceID = FName(TEXT("Dyn_Action_InspectCorvus"));
			InspectCorvus.ChoiceText = FText::FromString(TEXT("[指证：请裁判官当场搜查院长科沃斯]"));
			Result.Add(InspectCorvus);
		}
		if (Caps.Contains(ECWNPCCapability::HostileRival) && WS && !ChoicesTaken.Contains(FName(TEXT("Dyn_Action_ProvokeDorn"))))
		{
			FCWDialogueChoice Provoke;
			Provoke.ChoiceID = FName(TEXT("Dyn_Action_ProvokeDorn"));
			Provoke.ChoiceText = FText::FromString(TEXT("[挑拨：暗示维尔已盯上商队准备没收货物]"));
			Result.Add(Provoke);
		}

		// ⑤ 离开对话
		FCWDialogueChoice LeaveChoice;
		LeaveChoice.ChoiceID = FName(TEXT("Topic_Leave"));
		LeaveChoice.ChoiceText = FText::FromString(TEXT("暂且告辞，稍后再谈"));
		LeaveChoice.bIsExit = true;
		LeaveChoice.TargetNodeID = FName(TEXT("end"));
		Result.Add(LeaveChoice);
		return Result;
	}

	// FNV / 极乐迪斯科递进式话题卡模式：支持按 ParentTopicID 钻取子分支并展示“返回总纲”
	if (IsUsingFlatTopicCards())
	{
		const UCWWorldState* WS = nullptr;
		const UCWSpecialStatsComponent* Stats = nullptr;
		if (APawn* Player = CachedPlayer.Get())
		{
			Stats = Player->FindComponentByClass<UCWSpecialStatsComponent>();
			if (UWorld* World = Player->GetWorld())
			{
				if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
				{
					WS = GM->WorldState;
				}
			}
		}

		auto IsCardEligible = [&](const FCWDialogueTopicCard& Card, bool bAllowReentryIfHasChildren) -> bool
		{
			const bool bAlreadyTakenOnce = (Card.ConsumeMode == ECWTopicConsumeMode::Once && ChoicesTaken.Contains(Card.TopicID));
			if (bAlreadyTakenOnce)
			{
				if (bAllowReentryIfHasChildren && ActiveTopicBranchID.IsNone() && HasEligibleChildTopics(Card.TopicID))
				{
					return true;
				}
				return false;
			}
			if (Card.ConsumeMode == ECWTopicConsumeMode::RepeatableUntilFact && !Card.ConsumeUntilKey.IsNone() && WS)
			{
				const FString KeyStr = Card.ConsumeUntilKey.ToString();
				const bool bReached = KeyStr.StartsWith(TEXT("Truth.")) ? WS->IsWorldTruthTrue(Card.ConsumeUntilKey)
					: (KeyStr.StartsWith(TEXT("Belief.")) ? WS->IsNPCBeliefTrue(Card.ConsumeUntilKey)
					: WS->HasGlobalFact(Card.ConsumeUntilKey));
				if (bReached)
				{
					return false;
				}
			}
			return UCWTopicCardDataAsset::EvaluateConditionFormula(Card.ConditionFormula, WS, Stats, ChoicesTaken);
		};

		TArray<const FCWDialogueTopicCard*> EligibleCards;
		if (!ActiveTopicBranchID.IsNone())
		{
			for (const FCWDialogueTopicCard& Card : ActiveTopicCards->Cards)
			{
				if (Card.ParentTopicID == ActiveTopicBranchID && IsCardEligible(Card, false))
				{
					EligibleCards.Add(&Card);
				}
			}
		}

		const bool bInSubBranch = (!ActiveTopicBranchID.IsNone() && EligibleCards.Num() > 0);
		if (!bInSubBranch)
		{
			EligibleCards.Reset();
			for (const FCWDialogueTopicCard& Card : ActiveTopicCards->Cards)
			{
				if (Card.ParentTopicID.IsNone() && IsCardEligible(Card, true))
				{
					EligibleCards.Add(&Card);
				}
			}
		}

		EligibleCards.StableSort([this](const FCWDialogueTopicCard& A, const FCWDialogueTopicCard& B)
		{
			const bool bVisA = ChoicesTaken.Contains(A.TopicID);
			const bool bVisB = ChoicesTaken.Contains(B.TopicID);
			if (bVisA != bVisB)
			{
				return !bVisA; // 未谈过的鲜活话题优先于曾经谈过但仍有下文的分支入口
			}
			return A.Priority > B.Priority;
		});

		for (const FCWDialogueTopicCard* Card : EligibleCards)
		{
			FCWDialogueChoice C;
			C.ChoiceID = Card->TopicID;
			C.ChoiceText = Card->PromptText;
			C.Channel = Card->Channel;
			const FString EvtStr = Card->DispatchesEvent.ToString();
			if (EvtStr.StartsWith(TEXT("Open")) && EvtStr.EndsWith(TEXT("Tray")))
			{
				C.TargetNodeID = Card->DispatchesEvent;
			}
			else if (EvtStr.Equals(TEXT("end"), ESearchCase::IgnoreCase))
			{
				C.bIsExit = true;
				C.TargetNodeID = FName(TEXT("end"));
			}
			else
			{
				C.TargetNodeID = FName(*FString::Printf(TEXT("Topic_%s"), *Card->TopicID.ToString()));
				C.EventOnSelect = Card->DispatchesEvent;
			}
			Result.Add(MoveTemp(C));
		}

		if (bInSubBranch)
		{
			FCWDialogueChoice ReturnChoice;
			ReturnChoice.ChoiceID = FName(TEXT("Topic_ReturnHub"));
			ReturnChoice.ChoiceText = FText::FromString(TEXT("← 换个话题（返回总纲）"));
			ReturnChoice.bIsExit = false;
			ReturnChoice.TargetNodeID = FName(TEXT("Greeting"));
			Result.Add(ReturnChoice);
		}

		FCWDialogueChoice ExitChoice;
		ExitChoice.ChoiceID = FName(TEXT("Topic_Leave"));
		ExitChoice.ChoiceText = FText::FromString(TEXT("暂且告辞，我再四处查探"));
		ExitChoice.bIsExit = true;
		ExitChoice.TargetNodeID = FName(TEXT("end"));
		Result.Add(ExitChoice);
		return Result;
	}

	const FCWDialogueNode* Node = GetCurrentNode();
	if (!Node)
	{
		return Result;
	}

	for (const FCWDialogueChoice& Choice : Node->Choices)
	{
		// 过滤已被执行过的一次性选项 (OneShot)
		if (Choice.bOneShot && ChoicesTaken.Contains(Choice.ChoiceID))
		{
			continue;
		}
		// 过滤子分支已全部耗尽且已读过的叙事子枢纽（极乐迪斯科式防重复）
		TSet<FName> CycleGuard;
		if (IsSubHubExhausted(Choice, CycleGuard))
		{
			continue;
		}
		Result.Add(Choice);
	}
	return Result;
}

bool UCWDialogueSession::CanChooseOption(const FCWDialogueChoice& Choice, FString& OutDisabledReason) const
{
	OutDisabledReason.Empty();

	// 1. 一次性选项校验
	if (Choice.bOneShot && ChoicesTaken.Contains(Choice.ChoiceID))
	{
		OutDisabledReason = TEXT("该事项已办结");
		return false;
	}

	// 2. 玩家背包关键道具与世界事实/认知门槛校验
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
			const FString FriendlyItemName = FCWItemUtils::GetItemDisplayName(Choice.RequiredItemID).ToString();
			OutDisabledReason = FString::Printf(TEXT("缺少必要信物: 【%s】"), *FriendlyItemName);
			return false;
		}
	}

	if (!Choice.RequiredFactID.IsNone())
	{
		if (!WS || !WS->HasGlobalFact(Choice.RequiredFactID))
		{
			OutDisabledReason = TEXT("尚未掌握对应线索事实");
			return false;
		}
	}

	if (!Choice.RequiredTruthKey.IsNone())
	{
		if (!WS || !WS->IsWorldTruthTrue(Choice.RequiredTruthKey))
		{
			OutDisabledReason = TEXT("世界状态尚未达成");
			return false;
		}
	}

	if (!Choice.ForbiddenTruthKey.IsNone())
	{
		if (WS && WS->IsWorldTruthTrue(Choice.ForbiddenTruthKey))
		{
			OutDisabledReason = TEXT("当前情境下不再适用");
			return false;
		}
	}

	if (!Choice.RequiredBeliefKey.IsNone())
	{
		if (!WS || !WS->IsNPCBeliefTrue(Choice.RequiredBeliefKey))
		{
			OutDisabledReason = TEXT("尚未印证对应认知");
			return false;
		}
	}

	if (!Choice.ForbiddenBeliefKey.IsNone())
	{
		if (WS && WS->IsNPCBeliefTrue(Choice.ForbiddenBeliefKey))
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

	// 3. SPECIAL 核心属性与口才技能门槛检定
	if (Choice.RequiredMinStatValue > 0 && !Choice.RequiredStatName.IsNone())
	{
		int32 CurrentVal = 0;
		if (APawn* Player = CachedPlayer.Get())
		{
			if (UCWSpecialStatsComponent* Stats = Player->FindComponentByClass<UCWSpecialStatsComponent>())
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

bool UCWDialogueSession::ChooseOption(int32 OptionIndex)
{
	TArray<FCWDialogueChoice> Available = GetAvailableChoices();
	if (!Available.IsValidIndex(OptionIndex))
	{
		return false;
	}

	const FCWDialogueChoice& Choice = Available[OptionIndex];
	FString Reason;
	if (!CanChooseOption(Choice, Reason))
	{
		UE_LOG(LogCW, Display, TEXT("[DialogueSession] 选项不可用，被拦截: %s"), *Reason);
		return false;
	}

	const FString NPCSpeakerName = CachedNPC.IsValid() && !CachedNPC->DisplayName.IsEmpty()
		? CachedNPC->DisplayName.ToString()
		: TEXT("对方");

	// v3.0 动态语境选项执行：0ms 即时规则反应 + 异步事件驱动认知规划
	if (bUseDynamicContextMode && CachedNPC.IsValid())
	{
		if (Choice.bIsExit || Choice.TargetNodeID == FName(TEXT("end")))
		{
			EndSession();
			return true;
		}

		ACWNPCCharacter* NPC = CachedNPC.Get();
		UWorld* World = NPC->GetWorld();
		ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
		UCWCognitiveScheduler* CogScheduler = World ? World->GetSubsystem<UCWCognitiveScheduler>() : nullptr;
		if (GM && !GM->TextAssembler)
		{
			GM->TextAssembler = NewObject<UCWTextAssembler>(GM);
		}

		const FString ChoiceIDStr = Choice.ChoiceID.ToString();
		const int32 RelScore = (GM && GM->WorldState) ? GM->WorldState->GetRelation(NPC->NPCID, FName(TEXT("Player")), 0) : 0;
		AppendHistoryEntry(TEXT("你"), Choice.ChoiceText.ToString(), ECWEmotion::Calm, true);

		FString ReactionLine;
		ECWEmotion ReactionMood = ECWEmotion::Calm;

		if (Choice.ChoiceID == FName(TEXT("Dyn_AskStatus")))
		{
			ReactionLine = ResolveDynamicOpeningText();
		}
		else if (ChoiceIDStr.StartsWith(TEXT("Dyn_Present_")))
		{
			ChoicesTaken.Add(Choice.ChoiceID);
			const FName ItemID = Choice.RequiredItemID;
			const FName PlayerInv(TEXT("Player_Inventory"));

			// 0ms 硬门禁处理特定物证交付/交易/拆穿
			if (NPC->NPCID == FName(TEXT("NPC_InquisitorVael")) && ItemID == FName(TEXT("Item_FakePlagueNote")) && GM && GM->WorldState && GM->WorldSimulation)
			{
				const bool bSuspectsPoison = GM->WorldState->IsNPCBeliefTrue(FName(TEXT("Belief.Vael.SuspectsPoison")));
				if (bSuspectsPoison)
				{
					GM->WorldSimulation->RemoveItemStack(PlayerInv, ItemID, 1);
					GM->WorldSimulation->AddBounty(FName(TEXT("Player")), 15);
					ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, TEXT("Present_Item_FakePlagueNote_Suspect"), RelScore, NPC->DialogueState);
					ReactionMood = ECWEmotion::Hostile;
				}
				else
				{
					GM->WorldSimulation->RemoveItemStack(PlayerInv, ItemID, 1);
					GM->WorldSimulation->AddItemStack(PlayerInv, FCWItemStack(FName(TEXT("Item_RoyalPass")), 1, false, NPC->NPCID, 0.1f, 150));
					ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, TEXT("Present_Item_FakePlagueNote_Clean"), RelScore, NPC->DialogueState);
					ReactionMood = ECWEmotion::Cooperative;
				}
			}
			else if (NPC->NPCID == FName(TEXT("NPC_InquisitorVael")) && ItemID == FName(TEXT("Item_CipherBox")) && GM && GM->WorldSimulation)
			{
				GM->WorldSimulation->MoveItem(PlayerInv, NPC->GetPocketContainerID(), ItemID, 1);
				GM->WorldSimulation->AddItemStack(PlayerInv, FCWItemStack(FName(TEXT("Item_RoyalPass")), 1, false, NPC->NPCID, 0.1f, 150));
				ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, TEXT("Present_Item_CipherBox"), RelScore, NPC->DialogueState);
				ReactionMood = ECWEmotion::Cooperative;
			}
			else if (NPC->NPCID == FName(TEXT("NPC_AbbotCorvus")) && (ItemID == FName(TEXT("Item_CellarLedger")) || ItemID == FName(TEXT("Item_CipherBox"))) && GM && GM->WorldSimulation)
			{
				if (ItemID == FName(TEXT("Item_CipherBox")))
				{
					GM->WorldSimulation->MoveItem(PlayerInv, NPC->GetPocketContainerID(), ItemID, 1);
				}
				GM->WorldSimulation->AddItemStack(PlayerInv, FCWItemStack(FName(TEXT("Item_BellTowerKey")), 1, false, NPC->NPCID, 0.2f, 80));
				ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, FString::Printf(TEXT("Present_%s"), *ItemID.ToString()), RelScore, NPC->DialogueState);
				ReactionMood = ECWEmotion::Fearful;
			}
			else if (NPC->NPCID == FName(TEXT("NPC_CaravanMasterDorn")) && (ItemID == FName(TEXT("Item_CipherBox")) || ItemID == FName(TEXT("Item_BlankDecoyBox"))) && GM && GM->WorldSimulation)
			{
				GM->WorldSimulation->MoveItem(PlayerInv, NPC->GetPocketContainerID(), ItemID, 1);
				GM->WorldSimulation->AddItemStack(PlayerInv, FCWItemStack(FName(TEXT("Item_StableKey")), 1, false, NPC->NPCID, 0.2f, 90));
				ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, FString::Printf(TEXT("Present_%s"), *ItemID.ToString()), RelScore, NPC->DialogueState);
				ReactionMood = ECWEmotion::Cooperative;
			}
			else
			{
				ReactionLine = GM->TextAssembler
					? GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, FString::Printf(TEXT("Present_%s"), *ItemID.ToString()), RelScore, NPC->DialogueState)
					: TEXT("把东西拿来我仔细瞧瞧。");
			}

			if (CogScheduler)
			{
				const FName EvClaimKey(*FString::Printf(TEXT("Belief.Presented.%s"), *ItemID.ToString()));
				CogScheduler->NotifyPlayerClaimOrEvidence(NPC->NPCID, EvClaimKey, TEXT("true"), 0.9f, ItemID,
					FString::Printf(TEXT("Player presented %s to %s"), *ItemID.ToString(), *NPC->NPCID.ToString()));
			}
		}
		else if (ChoiceIDStr.StartsWith(TEXT("Dyn_Claim_")))
		{
			ChoicesTaken.Add(Choice.ChoiceID);
			const FString Prefix = FString::Printf(TEXT("Dyn_Claim_%s_"), *NPC->NPCID.ToString());
			const FName ClaimKey(*ChoiceIDStr.RightChop(Prefix.Len()));

			FString RuleTag = TEXT("Action_ClaimReceived");
			if (ClaimKey.ToString().Contains(TEXT("Dorn"))) RuleTag = TEXT("Claim_DornContraband");
			else if (ClaimKey.ToString().Contains(TEXT("Corvus"))) RuleTag = TEXT("Claim_CorvusHidesBox");
			else if (ClaimKey.ToString().Contains(TEXT("CipherBurned"))) RuleTag = TEXT("Claim_CipherBurned");
			else if (ClaimKey.ToString().Contains(TEXT("Corpse"))) RuleTag = TEXT("Claim_CorpseExamined");

			ReactionLine = GM->TextAssembler
				? GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, RuleTag, RelScore, NPC->DialogueState)
				: TEXT("这说法倒有几分蹊跷，我亲自去核查！");

			if (CogScheduler)
			{
				CogScheduler->NotifyPlayerClaimOrEvidence(NPC->NPCID, ClaimKey, TEXT("true"), 0.75f, NAME_None,
					FString::Printf(TEXT("Player claimed %s to %s"), *ClaimKey.ToString(), *NPC->NPCID.ToString()));
			}
		}
		else if (Choice.ChoiceID == FName(TEXT("Dyn_Action_AnalyzePoison")) && GM && GM->WorldSimulation && GM->WorldState)
		{
			GM->WorldSimulation->SetNPCBelief(FName(TEXT("Belief.Player.PoisonIsAconite")), TEXT("true"));
			GM->WorldSimulation->SetIsolatedNPCBelief(NPC->NPCID, FName(TEXT("Belief.Nera.ConfirmedAconite")), TEXT("true"), 1.0f, ECWBeliefSource::PhysicalInspection, NPC->NPCID);
			ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, TEXT("Service_AnalyzePoison"), RelScore, NPC->DialogueState);
			ReactionMood = ECWEmotion::Cooperative;
		}
		else if (Choice.ChoiceID == FName(TEXT("Dyn_Action_BuyLockpick")) && GM && GM->WorldSimulation)
		{
			if (GM->WorldSimulation->RemoveItemStack(FName(TEXT("Player_Inventory")), FName(TEXT("Item_PlayerCoins")), 25))
			{
				GM->WorldSimulation->AddItemStack(FName(TEXT("Player_Inventory")), FCWItemStack(FName(TEXT("Item_LockpickSet")), 1, false, NPC->NPCID, 0.3f, 25));
				ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, TEXT("Trade_BuyLockpick"), RelScore, NPC->DialogueState);
				ReactionMood = ECWEmotion::Cooperative;
			}
		}
		else if (Choice.ChoiceID == FName(TEXT("Dyn_Action_OpenVent")) && GM && GM->WorldSimulation)
		{
			if (GM->WorldSimulation->RemoveItemStack(FName(TEXT("Player_Inventory")), FName(TEXT("Item_PlayerCoins")), 15))
			{
				GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.Vent.Unlocked")), TEXT("true"));
				GM->WorldSimulation->EmitEvent(FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Gate.Open")), false), NPC->NPCID, FName(TEXT("Gate_CellarVent")), TEXT("{\"Reason\":\"DynAction\"}"));
				ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, TEXT("Access_CellarVent"), RelScore, NPC->DialogueState);
				ReactionMood = ECWEmotion::Cooperative;
			}
		}
		else if ((Choice.ChoiceID == FName(TEXT("Dyn_Action_InspectDorn")) || Choice.ChoiceID == FName(TEXT("Dyn_Action_InspectCorvus"))) && GM && GM->InteractionDispatcher)
		{
			const FName SuspectID = (Choice.ChoiceID == FName(TEXT("Dyn_Action_InspectDorn"))) ? FName(TEXT("NPC_CaravanMasterDorn")) : FName(TEXT("NPC_AbbotCorvus"));
			FCWSemanticQueryContext Ctx;
			Ctx.TargetNPCID = NPC->NPCID;
			Ctx.Intent = ECWSocialIntent::ExposeOrAccuse;
			Ctx.OptionalTargetID = SuspectID;
			UCWInteractionFlowDispatcher::ExecuteOfferTraySync(World, NPC, Ctx, ReactionLine);
			ReactionMood = ECWEmotion::Alert;
		}
		else if (Choice.ChoiceID == FName(TEXT("Dyn_Action_ProvokeDorn")) && GM && GM->WorldSimulation)
		{
			ChoicesTaken.Add(Choice.ChoiceID);
			ReactionLine = GM->TextAssembler->QueryContextualRuleLine(NPC->NPCID, TEXT("Claim_VaelTargetsDorn"), RelScore, NPC->DialogueState);
			ReactionMood = ECWEmotion::Hostile;
			if (CogScheduler)
			{
				GM->WorldSimulation->ModifyRelation(NPC->NPCID, FName(TEXT("NPC_InquisitorVael")), -60, false);
				CogScheduler->NotifyPlayerClaimOrEvidence(NPC->NPCID, FName(TEXT("Belief.Dorn.VaelTargetsCargo")), TEXT("true"), 0.85f, NAME_None, TEXT("Player provoked Dorn against Vael"));
			}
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

	// FNV / 极乐迪斯科递进式话题卡模式：记录历史、答复并按子分支钻取或返回总纲
	if (IsUsingFlatTopicCards())
	{
		if (Choice.ChoiceID == FName(TEXT("Topic_ReturnHub")))
		{
			ActiveTopicBranchID = NAME_None;
			ActiveTopicResponseText = TEXT("「说吧，你还想打听院里哪一桩事？」");
			ActiveTopicEmotion = ECWEmotion::Calm;
			bHasActiveTopicResponse = true;
			AppendHistoryEntry(TEXT("你"), Choice.ChoiceText.ToString(), ECWEmotion::Calm, true);
			AppendHistoryEntry(NPCSpeakerName, ActiveTopicResponseText, ActiveTopicEmotion, false);
			if (const FCWDialogueNode* GreetNode = GetCurrentNode())
			{
				OnNodeChanged.Broadcast(*GreetNode);
			}
			return true;
		}

		if (Choice.bIsExit || Choice.TargetNodeID == FName(TEXT("end")))
		{
			EndSession();
			return true;
		}

		for (const FCWDialogueTopicCard& Card : ActiveTopicCards->Cards)
		{
			if (Card.TopicID == Choice.ChoiceID)
			{
				const bool bWasTakenBefore = ChoicesTaken.Contains(Card.TopicID);
				const bool bIsBranchReentry = (bWasTakenBefore && Card.ConsumeMode == ECWTopicConsumeMode::Once && HasEligibleChildTopics(Card.TopicID));
				ChoicesTaken.Add(Card.TopicID);
				VisitedNodes.Add(FName(*FString::Printf(TEXT("Topic_%s"), *Card.TopicID.ToString())));

				ECWEmotion NPCMood = ECWEmotion::Calm;
				if (ACWNPCCharacter* NPC = CachedNPC.Get())
				{
					ACWAIController* AI = NPC->GetCWAIController();
					if (NPC->IsCombatActive() || (AI && AI->GetAlertLevel() == ECWAlertLevel::Hostile))
					{
						NPCMood = ECWEmotion::Hostile;
					}
					else if (AI && AI->GetAlertLevel() == ECWAlertLevel::Suspicious)
					{
						NPCMood = ECWEmotion::Alert;
					}
					else if (NPC->bHasYielded)
					{
						NPCMood = ECWEmotion::Cooperative;
					}
				}

				ActiveTopicResponseText = UCWTopicCardDataAsset::PickCardResponseText(Card, NPCMood, bWasTakenBefore);
				ActiveTopicEmotion = Card.ResponseEmotion;
				bHasActiveTopicResponse = true;

				AppendHistoryEntry(TEXT("你"), Card.PromptText.ToString(), ECWEmotion::Calm, true);
				AppendHistoryEntry(NPCSpeakerName, ActiveTopicResponseText, ActiveTopicEmotion, false);

				if (!bIsBranchReentry && Card.ProducesFacts.Num() > 0)
				{
					UWorld* World = CachedPlayer.IsValid() ? CachedPlayer->GetWorld()
						: (CachedNPC.IsValid() ? CachedNPC->GetWorld() : nullptr);
					if (ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr)
					{
						if (GM->WorldSimulation)
						{
							for (const FName& FactID : Card.ProducesFacts)
							{
								FCWSemanticEntry FactEntry = FCWSemanticEntry::MakeFact(
									FactID,
									FText::FromString(Card.PromptText.ToString()),
									FGameplayTag(),
									FName(TEXT("Player")),
									FGameplayTag(),
									Card.TopicID,
									FGameplayTag());
								GM->WorldSimulation->AddGlobalFact(FactEntry);
							}
						}
					}
				}

				if (!bIsBranchReentry && !Card.DispatchesEvent.IsNone())
				{
					DispatchEvent(Card.DispatchesEvent);
				}

				// 递进分支切换：若该话题有合格子追问则钻入该分支；否则若当前分支已穷尽则折叠回总纲
				if (HasEligibleChildTopics(Card.TopicID))
				{
					ActiveTopicBranchID = Card.TopicID;
				}
				else if (!ActiveTopicBranchID.IsNone() && !HasEligibleChildTopics(ActiveTopicBranchID))
				{
					ActiveTopicBranchID = NAME_None;
				}

				if (const FCWDialogueNode* GreetNode = GetCurrentNode())
				{
					OnNodeChanged.Broadcast(*GreetNode);
				}
				return true;
			}
		}
		return false;
	}

	AppendHistoryEntry(TEXT("你"), Choice.ChoiceText.ToString(), ECWEmotion::Calm, true);

	// 记录一次性选项
	if (Choice.bOneShot)
	{
		ChoicesTaken.Add(Choice.ChoiceID);
	}

	// 派发选项伴生因果事件
	if (!Choice.EventOnSelect.IsNone())
	{
		DispatchEvent(Choice.EventOnSelect);
	}

	// 退出判定
	if (Choice.bIsExit || Choice.TargetNodeID.IsNone() || Choice.TargetNodeID == FName(TEXT("end")))
	{
		EndSession();
		return true;
	}

	// 推进状态机至目标节点
	AdvanceToNode(Choice.TargetNodeID);
	return true;
}

FString UCWDialogueSession::GetCurrentDialogueFullText() const
{
	if ((bUseDynamicContextMode || IsUsingFlatTopicCards()) && bHasActiveTopicResponse && !ActiveTopicResponseText.IsEmpty())
	{
		return ActiveTopicResponseText;
	}

	const FCWDialogueNode* Node = GetCurrentNode();
	if (!Node)
	{
		return TEXT("");
	}

	// 再次折返或重开已听过的节点时：优先采用精简 RevisitText，不复读整段开场/叙事大段
	if (bIsRevisitToCurrentNode)
	{
		if (!Node->RevisitText.IsEmpty())
		{
			return Node->RevisitText.ToString();
		}
		if (!Node->bIsExitNode && (Node->NodeID == FName(TEXT("Greeting")) || Node->Choices.Num() > 1))
		{
			return TEXT("「还有其他要谈的吗？」");
		}
	}

	// C 段语尾抑制机制：若处于连续对话冷却中，不重复追加语尾口癖；传统 RPG 对话不自动强行前置（）情绪动作
	bool bIncludeTail = false;
	if (!Node->TailText.IsEmpty())
	{
		bIncludeTail = (TailCooldownTurns == 0);
	}
	return Node->GetFullDialogueText(bIncludeTail, false);
}

FString UCWDialogueSession::GetCurrentDialogueNarrativeCue() const
{
	if (bUseDynamicContextMode || (IsUsingFlatTopicCards() && bHasActiveTopicResponse))
	{
		return TEXT("");
	}
	const FCWDialogueNode* Node = GetCurrentNode();
	if (!Node || Node->CustomAttitudePrefix.IsEmpty())
	{
		return TEXT("");
	}
	FString Cue = Node->CustomAttitudePrefix.TrimStartAndEnd();
	if (Cue.StartsWith(TEXT("（")) && Cue.EndsWith(TEXT("）")) && Cue.Len() >= 2)
	{
		Cue = Cue.Mid(1, Cue.Len() - 2).TrimStartAndEnd();
	}
	return Cue;
}

void UCWDialogueSession::AdvanceToNode(FName NextNodeID)
{
	if (!ActiveScript)
	{
		EndSession();
		return;
	}

	const FCWDialogueNode* Node = ActiveScript->FindNode(NextNodeID);
	if (!Node)
	{
		UE_LOG(LogCW, Warning, TEXT("[DialogueSession] 找不到节点 '%s'！会话提前终止。"), *NextNodeID.ToString());
		EndSession();
		return;
	}

	CurrentNodeID = NextNodeID;
	bIsRevisitToCurrentNode = VisitedNodes.Contains(NextNodeID);
	VisitedNodes.Add(NextNodeID);

	// C 段语尾防重复冷却管理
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

	// 进入节点时若配置了伴生事件则自动派发
	if (!Node->EventOnEnter.IsNone())
	{
		DispatchEvent(Node->EventOnEnter);
	}

	const FString NPCSpeaker = CachedNPC.IsValid() && !CachedNPC->DisplayName.IsEmpty()
		? CachedNPC->DisplayName.ToString()
		: TEXT("对方");
	AppendHistoryEntry(NPCSpeaker, GetCurrentDialogueFullText(), Node->Emotion, false);

	UE_LOG(LogCW, Log, TEXT("[DialogueSession] 状态机跳转至节点: %s"), *CurrentNodeID.ToString());
	OnNodeChanged.Broadcast(*Node);
}

void UCWDialogueSession::DispatchEvent(FName EventTag)
{
	if (EventTag.IsNone())
	{
		return;
	}

	UWorld* World = nullptr;
	if (ACWNPCCharacter* NPC = CachedNPC.Get())
	{
		World = NPC->GetWorld();
	}
	else if (APawn* Player = CachedPlayer.Get())
	{
		World = Player->GetWorld();
	}

	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	ACWHUD* AIHUD = nullptr;
	if (World)
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			AIHUD = Cast<ACWHUD>(PC->GetHUD());
		}
	}

	// 向唯一写出口 UCWWorldSimulation 发送事务事件
	if (GM && GM->WorldSimulation)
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

	// 所有涉及世界账本、库存、悬赏与 NPC 状态的业务突变均下沉至 UCWInteractionFlowDispatcher 统一处理
	FString NotificationMsg;
	FLinearColor NotificationColor = FLinearColor::White;
	float NotificationDuration = 4.5f;
	UCWInteractionFlowDispatcher::HandleDialogueWorldEvent(
		World,
		EventTag,
		CachedNPC.Get(),
		CachedPlayer.Get(),
		CurrentNodeID,
		NotificationMsg,
		NotificationColor,
		NotificationDuration
	);

	if (AIHUD && !NotificationMsg.IsEmpty())
	{
		AIHUD->ShowNotification(NotificationMsg, NotificationColor, NotificationDuration);
	}
}

void UCWDialogueSession::EndSession()
{
	bIsEnded = true;
	UE_LOG(LogCW, Log, TEXT("[DialogueSession] 对话会话结束，停留节点: %s"), *CurrentNodeID.ToString());
	OnSessionEnded.Broadcast();
}
