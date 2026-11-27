// Copyright CausalWorld Project. All Rights Reserved.

#include "Dialogue/CWAgentMind.h"
#include "Simulation/CWTagMatcher.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWWorldState.h"
#include "Core/CWLog.h"

UCWAgentMind::UCWAgentMind()
{
	TagMatcher = nullptr;
}

void UCWAgentMind::Initialize(UCWTagMatcher* InMatcher)
{
	TagMatcher = InMatcher;
}

FString UCWAgentMind::AssembleMicrographDSL(
	const FString& QuestStage,
	const FString& NPCRole,
	const FString& NPCGoal,
	const FString& WorldFacts,
	const FGameplayTag& PlayerIntent,
	const TArray<FCWSemanticEntry>& Payloads,
	const TArray<FCWQuestCandidateNode>& CandidateNodes)
{
	// 按照 TDD §3.2 规范组装去具象化上下文，将具体物品/人名抹去转换为标准化结构
	FString DSL;
	DSL += FString::Printf(TEXT("[QUEST_CTX]\nSTAGE: %s\n\n"), *QuestStage);
	DSL += FString::Printf(TEXT("[NPC_PROFILE]\nROLE: %s\nGOAL: %s\n\n"), *NPCRole, *NPCGoal);
	DSL += FString::Printf(TEXT("[MEMORY_FACTS]\nWORLD_FACT: %s\n\n"), *WorldFacts);
	DSL += FString::Printf(TEXT("[PLAYER_PAYLOAD]\nINTENT: %s\nITEMS:\n"), *PlayerIntent.ToString());

	// 序列化出示证据载荷：P1, P2 ...
	for (int32 i = 0; i < Payloads.Num(); ++i)
	{
		const FCWSemanticEntry& P = Payloads[i];
		FString FormStr = (P.PayloadType == ECWPayloadType::Item) ? TEXT("Item") : TEXT("Clue");
		FString AuthStr = (P.AuthenticityTag == ECWAuthenticityTag::Authentic) ? TEXT("Authentic") : TEXT("Forged");
		DSL += FString::Printf(TEXT("- P%d(%s, %s): [CAT:%s | SUBJ_REL:%s | ACT:%s | OBJ_REL:%s | MOD:%s]\n"),
			i + 1, *FormStr, *AuthStr,
			*P.AtomicTuple.CategoryTag.ToString(),
			*P.AtomicTuple.SubjectEntityID.ToString(),
			*P.AtomicTuple.ActionOrEffectTag.ToString(),
			*P.AtomicTuple.ObjectEntityID.ToString(),
			*P.AtomicTuple.StateOrAuthTag.ToString());
	}

	// 序列化任务前置候选收束节点：N1, N2 ...
	DSL += TEXT("\n[CANDIDATE_NODES]\n");
	for (int32 i = 0; i < CandidateNodes.Num() && i < 3; ++i)
	{
		DSL += FString::Printf(TEXT("- N%d: %s\n"), i + 1, *CandidateNodes[i].ContractDSL.RawPredicateDSL);
	}
	DSL += TEXT("- STAY: [FALLBACK:Insufficient_Or_Irrelevant]\n");

	return DSL;
}

