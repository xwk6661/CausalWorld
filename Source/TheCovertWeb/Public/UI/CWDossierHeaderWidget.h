// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/CWUserWidget.h"
#include "CWDossierHeaderWidget.generated.h"

class UButton;
class UImage;
class UTextBlock;

UENUM(BlueprintType)
enum class ECWDossierTab : uint8
{
	Inventory,
	Character
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FCWDossierTabSelectedSignature,
	ECWDossierTab, SelectedTab);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCWDossierCloseSignature);

/**
 * Shared top navigation bar for peer-level full-screen Dossier pages
 * (WBP_CWInventoryScreen and WBP_CWCharacterSheet).
 */
UCLASS(Blueprintable, BlueprintType)
class THECOVERTWEB_API UCWDossierHeaderWidget : public UCWUserWidget
{
	GENERATED_BODY()

public:
	UCWDossierHeaderWidget(const FObjectInitializer& ObjectInitializer);

	virtual void NativeOnInitialized() override;

	UFUNCTION(BlueprintCallable, Category = "CW|UI|Dossier")
	void ApplyHeader(const FText& BrandTitle, ECWDossierTab ActiveTab,
		const FText& StatusText, const FLinearColor& StatusColor,
		const FText& CloseLabel = FText::GetEmpty());

	UPROPERTY(BlueprintAssignable, Category = "CW|UI|Dossier")
	FCWDossierTabSelectedSignature OnTabSelected;

	UPROPERTY(BlueprintAssignable, Category = "CW|UI|Dossier")
	FCWDossierCloseSignature OnCloseClicked;

protected:
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Dossier", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> BrandHeaderText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Dossier", meta = (BindWidget))
	TObjectPtr<UButton> InventoryTabButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Dossier", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> InventoryTabText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Dossier", meta = (BindWidgetOptional))
	TObjectPtr<UImage> InventoryTabUnderline = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Dossier", meta = (BindWidget))
	TObjectPtr<UButton> CharacterTabButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Dossier", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CharacterTabText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Dossier", meta = (BindWidgetOptional))
	TObjectPtr<UImage> CharacterTabUnderline = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Dossier", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusSummaryText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Dossier", meta = (BindWidget))
	TObjectPtr<UButton> CloseButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Dossier", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CloseButtonText = nullptr;

private:
	UFUNCTION() void HandleInventoryTabClicked();
	UFUNCTION() void HandleCharacterTabClicked();
	UFUNCTION() void HandleCloseButtonClicked();
};
