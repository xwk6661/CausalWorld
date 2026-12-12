// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CWHUDLootingOverlay.generated.h"

class ACWHUD;
class ACWNPCCharacter;
class ACWInteractableActor;

/** @brief HUD 亡者遗体与宝箱多物品容器搜刮面板 */
UCLASS()
class CAUSALWORLD_API UCWHUDLootingOverlay : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	static void OpenLooting(ACWHUD* HUD, ACWNPCCharacter* InNPC);
	static void OpenInteractableLooting(ACWHUD* HUD, ACWInteractableActor* InInteractable);
	static void CloseLooting(ACWHUD* HUD);
	static void LootItem(ACWHUD* HUD, int32 ItemIndex);
	static void LootAllItems(ACWHUD* HUD);
	static void DrawLootingModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight);

	/** @brief 供 UMG 渲染层复用的搜刮目标解析（标题/空态/容器 ID）。 */
	static bool GetLootingTargetInfo(ACWHUD* HUD, FName& OutContainerID, FString& OutHeaderTitle,
		FString& OutEmptyMsg, bool& bOutIsInteractable);

	/** @brief 活体双向顺手牵羊 / 潜行栽赃弹窗 */
	static void OpenPickpocketing(ACWHUD* HUD, ACWNPCCharacter* InNPC);
	static void ClosePickpocketing(ACWHUD* HUD);
	static void StealItem(ACWHUD* HUD, int32 ItemIndex);
	static void PlantItem(ACWHUD* HUD, int32 PlayerInvIndex);
	static void DrawPickpocketingModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight);
};