bool UCWAgentMind::Parse5SlotString(const FString& InStr, FCWRouterOutput& OutResult)
{
	OutResult.Raw5SlotString = InStr;

	// 寻找 5 个基础槽位标识起始位置
	const int32 TStart = InStr.Find(TEXT("[T:"));
	const int32 MStart = InStr.Find(TEXT("[M:"));
	const int32 EStart = InStr.Find(TEXT("[E:"));
	const int32 FStart = InStr.Find(TEXT("[F:"));
	const int32 GStart = InStr.Find(TEXT("[G:"));

	if (TStart == INDEX_NONE || MStart == INDEX_NONE || EStart == INDEX_NONE || FStart == INDEX_NONE || GStart == INDEX_NONE)
	{
		return false;
	}

	// 提取中括号内部子串的辅助 Lambda
	auto ExtractValue = [&InStr](int32 Pos, const FString& Prefix) -> FString {
		int32 ValStart = Pos + Prefix.Len();
		int32 EndBracket = InStr.Find(TEXT("]"), ESearchCase::IgnoreCase, ESearchDir::FromStart, ValStart);
		if (EndBracket != INDEX_NONE)
		{
			return InStr.Mid(ValStart, EndBracket - ValStart);
		}
		return FString();
	};

	const FString TVal = ExtractValue(TStart, TEXT("[T:"));
	const FString MVal = ExtractValue(MStart, TEXT("[M:"));
	const FString EVal = ExtractValue(EStart, TEXT("[E:"));
	const FString FVal = ExtractValue(FStart, TEXT("[F:"));
	const FString GVal = ExtractValue(GStart, TEXT("[G:"));

	// 1. 映射 [T:Tier] 判定分级
	if (TVal == TEXT("DECISIVE")) OutResult.Tier = ECWTier::Decisive;
	else if (TVal == TEXT("LEVERAGE")) OutResult.Tier = ECWTier::Leverage;
	else if (TVal == TEXT("PARTIAL")) OutResult.Tier = ECWTier::Partial;
	else OutResult.Tier = ECWTier::Reject;

	// 2. 映射 [M:MappedNode] 节点别名
	OutResult.MappedNodeAlias = FName(*MVal);

	// 3. 映射 [E:Emotion] NPC 情绪状态
	if (EVal == TEXT("RAGE")) OutResult.Emotion = ECWEmotion::Rage;
	else if (EVal == TEXT("ALERT")) OutResult.Emotion = ECWEmotion::Alert;
	else if (EVal == TEXT("SUSPICIOUS")) OutResult.Emotion = ECWEmotion::Suspicious;
	else if (EVal == TEXT("PANIC")) OutResult.Emotion = ECWEmotion::Panic;
	else if (EVal == TEXT("GREED")) OutResult.Emotion = ECWEmotion::Greed;
	else OutResult.Emotion = ECWEmotion::Calm;

	// 4. 映射 [F:Feedback] 结构化反馈码
	if (FVal == TEXT("FB_01")) OutResult.Feedback = ECWFeedback::FB_01;
	else if (FVal == TEXT("FB_02")) OutResult.Feedback = ECWFeedback::FB_02;
	else if (FVal == TEXT("FB_03")) OutResult.Feedback = ECWFeedback::FB_03;
	else if (FVal == TEXT("FB_04")) OutResult.Feedback = ECWFeedback::FB_04;
	else if (FVal == TEXT("FB_05")) OutResult.Feedback = ECWFeedback::FB_05;
	else OutResult.Feedback = ECWFeedback::FB_WRONG_NPC;

	// 5. 映射 [G:GapReason] 证据链缺失原因
	if (GVal == TEXT("NONE")) OutResult.GapReason = ECWGapReason::None;
	else if (GVal == TEXT("MISS_IDENTITY_LINK")) OutResult.GapReason = ECWGapReason::MissIdentityLink;
	else if (GVal == TEXT("MISS_LETHAL_STATE")) OutResult.GapReason = ECWGapReason::MissLethalState;
	else if (GVal == TEXT("MISS_AUTH_SEAL")) OutResult.GapReason = ECWGapReason::MissAuthSeal;
	else if (GVal == TEXT("REASON_RANK_FEAR")) OutResult.GapReason = ECWGapReason::ReasonRankFear;
	else if (GVal == TEXT("REASON_SELF_GUILT")) OutResult.GapReason = ECWGapReason::ReasonSelfGuilt;
	else OutResult.GapReason = ECWGapReason::ReasonNoJurisdiction;

	return true;
}

