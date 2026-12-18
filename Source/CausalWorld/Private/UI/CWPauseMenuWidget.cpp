// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWPauseMenuWidget.h"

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

UCWPauseMenuWidget::UCWPauseMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UCWPauseMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (ResumeButton)
	{
		ResumeButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleResumeClicked);
	}
	if (CharacterSheetButton)
	{
		CharacterSheetButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleCharacterSheetClicked);
	}
	if (InventoryButton)
	{
		InventoryButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleInventoryClicked);
	}
	if (SaveBrowserButton)
	{
		SaveBrowserButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleSaveBrowserClicked);
	}
	if (LoadBrowserButton)
	{
		LoadBrowserButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleLoadBrowserClicked);
	}
	if (QuickSaveButton)
	{
		QuickSaveButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleQuickSaveClicked);
	}
	if (QuickLoadButton)
	{
		QuickLoadButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleQuickLoadClicked);
	}
	if (QuitButton)
	{
		QuitButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleQuitClicked);
	}
	if (SaveBackButton)
	{
		SaveBackButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleBackToMainClicked);
	}
	if (SaveNewButton)
	{
		SaveNewButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleNewSaveClicked);
	}
	if (LoadBackButton)
	{
		LoadBackButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleBackToMainClicked);
	}
}

