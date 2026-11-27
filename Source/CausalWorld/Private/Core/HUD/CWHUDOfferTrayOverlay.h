// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CWHUDOfferTrayOverlay.generated.h"

class ACWHUD;
class ACWNPCCharacter;

/** @brief HUD 通用筹码组合盘提交与双向扒窃/栽赃模态 */
UCLASS()
class CAUSALWORLD_API UCWHUDOfferTrayOverlay : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	static void OpenPickpocketing(ACWHUD* HUD, ACWNPCCharacter* InNPC);
	static void ClosePickpocketing(ACWHUD* HUD);
	static void StealItem(ACWHUD* HUD, int32 ItemIndex);
	static void PlantItem(ACWHUD* HUD, int32 PlayerInvIndex);
	static void SubmitOfferTray(ACWHUD* HUD);
	static void DrawPickpocketingModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight);
};
