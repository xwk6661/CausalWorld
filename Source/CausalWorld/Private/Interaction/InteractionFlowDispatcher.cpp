// Copyright CausalWorld Project. All Rights Reserved.

#include "InteractionFlowDispatcher.h"
#include "SpecialStatsComponent.h"
#include "Interaction/CWSmartObjectComponent.h"
#include "TagMatcher.h"
#include "WorldSimulation.h"
#include "WorldState.h"
#include "Quest/PreemptiveFactTracker.h"
#include "Quest/DeclarativeQuestSubsystem.h"
#include "Dialogue/AgentMind.h"
#include "Dialogue/CWTextAssembler.h"
#include "Interaction/ActionValidator.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "Interaction/CWInteractableActor.h"
#include "AI/CWAIController.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWHUD.h"
#include "Character/CWCharacter.h"
#include "Character/CWNPCCharacter.h"
#include "TimerManager.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Core/CWLog.h"

namespace
{
	void RefreshPlayerInventoryStats(UWorldState* WorldState, APawn* PlayerPawn)
	{
		if (!WorldState || !PlayerPawn)
		{
			return;
		}

		USpecialStatsComponent* Stats = PlayerPawn->FindComponentByClass<USpecialStatsComponent>();
		if (!Stats)
		{
			return;
		}

		if (const FItemStackContainer* UpdatedInv = WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
		{
			Stats->RecalculateCarryWeight(UpdatedInv->Stacks);
		}
		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PlayerPawn))
		{
			PlayerChar->UpdateMovementConstraints();
		}
		Stats->OnSpecialStatsChanged.Broadcast();
	}
}

UInteractionFlowDispatcher::UInteractionFlowDispatcher()
{
}

