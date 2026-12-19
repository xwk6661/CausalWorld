#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UI/CWLootingViewModel.h"
#include "CWLootingController.generated.h"

class ACWHUD;
class UCWHUDRootWidget;

UCLASS()
class THECOVERTWEB_API UCWLootingController : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(UCWHUDRootWidget* InView);
	void Refresh(ACWHUD* InHUD, bool bLootingOpen, bool bPickpocketOpen);

	const FCWLootingViewModel& GetLootingViewModel() const { return LootingViewModel; }
	const FCWPickpocketViewModel& GetPickpocketViewModel() const { return PickpocketViewModel; }

	void RequestCloseLooting();
	void RequestClosePickpocket();
	void RequestTakeAll();
	void RequestLootRow(int32 SourceIndex);
	void RequestPickpocketTab(bool bPlant);
	void RequestStealRow(int32 SourceIndex);
	void RequestPlantRow(int32 SourceIndex);

private:
	void BuildLootingViewModel(ACWHUD* HUD, FCWLootingViewModel& OutModel) const;
	void BuildPickpocketViewModel(ACWHUD* HUD, FCWPickpocketViewModel& OutModel) const;

	UPROPERTY(Transient)
	TObjectPtr<UCWHUDRootWidget> View = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<ACWHUD> BoundHUD = nullptr;

	FCWLootingViewModel LootingViewModel;
	FCWPickpocketViewModel PickpocketViewModel;
};
