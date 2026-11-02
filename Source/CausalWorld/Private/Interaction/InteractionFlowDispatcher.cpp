// Copyright AIWorld Project. All Rights Reserved.

#include "InteractionFlowDispatcher.h"
#include "SpecialStatsComponent.h"
#include "AIWorldSmartObjectComponent.h"
#include "TagMatcher.h"
#include "AIWorldLog.h"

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

	int32 PersonalityMod = 0;
	if (NPCStats && NPCStats->Traits.HasTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Craven")), false)))
	{
		PersonalityMod -= 10; // Cowardly guard is easier to intimidate
	}

	OutFinalThreshold = BaseDifficulty + PersonalityMod - AnchorDeterrenceMod - LeveragePower;
	int32 PlayerSkill = PlayerStats ? PlayerStats->GetSpeech() : 50;
	int32 RawDelta = PlayerSkill - OutFinalThreshold;
	OutDeltaNorm = RawDelta + BreakthroughMod;

	if (RawDelta < -20 && LeveragePower > 0)
	{
		OutBand = ENegotiationBand::FloorProtectionFallback;
		OutSuccessProbability = 0.0f;
	}
	else if (OutDeltaNorm >= 0)
	{
		OutBand = ENegotiationBand::GreenSuccess;
		OutSuccessProbability = 1.0f;
	}
	else if (RawDelta >= -10)
	{
		OutBand = ENegotiationBand::StalemateBand;
		int32 Luck = PlayerStats ? PlayerStats->Luck : 5;
		float BaseP = 0.50f + (RawDelta * 0.04f) + (Luck * 0.05f);
		OutSuccessProbability = FMath::Clamp(BaseP, 0.10f, 0.90f);
	}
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
	UAIWorldSmartObjectComponent* SmartComp,
	FName OfferedPayloadID,
	FName QuestNodeID,
	int64 SaveGameSeed,
	int32 CustomBaseDifficulty)
{
	FNegotiationTurnResult Result;
	Result.Channel = Channel;

	// ---------------------------------------------------------------------------
	// Channel 1: Native deterministic / routine interaction (0 AI overhead)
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
	// Channel 2: SPECIAL attribute numeric check (0 AI overhead)
	// ---------------------------------------------------------------------------
	if (Channel == EInteractionChannel::Channel2_AttributeCheck)
	{
		const int32 BaseDifficulty = CustomBaseDifficulty;
		const int32 PlayerSpeech = PlayerStats ? PlayerStats->GetSpeech() : 40;
		const int32 PlayerStrength = PlayerStats ? PlayerStats->Strength : 5;
		// Weighted check using Charisma/Speech + Strength presence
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
	// Channel 3: Composite leverage & 3-zone critical negotiation game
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
		// Default fallback power for well-known demo items
		if (OfferedPayloadID == FName(TEXT("Item_Silver_Candlestick")))
		{
			LeveragePower = 35; // Stolen lord candlestick is a lethal leverage!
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
		// Empty / irrelevant evidence presented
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

	// Calculate threshold
	int32 PersonalityMod = 0;
	if (NPCStats && NPCStats->Traits.HasTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Craven")), false)))
	{
		PersonalityMod -= 10; // Craven NPC is more susceptible to high leverage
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
			0, // BreakthroughMod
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
		// Standalone calculation fallback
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