void UInteractionFlowDispatcher::PreviewChannel3Odds(
	USpecialStatsComponent* PlayerStats,
	USpecialStatsComponent* NPCStats,
	int32 LeveragePower,
	int32 BaseDifficulty,
	int32 BreakthroughMod,
	int32& OutFinalThreshold,
	int32& OutDeltaNorm,
	float& OutSuccessProbability,
	ENegotiationBand& OutBand)
{
	// 1. 锚点记忆威慑加成：重大事件 (Severity >= 80) 提高警戒阈值
	int32 AnchorDeterrenceMod = 0;
	if (NPCStats)
	{
		for (const FMemoryEntry& Mem : NPCStats->AnchorLedger)
		{
			if (Mem.Severity >= 80)
			{
				AnchorDeterrenceMod += 15;
			}
		}
	}

	// 2. 性格特质修正：胆怯 (Trait.Craven) 降低交涉抵抗力 -10
	int32 PersonalityMod = 0;
	if (NPCStats && NPCStats->Traits.HasTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Craven")), false)))
	{
		PersonalityMod -= 10;
	}

	// 3. 计算最终阈值：Threshold = Base + Personality - Anchor - Leverage
	OutFinalThreshold = BaseDifficulty + PersonalityMod - AnchorDeterrenceMod - LeveragePower;
	const int32 PlayerSkill = PlayerStats ? PlayerStats->GetSpeech() : 50;
	const int32 RawDelta = PlayerSkill - OutFinalThreshold;
	OutDeltaNorm = RawDelta + BreakthroughMod;

	// 4. 区段归属判定
	// 保底兜底：虽出示有效筹码但技能差距极其巨大 (RawDelta < -20)
	if (RawDelta < -20 && LeveragePower > 0)
	{
		OutBand = ENegotiationBand::FloorProtectionFallback;
		OutSuccessProbability = 0.0f;
	}
	// 绿色确信通过区段：净差值 >= 0，100% 成功
	else if (OutDeltaNorm >= 0)
	{
		OutBand = ENegotiationBand::GreenSuccess;
		OutSuccessProbability = 1.0f;
	}
	// 黄色临界博弈区段：-10 <= RawDelta < 0，基于口才与幸运掷骰
	else if (RawDelta >= -10)
	{
		OutBand = ENegotiationBand::StalemateBand;
		int32 Luck = PlayerStats ? PlayerStats->Luck : 5;
		float BaseP = 0.50f + (RawDelta * 0.04f) + (Luck * 0.05f);
		OutSuccessProbability = FMath::Clamp(BaseP, 0.10f, 0.90f);
	}
	// 红色确定性失败区段
	else
	{
		OutBand = ENegotiationBand::RedFailure;
		OutSuccessProbability = 0.0f;
	}
}

FNegotiationTurnResult UInteractionFlowDispatcher::DispatchInteraction(
	EInteractionChannel Channel,
	USpecialStatsComponent* PlayerStats,
	USpecialStatsComponent* NPCStats,
	UCWSmartObjectComponent* SmartComp,
	FName OfferedPayloadID,
	FName QuestNodeID,
	int64 SaveGameSeed,
	int32 CustomBaseDifficulty)
{
	FNegotiationTurnResult Result;
	Result.Channel = Channel;

	// ---------------------------------------------------------------------------
	// 通道 1: 原生直觉式日常交涉 (0 AI 模型开销)
	// ---------------------------------------------------------------------------
	if (Channel == EInteractionChannel::Channel1_NativeDirect)
	{
		Result.bPassed = true;
		Result.Band = ENegotiationBand::GreenSuccess;
		Result.SuccessProbability = 1.0f;
		Result.FinalThreshold = 0;
		Result.DeltaNorm = 100;
		Result.RouterOutput.Tier = ETier::Decisive;
		Result.RouterOutput.Emotion = EEmotion::Calm;
		Result.RouterOutput.Feedback = EFeedback::FB_01;
		Result.RouterOutput.GapReason = EGapReason::None;

		if (SmartComp)
		{
			SmartComp->TryExecuteNativeTagInteraction(
				PlayerStats ? FName(*PlayerStats->NPCGuid.ToString()) : FName(TEXT("Player")),
				FGameplayTag::RequestGameplayTag(FName(TEXT("SmartObject.Talk.Routine")), false)
			);
		}

		Result.ControlledDialogue = TEXT("北门哨卡守卫：“此地通往北境荒原，目前全城处于戒严状态。请出示合规通行凭证或领主府特别手谕，否则一律禁止擅自放行。”");
		return Result;
	}

	// ---------------------------------------------------------------------------
	// 通道 2: SPECIAL 属性数值硬性检定 (0 AI 模型开销)
	// ---------------------------------------------------------------------------
	if (Channel == EInteractionChannel::Channel2_AttributeCheck)
	{
		const int32 BaseDifficulty = CustomBaseDifficulty;
		const int32 PlayerSpeech = PlayerStats ? PlayerStats->GetSpeech() : 40;
		const int32 PlayerStrength = PlayerStats ? PlayerStats->Strength : 5;
		// 综合有效判定分：综合口才与力量气场
		const int32 EffectiveScore = FMath::Max(PlayerSpeech, PlayerStrength * 10);
		Result.FinalThreshold = BaseDifficulty;
		Result.DeltaNorm = EffectiveScore - BaseDifficulty;

		if (Result.DeltaNorm >= 0)
		{
			Result.bPassed = true;
			Result.Band = ENegotiationBand::GreenSuccess;
			Result.SuccessProbability = 1.0f;
			Result.RouterOutput.Tier = ETier::Decisive;
			Result.RouterOutput.Emotion = EEmotion::Calm;
			Result.RouterOutput.Feedback = EFeedback::FB_01;
			Result.RouterOutput.GapReason = EGapReason::None;

			Result.ControlledDialogue = TEXT("守卫打量了你两眼，被你强硬的气场与腰间利刃所震慑，迟疑着后退一步：“好……看你气度不凡，这次就网开一面放你过去，切勿在关外生事！”");
		}
		else
		{
			Result.bPassed = false;
			Result.Band = ENegotiationBand::RedFailure;
			Result.SuccessProbability = 0.0f;
			Result.RouterOutput.Tier = ETier::Reject;
			Result.RouterOutput.Emotion = EEmotion::Alert;
			Result.RouterOutput.Feedback = EFeedback::FB_04;
			Result.RouterOutput.GapReason = EGapReason::None;

			Result.ControlledDialogue = TEXT("守卫冷笑一声，按住腰刀跨前一步：“少跟我来这套虚张声势！凭你这点底气也敢在北门哨卡吆五喝六？立即退后，否则当场缉拿！”");
		}
		return Result;
	}

	// ---------------------------------------------------------------------------
	// 通道 3: 复合筹码施压与三区段临界博弈
	// ---------------------------------------------------------------------------
	int32 LeveragePower = 0;
	FSemanticEntry FoundEntry;
	bool bFoundPayload = false;

	if (PlayerStats)
	{
		for (const FSemanticEntry& Entry : PlayerStats->SemanticEntries)
		{
			if (Entry.EntryID == OfferedPayloadID)
			{
				FoundEntry = Entry;
				bFoundPayload = true;
				LeveragePower = Entry.LeveragePower;
				break;
			}
		}
	}

	if (!bFoundPayload && !OfferedPayloadID.IsNone())
	{
		// 演示典型物证保底杠杆威力
		if (OfferedPayloadID == FName(TEXT("Item_Silver_Candlestick")))
		{
			LeveragePower = 35; // 领主失窃银烛台具有致命杠杆威慑力
			bFoundPayload = true;
		}
		else if (OfferedPayloadID == FName(TEXT("Item_Bronze_Dagger")))
		{
			LeveragePower = 15;
			bFoundPayload = true;
		}
		else if (OfferedPayloadID == FName(TEXT("Item_Woodcutter_Axe")))
		{
			LeveragePower = 10;
			bFoundPayload = true;
		}
	}

	if (!bFoundPayload)
	{
		// 空出示或无关物证
		Result.bPassed = false;
		Result.Band = ENegotiationBand::RedFailure;
		Result.SuccessProbability = 0.0f;
		Result.FinalThreshold = CustomBaseDifficulty;
		Result.DeltaNorm = -50;
		Result.RouterOutput.Tier = ETier::Reject;
		Result.RouterOutput.Emotion = EEmotion::Calm;
		Result.RouterOutput.Feedback = EFeedback::FB_WRONG_NPC;
		Result.RouterOutput.GapReason = EGapReason::ReasonNoJurisdiction;

		Result.ControlledDialogue = TEXT("守卫皱起眉头：“你两手空空，是在消遣我吗？没有真凭实据或过关信物，休想踏出城门半步！”");
		return Result;
	}

	// 计算阈值修正
	int32 PersonalityMod = 0;
	if (NPCStats && NPCStats->Traits.HasTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Craven")), false)))
	{
		PersonalityMod -= 10;
	}

	float SuccessProbability = 0.0f;
	int32 DeltaNorm = 0;
	bool bTriggeredFloor = false;
	const int32 PlayerSkill = PlayerStats ? PlayerStats->GetSpeech() : 50;
	const FGuid TargetGuid = NPCStats ? NPCStats->NPCGuid : FGuid();

	if (NPCStats)
	{
		Result.bPassed = NPCStats->EvaluateNegotiationCheck(
			CustomBaseDifficulty,
			PersonalityMod,
			LeveragePower,
			0, // 突围修正
			SaveGameSeed,
			QuestNodeID,
			SuccessProbability,
			DeltaNorm,
			bTriggeredFloor,
			PlayerSkill,
			TargetGuid
		);
	}
	else
	{
		// 单机回退计算
		int32 Threshold = CustomBaseDifficulty + PersonalityMod - LeveragePower;
		DeltaNorm = PlayerSkill - Threshold;
		SuccessProbability = DeltaNorm >= 0 ? 1.0f : 0.0f;
		Result.bPassed = DeltaNorm >= 0;
	}

	Result.SuccessProbability = SuccessProbability;
	Result.DeltaNorm = DeltaNorm;
	Result.FinalThreshold = CustomBaseDifficulty + PersonalityMod - LeveragePower;
	Result.bTriggeredFloorProtection = bTriggeredFloor;

	if (bTriggeredFloor)
	{
		Result.Band = ENegotiationBand::FloorProtectionFallback;
		Result.RouterOutput.Tier = ETier::Partial;
		Result.RouterOutput.Emotion = EEmotion::Suspicious;
		Result.RouterOutput.Feedback = EFeedback::FB_04;
		Result.RouterOutput.GapReason = EGapReason::MissAuthSeal;

		Result.ControlledDialogue = TEXT("守卫仔细端详着你递过来的物品，神情有些动摇，但仍摇头叹息：“这东西虽然非同小可，但缺少领主官印与联络证明。光凭此物我还担不起掉脑袋的风险，你还得拿到更确凿的证明。”");
	}
	else if (DeltaNorm >= 0)
	{
		Result.Band = ENegotiationBand::GreenSuccess;
		Result.bPassed = true;
		Result.RouterOutput.Tier = ETier::Decisive;
		Result.RouterOutput.Emotion = EEmotion::Panic;
		Result.RouterOutput.Feedback = EFeedback::FB_03;
		Result.RouterOutput.GapReason = EGapReason::ReasonRankFear;

		Result.ControlledDialogue = TEXT("守卫倒吸一口凉气，双手发颤地按住那件信物：“这……这是领主府的私密物件？！你怎么会有这个……快收起来！赶紧走，千万别跟任何人提起在北门见过我！”");
	}
	else if (DeltaNorm >= -10)
	{
		Result.Band = ENegotiationBand::StalemateBand;
		Result.RouterOutput.Tier = ETier::Leverage;
		Result.RouterOutput.Emotion = EEmotion::Suspicious;
		Result.RouterOutput.Feedback = EFeedback::FB_02;
		Result.RouterOutput.GapReason = EGapReason::None;

		if (Result.bPassed)
		{
			Result.ControlledDialogue = TEXT("（临界博弈掷骰判定：成功）守卫脸色阴晴不定，挣扎良久后将信物揣入怀中，低声咬牙：“下不为例！动作快点，趁巡逻队换岗的间隙赶紧溜出去！”");
		}
		else
		{
			Result.ControlledDialogue = TEXT("（临界博弈掷骰判定：失败）守卫死死盯着信物，额头渗出冷汗，最终还是猛地推了回来：“不行……这风险太大了，我一家老小全在城里，你拿回去吧，我权当没见过！”");
		}
	}
	else
	{
		Result.Band = ENegotiationBand::RedFailure;
		Result.bPassed = false;
		Result.RouterOutput.Tier = ETier::Reject;
		Result.RouterOutput.Emotion = EEmotion::Rage;
		Result.RouterOutput.Feedback = EFeedback::FB_05;
		Result.RouterOutput.GapReason = EGapReason::ReasonNoJurisdiction;

		Result.ControlledDialogue = TEXT("守卫脸色一沉，勃然大怒：“你拿这种无关紧要的破烂就想买通我？把当值的卫兵当成什么人了！速速收回，休得无理取闹！”");
	}

	return Result;
}

FInventoryUseResult UInteractionFlowDispatcher::ExecuteUseInventoryItem(UWorld* World, int32 ItemIndex)
{
	FInventoryUseResult OutResult;
	if (!World)
	{
		return OutResult;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM || !GM->WorldState || !GM->WorldSimulation)
	{
		return OutResult;
	}

	const FName PlayerInvID(TEXT("Player_Inventory"));
	FItemStackContainer* Inv = GM->WorldState->Containers.Find(PlayerInvID);
	if (!Inv || !Inv->Stacks.IsValidIndex(ItemIndex))
	{
		return OutResult;
	}

	const FName ItemID = Inv->Stacks[ItemIndex].ItemID;
	APlayerController* PC = World->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	USpecialStatsComponent* Stats = Pawn ? Pawn->FindComponentByClass<USpecialStatsComponent>() : nullptr;
	if (!Pawn || !Stats)
	{
		return OutResult;
	}

	OutResult.bHandled = true;
	const FName PlayerID(TEXT("Player"));

	if (ItemID == FName(TEXT("Item_Potion_Health")) || ItemID == FName(TEXT("item_potion_health")))
	{
		const float MaxHP = Stats->GetMaxHealth();
		if (!GM->WorldState->EntityHealth.Contains(PlayerID))
		{
			GM->WorldSimulation->SyncEntityHealth(PlayerID, Stats->CurrentHealth);
		}
		const float AuthHP = GM->WorldState->GetEntityHealth(PlayerID, Stats->CurrentHealth);
		if (AuthHP >= MaxHP)
		{
			Stats->CurrentHealth = AuthHP;
			OutResult.NotificationMsg = TEXT("【使用提示】生命值已处于满值状态，无需饮用药水。");
			OutResult.NotificationColor = FLinearColor(1.0f, 0.85f, 0.3f);
			OutResult.NotificationDuration = 3.0f;
			return OutResult;
		}

		const float HealAmount = 50.0f;
		float NewHP = AuthHP;
		if (GM->WorldSimulation->HealEntity(PlayerID, HealAmount, MaxHP, NewHP))
		{
			Stats->CurrentHealth = NewHP;
			OutResult.bConsumed = true;
			OutResult.bShowFloatingHeal = true;
			OutResult.HealAmount = HealAmount;
			OutResult.FloatingLocation = Pawn->GetActorLocation() + FVector(0.f, 0.f, 40.f);
			OutResult.NotificationMsg = FString::Printf(TEXT("【药剂使用】饮用了金创药水，恢复了 %.0f 点生命值！(当前 HP: %.0f/%.0f)"), HealAmount, NewHP, MaxHP);
			OutResult.NotificationColor = FLinearColor(0.25f, 1.0f, 0.45f);
			OutResult.NotificationDuration = 4.5f;
		}
	}
	else if (ItemID == FName(TEXT("Item_Ration")) || ItemID == FName(TEXT("item_ration")))
	{
		const float MaxAP = Stats->GetMaxActionPoints();
		if (Stats->CurrentActionPoints >= MaxAP)
		{
			OutResult.NotificationMsg = TEXT("【使用提示】行动力处于充沛状态，无需进食。");
			OutResult.NotificationColor = FLinearColor(1.0f, 0.85f, 0.3f);
			OutResult.NotificationDuration = 3.0f;
			return OutResult;
		}

		const float RestoreAmount = 40.0f;
		Stats->CurrentActionPoints = FMath::Clamp(Stats->CurrentActionPoints + RestoreAmount, 0.0f, MaxAP);
		OutResult.bConsumed = true;
		OutResult.NotificationMsg = FString::Printf(TEXT("【补给食用】食用了干粮便当，补充了 %.0f 点行动力！(当前 AP: %.0f/%.0f)"), RestoreAmount, Stats->CurrentActionPoints, MaxAP);
		OutResult.NotificationColor = FLinearColor(0.25f, 1.0f, 0.45f);
		OutResult.NotificationDuration = 4.5f;
	}
	else if (ItemID == FName(TEXT("Item_KunishLedger")) || ItemID == FName(TEXT("Clue_Secret_Ledger")) || ItemID == FName(TEXT("Item_DebtContract")))
	{
		OutResult.bOpenDocument = true;
		OutResult.DocumentTitle = FText::FromString(TEXT("【库尼什的隐秘欠据账本】"));
		OutResult.DocumentContent = FText::FromString(TEXT(
			"【债务凭据与抵押契约】\n\n"
			"立字据人：木工 库尼什\n"
			"兹欠东市行会商人哈根白银二十两，约定麦收之月归还本息。\n"
			"因手头紧迫逾期未付，特以工坊全套刨锯铁具、北门哨卡备用锁匙一枚作为抵押押于哈根处……\n\n"
			"附言密记：『北门哨卫马库斯喜饮黑麦烧酒，入夜第二巡查时常打瞌睡，持有铜匙者轻推门闩即可出入……』\n\n"
			"证人画押：斯卡利茨木匠 库尼什\n"
			"（物证评定：具有极高交涉把柄价值，可令木工恐慌求饶或向治安官告发）"
		));
		GM->WorldSimulation->AddGlobalFact(FSemanticEntry::MakeClue(
			FName(TEXT("Clue_Secret_Ledger")), FText::FromString(TEXT("库尼什的隐秘欠据账本")),
			FGameplayTag::RequestGameplayTag(TEXT("Clue.Theft"), false),
			FName(TEXT("NPC_Kunesh")), FGameplayTag::RequestGameplayTag(TEXT("Act.Debt.Overdue"), false),
			FName(TEXT("Item_DebtContract")), FGameplayTag::RequestGameplayTag(TEXT("Mod.Confidential"), false), 25));
		UPreemptiveFactTracker::CaptureBreakInFact(Stats, FName(TEXT("Chest_KunishLedger")), OutResult.DocumentTitle);
		Stats->OnSpecialStatsChanged.Broadcast();

		OutResult.NotificationMsg = TEXT("【阅读线索】你仔细研读了秘密账本，获得了关于木工债务与北门铜匙的因果把柄！");
		OutResult.NotificationColor = FLinearColor(0.2f, 0.9f, 0.4f);
		OutResult.NotificationDuration = 3.5f;
		return OutResult;
	}
	else if (ItemID == FName(TEXT("Item_TownClearance")) || ItemID == FName(TEXT("Item_PassagePermit")))
	{
		OutResult.bOpenDocument = true;
		OutResult.DocumentTitle = FText::FromString(TEXT("【城镇公堂特别通行手谕】"));
		OutResult.DocumentContent = FText::FromString(TEXT(
			"【斯卡利茨城镇执政司 通行教谕】\n\n"
			"奉城镇治安官拉迪姆·冯·斯卡利茨阁下之命：\n\n"
			"兹证明手谕持有者受命执行城镇特别公务。城镇四方守卫队、北门哨卡及巡逻哨兵，"
			"凡遇执此手谕者，应予立即放行，免受通缉搜检，并提供一切必要便利。\n\n"
			"阻挠此手谕者，按公堂抗令罪严惩不贷！\n\n"
			"签发人：城镇治安官 拉迪姆·冯·斯卡利茨（公堂火漆金印）\n"
			"（官方凭证：出示给北门守卫马库斯即可依法直接放行通行）"
		));
		GM->WorldSimulation->AddGlobalFact(FSemanticEntry::MakeItem(
			FName(TEXT("Item_PassagePermit")), FText::FromString(TEXT("治安官公堂通行手谕")),
			FGameplayTag::RequestGameplayTag(TEXT("Item.Official"), false),
			FName(TEXT("NPC_Radim")), FGameplayTag::RequestGameplayTag(TEXT("Act.Permit.Issued"), false),
			FName(TEXT("Item_PassagePermit")), FGameplayTag::RequestGameplayTag(TEXT("Mod.Official"), false), 30));
		Stats->OnSpecialStatsChanged.Broadcast();

		OutResult.NotificationMsg = TEXT("【阅读手谕】你阅读了治安官公堂通行手谕，确信凭借此物可通行全城！");
		OutResult.NotificationColor = FLinearColor(0.2f, 0.85f, 1.0f);
		OutResult.NotificationDuration = 3.5f;
		return OutResult;
	}
	else
	{
		OutResult.NotificationMsg = FString::Printf(TEXT("【使用提示】%s 不是可直接消耗或阅读的物品。"), *ItemID.ToString());
		OutResult.NotificationColor = FLinearColor(0.8f, 0.8f, 0.8f);
		OutResult.NotificationDuration = 3.0f;
		return OutResult;
	}

	if (OutResult.bConsumed)
	{
		GM->WorldSimulation->RemoveItemStack(PlayerInvID, ItemID, 1);
		RefreshPlayerInventoryStats(GM->WorldState, Pawn);
		UE_LOG(LogCW, Log, TEXT("[Inventory] Player consumed 1x %s. %s"), *ItemID.ToString(), *OutResult.NotificationMsg);
	}

	return OutResult;
}

FPickpocketAttemptResult UInteractionFlowDispatcher::ExecutePickpocketAttempt(UWorld* World, ACWNPCCharacter* TargetNPC, int32 ItemIndex)
{
	FPickpocketAttemptResult OutResult;
	if (!World || !TargetNPC || TargetNPC->IsDead())
	{
		return OutResult;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	APlayerController* PC = World->GetFirstPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	if (!GM || !GM->WorldSimulation || !GM->WorldState || !PlayerChar)
	{
		return OutResult;
	}

	const FName PocketID = TargetNPC->GetPocketContainerID();
	FItemStackContainer* PocketCont = GM->WorldState->Containers.Find(PocketID);
	if (!PocketCont || !PocketCont->Stacks.IsValidIndex(ItemIndex))
	{
		return OutResult;
	}

	const FItemStack TargetStack = PocketCont->Stacks[ItemIndex];
	if (TargetStack.Count <= 0)
	{
		return OutResult;
	}

	OutResult.bValidAttempt = true;

	const int32 PlayerAGI = PlayerChar->SpecialStats ? PlayerChar->SpecialStats->Agility : 5;
	const int32 PlayerSleight = PlayerChar->SpecialStats ? PlayerChar->SpecialStats->GetSleight() : 15;
	const int32 TargetPER = TargetNPC->SpecialStats ? TargetNPC->SpecialStats->Perception : 5;
	const int32 TargetOBS = TargetNPC->SpecialStats ? TargetNPC->SpecialStats->GetObservation() : 10;
	const float ItemWeight = TargetStack.UnitWeight * TargetStack.Count;
	const int32 ItemValue = TargetStack.UnitValue * TargetStack.Count;

	const float SuccessChance = USpecialStatsComponent::EvaluatePickpocketSuccessChance(
		PlayerSleight, PlayerAGI, TargetPER, TargetOBS, ItemWeight, ItemValue
	);

	const float Roll = FMath::FRandRange(0.0f, 100.0f);
	OutResult.bSuccess = (Roll <= SuccessChance);

	const FString ItemName = FCWItemUtils::GetItemDisplayName(TargetStack.ItemID).ToString();

	if (OutResult.bSuccess)
	{
		const bool bOk = GM->WorldSimulation->MoveItem(
			PocketID,
			FName(TEXT("Player_Inventory")),
			TargetStack.ItemID,
			TargetStack.Count,
			false,
			FName(TEXT("Player"))
		);

		if (bOk)
		{
			if (PlayerChar->SpecialStats)
			{
				PlayerChar->SpecialStats->AddXP(25);
				UPreemptiveFactTracker::CaptureTheftFact(PlayerChar->SpecialStats, TargetStack.ItemID, TargetNPC->NPCID);
			}
			RefreshPlayerInventoryStats(GM->WorldState, PlayerChar);

			OutResult.NotificationMsg = FString::Printf(
				TEXT("【顺手牵羊成功】神不知鬼不觉窃取 %s x%d！(成功率: %.0f%% | +25 潜行经验)"),
				*ItemName, TargetStack.Count, SuccessChance);
			OutResult.NotificationColor = FLinearColor(0.25f, 1.0f, 0.45f);

			int32 RemainingCount = 0;
			if (const FItemStackContainer* UpdatedPocket = GM->WorldState->Containers.Find(PocketID))
			{
				for (const FItemStack& Stk : UpdatedPocket->Stacks)
				{
					if (Stk.Count > 0) RemainingCount++;
				}
			}
			if (RemainingCount == 0)
			{
				OutResult.bShouldCloseModal = true;
				OutResult.SecondaryNotificationMsg = TEXT("【搜扒一空】目标衣兜与随身口袋已空！");
				OutResult.SecondaryNotificationColor = FLinearColor(0.35f, 0.95f, 1.0f);
			}
		}
	}
	else
	{
		OutResult.bShouldCloseModal = true;
		PlayerChar->SetStealthMode(false);

		FVector Dir = PlayerChar->GetActorLocation() - TargetNPC->GetActorLocation();
		Dir.Z = 0.0f;
		if (!Dir.IsNearlyZero())
		{
			TargetNPC->SetActorRotation(Dir.Rotation());
		}

		GM->WorldSimulation->AddBounty(FName(TEXT("Player")), 100);
		GM->WorldSimulation->EmitEvent(
			FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Pickpocket"), false),
			FName(TEXT("Player")),
			TargetNPC->NPCID
		);

		TargetNPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Combat_Melee);
		TargetNPC->CombatTarget = PlayerChar;
		if (TargetNPC->SpecialStats)
		{
			TargetNPC->SpecialStats->Traits.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Emotion.Rage"), false));
		}
		TargetNPC->NotifyNearbyAlliesOfAttack(PlayerChar);

		OutResult.NotificationMsg = FString::Printf(
			TEXT("【扒窃失败 · 当场抓获】%s 察觉了你的偷窃企图！(悬赏 +100)"),
			*TargetNPC->DisplayName.ToString());
		OutResult.NotificationColor = FLinearColor(1.0f, 0.2f, 0.2f);
	}

	return OutResult;
}

bool UInteractionFlowDispatcher::HandleDialogueWorldEvent(
	UWorld* World,
	FName EventTag,
	ACWNPCCharacter* SourceNPC,
	APawn* PlayerPawn,
	FName CurrentDialogueNode,
	FString& OutNotificationMsg,
	FLinearColor& OutNotificationColor,
	float& OutNotificationDuration)
{
	OutNotificationMsg.Empty();
	OutNotificationColor = FLinearColor::White;
	OutNotificationDuration = 4.5f;

	if (!World || EventTag.IsNone())
	{
		return false;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	const FName PlayerInvID(TEXT("Player_Inventory"));

	if (EventTag == FName(TEXT("Act.Gate.Open")) || EventTag == FName(TEXT("Act.Door.Unlock")))
	{
		if (SourceNPC)
		{
			SourceNPC->BaseNegotiationDifficulty = 0;
			SourceNPC->SetCurrentDialogueNode(FName(TEXT("GateAlreadyOpen")));
			SourceNPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Yield_OpenGate);
			UE_LOG(LogCW, Log, TEXT("[InteractionDispatcher] Act.Gate.Open 已派发，守卫妥协放行！"));
		}

		for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
		{
			ACWNPCCharacter* GuardNPC = *It;
			if (GuardNPC && (GuardNPC->NPCID == FName(TEXT("Guard_Greg")) || GuardNPC->NPCID == FName(TEXT("Guard_Hans"))))
			{
				GuardNPC->BaseNegotiationDifficulty = 0;
				GuardNPC->SetCurrentDialogueNode(FName(TEXT("GateAlreadyOpen")));
				if (GuardNPC->CurrentBehaviorPackage != ENPCBehaviorPackage::Yield_OpenGate)
				{
					GuardNPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Yield_OpenGate);
				}
			}
		}
		return true;
	}

	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		return false;
	}

	if (EventTag == FName(TEXT("Act.Item.Fenced")))
	{
		GM->WorldSimulation->RemoveItemStack(PlayerInvID, FName(TEXT("Item_Silver_Candlestick")), 1);
		GM->WorldSimulation->AddItemStack(PlayerInvID, FItemStack(FName(TEXT("Item_GoldCoin")), 120, false, NAME_None, 0.01f, 1));

		const FName FritzContainerID = SourceNPC ? SourceNPC->NPCID : FName(TEXT("NPC_Fritz"));
		GM->WorldSimulation->AddItemStack(FritzContainerID, FItemStack(FName(TEXT("Item_Silver_Candlestick")), 1, false, FritzContainerID, 2.5f, 120));
		GM->WorldSimulation->ClearBounty(FName(TEXT("Player")));
		RefreshPlayerInventoryStats(GM->WorldState, PlayerPawn);

		OutNotificationMsg = TEXT("【黑市销赃成功】领主银烛台已兑换为 120 金币，通缉悬赏已撤销！");
		OutNotificationColor = FLinearColor(1.0f, 0.85f, 0.2f);
		OutNotificationDuration = 5.0f;
		return true;
	}
	else if (EventTag == FName(TEXT("Act.Debt.Settled")))
	{
		GM->WorldSimulation->AddItemStack(PlayerInvID, FItemStack(FName(TEXT("Item_GoldCoin")), 35, false, NAME_None, 0.01f, 1));
		GM->WorldSimulation->AddItemStack(PlayerInvID, FItemStack(FName(TEXT("item_chest_key")), 1, false, NAME_None, 0.2f, 15));
		RefreshPlayerInventoryStats(GM->WorldState, PlayerPawn);

		OutNotificationMsg = TEXT("【催债办结】获得木箱钥匙与 35 枚流通金币！");
		OutNotificationColor = FLinearColor(0.2f, 1.0f, 0.45f);
		OutNotificationDuration = 5.0f;
		return true;
	}
	else if (EventTag == FName(TEXT("Act.Item.BuyPotion")))
	{
		const int32 CurrentGold = GM->WorldState->GetItemCount(PlayerInvID, FName(TEXT("Item_GoldCoin")));
		if (CurrentGold >= 30)
		{
			GM->WorldSimulation->RemoveItemStack(PlayerInvID, FName(TEXT("Item_GoldCoin")), 30);
			GM->WorldSimulation->AddItemStack(PlayerInvID, FItemStack(FName(TEXT("Item_Potion_Health")), 1, false, NAME_None, 0.5f, 30));
			RefreshPlayerInventoryStats(GM->WorldState, PlayerPawn);

			OutNotificationMsg = TEXT("【交易达成】花费 30 金币购得金创药水 x1，已放入背包！");
			OutNotificationColor = FLinearColor(0.25f, 1.0f, 0.45f);
			OutNotificationDuration = 5.0f;
			return true;
		}
		else
		{
			OutNotificationMsg = FString::Printf(TEXT("【交易失败】金币不足！购买金创药水需要 30 金币 (当前持有: %d)"), CurrentGold);
			OutNotificationColor = FLinearColor(1.0f, 0.3f, 0.3f);
			OutNotificationDuration = 4.0f;
			return false;
		}
	}
	else if (EventTag == FName(TEXT("Act.Permit.Issued")))
	{
		GM->WorldSimulation->AddItemStack(PlayerInvID, FItemStack(FName(TEXT("Item_PassagePermit")), 1, false, NAME_None, 0.1f, 100));
		RefreshPlayerInventoryStats(GM->WorldState, PlayerPawn);

		for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
		{
			ACWNPCCharacter* GuardNPC = *It;
			if (GuardNPC && (GuardNPC->NPCID == FName(TEXT("Guard_Greg")) || GuardNPC->NPCID == FName(TEXT("Guard_Hans"))))
			{
				GuardNPC->BaseNegotiationDifficulty = 0;
				GuardNPC->SetCurrentDialogueNode(FName(TEXT("GateAlreadyOpen")));
				if (GuardNPC->CurrentBehaviorPackage != ENPCBehaviorPackage::Yield_OpenGate)
				{
					GuardNPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Yield_OpenGate);
				}
			}
		}

		OutNotificationMsg = TEXT("【手谕签发】获得治安官亲笔签署的【北门通行手谕】，哨卡已准予放行！");
		OutNotificationColor = FLinearColor(0.3f, 0.9f, 1.0f);
		OutNotificationDuration = 5.0f;
		return true;
	}

	return false;
}