void UCWPauseMenuWidget::ApplyViewModel(const FCWPauseMenuViewModel& ViewModel)
{
	const bool bShow = ViewModel.bVisible && ViewModel.Page != ECWPauseMenuPage::None;
	SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

	if (!bShow)
	{
		bWasVisible = false;
		return;
	}

	if (!bWasVisible && Anim_OpenFade)
	{
		PlayAnimation(Anim_OpenFade);
	}
	bWasVisible = true;

	const bool bMain = ViewModel.Page == ECWPauseMenuPage::Main;
	const bool bSave = ViewModel.Page == ECWPauseMenuPage::Save;
	const bool bLoad = ViewModel.Page == ECWPauseMenuPage::Load;

	if (MainPageContainer)
	{
		MainPageContainer->SetVisibility(bMain ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (SavePageContainer)
	{
		SavePageContainer->SetVisibility(bSave ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (LoadPageContainer)
	{
		LoadPageContainer->SetVisibility(bLoad ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	if (SummaryText)
	{
		SummaryText->SetText(ViewModel.SummaryText);
	}
	if (SaveEmptyText)
	{
		SaveEmptyText->SetText(ViewModel.SaveEmptyText);
		SaveEmptyText->SetVisibility(ViewModel.SaveSlotCount == 0
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
	}
	if (LoadEmptyText)
	{
		LoadEmptyText->SetText(ViewModel.LoadEmptyText);
		LoadEmptyText->SetVisibility(ViewModel.LoadSlotCount == 0
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
	}

	if (bSave)
	{
		FString Sig;
		for (const FCWSaveSlotRowViewModel& Row : ViewModel.SaveRows)
		{
			Sig += FString::Printf(TEXT("|%d:%s:%s"), Row.SourceIndex, *Row.NameText.ToString(), *Row.TimeText.ToString());
		}
		if (Sig != LastSaveSignature)
		{
			LastSaveSignature = Sig;
			RebuildSaveRows(ViewModel.SaveRows);
		}
	}
	else if (bLoad)
	{
		FString Sig;
		for (const FCWSaveSlotRowViewModel& Row : ViewModel.LoadRows)
		{
			Sig += FString::Printf(TEXT("|%d:%s:%s"), Row.SourceIndex, *Row.NameText.ToString(), *Row.TimeText.ToString());
		}
		if (Sig != LastLoadSignature)
		{
			LastLoadSignature = Sig;
			RebuildLoadRows(ViewModel.LoadRows);
		}
	}
}

void UCWPauseMenuWidget::RebuildSaveRows(const TArray<FCWSaveSlotRowViewModel>& Rows)
{
	SaveRowSourceIndices.Reset();
	if (!SaveListBox || !WidgetTree)
	{
		return;
	}
	SaveListBox->ClearChildren();

	const int32 Count = FMath::Min(Rows.Num(), MaxSaveSlotRows);
	for (int32 RowIdx = 0; RowIdx < Count; ++RowIdx)
	{
		const FCWSaveSlotRowViewModel& Row = Rows[RowIdx];
		if (!Row.bVisible)
		{
			continue;
		}
		const int32 BoundIdx = SaveRowSourceIndices.Add(Row.SourceIndex);

		UButton* RowButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		RowButton->SetBackgroundColor(CWUITheme::FallbackCardBg);
		switch (BoundIdx)
		{
		case 0: RowButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleSaveRow0Clicked); break;
		case 1: RowButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleSaveRow1Clicked); break;
		case 2: RowButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleSaveRow2Clicked); break;
		case 3: RowButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleSaveRow3Clicked); break;
		case 4: RowButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleSaveRow4Clicked); break;
		default: break;
		}

		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		RowButton->AddChild(Line);

		UTextBlock* NameLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		NameLabel->SetText(Row.NameText);
		NameLabel->SetColorAndOpacity(FSlateColor(CWUITheme::TextPrimary));
		if (UHorizontalBoxSlot* NameSlot = Line->AddChildToHorizontalBox(NameLabel))
		{
			NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}

		UTextBlock* TimeLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		TimeLabel->SetText(Row.TimeText);
		TimeLabel->SetColorAndOpacity(FSlateColor(CWUITheme::TextMuted));
		Line->AddChildToHorizontalBox(TimeLabel);

		if (UVerticalBoxSlot* CardSlot = SaveListBox->AddChildToVerticalBox(RowButton))
		{
			CardSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
		}
	}
}

void UCWPauseMenuWidget::RebuildLoadRows(const TArray<FCWSaveSlotRowViewModel>& Rows)
{
	LoadRowSourceIndices.Reset();
	if (!LoadListBox || !WidgetTree)
	{
		return;
	}
	LoadListBox->ClearChildren();

	const int32 Count = FMath::Min(Rows.Num(), MaxLoadSlotRows);
	for (int32 RowIdx = 0; RowIdx < Count; ++RowIdx)
	{
		const FCWSaveSlotRowViewModel& Row = Rows[RowIdx];
		if (!Row.bVisible)
		{
			continue;
		}
		const int32 BoundIdx = LoadRowSourceIndices.Add(Row.SourceIndex);

		UHorizontalBox* RowContainer = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

		UButton* LoadButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		LoadButton->SetBackgroundColor(CWUITheme::FallbackCardBg);
		switch (BoundIdx)
		{
		case 0: LoadButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleLoadRow0Clicked); break;
		case 1: LoadButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleLoadRow1Clicked); break;
		case 2: LoadButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleLoadRow2Clicked); break;
		case 3: LoadButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleLoadRow3Clicked); break;
		case 4: LoadButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleLoadRow4Clicked); break;
		case 5: LoadButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleLoadRow5Clicked); break;
		default: break;
		}

		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		LoadButton->AddChild(Line);

		UTextBlock* NameLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		NameLabel->SetText(Row.NameText);
		NameLabel->SetColorAndOpacity(FSlateColor(CWUITheme::TextPrimary));
		if (UHorizontalBoxSlot* NameSlot = Line->AddChildToHorizontalBox(NameLabel))
		{
			NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}

		UTextBlock* TimeLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		TimeLabel->SetText(Row.TimeText);
		TimeLabel->SetColorAndOpacity(FSlateColor(CWUITheme::TextMuted));
		Line->AddChildToHorizontalBox(TimeLabel);

		if (UHorizontalBoxSlot* LoadSlot = RowContainer->AddChildToHorizontalBox(LoadButton))
		{
			LoadSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}

		UButton* DeleteButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		DeleteButton->SetBackgroundColor(FLinearColor(0.45f, 0.14f, 0.14f, 0.92f));
		switch (BoundIdx)
		{
		case 0: DeleteButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleLoadDelete0Clicked); break;
		case 1: DeleteButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleLoadDelete1Clicked); break;
		case 2: DeleteButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleLoadDelete2Clicked); break;
		case 3: DeleteButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleLoadDelete3Clicked); break;
		case 4: DeleteButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleLoadDelete4Clicked); break;
		case 5: DeleteButton->OnClicked.AddUniqueDynamic(this, &UCWPauseMenuWidget::HandleLoadDelete5Clicked); break;
		default: break;
		}
		UTextBlock* DelLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		DelLabel->SetText(FText::FromString(TEXT("删除")));
		DelLabel->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		DeleteButton->AddChild(DelLabel);

		if (UHorizontalBoxSlot* DelSlot = RowContainer->AddChildToHorizontalBox(DeleteButton))
		{
			DelSlot->SetPadding(FMargin(6.0f, 0.0f, 0.0f, 0.0f));
		}

		if (UVerticalBoxSlot* CardSlot = LoadListBox->AddChildToVerticalBox(RowContainer))
		{
			CardSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
		}
	}
}

