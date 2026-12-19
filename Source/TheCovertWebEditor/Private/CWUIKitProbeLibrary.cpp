// Copyright TheCovertWeb Project. All Rights Reserved.

#include "CWUIKitProbeLibrary.h"

#include "Core/CWProjectSettings.h"
#include "UI/CWUIKitMap.h"
#include "UI/CWUIKitRegistryDataAsset.h"

namespace
{
	const UCWUIKitRegistryDataAsset* Registry()
	{
		const UCWProjectSettings* Settings = UCWProjectSettings::Get();
		return Settings ? Settings->ResolveUIKitRegistry() : nullptr;
	}
}

bool UCWUIKitProbeLibrary::IsUIKitRegistryReady()
{
	const UCWUIKitRegistryDataAsset* Reg = Registry();
	return Reg && Reg->IsAliasTableReady();
}

int32 UCWUIKitProbeLibrary::GetAliasRowCount()
{
	const UCWUIKitRegistryDataAsset* Reg = Registry();
	return Reg ? Reg->GetAliasRowCount() : 0;
}

FName UCWUIKitProbeLibrary::ProbeAlias(const FString& Domain, FName Key)
{
	return CWUIKitMap::ResolveAlias(*Domain, Key);
}

FName UCWUIKitProbeLibrary::ProbeCrestForFaction(FName FactionId)
{
	return CWUIKitMap::CrestForFaction(FactionId);
}

FName UCWUIKitProbeLibrary::ProbeCrestForBadgeChar(const FString& BadgeChar)
{
	return CWUIKitMap::CrestForBadgeChar(BadgeChar);
}

FName UCWUIKitProbeLibrary::ProbeEmotionIcon(ECWEmotion Emotion)
{
	return CWUIKitMap::EmotionIcon(Emotion);
}

FName UCWUIKitProbeLibrary::ProbeParchmentForItem(FName ItemId)
{
	return CWUIKitMap::ParchmentForItem(ItemId);
}

FName UCWUIKitProbeLibrary::ProbeParchmentForTitle(const FString& Title)
{
	return CWUIKitMap::ParchmentForTitle(Title);
}

FName UCWUIKitProbeLibrary::ProbeLandmarkBadge(const FString& ZoneNameOrId)
{
	return CWUIKitMap::LandmarkBadge(ZoneNameOrId);
}

FName UCWUIKitProbeLibrary::ProbeAttributeIcon(const FString& AttrKey)
{
	const TCHAR KeyChar = AttrKey.IsEmpty() ? TEXT('\0') : AttrKey[0];
	return CWUIKitMap::AttributeIcon(KeyChar);
}

FName UCWUIKitProbeLibrary::ProbeSkillIcon(const FString& SkillKey)
{
	return CWUIKitMap::SkillIcon(SkillKey);
}

FName UCWUIKitProbeLibrary::ProbeVitalIcon(const FString& VitalKey)
{
	return CWUIKitMap::VitalIcon(VitalKey);
}
