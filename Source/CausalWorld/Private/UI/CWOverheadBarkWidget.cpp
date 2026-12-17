// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWOverheadBarkWidget.h"

#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "UI/CWUITheme.h"

namespace CWOverheadBarkWidgetDetail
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

void UCWOverheadBarkWidget::ApplyBarkData(
	const FString& SpeakerName,
	const FString& Message,
	const FLinearColor& AccentColor,
	float Alpha,
	float UIScale,
	float MaxWidth)
{
	const float SafeScale = FMath::Clamp(UIScale, 0.5f, 2.5f);
	const FText SpeakerFText = FText::FromString(SpeakerName);
	const FText MessageFText = FText::FromString(Message);

	if (SpeakerText)
	{
		SpeakerText->SetText(SpeakerFText);
		SpeakerText->SetColorAndOpacity(FSlateColor(AccentColor));
		CWOverheadBarkWidgetDetail::ApplyFontSize(SpeakerText, 11.0f * SafeScale);
	}

	if (BodyText)
	{
		BodyText->SetText(MessageFText);
		BodyText->SetColorAndOpacity(FSlateColor(CWUITheme::TextPrimary));
		CWOverheadBarkWidgetDetail::ApplyFontSize(BodyText, 13.0f * SafeScale);
	}

	if (ContentSizeBox)
	{
		ContentSizeBox->SetMaxDesiredWidth(FMath::Max(160.0f, MaxWidth));
	}

	if (StripSizeBox)
	{
		StripSizeBox->SetMinDesiredHeight(34.0f * SafeScale);
	}

	if (AccentStrip)
	{
		AccentStrip->SetColorAndOpacity(AccentColor);
	}

	if (TailGlyph)
	{
		TailGlyph->SetColorAndOpacity(FSlateColor(AccentColor));
		CWOverheadBarkWidgetDetail::ApplyFontSize(TailGlyph, 11.0f * SafeScale);
	}

	SetRenderOpacity(FMath::Clamp(Alpha, 0.0f, 1.0f));
	BP_OnBarkUpdated(SpeakerFText, MessageFText, AccentColor);
}
