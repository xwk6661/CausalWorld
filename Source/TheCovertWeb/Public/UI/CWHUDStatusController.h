// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UI/CWHUDStatusViewModel.h"
#include "CWHUDStatusController.generated.h"

class ACWHUD;

UCLASS()
class THECOVERTWEB_API UCWHUDStatusController : public UObject
{
	GENERATED_BODY()

public:
	void Refresh(
		ACWHUD* InHUD,
		float ViewW,
		float ViewH,
		float UIScale,
		bool bAdvanceLife);
	const FCWHUDStatusViewModel& GetViewModel() const { return ViewModel; }

private:
	void BuildCompass(ACWHUD* HUD, FCWCompassSurfaceViewModel& OutModel) const;
	void BuildStealth(ACWHUD* HUD, FCWStealthSurfaceViewModel& OutModel) const;
	void BuildPrompt(
		ACWHUD* HUD, float ViewW, float ViewH, float UIScale,
		FCWPromptSurfaceViewModel& OutModel);
	void BuildSituation(ACWHUD* HUD, FCWHUDSituationViewModel& OutModel) const;
	void BuildCombat(ACWHUD* HUD, float DeltaSeconds, FCWHUDCombatViewModel& OutModel) const;
	void BuildEnemyBar(ACWHUD* HUD, FCWHUDEnemyBarViewModel& OutModel) const;
	void BuildLockOn(ACWHUD* HUD, FCWHUDLockOnViewModel& OutModel) const;
	void BuildFloatingDamages(
		ACWHUD* HUD, float UIScale, float DeltaSeconds, bool bAdvanceLife,
		TArray<FCWHUDFloatingDamageViewModel>& OutModels);
	void BuildBarks(
		ACWHUD* HUD, float ViewW, float ViewH, float UIScale, float DeltaSeconds,
		bool bAdvanceLife, TArray<FCWHUDBarkPlacementViewModel>& OutModels);
	void BuildNotifications(
		ACWHUD* HUD, float DeltaSeconds, TArray<FCWHUDNotificationViewModel>& OutModels);

	UPROPERTY(Transient)
	TObjectPtr<ACWHUD> BoundHUD = nullptr;

	FCWHUDStatusViewModel ViewModel;
};
