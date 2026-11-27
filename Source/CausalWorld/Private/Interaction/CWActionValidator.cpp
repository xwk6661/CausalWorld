// Copyright CausalWorld Project. All Rights Reserved.

#include "Interaction/CWActionValidator.h"
#include "Simulation/CWWorldState.h"
#include "Interaction/CWActionRuleSetDataAsset.h"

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

	// 1. 硬门禁：NPC RuleSet 原语白名单与目标白名单拦截
	if (RuleSet)
	{
		if (!RuleSet->IsVerbAllowed(ProposedSlots.Verb))
		{
			return RejectWithGate(
				ECWTier::InvalidAuth,
				ECWEmotion::Fearful,
				ECWFeedbackStance::F_DenyRule,
				ECWRationaleCode::R_UnauthorizedAction,
				FString::Printf(TEXT("NPC %s 无权执行原语 %d"), *RuleSet->NPCID.ToString(), static_cast<int32>(ProposedSlots.Verb)));
		}

		if (ProposedSlots.Verb != ECWWorldVerb::None &&
			ProposedSlots.TargetID != FName(TEXT("None")) &&
			RuleSet->ValidTargets.Num() > 0 &&
			!RuleSet->ValidTargets.Contains(ProposedSlots.TargetID))
		{
			return RejectWithGate(
				ECWTier::InvalidAuth,
				ECWEmotion::Defensive,
				ECWFeedbackStance::F_DenyRule,
				ECWRationaleCode::R_UnauthorizedAction,
				FString::Printf(TEXT("目标 %s 不在 %s 的合法管辖白名单内"), *ProposedSlots.TargetID.ToString(), *RuleSet->NPCID.ToString()));
		}
	}

	// 2. 硬门禁：[A]/[X] 类型强制配对检验
	if (!IsVerbTargetPairingValid(ProposedSlots.Verb, ProposedSlots.TargetID))
	{
		return RejectWithGate(
			ECWTier::InvalidAuth,
			ECWEmotion::Defensive,
			ECWFeedbackStance::F_DenyRule,
			ECWRationaleCode::R_UnauthorizedAction,
			FString::Printf(TEXT("[A] 原语与 [X] 目标 %s 类型不匹配"), *ProposedSlots.TargetID.ToString()));
	}

	// 3. 硬门禁：物理筹码真实持有核对（禁止凭空交出背包没有或已销毁的道具）
	const FName PlayerInv(TEXT("Player_Inventory"));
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
	if (RuleSet && ProposedSlots.Verb != ECWWorldVerb::None)
	{
		const bool bPaidWithCipher = Context.SelectedChipIDs.Contains(FName(TEXT("Item_CipherBox")));
		if (const int32* CostPtr = RuleSet->ItemOrServiceCoinCost.Find(ProposedSlots.TargetID))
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
		else if (ProposedSlots.Verb == ECWWorldVerb::TransferItem)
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
