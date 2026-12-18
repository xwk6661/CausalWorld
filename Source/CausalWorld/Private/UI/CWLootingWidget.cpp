// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWLootingWidget.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "UI/CWUITheme.h"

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

	FString Sig;
	for (const FCWLootRowViewModel& Row : ViewModel.Rows)
	{
		Sig += FString::Printf(TEXT("|%d:%s:%s"), Row.SourceIndex, *Row.NameText.ToString(), *Row.DetailText.ToString());
	}
	if (Sig == LastLootSignature || !LootListBox || !WidgetTree)
	{
		return;
	}
	LastLootSignature = Sig;
	LootRowSourceIndices.Reset();
	LootListBox->ClearChildren();

	const int32 Count = FMath::Min(ViewModel.Rows.Num(), MaxLootRows);
	for (int32 i = 0; i < Count; ++i)
	{
		const FCWLootRowViewModel& Row = ViewModel.Rows[i];
		if (!Row.bVisible)
		{
			continue;
		}
		const int32 BoundIdx = LootRowSourceIndices.Add(Row.SourceIndex);

		UButton* RowBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		RowBtn->SetBackgroundColor(CWUITheme::FallbackCardBg);
		switch (BoundIdx)
		{
		case 0: RowBtn->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleLootRow0Clicked); break;
		case 1: RowBtn->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleLootRow1Clicked); break;
		case 2: RowBtn->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleLootRow2Clicked); break;
		case 3: RowBtn->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleLootRow3Clicked); break;
		case 4: RowBtn->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleLootRow4Clicked); break;
		case 5: RowBtn->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleLootRow5Clicked); break;
		case 6: RowBtn->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleLootRow6Clicked); break;
		case 7: RowBtn->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandleLootRow7Clicked); break;
		default: break;
		}

		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		RowBtn->AddChild(Line);

		UTextBlock* NameTxt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		NameTxt->SetText(Row.NameText);
		NameTxt->SetColorAndOpacity(FSlateColor(Row.NameColor));
		if (UHorizontalBoxSlot* SlotName = Line->AddChildToHorizontalBox(NameTxt))
		{
			SlotName->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}

		UTextBlock* ActionTxt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		ActionTxt->SetText(Row.ActionText);
		ActionTxt->SetColorAndOpacity(FSlateColor(Row.ActionColor));
		Line->AddChildToHorizontalBox(ActionTxt);

		if (UVerticalBoxSlot* CardSlot = LootListBox->AddChildToVerticalBox(RowBtn))
		{
			CardSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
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

	FString Sig = ViewModel.bPlantTab ? TEXT("P") : TEXT("S");
	for (const FCWPickpocketRowViewModel& Row : ActiveRows)
	{
		Sig += FString::Printf(TEXT("|%d:%s:%s"), Row.SourceIndex, *Row.NameText.ToString(), *Row.ActionText.ToString());
	}
	if (Sig == LastPickpocketSignature || !PickpocketListBox || !WidgetTree)
	{
		return;
	}
	LastPickpocketSignature = Sig;
	PickpocketRowSourceIndices.Reset();
	PickpocketListBox->ClearChildren();

	const int32 Count = FMath::Min(ActiveRows.Num(), MaxPickpocketRows);
	for (int32 i = 0; i < Count; ++i)
	{
		const FCWPickpocketRowViewModel& Row = ActiveRows[i];
		if (!Row.bVisible)
		{
			continue;
		}
		const int32 BoundIdx = PickpocketRowSourceIndices.Add(Row.SourceIndex);

		UButton* RowBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		RowBtn->SetBackgroundColor(CWUITheme::FallbackCardBg);
		switch (BoundIdx)
		{
		case 0: RowBtn->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandlePickpocketRow0Clicked); break;
		case 1: RowBtn->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandlePickpocketRow1Clicked); break;
		case 2: RowBtn->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandlePickpocketRow2Clicked); break;
		case 3: RowBtn->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandlePickpocketRow3Clicked); break;
		case 4: RowBtn->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandlePickpocketRow4Clicked); break;
		case 5: RowBtn->OnClicked.AddUniqueDynamic(this, &UCWLootingWidget::HandlePickpocketRow5Clicked); break;
		default: break;
		}

		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		RowBtn->AddChild(Line);

		UTextBlock* NameTxt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		NameTxt->SetText(Row.NameText);
		NameTxt->SetColorAndOpacity(FSlateColor(CWUITheme::TextPrimary));
		if (UHorizontalBoxSlot* SlotName = Line->AddChildToHorizontalBox(NameTxt))
		{
			SlotName->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}

		UTextBlock* ActionTxt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		ActionTxt->SetText(Row.ActionText);
		ActionTxt->SetColorAndOpacity(FSlateColor(Row.ActionColor));
		Line->AddChildToHorizontalBox(ActionTxt);

		if (UVerticalBoxSlot* CardSlot = PickpocketListBox->AddChildToVerticalBox(RowBtn))
		{
			CardSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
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