FCWRouterOutput UCWAgentMind::RouteInteraction(
	const UCWSpecialStatsComponent* TargetNPC,
	const FGameplayTag& PlayerIntent,
	const TArray<FCWSemanticEntry>& Payloads,
	const TArray<FCWQuestCandidateNode>& Candidates,
	const UCWWorldState* WorldState)
{
	FCWRouterOutput Result;

	// 基础防御性检查：无候选节点或无载荷，直接 0 成本拒绝
	if (Candidates.Num() == 0 || Payloads.Num() == 0)
	{
		Parse5SlotString(TEXT("[T:REJECT][M:STAY][E:CALM][F:FB_WRONG_NPC][G:REASON_NO_JURISDICTION]"), Result);
		return Result;
	}

	// 1. TagMatcher 快速交集门控（0 AI 模型成本开销）
	// 比对出示证据载荷与候选节点合同的标签闭包是否有重叠
	bool bAnyOverlap = false;
	for (const FCWSemanticEntry& Payload : Payloads)
	{
		for (const FCWQuestCandidateNode& Cand : Candidates)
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

	// 若完全无重合，立刻短路熔断拒绝，不产生任何 AI 消耗
	if (!bAnyOverlap)
	{
		Parse5SlotString(TEXT("[T:REJECT][M:STAY][E:CALM][F:FB_WRONG_NPC][G:REASON_NO_JURISDICTION]"), Result);
		Result.TargetNodeID = NAME_None;
		return Result;
	}

	// 2. 基准确定性规范推演（遵循 M-0.5 Specification）
	const FCWSemanticEntry& P1 = Payloads[0];
	const FCWQuestCandidateNode& N1 = Candidates[0];
	Result.TargetNodeID = N1.NodeID;

	// 用例 1: 《One for My Baby》指控与抢占跳步
	// 意图为 Accuse，出示签名原件 Mod.Signed_Original -> DECISIVE 决定性通过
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
			// 双重间接线索协同 -> LEVERAGE 强有说服力，但缺少盖章原件
			Parse5SlotString(TEXT("[T:LEVERAGE][M:N1][E:SUSPICIOUS][F:FB_02][G:MISS_AUTH_SEAL]"), Result);
			Result.TargetNodeID = N1.NodeID;
			return Result;
		}
	}

	// 用例 2: 守卫贪腐账本施压 (Intent.Leverage)
	if (PlayerIntent == FGameplayTag::RequestGameplayTag(TEXT("Intent.Leverage")))
	{
		if (P1.AtomicTuple.ActionOrEffectTag == FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Embezzle")))
		{
			// 涉及长官贪腐账本，守卫因官阶恐惧 (REASON_RANK_FEAR) 妥协放行
			Parse5SlotString(TEXT("[T:LEVERAGE][M:N1][E:ALERT][F:FB_02][G:REASON_RANK_FEAR]"), Result);
			Result.TargetNodeID = N1.NodeID;
			return Result;
		}
	}

	// 用例 3: 独眼霍克通缉赏金代用品出示 (Intent.Substitute)
	if (PlayerIntent == FGameplayTag::RequestGameplayTag(TEXT("Intent.Substitute")))
	{
		// 代用方案 A: 染血装备（Act.Combat.Eliminated 闭包命中） -> 决定性通过
		if (TagMatcher && TagMatcher->MatchesRequirement(P1, FGameplayTag::RequestGameplayTag(TEXT("Act.Combat.Eliminated"))))
		{
			Parse5SlotString(TEXT("[T:DECISIVE][M:N1][E:CALM][F:FB_01][G:NONE]"), Result);
			Result.TargetNodeID = N1.NodeID;
			return Result;
		}
		// 代用方案 B: 完好日记本（Mod.State_Intact） -> 证据链缺口：缺少致命死讯证明
		if (P1.AtomicTuple.StateOrAuthTag == FGameplayTag::RequestGameplayTag(TEXT("Mod.State_Intact")))
		{
			Parse5SlotString(TEXT("[T:PARTIAL][M:STAY][E:SUSPICIOUS][F:FB_04][G:MISS_LETHAL_STATE]"), Result);
			Result.TargetNodeID = NAME_None;
			return Result;
		}
	}

	// =========================================================================
	// 用例 4: 《城镇暗流：失窃烛台与哨卡戒严》实战全景多实体语义路由 (Town Intrigue)
	// =========================================================================
	const FName TargetRole = TargetNPC ? TargetNPC->RoleName : NAME_None;

	// 4.1 出示治安官特别手谕 (Item_PassagePermit)
	for (const FCWSemanticEntry& P : Payloads)
	{
		if (P.EntryID == FName(TEXT("Item_PassagePermit")) ||
			P.AtomicTuple.ActionOrEffectTag == FGameplayTag::RequestGameplayTag(TEXT("Act.Permit.Issued"), false))
		{
			Parse5SlotString(TEXT("[T:DECISIVE][M:N1][E:CALM][F:FB_01][G:NONE]"), Result);
			Result.TargetNodeID = N1.NodeID;
			return Result;
		}
	}

	// 4.2 双重实体凭证合流：失窃领主烛台 (Item_Silver_Candlestick) + 秘密债务账本 (Clue_Secret_Ledger)
	bool bHasCandlestick = false;
	bool bHasLedger = false;
	for (const FCWSemanticEntry& P : Payloads)
	{
		if (P.EntryID == FName(TEXT("Item_Silver_Candlestick")) ||
			P.AtomicTuple.ObjectEntityID == FName(TEXT("Item_Silver_Candlestick")))
		{
			bHasCandlestick = true;
		}
		if (P.EntryID == FName(TEXT("Clue_Secret_Ledger")) ||
			P.AtomicTuple.SubjectEntityID == FName(TEXT("NPC_Kunesh")))
		{
			bHasLedger = true;
		}
	}

	if (bHasCandlestick && bHasLedger)
	{
		// 双重证据链闭环：证实木工借款未还铤而走险窃取烛台的完整因果链条
		// 守卫与治安官均认定为决定性立功大破案，立即放行或奖赏！
		Parse5SlotString(TEXT("[T:DECISIVE][M:N1][E:PANIC][F:FB_01][G:NONE]"), Result);
		Result.TargetNodeID = N1.NodeID;
		return Result;
	}

	// 4.3 单独出示领主银烛台 (无来源证明)
	if (bHasCandlestick)
	{
		// 对黑市掮客弗里茨：贪婪接盘销赃 (FB_01 决定性收购)
		if (TargetRole == FName(TEXT("NPC_Fritz")) || (TargetNPC && TargetNPC->FactionTag.MatchesTag(FGameplayTag::RequestGameplayTag(TEXT("Faction.Outlaw"), false))))
		{
			Parse5SlotString(TEXT("[T:DECISIVE][M:N1][E:GREED][F:FB_01][G:NONE]"), Result);
			Result.TargetNodeID = N1.NodeID;
			return Result;
		}
		// 对北门守卫：证实赃物但怀疑玩家是贼 (FB_02 缺责任人归属绑定)
		Parse5SlotString(TEXT("[T:LEVERAGE][M:N1][E:SUSPICIOUS][F:FB_02][G:MISS_IDENTITY_LINK]"), Result);
		Result.TargetNodeID = N1.NodeID;
		return Result;
	}

	// 4.4 单独出示秘密债务账本
	if (bHasLedger)
	{
		// 对老赖木工库尼什：自身死穴暴露引发恐慌 (FB_03 妥协交出钥匙和金币)
		if (TargetRole == FName(TEXT("NPC_Kunesh")))
		{
			Parse5SlotString(TEXT("[T:LEVERAGE][M:N1][E:PANIC][F:FB_03][G:REASON_SELF_GUILT]"), Result);
			Result.TargetNodeID = N1.NodeID;
			return Result;
		}
		// 对其他守卫/平民：方向有价值但需进一步实锤
		Parse5SlotString(TEXT("[T:PARTIAL][M:N1][E:ALERT][F:FB_02][G:MISS_AUTH_SEAL]"), Result);
		Result.TargetNodeID = N1.NodeID;
		return Result;
	}

	// 默认保底：线索不足，停驻原位
	Parse5SlotString(TEXT("[T:PARTIAL][M:STAY][E:CALM][F:FB_04][G:MISS_IDENTITY_LINK]"), Result);
	Result.TargetNodeID = NAME_None;
	return Result;
}

