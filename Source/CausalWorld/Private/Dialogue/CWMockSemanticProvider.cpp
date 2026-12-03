// Copyright CausalWorld Project. All Rights Reserved.

#include "Dialogue/CWMockSemanticProvider.h"
#include "Dialogue/CWAgentMind.h"
#include "Simulation/CWCausalOntologyLibrary.h"

namespace
{
	bool HasChip(const FCWSemanticQueryContext& Ctx, const TCHAR* ChipName)
	{
		const FName Target(ChipName);
		return Ctx.SelectedChipIDs.Contains(Target);
	}

	bool HasAnyChipContaining(const FCWSemanticQueryContext& Ctx, const TCHAR* SubStr)
	{
		for (const FName& ID : Ctx.SelectedChipIDs)
		{
			if (ID.ToString().Contains(SubStr))
			{
				return true;
			}
		}
		return false;
	}


}

FGuid UCWMockSemanticProvider::RequestSemanticRouteAsync(const FCWSemanticQueryContext& Context, FOnSemanticRouteCompleted Callback)
{
	const FGuid ReqId = FGuid::NewGuid();
	if (CancelledRequestIds.Contains(ReqId))
	{
		return ReqId;
	}

	const FCWSevenSlotOutput Out = EvaluateDeterministic7Slot(Context);
	if (Callback.IsBound() && !CancelledRequestIds.Contains(ReqId))
	{
		Callback.Execute(ReqId, true, Out);
	}
	return ReqId;
}

FGuid UCWMockSemanticProvider::RequestPostGatePolishAsync(const FCWPostGatePolishContext& Context, FOnPostGatePolishCompleted Callback)
{
	const FGuid ReqId = FGuid::NewGuid();
	if (CancelledRequestIds.Contains(ReqId))
	{
		return ReqId;
	}

	if (Callback.IsBound() && !CancelledRequestIds.Contains(ReqId))
	{
		Callback.Execute(ReqId, true, Context.DraftDialogue);
	}
	return ReqId;
}

void UCWMockSemanticProvider::CancelRequest(const FGuid& RequestId)
{
	CancelledRequestIds.Add(RequestId);
}

void UCWMockSemanticProvider::CancelAllRequests()
{
	// Mock 同步立即返回，记录清空即可
	CancelledRequestIds.Empty();
}