void UInteractionFlowDispatcher::RetractNorthGateBarriers(UWorld* World)
{
	if (!World)
	{
		return;
	}

	int32 RetractedCount = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Act = *It;
		if (!Act)
		{
			continue;
		}

		const bool bTaggedBarrier = Act->ActorHasTag(FName(TEXT("NorthGateBarrier")));
		const bool bBakedBarricade = Act->ActorHasTag(FName(TEXT("CWThematicProp"))) && Act->GetName().Contains(TEXT("Barricade"));
		if (bTaggedBarrier || bBakedBarricade)
		{
			Act->SetActorEnableCollision(false);
			Act->SetActorHiddenInGame(true);
			++RetractedCount;
		}
	}

	if (RetractedCount > 0)
	{
		UE_LOG(LogCW, Display, TEXT("[WorldGate] 已统一停用并收起 %d 处北门拒马物理阻挡。"), RetractedCount);
	}
}

FRouterOutput UInteractionFlowDispatcher::EvaluateLiveSemanticRoute(
	UWorld* World,
	ACWNPCCharacter* TargetNPC,
	const FGameplayTag& PlayerIntent,
	FName OfferedItemID,
	FString& OutControlledFeedback)
{
	FRouterOutput OutRouter;
	OutControlledFeedback.Empty();

	if (!World || !TargetNPC || !TargetNPC->SpecialStats)
	{
		return OutRouter;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM || !GM->AgentMind || !GM->WorldState)
	{
		return OutRouter;
	}

	TArray<FSemanticEntry> Payloads;
	APlayerController* PC = World->GetFirstPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;

	// 1. 优先将显式出示道具包装为语义载荷；若未指定具体物品，则聚拢玩家已有核心事实与背囊凭据
	auto TryAppendItemPayload = [&](FName ItemID)
	{
		if (ItemID == FName(TEXT("Item_Silver_Candlestick")))
		{
			Payloads.Add(FSemanticEntry::MakeItem(
				ItemID, FText::FromString(TEXT("失窃的纯银烛台")),
				FGameplayTag::RequestGameplayTag(TEXT("Item.Valuable"), false),
				FName(TEXT("Lord_Manor")), FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Theft"), false),
				ItemID, FGameplayTag::RequestGameplayTag(TEXT("Mod.Stolen"), false), 35));
		}
		else if (ItemID == FName(TEXT("Item_PassagePermit")) || ItemID == FName(TEXT("Item_TownClearance")))
		{
			Payloads.Add(FSemanticEntry::MakeItem(
				ItemID, FText::FromString(TEXT("治安官公堂通行手谕")),
				FGameplayTag::RequestGameplayTag(TEXT("Item.Official"), false),
				FName(TEXT("NPC_Radim")), FGameplayTag::RequestGameplayTag(TEXT("Act.Permit.Issued"), false),
				ItemID, FGameplayTag::RequestGameplayTag(TEXT("Mod.Official"), false), 30));
		}
		else if (ItemID == FName(TEXT("Clue_Secret_Ledger")) || ItemID == FName(TEXT("Item_KunishLedger")) || ItemID == FName(TEXT("Item_DebtContract")))
		{
			Payloads.Add(FSemanticEntry::MakeClue(
				ItemID, FText::FromString(TEXT("库尼什的隐秘欠据账本")),
				FGameplayTag::RequestGameplayTag(TEXT("Clue.Theft"), false),
				FName(TEXT("NPC_Kunesh")), FGameplayTag::RequestGameplayTag(TEXT("Act.Debt.Overdue"), false),
				ItemID, FGameplayTag::RequestGameplayTag(TEXT("Mod.Confidential"), false), 25));
		}
		else if (!ItemID.IsNone())
		{
			Payloads.Add(FSemanticEntry::MakeItem(
				ItemID, FCWItemUtils::GetItemDisplayName(ItemID),
				FGameplayTag::RequestGameplayTag(TEXT("Item.Valuable"), false),
				FName(TEXT("Player")), FGameplayTag::RequestGameplayTag(TEXT("Act.Item.Possess"), false),
				ItemID, FGameplayTag::RequestGameplayTag(TEXT("Mod.Verified"), false), 15));
		}
	};

	if (!OfferedItemID.IsNone())
	{
		TryAppendItemPayload(OfferedItemID);
	}
	else if (const FItemStackContainer* PlayerInv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
	{
		for (const FItemStack& Stk : PlayerInv->Stacks)
		{
			if (Stk.Count > 0 && (Stk.ItemID == FName(TEXT("Item_Silver_Candlestick")) || Stk.ItemID == FName(TEXT("Item_PassagePermit")) || Stk.ItemID == FName(TEXT("Clue_Secret_Ledger"))))
			{
				TryAppendItemPayload(Stk.ItemID);
			}
		}
	}

	if (PlayerChar && PlayerChar->SpecialStats)
	{
		for (const FSemanticEntry& Entry : PlayerChar->SpecialStats->SemanticEntries)
		{
			Payloads.Add(Entry);
		}
	}

	TArray<FQuestCandidateNode> Candidates;
	if (GM->QuestSubsystem)
	{
		Candidates = GM->QuestSubsystem->GetNodesForNPC(TargetNPC->NPCID);
		if (Candidates.Num() == 0 && GM->QuestSubsystem->RegisteredNodes.Num() > 0)
		{
			for (const auto& Pair : GM->QuestSubsystem->RegisteredNodes)
			{
				Candidates.Add(Pair.Value);
			}
		}
	}

	const FGameplayTag ResolvedIntent = PlayerIntent.IsValid()
		? PlayerIntent
		: FGameplayTag::RequestGameplayTag(FName(TEXT("Intent.Persuade")), false);

	OutRouter = GM->AgentMind->RouteInteraction(
		TargetNPC->SpecialStats,
		ResolvedIntent,
		Payloads,
		Candidates,
		GM->WorldState);

	FSemanticEntry PrimaryPayload = Payloads.Num() > 0 ? Payloads[0] : FSemanticEntry();
	FQuestCandidateNode MatchedNode;
	for (const FQuestCandidateNode& Cand : Candidates)
	{
		if (Cand.NodeID == OutRouter.MappedNodeAlias || Candidates.Num() == 1)
		{
			MatchedNode = Cand;
			break;
		}
	}
	if (MatchedNode.NodeID.IsNone() && Candidates.Num() > 0)
	{
		MatchedNode = Candidates[0];
	}

	OutControlledFeedback = UAgentMind::AssembleControlledFeedback(
		OutRouter, PrimaryPayload, MatchedNode, TargetNPC->SpecialStats);

	if (GM->QuestSubsystem && !MatchedNode.NodeID.IsNone() && OutRouter.Tier == ETier::Decisive)
	{
		const int32 CurIdx = GM->QuestSubsystem->LinearNodeOrder.IndexOfByKey(GM->QuestSubsystem->CurrentActiveNodeID);
		const int32 TargetIdx = GM->QuestSubsystem->LinearNodeOrder.IndexOfByKey(MatchedNode.NodeID);
		if (CurIdx == INDEX_NONE || TargetIdx > CurIdx)
		{
			GM->QuestSubsystem->ExecutePreemptiveJump(MatchedNode.NodeID, OutRouter);
		}
	}

	UE_LOG(LogCW, Log, TEXT("[LiveSemanticRoute] NPC=%s Tier=%d Emotion=%d Feedback=%d -> Node=%s"),
		*TargetNPC->NPCID.ToString(),
		static_cast<int32>(OutRouter.Tier),
		static_cast<int32>(OutRouter.Emotion),
		static_cast<int32>(OutRouter.Feedback),
		*MatchedNode.NodeID.ToString());

	return OutRouter;
}

namespace
{
	ACWNPCCharacter* FindNPCByID(UWorld* World, FName NPCID)
	{
		if (!World || NPCID.IsNone())
		{
			return nullptr;
		}
		for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
		{
			if (ACWNPCCharacter* Candidate = *It)
			{
				if (Candidate->NPCID == NPCID)
				{
					return Candidate;
				}
			}
		}
		return nullptr;
	}

	ACWInteractableActor* FindInteractableByID(UWorld* World, FName InteractableID)
	{
		if (!World || InteractableID.IsNone())
		{
			return nullptr;
		}
		for (TActorIterator<ACWInteractableActor> It(World); It; ++It)
		{
			if (ACWInteractableActor* Actor = *It)
			{
				if (Actor->InteractableID == InteractableID)
				{
					return Actor;
				}
			}
		}
		return nullptr;
	}

	FVector ResolveZoneOrTargetDestination(UWorld* World, FName TargetID, const FVector& FallbackOrigin)
	{
		if (ACWNPCCharacter* TargetNPC = FindNPCByID(World, TargetID))
		{
			return TargetNPC->GetActorLocation();
		}
		if (ACWInteractableActor* TargetProp = FindInteractableByID(World, TargetID))
		{
			return TargetProp->GetActorLocation();
		}
		if (TargetID == FName(TEXT("Zone_ApothecaryCellar")))
		{
			return FVector(880.0f, -350.0f, 96.0f);
		}
		if (TargetID == FName(TEXT("Zone_StableAndStudyYard")))
		{
			return FVector(980.0f, 240.0f, 96.0f);
		}
		if (TargetID == FName(TEXT("Zone_GreatHall")))
		{
			return FVector(280.0f, 0.0f, 96.0f);
		}
		return FallbackOrigin + FVector(300.0f, 0.0f, 0.0f);
	}

	FSemanticQueryContext BuildFullContext(UWorld* World, ACWNPCCharacter* TargetNPC, const FSemanticQueryContext& RawContext)
	{
		FSemanticQueryContext Ctx = RawContext;
		Ctx.TargetNPCID = TargetNPC ? TargetNPC->NPCID : RawContext.TargetNPCID;
		if (Ctx.OptionalTargetID.IsNone())
		{
			Ctx.OptionalTargetID = FName(TEXT("None"));
		}

		ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
		if (GM && GM->WorldState)
		{
			Ctx.PlayerCoins = GM->WorldState->GetItemCount(FName(TEXT("Player_Inventory")), FName(TEXT("Item_PlayerCoins")));

			// 仅向语义层暴露非涉密公开认知（NPCBeliefs + 已公开真相关闭键），严禁全量泄漏秘密 WorldTruth
			for (const auto& Kvp : GM->WorldState->NPCBeliefs)
			{
				Ctx.VisibleNPCBeliefs.Add(Kvp.Key, Kvp.Value);
			}
			if (GM->WorldState->IsWorldTruthTrue(FName(TEXT("Truth.CipherBox.Destroyed"))))
			{
				Ctx.VisibleNPCBeliefs.Add(FName(TEXT("Truth.CipherBox.Destroyed")), TEXT("true"));
			}
		}

		if (TargetNPC && TargetNPC->ActionRuleSet)
		{
			Ctx.AllowedVerbs = TargetNPC->ActionRuleSet->AllowedVerbs;
		}
		if (GM && GM->QuestSubsystem)
		{
			for (const auto& Pair : GM->QuestSubsystem->RegisteredNodes)
			{
				if (GM->QuestSubsystem->NodeStates.FindRef(Pair.Key) == EQuestNodeState::Active)
				{
					Ctx.ActiveQuestNodes.Add(Pair.Key);
				}
			}
		}
		return Ctx;
	}
}

FPickpocketAttemptResult UInteractionFlowDispatcher::ExecutePlantItemAttempt(
	UWorld* World,
	ACWNPCCharacter* TargetNPC,
	int32 PlayerInvIndex)
{
	FPickpocketAttemptResult Result;
	if (!World || !TargetNPC)
	{
		return Result;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0);
	ACWCharacter* PlayerChar = Cast<ACWCharacter>(PlayerPawn);
	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		return Result;
	}

	if (!PlayerChar || !PlayerChar->IsInStealthMode())
	{
		Result.bValidAttempt = true;
		Result.NotificationMsg = TEXT("【潜行塞入失败】必须处于潜行蹲伏 [Ctrl/C] 且避开视线盲区才能暗中塞入物品！");
		Result.NotificationColor = FLinearColor(1.0f, 0.35f, 0.25f);
		return Result;
	}

	const FName PlayerInv(TEXT("Player_Inventory"));
	const FItemStackContainer* PlayerCont = GM->WorldState->Containers.Find(PlayerInv);
	if (!PlayerCont || !PlayerCont->Stacks.IsValidIndex(PlayerInvIndex))
	{
		Result.bValidAttempt = true;
		Result.NotificationMsg = TEXT("无效的背包道具槽位。");
		Result.NotificationColor = FLinearColor(1.0f, 0.4f, 0.2f);
		return Result;
	}

	const FItemStack SelectedStack = PlayerCont->Stacks[PlayerInvIndex];
	if (SelectedStack.Count <= 0 || !SelectedStack.bCanPlant)
	{
		Result.bValidAttempt = true;
		Result.NotificationMsg = TEXT("该物品体积或性质不允许暗中塞入他人随身口袋！");
		Result.NotificationColor = FLinearColor(1.0f, 0.4f, 0.2f);
		return Result;
	}

	// 检查目击视线
	bool bWitnessed = TargetNPC->CanSeeActor(PlayerChar);
	if (!bWitnessed)
	{
		for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
		{
			if (ACWNPCCharacter* Other = *It)
			{
				if (Other != TargetNPC && !Other->IsDead() && Other->CanSeeActor(PlayerChar))
				{
					bWitnessed = true;
					break;
				}
			}
		}
	}

	Result.bValidAttempt = true;
	if (bWitnessed)
	{
		Result.bSuccess = false;
		Result.bShouldCloseModal = true;
		GM->WorldSimulation->AddBounty(FName(TEXT("Player")), 25);
		if (ACWAIController* AI = TargetNPC->GetCWAIController())
		{
			AI->EmitBark(FText::FromString(TEXT("喂！你的手往我兜里塞什么东西？！")));
			AI->TriggerHostileCombat(PlayerChar);
		}
		Result.NotificationMsg = TEXT("【潜行暴露！】你在众目睽睽之下试图往NPC口袋塞物被当场抓获！");
		Result.NotificationColor = FLinearColor(1.0f, 0.15f, 0.15f);
		return Result;
	}

	if (GM->WorldSimulation->PlantItem(PlayerInv, TargetNPC->NPCID, SelectedStack.ItemID, 1))
	{
		Result.bSuccess = true;
		const FText DisplayName = FCWItemUtils::GetItemDisplayName(SelectedStack.ItemID);
		RefreshPlayerInventoryStats(GM->WorldState, PlayerPawn);
		Result.NotificationMsg = FString::Printf(
			TEXT("【暗中栽赃成功】已将【%s】悄无声息塞入 %s 的随身口袋！"),
			*DisplayName.ToString(),
			*TargetNPC->DisplayName.ToString());
		Result.NotificationColor = FLinearColor(0.35f, 0.95f, 0.55f);
	}
	return Result;
}

