// Copyright CausalWorld Project. All Rights Reserved.

/**
 * @file CWActionValidatorCognitive.cpp
 * @brief 管线 B（UCWNPCStrategyService）认知提案解析、台词清洗与值级认识论锚定门禁
 *
 * 职责边界：
 * - L1（ParseCognitiveProposalJson）：容错解析模型 JSON 提案至强类型结构；
 * - L2（ValidateCognitiveProposal）：校验职能/目标存活硬约束，以及严格零上帝视角的认识论锚定
 *   （强制校验 AnchorMemoryID 与 BeliefUpdate.Value 中所有实体/事实前缀 Token 必须命中当前 NPC 认知快照，
 *    否则以 REJECT_EPISTEMIC_UNANCHORED 拦截）；
 * - L3（SanitizeCognitiveLine）：硬截断超长台词并过滤内部标识符/出戏元游戏词汇。
 */

#include "Interaction/CWActionValidator.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWContentRegistrySubsystem.h"
#include "AI/CWHTNTypes.h"
#include "AI/CWNPCCognitiveComponent.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"

namespace CWActionValidatorDetail
{
	static void ExtractPrefixedEntityOrFactTokens(const FString& Text, TArray<FString>& OutTokens)
	{
		static const TCHAR* Prefixes[] = {
			TEXT("NPC_"), TEXT("Item_"), TEXT("Prop_"), TEXT("Zone_"), TEXT("Gate_"),
			TEXT("Chest_"), TEXT("Desk_"), TEXT("Mem_"), TEXT("Faction."), TEXT("Truth."),
			TEXT("Fact."), TEXT("Belief.")
		};
		for (int32 i = 0; i < Text.Len(); ++i)
		{
			for (const TCHAR* Prefix : Prefixes)
			{
				const int32 PrefixLen = FCString::Strlen(Prefix);
				if (i + PrefixLen <= Text.Len() && FCString::Strnicmp(*Text + i, Prefix, PrefixLen) == 0)
				{
					int32 End = i + PrefixLen;
					while (End < Text.Len())
					{
						const TCHAR Ch = Text[End];
						const bool bIdChar = FChar::IsAlnum(Ch) || Ch == TEXT('_') || Ch == TEXT('.');
						if (!bIdChar)
						{
							break;
						}
						++End;
					}
					FString Tok = Text.Mid(i, End - i);
					while (Tok.EndsWith(TEXT(".")))
					{
						Tok.LeftChopInline(1);
					}
					if (!Tok.IsEmpty())
					{
						OutTokens.AddUnique(Tok);
					}
					i = FMath::Max(i, End - 1);
					break;
				}
			}
		}
	}

	static void AddGroundedEntryToTokenSet(const FString& Entry, TSet<FString>& OutTokenSet)
	{
		if (Entry.IsEmpty())
		{
			return;
		}
		OutTokenSet.Add(Entry.ToLower());
		TArray<FString> Extracted;
		ExtractPrefixedEntityOrFactTokens(Entry, Extracted);
		for (const FString& Tok : Extracted)
		{
			OutTokenSet.Add(Tok.ToLower());
		}
	}
}

