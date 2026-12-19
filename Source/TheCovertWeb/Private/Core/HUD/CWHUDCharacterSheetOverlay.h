// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CWHUDCharacterSheetOverlay.generated.h"

class ACWHUD;

/**
 * @class UCWHUDCharacterSheetOverlay
 * @brief 独立商业级 RPG 角色属性、衍生技能、状态摘要与赏金档案面板渲染器 (快捷键 K)
 */
UCLASS()
class THECOVERTWEB_API UCWHUDCharacterSheetOverlay : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	static void ToggleCharacterSheet(ACWHUD* HUD);
	static void OpenCharacterSheet(ACWHUD* HUD);
	static void CloseCharacterSheet(ACWHUD* HUD);
};
