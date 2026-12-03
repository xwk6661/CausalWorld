// Copyright CausalWorld Project. All Rights Reserved.

#include "Interaction/CWActionRuleSetDataAsset.h"

bool UCWActionRuleSetDataAsset::IsVerbAllowed(ECWWorldVerb Verb) const
{
	if (Verb == ECWWorldVerb::None)
	{
		return true;
	}
	return AllowedVerbs.Contains(Verb);
}

UCWActionRuleSetDataAsset* UCWActionRuleSetDataAsset::CreateMirehavenDefaultRuleSet(UObject* Outer, FName InNPCID)
{
	UCWActionRuleSetDataAsset* Asset = NewObject<UCWActionRuleSetDataAsset>(Outer ? Outer : GetTransientPackage());
	Asset->NPCID = InNPCID;
	Asset->AllowedVerbs.Add(ECWWorldVerb::None);

	if (InNPCID == FName(TEXT("NPC_InquisitorVael")))
	{
		Asset->AllowedVerbs.Append({
			ECWWorldVerb::GrantAccess,
			ECWWorldVerb::TransferItem,
			ECWWorldVerb::InspectTarget,
			ECWWorldVerb::DispatchMove,
			ECWWorldVerb::EngageHostile,
			ECWWorldVerb::UpdateBelief
		});
		Asset->ValidTargets = {
			FName(TEXT("None")),
			FName(TEXT("NPC_AbbotCorvus")),
			FName(TEXT("NPC_ApothecaryNera")),
			FName(TEXT("NPC_CaravanMasterDorn")),
			FName(TEXT("Zone_ApothecaryCellar")),
			FName(TEXT("Zone_GreatHall")),
			FName(TEXT("Gate_StudyDoor")),
			FName(TEXT("Item_RoyalPass")),
			FName(TEXT("Item_FakePlagueNote"))
		};
	}
	else if (InNPCID == FName(TEXT("NPC_AbbotCorvus")))
	{
		Asset->AllowedVerbs.Append({
			ECWWorldVerb::GrantAccess,
			ECWWorldVerb::TransferItem,
			ECWWorldVerb::UpdateBelief
		});
		Asset->ValidTargets = {
			FName(TEXT("None")),
			FName(TEXT("Gate_BellTowerSecret")),
			FName(TEXT("Gate_StudyDoor")),
			FName(TEXT("Item_BellTowerKey")),
			FName(TEXT("Item_StudyKey"))
		};
	}
	else if (InNPCID == FName(TEXT("NPC_ApothecaryNera")))
	{
		Asset->AllowedVerbs.Append({
			ECWWorldVerb::GrantAccess,
			ECWWorldVerb::TransferItem,
			ECWWorldVerb::PerformService,
			ECWWorldVerb::DispatchMove,
			ECWWorldVerb::UpdateBelief
		});
		Asset->ValidTargets = {
			FName(TEXT("None")),
			FName(TEXT("Item_SedativeVial")),
			FName(TEXT("Item_AconiteResidue")),
			FName(TEXT("Item_FakePlagueNote")),
			FName(TEXT("Item_LockpickSet")),
			FName(TEXT("Item_ApothecaryNote")),
			FName(TEXT("Gate_CellarVent"))
		};
		Asset->ItemOrServiceCoinCost.Add(FName(TEXT("Item_LockpickSet")), 25);
		Asset->ItemOrServiceCoinCost.Add(FName(TEXT("Gate_CellarVent")), 15);
	}
	else if (InNPCID == FName(TEXT("NPC_CaravanMasterDorn")))
	{
		Asset->AllowedVerbs.Append({
			ECWWorldVerb::GrantAccess,
			ECWWorldVerb::TransferItem,
			ECWWorldVerb::ModifyRelation,
			ECWWorldVerb::EngageHostile,
			ECWWorldVerb::UpdateBelief
		});
		Asset->ValidTargets = {
			FName(TEXT("None")),
			FName(TEXT("Gate_StableExit")),
			FName(TEXT("Item_StableKey")),
			FName(TEXT("Item_CaravanGold")),
			FName(TEXT("NPC_InquisitorVael")),
			FName(TEXT("NPC_AbbotCorvus")),
			FName(TEXT("NPC_ApothecaryNera"))
		};
	}

	return Asset;
}