bool UCWActionValidator::ParseCognitiveProposalJson(const FString& RawJson, FCWCognitiveProposal& OutProposal, FString& OutError)
{
	FString Cleaned = RawJson.TrimStartAndEnd();
	if (Cleaned.StartsWith(TEXT("```")))
	{
		int32 FirstNewline = INDEX_NONE;
		if (Cleaned.FindChar(TEXT('\n'), FirstNewline))
		{
			Cleaned = Cleaned.Mid(FirstNewline + 1);
		}
		if (Cleaned.EndsWith(TEXT("```")))
		{
			Cleaned.LeftChopInline(3);
		}
		Cleaned = Cleaned.TrimStartAndEnd();
	}

	const int32 BraceStart = Cleaned.Find(TEXT("{"));
	const int32 BraceEnd = Cleaned.Find(TEXT("}"), ESearchCase::IgnoreCase, ESearchDir::FromEnd);
	if (BraceStart != INDEX_NONE && BraceEnd != INDEX_NONE && BraceEnd > BraceStart)
	{
		Cleaned = Cleaned.Mid(BraceStart, BraceEnd - BraceStart + 1);
	}

	TSharedPtr<FJsonObject> RootObj;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Cleaned);
	if (!FJsonSerializer::Deserialize(Reader, RootObj) || !RootObj.IsValid())
	{
		OutError = TEXT("JSON 反序列化失败");
		return false;
	}

	FString GoalStr;
	if (!RootObj->TryGetStringField(TEXT("goal"), GoalStr) || !UCWNPCCognitiveComponent::ParseGoalFromString(GoalStr, OutProposal.Goal))
	{
		OutError = FString::Printf(TEXT("非法或缺失 goal 字段: %s"), *GoalStr);
		return false;
	}

	FString TargetStr;
	if (!RootObj->TryGetStringField(TEXT("target_id"), TargetStr))
	{
		TargetStr = TEXT("None");
	}
	OutProposal.TargetID = TargetStr.IsEmpty() ? FName(TEXT("None")) : FName(*TargetStr);

	FString EvidenceStr;
	if (RootObj->TryGetStringField(TEXT("evidence_tag"), EvidenceStr) && !EvidenceStr.IsEmpty())
	{
		OutProposal.EvidenceTag = FName(*EvidenceStr);
	}
	else
	{
		OutProposal.EvidenceTag = FName(TEXT("None"));
	}

	OutProposal.BeliefUpdates.Reset();
	const TArray<TSharedPtr<FJsonValue>>* BeliefArr = nullptr;
	if (RootObj->TryGetArrayField(TEXT("belief_updates"), BeliefArr) && BeliefArr)
	{
		for (const TSharedPtr<FJsonValue>& Val : *BeliefArr)
		{
			const TSharedPtr<FJsonObject>* ObjPtr = nullptr;
			if (Val.IsValid() && Val->TryGetObject(ObjPtr) && ObjPtr && (*ObjPtr).IsValid())
			{
				FCWBeliefUpdateProposal BU;
				FString KeyStr;
				if ((*ObjPtr)->TryGetStringField(TEXT("key"), KeyStr) && !KeyStr.IsEmpty())
				{
					BU.Key = FName(*KeyStr);
					(*ObjPtr)->TryGetStringField(TEXT("value"), BU.Value);
					if (!(*ObjPtr)->TryGetStringField(TEXT("anchor_memory_id"), BU.AnchorMemoryID))
					{
						(*ObjPtr)->TryGetStringField(TEXT("AnchorMemoryID"), BU.AnchorMemoryID);
					}
					double Conf = 0.8;
					if ((*ObjPtr)->TryGetNumberField(TEXT("confidence"), Conf))
					{
						BU.Confidence = FMath::Clamp(static_cast<float>(Conf), 0.0f, 1.0f);
					}
					OutProposal.BeliefUpdates.Add(BU);
				}
			}
		}
	}

	OutProposal.RelationDeltas.Reset();
	const TArray<TSharedPtr<FJsonValue>>* RelArr = nullptr;
	if (RootObj->TryGetArrayField(TEXT("relation_deltas"), RelArr) && RelArr)
	{
		for (const TSharedPtr<FJsonValue>& Val : *RelArr)
		{
			const TSharedPtr<FJsonObject>* ObjPtr = nullptr;
			if (Val.IsValid() && Val->TryGetObject(ObjPtr) && ObjPtr && (*ObjPtr).IsValid())
			{
				FCWRelationDeltaProposal RD;
				FString RelTarget;
				if ((*ObjPtr)->TryGetStringField(TEXT("target_id"), RelTarget) && !RelTarget.IsEmpty())
				{
					RD.TargetID = FName(*RelTarget);
					double DeltaNum = 0.0;
					(*ObjPtr)->TryGetNumberField(TEXT("delta"), DeltaNum);
					RD.Delta = FMath::Clamp(FMath::RoundToInt(DeltaNum), -40, 40);
					OutProposal.RelationDeltas.Add(RD);
				}
			}
		}
	}

	RootObj->TryGetStringField(TEXT("bark_line"), OutProposal.BarkLine);
	RootObj->TryGetStringField(TEXT("greeting_brief"), OutProposal.GreetingBrief);

	OutProposal.RumorStrategy = ECWRumorStrategy::None;
	FString RumorPolicyStr;
	if (RootObj->TryGetStringField(TEXT("rumor_policy"), RumorPolicyStr) && !RumorPolicyStr.IsEmpty() && !RumorPolicyStr.Equals(TEXT("None"), ESearchCase::IgnoreCase))
	{
		if (RumorPolicyStr.Equals(TEXT("Truthful"), ESearchCase::IgnoreCase))      { OutProposal.RumorStrategy = ECWRumorStrategy::Truthful; }
		else if (RumorPolicyStr.Equals(TEXT("Withhold"), ESearchCase::IgnoreCase)) { OutProposal.RumorStrategy = ECWRumorStrategy::Withhold; }
		else if (RumorPolicyStr.Equals(TEXT("Distort"), ESearchCase::IgnoreCase))  { OutProposal.RumorStrategy = ECWRumorStrategy::Distort; }
		else
		{
			OutError = FString::Printf(TEXT("非法 rumor_policy 取值: %s"), *RumorPolicyStr);
			return false;
		}
	}

	OutProposal.MotiveBoosts.Reset();
	const TSharedPtr<FJsonObject>* BoostObj = nullptr;
	if (RootObj->TryGetObjectField(TEXT("motive_boosts"), BoostObj) && BoostObj && (*BoostObj).IsValid())
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*BoostObj)->Values)
		{
			double ValNum = 0.0;
			if (!Pair.Key.IsEmpty() && Pair.Value.IsValid() && Pair.Value->TryGetNumber(ValNum))
			{
				OutProposal.MotiveBoosts.Add(FName(*Pair.Key), FMath::Clamp(FMath::RoundToInt(ValNum), -50, 50));
			}
		}
	}

	RootObj->TryGetStringField(TEXT("deal_terms"), OutProposal.DealProposalTerms);
	return true;
}

