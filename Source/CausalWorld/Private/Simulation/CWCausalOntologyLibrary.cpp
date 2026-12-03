// Copyright CausalWorld Project. All Rights Reserved.

#include "Simulation/CWCausalOntologyLibrary.h"
#include "Simulation/CWWorldState.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "Dialogue/CWTextAssembler.h"
#include "Core/CWGameplayTypes.h"
#include "UObject/Package.h"

TArray<ECWCausalProperty> UCWCausalOntologyLibrary::GetEntityProperties(FName EntityID)
{
	TArray<ECWCausalProperty> Props;
	if (EntityID.IsNone() || EntityID == FName(TEXT("None")))
	{
		return Props;
	}

	if (EntityID == FName(TEXT("Item_SedativeVial")))
	{
		Props.Append({ ECWCausalProperty::IncriminatingEvidence, ECWCausalProperty::Toxic, ECWCausalProperty::UnknownSubstance, ECWCausalProperty::Contraband, ECWCausalProperty::CorpseLink });
	}
	else if (EntityID == FName(TEXT("Item_AconiteResidue")))
	{
		Props.Append({ ECWCausalProperty::IncriminatingEvidence, ECWCausalProperty::Toxic, ECWCausalProperty::Contraband });
	}
	else if (EntityID == FName(TEXT("Item_CipherBox")))
	{
		Props.Append({ ECWCausalProperty::HighValue, ECWCausalProperty::Contraband, ECWCausalProperty::OfficialSeal, ECWCausalProperty::IncriminatingEvidence });
	}
	else if (EntityID == FName(TEXT("Item_BlankDecoyBox")))
	{
		Props.Append({ ECWCausalProperty::Fake, ECWCausalProperty::Decoy });
	}
	else if (EntityID == FName(TEXT("Item_CellarLedger")))
	{
		Props.Append({ ECWCausalProperty::IncriminatingEvidence, ECWCausalProperty::SmugglingRecord, ECWCausalProperty::BlackmailLeverage });
	}
	else if (EntityID == FName(TEXT("Item_ApothecaryNote")))
	{
		Props.Append({ ECWCausalProperty::IncriminatingEvidence, ECWCausalProperty::MedicalRecord, ECWCausalProperty::BlackmailLeverage });
	}
	else if (EntityID == FName(TEXT("Item_FakePlagueNote")))
	{
		Props.Append({ ECWCausalProperty::Fake, ECWCausalProperty::OfficialSeal });
	}
	else if (EntityID == FName(TEXT("Item_AbbotDiaryPage")))
	{
		Props.Append({ ECWCausalProperty::IncriminatingEvidence, ECWCausalProperty::Confession, ECWCausalProperty::BlackmailLeverage });
	}
	else if (EntityID == FName(TEXT("Item_CaravanManifest")))
	{
		Props.Append({ ECWCausalProperty::IncriminatingEvidence, ECWCausalProperty::SmugglingRecord });
	}
	else if (EntityID == FName(TEXT("Item_MessengerPouchNote")))
	{
		Props.Append({ ECWCausalProperty::IncriminatingEvidence, ECWCausalProperty::OfficialSeal, ECWCausalProperty::CorpseLink });
	}
	else if (EntityID == FName(TEXT("Item_OldVintageWine")))
	{
		Props.Append({ ECWCausalProperty::Contraband, ECWCausalProperty::BlackmailLeverage });
	}
	else if (EntityID == FName(TEXT("Item_Silver_Candlestick")))
	{
		Props.Append({ ECWCausalProperty::HighValue, ECWCausalProperty::Contraband, ECWCausalProperty::IncriminatingEvidence });
	}
	else if (EntityID == FName(TEXT("Item_DebtNote")) || EntityID == FName(TEXT("Item_KunishLedger")) || EntityID == FName(TEXT("Clue_Secret_Ledger")))
	{
		Props.Append({ ECWCausalProperty::IncriminatingEvidence, ECWCausalProperty::BlackmailLeverage });
	}
	else if (EntityID == FName(TEXT("Item_RoyalPass")) || EntityID == FName(TEXT("Item_PassagePermit")))
	{
		Props.Append({ ECWCausalProperty::OfficialSeal });
	}
	else if (EntityID == FName(TEXT("Item_LockpickSet")) || EntityID == FName(TEXT("Item_Lockpick")))
	{
		Props.Append({ ECWCausalProperty::LockpickTool, ECWCausalProperty::Contraband });
	}
	else if (EntityID == FName(TEXT("Item_PlayerCoins")) || EntityID == FName(TEXT("Item_GoldCoin")) || EntityID == FName(TEXT("Item_CaravanGold")))
	{
		Props.Append({ ECWCausalProperty::Currency });
	}
	else if (EntityID.ToString().Contains(TEXT("Key")))
	{
		Props.Append({ ECWCausalProperty::Key });
	}
	else if (EntityID == FName(TEXT("Belief.Player.PoisonIsAconite")))
	{
		Props.Append({ ECWCausalProperty::Toxic, ECWCausalProperty::IncriminatingEvidence });
	}
	else if (EntityID == FName(TEXT("Fact_Mirehaven_CorpseExamined")))
	{
		Props.Append({ ECWCausalProperty::CorpseLink, ECWCausalProperty::Toxic });
	}
	else if (EntityID == FName(TEXT("Fact_Mirehaven_DornCrateExamined")))
	{
		Props.Append({ ECWCausalProperty::Toxic, ECWCausalProperty::SmugglingRecord, ECWCausalProperty::IncriminatingEvidence });
	}
	else if (EntityID == FName(TEXT("Fact_Mirehaven_CellarExamined")))
	{
		Props.Append({ ECWCausalProperty::SmugglingRecord, ECWCausalProperty::BlackmailLeverage });
	}

	return Props;
}

