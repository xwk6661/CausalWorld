#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UI/CWDialogueViewModel.h"
#include "CWDialogueController.generated.h"

class ACWHUD;
class UCWDialogueWidget;

UCLASS()
class THECOVERTWEB_API UCWDialogueController : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(UCWDialogueWidget* InView);
	void Refresh(ACWHUD* InHUD, bool bOpen, float InUIScale);
	const FCWDialogueViewModel& GetViewModel() const { return ViewModel; }
	void RequestAction(ECWDialogueAction Action, int32 Value);

private:
	UFUNCTION()
	void HandleViewAction(ECWDialogueAction Action, int32 Value);

	void BuildPresentationModel(
		ACWHUD* HUD,
		bool bOpen,
		float UIScale,
		float DeltaSeconds,
		FCWDialogueViewModel& OutModel);
	void DispatchAction(ECWDialogueAction Action, int32 Value);

	UPROPERTY(Transient)
	TObjectPtr<UCWDialogueWidget> View = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<ACWHUD> BoundHUD = nullptr;

	FCWDialogueViewModel ViewModel;
	bool bLastOpen = false;
	float LastUIScale = 1.0f;
};
