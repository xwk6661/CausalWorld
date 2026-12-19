// Copyright TheCovertWeb Project. All Rights Reserved.

#include "Interaction/CWActionRuleSetDataAsset.h"
#include "Simulation/CWContentRegistrySubsystem.h"

bool UCWActionRuleSetDataAsset::IsVerbAllowed(ECWTwoBeatActionType Verb) const
{
	if (Verb == ECWTwoBeatActionType::None)
	{
		return true;
	}
	return AllowedVerbs.Contains(Verb);
}

UCWActionRuleSetDataAsset* UCWActionRuleSetDataAsset::CreateFromContentRegistry(UObject* Outer, FName InNPCID, const UObject* WorldContext)
{
	UCWActionRuleSetDataAsset* Asset = NewObject<UCWActionRuleSetDataAsset>(Outer ? Outer : GetTransientPackage());
	Asset->NPCID = InNPCID;
	Asset->AllowedVerbs.Add(ECWTwoBeatActionType::None);

	if (const UCWContentRegistrySubsystem* Registry = UCWContentRegistrySubsystem::Get(WorldContext ? WorldContext : Outer))
	{
		if (const FCWSceneNPCSpec* Spec = Registry->FindNPCSpec(InNPCID))
		{
			if (const UEnum* VerbEnum = StaticEnum<ECWTwoBeatActionType>())
			{
				for (const FName& VerbName : Spec->AllowedVerbs)
				{
					const int64 EnumValue = VerbEnum->GetValueByNameString(VerbName.ToString());
					if (EnumValue != INDEX_NONE)
					{
						Asset->AllowedVerbs.AddUnique(static_cast<ECWTwoBeatActionType>(EnumValue));
					}
				}
			}
			Asset->ValidTargets = Spec->ValidTargets;
			Asset->AllowedIntents = Spec->AllowedIntents;
			Asset->AcceptableChipTags = Spec->AcceptableChipTags;
			Asset->ItemOrServiceCoinCost = Spec->ItemOrServiceCoinCost;
			return Asset;
		}
	}

	// 未知 NPC 默认保底开放基础感知交互，防止阻断通用场景对话
	Asset->AllowedVerbs.Append({
		ECWTwoBeatActionType::TransferItem,
		ECWTwoBeatActionType::UpdateBelief
	});
	return Asset;
}
