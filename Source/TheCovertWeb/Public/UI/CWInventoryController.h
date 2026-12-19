#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UI/CWInventoryViewModel.h"
#include "CWInventoryController.generated.h"

class ACWHUD;
class UCWInventoryScreenWidget;

UCLASS()
class THECOVERTWEB_API UCWInventoryController : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(UCWInventoryScreenWidget* InView);
	void Refresh(ACWHUD* InHUD);
	const FCWInventoryScreenViewModel& GetViewModel() const { return ViewModel; }
	void RequestAction(ECWInventoryAction Action, int32 Value);

private:
	UFUNCTION()
	void HandleViewAction(ECWInventoryAction Action, int32 Value);

	void DispatchAction(ECWInventoryAction Action, int32 Value);

	UPROPERTY(Transient)
	TObjectPtr<UCWInventoryScreenWidget> View = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<ACWHUD> BoundHUD = nullptr;

	FCWInventoryScreenViewModel ViewModel;
};
