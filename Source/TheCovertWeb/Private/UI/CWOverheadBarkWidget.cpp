// Copyright TheCovertWeb Project. All Rights Reserved.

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

void UCWOverheadBarkWidget::ApplyViewModel(const FCWBarkViewModel& ViewModel)
{
	const float SafeScale = FMath::Clamp(ViewModel.UIScale, 0.5f, 2.5f);

	if (SpeakerText)
	{
		SpeakerText->SetText(ViewModel.Speaker);
		SpeakerText->SetColorAndOpacity(FSlateColor(ViewModel.AccentColor));
		CWOverheadBarkWidgetDetail::ApplyFontSize(SpeakerText, 11.0f * SafeScale);
	}

	if (BodyText)
	{
		BodyText->SetText(ViewModel.Message);
		BodyText->SetColorAndOpacity(FSlateColor(CWUITheme::TextPrimary));
		CWOverheadBarkWidgetDetail::ApplyFontSize(BodyText, 13.0f * SafeScale);
	}

	if (ContentSizeBox)
	{
		ContentSizeBox->SetMaxDesiredWidth(FMath::Max(160.0f, ViewModel.MaxWidth));
	}

	if (StripSizeBox)
	{
		StripSizeBox->SetMinDesiredHeight(34.0f * SafeScale);
	}

	if (AccentStrip)
	{
		AccentStrip->SetColorAndOpacity(ViewModel.AccentColor);
	}

	if (TailGlyph)
	{
		TailGlyph->SetColorAndOpacity(FSlateColor(ViewModel.AccentColor));
		CWOverheadBarkWidgetDetail::ApplyFontSize(TailGlyph, 11.0f * SafeScale);
	}

	SetRenderOpacity(FMath::Clamp(ViewModel.Opacity, 0.0f, 1.0f));
	BP_OnBarkUpdated(ViewModel.Speaker, ViewModel.Message, ViewModel.AccentColor);
}
