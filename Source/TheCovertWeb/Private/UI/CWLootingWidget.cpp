// Copyright TheCovertWeb Project. All Rights Reserved.

#include "UI/CWLootingWidget.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

UCWLootingWidget::UCWLootingWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UCWLootingWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (LootCloseButton)
	{
		LootCloseButton->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleCloseClicked);
	}
	if (LootTakeAllButton)
	{
		LootTakeAllButton->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleTakeAllClicked);
	}
	if (PickpocketCloseButton)
	{
		PickpocketCloseButton->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleCloseClicked);
	}
	if (StealTabButton)
	{
		StealTabButton->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleStealTabClicked);
	}
	if (PlantTabButton)
	{
		PlantTabButton->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandlePlantTabClicked);
	}

	CollectRows();
}

void UCWLootingWidget::CollectRows()
{
	LootRowButtons.Reset();
	LootRowNameTexts.Reset();
	LootRowActionTexts.Reset();
	PickpocketRowButtons.Reset();
	PickpocketRowNameTexts.Reset();
	PickpocketRowActionTexts.Reset();
	if (!WidgetTree)
	{
		return;
	}

	auto FindWidget = [this](const FString& WidgetName) -> UWidget*
	{
		return WidgetTree->FindWidget(FName(*WidgetName));
	};

	for (int32 RowIdx = 0; RowIdx < MaxLootRows; ++RowIdx)
	{
		UButton* RowButton = Cast<UButton>(FindWidget(FString::Printf(TEXT("LootRow%d"), RowIdx)));
		if (!RowButton)
		{
			continue;
		}
		LootRowButtons.Add(RowButton);
		LootRowNameTexts.Add(Cast<UTextBlock>(FindWidget(FString::Printf(TEXT("LootRow%dName"), RowIdx))));
		LootRowActionTexts.Add(Cast<UTextBlock>(FindWidget(FString::Printf(TEXT("LootRow%dAction"), RowIdx))));
	}
	if (LootRowButtons.IsValidIndex(0)) { LootRowButtons[0]->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleLootRow0Clicked); }
	if (LootRowButtons.IsValidIndex(1)) { LootRowButtons[1]->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleLootRow1Clicked); }
	if (LootRowButtons.IsValidIndex(2)) { LootRowButtons[2]->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleLootRow2Clicked); }
	if (LootRowButtons.IsValidIndex(3)) { LootRowButtons[3]->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleLootRow3Clicked); }
	if (LootRowButtons.IsValidIndex(4)) { LootRowButtons[4]->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleLootRow4Clicked); }
	if (LootRowButtons.IsValidIndex(5)) { LootRowButtons[5]->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleLootRow5Clicked); }
	if (LootRowButtons.IsValidIndex(6)) { LootRowButtons[6]->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleLootRow6Clicked); }
	if (LootRowButtons.IsValidIndex(7)) { LootRowButtons[7]->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleLootRow7Clicked); }

	for (int32 RowIdx = 0; RowIdx < MaxPickpocketRows; ++RowIdx)
	{
		UButton* RowButton = Cast<UButton>(FindWidget(FString::Printf(TEXT("PickRow%d"), RowIdx)));
		if (!RowButton)
		{
			continue;
		}
		PickpocketRowButtons.Add(RowButton);
		PickpocketRowNameTexts.Add(Cast<UTextBlock>(FindWidget(FString::Printf(TEXT("PickRow%dName"), RowIdx))));
		PickpocketRowActionTexts.Add(Cast<UTextBlock>(FindWidget(FString::Printf(TEXT("PickRow%dAction"), RowIdx))));
	}
	if (PickpocketRowButtons.IsValidIndex(0)) { PickpocketRowButtons[0]->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandlePickpocketRow0Clicked); }
	if (PickpocketRowButtons.IsValidIndex(1)) { PickpocketRowButtons[1]->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandlePickpocketRow1Clicked); }
	if (PickpocketRowButtons.IsValidIndex(2)) { PickpocketRowButtons[2]->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandlePickpocketRow2Clicked); }
	if (PickpocketRowButtons.IsValidIndex(3)) { PickpocketRowButtons[3]->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandlePickpocketRow3Clicked); }
	if (PickpocketRowButtons.IsValidIndex(4)) { PickpocketRowButtons[4]->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandlePickpocketRow4Clicked); }
	if (PickpocketRowButtons.IsValidIndex(5)) { PickpocketRowButtons[5]->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandlePickpocketRow5Clicked); }
}

