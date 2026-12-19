#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "UI/CWDocumentViewModel.h"
#include "UI/CWUserWidget.h"
#include "CWDocumentReaderWidget.generated.h"

class UButton;
class UImage;
class UScrollBox;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FCWDocumentActionSignature,
	ECWDocumentAction, Action);

UCLASS(Blueprintable, BlueprintType)
class THECOVERTWEB_API UCWDocumentReaderWidget : public UCWUserWidget
{
	GENERATED_BODY()

public:
	UCWDocumentReaderWidget(const FObjectInitializer& ObjectInitializer);

	virtual void NativeOnInitialized() override;
	void ApplyViewModel(const FCWDocumentViewModel& ViewModel);

	UPROPERTY(BlueprintAssignable, Category = "CW|UI|Document")
	FCWDocumentActionSignature OnDocumentAction;

protected:
	UFUNCTION()
	void HandleCloseClicked();

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Document", meta = (BindWidget))
	TObjectPtr<UTextBlock> TitleText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Document", meta = (BindWidget))
	TObjectPtr<UTextBlock> ThreatText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Document", meta = (BindWidget))
	TObjectPtr<UTextBlock> BodyText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Document", meta = (BindWidget))
	TObjectPtr<UTextBlock> CloseButtonText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Document", meta = (BindWidget))
	TObjectPtr<UButton> CloseButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Document", meta = (BindWidget))
	TObjectPtr<UImage> ParchmentImage = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Document", meta = (BindWidget))
	TObjectPtr<UScrollBox> DocumentScroll = nullptr;

private:
	void ApplyParchment(FName AssetId) const;

	UPROPERTY(Transient)
	FSlateBrush DefaultParchmentBrush;

	ESlateVisibility DefaultParchmentVisibility = ESlateVisibility::Collapsed;
	bool bParchmentCached = false;
	FString LastTitle;
};