bool UCWCausalOntologyLibrary::HasCausalProperty(FName EntityID, ECWCausalProperty Property)
{
	return GetEntityProperties(EntityID).Contains(Property);
}

bool UCWCausalOntologyLibrary::IsContrabandOrIncriminating(FName ItemID, bool bIsPlanted)
{
	if (bIsPlanted)
	{
		return true;
	}
	return HasCausalProperty(ItemID, ECWCausalProperty::Contraband) ||
		HasCausalProperty(ItemID, ECWCausalProperty::Toxic) ||
		ItemID == FName(TEXT("Item_CipherBox")) ||
		ItemID == FName(TEXT("Item_SedativeVial")) ||
		ItemID == FName(TEXT("Item_AconiteResidue")) ||
		ItemID == FName(TEXT("Item_Silver_Candlestick"));
}

FString UCWCausalOntologyLibrary::PropertyToTagString(ECWCausalProperty Property)
{
	switch (Property)
	{
	case ECWCausalProperty::Toxic: return TEXT("Prop.Toxic");
	case ECWCausalProperty::UnknownSubstance: return TEXT("Prop.UnknownSubstance");
	case ECWCausalProperty::Contraband: return TEXT("Prop.Contraband");
	case ECWCausalProperty::OfficialSeal: return TEXT("Prop.OfficialSeal");
	case ECWCausalProperty::Fake: return TEXT("Prop.Fake");
	case ECWCausalProperty::Decoy: return TEXT("Prop.Decoy");
	case ECWCausalProperty::BlackmailLeverage: return TEXT("Prop.BlackmailLeverage");
	case ECWCausalProperty::Currency: return TEXT("Prop.Currency");
	case ECWCausalProperty::LockpickTool: return TEXT("Prop.LockpickTool");
	case ECWCausalProperty::Key: return TEXT("Prop.Key");
	case ECWCausalProperty::IncriminatingEvidence: return TEXT("Prop.IncriminatingEvidence");
	case ECWCausalProperty::HighValue: return TEXT("Prop.HighValue");
	case ECWCausalProperty::Confession: return TEXT("Prop.Confession");
	case ECWCausalProperty::SmugglingRecord: return TEXT("Prop.SmugglingRecord");
	case ECWCausalProperty::MedicalRecord: return TEXT("Prop.MedicalRecord");
	case ECWCausalProperty::CorpseLink: return TEXT("Prop.CorpseLink");
	default: return TEXT("Prop.Unknown");
	}
}

FString UCWCausalOntologyLibrary::CapabilityToTagString(ECWNPCCapability Capability)
{
	switch (Capability)
	{
	case ECWNPCCapability::EnforceLaw: return TEXT("Cap.EnforceLaw");
	case ECWNPCCapability::AnalyzeSubstance: return TEXT("Cap.AnalyzeSubstance");
	case ECWNPCCapability::ForgeDocument: return TEXT("Cap.ForgeDocument");
	case ECWNPCCapability::TradeTools: return TEXT("Cap.TradeTools");
	case ECWNPCCapability::UnlockAccess: return TEXT("Cap.UnlockAccess");
	case ECWNPCCapability::BlackmailTarget: return TEXT("Cap.BlackmailTarget");
	case ECWNPCCapability::HostileRival: return TEXT("Cap.HostileRival");
	default: return TEXT("Cap.None");
	}
}

FString UCWCausalOntologyLibrary::DescribeEntityOntology(FName EntityID)
{
	const TArray<ECWCausalProperty> Props = GetEntityProperties(EntityID);
	if (Props.Num() == 0)
	{
		return TEXT("General");
	}
	TArray<FString> Parts;
	for (ECWCausalProperty P : Props)
	{
		Parts.Add(PropertyToTagString(P));
	}
	return FString::Join(Parts, TEXT(","));
}

