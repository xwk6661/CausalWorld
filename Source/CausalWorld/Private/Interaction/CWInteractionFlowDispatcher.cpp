// Copyright CausalWorld Project. All Rights Reserved.

#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Interaction/CWWorldActionService.h"
#include "Interaction/CWSemanticNegotiationService.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Interaction/CWSmartObjectComponent.h"
#include "Simulation/CWTagMatcher.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/Quest/CWPreemptiveFactTracker.h"
#include "Simulation/Quest/CWDeclarativeQuestSubsystem.h"
#include "Dialogue/CWAgentMind.h"
#include "Dialogue/CWTextAssembler.h"
#include "Interaction/CWActionValidator.h"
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


UCWInteractionFlowDispatcher::UCWInteractionFlowDispatcher()
{
}

void UCWInteractionFlowDispatcher::PreviewChannel3Odds(
	UCWSpecialStatsComponent* PlayerStats,
	UCWSpecialStatsComponent* NPCStats,
	int32 LeveragePower,
	int32 BaseDifficulty,
	int32 BreakthroughMod,
	int32& OutFinalThreshold,
	int32& OutDeltaNorm,
	float& OutSuccessProbability,
	ECWNegotiationBand& OutBand)
{
	// 1. 锚点记忆威慑加成：重大事件 (Severity >= 80) 提高警戒阈值
	int32 AnchorDeterrenceMod = 0;
	if (NPCStats)
	{
		for (const FCWMemoryEntry& Mem : NPCStats->AnchorLedger)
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
		OutBand = ECWNegotiationBand::FloorProtectionFallback;
		OutSuccessProbability = 0.0f;
	}
	// 绿色确信通过区段：净差值 >= 0，100% 成功
	else if (OutDeltaNorm >= 0)
	{
		OutBand = ECWNegotiationBand::GreenSuccess;
		OutSuccessProbability = 1.0f;
	}
	// 黄色临界博弈区段：-10 <= RawDelta < 0，基于口才与幸运掷骰
	else if (RawDelta >= -10)
	{
		OutBand = ECWNegotiationBand::StalemateBand;
		int32 Luck = PlayerStats ? PlayerStats->Luck : 5;
		float BaseP = 0.50f + (RawDelta * 0.04f) + (Luck * 0.05f);
		OutSuccessProbability = FMath::Clamp(BaseP, 0.10f, 0.90f);
	}
	// 红色确定性失败区段
	else
	{
		OutBand = ECWNegotiationBand::RedFailure;
		OutSuccessProbability = 0.0f;
	}
}

