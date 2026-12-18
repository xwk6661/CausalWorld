#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "UI/CWInventoryViewModel.h"
#include "UI/CWUserWidget.h"
#include "CWInventoryScreenWidget.generated.h"

class UButton;
class UImage;
class UTextBlock;
class UUniformGridPanel;
class UCWInventorySlotWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FCWInventoryActionSignature,
	ECWInventoryAction, Action,
	int32, Value);

UCLASS(Blueprintable, BlueprintType)
class CAUSALWORLD_API UCWInventoryScreenWidget : public UCWUserWidget
{
	GENERATED_BODY()

public:
	UCWInventoryScreenWidget(const FObjectInitializer& ObjectInitializer);

	virtual void NativeOnInitialized() override;
	void ApplyViewModel(const FCWInventoryScreenViewModel& ViewModel);

	UPROPERTY(BlueprintAssignable, Category = "CW|UI|Inventory")
	FCWInventoryActionSignature OnInventoryAction;

protected:
	UFUNCTION() void HandleCloseClicked();
	UFUNCTION() void HandleCharacterTabClicked();
	UFUNCTION() void HandleFilter0Clicked();
	UFUNCTION() void HandleFilter1Clicked();
	UFUNCTION() void HandleFilter2Clicked();
	UFUNCTION() void HandleFilter3Clicked();
	UFUNCTION() void HandleFilter4Clicked();
	UFUNCTION() void HandleSlotClicked(int32 SourceIndex);
	UFUNCTION() void HandleUseClicked();
	UFUNCTION() void HandleDropClicked();

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UButton> CharTabButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UButton> CloseButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UTextBlock> CloseButtonText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UTextBlock> WealthText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UButton> FilterButton0 = nullptr;
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UButton> FilterButton1 = nullptr;
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UButton> FilterButton2 = nullptr;
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UButton> FilterButton3 = nullptr;
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UButton> FilterButton4 = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UTextBlock> FilterText0 = nullptr;
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UTextBlock> FilterText1 = nullptr;
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UTextBlock> FilterText2 = nullptr;
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UTextBlock> FilterText3 = nullptr;
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UTextBlock> FilterText4 = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UUniformGridPanel> SlotGrid = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UImage> InspectorIcon = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UTextBlock> InspectorName = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UTextBlock> InspectorMeta = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UTextBlock> InspectorStolen = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UTextBlock> InspectorStats = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UTextBlock> InspectorDescTitle = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UTextBlock> InspectorDesc = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UButton> UseButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UTextBlock> UseButtonText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UButton> DropButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Inventory", meta = (BindWidget))
	TObjectPtr<UTextBlock> DropButtonText = nullptr;

private:
	void EmitAction(ECWInventoryAction Action, int32 Value);
	void ApplyIcon(UImage* Image, FName AssetId, const FSlateBrush& DefaultBrush,
		ESlateVisibility DefaultVisibility, bool bHasDefaultBrush) const;

	TArray<TObjectPtr<UCWInventorySlotWidget>> SlotWidgets;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> FilterButtons;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> FilterTexts;

	UPROPERTY(Transient)
	FSlateBrush DefaultInspectorIconBrush;

	ESlateVisibility DefaultInspectorIconVisibility = ESlateVisibility::Collapsed;
	bool bInspectorIconCached = false;
};
