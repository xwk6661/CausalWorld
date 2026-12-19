#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UI/CWPauseMenuViewModel.h"
#include "CWPauseMenuController.generated.h"

class ACWHUD;
class UCWHUDRootWidget;

UCLASS()
class THECOVERTWEB_API UCWPauseMenuController : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(UCWHUDRootWidget* InView);
	void Refresh(ACWHUD* InHUD, bool bOpen);
	const FCWPauseMenuViewModel& GetViewModel() const { return ViewModel; }

	void Dispatch(ECWPauseMenuAction Action, int32 Value);

private:
	void BuildViewModel(ACWHUD* HUD, bool bOpen, FCWPauseMenuViewModel& OutModel) const;
	void BuildSaveRows(ACWHUD* HUD, bool bLoadPage, TArray<FCWSaveSlotRowViewModel>& OutRows) const;

	UPROPERTY(Transient)
	TObjectPtr<UCWHUDRootWidget> View = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<ACWHUD> BoundHUD = nullptr;

	FCWPauseMenuViewModel ViewModel;
};