bool UCWActionValidator::SanitizeCognitiveLine(const FString& RawLine, int32 MaxChars, FString& OutCleanLine)
{
	OutCleanLine.Empty();
	FString Work = RawLine.TrimStartAndEnd();
	if (Work.IsEmpty())
	{
		return false;
	}

	// 严禁内部标识符、协议符号与元游戏出戏词
	static const TCHAR* ForbiddenTokens[] = {
		TEXT("NPC_"), TEXT("Item_"), TEXT("Belief."), TEXT("Truth."), TEXT("Fact_"),
		TEXT("[T:"), TEXT("[M:"), TEXT("面板"), TEXT("筹码"), TEXT("系统"),
		TEXT("任务"), TEXT("分支"), TEXT("选项"), TEXT("槽位")
	};
	for (const TCHAR* Token : ForbiddenTokens)
	{
		if (Work.Contains(Token, ESearchCase::IgnoreCase))
		{
			return false;
		}
	}

	if (MaxChars > 0 && Work.Len() > MaxChars)
	{
		Work = Work.Left(MaxChars);
	}
	OutCleanLine = Work;
	return !OutCleanLine.IsEmpty();
}

FCWCognitiveVerdict UCWActionValidator::ValidateCognitiveProposal(
	const UCWWorldState* State,
	const FCWCognitiveSnapshot& Snapshot,
	const FString& RawJsonOrEmpty,
	const FCWCognitiveProposal* PreParsedProposal)
{
	FCWCognitiveVerdict Verdict;
	Verdict.bApproved = false;

	if (!State)
	{
		Verdict.RejectReason = ECWCognitiveRejectReason::HardGateTargetInvalid;
		Verdict.RejectDetail = TEXT("WorldState 为空");
		return Verdict;
	}

	FCWCognitiveProposal Proposal;
	if (PreParsedProposal)
	{
		Proposal = *PreParsedProposal;
	}
	else
	{
		FString ParseErr;
		if (!ParseCognitiveProposalJson(RawJsonOrEmpty, Proposal, ParseErr))
		{
			Verdict.RejectReason = ECWCognitiveRejectReason::SchemaInvalid;
			Verdict.RejectDetail = ParseErr;
			return Verdict;
		}
	}

	// L1a: 白名单校验 - Goal 与 TargetID
	if (Snapshot.AllowedGoals.Num() > 0 && !Snapshot.AllowedGoals.Contains(Proposal.Goal))
	{
		Verdict.RejectReason = ECWCognitiveRejectReason::WhitelistViolation;
		Verdict.RejectDetail = FString::Printf(TEXT("Goal %s 不在当前允许列表内"), *UCWNPCCognitiveComponent::GoalToString(Proposal.Goal));
		Verdict.Proposal = Proposal;
		return Verdict;
	}

	if (Proposal.Goal != ECWCognitiveGoal::MaintainRoutine)
	{
		if (Proposal.TargetID.IsNone() || Proposal.TargetID == FName(TEXT("None")) ||
			(Snapshot.AllowedTargets.Num() > 0 && !Snapshot.AllowedTargets.Contains(Proposal.TargetID)))
		{
			Verdict.RejectReason = ECWCognitiveRejectReason::WhitelistViolation;
			Verdict.RejectDetail = FString::Printf(TEXT("TargetID %s 不在在场合法目标白名单内"), *Proposal.TargetID.ToString());
			Verdict.Proposal = Proposal;
			return Verdict;
		}
	}

	// L1b: 钳位 RelationDeltas 至 [-40, +40] 并校验 BeliefUpdates 命名空间
	for (FCWRelationDeltaProposal& RD : Proposal.RelationDeltas)
	{
		RD.Delta = FMath::Clamp(RD.Delta, -40, 40);
	}
	for (const FCWBeliefUpdateProposal& BU : Proposal.BeliefUpdates)
	{
		const FString KeyStr = BU.Key.ToString();
		if (!KeyStr.StartsWith(TEXT("Belief.")) && !KeyStr.StartsWith(TEXT("Suspect.")))
		{
			Verdict.RejectReason = ECWCognitiveRejectReason::WhitelistViolation;
			Verdict.RejectDetail = FString::Printf(TEXT("非法认知键命名空间: %s"), *KeyStr);
			Verdict.Proposal = Proposal;
			return Verdict;
		}
	}

	// L2 硬门禁: 职能权限、敌对阈值与目标存活校验
	const bool bHasLawCap = Snapshot.Capabilities.Contains(TEXT("EnforceLaw")) || Snapshot.Capabilities.Contains(TEXT("CanLock"));
	const bool bIsTopAuthority = Snapshot.Capabilities.Contains(TEXT("Authority"));

	if (Proposal.Goal == ECWCognitiveGoal::LockOrGuardZone && !bHasLawCap)
	{
		Verdict.RejectReason = ECWCognitiveRejectReason::HardGateUnauthorized;
		Verdict.RejectDetail = FString::Printf(TEXT("%s 缺乏 LockOrGuardZone 所需职能权限"), *Snapshot.NPCID.ToString());
		Verdict.Proposal = Proposal;
		return Verdict;
	}

	if (Proposal.Goal == ECWCognitiveGoal::ReportToAuthority)
	{
		if (bIsTopAuthority || Proposal.TargetID == Snapshot.NPCID)
		{
			Verdict.RejectReason = ECWCognitiveRejectReason::HardGateUnauthorized;
			Verdict.RejectDetail = TEXT("最高权威或目标为自身时禁止 ReportToAuthority");
			Verdict.Proposal = Proposal;
			return Verdict;
		}
	}

	if (Proposal.Goal == ECWCognitiveGoal::ConfrontNPC && Proposal.TargetID == Snapshot.NPCID)
	{
		Verdict.RejectReason = ECWCognitiveRejectReason::HardGateUnauthorized;
		Verdict.RejectDetail = TEXT("NPC 不可对自身执行 ConfrontNPC");
		Verdict.Proposal = Proposal;
		return Verdict;
	}

	if (Proposal.Goal != ECWCognitiveGoal::MaintainRoutine && State->IsEntityDead(Proposal.TargetID))
	{
		Verdict.RejectReason = ECWCognitiveRejectReason::HardGateTargetInvalid;
		Verdict.RejectDetail = FString::Printf(TEXT("目标 %s 已阵亡，拒绝执行 %s"),
			*Proposal.TargetID.ToString(), *UCWNPCCognitiveComponent::GoalToString(Proposal.Goal));
		Verdict.Proposal = Proposal;
		return Verdict;
	}

	if (Proposal.Goal == ECWCognitiveGoal::EngageHostile)
	{
		const int32 RelVal = State->GetRelation(Snapshot.NPCID, Proposal.TargetID, Snapshot.Relations.FindRef(Proposal.TargetID));
		bool bWitnessedHeavyCrime = false;
		for (const FCWBeliefEntry& Entry : Snapshot.LocalBeliefs)
		{
			const FString K = Entry.Key.ToString();
			if (Entry.Source == ECWBeliefSource::DirectWitness && (K.Contains(TEXT("Crime")) || K.Contains(TEXT("Assault")) || K.Contains(TEXT("Hostile"))))
			{
				bWitnessedHeavyCrime = true;
				break;
			}
		}
		if (RelVal > -50 && !bWitnessedHeavyCrime)
		{
			Verdict.RejectReason = ECWCognitiveRejectReason::HardGateUnauthorized;
			Verdict.RejectDetail = FString::Printf(TEXT("关系值 %d > -50 且无重罪直接目击，禁止 EngageHostile"), RelVal);
			Verdict.Proposal = Proposal;
			return Verdict;
		}
	}

	// L2 软门禁: 防上帝视角 (Zero Omniscience) + 值级认知锚定 (Value-Level Epistemic Anchoring)
	if (!Proposal.EvidenceTag.IsNone() && Proposal.EvidenceTag != FName(TEXT("None")))
	{
		bool bKnownLocally = false;
		for (const FCWBeliefEntry& Entry : Snapshot.LocalBeliefs)
		{
			if (Entry.Key == Proposal.EvidenceTag)
			{
				bKnownLocally = true;
				break;
			}
		}
		if (!bKnownLocally)
		{
			Verdict.RejectReason = ECWCognitiveRejectReason::EpistemicLeak;
			Verdict.RejectDetail = FString::Printf(TEXT("REJECT_EPISTEMIC_LEAK: 引用了未进入局部认知的证据 %s"), *Proposal.EvidenceTag.ToString());
			Verdict.Proposal = Proposal;
			return Verdict;
		}
	}

	// L2b 值级认知锚定校验: BeliefUpdates 不可通过“合法 Key + 幻觉 Value / 虚假 AnchorMemoryID”注入未见过的实体/真值
	if (Proposal.BeliefUpdates.Num() > 0)
	{
		TSet<FString> GroundedTokenSet;
		if (!Snapshot.NPCID.IsNone())
		{
			CWActionValidatorDetail::AddGroundedEntryToTokenSet(Snapshot.NPCID.ToString(), GroundedTokenSet);
		}
		for (const FCWBeliefEntry& Entry : Snapshot.LocalBeliefs)
		{
			CWActionValidatorDetail::AddGroundedEntryToTokenSet(Entry.Key.ToString(), GroundedTokenSet);
			CWActionValidatorDetail::AddGroundedEntryToTokenSet(Entry.Value, GroundedTokenSet);
		}
		for (const FString& Ev : Snapshot.RecentEvents)
		{
			CWActionValidatorDetail::AddGroundedEntryToTokenSet(Ev, GroundedTokenSet);
		}
		for (const FName& MemId : Snapshot.MemoryEntryIDs)
		{
			CWActionValidatorDetail::AddGroundedEntryToTokenSet(MemId.ToString(), GroundedTokenSet);
		}
		for (const TPair<FName, int32>& RelPair : Snapshot.Relations)
		{
			CWActionValidatorDetail::AddGroundedEntryToTokenSet(RelPair.Key.ToString(), GroundedTokenSet);
		}
		for (const FName& AllowedTgt : Snapshot.AllowedTargets)
		{
			CWActionValidatorDetail::AddGroundedEntryToTokenSet(AllowedTgt.ToString(), GroundedTokenSet);
		}
		for (const FName& ExposedKey : Snapshot.ExposedWorldTruthKeys)
		{
			CWActionValidatorDetail::AddGroundedEntryToTokenSet(ExposedKey.ToString(), GroundedTokenSet);
		}
		if (const UCWContentRegistrySubsystem* Registry = UCWContentRegistrySubsystem::Get())
		{
			for (const FName& ExposedKey : Registry->GetExposedWorldTruthKeys())
			{
				CWActionValidatorDetail::AddGroundedEntryToTokenSet(ExposedKey.ToString(), GroundedTokenSet);
			}
		}

		for (const FCWBeliefUpdateProposal& BU : Proposal.BeliefUpdates)
		{
			if (Snapshot.MemoryEntryIDs.Num() > 0 && BU.AnchorMemoryID.IsEmpty())
			{
				Verdict.RejectReason = ECWCognitiveRejectReason::EpistemicUnanchored;
				Verdict.RejectDetail = FString::Printf(TEXT("REJECT_EPISTEMIC_UNANCHORED: %s 缺少 AnchorMemoryID"), *BU.Key.ToString());
				Verdict.Proposal = Proposal;
				return Verdict;
			}
			if (!BU.AnchorMemoryID.IsEmpty() && !GroundedTokenSet.Contains(BU.AnchorMemoryID.ToLower()))
			{
				Verdict.RejectReason = ECWCognitiveRejectReason::EpistemicUnanchored;
				Verdict.RejectDetail = FString::Printf(TEXT("REJECT_EPISTEMIC_UNANCHORED: AnchorMemoryID '%s' 未出现在当前 NPC 认知快照中"), *BU.AnchorMemoryID);
				Verdict.Proposal = Proposal;
				return Verdict;
			}

			TArray<FString> ValueTokens;
			CWActionValidatorDetail::ExtractPrefixedEntityOrFactTokens(BU.Value, ValueTokens);
			for (const FString& Tok : ValueTokens)
			{
				if (!GroundedTokenSet.Contains(Tok.ToLower()))
				{
					Verdict.RejectReason = ECWCognitiveRejectReason::EpistemicUnanchored;
					Verdict.RejectDetail = FString::Printf(
						TEXT("REJECT_EPISTEMIC_UNANCHORED: BeliefUpdate[%s] Value 引用了未锚定标识符 '%s'"),
						*BU.Key.ToString(), *Tok);
					Verdict.Proposal = Proposal;
					return Verdict;
				}
			}
		}
	}

	// L2c Pipeline B 动机权重与动态交易条款 D4 可映射性校验
	for (TPair<FName, int32>& BoostPair : Proposal.MotiveBoosts)
	{
		const FString TaskStr = BoostPair.Key.ToString();
		const ECWHTNCompoundTask ParsedTask = FCWHTNPlanFrame::ParseCompoundTask(BoostPair.Key);
		const bool bIsValidTaskName =
			TaskStr.Equals(TEXT("MaintainRoutine"), ESearchCase::IgnoreCase) ||
			ParsedTask != ECWHTNCompoundTask::MaintainRoutine;
		if (BoostPair.Key.IsNone() || BoostPair.Key == FName(TEXT("None")) || !bIsValidTaskName)
		{
			Verdict.RejectReason = ECWCognitiveRejectReason::WhitelistViolation;
			Verdict.RejectDetail = FString::Printf(TEXT("motive_boosts 键 '%s' 无法映射到合法封闭 HTN 复合任务"), *TaskStr);
			Verdict.Proposal = Proposal;
			return Verdict;
		}
		BoostPair.Value = FMath::Clamp(BoostPair.Value, -50, 50);
	}

	// L3 台词安全与防出戏清洗 (单行不合规则置空交由规则库兜底，不阻塞计划执行)
	if (!Proposal.DealProposalTerms.IsEmpty())
	{
		FString CleanDeal;
		if (SanitizeCognitiveLine(Proposal.DealProposalTerms, 64, CleanDeal))
		{
			Proposal.DealProposalTerms = CleanDeal;
		}
		else
		{
			Proposal.DealProposalTerms.Empty();
			Verdict.bTextSanitizedFallback = true;
		}
	}
	FString CleanBark;
	if (!Proposal.BarkLine.IsEmpty())
	{
		if (SanitizeCognitiveLine(Proposal.BarkLine, 32, CleanBark))
		{
			Proposal.BarkLine = CleanBark;
		}
		else
		{
			Proposal.BarkLine.Empty();
			Verdict.bTextSanitizedFallback = true;
		}
	}

	FString CleanBrief;
	if (!Proposal.GreetingBrief.IsEmpty())
	{
		if (SanitizeCognitiveLine(Proposal.GreetingBrief, 50, CleanBrief))
		{
			Proposal.GreetingBrief = CleanBrief;
		}
		else
		{
			Proposal.GreetingBrief.Empty();
			Verdict.bTextSanitizedFallback = true;
		}
	}

	Verdict.bApproved = true;
	Verdict.RejectReason = ECWCognitiveRejectReason::Approved;
	Verdict.Proposal = MoveTemp(Proposal);
	return Verdict;
}