TArray<ECWNPCCapability> UCWCausalOntologyLibrary::GetNPCCapabilities(FName NPCID)
{
	TArray<ECWNPCCapability> Caps;
	if (NPCID == FName(TEXT("NPC_InquisitorVael")))
	{
		Caps.Append({ ECWNPCCapability::EnforceLaw, ECWNPCCapability::UnlockAccess });
	}
	else if (NPCID == FName(TEXT("NPC_ApothecaryNera")))
	{
		Caps.Append({ ECWNPCCapability::AnalyzeSubstance, ECWNPCCapability::ForgeDocument, ECWNPCCapability::TradeTools, ECWNPCCapability::UnlockAccess });
	}
	else if (NPCID == FName(TEXT("NPC_AbbotCorvus")))
	{
		Caps.Append({ ECWNPCCapability::UnlockAccess, ECWNPCCapability::BlackmailTarget });
	}
	else if (NPCID == FName(TEXT("NPC_CaravanMasterDorn")))
	{
		Caps.Append({ ECWNPCCapability::UnlockAccess, ECWNPCCapability::HostileRival });
	}
	else if (NPCID == FName(TEXT("Guard_Greg")) || NPCID == FName(TEXT("Guard_Hans")) || NPCID == FName(TEXT("NPC_Radim")))
	{
		Caps.Append({ ECWNPCCapability::EnforceLaw, ECWNPCCapability::UnlockAccess });
	}
	return Caps;
}

bool UCWCausalOntologyLibrary::HasNPCCapability(FName NPCID, ECWNPCCapability Capability)
{
	return GetNPCCapabilities(NPCID).Contains(Capability);
}

TArray<ECWNPCCapability> UCWCausalOntologyLibrary::GetEffectiveNPCCapabilities(
	FName NPCID,
	const UCWActionRuleSetDataAsset* RuleSet)
{
	TArray<ECWNPCCapability> Caps = GetNPCCapabilities(NPCID);
	if (!RuleSet)
	{
		return Caps;
	}

	auto AddCap = [&Caps](ECWNPCCapability Cap)
	{
		Caps.AddUnique(Cap);
	};

	if (RuleSet->IsVerbAllowed(ECWWorldVerb::InspectTarget) ||
		RuleSet->IsVerbAllowed(ECWWorldVerb::EngageHostile))
	{
		AddCap(ECWNPCCapability::EnforceLaw);
	}
	if (RuleSet->IsVerbAllowed(ECWWorldVerb::PerformService))
	{
		AddCap(ECWNPCCapability::AnalyzeSubstance);
	}
	if (RuleSet->IsVerbAllowed(ECWWorldVerb::TransferItem) ||
		RuleSet->ItemOrServiceCoinCost.Num() > 0)
	{
		AddCap(ECWNPCCapability::TradeTools);
	}
	if (RuleSet->IsVerbAllowed(ECWWorldVerb::GrantAccess))
	{
		AddCap(ECWNPCCapability::UnlockAccess);
	}
	return Caps;
}

int32 UCWCausalOntologyLibrary::EvaluateChipRelevanceForCapabilities(
	FName TargetNPCID,
	FName ChipID,
	const UCWActionRuleSetDataAsset* RuleSet)
{
	if (ChipID.IsNone() || ChipID == FName(TEXT("None")))
	{
		return 0;
	}

	const TArray<ECWNPCCapability> Caps = GetEffectiveNPCCapabilities(TargetNPCID, RuleSet);
	const TArray<ECWCausalProperty> Props = GetEntityProperties(ChipID);

	auto HasCap = [&Caps](ECWNPCCapability C) { return Caps.Contains(C); };
	auto HasProp = [&Props](ECWCausalProperty P) { return Props.Contains(P); };

	int32 BestScore = 0;
	auto RaiseScore = [&BestScore](int32 Candidate)
	{
		if (Candidate > BestScore)
		{
			BestScore = Candidate;
		}
	};

	if (HasCap(ECWNPCCapability::EnforceLaw))
	{
		if ((HasProp(ECWCausalProperty::HighValue) && HasProp(ECWCausalProperty::OfficialSeal)) ||
			(HasProp(ECWCausalProperty::Toxic) && HasProp(ECWCausalProperty::IncriminatingEvidence) && !HasProp(ECWCausalProperty::Contraband)))
		{
			RaiseScore(3);
		}
		else if (HasProp(ECWCausalProperty::Toxic) ||
			HasProp(ECWCausalProperty::IncriminatingEvidence) ||
			HasProp(ECWCausalProperty::SmugglingRecord) ||
			HasProp(ECWCausalProperty::CorpseLink) ||
			HasProp(ECWCausalProperty::Fake) ||
			HasProp(ECWCausalProperty::Confession) ||
			HasProp(ECWCausalProperty::Contraband))
		{
			RaiseScore(2);
		}
	}

	if (HasCap(ECWNPCCapability::AnalyzeSubstance))
	{
		if (HasProp(ECWCausalProperty::UnknownSubstance))
		{
			RaiseScore(3);
		}
		else if (HasProp(ECWCausalProperty::Toxic) ||
			HasProp(ECWCausalProperty::MedicalRecord) ||
			HasProp(ECWCausalProperty::CorpseLink))
		{
			RaiseScore(2);
		}
	}

	if (HasCap(ECWNPCCapability::TradeTools))
	{
		if (HasProp(ECWCausalProperty::Currency) ||
			HasProp(ECWCausalProperty::LockpickTool))
		{
			RaiseScore(2);
		}
	}

	if (HasCap(ECWNPCCapability::BlackmailTarget))
	{
		if ((HasProp(ECWCausalProperty::HighValue) && HasProp(ECWCausalProperty::OfficialSeal)) ||
			(HasProp(ECWCausalProperty::SmugglingRecord) && HasProp(ECWCausalProperty::BlackmailLeverage)))
		{
			RaiseScore(3);
		}
		else if (HasProp(ECWCausalProperty::BlackmailLeverage) ||
			HasProp(ECWCausalProperty::Confession) ||
			HasProp(ECWCausalProperty::Decoy) ||
			HasProp(ECWCausalProperty::SmugglingRecord) ||
			HasProp(ECWCausalProperty::Contraband))
		{
			RaiseScore(2);
		}
	}

	if (HasCap(ECWNPCCapability::HostileRival))
	{
		if ((HasProp(ECWCausalProperty::HighValue) && HasProp(ECWCausalProperty::OfficialSeal)) ||
			HasProp(ECWCausalProperty::Decoy))
		{
			RaiseScore(3);
		}
		else if (HasProp(ECWCausalProperty::SmugglingRecord) ||
			HasProp(ECWCausalProperty::Toxic) ||
			HasProp(ECWCausalProperty::IncriminatingEvidence))
		{
			RaiseScore(2);
		}
	}

	if (HasCap(ECWNPCCapability::UnlockAccess))
	{
		if (HasProp(ECWCausalProperty::Key) || HasProp(ECWCausalProperty::OfficialSeal))
		{
			RaiseScore(2);
		}
	}

	// 全局通用高价值/关键事实底分（当专有职能未命中时保持基础提示）
	if (BestScore == 0 && (
		HasProp(ECWCausalProperty::HighValue) ||
		HasProp(ECWCausalProperty::Toxic) ||
		HasProp(ECWCausalProperty::SmugglingRecord) ||
		HasProp(ECWCausalProperty::Currency) ||
		HasProp(ECWCausalProperty::IncriminatingEvidence)))
	{
		RaiseScore(1);
	}

	return BestScore;
}

