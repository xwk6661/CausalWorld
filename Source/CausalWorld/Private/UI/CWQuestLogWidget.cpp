// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWQuestLogWidget.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "UI/CWUITheme.h"

UCWQuestLogWidget::UCWQuestLogWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UCWQuestLogWidget::ApplyViewModel(const FCWQuestLogViewModel& ViewModel)
{
	SetVisibility(ViewModel.bVisible
		? ESlateVisibility::SelfHitTestInvisible
		: ESlateVisibility::Collapsed);

	if (!ViewModel.bVisible)
	{
		bWasVisible = false;
		return;
	}

	if (!bWasVisible)
	{
		if (QuestListScroll)
		{
			QuestListScroll->ScrollToStart();
		}
		if (Anim_OpenFade)
		{
			PlayAnimation(Anim_OpenFade);
		}
	}
	bWasVisible = true;

	if (TitleText)
	{
		TitleText->SetText(ViewModel.TitleText);
	}
	if (SubtitleText)
	{
		SubtitleText->SetText(ViewModel.SubtitleText);
	}
	if (EmptyText)
	{
		EmptyText->SetText(ViewModel.EmptyText);
		EmptyText->SetVisibility(ViewModel.bShowEmpty
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
	}
	if (FooterText)
	{
		FooterText->SetText(ViewModel.FooterText);
	}

	FString Signature;
	for (const FCWQuestLogRowViewModel& Row : ViewModel.Rows)
	{
		Signature += FString::Printf(TEXT("|%s:%s:%s"),
			*Row.Title.ToString(),
			*Row.EpochText.ToString(),
			*Row.LifecycleText.ToString());
		for (const FCWQuestLogObjectiveViewModel& Obj : Row.Objectives)
		{
			Signature += TEXT(":") + Obj.Text.ToString();
		}
	}

	if (Signature == LastSignature || !QuestListBox || !WidgetTree)
	{
		return;
	}
	LastSignature = Signature;

	QuestListBox->ClearChildren();

	for (const FCWQuestLogRowViewModel& Row : ViewModel.Rows)
	{
		if (!Row.bVisible)
		{
			continue;
		}

		UBorder* CardBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		CardBorder->SetBrushColor(CWUITheme::FallbackCardBg);
		CardBorder->SetPadding(FMargin(12.0f, 8.0f));

		UVerticalBox* CardBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		CardBorder->SetContent(CardBox);

		UHorizontalBox* HeaderRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		CardBox->AddChildToVerticalBox(HeaderRow);

		UTextBlock* RowTitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		RowTitle->SetText(Row.Title);
		RowTitle->SetColorAndOpacity(FSlateColor(Row.TitleColor));
		if (UHorizontalBoxSlot* TitleSlot = HeaderRow->AddChildToHorizontalBox(RowTitle))
		{
			TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}

		UTextBlock* RowLifecycle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		RowLifecycle->SetText(Row.LifecycleText);
		RowLifecycle->SetColorAndOpacity(FSlateColor(Row.LifecycleColor));
		HeaderRow->AddChildToHorizontalBox(RowLifecycle);

		if (!Row.EpochText.IsEmpty())
		{
			UTextBlock* RowEpoch = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			RowEpoch->SetText(Row.EpochText);
			RowEpoch->SetColorAndOpacity(FSlateColor(CWUITheme::TextMuted));
			CardBox->AddChildToVerticalBox(RowEpoch);
		}

		for (const FCWQuestLogObjectiveViewModel& Obj : Row.Objectives)
		{
			if (!Obj.bVisible)
			{
				continue;
			}
			UTextBlock* ObjText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			ObjText->SetText(Obj.Text);
			ObjText->SetColorAndOpacity(FSlateColor(Obj.TextColor));
			ObjText->SetAutoWrapText(true);
			if (UVerticalBoxSlot* ObjSlot = CardBox->AddChildToVerticalBox(ObjText))
			{
				ObjSlot->SetPadding(FMargin(12.0f, 3.0f, 0.0f, 0.0f));
			}
		}

		if (UVerticalBoxSlot* CardSlot = QuestListBox->AddChildToVerticalBox(CardBorder))
		{
			CardSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
		}
	}
}
