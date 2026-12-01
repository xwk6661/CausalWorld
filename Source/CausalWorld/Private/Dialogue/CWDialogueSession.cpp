// Copyright CausalWorld Project. All Rights Reserved.

#include "Dialogue/CWDialogueSession.h"
#include "Dialogue/CWDialogueScriptAsset.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWWorldSimulation.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Character/CWNPCCharacter.h"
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

void UCWDialogueSession::StartSession(
	UCWDialogueScriptAsset* InScript,
	FName EntryNodeID,
	ACWNPCCharacter* InNPC,
	APawn* InPlayer)
{
	ActiveScript = InScript;
	CachedNPC = InNPC;
	CachedPlayer = InPlayer;
	bIsEnded = false;
	bPlayedTailInSession = false;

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

TArray<FCWDialogueChoice> UCWDialogueSession::GetAvailableChoices() const
{
	TArray<FCWDialogueChoice> Result;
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
	const FCWDialogueNode* Node = GetCurrentNode();
	if (!Node)
	{
		return TEXT("");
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