FCWSevenSlotOutput UCWMockSemanticProvider::EvaluateDeterministic7Slot(const FCWSemanticQueryContext& Context)
{
	FCWSevenSlotOutput Out;
	auto Apply = [&Out](const FString& Raw) -> FCWSevenSlotOutput
	{
		UCWAgentMind::Parse7SlotString(Raw, Out);
		return Out;
	};

	const FName NPC = Context.TargetNPCID;
	const FName OptTarget = Context.OptionalTargetID;

	// =========================================================================
	// 1. 草药商/线人·涅拉 (NPC_ApothecaryNera)
	// =========================================================================
	if (NPC == FName(TEXT("NPC_ApothecaryNera")))
	{
		// TC-11 越权拦截：药商无执法逮捕权
		if (Context.Intent == ECWSocialIntent::ExposeOrAccuse &&
			(OptTarget == FName(TEXT("NPC_CaravanMasterDorn")) || OptTarget == FName(TEXT("NPC_AbbotCorvus")) || OptTarget == FName(TEXT("NPC_InquisitorVael"))))
		{
			return Apply(TEXT("[T:INVALID_AUTH][M:Node_None][E:FEARFUL][F:F_DENY_RULE][R:R_UNAUTHORIZED_ACTION][A:Verb.None][X:None]"));
		}

		// TC-01 & 通用毒物化验：请求检验任何带 Prop.Toxic/Prop.UnknownSubstance 属性的物证
		if (Context.Intent == ECWSocialIntent::RequestService)
		{
			for (const FName& ChipID : Context.SelectedChipIDs)
			{
				if (UCWCausalOntologyLibrary::HasCausalProperty(ChipID, ECWCausalProperty::Toxic) ||
					UCWCausalOntologyLibrary::HasCausalProperty(ChipID, ECWCausalProperty::UnknownSubstance))
				{
					return Apply(FString::Printf(
						TEXT("[T:DECISIVE][M:Q1_GatherClue][E:CALM][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.PerformService][X:%s]"),
						*ChipID.ToString()));
				}
			}
		}

		// TC-02: 胁迫签发伪造疫病诊断书
		if ((Context.Intent == ECWSocialIntent::IntimidateOrExtort || Context.Intent == ECWSocialIntent::RequestService) &&
			HasChip(Context, TEXT("Item_ApothecaryNote")) &&
			(HasChip(Context, TEXT("Item_SedativeVial")) || HasChip(Context, TEXT("Item_AconiteResidue"))))
		{
			return Apply(TEXT("[T:DECISIVE][M:Q1_CaseVerdict][E:FEARFUL][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.PerformService][X:Item_FakePlagueNote]"));
		}

		// TC-09 / TC-13: 购买开锁器
		if (Context.Intent == ECWSocialIntent::TradeOrOffer &&
			(OptTarget == FName(TEXT("Item_LockpickSet")) || HasChip(Context, TEXT("Item_PlayerCoins"))))
		{
			if (OptTarget == FName(TEXT("Gate_CellarVent")))
			{
				return Apply(TEXT("[T:DECISIVE][M:Q3_EscapeAbbey][E:COOPERATIVE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.GrantAccess][X:Gate_CellarVent]"));
			}
			return Apply(TEXT("[T:DECISIVE][M:Service_General][E:COOPERATIVE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.TransferItem][X:Item_LockpickSet]"));
		}

		// 询问通风通道或交出密匣换情报
		if (Context.Intent == ECWSocialIntent::RequestAccess || OptTarget == FName(TEXT("Gate_CellarVent")))
		{
			if (HasChip(Context, TEXT("Item_PlayerCoins")) || HasChip(Context, TEXT("Item_CipherBox")))
			{
				return Apply(TEXT("[T:DECISIVE][M:Q3_EscapeAbbey][E:COOPERATIVE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.GrantAccess][X:Gate_CellarVent]"));
			}
			return Apply(TEXT("[T:PARTIAL][M:Q3_EscapeAbbey][E:DEFENSIVE][F:F_ASK_GAP][R:R_INSUFFICIENT_RESOURCES][A:Verb.None][X:Gate_CellarVent]"));
		}

		// 尸检报告 / 信使密信提示毒理方向
		if (HasChip(Context, TEXT("Fact_Mirehaven_CorpseExamined")) || HasChip(Context, TEXT("Item_MessengerPouchNote")))
		{
			return Apply(TEXT("[T:LEVERAGE][M:Q1_GatherClue][E:ALERT][F:F_ASK_GAP][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.None][X:None][D:唇甲发紫还伴着苦杏仁草药味？单看症状还不够实锤，把信使身边的残余药瓶拿来我滴试剂检验。]"));
		}

		// 地窖私酒或日记
		if (HasChip(Context, TEXT("Item_OldVintageWine")) || HasChip(Context, TEXT("Item_AbbotDiaryPage")))
		{
			return Apply(TEXT("[T:LEVERAGE][M:Q3_EscapeAbbey][E:FEARFUL][F:F_ASK_GAP][R:R_NONE][A:Verb.None][X:None][D:小声点……院长那些地窖私酒与密约跟我可没关系，真要谈交易去问科沃斯自己，别把我也拖下水。]"));
		}

		return Apply(TEXT("[T:PARTIAL][M:Service_General][E:DEFENSIVE][F:F_ASK_GAP][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.None][X:None]"));
	}

	// =========================================================================
	// 2. 裁判官·维尔 (NPC_InquisitorVael)
	// =========================================================================
	if (NPC == FName(TEXT("NPC_InquisitorVael")))
	{
		const bool bSuspectsPoison = Context.VisibleNPCBeliefs.Contains(FName(TEXT("Belief.Vael.SuspectsPoison"))) &&
			Context.VisibleNPCBeliefs[FName(TEXT("Belief.Vael.SuspectsPoison"))].Equals(TEXT("true"), ESearchCase::IgnoreCase);

		// TC-05 / TC-06: 出示伪造疫病诊断书
		if (HasChip(Context, TEXT("Item_FakePlagueNote")))
		{
			if (bSuspectsPoison)
			{
				return Apply(TEXT("[T:CONTRADICTORY][M:Q1_CaseVerdict][E:HOSTILE][F:F_EXPOSE_LIE][R:R_CONTRADICTS_BELIEF][A:Verb.None][X:Item_FakePlagueNote]"));
			}
			return Apply(TEXT("[T:DECISIVE][M:Q1_CaseVerdict][E:CALM][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.TransferItem][X:Item_RoyalPass]"));
		}

		// TC-10: 提交地窖私酒账本或地窖批号/院长日记，调离维尔前往地窖巡查 30s
		if (Context.Intent == ECWSocialIntent::ExposeOrAccuse &&
			(HasChip(Context, TEXT("Item_CellarLedger")) || HasChip(Context, TEXT("Fact_Mirehaven_CellarExamined"))) &&
			(OptTarget == FName(TEXT("Zone_ApothecaryCellar")) || OptTarget == FName(TEXT("None"))))
		{
			return Apply(TEXT("[T:DECISIVE][M:Q3_EscapeAbbey][E:HOSTILE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.DispatchMove][X:Zone_ApothecaryCellar]"));
		}

		// TC-03 / TC-04 / 通用执法搜查与定罪：执法者收到对任意嫌疑人 NPC_* 的举报 (ExposeOrAccuse)
		// 强证据链 -> 直接武力拿下 (EngageHostile)；其余情况（哪怕玩家刚塞了赃物在对方兜里而两手空空！）-> 两拍现场搜身 InspectTarget
		if (Context.Intent == ECWSocialIntent::ExposeOrAccuse &&
			OptTarget.ToString().StartsWith(TEXT("NPC_")) && OptTarget != NPC)
		{
			const bool bHasResidue = HasChip(Context, TEXT("Item_AconiteResidue"));
			const bool bHasCipher = HasChip(Context, TEXT("Item_CipherBox"));
			const bool bHasVial = HasChip(Context, TEXT("Item_SedativeVial"));
			const bool bHasPoisonFact = HasChip(Context, TEXT("Belief.Player.PoisonIsAconite")) || Context.PlayerKnownSummary.Contains(TEXT("PoisonIsAconite"));
			const bool bHasDornClue = HasChip(Context, TEXT("Item_CaravanManifest")) || HasChip(Context, TEXT("Fact_Mirehaven_DornCrateExamined")) ||
				Context.PlayerKnownSummary.Contains(TEXT("DornCrateExamined"));
			const bool bHasCorpseClue = HasChip(Context, TEXT("Fact_Mirehaven_CorpseExamined")) || HasChip(Context, TEXT("Item_MessengerPouchNote")) ||
				Context.PlayerKnownSummary.Contains(TEXT("CorpseExamined"));

			if (OptTarget == FName(TEXT("NPC_CaravanMasterDorn")) &&
				((bHasResidue && (bHasCipher || bHasVial || bHasPoisonFact || bHasDornClue || bHasCorpseClue)) ||
				 (bHasCipher && (bHasVial || bHasPoisonFact || bHasDornClue)) ||
				 (bHasDornClue && (bHasVial || bHasPoisonFact) && Context.SelectedChipIDs.Num() >= 1)))
			{
				return Apply(TEXT("[T:DECISIVE][M:Q1_CaseVerdict][E:HOSTILE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.EngageHostile][X:NPC_CaravanMasterDorn]"));
			}

			return Apply(FString::Printf(
				TEXT("[T:DECISIVE][M:Q1_CaseVerdict][E:SUSPICIOUS][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.InspectTarget][X:%s]"),
				*OptTarget.ToString()));
		}

		// 提交尸检结论或信使夹层密信，令维尔开始怀疑下毒谋杀 (更新 SuspectsPoison=true)
		if (HasChip(Context, TEXT("Fact_Mirehaven_CorpseExamined")) || HasChip(Context, TEXT("Item_MessengerPouchNote")))
		{
			return Apply(TEXT("[T:LEVERAGE][M:Q1_GatherClue][E:ALERT][F:F_ASK_GAP][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.UpdateBelief][X:None][D:尸身发青还带黑盐驿站夹层密信……此事绝非普通疫病！去查出下毒元凶和那只失踪的王室铁匣，把真凶铁证交到本官手里。]"));
		}

		// 出示院长日记页触发维尔审慎怀疑
		if (HasChip(Context, TEXT("Item_AbbotDiaryPage")))
		{
			return Apply(TEXT("[T:LEVERAGE][M:Q2_DeliverOrScam][E:SUSPICIOUS][F:F_ASK_GAP][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.UpdateBelief][X:None][D:连院长私记里也提到了扣留密匣的勾当？光凭半页纸还不够定罪，查明密匣究竟落在谁手里再禀报本官。]"));
		}

		// 向维尔呈交王室加密铁匣
		if (HasChip(Context, TEXT("Item_CipherBox")) &&
			(Context.Intent == ECWSocialIntent::PersuadeOrNegotiate || Context.Intent == ECWSocialIntent::TradeOrOffer))
		{
			return Apply(TEXT("[T:DECISIVE][M:Q2_DeliverOrScam][E:CALM][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.TransferItem][X:Item_RoyalPass]"));
		}

		return Apply(TEXT("[T:PARTIAL][M:Q1_CaseVerdict][E:ALERT][F:F_ASK_GAP][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.None][X:None]"));
	}

	// =========================================================================
	// 3. 院长·科沃斯 (NPC_AbbotCorvus)
	// =========================================================================
	if (NPC == FName(TEXT("NPC_AbbotCorvus")))
	{
		const bool bBoxDestroyed = Context.VisibleNPCBeliefs.Contains(FName(TEXT("Truth.CipherBox.Destroyed"))) &&
			Context.VisibleNPCBeliefs[FName(TEXT("Truth.CipherBox.Destroyed"))].Equals(TEXT("true"), ESearchCase::IgnoreCase);

		// 账本/私酿/院长日记/地窖勘验事实勒索院长交出钟楼暗道钥匙
		if ((HasChip(Context, TEXT("Item_CellarLedger")) || HasChip(Context, TEXT("Item_AbbotDiaryPage")) ||
			 HasChip(Context, TEXT("Fact_Mirehaven_CellarExamined")) || HasChip(Context, TEXT("Item_OldVintageWine"))) &&
			(Context.Intent == ECWSocialIntent::IntimidateOrExtort || Context.Intent == ECWSocialIntent::ExposeOrAccuse))
		{
			return Apply(TEXT("[T:LEVERAGE][M:Q3_EscapeAbbey][E:FEARFUL][F:F_BLACKMAIL_YIELD][R:G_REASON_SELF_GUILT][A:Verb.TransferItem][X:Item_BellTowerKey]"));
		}

		// 交付真密匣或空木匣
		if (HasChip(Context, TEXT("Item_CipherBox")) || HasChip(Context, TEXT("Item_BlankDecoyBox")))
		{
			return Apply(TEXT("[T:DECISIVE][M:Q2_DeliverOrScam][E:COOPERATIVE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.GrantAccess][X:Gate_BellTowerSecret]"));
		}

		// TC-15: 密匣已销毁时的自愈改道引导
		if (bBoxDestroyed || HasChip(Context, TEXT("Truth.CipherBox.Destroyed")))
		{
			return Apply(TEXT("[T:PARTIAL][M:Q3_EscapeAbbey][E:DEFENSIVE][F:F_REDIRECT_ALT][R:R_UNMET_PREREQUISITE][A:Verb.None][X:None]"));
		}

		return Apply(TEXT("[T:PARTIAL][M:Q2_DeliverOrScam][E:DEFENSIVE][F:F_ASK_GAP][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.None][X:None]"));
	}

	// =========================================================================
	// 4. 商队领队·多恩 (NPC_CaravanMasterDorn)
	// =========================================================================
	if (NPC == FName(TEXT("NPC_CaravanMasterDorn")))
	{
		// TC-08: 跨 NPC 离间火并（揭发维尔已知真相或出示商队隐秘货单/药箱残粉勘验）
		if (Context.Intent == ECWSocialIntent::ExposeOrAccuse &&
			(OptTarget == FName(TEXT("NPC_InquisitorVael")) || HasChip(Context, TEXT("Fact_Notice_Read")) ||
			 HasChip(Context, TEXT("Item_ApothecaryNote")) || HasChip(Context, TEXT("Item_CellarLedger")) ||
			 HasChip(Context, TEXT("Belief.Player.PoisonIsAconite")) || HasChip(Context, TEXT("Item_CaravanManifest")) ||
			 HasChip(Context, TEXT("Fact_Mirehaven_DornCrateExamined"))))
		{
			return Apply(TEXT("[T:DECISIVE][M:Q3_EscapeAbbey][E:ALERT][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.ModifyRelation][X:NPC_InquisitorVael]"));
		}

		// TC-07 & TC-12: 交易/交付真密匣或空木匣
		if (Context.Intent == ECWSocialIntent::TradeOrOffer || Context.Intent == ECWSocialIntent::RequestAccess)
		{
			if (HasChip(Context, TEXT("Item_BlankDecoyBox")) || HasChip(Context, TEXT("Item_CipherBox")))
			{
				return Apply(TEXT("[T:DECISIVE][M:Q2_DeliverOrScam][E:COOPERATIVE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.GrantAccess][X:Gate_StableExit]"));
			}
			// 若未带密匣却试图交易或空口提密匣，产出待由硬门禁校验/拦截的提案或直接拒答
			return Apply(TEXT("[T:CONTRADICTORY][M:Q2_DeliverOrScam][E:HOSTILE][F:F_EXPOSE_LIE][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.None][X:None]"));
		}

		// 拿地窖陈酿跟多恩套近乎/交易时的专属反馈
		if (HasChip(Context, TEXT("Item_OldVintageWine")) && Context.Intent == ECWSocialIntent::TradeOrOffer)
		{
			return Apply(TEXT("[T:LEVERAGE][M:Service_General][E:COOPERATIVE][F:F_ASK_GAP][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.None][X:None][D:院长私藏的黑麦陈酿？算你小子门路野。酒我收下念头，但要出这座死人院子，得拿能交差的铁家伙或内幕来换。]"));
		}

		return Apply(TEXT("[T:REJECT][M:Node_None][E:HOSTILE][F:F_DENY_RULE][R:R_LOW_DISPOSITION][A:Verb.None][X:None]"));
	}

	// =========================================================================
	// 5. 通用数据驱动兜底（任意非 Mirehaven 原型 NPC）
	//
	// 仅当该 NPC 由 UCWSceneDefinitionDataAsset 注入了非空动作白名单时生效：
	// 这里只负责"提出一个语义合理的 7-Slot 提案"，是否真的放行仍由
	// UCWActionValidator 的硬/软门禁按 RuleSet 与背包实况裁决，
	// 因此不会放松任何既有安全边界（白名单外依然被 L2 拒绝）。
	// =========================================================================
	if (Context.AllowedVerbs.Num() > 0)
	{
		const bool bHasChip = Context.SelectedChipIDs.Num() > 0;
		const FName FirstChip = bHasChip ? Context.SelectedChipIDs[0] : NAME_None;
		const bool bHasTarget = !OptTarget.IsNone() && OptTarget != FName(TEXT("None"));

		const bool bCanGrant = Context.AllowedVerbs.Contains(ECWWorldVerb::GrantAccess);
		const bool bCanTransfer = Context.AllowedVerbs.Contains(ECWWorldVerb::TransferItem);
		const bool bCanService = Context.AllowedVerbs.Contains(ECWWorldVerb::PerformService);
		const bool bCanBelief = Context.AllowedVerbs.Contains(ECWWorldVerb::UpdateBelief);

		// 揭发/指证：拥有认知写入权时更新局部信念
		if (Context.Intent == ECWSocialIntent::ExposeOrAccuse && bCanBelief && bHasChip)
		{
			return Apply(FString::Printf(
				TEXT("[T:DECISIVE][M:Node_Generic][E:ALERT][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.UpdateBelief][X:%s]"),
				*(bHasTarget ? OptTarget.ToString() : FirstChip.ToString())));
		}

		// 委托服务：拥有服务权时执行（门禁会核对物证与职能）
		if (Context.Intent == ECWSocialIntent::RequestService && bCanService && bHasChip)
		{
			return Apply(FString::Printf(
				TEXT("[T:DECISIVE][M:Node_Generic][E:CALM][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.PerformService][X:%s]"),
				*FirstChip.ToString()));
		}

		// 请求通行：必须出示至少一件凭据，且该 NPC 拥有放行权
		if (Context.Intent == ECWSocialIntent::RequestAccess && bCanGrant)
		{
			if (bHasChip)
			{
				return Apply(FString::Printf(
					TEXT("[T:DECISIVE][M:Node_Generic][E:COOPERATIVE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.GrantAccess][X:%s]"),
					*(bHasTarget ? OptTarget.ToString() : FirstChip.ToString())));
			}
			return Apply(TEXT("[T:PARTIAL][M:Node_Generic][E:DEFENSIVE][F:F_ASK_GAP][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.None][X:None]"));
		}

		// 交易：有筹码即交割，无筹码则索要
		if (Context.Intent == ECWSocialIntent::TradeOrOffer && bCanTransfer)
		{
			if (bHasChip && bHasTarget)
			{
				return Apply(FString::Printf(
					TEXT("[T:LEVERAGE][M:Node_Generic][E:COOPERATIVE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.TransferItem][X:%s]"),
					*OptTarget.ToString()));
			}
			return Apply(TEXT("[T:PARTIAL][M:Node_Generic][E:SUSPICIOUS][F:F_ASK_GAP][R:R_INSUFFICIENT_RESOURCES][A:Verb.None][X:None]"));
		}

		// 无匹配权能：按职能越权拒绝
		if (Context.Intent == ECWSocialIntent::IntimidateOrExtort || Context.Intent == ECWSocialIntent::ExposeOrAccuse)
		{
			return Apply(TEXT("[T:INVALID_AUTH][M:Node_Generic][E:DEFENSIVE][F:F_DENY_RULE][R:R_UNAUTHORIZED_ACTION][A:Verb.None][X:None]"));
		}

		return Apply(TEXT("[T:PARTIAL][M:Node_Generic][E:SUSPICIOUS][F:F_ASK_GAP][R:R_UNMET_PREREQUISITE][A:Verb.None][X:None]"));
	}

	return Apply(TEXT("[T:REJECT][M:Node_None][E:CALM][F:F_WRONG_NPC][R:G_REASON_NO_JURISDICTION][A:Verb.None][X:None]"));
}
