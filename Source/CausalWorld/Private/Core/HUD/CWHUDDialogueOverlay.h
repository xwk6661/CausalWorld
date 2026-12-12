// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dialogue/CWDialogueTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CWHUDDialogueOverlay.generated.h"

class ACWHUD;
class ACWNPCCharacter;
class ACWInteractableActor;
class UCWDialogueSession;

/** @brief HUD 对白模态窗口与三通道选项渲染交互器 */
UCLASS()
class CAUSALWORLD_API UCWHUDDialogueOverlay : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	static void OpenDialogue(ACWHUD* HUD, ACWNPCCharacter* InNPC);
	static void OpenInteractableDialogue(ACWHUD* HUD, ACWInteractableActor* InInteractable);
	static void CloseDialogue(ACWHUD* HUD);
	static void ScrollDialogueOptions(ACWHUD* HUD, int32 Delta);
	static void ExecuteChannelOption(ACWHUD* HUD, int32 OptionIndex);
	static void DrawDialogueNegotiationModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight);

	/** @brief 供 UMG 渲染层复用的统一选项排序（与 Canvas 路径同源）。 */
	static void GetOrderedExecutableChoices(
		UCWDialogueSession* Session,
		TArray<FCWDialogueChoice>& OutChoices,
		TArray<int32>& OutSessionIndices,
		TArray<int32>& OutTiers,
		TArray<bool>& OutVisitedTopics);

	/** @brief 重算场景交互实体的动态动作列表（供 UMG 每帧刷新复用）。 */
	static void RefreshSceneDialogueOptions(ACWHUD* HUD);

private:
	static void RebuildSceneInteractableOptions(ACWHUD* HUD);
	static void ExecuteSceneInteractableOption(ACWHUD* HUD, int32 OptionIndex);
};