FString UCWAgentMind::AssembleControlledFeedback(
	const FCWRouterOutput& AIOut,
	const FCWSemanticEntry& PrimaryPayload,
	const FCWQuestCandidateNode& TargetNode,
	UCWSpecialStatsComponent* NPCComp)
{
	// A 段：情绪姿态前缀
	FString A_Prefix;
	const FString RoleStr = NPCComp ? NPCComp->RoleName.ToString() : FString();

	if (RoleStr.Contains(TEXT("Civilian")) || RoleStr.Contains(TEXT("木工")) || RoleStr.Contains(TEXT("工匠")))
	{
		switch (AIOut.Emotion)
		{
		case ECWEmotion::Rage:
			A_Prefix = TEXT("（猛地抄起身旁的重型工具，暴跳如雷）");
			break;
		case ECWEmotion::Alert:
			A_Prefix = TEXT("（砰地将木工工具顿在案前，粗声粗气）");
			break;
		case ECWEmotion::Suspicious:
			A_Prefix = TEXT("（警惕地按住口袋，眼神心虚地飘忽不定）");
			break;
		case ECWEmotion::Panic:
			A_Prefix = TEXT("（双腿发软一屁股坐在杂物堆上，连声告饶）");
			break;
		default:
			A_Prefix = TEXT("（拍了拍身上的碎屑，漫不经心地打量着你）");
			break;
		}
	}
	else if (RoleStr.Contains(TEXT("Official")) || RoleStr.Contains(TEXT("治安官")))
	{
		switch (AIOut.Emotion)
		{
		case ECWEmotion::Rage:
			A_Prefix = TEXT("（猛地一拍公案，脸色铁青地冷喝）");
			break;
		case ECWEmotion::Alert:
			A_Prefix = TEXT("（端坐在公案后，神色威严地注视着你）");
			break;
		case ECWEmotion::Suspicious:
			A_Prefix = TEXT("（慢条斯理地摘下单片眼镜擦拭，眼神锐利）");
			break;
		case ECWEmotion::Panic:
			A_Prefix = TEXT("（仓惶遮掩桌上的秘密卷宗，额角冷汗直冒）");
			break;
		default:
			A_Prefix = TEXT("（双手十指交叉置于案前，神态从容沉稳）");
			break;
		}
	}
	else
	{
		switch (AIOut.Emotion)
		{
		case ECWEmotion::Rage:
			A_Prefix = TEXT("（利刃出鞘半寸，寒光逼人，厉声呵斥）");
			break;
		case ECWEmotion::Alert:
			A_Prefix = TEXT("（手按在佩剑柄上，目光警惕地扫视四周）");
			break;
		case ECWEmotion::Suspicious:
			A_Prefix = TEXT("（双眼微眯，反复审视着眼前的物证）");
			break;
		case ECWEmotion::Panic:
			A_Prefix = TEXT("（倒吸一口凉气，仓皇按住头盔连连后退）");
			break;
		default:
			A_Prefix = TEXT("（神情平静地打量了你一眼）");
			break;
		}
	}

	// B 段：核心事实台词（P1-5 双轨拼装：区分出示实体道具与陈述抽象事实）
	FString B_Core;
	const FString ItemName = PrimaryPayload.DisplayName.ToString();
	const bool bIsFact = (PrimaryPayload.PayloadType == ECWPayloadType::WorldFact) ||
	                     (PrimaryPayload.PayloadForm == ECWPayloadForm::EventFact);

	const FString SubjectPrefix = bIsFact ?
		FString::Printf(TEXT("你提到的【%s】"), *ItemName) :
		FString::Printf(TEXT("你出示的这件【%s】"), *ItemName);

	if (AIOut.Feedback == ECWFeedback::FB_01)
	{
		B_Core = FString::Printf(TEXT("%s是无可辩驳的铁证！一切都说得通了。"), *SubjectPrefix);
	}
	else if (AIOut.Feedback == ECWFeedback::FB_02)
	{
		if (AIOut.GapReason == ECWGapReason::ReasonRankFear)
		{
			B_Core = FString::Printf(TEXT("这本【%s】……上头神仙打架，我一个小卒子可不想惹祸上身！快收起来，我放你过去。"), *ItemName);
		}
		else if (AIOut.GapReason == ECWGapReason::MissAuthSeal)
		{
			B_Core = FString::Printf(TEXT("你带来的【%s】确实可疑，但缺少签名原件印章，光凭两份零散线索不能直接定罪。"), *ItemName);
		}
		else
		{
			B_Core = FString::Printf(TEXT("【%s】有些份量，但仅凭这些还不够。"), *ItemName);
		}
	}
	else if (AIOut.Feedback == ECWFeedback::FB_04)
	{
		if (AIOut.GapReason == ECWGapReason::MissLethalState)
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
	else if (AIOut.Feedback == ECWFeedback::FB_WRONG_NPC)
	{
		B_Core = TEXT("这东西不归我管，你找错人了。");
	}
	else
	{
		B_Core = TEXT("我听不明白你在说什么。");
	}

	// C 段：性格口吻短语（具有会话级抑制机制，单次对话不重复复读）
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

bool UCWAgentMind::Parse7SlotString(const FString& InStr, FCWSevenSlotOutput& OutResult)
{
	OutResult.Raw7SlotString = InStr;

	const int32 TStart = InStr.Find(TEXT("[T:"));
	const int32 MStart = InStr.Find(TEXT("[M:"));
	const int32 EStart = InStr.Find(TEXT("[E:"));
	const int32 FStart = InStr.Find(TEXT("[F:"));
	int32 RStart = InStr.Find(TEXT("[R:"));
	FString RPrefix = TEXT("[R:");
	if (RStart == INDEX_NONE)
	{
		RStart = InStr.Find(TEXT("[G:"));
		RPrefix = TEXT("[G:");
	}
	const int32 AStart = InStr.Find(TEXT("[A:"));
	const int32 XStart = InStr.Find(TEXT("[X:"));

	if (TStart == INDEX_NONE || MStart == INDEX_NONE || EStart == INDEX_NONE ||
		FStart == INDEX_NONE || RStart == INDEX_NONE || AStart == INDEX_NONE || XStart == INDEX_NONE)
	{
		return false;
	}

	auto ExtractValue = [&InStr](int32 Pos, const FString& Prefix) -> FString
	{
		const int32 ValStart = Pos + Prefix.Len();
		const int32 EndBracket = InStr.Find(TEXT("]"), ESearchCase::IgnoreCase, ESearchDir::FromStart, ValStart);
		if (EndBracket != INDEX_NONE)
		{
			return InStr.Mid(ValStart, EndBracket - ValStart).TrimStartAndEnd();
		}
		return FString();
	};

	const FString TVal = ExtractValue(TStart, TEXT("[T:")).ToUpper();
	const FString MVal = ExtractValue(MStart, TEXT("[M:"));
	const FString EVal = ExtractValue(EStart, TEXT("[E:")).ToUpper();
	const FString FVal = ExtractValue(FStart, TEXT("[F:")).ToUpper();
	const FString RVal = ExtractValue(RStart, RPrefix).ToUpper();
	const FString AVal = ExtractValue(AStart, TEXT("[A:"));
	const FString XVal = ExtractValue(XStart, TEXT("[X:"));

	// 1. [T] Tier
	if (TVal == TEXT("DECISIVE")) OutResult.Tier = ECWTier::Decisive;
	else if (TVal == TEXT("LEVERAGE")) OutResult.Tier = ECWTier::Leverage;
	else if (TVal == TEXT("PARTIAL")) OutResult.Tier = ECWTier::Partial;
	else if (TVal == TEXT("CONTRADICTORY")) OutResult.Tier = ECWTier::Contradictory;
	else if (TVal == TEXT("INVALID_AUTH")) OutResult.Tier = ECWTier::InvalidAuth;
	else OutResult.Tier = ECWTier::Reject;

	// 2. [M] TopicOrNode
	OutResult.TopicOrNode = MVal.IsEmpty() ? FName(TEXT("Node_None")) : FName(*MVal);

	// 3. [E] Emotion
	if (EVal == TEXT("CALM")) OutResult.Emotion = ECWEmotion::Calm;
	else if (EVal == TEXT("COOPERATIVE")) OutResult.Emotion = ECWEmotion::Cooperative;
	else if (EVal == TEXT("DEFENSIVE")) OutResult.Emotion = ECWEmotion::Defensive;
	else if (EVal == TEXT("ALERT")) OutResult.Emotion = ECWEmotion::Alert;
	else if (EVal == TEXT("SUSPICIOUS")) OutResult.Emotion = ECWEmotion::Suspicious;
	else if (EVal == TEXT("FEARFUL")) OutResult.Emotion = ECWEmotion::Fearful;
	else if (EVal == TEXT("PANIC")) OutResult.Emotion = ECWEmotion::Panic;
	else if (EVal == TEXT("GREED")) OutResult.Emotion = ECWEmotion::Greed;
	else if (EVal == TEXT("HOSTILE")) OutResult.Emotion = ECWEmotion::Hostile;
	else if (EVal == TEXT("RAGE")) OutResult.Emotion = ECWEmotion::Rage;
	else OutResult.Emotion = ECWEmotion::Calm;

	// 4. [F] FeedbackStance
	if (FVal == TEXT("F_GRANT_ACCESS")) OutResult.Feedback = ECWFeedbackStance::F_GrantAccess;
	else if (FVal == TEXT("F_ASK_GAP")) OutResult.Feedback = ECWFeedbackStance::F_AskGap;
	else if (FVal == TEXT("F_BLACKMAIL_YIELD")) OutResult.Feedback = ECWFeedbackStance::F_BlackmailYield;
	else if (FVal == TEXT("F_EXPOSE_LIE")) OutResult.Feedback = ECWFeedbackStance::F_ExposeLie;
	else if (FVal == TEXT("F_DENY_RULE")) OutResult.Feedback = ECWFeedbackStance::F_DenyRule;
	else if (FVal == TEXT("F_REDIRECT_ALT")) OutResult.Feedback = ECWFeedbackStance::F_RedirectAlt;
	else OutResult.Feedback = ECWFeedbackStance::F_WrongNPC;

	// 5. [R] RationaleCode (含 M1 [G] 兼容)
	if (RVal == TEXT("R_NONE") || RVal == TEXT("NONE")) OutResult.Rationale = ECWRationaleCode::R_None;
	else if (RVal == TEXT("R_MISSING_EVIDENCE_OR_ITEM")) OutResult.Rationale = ECWRationaleCode::R_MissingEvidenceOrItem;
	else if (RVal == TEXT("R_UNMET_PREREQUISITE")) OutResult.Rationale = ECWRationaleCode::R_UnmetPrerequisite;
	else if (RVal == TEXT("R_LOW_DISPOSITION")) OutResult.Rationale = ECWRationaleCode::R_LowDisposition;
	else if (RVal == TEXT("R_CONTRADICTS_BELIEF")) OutResult.Rationale = ECWRationaleCode::R_ContradictsBelief;
	else if (RVal == TEXT("R_INSUFFICIENT_RESOURCES")) OutResult.Rationale = ECWRationaleCode::R_InsufficientResources;
	else if (RVal == TEXT("R_UNAUTHORIZED_ACTION")) OutResult.Rationale = ECWRationaleCode::R_UnauthorizedAction;
	else if (RVal == TEXT("G_MISS_IDENTITY_LINK") || RVal == TEXT("MISS_IDENTITY_LINK")) OutResult.Rationale = ECWRationaleCode::G_MissIdentityLink;
	else if (RVal == TEXT("G_MISS_LETHAL_STATE") || RVal == TEXT("MISS_LETHAL_STATE")) OutResult.Rationale = ECWRationaleCode::G_MissLethalState;
	else if (RVal == TEXT("G_MISS_AUTH_SEAL") || RVal == TEXT("MISS_AUTH_SEAL")) OutResult.Rationale = ECWRationaleCode::G_MissAuthSeal;
	else if (RVal == TEXT("G_REASON_RANK_FEAR") || RVal == TEXT("REASON_RANK_FEAR")) OutResult.Rationale = ECWRationaleCode::G_ReasonRankFear;
	else if (RVal == TEXT("G_REASON_SELF_GUILT") || RVal == TEXT("REASON_SELF_GUILT")) OutResult.Rationale = ECWRationaleCode::G_ReasonSelfGuilt;
	else if (RVal == TEXT("G_REASON_NO_JURISDICTION") || RVal == TEXT("REASON_NO_JURISDICTION")) OutResult.Rationale = ECWRationaleCode::G_ReasonNoJurisdiction;
	else OutResult.Rationale = ECWRationaleCode::R_None;

	// 6. [A] WorldVerb
	if (AVal.Equals(TEXT("Verb.GrantAccess"), ESearchCase::IgnoreCase)) OutResult.Verb = ECWWorldVerb::GrantAccess;
	else if (AVal.Equals(TEXT("Verb.TransferItem"), ESearchCase::IgnoreCase)) OutResult.Verb = ECWWorldVerb::TransferItem;
	else if (AVal.Equals(TEXT("Verb.InspectTarget"), ESearchCase::IgnoreCase)) OutResult.Verb = ECWWorldVerb::InspectTarget;
	else if (AVal.Equals(TEXT("Verb.DispatchMove"), ESearchCase::IgnoreCase)) OutResult.Verb = ECWWorldVerb::DispatchMove;
	else if (AVal.Equals(TEXT("Verb.ModifyRelation"), ESearchCase::IgnoreCase)) OutResult.Verb = ECWWorldVerb::ModifyRelation;
	else if (AVal.Equals(TEXT("Verb.EngageHostile"), ESearchCase::IgnoreCase)) OutResult.Verb = ECWWorldVerb::EngageHostile;
	else if (AVal.Equals(TEXT("Verb.PerformService"), ESearchCase::IgnoreCase)) OutResult.Verb = ECWWorldVerb::PerformService;
	else if (AVal.Equals(TEXT("Verb.UpdateBelief"), ESearchCase::IgnoreCase)) OutResult.Verb = ECWWorldVerb::UpdateBelief;
	else OutResult.Verb = ECWWorldVerb::None;

	// 7. [X] TargetID
	OutResult.TargetID = XVal.IsEmpty() ? FName(TEXT("None")) : FName(*XVal);

	// 8. 可选 [D:...] 实时情景化角色对白（兼容尾行省略右括号情况）
	OutResult.SuggestedDialogue.Empty();
	const int32 DStart = InStr.Find(TEXT("[D:"));
	if (DStart != INDEX_NONE)
	{
		FString DVal = ExtractValue(DStart, TEXT("[D:"));
		if (DVal.IsEmpty())
		{
			DVal = InStr.Mid(DStart + 3);
		}
		DVal.TrimStartAndEndInline();
		if (DVal.EndsWith(TEXT("]")))
		{
			DVal.LeftChopInline(1);
		}
		DVal.TrimStartAndEndInline();
		// 清洗意外夹带的系统标签碎片
		if (!DVal.IsEmpty() && !DVal.Contains(TEXT("[T:")) && !DVal.Contains(TEXT("[A:")))
		{
			OutResult.SuggestedDialogue = DVal;
		}
	}
	return true;
}
