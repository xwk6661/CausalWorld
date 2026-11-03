// Copyright AIWorld Project. All Rights Reserved.

#include "AgentMind.h"
#include "TagMatcher.h"
#include "SpecialStatsComponent.h"
#include "WorldState.h"
#include "AIWorldLog.h"

UAgentMind::UAgentMind()
{
	TagMatcher = nullptr;
}

void UAgentMind::Initialize(UTagMatcher* InMatcher)
{
	TagMatcher = InMatcher;
}

FString UAgentMind::AssembleMicrographDSL(
	const FString& QuestStage,
	const FString& NPCRole,
	const FString& NPCGoal,
	const FString& WorldFacts,
	const FGameplayTag& PlayerIntent,
	const TArray<FSemanticEntry>& Payloads,
	const TArray<FQuestCandidateNode>& CandidateNodes)
{
	FString DSL;
	DSL += FString::Printf(TEXT("[QUEST_CTX]\nSTAGE: %s\n\n"), *QuestStage);
	DSL += FString::Printf(TEXT("[NPC_PROFILE]\nROLE: %s\nGOAL: %s\n\n"), *NPCRole, *NPCGoal);
	DSL += FString::Printf(TEXT("[MEMORY_FACTS]\nWORLD_FACT: %s\n\n"), *WorldFacts);
	DSL += FString::Printf(TEXT("[PLAYER_PAYLOAD]\nINTENT: %s\nITEMS:\n"), *PlayerIntent.ToString());

	for (int32 i = 0; i < Payloads.Num(); ++i)
	{
		const FSemanticEntry& P = Payloads[i];
		FString FormStr = (P.PayloadType == EPayloadType::Item) ? TEXT("Item") : TEXT("Clue");
		FString AuthStr = (P.AuthenticityTag == EAuthenticityTag::Authentic) ? TEXT("Authentic") : TEXT("Forged");
		DSL += FString::Printf(TEXT("- P%d(%s, %s): [CAT:%s | SUBJ_REL:%s | ACT:%s | OBJ_REL:%s | MOD:%s]\n"),
			i + 1, *FormStr, *AuthStr,
			*P.AtomicTuple.CategoryTag.ToString(),
			*P.AtomicTuple.SubjectEntityID.ToString(),
			*P.AtomicTuple.ActionOrEffectTag.ToString(),
			*P.AtomicTuple.ObjectEntityID.ToString(),
			*P.AtomicTuple.StateOrAuthTag.ToString());
	}

	DSL += TEXT("\n[CANDIDATE_NODES]\n");
	for (int32 i = 0; i < CandidateNodes.Num() && i < 3; ++i)
	{
		DSL += FString::Printf(TEXT("- N%d: %s\n"), i + 1, *CandidateNodes[i].ContractDSL.RawPredicateDSL);
	}
	DSL += TEXT("- STAY: [FALLBACK:Insufficient_Or_Irrelevant]\n");

	return DSL;
}