FPostGateVerdict UInteractionFlowDispatcher::ApplyPostGateVerdict(
	UWorld* World,
	ACWNPCCharacter* TargetNPC,
	const FSemanticQueryContext& Context,
	const FPostGateVerdict& InVerdict,
	FString& OutControlledDialogue)
{
	FPostGateVerdict Verdict = InVerdict;
	if (!World || !TargetNPC)
	{
		return Verdict;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		return Verdict;
	}

	// 1. 优先初始化 TextAssembler 并按 4 条反疲劳原则生成受控台词
	if (!GM->TextAssembler)
	{
		GM->TextAssembler = NewObject<UCWTextAssembler>(GM);
	}
	const FName PrimaryChip = Context.SelectedChipIDs.Num() > 0 ? Context.SelectedChipIDs[0] : NAME_None;
	OutControlledDialogue = GM->TextAssembler->AssembleFromVerdict(
		TargetNPC->NPCID,
		Verdict,
		PrimaryChip,
		TargetNPC->DialogueState);

	// 2. 写回局部认知更新 (NPCBeliefs)
	for (const auto& Pair : Verdict.BeliefUpdates)
	{
		GM->WorldSimulation->SetNPCBelief(Pair.Key, Pair.Value);
	}

	// 3. 软门禁没收伪证与追加悬赏 (TC-06)
	const FName PlayerInv(TEXT("Player_Inventory"));
	if (Verdict.bConfiscateForgedItem)
	{
		GM->WorldSimulation->DestroyItemWithTruth(
			PlayerInv,
			FName(TEXT("Item_FakePlagueNote")),
			1,
			FName(TEXT("Truth.FakePlagueNote.Confiscated")));
		if (Verdict.BountyDelta > 0)
		{
			GM->WorldSimulation->AddBounty(FName(TEXT("Player")), Verdict.BountyDelta);
		}
		GM->WorldSimulation->EmitEvent(
			FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Crime.Forgery")), false),
			FName(TEXT("Player")),
			TargetNPC->NPCID,
			TEXT("{\"Confiscated\":\"Item_FakePlagueNote\"}"));
		RefreshPlayerInventoryStats(GM->WorldState, UGameplayStatics::GetPlayerPawn(World, 0));
	}

	// 4. 货币与筹码消耗
	if (Verdict.CoinCost > 0)
	{
		GM->WorldSimulation->MoveItem(
			PlayerInv,
			TargetNPC->GetPocketContainerID(),
			FName(TEXT("Item_PlayerCoins")),
			Verdict.CoinCost);
		RefreshPlayerInventoryStats(GM->WorldState, UGameplayStatics::GetPlayerPawn(World, 0));
	}

	// 5. 若被门禁拦截或仅言语答复 (Verb.None)，直接结束
	if (!Verdict.bAllowed || Verdict.FinalSlots.Verb == EWorldVerb::None)
	{
		return Verdict;
	}

	// 6. Two-Beat 原语：InspectTarget / DispatchMove / EngageHostile 仅先发出 Beat-1 指令并驱动物理移动
	if (Verdict.bRequiresTwoBeat)
	{
		if (ACWAIController* AI = TargetNPC->GetCWAIController())
		{
			const FVector Dest = ResolveZoneOrTargetDestination(World, Verdict.FinalSlots.TargetID, TargetNPC->GetActorLocation());
			AI->StartTwoBeatAction(Verdict.FinalSlots.Verb, Verdict.FinalSlots.TargetID, Dest, 30.0f);
		}
		return Verdict;
	}

	// 7. 即时原语执行：PerformService / TransferItem / GrantAccess / ModifyRelation / UpdateBelief
	const EWorldVerb Verb = Verdict.FinalSlots.Verb;
	const FName TargetID = Verdict.FinalSlots.TargetID;
	const FName PocketID = TargetNPC->GetPocketContainerID();

	if (Verb == EWorldVerb::PerformService)
	{
		if (TargetID == FName(TEXT("Item_SedativeVial")))
		{
			// TC-01: 涅拉鉴毒 -> 揭示乌头碱毒液真相与玩家已知事实，推动 Vael 起疑
			GM->WorldSimulation->SetNPCBelief(FName(TEXT("Belief.Player.PoisonIsAconite")), TEXT("true"));
			GM->WorldSimulation->SetNPCBelief(FName(TEXT("Belief.Vael.SuspectsPoison")), TEXT("true"));
			FSemanticEntry PoisonFact;
			PoisonFact.EntryID = FName(TEXT("Belief.Player.PoisonIsAconite"));
			PoisonFact.PayloadType = EPayloadType::Clue;
			PoisonFact.DisplayName = FText::FromString(TEXT("鉴毒结论：安神药水实为致命乌头碱"));
			PoisonFact.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Cat.Clue")), false);
			PoisonFact.AtomicTuple.SubjectEntityID = FName(TEXT("NPC_CaravanMasterDorn"));
			PoisonFact.AtomicTuple.ActionOrEffectTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Service.Performed")), false);
			PoisonFact.AtomicTuple.ObjectEntityID = FName(TEXT("Item_SedativeVial"));
			GM->WorldSimulation->AddGlobalFact(PoisonFact);
			if (GM->QuestSubsystem)
			{
				GM->QuestSubsystem->NodeStates.Add(FName(TEXT("Q1_GatherClue")), EQuestNodeState::Completed);
			}
		}
		else if (TargetID == FName(TEXT("Item_FakePlagueNote")))
		{
			// TC-02: 涅拉签发伪造疫病诊断书
			if (!GM->WorldState->HasItem(PlayerInv, FName(TEXT("Item_FakePlagueNote"))))
			{
				FItemStack ForgedNote(FName(TEXT("Item_FakePlagueNote")), 1, false, TargetNPC->NPCID, 0.1f, 0);
				ForgedNote.bCanPlant = true;
				GM->WorldSimulation->AddItemStack(PlayerInv, ForgedNote);
				RefreshPlayerInventoryStats(GM->WorldState, UGameplayStatics::GetPlayerPawn(World, 0));
			}
		}
		GM->WorldSimulation->EmitEvent(
			FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Service.Performed")), false),
			TargetNPC->NPCID,
			TargetID,
			TEXT("{\"Source\":\"PostGateVerdict\"}"));
	}
	else if (Verb == EWorldVerb::TransferItem)
	{
		if (GM->WorldState->HasItem(PocketID, TargetID, 1))
		{
			GM->WorldSimulation->MoveItem(PocketID, PlayerInv, TargetID, 1);
		}
		else
		{
			FItemStack GrantedItem(TargetID, 1, false, TargetNPC->NPCID, 0.2f, 50);
			GrantedItem.bCanPlant = true;
			GM->WorldSimulation->AddItemStack(PlayerInv, GrantedItem);
		}
		RefreshPlayerInventoryStats(GM->WorldState, UGameplayStatics::GetPlayerPawn(World, 0));

		// 若交付真密匣换取皇家通行证，完成 Q2 与 Q3
		if (TargetID == FName(TEXT("Item_RoyalPass")) && GM->QuestSubsystem)
		{
			if (Context.SelectedChipIDs.Contains(FName(TEXT("Item_CipherBox"))))
			{
				GM->WorldSimulation->MoveItem(PlayerInv, PocketID, FName(TEXT("Item_CipherBox")), 1);
				GM->QuestSubsystem->NodeStates.Add(FName(TEXT("Q2_DeliverOrScam")), EQuestNodeState::Completed);
			}
			else
			{
				GM->QuestSubsystem->NodeStates.Add(FName(TEXT("Q1_CaseVerdict")), EQuestNodeState::Completed);
			}
		}
	}
	else if (Verb == EWorldVerb::GrantAccess)
	{
		// 若支付真/假密匣，转移给收货 NPC
		if (Context.SelectedChipIDs.Contains(FName(TEXT("Item_BlankDecoyBox"))))
		{
			GM->WorldSimulation->MoveItem(PlayerInv, PocketID, FName(TEXT("Item_BlankDecoyBox")), 1);
			RefreshPlayerInventoryStats(GM->WorldState, UGameplayStatics::GetPlayerPawn(World, 0));
			// TC-07: 启动 45 秒诱饵匣核验延迟计时器
			if (TargetNPC->NPCID == FName(TEXT("NPC_CaravanMasterDorn")) && GM->InteractionDispatcher)
			{
				GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.DecoyTimer.NPC_CaravanMasterDorn")), TEXT("Active"));
				TWeakObjectPtr<UInteractionFlowDispatcher> WeakDisp(GM->InteractionDispatcher);
				TWeakObjectPtr<UWorld> WeakWorld(World);
				World->GetTimerManager().SetTimer(
					GM->InteractionDispatcher->DecoyInspectTimerHandle,
					[WeakDisp, WeakWorld]()
					{
						if (WeakDisp.IsValid() && WeakWorld.IsValid())
						{
							WeakDisp->TriggerDecoyBoxInspection(WeakWorld.Get());
						}
					},
					45.0f,
					false);
			}
		}
		else if (Context.SelectedChipIDs.Contains(FName(TEXT("Item_CipherBox"))))
		{
			GM->WorldSimulation->MoveItem(PlayerInv, PocketID, FName(TEXT("Item_CipherBox")), 1);
			RefreshPlayerInventoryStats(GM->WorldState, UGameplayStatics::GetPlayerPawn(World, 0));
		}

		if (TargetID == FName(TEXT("Gate_CellarVent")))
		{
			GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.Vent.Unlocked")), TEXT("true"));
		}
		else
		{
			GM->WorldSimulation->SetWorldTruth(FName(*FString::Printf(TEXT("Truth.GateUnlocked.%s"), *TargetID.ToString())), TEXT("true"));
		}

		GM->WorldSimulation->EmitEvent(
			FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Gate.Open")), false),
			TargetNPC->NPCID,
			TargetID,
			TEXT("{\"Reason\":\"Verb.GrantAccess\"}"));

		if (GM->QuestSubsystem)
		{
			if (TargetID == FName(TEXT("Gate_BellTowerSecret")) || TargetID == FName(TEXT("Gate_StableExit")))
			{
				GM->QuestSubsystem->NodeStates.Add(FName(TEXT("Q2_DeliverOrScam")), EQuestNodeState::Completed);
				GM->QuestSubsystem->NodeStates.Add(FName(TEXT("Q3_EscapeAbbey")), EQuestNodeState::Completed);
			}
		}
	}
	else if (Verb == EWorldVerb::ModifyRelation)
	{
		// TC-08: 离间商队领队多恩与裁判官维尔，Relation <= -50 触发真 NPC 火并
		const FName OtherNPC = TargetID;
		const int32 NewRelation = GM->WorldSimulation->ModifyRelation(TargetNPC->NPCID, OtherNPC, -80);
		if (NewRelation <= -50)
		{
			ACWNPCCharacter* Dorn = FindNPCByID(World, TargetNPC->NPCID);
			ACWNPCCharacter* Vael = FindNPCByID(World, OtherNPC);
			if (Dorn && Vael)
			{
				if (ACWAIController* DornAI = Dorn->GetCWAIController())
				{
					DornAI->EmitBark(FText::FromString(TEXT("什么？！那条老狗竟想吞掉我们的货？弟兄们，先下手为强！")));
					DornAI->TriggerHostileCombat(Vael);
				}
				if (ACWAIController* VaelAI = Vael->GetCWAIController())
				{
					VaelAI->EmitBark(FText::FromString(TEXT("大胆走私犯竟敢当堂行凶！格杀勿论！")));
					VaelAI->TriggerHostileCombat(Dorn);
				}
			}
		}
	}

	return Verdict;
}

