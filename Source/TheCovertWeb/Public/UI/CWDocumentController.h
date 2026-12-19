#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UI/CWDocumentViewModel.h"
#include "CWDocumentController.generated.h"

class ACWHUD;
class UCWHUDRootWidget;

UCLASS()
class THECOVERTWEB_API UCWDocumentController : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(UCWHUDRootWidget* InView);
	void Refresh(ACWHUD* InHUD, bool bOpen);
	const FCWDocumentViewModel& GetViewModel() const { return ViewModel; }
	void RequestClose();

private:
	void BuildViewModel(ACWHUD* HUD, FCWDocumentViewModel& OutModel) const;

	UPROPERTY(Transient)
	TObjectPtr<UCWHUDRootWidget> View = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<ACWHUD> BoundHUD = nullptr;

	FCWDocumentViewModel ViewModel;
};
