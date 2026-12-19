// Copyright TheCovertWeb Project. All Rights Reserved.

#include "UI/CWDialogueChoiceWidget.h"

#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"

namespace CWDialogueChoiceWidgetDetail
{
	static void ApplyFontSize(UTextBlock* TextWidget, float Size)
	{
		if (!TextWidget)
		{
			return;
		}
		FSlateFontInfo FontInfo = TextWidget->GetFont();
		FontInfo.Size = FMath::Max(6, FMath::RoundToInt(Size));
		TextWidget->SetFont(FontInfo);
	}
}

void UCWDialogueChoiceWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (ChoiceButton)
	{
		ChoiceButton->OnClicked.AddUniqueDynamic(this, &UCWDialogueChoiceWidget::HandleChoiceButtonClicked);
	}
}

void UCWDialogueChoiceWidget::ApplyViewModel(const FCWDialogueChoiceViewModel& ViewModel)
{
	BoundSlotIndex = ViewModel.SlotIndex;
	const float SafeScale = FMath::Clamp(ViewModel.UIScale, 0.5f, 2.5f);
	SetVisibility(ViewModel.bVisible
		? ESlateVisibility::Visible
		: ESlateVisibility::Collapsed);
	if (!ViewModel.bVisible)
	{
		return;
	}

	if (ChoiceButton)
	{
		ChoiceButton->SetBackgroundColor(ViewModel.ButtonTint);
	}

	if (ChoiceText)
	{
		ChoiceText->SetText(ViewModel.ChoiceText);
		ChoiceText->SetColorAndOpacity(FSlateColor(ViewModel.BodyTextColor));
		CWDialogueChoiceWidgetDetail::ApplyFontSize(ChoiceText, 15.0f * SafeScale);
	}

	if (AccentBar)
	{
		AccentBar->SetVisibility(ViewModel.bShowAccent
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
		if (ViewModel.bShowAccent)
		{
			AccentBar->SetColorAndOpacity(ViewModel.AccentColor);
		}
	}

	if (HotkeyBg)
	{
		HotkeyBg->SetColorAndOpacity(ViewModel.HotkeyBackgroundTint);
	}

	if (HotkeyText)
	{
		HotkeyText->SetText(FText::FromString(FString::FromInt(ViewModel.SlotIndex + 1)));
		HotkeyText->SetColorAndOpacity(FSlateColor(ViewModel.HotkeyTextColor));
		CWDialogueChoiceWidgetDetail::ApplyFontSize(HotkeyText, 14.0f * SafeScale);
	}

	if (TagPill)
	{
		const bool bHasTag = !ViewModel.TagText.IsEmpty();
		TagPill->SetVisibility(bHasTag ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		if (bHasTag)
		{
			TagPill->SetBrushColor(ViewModel.TagBackgroundColor);
			if (TagText)
			{
				TagText->SetText(ViewModel.TagText);
				TagText->SetColorAndOpacity(FSlateColor(ViewModel.TagTextColor));
				CWDialogueChoiceWidgetDetail::ApplyFontSize(TagText, 11.0f * SafeScale);
			}
		}
	}

	BP_OnChoiceVisualUpdated(
		ViewModel.SlotIndex,
		ViewModel.bShowAccent,
		ViewModel.AccentColor,
		ViewModel.TagText.ToString());
}

void UCWDialogueChoiceWidget::HandleChoiceButtonClicked()
{
	OnChoiceSelected.Broadcast(BoundSlotIndex);
}
