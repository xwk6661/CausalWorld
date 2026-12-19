// Copyright TheCovertWeb Project. All Rights Reserved.

#include "UI/CWUIKitMap.h"

#include "UI/CWUIKitRegistryDataAsset.h"
#include "Core/CWProjectSettings.h"

namespace
{
	/** @brief 取 UI 素材语义注册表；未配置时返回 nullptr（调用方退回内置兜底常量） */
	const UCWUIKitRegistryDataAsset* GetUIKitRegistry()
	{
		if (const UCWProjectSettings* Settings = UCWProjectSettings::Get())
		{
			return Settings->ResolveUIKitRegistry();
		}
		return nullptr;
	}
}

namespace CWUIKitMap
{
	FName ResolveAlias(const TCHAR* Domain, FName Key)
	{
		if (!Domain || Key.IsNone())
		{
			return NAME_None;
		}
		const UCWUIKitRegistryDataAsset* Registry = GetUIKitRegistry();
		return Registry ? Registry->ResolveAlias(FName(Domain), Key) : NAME_None;
	}

	FName ResolveKeyword(const TCHAR* Domain, const FString& Text)
	{
		if (!Domain || Text.IsEmpty())
		{
			return NAME_None;
		}
		const UCWUIKitRegistryDataAsset* Registry = GetUIKitRegistry();
		return Registry ? Registry->ResolveKeyword(FName(Domain), Text) : NAME_None;
	}
}