FPostGateVerdict UInteractionFlowDispatcher::ExecuteOfferTraySync(
	UWorld* World,
	ACWNPCCharacter* TargetNPC,
	const FSemanticQueryContext& RawContext,
	FString& OutControlledDialogue)
{
	FPostGateVerdict Verdict;
	if (!World || !TargetNPC)
	{
		return Verdict;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM)
	{
		return Verdict;
	}

	const FSemanticQueryContext FullCtx = BuildFullContext(World, TargetNPC, RawContext);
	const FSevenSlotOutput Proposed = UCWMockSemanticProvider::EvaluateDeterministic7Slot(FullCtx);
	Verdict = UActionValidator::ValidateSemanticAction(GM->WorldState, TargetNPC->ActionRuleSet, FullCtx, Proposed);
	return ApplyPostGateVerdict(World, TargetNPC, FullCtx, Verdict, OutControlledDialogue);
}

FGuid UInteractionFlowDispatcher::SubmitOfferTrayAsync(
	UWorld* World,
	ACWNPCCharacter* TargetNPC,
	const FSemanticQueryContext& RawContext,
	TFunction<void(const FPostGateVerdict&, const FString&)> OnResolved)
{
	if (!World || !TargetNPC)
	{
		return FGuid();
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM)
	{
		return FGuid();
	}

	if (!GM->SemanticProvider)
	{
		GM->SemanticProvider = NewObject<UCWHttpSemanticProvider>(GM);
	}

	// 取消同一对话中的挂起请求，确保无竞态幽灵执行
	if (PendingSemanticRequestId.IsValid())
	{
		CancelPendingOfferTray(PendingTargetNPC.Get());
	}

	PendingTargetNPC = TargetNPC;
	const FSemanticQueryContext FullCtx = BuildFullContext(World, TargetNPC, RawContext);

	// Beat 0: 通知 AI 进入 0.7s 思索沉吟
	if (ACWAIController* AI = TargetNPC->GetCWAIController())
	{
		AI->StartContemplation(0.7f);
	}

	TWeakObjectPtr<UInteractionFlowDispatcher> WeakSelf(this);
	TWeakObjectPtr<UWorld> WeakWorld(World);
	TWeakObjectPtr<ACWNPCCharacter> WeakNPC(TargetNPC);

	PendingSemanticRequestId = GM->SemanticProvider->RequestSemanticRouteAsync(
		FullCtx,
		FOnSemanticRouteCompleted::CreateLambda(
		[WeakSelf, WeakWorld, WeakNPC, FullCtx, OnResolved](const FGuid& ReqId, bool /*bSuccess*/, const FSevenSlotOutput& Proposed)
		{
			if (!WeakSelf.IsValid() || !WeakWorld.IsValid() || !WeakNPC.IsValid())
			{
				return;
			}
			// 若已被 Esc 取消，严格丢弃延迟到达回调
			if (WeakSelf->PendingSemanticRequestId != ReqId)
			{
				return;
			}
			WeakSelf->PendingSemanticRequestId.Invalidate();

			ACWNPCCharacter* NPC = WeakNPC.Get();
			if (ACWAIController* AI = NPC->GetCWAIController())
			{
				AI->StopContemplation();
			}

			ACWGameModeBase* InnerGM = WeakWorld->GetAuthGameMode<ACWGameModeBase>();
			if (!InnerGM)
			{
				return;
			}

			FPostGateVerdict Verdict = UActionValidator::ValidateSemanticAction(
				InnerGM->WorldState,
				NPC->ActionRuleSet,
				FullCtx,
				Proposed);

			FString FinalDialogue;
			Verdict = ApplyPostGateVerdict(WeakWorld.Get(), NPC, FullCtx, Verdict, FinalDialogue);

			if (OnResolved)
			{
				OnResolved(Verdict, FinalDialogue);
			}
		}));

	return PendingSemanticRequestId;
}

