// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CWHUDDialogueOverlay.generated.h"

class ACWHUD;
class ACWNPCCharacter;

/** @brief HUD 对白模态窗口与三通道选项渲染交互器 */
UCLASS()
class CAUSALWORLD_API UCWHUDDialogueOverlay : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	static void OpenDialogue(ACWHUD* HUD, ACWNPCCharacter* InNPC);
	static void CloseDialogue(ACWHUD* HUD);
	static void ScrollDialogueOptions(ACWHUD* HUD, int32 Delta);
	static void ExecuteChannelOption(ACWHUD* HUD, int32 OptionIndex);
	static void DrawDialogueNegotiationModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight);
};
