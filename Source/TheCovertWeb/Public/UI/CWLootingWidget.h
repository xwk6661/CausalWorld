// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/CWLootingViewModel.h"
#include "UI/CWUserWidget.h"
#include "CWLootingWidget.generated.h"

class UButton;
class UPanelWidget;
class UTextBlock;
class UVerticalBox;
class UWidget;
class UWidgetAnimation;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FCWLootingActionSignature,
	ECWLootingAction, Action,
	int32, Value);

UCLASS(Blueprintable, BlueprintType)
class THECOVERTWEB_API UCWLootingWidget : public UCWUserWidget
{
	GENERATED_BODY()

public:
	UCWLootingWidget(const FObjectInitializer& ObjectInitializer);

	virtual void NativeOnInitialized() override;
	void ApplyLootingViewModel(const FCWLootingViewModel& ViewModel);
	void ApplyPickpocketViewModel(const FCWPickpocketViewModel& ViewModel);

	UPROPERTY(BlueprintAssignable, Category = "CW|UI|Looting")
	FCWLootingActionSignature OnLootingAction;

protected:
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Looting", meta = (BindWidget))
	TObjectPtr<UPanelWidget> LootPanelContainer = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Looting", meta = (BindWidget))
	TObjectPtr<UTextBlock> LootTitleText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Looting", meta = (BindWidget))
	TObjectPtr<UTextBlock> LootEmptyText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Looting", meta = (BindWidget))
	TObjectPtr<UVerticalBox> LootListBox = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Looting", meta = (BindWidget))
	TObjectPtr<UButton> LootTakeAllButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Looting", meta = (BindWidget))
	TObjectPtr<UButton> LootCloseButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Pickpocket", meta = (BindWidget))
	TObjectPtr<UPanelWidget> PickpocketPanelContainer = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Pickpocket", meta = (BindWidget))
	TObjectPtr<UTextBlock> PickpocketTitleText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Pickpocket", meta = (BindWidget))
	TObjectPtr<UTextBlock> PickpocketStatsText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Pickpocket", meta = (BindWidget))
	TObjectPtr<UTextBlock> PickpocketEmptyText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Pickpocket", meta = (BindWidget))
	TObjectPtr<UTextBlock> PickpocketFooterText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Pickpocket", meta = (BindWidget))
	TObjectPtr<UVerticalBox> PickpocketListBox = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Pickpocket", meta = (BindWidget))
	TObjectPtr<UButton> StealTabButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Pickpocket", meta = (BindWidget))
	TObjectPtr<UButton> PlantTabButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Pickpocket", meta = (BindWidget))
	TObjectPtr<UButton> PickpocketCloseButton = nullptr;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "CW|UI|Looting", meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> Anim_OpenFade = nullptr;

private:
	static constexpr int32 MaxLootRows = 8;
	static constexpr int32 MaxPickpocketRows = 6;

	UFUNCTION() void HandleCloseClicked();
	UFUNCTION() void HandleTakeAllClicked();
	UFUNCTION() void HandleStealTabClicked();
	UFUNCTION() void HandlePlantTabClicked();

	UFUNCTION() void HandleLootRow0Clicked();
	UFUNCTION() void HandleLootRow1Clicked();
	UFUNCTION() void HandleLootRow2Clicked();
	UFUNCTION() void HandleLootRow3Clicked();
	UFUNCTION() void HandleLootRow4Clicked();
	UFUNCTION() void HandleLootRow5Clicked();
	UFUNCTION() void HandleLootRow6Clicked();
	UFUNCTION() void HandleLootRow7Clicked();

	UFUNCTION() void HandlePickpocketRow0Clicked();
	UFUNCTION() void HandlePickpocketRow1Clicked();
	UFUNCTION() void HandlePickpocketRow2Clicked();
	UFUNCTION() void HandlePickpocketRow3Clicked();
	UFUNCTION() void HandlePickpocketRow4Clicked();
	UFUNCTION() void HandlePickpocketRow5Clicked();

	void CollectRows();
	void UpdateOverallVisibility();
	void EmitLootRow(int32 RowIdx);
	void EmitPickpocketRow(int32 RowIdx);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> LootRowButtons;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> LootRowNameTexts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> LootRowActionTexts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> PickpocketRowButtons;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> PickpocketRowNameTexts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> PickpocketRowActionTexts;

	TArray<int32> LootRowSourceIndices;
	TArray<int32> PickpocketRowSourceIndices;
	bool bLootVisible = false;
	bool bPickpocketVisible = false;
	bool bWasAnyVisible = false;
	bool bCurrentPlantTab = false;
};