int32 UCWCausalOntologyLibrary::EvaluateCausalEvidenceWeight(
	const UCWWorldState* WS,
	const TArray<FName>& SelectedChips,
	FName SuspectNPCID)
{
	int32 Weight = 0;
	TSet<FName> UniqueEvidence;
	for (const FName& Chip : SelectedChips)
	{
		if (!Chip.IsNone() && Chip != FName(TEXT("None")))
		{
			UniqueEvidence.Add(Chip);
		}
	}

	// 将玩家已自主/外部查明的公开认知事实自动纳入后台隐式因果支持
	if (WS)
	{
		if (WS->IsNPCBeliefTrue(FName(TEXT("Belief.Player.PoisonIsAconite"))))
		{
			UniqueEvidence.Add(FName(TEXT("Belief.Player.PoisonIsAconite")));
		}
		if (WS->HasGlobalFact(FName(TEXT("Fact_Mirehaven_CorpseExamined"))))
		{
			UniqueEvidence.Add(FName(TEXT("Fact_Mirehaven_CorpseExamined")));
		}
		if (SuspectNPCID == FName(TEXT("NPC_CaravanMasterDorn")) &&
			WS->HasGlobalFact(FName(TEXT("Fact_Mirehaven_DornCrateExamined"))))
		{
			UniqueEvidence.Add(FName(TEXT("Fact_Mirehaven_DornCrateExamined")));
		}
		if (SuspectNPCID == FName(TEXT("NPC_AbbotCorvus")) &&
			WS->HasGlobalFact(FName(TEXT("Fact_Mirehaven_CellarExamined"))))
		{
			UniqueEvidence.Add(FName(TEXT("Fact_Mirehaven_CellarExamined")));
		}
	}

	for (const FName& EvID : UniqueEvidence)
	{
		const bool bExplicitlyPresented = SelectedChips.Contains(EvID);
		const int32 Mult = bExplicitlyPresented ? 1 : 0; // 隐式辅助仅作交叉加分，显式物证权重大

		if (HasCausalProperty(EvID, ECWCausalProperty::Toxic) ||
			HasCausalProperty(EvID, ECWCausalProperty::HighValue) ||
			HasCausalProperty(EvID, ECWCausalProperty::Confession))
		{
			Weight += bExplicitlyPresented ? 40 : 15;
		}
		else if (HasCausalProperty(EvID, ECWCausalProperty::IncriminatingEvidence) ||
			HasCausalProperty(EvID, ECWCausalProperty::SmugglingRecord))
		{
			Weight += bExplicitlyPresented ? 30 : 15;
		}
		else if (HasCausalProperty(EvID, ECWCausalProperty::CorpseLink) ||
			HasCausalProperty(EvID, ECWCausalProperty::MedicalRecord))
		{
			Weight += bExplicitlyPresented ? 25 : 10;
		}
		(void)Mult;
	}

	return Weight;
}

