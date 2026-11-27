// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CWHUDCompassRenderer.generated.h"

class ACWHUD;
class ACWNPCCharacter;

/** @brief HUD 顶部罗盘、准星、情势简报、战斗条与浮动通知渲染器 */
UCLASS()
class CAUSALWORLD_API UCWHUDCompassRenderer : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	static void DrawCompassBar(ACWHUD* HUD, float CenterX, float TopY, float CameraYaw, const FVector& PawnLoc);
	static void DrawCrosshair(ACWHUD* HUD, float CenterX, float CenterY);
	static void DrawInteractionPrompt(ACWHUD* HUD, float CenterX, float CenterY);
	static void DrawControlsHelp(ACWHUD* HUD, float ScreenWidth, float ScreenHeight);
	static void DrawSituationWidget(ACWHUD* HUD, float ScreenWidth, float ScreenHeight);
	static void AddFloatingDamage(ACWHUD* HUD, float InDamage, bool bInCrit, const FVector& InWorldLoc);
	static void DrawCombatHUD(ACWHUD* HUD, float ScreenWidth, float ScreenHeight);
	static void ShowNotification(ACWHUD* HUD, const FString& Message, FLinearColor Color, float Duration);
	static void DrawNotifications(ACWHUD* HUD, float CenterX, float TopY);
	static void DrawStealthReticle(ACWHUD* HUD, float CenterX, float CenterY);
};
