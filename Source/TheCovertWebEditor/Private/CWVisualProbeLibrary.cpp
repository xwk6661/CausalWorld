// Copyright TheCovertWeb Project. All Rights Reserved.

#include "CWVisualProbeLibrary.h"

#include "Core/CWProjectSettings.h"
#include "Interaction/CWInteractableVisualDataAsset.h"
#include "Inventory/CWItemVisualDataAsset.h"

namespace
{
	const UCWInteractableVisualDataAsset* InteractableRegistry()
	{
		const UCWProjectSettings* Settings = UCWProjectSettings::Get();
		return Settings ? Settings->ResolveInteractableVisual() : nullptr;
	}

	const UCWItemVisualDataAsset* ItemRegistry()
	{
		const UCWProjectSettings* Settings = UCWProjectSettings::Get();
		return Settings ? Settings->ResolveItemVisual() : nullptr;
	}
}

bool UCWVisualProbeLibrary::IsInteractableVisualReady()
{
	const UCWInteractableVisualDataAsset* Reg = InteractableRegistry();
	return Reg && Reg->IsTableReady();
}

bool UCWVisualProbeLibrary::IsItemVisualReady()
{
	const UCWItemVisualDataAsset* Reg = ItemRegistry();
	return Reg && Reg->IsTableReady();
}

int32 UCWVisualProbeLibrary::GetInteractableRowCount()
{
	const UCWInteractableVisualDataAsset* Reg = InteractableRegistry();
	return Reg ? Reg->GetRowCount() : 0;
}

int32 UCWVisualProbeLibrary::GetItemRowCount()
{
	const UCWItemVisualDataAsset* Reg = ItemRegistry();
	return Reg ? Reg->GetRowCount() : 0;
}

TArray<FCWVisualPartSpec> UCWVisualProbeLibrary::GetInteractableParts(const FString& TypeName)
{
	TArray<FCWVisualPartSpec> Out;
	const UCWInteractableVisualDataAsset* Reg = InteractableRegistry();
	if (Reg)
	{
		if (const FCWInteractableVisualRow* Row = Reg->FindRow(FName(*TypeName)))
		{
			Out = Row->Parts;
		}
	}
	return Out;
}

TArray<FCWVisualPartSpec> UCWVisualProbeLibrary::GetItemParts(const FString& ProfileName)
{
	TArray<FCWVisualPartSpec> Out;
	const UCWItemVisualDataAsset* Reg = ItemRegistry();
	if (Reg)
	{
		if (const FCWItemVisualRow* Row = Reg->FindProfileByName(FName(*ProfileName)))
		{
			Out = Row->Parts;
		}
	}
	return Out;
}

FString UCWVisualProbeLibrary::ResolveItemProfileName(const FString& ItemId)
{
	const UCWItemVisualDataAsset* Reg = ItemRegistry();
	if (!Reg)
	{
		return FString();
	}
	if (const FCWItemVisualRow* Row = Reg->FindProfileForItemId(ItemId))
	{
		return Row->MatchKeywords.Num() > 0 ? Row->MatchKeywords[0] : FString(TEXT("Default"));
	}
	const FCWItemVisualRow* Default = Reg->FindDefaultProfile();
	if (Default && Default->MatchKeywords.Num() == 0)
	{
		return FString(TEXT("Default"));
	}
	return FString();
}
