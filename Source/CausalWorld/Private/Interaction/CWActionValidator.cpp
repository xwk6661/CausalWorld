// Copyright CausalWorld Project. All Rights Reserved.

#include "Interaction/CWActionValidator.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWCausalOntologyLibrary.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "AI/CWNPCCognitiveComponent.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"
#include "Core/CWLog.h"

bool UCWActionValidator::ValidateMoveItem(
	const UCWWorldState* State,
	FName SourceContainerID,
	FName DestContainerID,
	FName ItemID,
	int32 Quantity,
	FString& OutReason)
{
	// 1. 世界状态单一真理源判空
	if (!State)
	{
		OutReason = TEXT("WorldState 为空");
		return false;
	}

	// 2. 数量合法性检验
	if (Quantity <= 0)
	{
		OutReason = TEXT("转移数量必须大于 0");
		return false;
	}

	// 3. 容器自转移死锁规避
	if (SourceContainerID == DestContainerID)
	{
		OutReason = TEXT("源容器与目标容器相同，无需转移");
		return false;
	}

	// 4. 源容器保有量充足性核对
	const int32 Available = State->GetItemCount(SourceContainerID, ItemID);
	if (Available < Quantity)
	{
		OutReason = FString::Printf(TEXT("源容器 %s 中物品存量不足 (需 %d, 当前仅有 %d)"),
			*SourceContainerID.ToString(), Quantity, Available);
		return false;
	}

	OutReason = TEXT("合法有效");
	return true;
}

bool UCWActionValidator::CheckTheft(
	const UCWWorldState* State,
	FName ActorID,
	FName SourceContainerID,
	FName ItemID,
	bool bWitnessPresent,
	FString& OutCrimeReason)
{
	if (!State)
	{
		return false;
	}

	// 若源容器归属于他人（非玩家自身且非公共地面）
	if (SourceContainerID != ActorID && SourceContainerID != FName(TEXT("Ground")))
	{
		// 现场存在目击者（在 135° 视锥或 3.5m 听觉圈内且无遮挡）
		if (bWitnessPresent)
		{
			OutCrimeReason = FString::Printf(TEXT("目击到角色 %s 从 %s 的所属容器中非法盗取了 %s"),
				*ActorID.ToString(), *SourceContainerID.ToString(), *ItemID.ToString());
			return true;
		}
	}

	return false;
}

namespace
{
	bool IsVerbTargetPairingValid(ECWWorldVerb Verb, FName TargetID)
	{
		const FString TargetStr = TargetID.ToString();
		switch (Verb)
		{
		case ECWWorldVerb::None:
		case ECWWorldVerb::UpdateBelief:
			return true;
		case ECWWorldVerb::GrantAccess:
			return TargetStr.StartsWith(TEXT("Gate_")) || TargetStr.StartsWith(TEXT("Zone_")) || TargetStr.StartsWith(TEXT("Actor_"));
		case ECWWorldVerb::TransferItem:
			return TargetStr.StartsWith(TEXT("Item_"));
		case ECWWorldVerb::InspectTarget:
		case ECWWorldVerb::EngageHostile:
		case ECWWorldVerb::ModifyRelation:
			return TargetStr.StartsWith(TEXT("NPC_")) || TargetStr.Equals(TEXT("Player"), ESearchCase::IgnoreCase);
		case ECWWorldVerb::DispatchMove:
			return TargetStr.StartsWith(TEXT("Zone_")) || TargetStr.StartsWith(TEXT("Gate_")) || TargetStr.StartsWith(TEXT("WP_"));
		case ECWWorldVerb::PerformService:
			return !TargetID.IsNone();
		default:
			return false;
		}
	}
}