void UCWCausalOntologyLibrary::BuildDynamicOfferProposals(
	const UCWWorldState* WS,
	FName TargetNPCID,
	TArray<FCWCausalOfferProposal>& OutProposals,
	const UCWActionRuleSetDataAsset* RuleSet,
	const TArray<FName>& CandidateTargets,
	const UCWTextAssembler* TextAssembler)
{
	OutProposals.Reset();
	if (!WS || TargetNPCID.IsNone() || TargetNPCID == FName(TEXT("None")))
	{
		return;
	}

	const UCWActionRuleSetDataAsset* EffectiveRuleSet = RuleSet;
	if (!EffectiveRuleSet)
	{
		EffectiveRuleSet = UCWActionRuleSetDataAsset::CreateMirehavenDefaultRuleSet(GetTransientPackage(), TargetNPCID);
	}

	const TArray<ECWNPCCapability> Caps = GetEffectiveNPCCapabilities(TargetNPCID, EffectiveRuleSet);
	const bool bCanEnforce = Caps.Contains(ECWNPCCapability::EnforceLaw);
	const bool bCanAnalyze = Caps.Contains(ECWNPCCapability::AnalyzeSubstance);
	const bool bCanForge = Caps.Contains(ECWNPCCapability::ForgeDocument);
	const bool bCanTrade = Caps.Contains(ECWNPCCapability::TradeTools);
	const bool bCanUnlock = Caps.Contains(ECWNPCCapability::UnlockAccess);
	const bool bIsBlackmailTarget = Caps.Contains(ECWNPCCapability::BlackmailTarget);
	const bool bIsHostileRival = Caps.Contains(ECWNPCCapability::HostileRival);

	const FName PlayerInv(TEXT("Player_Inventory"));
	TArray<FName> PlayerItems;
	if (const FCWItemStackContainer* Inv = WS->FindContainer(PlayerInv))
	{
		for (const FCWItemStack& Stack : Inv->Stacks)
		{
			if (Stack.Count > 0 && !Stack.ItemID.IsNone())
			{
				PlayerItems.AddUnique(Stack.ItemID);
			}
		}
	}

	TArray<FName> KnownFactsAndBeliefs;
	for (const auto& FactPair : WS->GetGlobalFacts())
	{
		if (!FactPair.Key.IsNone())
		{
			KnownFactsAndBeliefs.AddUnique(FactPair.Key);
		}
	}
	for (const auto& BeliefPair : WS->GetNPCBeliefsMap())
	{
		if (WS->IsNPCBeliefTrue(BeliefPair.Key))
		{
			KnownFactsAndBeliefs.AddUnique(BeliefPair.Key);
		}
	}

	TArray<FName> AllChips = PlayerItems;
	for (const FName& F : KnownFactsAndBeliefs)
	{
		AllChips.AddUnique(F);
	}

	auto FindFirstItemWithProp = [&PlayerItems](ECWCausalProperty Prop, FName RequiredAlso = NAME_None, bool bCheckBoth = false) -> FName
	{
		for (const FName& ItemID : PlayerItems)
		{
			if (!HasCausalProperty(ItemID, Prop))
			{
				continue;
			}
			if (!bCheckBoth || HasCausalProperty(ItemID, ECWCausalProperty::OfficialSeal) || ItemID == RequiredAlso)
			{
				return ItemID;
			}
		}
		return NAME_None;
	};

	auto FindFirstItemMatchingAll = [&PlayerItems](ECWCausalProperty PropA, ECWCausalProperty PropB) -> FName
	{
		for (const FName& ItemID : PlayerItems)
		{
			if (HasCausalProperty(ItemID, PropA) && HasCausalProperty(ItemID, PropB))
			{
				return ItemID;
			}
		}
		return NAME_None;
	};

	auto ResolveDisplay = [TextAssembler](FName EntityID) -> FString
	{
		if (TextAssembler)
		{
			const FString Resolved = TextAssembler->ResolveEntityDisplayName(EntityID);
			if (!Resolved.IsEmpty() && Resolved != EntityID.ToString())
			{
				return Resolved;
			}
		}
		return FCWItemUtils::GetItemDisplayName(EntityID).ToString();
	};

	auto AddUniqueProposal = [&OutProposals](const FCWCausalOfferProposal& Proposal)
	{
		for (const FCWCausalOfferProposal& Existing : OutProposals)
		{
			if (Existing.Intent == Proposal.Intent &&
				Existing.OptionalTargetID == Proposal.OptionalTargetID &&
				Existing.ChipIDs == Proposal.ChipIDs)
			{
				return;
			}
		}
		OutProposals.Add(Proposal);
	};

	// 聚合候选目标（优先调用方动态探测到的在场 NPC，再合并 RuleSet 白名单目标）
	TArray<FName> SuspectNPCs;
	TArray<FName> ZoneTargets;
	TArray<FName> GateTargets;
	TArray<FName> PassTargets;
	auto ClassifyTarget = [&](FName T)
	{
		if (T.IsNone() || T == FName(TEXT("None")) || T == TargetNPCID)
		{
			return;
		}
		const FString S = T.ToString();
		if (S.StartsWith(TEXT("NPC_")) || S.StartsWith(TEXT("Guard_")))
		{
			SuspectNPCs.AddUnique(T);
		}
		else if (S.StartsWith(TEXT("Zone_")))
		{
			ZoneTargets.AddUnique(T);
		}
		else if (S.StartsWith(TEXT("Gate_")))
		{
			GateTargets.AddUnique(T);
		}
		else if (HasCausalProperty(T, ECWCausalProperty::OfficialSeal) || S.Contains(TEXT("Pass")) || S.Contains(TEXT("Permit")))
		{
			PassTargets.AddUnique(T);
		}
	};

	if (EffectiveRuleSet)
	{
		for (const FName& T : EffectiveRuleSet->ValidTargets)
		{
			ClassifyTarget(T);
		}
	}
	for (const FName& T : CandidateTargets)
	{
		ClassifyTarget(T);
	}

	// 1. 执法/盘查能力 (EnforceLaw): 泛化指认搜身、巡查 Zone、或呈递官印/通行交换
	if (bCanEnforce)
	{
		FName StrongEvidence = NAME_None;
		int32 BestWeight = 0;
		for (const FName& Chip : AllChips)
		{
			if (HasCausalProperty(Chip, ECWCausalProperty::Toxic) ||
				HasCausalProperty(Chip, ECWCausalProperty::IncriminatingEvidence) ||
				HasCausalProperty(Chip, ECWCausalProperty::CorpseLink))
			{
				const int32 W = EvaluateChipRelevanceForCapabilities(TargetNPCID, Chip, EffectiveRuleSet);
				if (W > BestWeight)
				{
					BestWeight = W;
					StrongEvidence = Chip;
				}
			}
		}

		int32 SuspectCount = 0;
		for (const FName& SuspectID : SuspectNPCs)
		{
			if (SuspectCount >= 2)
			{
				break;
			}
			// 药师等非首要怀疑对象仅在已有强证据或前两位内推荐，优先呈现主要嫌疑目标
			const FString SuspectName = ResolveDisplay(SuspectID);
			FCWCausalOfferProposal Accuse;
			Accuse.Intent = ECWSocialIntent::ExposeOrAccuse;
			Accuse.OptionalTargetID = SuspectID;
			if (!StrongEvidence.IsNone() && SuspectCount == 0)
			{
				Accuse.Label = FString::Printf(TEXT("主张：当场搜查 %s 随身"), *SuspectName);
				Accuse.ChipIDs.Add(StrongEvidence);
			}
			else
			{
				Accuse.Label = FString::Printf(TEXT("举发：要求搜查 %s 口袋（有诬告风险）"), *SuspectName);
			}
			AddUniqueProposal(Accuse);
			++SuspectCount;
		}

		const FName SmuggleRecord = FindFirstItemWithProp(ECWCausalProperty::SmugglingRecord);
		if (!SmuggleRecord.IsNone() && ZoneTargets.Num() > 0)
		{
			const FName ZoneID = ZoneTargets[0];
			const bool bAlreadyInCellar = (ZoneID == FName(TEXT("Zone_ApothecaryCellar")) && WS->IsWorldTruthTrue(FName(TEXT("Truth.Vael.InCellar"))));
			if (!bAlreadyInCellar)
			{
				FCWCausalOfferProposal DispatchZone;
				DispatchZone.Label = FString::Printf(TEXT("通报：呈递账证引对方查 %s"), *ResolveDisplay(ZoneID));
				DispatchZone.Intent = ECWSocialIntent::ExposeOrAccuse;
				DispatchZone.ChipIDs = { SmuggleRecord };
				DispatchZone.OptionalTargetID = ZoneID;
				AddUniqueProposal(DispatchZone);
			}
		}

		const FName HighSealItem = FindFirstItemMatchingAll(ECWCausalProperty::HighValue, ECWCausalProperty::OfficialSeal);
		const FName FakeSealItem = FindFirstItemMatchingAll(ECWCausalProperty::Fake, ECWCausalProperty::OfficialSeal);
		const FName RewardTarget = PassTargets.Num() > 0 ? PassTargets[0] : (GateTargets.Num() > 0 ? GateTargets[0] : FName(TEXT("None")));
		if (!HighSealItem.IsNone() && RewardTarget != FName(TEXT("None")))
		{
			FCWCausalOfferProposal HandoverSeal;
			HandoverSeal.Label = FString::Printf(TEXT("交割：归还 %s 换 %s"), *ResolveDisplay(HighSealItem), *ResolveDisplay(RewardTarget));
			HandoverSeal.Intent = ECWSocialIntent::RequestAccess;
			HandoverSeal.ChipIDs = { HighSealItem };
			HandoverSeal.OptionalTargetID = RewardTarget;
			AddUniqueProposal(HandoverSeal);
		}
		else if (!FakeSealItem.IsNone() && RewardTarget != FName(TEXT("None")))
		{
			FCWCausalOfferProposal PresentFake;
			PresentFake.Label = FString::Printf(TEXT("试探：呈交 %s 请求放行"), *ResolveDisplay(FakeSealItem));
			PresentFake.Intent = ECWSocialIntent::PersuadeOrNegotiate;
			PresentFake.ChipIDs = { FakeSealItem };
			PresentFake.OptionalTargetID = RewardTarget;
			AddUniqueProposal(PresentFake);
		}
	}

	// 2. 物证化验能力 (AnalyzeSubstance)
	if (bCanAnalyze)
	{
		const FName UnknownItem = FindFirstItemWithProp(ECWCausalProperty::UnknownSubstance);
		const FName ToxicItem = !UnknownItem.IsNone() ? UnknownItem : FindFirstItemMatchingAll(ECWCausalProperty::Toxic, ECWCausalProperty::IncriminatingEvidence);
		if (!ToxicItem.IsNone() && (!UnknownItem.IsNone() ? !WS->IsNPCBeliefTrue(FName(TEXT("Belief.Player.PoisonIsAconite"))) : true))
		{
			FCWCausalOfferProposal AnalyzeProp;
			AnalyzeProp.Label = FString::Printf(TEXT("委托：当面检验 %s"), *ResolveDisplay(ToxicItem));
			AnalyzeProp.Intent = ECWSocialIntent::RequestService;
			AnalyzeProp.ChipIDs = { ToxicItem };
			AnalyzeProp.OptionalTargetID = ToxicItem;
			AddUniqueProposal(AnalyzeProp);
		}
	}

	// 3. 文书伪造/医疗敲诈能力 (ForgeDocument)
	if (bCanForge)
	{
		const FName MedItem = FindFirstItemWithProp(ECWCausalProperty::MedicalRecord);
		const FName ToxicItem = FindFirstItemWithProp(ECWCausalProperty::Toxic);
		if (!MedItem.IsNone() && !ToxicItem.IsNone() && !WS->HasItem(PlayerInv, FName(TEXT("Item_FakePlagueNote")), 1))
		{
			FCWCausalOfferProposal ForgeProp;
			ForgeProp.Label = TEXT("逼迫：凭出库单与毒证伪造疫病书");
			ForgeProp.Intent = ECWSocialIntent::IntimidateOrExtort;
			ForgeProp.ChipIDs = { MedItem, ToxicItem };
			ForgeProp.OptionalTargetID = FName(TEXT("Item_FakePlagueNote"));
			AddUniqueProposal(ForgeProp);
		}
	}

	// 4. 交易/打点能力 (TradeTools + RuleSet->ItemOrServiceCoinCost)
	if (bCanTrade && EffectiveRuleSet && EffectiveRuleSet->ItemOrServiceCoinCost.Num() > 0)
	{
		FName CurrencyItem = FindFirstItemWithProp(ECWCausalProperty::Currency);
		const int32 PlayerCoins = !CurrencyItem.IsNone() ? WS->GetItemCount(PlayerInv, CurrencyItem) : 0;
		for (const auto& CostPair : EffectiveRuleSet->ItemOrServiceCoinCost)
		{
			const FName ServiceTarget = CostPair.Key;
			const int32 Cost = CostPair.Value;
			if (PlayerCoins < Cost || Cost <= 0)
			{
				continue;
			}
			const FString TargetStr = ServiceTarget.ToString();
			if (TargetStr.StartsWith(TEXT("Item_")) && WS->HasItem(PlayerInv, ServiceTarget, 1))
			{
				continue;
			}
			if (ServiceTarget == FName(TEXT("Gate_CellarVent")) && WS->IsWorldTruthTrue(FName(TEXT("Truth.Vent.Unlocked"))))
			{
				continue;
			}
			FCWCausalOfferProposal TradeProp;
			TradeProp.Label = FString::Printf(TEXT("%s：%d 钱币换取 %s"),
				TargetStr.StartsWith(TEXT("Gate_")) ? TEXT("买通") : TEXT("交易"),
				Cost,
				*ResolveDisplay(ServiceTarget));
			TradeProp.Intent = TargetStr.StartsWith(TEXT("Gate_")) ? ECWSocialIntent::RequestAccess : ECWSocialIntent::TradeOrOffer;
			TradeProp.ChipIDs = { CurrencyItem };
			TradeProp.OptionalTargetID = ServiceTarget;
			AddUniqueProposal(TradeProp);
		}
	}

	// 5. 可被勒索对象 (BlackmailTarget) & 解锁授权 (UnlockAccess)
	if (bIsBlackmailTarget)
	{
		const FName HighSealItem = FindFirstItemMatchingAll(ECWCausalProperty::HighValue, ECWCausalProperty::OfficialSeal);
		if (!HighSealItem.IsNone() && GateTargets.Num() > 0 && !WS->IsWorldTruthTrue(FName(TEXT("Truth.CipherBox.Destroyed"))))
		{
			FCWCausalOfferProposal AccessDeal;
			AccessDeal.Label = FString::Printf(TEXT("交易：以 %s 换 %s 开启"), *ResolveDisplay(HighSealItem), *ResolveDisplay(GateTargets[0]));
			AccessDeal.Intent = ECWSocialIntent::RequestAccess;
			AccessDeal.ChipIDs = { HighSealItem };
			AccessDeal.OptionalTargetID = GateTargets[0];
			AddUniqueProposal(AccessDeal);
		}

		FName LeverageItem = FindFirstItemWithProp(ECWCausalProperty::SmugglingRecord);
		if (LeverageItem.IsNone()) LeverageItem = FindFirstItemWithProp(ECWCausalProperty::Confession);
		if (LeverageItem.IsNone()) LeverageItem = FindFirstItemWithProp(ECWCausalProperty::BlackmailLeverage);
		if (!LeverageItem.IsNone())
		{
			FName KeyTarget = FName(TEXT("None"));
			if (EffectiveRuleSet)
			{
				for (const FName& VT : EffectiveRuleSet->ValidTargets)
				{
					if (HasCausalProperty(VT, ECWCausalProperty::Key))
					{
						KeyTarget = VT;
						break;
					}
				}
			}
			FCWCausalOfferProposal ExtortProp;
			ExtortProp.Label = TEXT("施压：拿把柄逼交关键钥匙或权限");
			ExtortProp.Intent = ECWSocialIntent::IntimidateOrExtort;
			ExtortProp.ChipIDs = { LeverageItem };
			ExtortProp.OptionalTargetID = KeyTarget;
			AddUniqueProposal(ExtortProp);
		}
	}

	// 6. 敌对竞争者 / 走私放行 (HostileRival / UnlockAccess)
	if (bIsHostileRival || (bCanUnlock && !bCanEnforce && !bCanAnalyze && !bIsBlackmailTarget))
	{
		const FName GateTarget = GateTargets.Num() > 0 ? GateTargets[0] : FName(TEXT("None"));
		const FName HighSealItem = FindFirstItemMatchingAll(ECWCausalProperty::HighValue, ECWCausalProperty::OfficialSeal);
		if (!HighSealItem.IsNone() && GateTarget != FName(TEXT("None")))
		{
			FCWCausalOfferProposal RealDeal;
			RealDeal.Label = FString::Printf(TEXT("成交：以 %s 换 %s 放行"), *ResolveDisplay(HighSealItem), *ResolveDisplay(GateTarget));
			RealDeal.Intent = ECWSocialIntent::TradeOrOffer;
			RealDeal.ChipIDs = { HighSealItem };
			RealDeal.OptionalTargetID = GateTarget;
			AddUniqueProposal(RealDeal);
		}

		const FName DecoyItem = FindFirstItemWithProp(ECWCausalProperty::Decoy);
		if (!DecoyItem.IsNone() && GateTarget != FName(TEXT("None")))
		{
			FCWCausalOfferProposal DecoyScam;
			DecoyScam.Label = FString::Printf(TEXT("诈取：拿 %s 蒙混开启 %s"), *ResolveDisplay(DecoyItem), *ResolveDisplay(GateTarget));
			DecoyScam.Intent = ECWSocialIntent::TradeOrOffer;
			DecoyScam.ChipIDs = { DecoyItem };
			DecoyScam.OptionalTargetID = GateTarget;
			AddUniqueProposal(DecoyScam);
		}

		FName RivalRecord = FindFirstItemWithProp(ECWCausalProperty::SmugglingRecord);
		if (RivalRecord.IsNone())
		{
			for (const FName& F : KnownFactsAndBeliefs)
			{
				if (HasCausalProperty(F, ECWCausalProperty::SmugglingRecord))
				{
					RivalRecord = F;
					break;
				}
			}
		}
		if (!RivalRecord.IsNone() && SuspectNPCs.Num() > 0)
		{
			// 优先选择带执法职能的在场竞争对手（如裁判官）
			FName RivalTarget = SuspectNPCs[0];
			for (const FName& Cand : SuspectNPCs)
			{
				if (HasNPCCapability(Cand, ECWNPCCapability::EnforceLaw))
				{
					RivalTarget = Cand;
					break;
				}
			}
			FCWCausalOfferProposal ProvokeRival;
			ProvokeRival.Label = FString::Printf(TEXT("挑拨：把 %s 的调查风声拱火给对方"), *ResolveDisplay(RivalTarget));
			ProvokeRival.Intent = ECWSocialIntent::ExposeOrAccuse;
			ProvokeRival.ChipIDs = { RivalRecord };
			ProvokeRival.OptionalTargetID = RivalTarget;
			AddUniqueProposal(ProvokeRival);
		}
	}

	// 7. 跨场景兜底：若当前为未知/通用场景角色且背包持有高因果属性物证或货币，按最高关联筹码自动生成一条交涉主张
	if (OutProposals.Num() == 0)
	{
		FName BestChip = NAME_None;
		int32 BestScore = 0;
		for (const FName& Chip : AllChips)
		{
			const int32 S = EvaluateChipRelevanceForCapabilities(TargetNPCID, Chip, EffectiveRuleSet);
			if (S > BestScore)
			{
				BestScore = S;
				BestChip = Chip;
			}
		}
		if (!BestChip.IsNone() && BestScore > 0)
		{
			FCWCausalOfferProposal GenericProp;
			GenericProp.Label = FString::Printf(TEXT("交涉：出示 %s 试探对方态度"), *ResolveDisplay(BestChip));
			GenericProp.Intent = HasCausalProperty(BestChip, ECWCausalProperty::Currency)
				? ECWSocialIntent::TradeOrOffer
				: ECWSocialIntent::PersuadeOrNegotiate;
			GenericProp.ChipIDs = { BestChip };
			GenericProp.OptionalTargetID = CandidateTargets.Num() > 0 ? CandidateTargets[0] : FName(TEXT("None"));
			AddUniqueProposal(GenericProp);
		}
	}

	if (OutProposals.Num() > 3)
	{
		OutProposals.SetNum(3);
	}
}
