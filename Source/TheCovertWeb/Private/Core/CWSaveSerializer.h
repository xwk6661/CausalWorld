// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Core/CWSaveManager.h"
#include "CWSaveSerializer.generated.h"

/** @brief 存档全状态 JSON 序列化与容灾恢复工具库 */
UCLASS()
class THECOVERTWEB_API UCWSaveSerializer : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	static bool SaveGame(UCWSaveManager* Manager, const FString& SlotName, ECWSaveSlotType SaveType, const FString& CustomDisplayName);
	static bool LoadGame(UCWSaveManager* Manager, const FString& SlotName);
};