void UCWPauseMenuWidget::EmitSaveRow(int32 RowIdx)
{
	if (SaveRowSourceIndices.IsValidIndex(RowIdx))
	{
		OnPauseMenuAction.Broadcast(ECWPauseMenuAction::SaveSlot, SaveRowSourceIndices[RowIdx]);
	}
}

void UCWPauseMenuWidget::EmitLoadRow(int32 RowIdx)
{
	if (LoadRowSourceIndices.IsValidIndex(RowIdx))
	{
		OnPauseMenuAction.Broadcast(ECWPauseMenuAction::LoadSlot, LoadRowSourceIndices[RowIdx]);
	}
}

void UCWPauseMenuWidget::EmitDeleteRow(int32 RowIdx)
{
	if (LoadRowSourceIndices.IsValidIndex(RowIdx))
	{
		OnPauseMenuAction.Broadcast(ECWPauseMenuAction::DeleteSlot, LoadRowSourceIndices[RowIdx]);
	}
}

void UCWPauseMenuWidget::HandleResumeClicked() { OnPauseMenuAction.Broadcast(ECWPauseMenuAction::Resume, 0); }
void UCWPauseMenuWidget::HandleCharacterSheetClicked() { OnPauseMenuAction.Broadcast(ECWPauseMenuAction::OpenCharacterSheet, 0); }
void UCWPauseMenuWidget::HandleInventoryClicked() { OnPauseMenuAction.Broadcast(ECWPauseMenuAction::OpenInventory, 0); }
void UCWPauseMenuWidget::HandleSaveBrowserClicked() { OnPauseMenuAction.Broadcast(ECWPauseMenuAction::OpenSaveBrowser, 0); }
void UCWPauseMenuWidget::HandleLoadBrowserClicked() { OnPauseMenuAction.Broadcast(ECWPauseMenuAction::OpenLoadBrowser, 0); }
void UCWPauseMenuWidget::HandleQuickSaveClicked() { OnPauseMenuAction.Broadcast(ECWPauseMenuAction::QuickSave, 0); }
void UCWPauseMenuWidget::HandleQuickLoadClicked() { OnPauseMenuAction.Broadcast(ECWPauseMenuAction::QuickLoad, 0); }
void UCWPauseMenuWidget::HandleQuitClicked() { OnPauseMenuAction.Broadcast(ECWPauseMenuAction::Quit, 0); }
void UCWPauseMenuWidget::HandleBackToMainClicked() { OnPauseMenuAction.Broadcast(ECWPauseMenuAction::BackToMain, 0); }
void UCWPauseMenuWidget::HandleNewSaveClicked() { OnPauseMenuAction.Broadcast(ECWPauseMenuAction::NewSave, 0); }

void UCWPauseMenuWidget::HandleSaveRow0Clicked() { EmitSaveRow(0); }
void UCWPauseMenuWidget::HandleSaveRow1Clicked() { EmitSaveRow(1); }
void UCWPauseMenuWidget::HandleSaveRow2Clicked() { EmitSaveRow(2); }
void UCWPauseMenuWidget::HandleSaveRow3Clicked() { EmitSaveRow(3); }
void UCWPauseMenuWidget::HandleSaveRow4Clicked() { EmitSaveRow(4); }

void UCWPauseMenuWidget::HandleLoadRow0Clicked() { EmitLoadRow(0); }
void UCWPauseMenuWidget::HandleLoadRow1Clicked() { EmitLoadRow(1); }
void UCWPauseMenuWidget::HandleLoadRow2Clicked() { EmitLoadRow(2); }
void UCWPauseMenuWidget::HandleLoadRow3Clicked() { EmitLoadRow(3); }
void UCWPauseMenuWidget::HandleLoadRow4Clicked() { EmitLoadRow(4); }
void UCWPauseMenuWidget::HandleLoadRow5Clicked() { EmitLoadRow(5); }

void UCWPauseMenuWidget::HandleLoadDelete0Clicked() { EmitDeleteRow(0); }
void UCWPauseMenuWidget::HandleLoadDelete1Clicked() { EmitDeleteRow(1); }
void UCWPauseMenuWidget::HandleLoadDelete2Clicked() { EmitDeleteRow(2); }
void UCWPauseMenuWidget::HandleLoadDelete3Clicked() { EmitDeleteRow(3); }
void UCWPauseMenuWidget::HandleLoadDelete4Clicked() { EmitDeleteRow(4); }
void UCWPauseMenuWidget::HandleLoadDelete5Clicked() { EmitDeleteRow(5); }