FCWNegotiationTurnResult UCWInteractionFlowDispatcher::DispatchInteraction(
	ECWInteractionChannel Channel,
	UCWSpecialStatsComponent* PlayerStats,
	UCWSpecialStatsComponent* NPCStats,
	UCWSmartObjectComponent* SmartComp,
	FName OfferedPayloadID,
	FName QuestNodeID,
	int64 SaveGameSeed,
	int32 CustomBaseDifficulty)
{
	FCWNegotiationTurnResult Result;
	Result.Channel = Channel;

	// ---------------------------------------------------------------------------
	// 通道 1: 原生直觉式日常交涉 (0 AI 模型开销)
	// ---------------------------------------------------------------------------
	if (Channel == ECWInteractionChannel::Channel1_NativeDirect)
	{
		Result.bPassed = true;
		Result.Band = ECWNegotiationBand::GreenSuccess;
		Result.SuccessProbability = 1.0f;
		Result.FinalThreshold = 0;
		Result.DeltaNorm = 100;
		Result.RouterOutput.Tier = ECWTier::Decisive;
		Result.RouterOutput.Emotion = ECWEmotion::Calm;
		Result.RouterOutput.Feedback = ECWFeedback::FB_01;
		Result.RouterOutput.GapReason = ECWGapReason::None;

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
	if (Channel == ECWInteractionChannel::Channel2_AttributeCheck)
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
			Result.Band = ECWNegotiationBand::GreenSuccess;
			Result.SuccessProbability = 1.0f;
			Result.RouterOutput.Tier = ECWTier::Decisive;
			Result.RouterOutput.Emotion = ECWEmotion::Calm;
			Result.RouterOutput.Feedback = ECWFeedback::FB_01;
			Result.RouterOutput.GapReason = ECWGapReason::None;

			Result.ControlledDialogue = TEXT("守卫打量了你两眼，被你强硬的气场与腰间利刃所震慑，迟疑着后退一步：“好……看你气度不凡，这次就网开一面放你过去，切勿在关外生事！”");
		}
		else
		{
			Result.bPassed = false;
			Result.Band = ECWNegotiationBand::RedFailure;
			Result.SuccessProbability = 0.0f;
			Result.RouterOutput.Tier = ECWTier::Reject;
			Result.RouterOutput.Emotion = ECWEmotion::Alert;
			Result.RouterOutput.Feedback = ECWFeedback::FB_04;
			Result.RouterOutput.GapReason = ECWGapReason::None;

			Result.ControlledDialogue = TEXT("守卫冷笑一声，按住腰刀跨前一步：“少跟我来这套虚张声势！凭你这点底气也敢在北门哨卡吆五喝六？立即退后，否则当场缉拿！”");
		}
		return Result;
	}

	// ---------------------------------------------------------------------------
	// 通道 3: 复合筹码施压与三区段临界博弈
	// ---------------------------------------------------------------------------
	int32 LeveragePower = 0;
	FCWSemanticEntry FoundEntry;
	bool bFoundPayload = false;

	if (PlayerStats)
	{
		for (const FCWSemanticEntry& Entry : PlayerStats->SemanticEntries)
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
		Result.Band = ECWNegotiationBand::RedFailure;
		Result.SuccessProbability = 0.0f;
		Result.FinalThreshold = CustomBaseDifficulty;
		Result.DeltaNorm = -50;
		Result.RouterOutput.Tier = ECWTier::Reject;
		Result.RouterOutput.Emotion = ECWEmotion::Calm;
		Result.RouterOutput.Feedback = ECWFeedback::FB_WRONG_NPC;
		Result.RouterOutput.GapReason = ECWGapReason::ReasonNoJurisdiction;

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
		Result.Band = ECWNegotiationBand::FloorProtectionFallback;
		Result.RouterOutput.Tier = ECWTier::Partial;
		Result.RouterOutput.Emotion = ECWEmotion::Suspicious;
		Result.RouterOutput.Feedback = ECWFeedback::FB_04;
		Result.RouterOutput.GapReason = ECWGapReason::MissAuthSeal;

		Result.ControlledDialogue = TEXT("守卫仔细端详着你递过来的物品，神情有些动摇，但仍摇头叹息：“这东西虽然非同小可，但缺少领主官印与联络证明。光凭此物我还担不起掉脑袋的风险，你还得拿到更确凿的证明。”");
	}
	else if (DeltaNorm >= 0)
	{
		Result.Band = ECWNegotiationBand::GreenSuccess;
		Result.bPassed = true;
		Result.RouterOutput.Tier = ECWTier::Decisive;
		Result.RouterOutput.Emotion = ECWEmotion::Panic;
		Result.RouterOutput.Feedback = ECWFeedback::FB_03;
		Result.RouterOutput.GapReason = ECWGapReason::ReasonRankFear;

		Result.ControlledDialogue = TEXT("守卫倒吸一口凉气，双手发颤地按住那件信物：“这……这是领主府的私密物件？！你怎么会有这个……快收起来！赶紧走，千万别跟任何人提起在北门见过我！”");
	}
	else if (DeltaNorm >= -10)
	{
		Result.Band = ECWNegotiationBand::StalemateBand;
		Result.RouterOutput.Tier = ECWTier::Leverage;
		Result.RouterOutput.Emotion = ECWEmotion::Suspicious;
		Result.RouterOutput.Feedback = ECWFeedback::FB_02;
		Result.RouterOutput.GapReason = ECWGapReason::None;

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
		Result.Band = ECWNegotiationBand::RedFailure;
		Result.bPassed = false;
		Result.RouterOutput.Tier = ECWTier::Reject;
		Result.RouterOutput.Emotion = ECWEmotion::Rage;
		Result.RouterOutput.Feedback = ECWFeedback::FB_05;
		Result.RouterOutput.GapReason = ECWGapReason::ReasonNoJurisdiction;

		Result.ControlledDialogue = TEXT("守卫脸色一沉，勃然大怒：“你拿这种无关紧要的破烂就想买通我？把当值的卫兵当成什么人了！速速收回，休得无理取闹！”");
	}

	return Result;
}