FCWPostGateVerdict UCWActionValidator::ValidateSemanticAction(
	const UCWWorldState* State,
	const UCWActionRuleSetDataAsset* RuleSet,
	const FCWSemanticQueryContext& Context,
	const FCWSevenSlotOutput& ProposedSlots)
{
	FCWPostGateVerdict Verdict;
	Verdict.FinalSlots = ProposedSlots;
	Verdict.bAllowed = (ProposedSlots.Verb != ECWWorldVerb::None);

	auto RejectWithGate = [&Verdict](ECWTier Tier, ECWEmotion Emotion, ECWFeedbackStance Stance, ECWRationaleCode Rationale, const FString& Reason) -> FCWPostGateVerdict
	{
		Verdict.bAllowed = false;
		Verdict.bInterceptedByGate = true;
		Verdict.InterceptReason = Reason;
		Verdict.FinalSlots.Tier = Tier;
		Verdict.FinalSlots.Emotion = Emotion;
		Verdict.FinalSlots.Feedback = Stance;
		Verdict.FinalSlots.Rationale = Rationale;
		Verdict.FinalSlots.Verb = ECWWorldVerb::None;
		Verdict.FinalSlots.TargetID = FName(TEXT("None"));
		return Verdict;
	};

	if (!State)
	{
		return RejectWithGate(ECWTier::InvalidAuth, ECWEmotion::Defensive, ECWFeedbackStance::F_DenyRule, ECWRationaleCode::R_UnauthorizedAction, TEXT("WorldState 为空"));
	}

	const FName PlayerInv(TEXT("Player_Inventory"));

	// 0. 神经符号因果本体纠偏 (Neuro-Symbolic Affordance Guard)：
	//    当玩家意图与持有物证/NPC 职能完全匹配，却因缺手写配对被模型退回 F_AskGap / Verb.None 时，按通用本体法则自动落实
	if (Verdict.FinalSlots.Verb == ECWWorldVerb::None &&
		(Verdict.FinalSlots.Feedback == ECWFeedbackStance::F_AskGap || Verdict.FinalSlots.Rationale == ECWRationaleCode::R_MissingEvidenceOrItem))
	{
		const FString OptStr = Context.OptionalTargetID.ToString();
		const bool bOptIsOtherNPC = OptStr.StartsWith(TEXT("NPC_")) && Context.OptionalTargetID != Context.TargetNPCID;

		// 0a. 具有毒理化验职能 (AnalyzeSubstance) 的角色收到 RequestService + 任何己持有毒物/不明制剂 -> 立刻执行验毒
		if (UCWCausalOntologyLibrary::HasNPCCapability(Context.TargetNPCID, ECWNPCCapability::AnalyzeSubstance) &&
			Context.Intent == ECWSocialIntent::RequestService &&
			!bOptIsOtherNPC)
		{
			FName AnalyzeTarget = NAME_None;
			for (const FName& ChipID : Context.SelectedChipIDs)
			{
				if (State->HasItem(PlayerInv, ChipID, 1) &&
					(UCWCausalOntologyLibrary::HasCausalProperty(ChipID, ECWCausalProperty::Toxic) ||
					 UCWCausalOntologyLibrary::HasCausalProperty(ChipID, ECWCausalProperty::UnknownSubstance)))
				{
					AnalyzeTarget = ChipID;
					break;
				}
			}
			if (!AnalyzeTarget.IsNone())
			{
				Verdict.FinalSlots.Tier = ECWTier::Decisive;
				Verdict.FinalSlots.TopicOrNode = FName(TEXT("Q1_GatherClue"));
				Verdict.FinalSlots.Emotion = ECWEmotion::Calm;
				Verdict.FinalSlots.Feedback = ECWFeedbackStance::F_GrantAccess;
				Verdict.FinalSlots.Rationale = ECWRationaleCode::R_None;
				Verdict.FinalSlots.Verb = ECWWorldVerb::PerformService;
				Verdict.FinalSlots.TargetID = AnalyzeTarget;
				Verdict.bAllowed = true;
				UE_LOG(LogCW, Log, TEXT("[AI-SANITY] %s 泛化验毒服务纠偏 -> PerformService(%s)."),
					*Context.TargetNPCID.ToString(), *AnalyzeTarget.ToString());
			}
		}

		// 0b. 执法者 (EnforceLaw) 收到针对特定嫌疑人 NPC_* 的举报/指证 (ExposeOrAccuse)：
		//     即便玩家手中未带实证（如刚把毒药塞进对方口袋，期待官兵现场搜身），也派发 Two-Beat InspectTarget（或重证 EngageHostile）
		if (Verdict.FinalSlots.Verb == ECWWorldVerb::None &&
			UCWCausalOntologyLibrary::HasNPCCapability(Context.TargetNPCID, ECWNPCCapability::EnforceLaw) &&
			Context.Intent == ECWSocialIntent::ExposeOrAccuse &&
			bOptIsOtherNPC)
		{
			const int32 EvidenceWeight = UCWCausalOntologyLibrary::EvaluateCausalEvidenceWeight(
				State, Context.SelectedChipIDs, Context.OptionalTargetID);
			const bool bStrongArrest = (EvidenceWeight >= 75 && Context.SelectedChipIDs.Num() >= 2 &&
				RuleSet && RuleSet->IsVerbAllowed(ECWWorldVerb::EngageHostile));

			Verdict.FinalSlots.Tier = (Context.SelectedChipIDs.Num() > 0) ? ECWTier::Decisive : ECWTier::Leverage;
			Verdict.FinalSlots.TopicOrNode = FName(TEXT("Q1_CaseVerdict"));
			Verdict.FinalSlots.Emotion = bStrongArrest ? ECWEmotion::Hostile : ECWEmotion::Suspicious;
			Verdict.FinalSlots.Feedback = ECWFeedbackStance::F_GrantAccess;
			Verdict.FinalSlots.Rationale = ECWRationaleCode::R_None;
			Verdict.FinalSlots.Verb = bStrongArrest ? ECWWorldVerb::EngageHostile : ECWWorldVerb::InspectTarget;
			Verdict.FinalSlots.TargetID = Context.OptionalTargetID;
			Verdict.bAllowed = true;
			UE_LOG(LogCW, Log, TEXT("[AI-SANITY] 执法者 %s 收到针对 %s 的指证（举证权=%d），泛化推进 Two-Beat %s."),
				*Context.TargetNPCID.ToString(), *Context.OptionalTargetID.ToString(), EvidenceWeight,
				bStrongArrest ? TEXT("EngageHostile") : TEXT("InspectTarget"));
		}

		if (Verdict.FinalSlots.Verb == ECWWorldVerb::None &&
			Context.TargetNPCID == FName(TEXT("NPC_ApothecaryNera")) &&
			(Context.Intent == ECWSocialIntent::IntimidateOrExtort || Context.Intent == ECWSocialIntent::RequestService) &&
			Context.OptionalTargetID == FName(TEXT("Item_FakePlagueNote")) &&
			Context.SelectedChipIDs.Contains(FName(TEXT("Item_ApothecaryNote"))) &&
			State->HasItem(PlayerInv, FName(TEXT("Item_ApothecaryNote")), 1) &&
			((Context.SelectedChipIDs.Contains(FName(TEXT("Item_SedativeVial"))) && State->HasItem(PlayerInv, FName(TEXT("Item_SedativeVial")), 1)) ||
			 (Context.SelectedChipIDs.Contains(FName(TEXT("Item_AconiteResidue"))) && State->HasItem(PlayerInv, FName(TEXT("Item_AconiteResidue")), 1))))
		{
			Verdict.FinalSlots.Tier = ECWTier::Decisive;
			Verdict.FinalSlots.TopicOrNode = FName(TEXT("Q1_CaseVerdict"));
			Verdict.FinalSlots.Emotion = ECWEmotion::Fearful;
			Verdict.FinalSlots.Feedback = ECWFeedbackStance::F_GrantAccess;
			Verdict.FinalSlots.Rationale = ECWRationaleCode::R_None;
			Verdict.FinalSlots.Verb = ECWWorldVerb::PerformService;
			Verdict.FinalSlots.TargetID = FName(TEXT("Item_FakePlagueNote"));
			Verdict.bAllowed = true;
			UE_LOG(LogCW, Log, TEXT("[AI-SANITY] Nera 胁迫伪造诊断书误判已纠偏为 PerformService(Item_FakePlagueNote)."));
		}
		else if (Verdict.FinalSlots.Verb == ECWWorldVerb::None &&
			Context.TargetNPCID == FName(TEXT("NPC_InquisitorVael")) &&
			Context.Intent == ECWSocialIntent::ExposeOrAccuse &&
			Context.OptionalTargetID == FName(TEXT("Zone_ApothecaryCellar")) &&
			Context.SelectedChipIDs.Contains(FName(TEXT("Item_CellarLedger"))) &&
			State->HasItem(PlayerInv, FName(TEXT("Item_CellarLedger")), 1))
		{
			Verdict.FinalSlots.Tier = ECWTier::Decisive;
			Verdict.FinalSlots.TopicOrNode = FName(TEXT("Q3_EscapeAbbey"));
			Verdict.FinalSlots.Emotion = ECWEmotion::Alert;
			Verdict.FinalSlots.Feedback = ECWFeedbackStance::F_GrantAccess;
			Verdict.FinalSlots.Rationale = ECWRationaleCode::R_None;
			Verdict.FinalSlots.Verb = ECWWorldVerb::DispatchMove;
			Verdict.FinalSlots.TargetID = FName(TEXT("Zone_ApothecaryCellar"));
			Verdict.bAllowed = true;
			UE_LOG(LogCW, Log, TEXT("[AI-SANITY] Vael+Item_CellarLedger+Zone_ApothecaryCellar 误判已纠偏为 DispatchMove."));
		}
	}

	// 1. 硬门禁：NPC RuleSet 原语白名单与目标白名单拦截
	if (RuleSet)
	{
		if (!RuleSet->IsVerbAllowed(Verdict.FinalSlots.Verb))
		{
			return RejectWithGate(
				ECWTier::InvalidAuth,
				ECWEmotion::Fearful,
				ECWFeedbackStance::F_DenyRule,
				ECWRationaleCode::R_UnauthorizedAction,
				FString::Printf(TEXT("NPC %s 无权执行原语 %d"), *RuleSet->NPCID.ToString(), static_cast<int32>(Verdict.FinalSlots.Verb)));
		}

		if (Verdict.FinalSlots.Verb != ECWWorldVerb::None &&
			Verdict.FinalSlots.TargetID != FName(TEXT("None")) &&
			RuleSet->ValidTargets.Num() > 0 &&
			!RuleSet->ValidTargets.Contains(Verdict.FinalSlots.TargetID))
		{
			return RejectWithGate(
				ECWTier::InvalidAuth,
				ECWEmotion::Defensive,
				ECWFeedbackStance::F_DenyRule,
				ECWRationaleCode::R_UnauthorizedAction,
				FString::Printf(TEXT("目标 %s 不在 %s 的合法管辖白名单内"), *Verdict.FinalSlots.TargetID.ToString(), *RuleSet->NPCID.ToString()));
		}
	}

	// 2. 硬门禁：[A]/[X] 类型强制配对检验
	if (!IsVerbTargetPairingValid(Verdict.FinalSlots.Verb, Verdict.FinalSlots.TargetID))
	{
		return RejectWithGate(
			ECWTier::InvalidAuth,
			ECWEmotion::Defensive,
			ECWFeedbackStance::F_DenyRule,
			ECWRationaleCode::R_UnauthorizedAction,
			FString::Printf(TEXT("[A] 原语与 [X] 目标 %s 类型不匹配"), *Verdict.FinalSlots.TargetID.ToString()));
	}

	// 3. 硬门禁：物理筹码真实持有核对（禁止凭空交出背包没有或已销毁的道具）
	for (const FName& ChipID : Context.SelectedChipIDs)
	{
		const FString ChipStr = ChipID.ToString();
		if (ChipStr.StartsWith(TEXT("Item_")))
		{
			const int32 OwnedCount = State->GetItemCount(PlayerInv, ChipID);
			if (OwnedCount <= 0)
			{
				return RejectWithGate(
					ECWTier::Reject,
					ECWEmotion::Suspicious,
					ECWFeedbackStance::F_DenyRule,
					ECWRationaleCode::R_MissingEvidenceOrItem,
					FString::Printf(TEXT("玩家并未真实持有物理筹码 %s"), *ChipStr));
			}
		}
	}

	// 4. 硬门禁：货币与交易成本检验
	if (RuleSet && Verdict.FinalSlots.Verb != ECWWorldVerb::None)
	{
		const bool bPaidWithCipher = Context.SelectedChipIDs.Contains(FName(TEXT("Item_CipherBox")));
		if (const int32* CostPtr = RuleSet->ItemOrServiceCoinCost.Find(Verdict.FinalSlots.TargetID))
		{
			if (*CostPtr > 0 && !bPaidWithCipher)
			{
				const int32 PlayerCoins = State->GetItemCount(PlayerInv, FName(TEXT("Item_PlayerCoins")));
				if (PlayerCoins < *CostPtr)
				{
					return RejectWithGate(
						ECWTier::Partial,
						ECWEmotion::Defensive,
						ECWFeedbackStance::F_AskGap,
						ECWRationaleCode::R_InsufficientResources,
						FString::Printf(TEXT("银币不足 (需要 %d, 持有 %d)"), *CostPtr, PlayerCoins));
				}
				Verdict.CoinCost = *CostPtr;
			}
		}
	}

	// 5. 软门禁：双层状态 NPCBeliefs 比对（TC-05 vs TC-06 伪造疫病诊断书判定）
	if (Context.TargetNPCID == FName(TEXT("NPC_InquisitorVael")) &&
		Context.SelectedChipIDs.Contains(FName(TEXT("Item_FakePlagueNote"))))
	{
		const bool bSuspectsPoison = State->IsNPCBeliefTrue(FName(TEXT("Belief.Vael.SuspectsPoison")));
		if (bSuspectsPoison)
		{
			Verdict.bAllowed = false;
			Verdict.bInterceptedByGate = true;
			Verdict.bConfiscateForgedItem = true;
			Verdict.BountyDelta = 15;
			Verdict.InterceptReason = TEXT("维尔已怀疑下毒（Belief.Vael.SuspectsPoison=true），当场拆穿伪造疫病诊断书");
			Verdict.FinalSlots.Tier = ECWTier::Contradictory;
			Verdict.FinalSlots.TopicOrNode = FName(TEXT("Q1_CaseVerdict"));
			Verdict.FinalSlots.Emotion = ECWEmotion::Hostile;
			Verdict.FinalSlots.Feedback = ECWFeedbackStance::F_ExposeLie;
			Verdict.FinalSlots.Rationale = ECWRationaleCode::R_ContradictsBelief;
			Verdict.FinalSlots.Verb = ECWWorldVerb::None;
			Verdict.FinalSlots.TargetID = FName(TEXT("Item_FakePlagueNote"));
			return Verdict;
		}
		else if (Verdict.FinalSlots.Verb == ECWWorldVerb::TransferItem)
		{
			Verdict.BeliefUpdates.Add(FName(TEXT("Belief.Vael.BelievesPlague")), TEXT("true"));
		}
	}

	// 6. 两拍执行门控判定 (InspectTarget / DispatchMove / EngageHostile 必须物理移动后再结算)
	Verdict.bRequiresTwoBeat = (
		Verdict.FinalSlots.Verb == ECWWorldVerb::InspectTarget ||
		Verdict.FinalSlots.Verb == ECWWorldVerb::DispatchMove ||
		Verdict.FinalSlots.Verb == ECWWorldVerb::EngageHostile);

	return Verdict;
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

	// L2 软门禁: 防上帝视角 (Zero Omniscience) —— 禁止引用不在当前 NPC 局部认知内的证据/真值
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

	// L3 台词安全与防出戏清洗 (单行不合规则置空交由规则库兜底，不阻塞计划执行)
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
