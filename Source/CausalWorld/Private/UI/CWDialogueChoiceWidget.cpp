// Copyright CausalWorld Project. All Rights Reserved.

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

void UCWDialogueChoiceWidget::BindChoiceVisual(
	int32 InSlotIndex,
	const FText& InChoiceText,
	const FLinearColor& BodyColor,
	const FLinearColor& ButtonTint,
	bool bShowAccent,
	const FLinearColor& AccentColor,
	const FLinearColor& HotkeyBgTint,
	const FLinearColor& HotkeyTextColor,
	const FString& TagLabel,
	const FLinearColor& TagBgColor,
	const FLinearColor& TagTextColor,
	float UIScale)
{
	BoundSlotIndex = InSlotIndex;
	const float SafeScale = FMath::Clamp(UIScale, 0.5f, 2.5f);

	if (ChoiceButton)
	{
		ChoiceButton->SetBackgroundColor(ButtonTint);
	}

	if (ChoiceText)
	{
		ChoiceText->SetText(InChoiceText);
		ChoiceText->SetColorAndOpacity(FSlateColor(BodyColor));
		CWDialogueChoiceWidgetDetail::ApplyFontSize(ChoiceText, 15.0f * SafeScale);
	}

	if (AccentBar)
	{
		AccentBar->SetVisibility(bShowAccent ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		if (bShowAccent)
		{
			AccentBar->SetColorAndOpacity(AccentColor);
		}
	}

	if (HotkeyBg)
	{
		HotkeyBg->SetColorAndOpacity(HotkeyBgTint);
	}

	if (HotkeyText)
	{
		HotkeyText->SetText(FText::FromString(FString::FromInt(InSlotIndex + 1)));
		HotkeyText->SetColorAndOpacity(FSlateColor(HotkeyTextColor));
		CWDialogueChoiceWidgetDetail::ApplyFontSize(HotkeyText, 14.0f * SafeScale);
	}

	if (TagPill)
	{
		const bool bHasTag = !TagLabel.IsEmpty();
		TagPill->SetVisibility(bHasTag ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		if (bHasTag)
		{
			TagPill->SetBrushColor(TagBgColor);
			if (TagText)
			{
				TagText->SetText(FText::FromString(TagLabel));
				TagText->SetColorAndOpacity(FSlateColor(TagTextColor));
				CWDialogueChoiceWidgetDetail::ApplyFontSize(TagText, 11.0f * SafeScale);
			}
		}
	}

	BP_OnChoiceVisualUpdated(InSlotIndex, bShowAccent, AccentColor, TagLabel);
}

void UCWDialogueChoiceWidget::HandleChoiceButtonClicked()
{
	OnChoiceSelected.Broadcast(BoundSlotIndex);
}
