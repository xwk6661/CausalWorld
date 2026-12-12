// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"

namespace CWHUDRootWidgetInternal
{
	inline UCanvasPanelSlot* CanvasSlotOf(UWidget* Widget)
	{
		return Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr;
	}

	inline void SetSlotPos(UWidget* Widget, const FVector2D& Position)
	{
		if (UCanvasPanelSlot* Slot = CanvasSlotOf(Widget))
		{
			Slot->SetPosition(Position);
		}
	}

	inline void SetSlotPosSize(UWidget* Widget, const FVector2D& Position, const FVector2D& Size)
	{
		if (UCanvasPanelSlot* Slot = CanvasSlotOf(Widget))
		{
			Slot->SetPosition(Position);
			Slot->SetSize(Size);
		}
	}

	inline void SetFontSize(UTextBlock* Text, float Size)
	{
		if (!Text)
		{
			return;
		}
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = FMath::Max(6, FMath::RoundToInt(Size));
		Text->SetFont(Font);
	}

	inline void SetTextColor(UTextBlock* Text, const FLinearColor& Color)
	{
		if (Text)
		{
			Text->SetColorAndOpacity(FSlateColor(Color));
		}
	}

	inline FLinearColor WithAlpha(const FLinearColor& Color, float Alpha)
	{
		FLinearColor Result = Color;
		Result.A *= FMath::Clamp(Alpha, 0.0f, 1.0f);
		return Result;
	}

	inline void SetImageTint(UImage* Image, const FLinearColor& Color)
	{
		if (Image)
		{
			Image->SetColorAndOpacity(Color);
		}
	}
}
