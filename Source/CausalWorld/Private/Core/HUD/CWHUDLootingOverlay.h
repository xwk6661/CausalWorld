// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CWHUDLootingOverlay.generated.h"

class ACWHUD;
class ACWNPCCharacter;

/** @brief HUD 亡者遗体搜刮战利品面板 */
UCLASS()
class CAUSALWORLD_API UCWHUDLootingOverlay : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	static void OpenLooting(ACWHUD* HUD, ACWNPCCharacter* InNPC);
	static void CloseLooting(ACWHUD* HUD);
	static void LootItem(ACWHUD* HUD, int32 ItemIndex);
	static void LootAllItems(ACWHUD* HUD);
	static void DrawLootingModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight);
};