// 世界动作与语义交涉服务薄转发

FCWInventoryUseResult UCWInteractionFlowDispatcher::ExecuteUseInventoryItem(UWorld* World, int32 ItemIndex)
{
	return UCWWorldActionService::ExecuteUseInventoryItem(World, ItemIndex);
}

FCWPickpocketAttemptResult UCWInteractionFlowDispatcher::ExecutePickpocketAttempt(UWorld* World, ACWNPCCharacter* TargetNPC, int32 ItemIndex)
{
	return UCWWorldActionService::ExecutePickpocketAttempt(World, TargetNPC, ItemIndex);
}

bool UCWInteractionFlowDispatcher::HandleDialogueWorldEvent(UWorld* World, FName EventTag, ACWNPCCharacter* SourceNPC, APawn* PlayerPawn, FName CurrentDialogueNode, FString& OutNotificationMsg, FLinearColor& OutNotificationColor, float& OutNotificationDuration)
{
	return UCWWorldActionService::HandleDialogueWorldEvent(World, EventTag, SourceNPC, PlayerPawn, CurrentDialogueNode, OutNotificationMsg, OutNotificationColor, OutNotificationDuration);
}

void UCWInteractionFlowDispatcher::RetractNorthGateBarriers(UWorld* World)
{
	UCWWorldActionService::RetractNorthGateBarriers(World);
}

FCWRouterOutput UCWInteractionFlowDispatcher::EvaluateLiveSemanticRoute(UWorld* World, ACWNPCCharacter* TargetNPC, const FGameplayTag& PlayerIntent, FName OfferedItemID, FString& OutControlledFeedback)
{
	return UCWWorldActionService::EvaluateLiveSemanticRoute(World, TargetNPC, PlayerIntent, OfferedItemID, OutControlledFeedback);
}

FCWPickpocketAttemptResult UCWInteractionFlowDispatcher::ExecutePlantItemAttempt(UWorld* World, ACWNPCCharacter* TargetNPC, int32 PlayerInvIndex)
{
	return UCWSemanticNegotiationService::ExecutePlantItemAttempt(World, TargetNPC, PlayerInvIndex);
}

FCWPostGateVerdict UCWInteractionFlowDispatcher::ApplyPostGateVerdict(UWorld* World, ACWNPCCharacter* TargetNPC, const FCWSemanticQueryContext& Context, const FCWPostGateVerdict& InVerdict, FString& OutControlledDialogue, const FString& InPolishedDialogueOverride)
{
	return UCWSemanticNegotiationService::ApplyPostGateVerdict(World, TargetNPC, Context, InVerdict, OutControlledDialogue, InPolishedDialogueOverride);
}

FCWPostGateVerdict UCWInteractionFlowDispatcher::ExecuteOfferTraySync(UWorld* World, ACWNPCCharacter* TargetNPC, const FCWSemanticQueryContext& RawContext, FString& OutControlledDialogue)
{
	return UCWSemanticNegotiationService::ExecuteOfferTraySync(World, TargetNPC, RawContext, OutControlledDialogue);
}

FGuid UCWInteractionFlowDispatcher::SubmitOfferTrayAsync(
	UWorld* World,
	ACWNPCCharacter* TargetNPC,
	const FCWSemanticQueryContext& RawContext,
	TFunction<void(const FCWPostGateVerdict&, const FString&)> OnResolved)
{
	return UCWSemanticNegotiationService::SubmitOfferTrayAsync(this, World, TargetNPC, RawContext, MoveTemp(OnResolved));
}

void UCWInteractionFlowDispatcher::CancelPendingOfferTray(ACWNPCCharacter* TargetNPC)
{
	UCWSemanticNegotiationService::CancelPendingOfferTray(this, TargetNPC);
}

void UCWInteractionFlowDispatcher::SettleTwoBeatAction(ACWNPCCharacter* ActingNPC, ECWWorldVerb Verb, FName TargetID)
{
	UCWSemanticNegotiationService::SettleTwoBeatAction(this, ActingNPC, Verb, TargetID);
}

void UCWInteractionFlowDispatcher::TriggerDecoyBoxInspection(UWorld* World)
{
	UCWSemanticNegotiationService::TriggerDecoyBoxInspection(this, World);
}