void UInteractionFlowDispatcher::CancelPendingOfferTray(ACWNPCCharacter* TargetNPC)
{
	if (PendingSemanticRequestId.IsValid())
	{
		if (UWorld* World = TargetNPC ? TargetNPC->GetWorld() : GetWorld())
		{
			if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
			{
				if (GM->SemanticProvider)
				{
					GM->SemanticProvider->CancelRequest(PendingSemanticRequestId);
				}
			}
		}
		PendingSemanticRequestId.Invalidate();
	}

	ACWNPCCharacter* NPC = TargetNPC ? TargetNPC : PendingTargetNPC.Get();
	if (NPC)
	{
		if (ACWAIController* AI = NPC->GetCWAIController())
		{
			AI->StopContemplation();
		}
	}
	PendingTargetNPC.Reset();
}

void UInteractionFlowDispatcher::SettleTwoBeatAction(ACWNPCCharacter* ActingNPC, EWorldVerb Verb, FName TargetID)
{
	if (!ActingNPC)
	{
		return;
	}
	UWorld* World = ActingNPC->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		return;
	}
	if (!GM->TextAssembler)
	{
		GM->TextAssembler = NewObject<UCWTextAssembler>(GM);
	}

	if (Verb == EWorldVerb::InspectTarget)
	{
		// TC-03 vs TC-04: 裁判官抵达院长身旁后真正搜查 Pocket_NPC_AbbotCorvus
		ACWNPCCharacter* TargetNPC = FindNPCByID(World, TargetID);
		const FName TargetPocket = TargetNPC ? TargetNPC->GetPocketContainerID() : FName(*FString::Printf(TEXT("Pocket_%s"), *TargetID.ToString()));
		const bool bFoundCipher = GM->WorldState->HasItem(TargetPocket, FName(TEXT("Item_CipherBox")), 1);

		if (bFoundCipher)
		{
			// 搜出栽赃密匣：洗脱玩家嫌疑，发放通行证并推翻院长
			GM->WorldSimulation->MoveItem(TargetPocket, ActingNPC->GetPocketContainerID(), FName(TEXT("Item_CipherBox")), 1);
			GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.Player.Exonerated")), TEXT("true"));
			GM->WorldSimulation->SetNPCBelief(FName(TEXT("Belief.Vael.SuspectsCorvus")), TEXT("true"));
			FItemStack RoyalPass(FName(TEXT("Item_RoyalPass")), 1, false, ActingNPC->NPCID, 0.1f, 150);
			GM->WorldSimulation->AddItemStack(FName(TEXT("Player_Inventory")), RoyalPass);
			RefreshPlayerInventoryStats(GM->WorldState, UGameplayStatics::GetPlayerPawn(World, 0));

			if (GM->QuestSubsystem)
			{
				GM->QuestSubsystem->NodeStates.Add(FName(TEXT("Q1_CaseVerdict")), EQuestNodeState::Completed);
				GM->QuestSubsystem->NodeStates.Add(FName(TEXT("Q2_DeliverOrScam")), EQuestNodeState::Completed);
			}

			const FString ReceiptLine = GM->TextAssembler->AssembleBeat2Receipt(
				ActingNPC->NPCID, FName(TEXT("Beat2_Inspect_FoundCipher")), TargetID, ActingNPC->DialogueState);
			if (ACWAIController* AI = ActingNPC->GetCWAIController())
			{
				AI->EmitBark(FText::FromString(ReceiptLine));
			}
		}
		else
		{
			// 搜查无果：并未在兜里发现赃物，洗清或驳回指控
			GM->WorldSimulation->SetNPCBelief(FName(TEXT("Belief.Vael.CorvusCleared")), TEXT("true"));
			const FString ReceiptLine = GM->TextAssembler->AssembleBeat2Receipt(
				ActingNPC->NPCID, FName(TEXT("Beat2_Inspect_Clean")), TargetID, ActingNPC->DialogueState);
			if (ACWAIController* AI = ActingNPC->GetCWAIController())
			{
				AI->EmitBark(FText::FromString(ReceiptLine));
			}
		}
	}
	else if (Verb == EWorldVerb::DispatchMove)
	{
		if (TargetID == FName(TEXT("Zone_ApothecaryCellar")))
		{
			GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.Vael.InCellar")), TEXT("true"));
		}
		const FString ReceiptLine = GM->TextAssembler->AssembleBeat2Receipt(
			ActingNPC->NPCID, FName(TEXT("Beat2_Dispatch_InCellar")), TargetID, ActingNPC->DialogueState);
		if (ACWAIController* AI = ActingNPC->GetCWAIController())
		{
			AI->EmitBark(FText::FromString(ReceiptLine));
		}
	}
	else if (Verb == EWorldVerb::EngageHostile)
	{
		ACWNPCCharacter* Culprit = FindNPCByID(World, TargetID);
		const FString ReceiptLine = GM->TextAssembler->AssembleBeat2Receipt(
			ActingNPC->NPCID, FName(TEXT("Beat2_Engage_Arrest")), TargetID, ActingNPC->DialogueState);
		if (ACWAIController* AI = ActingNPC->GetCWAIController())
		{
			AI->EmitBark(FText::FromString(ReceiptLine));
			if (Culprit && !Culprit->IsDead())
			{
				AI->TriggerHostileCombat(Culprit);
			}
		}
		if (Culprit && !Culprit->IsDead())
		{
			if (ACWAIController* CulpritAI = Culprit->GetCWAIController())
			{
				CulpritAI->TriggerHostileCombat(ActingNPC);
			}
		}
		if (GM->QuestSubsystem)
		{
			GM->QuestSubsystem->NodeStates.Add(FName(TEXT("Q1_CaseVerdict")), EQuestNodeState::Completed);
		}
	}
}

void UInteractionFlowDispatcher::TriggerDecoyBoxInspection(UWorld* World)
{
	if (!World)
	{
		return;
	}
	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		return;
	}

	const FName DornPocket(TEXT("Pocket_NPC_CaravanMasterDorn"));
	if (GM->WorldState->HasItem(DornPocket, FName(TEXT("Item_BlankDecoyBox")), 1))
	{
		GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.DecoyTimer.NPC_CaravanMasterDorn")), TEXT("Expired"));
		GM->WorldSimulation->SetNPCBelief(FName(TEXT("Belief.Dorn.DiscoveredScam")), TEXT("true"));
		GM->WorldSimulation->AddBounty(FName(TEXT("Player")), 40);

		if (ACWNPCCharacter* Dorn = FindNPCByID(World, FName(TEXT("NPC_CaravanMasterDorn"))))
		{
			if (ACWAIController* AI = Dorn->GetCWAIController())
			{
				AI->EmitBark(FText::FromString(TEXT("该死的骗子！这只铁匣里面全是废铁！给我追杀那个小子！")));
				AI->TriggerHostileCombat(UGameplayStatics::GetPlayerPawn(World, 0));
			}
		}
	}
}
