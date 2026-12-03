// Copyright CausalWorld Project. All Rights Reserved.

#include "Dialogue/CWDialogueSession.h"
#include "Dialogue/CWDialogueScriptAsset.h"
#include "Dialogue/CWTopicCardDataAsset.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWWorldSimulation.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Character/CWNPCCharacter.h"
#include "AI/CWAIController.h"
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

bool UCWDialogueSession::IsUsingFlatTopicCards() const
{
	return ActiveTopicCards != nullptr && ActiveTopicCards->Cards.Num() > 0 &&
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
	if (IsUsingFlatTopicCards() && bHasActiveTopicResponse && !ActiveTopicResponseText.IsEmpty())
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
	if (IsUsingFlatTopicCards() && bHasActiveTopicResponse)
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