void UCWLootingWidget::UpdateOverallVisibility()
{
	const bool bAnyVisible = bLootVisible || bPickpocketVisible;
	SetVisibility(bAnyVisible ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (bAnyVisible && !bWasAnyVisible && Anim_OpenFade)
	{
		PlayAnimation(Anim_OpenFade);
	}
	bWasAnyVisible = bAnyVisible;
}

void UCWLootingWidget::ApplyLootingViewModel(const FCWLootingViewModel& ViewModel)
{
	bLootVisible = ViewModel.bVisible;
	if (LootPanelContainer)
	{
		LootPanelContainer->SetVisibility(bLootVisible
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
	}
	UpdateOverallVisibility();

	if (!bLootVisible)
	{
		return;
	}

	if (LootTitleText)
	{
		LootTitleText->SetText(ViewModel.TitleText);
	}
	if (LootEmptyText)
	{
		LootEmptyText->SetText(ViewModel.EmptyText);
		LootEmptyText->SetVisibility(ViewModel.bShowEmpty
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
	}

	LootRowSourceIndices.Reset();
	int32 VisibleIdx = 0;
	for (const FCWLootRowViewModel& Row : ViewModel.Rows)
	{
		if (!Row.bVisible)
		{
			continue;
		}
		if (!LootRowButtons.IsValidIndex(VisibleIdx))
		{
			break;
		}
		if (UTextBlock* NameText = LootRowNameTexts.IsValidIndex(VisibleIdx)
			? LootRowNameTexts[VisibleIdx].Get() : nullptr)
		{
			NameText->SetText(Row.NameText);
			NameText->SetColorAndOpacity(FSlateColor(Row.NameColor));
		}
		if (UTextBlock* ActionText = LootRowActionTexts.IsValidIndex(VisibleIdx)
			? LootRowActionTexts[VisibleIdx].Get() : nullptr)
		{
			ActionText->SetText(Row.ActionText);
			ActionText->SetColorAndOpacity(FSlateColor(Row.ActionColor));
		}
		LootRowButtons[VisibleIdx]->SetVisibility(ESlateVisibility::Visible);
		LootRowSourceIndices.Add(Row.SourceIndex);
		++VisibleIdx;
	}
	for (int32 RowIdx = VisibleIdx; RowIdx < LootRowButtons.Num(); ++RowIdx)
	{
		if (LootRowButtons[RowIdx])
		{
			LootRowButtons[RowIdx]->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

void UCWLootingWidget::ApplyPickpocketViewModel(const FCWPickpocketViewModel& ViewModel)
{
	bPickpocketVisible = ViewModel.bVisible;
	if (PickpocketPanelContainer)
	{
		PickpocketPanelContainer->SetVisibility(bPickpocketVisible
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
	}
	UpdateOverallVisibility();

	if (!bPickpocketVisible)
	{
		return;
	}

	bCurrentPlantTab = ViewModel.bPlantTab;
	if (PickpocketTitleText)
	{
		PickpocketTitleText->SetText(ViewModel.TitleText);
	}
	if (PickpocketStatsText)
	{
		PickpocketStatsText->SetText(ViewModel.StatsText);
	}
	if (PickpocketEmptyText)
	{
		PickpocketEmptyText->SetText(ViewModel.EmptyText);
		PickpocketEmptyText->SetVisibility(ViewModel.bShowEmpty
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
	}
	if (PickpocketFooterText)
	{
		PickpocketFooterText->SetText(ViewModel.FooterText);
	}

	const TArray<FCWPickpocketRowViewModel>& ActiveRows = ViewModel.bPlantTab
		? ViewModel.PlantRows
		: ViewModel.StealRows;

	PickpocketRowSourceIndices.Reset();
	int32 VisibleIdx = 0;
	for (const FCWPickpocketRowViewModel& Row : ActiveRows)
	{
		if (!Row.bVisible)
		{
			continue;
		}
		if (!PickpocketRowButtons.IsValidIndex(VisibleIdx))
		{
			break;
		}
		if (UTextBlock* NameText = PickpocketRowNameTexts.IsValidIndex(VisibleIdx)
			? PickpocketRowNameTexts[VisibleIdx].Get() : nullptr)
		{
			NameText->SetText(Row.NameText);
		}
		if (UTextBlock* ActionText = PickpocketRowActionTexts.IsValidIndex(VisibleIdx)
			? PickpocketRowActionTexts[VisibleIdx].Get() : nullptr)
		{
			ActionText->SetText(Row.ActionText);
			ActionText->SetColorAndOpacity(FSlateColor(Row.ActionColor));
		}
		PickpocketRowButtons[VisibleIdx]->SetVisibility(ESlateVisibility::Visible);
		PickpocketRowSourceIndices.Add(Row.SourceIndex);
		++VisibleIdx;
	}
	for (int32 RowIdx = VisibleIdx; RowIdx < PickpocketRowButtons.Num(); ++RowIdx)
	{
		if (PickpocketRowButtons[RowIdx])
		{
			PickpocketRowButtons[RowIdx]->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

void UCWLootingWidget::EmitLootRow(int32 RowIdx)
{
	if (LootRowSourceIndices.IsValidIndex(RowIdx))
	{
		OnLootingAction.Broadcast(ECWLootingAction::LootRow, LootRowSourceIndices[RowIdx]);
	}
}

void UCWLootingWidget::EmitPickpocketRow(int32 RowIdx)
{
	if (PickpocketRowSourceIndices.IsValidIndex(RowIdx))
	{
		OnLootingAction.Broadcast(
			bCurrentPlantTab ? ECWLootingAction::PlantRow : ECWLootingAction::StealRow,
			PickpocketRowSourceIndices[RowIdx]);
	}
}

void UCWLootingWidget::HandleCloseClicked() { OnLootingAction.Broadcast(ECWLootingAction::Close, 0); }
void UCWLootingWidget::HandleTakeAllClicked() { OnLootingAction.Broadcast(ECWLootingAction::TakeAll, 0); }
void UCWLootingWidget::HandleStealTabClicked() { OnLootingAction.Broadcast(ECWLootingAction::SelectStealTab, 0); }
void UCWLootingWidget::HandlePlantTabClicked() { OnLootingAction.Broadcast(ECWLootingAction::SelectPlantTab, 0); }

void UCWLootingWidget::HandleLootRow0Clicked() { EmitLootRow(0); }
void UCWLootingWidget::HandleLootRow1Clicked() { EmitLootRow(1); }
void UCWLootingWidget::HandleLootRow2Clicked() { EmitLootRow(2); }
void UCWLootingWidget::HandleLootRow3Clicked() { EmitLootRow(3); }
void UCWLootingWidget::HandleLootRow4Clicked() { EmitLootRow(4); }
void UCWLootingWidget::HandleLootRow5Clicked() { EmitLootRow(5); }
void UCWLootingWidget::HandleLootRow6Clicked() { EmitLootRow(6); }
void UCWLootingWidget::HandleLootRow7Clicked() { EmitLootRow(7); }

void UCWLootingWidget::HandlePickpocketRow0Clicked() { EmitPickpocketRow(0); }
void UCWLootingWidget::HandlePickpocketRow1Clicked() { EmitPickpocketRow(1); }
void UCWLootingWidget::HandlePickpocketRow2Clicked() { EmitPickpocketRow(2); }
void UCWLootingWidget::HandlePickpocketRow3Clicked() { EmitPickpocketRow(3); }
void UCWLootingWidget::HandlePickpocketRow4Clicked() { EmitPickpocketRow(4); }
void UCWLootingWidget::HandlePickpocketRow5Clicked() { EmitPickpocketRow(5); }
