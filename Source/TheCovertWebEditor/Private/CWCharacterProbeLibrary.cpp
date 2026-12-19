// Copyright TheCovertWeb Project. All Rights Reserved.

#include "CWCharacterProbeLibrary.h"

#include "Character/CWGestureLibraryDataAsset.h"
#include "Character/CWNPCVisualProfileDataAsset.h"
#include "Core/CWProjectSettings.h"

bool UCWCharacterProbeLibrary::IsGestureLibraryReady()
{
	const UCWProjectSettings* Settings = UCWProjectSettings::Get();
	const UCWGestureLibraryDataAsset* Lib = Settings ? Settings->ResolveGestureLibrary() : nullptr;
	return Lib && Lib->IsTableReady();
}

int32 UCWCharacterProbeLibrary::GetGestureRowCount()
{
	const UCWProjectSettings* Settings = UCWProjectSettings::Get();
	const UCWGestureLibraryDataAsset* Lib = Settings ? Settings->ResolveGestureLibrary() : nullptr;
	return Lib ? Lib->GetRowCount() : 0;
}

FString UCWCharacterProbeLibrary::ResolveGesture(const FString& GestureName)
{
	const UCWProjectSettings* Settings = UCWProjectSettings::Get();
	const UCWGestureLibraryDataAsset* Lib = Settings ? Settings->ResolveGestureLibrary() : nullptr;
	if (!Lib)
	{
		return FString();
	}

	const FCWGestureRow* Row = Lib->FindForLegacyName(GestureName.ToLower());
	if (!Row)
	{
		return FString();
	}
	UAnimSequence* Anim = Row->Anim.LoadSynchronous();
	if (!Anim)
	{
		return FString();
	}
	return FString::Printf(TEXT("%s|%s"), *Anim->GetName(), Row->bFullBodyByDefault ? TEXT("1") : TEXT("0"));
}

bool UCWCharacterProbeLibrary::IsNPCVisualProfileReady()
{
	const UCWProjectSettings* Settings = UCWProjectSettings::Get();
	const UCWNPCVisualProfileDataAsset* Reg = Settings ? Settings->ResolveNPCVisualProfile() : nullptr;
	return Reg && Reg->IsTableReady();
}

FString UCWCharacterProbeLibrary::ResolveNPCProfileMesh(const FString& Archetype)
{
	const UCWProjectSettings* Settings = UCWProjectSettings::Get();
	const UCWNPCVisualProfileDataAsset* Reg = Settings ? Settings->ResolveNPCVisualProfile() : nullptr;
	if (!Reg)
	{
		return FString();
	}
	const FCWNPCVisualProfileRow* Row = Reg->FindProfile(FName(*Archetype));
	if (!Row || Row->SkeletalMesh.IsNull())
	{
		return FString();
	}
	USkeletalMesh* Mesh = Row->SkeletalMesh.LoadSynchronous();
	return Mesh ? Mesh->GetName() : FString();
}