bool UAgentMind::Parse5SlotString(const FString& InStr, FRouterOutput& OutResult)
{
	OutResult.Raw5SlotString = InStr;

	// Extract [T:..]
	int32 TStart = InStr.Find(TEXT("[T:"));
	int32 MStart = InStr.Find(TEXT("[M:"));
	int32 EStart = InStr.Find(TEXT("[E:"));
	int32 FStart = InStr.Find(TEXT("[F:"));
	int32 GStart = InStr.Find(TEXT("[G:"));

	if (TStart == INDEX_NONE || MStart == INDEX_NONE || EStart == INDEX_NONE || FStart == INDEX_NONE || GStart == INDEX_NONE)
	{
		return false;
	}

	auto ExtractValue = [&InStr](int32 Pos, const FString& Prefix) -> FString {
		int32 ValStart = Pos + Prefix.Len();
		int32 EndBracket = InStr.Find(TEXT("]"), ESearchCase::IgnoreCase, ESearchDir::FromStart, ValStart);
		if (EndBracket != INDEX_NONE)
		{
			return InStr.Mid(ValStart, EndBracket - ValStart);
		}
		return FString();
	};

	FString TVal = ExtractValue(TStart, TEXT("[T:"));
	FString MVal = ExtractValue(MStart, TEXT("[M:"));
	FString EVal = ExtractValue(EStart, TEXT("[E:"));
	FString FVal = ExtractValue(FStart, TEXT("[F:"));
	FString GVal = ExtractValue(GStart, TEXT("[G:"));

	// Map T
	if (TVal == TEXT("DECISIVE")) OutResult.Tier = ETier::Decisive;
	else if (TVal == TEXT("LEVERAGE")) OutResult.Tier = ETier::Leverage;
	else if (TVal == TEXT("PARTIAL")) OutResult.Tier = ETier::Partial;
	else OutResult.Tier = ETier::Reject;

	// Map M
	OutResult.MappedNodeAlias = FName(*MVal);

	// Map E
	if (EVal == TEXT("RAGE")) OutResult.Emotion = EEmotion::Rage;
	else if (EVal == TEXT("ALERT")) OutResult.Emotion = EEmotion::Alert;
	else if (EVal == TEXT("SUSPICIOUS")) OutResult.Emotion = EEmotion::Suspicious;
	else if (EVal == TEXT("PANIC")) OutResult.Emotion = EEmotion::Panic;
	else if (EVal == TEXT("GREED")) OutResult.Emotion = EEmotion::Greed;
	else OutResult.Emotion = EEmotion::Calm;

	// Map F
	if (FVal == TEXT("FB_01")) OutResult.Feedback = EFeedback::FB_01;
	else if (FVal == TEXT("FB_02")) OutResult.Feedback = EFeedback::FB_02;
	else if (FVal == TEXT("FB_03")) OutResult.Feedback = EFeedback::FB_03;
	else if (FVal == TEXT("FB_04")) OutResult.Feedback = EFeedback::FB_04;
	else if (FVal == TEXT("FB_05")) OutResult.Feedback = EFeedback::FB_05;
	else OutResult.Feedback = EFeedback::FB_WRONG_NPC;

	// Map G
	if (GVal == TEXT("NONE")) OutResult.GapReason = EGapReason::None;
	else if (GVal == TEXT("MISS_IDENTITY_LINK")) OutResult.GapReason = EGapReason::MissIdentityLink;
	else if (GVal == TEXT("MISS_LETHAL_STATE")) OutResult.GapReason = EGapReason::MissLethalState;
	else if (GVal == TEXT("MISS_AUTH_SEAL")) OutResult.GapReason = EGapReason::MissAuthSeal;
	else if (GVal == TEXT("REASON_RANK_FEAR")) OutResult.GapReason = EGapReason::ReasonRankFear;
	else if (GVal == TEXT("REASON_SELF_GUILT")) OutResult.GapReason = EGapReason::ReasonSelfGuilt;
	else OutResult.GapReason = EGapReason::ReasonNoJurisdiction;

	return true;
}

FRouterOutput UAgentMind::RouteInteraction(
	const USpecialStatsComponent* TargetNPC,
	const FGameplayTag& PlayerIntent,
	const TArray<FSemanticEntry>& Payloads,
	const TArray<FQuestCandidateNode>& Candidates,
	const UWorldState* WorldState)
{
	FRouterOutput Result;

	if (Candidates.Num() == 0 || Payloads.Num() == 0)
	{
		Parse5SlotString(TEXT("[T:REJECT][M:STAY][E:CALM][F:FB_WRONG_NPC][G:REASON_NO_JURISDICTION]"), Result);
		return Result;
	}

	// 1. TagMatcher overlap gate (0 AI cost)
	bool bAnyOverlap = false;
	for (const FSemanticEntry& Payload : Payloads)
	{
		for (const FQuestCandidateNode& Cand : Candidates)
		{
			FGameplayTagContainer TargetTags;
			TargetTags.AppendTags(Cand.ContractDSL.AllowedIntents);
			if (Cand.ContractDSL.RequiredPredicateTag.IsValid())
			{
				TargetTags.AddTag(Cand.ContractDSL.RequiredPredicateTag);
			}
			if (Cand.ContractDSL.RequiredStateMod.IsValid())
			{
				TargetTags.AddTag(Cand.ContractDSL.RequiredStateMod);
			}

			if (Cand.ContractDSL.AllowedIntents.HasTag(PlayerIntent) || (TagMatcher && TagMatcher->HasOverlap(Payload, TargetTags)))
			{
				bAnyOverlap = true;
				break;
			}
		}
		if (bAnyOverlap) break;
	}

	if (!bAnyOverlap)
	{
		// Short-circuit reject (0 AI cost)
		Parse5SlotString(TEXT("[T:REJECT][M:STAY][E:CALM][F:FB_WRONG_NPC][G:REASON_NO_JURISDICTION]"), Result);
		Result.TargetNodeID = NAME_None;
		return Result;
	}

	// 2. Deterministic Canonical Routing (Milestone M-0.5 Specification)
	const FSemanticEntry& P1 = Payloads[0];
	const FQuestCandidateNode& N1 = Candidates[0];
	Result.TargetNodeID = N1.NodeID;

	// Case 1: 《One for My Baby》 - Preemptive Jump
	// Intent == Accuse, Contract Category Doc.Contract, Mod.Signed_Original -> DECISIVE
	if (PlayerIntent == FGameplayTag::RequestGameplayTag(TEXT("Intent.Accuse")))
	{
		if (P1.AtomicTuple.StateOrAuthTag == FGameplayTag::RequestGameplayTag(TEXT("Mod.Signed_Original")))
		{
			Parse5SlotString(TEXT("[T:DECISIVE][M:N1][E:RAGE][F:FB_01][G:NONE]"), Result);
			Result.TargetNodeID = N1.NodeID;
			return Result;
		}
		else if (Payloads.Num() >= 2)
		{
			// Path B: Double circumstantial clues -> LEVERAGE + MISS_AUTH_SEAL
			Parse5SlotString(TEXT("[T:LEVERAGE][M:N1][E:SUSPICIOUS][F:FB_02][G:MISS_AUTH_SEAL]"), Result);
			Result.TargetNodeID = N1.NodeID;
			return Result;
		}
	}

	// Case 2: Guard Embezzle Ledger - Leverage & Rank Fear
	if (PlayerIntent == FGameplayTag::RequestGameplayTag(TEXT("Intent.Leverage")))
	{
		if (P1.AtomicTuple.ActionOrEffectTag == FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Embezzle")))
		{
			Parse5SlotString(TEXT("[T:LEVERAGE][M:N1][E:ALERT][F:FB_02][G:REASON_RANK_FEAR]"), Result);
			Result.TargetNodeID = N1.NodeID;
			return Result;
		}
	}

	// Case 3: One-Eyed Hawke Bounty - Substitute
	if (PlayerIntent == FGameplayTag::RequestGameplayTag(TEXT("Intent.Substitute")))
	{
		// Substitute A: Bloodstained Gear -> DECISIVE
		if (TagMatcher && TagMatcher->MatchesRequirement(P1, FGameplayTag::RequestGameplayTag(TEXT("Act.Combat.Eliminated"))))
		{
			Parse5SlotString(TEXT("[T:DECISIVE][M:N1][E:CALM][F:FB_01][G:NONE]"), Result);
			Result.TargetNodeID = N1.NodeID;
			return Result;
		}
		// Substitute B: Intact Diary -> PARTIAL + MISS_LETHAL_STATE
		if (P1.AtomicTuple.StateOrAuthTag == FGameplayTag::RequestGameplayTag(TEXT("Mod.State_Intact")))
		{
			Parse5SlotString(TEXT("[T:PARTIAL][M:STAY][E:SUSPICIOUS][F:FB_04][G:MISS_LETHAL_STATE]"), Result);
			Result.TargetNodeID = NAME_None;
			return Result;
		}
	}

	// Default fallback
	Parse5SlotString(TEXT("[T:PARTIAL][M:STAY][E:CALM][F:FB_04][G:MISS_IDENTITY_LINK]"), Result);
	Result.TargetNodeID = NAME_None;
	return Result;
}

FString UAgentMind::AssembleControlledFeedback(
	const FRouterOutput& AIOut,
	const FSemanticEntry& PrimaryPayload,
	const FQuestCandidateNode& TargetNode,
	USpecialStatsComponent* NPCComp)
{
	// A: Attitude Prefix based on Emotion
	FString A_Prefix;
	switch (AIOut.Emotion)
	{
	case EEmotion::Rage:
		A_Prefix = TEXT("（双目赤红，握紧狙击枪）");
		break;
	case EEmotion::Alert:
		A_Prefix = TEXT("（手按在剑柄上，警惕地环顾四周）");
		break;
	case EEmotion::Suspicious:
		A_Prefix = TEXT("（双眼微眯，反复审视着手中的物证）");
		break;
	case EEmotion::Panic:
		A_Prefix = TEXT("（脸色煞白，冷汗顺着额角滑落）");
		break;
	default:
		A_Prefix = TEXT("（神情平静地打量了你一眼）");
		break;
	}

	// B: Core Logical Response based on Feedback, GapReason, and Dual-Track PayloadForm (P1-5)
	FString B_Core;
	FString ItemName = PrimaryPayload.DisplayName.ToString();
	const bool bIsFact = (PrimaryPayload.PayloadType == EPayloadType::WorldFact) ||
	                     (PrimaryPayload.PayloadForm == EPayloadForm::EventFact);
	FString SubjectPrefix = bIsFact ?
		FString::Printf(TEXT("你提到的【%s】"), *ItemName) :
		FString::Printf(TEXT("你出示的这件【%s】"), *ItemName);

	if (AIOut.Feedback == EFeedback::FB_01)
	{
		B_Core = FString::Printf(TEXT("%s是无可辩驳的铁证！一切都说得通了。"), *SubjectPrefix);
	}
	else if (AIOut.Feedback == EFeedback::FB_02)
	{
		if (AIOut.GapReason == EGapReason::ReasonRankFear)
		{
			B_Core = FString::Printf(TEXT("这本【%s】……上头神仙打架，我一个小卒子可不想惹祸上身！快收起来，我放你过去。"), *ItemName);
		}
		else if (AIOut.GapReason == EGapReason::MissAuthSeal)
		{
			B_Core = FString::Printf(TEXT("你带来的【%s】确实可疑，但缺少签名原件印章，光凭两份零散线索不能直接定罪。"), *ItemName);
		}
		else
		{
			B_Core = FString::Printf(TEXT("【%s】有些份量，但仅凭这些还不够。"), *ItemName);
		}
	}
	else if (AIOut.Feedback == EFeedback::FB_04)
	{
		if (AIOut.GapReason == EGapReason::MissLethalState)
		{
			if (bIsFact)
			{
				B_Core = FString::Printf(TEXT("%s只能证明事件发生过，可证明不了人已经死了。拿件染血的贴身信物再来！"), *SubjectPrefix);
			}
			else
			{
				B_Core = FString::Printf(TEXT("%s只能证明物品是他的，可证明不了人已经死了。拿件染血的贴身信物再来！"), *SubjectPrefix);
			}
		}
		else
		{
			B_Core = FString::Printf(TEXT("【%s】线索太过单薄，无法说明任何问题。"), *ItemName);
		}
	}
	else if (AIOut.Feedback == EFeedback::FB_WRONG_NPC)
	{
		B_Core = TEXT("这东西不归我管，你找错人了。");
	}
	else
	{
		B_Core = TEXT("我听不明白你在说什么。");
	}

	// C: Tail Personality (with single-session cooldown)
	FString C_Tail;
	if (NPCComp && !NPCComp->bPlayedTailInCurrentSession)
	{
		C_Tail = TEXT("……我劝你最好别拿这种半吊子东西糊弄我。");
		NPCComp->bPlayedTailInCurrentSession = true;
	}

	if (C_Tail.IsEmpty())
	{
		return FString::Printf(TEXT("%s %s"), *A_Prefix, *B_Core);
	}
	return FString::Printf(TEXT("%s %s %s"), *A_Prefix, *B_Core, *C_Tail);
}
