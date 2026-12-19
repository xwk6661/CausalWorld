#include "UI/CWDocumentReaderWidget.h"

#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "UI/CWUIKitSubsystem.h"
#include "UI/CWUITheme.h"

UCWDocumentReaderWidget::UCWDocumentReaderWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UCWDocumentReaderWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (CloseButton)
	{
		CloseButton->OnClicked.AddUniqueDynamic(this, &UCWDocumentReaderWidget::HandleCloseClicked);
	}
	if (ParchmentImage)
	{
		DefaultParchmentBrush = ParchmentImage->GetBrush();
		DefaultParchmentVisibility = ParchmentImage->GetVisibility();
		bParchmentCached = true;
	}
}

void UCWDocumentReaderWidget::HandleCloseClicked()
{
	OnDocumentAction.Broadcast(ECWDocumentAction::Close);
}

void UCWDocumentReaderWidget::ApplyViewModel(const FCWDocumentViewModel& ViewModel)
{
	SetVisibility(ViewModel.bVisible
		? ESlateVisibility::SelfHitTestInvisible
		: ESlateVisibility::Collapsed);
	if (!ViewModel.bVisible)
	{
		LastTitle.Empty();
		return;
	}

	const bool bTitleChanged = LastTitle != ViewModel.TitleText.ToString();
	LastTitle = ViewModel.TitleText.ToString();

	if (TitleText)
	{
		TitleText->SetText(ViewModel.TitleText);
	}
	if (ThreatText)
	{
		ThreatText->SetVisibility(ViewModel.bShowThreat
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
	}
	if (BodyText)
	{
		BodyText->SetText(ViewModel.BodyText);
	}
	if (CloseButtonText)
	{
		CloseButtonText->SetText(ViewModel.CloseButtonText);
	}
	if (DocumentScroll && bTitleChanged)
	{
		DocumentScroll->SetScrollOffset(0.0f);
	}
	ApplyParchment(ViewModel.ParchmentAssetId);
}

void UCWDocumentReaderWidget::ApplyParchment(FName AssetId) const
{
	if (!ParchmentImage)
	{
		return;
	}

	UTexture2D* Texture = nullptr;
	if (!AssetId.IsNone())
	{
		if (UCWUIKitSubsystem* Kit = UCWUIKitSubsystem::Get(this))
		{
			Texture = Kit->Resolve(AssetId);
		}
	}
	if (Texture)
	{
		FSlateBrush Brush = ParchmentImage->GetBrush();
		Brush.SetResourceObject(Texture);
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.ImageType = ESlateBrushImageType::FullColor;
		Brush.Tiling = ESlateBrushTileType::NoTile;
		Brush.Mirroring = ESlateBrushMirrorType::NoMirror;
		Brush.TintColor = FSlateColor(FLinearColor::White);
		if (Brush.ImageSize.X <= 0.0f || Brush.ImageSize.Y <= 0.0f)
		{
			Brush.ImageSize = FVector2D(
				static_cast<float>(FMath::Max(1, Texture->GetSizeX())),
				static_cast<float>(FMath::Max(1, Texture->GetSizeY())));
		}
		ParchmentImage->SetBrush(Brush);
		ParchmentImage->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	else if (bParchmentCached)
	{
		ParchmentImage->SetBrush(DefaultParchmentBrush);
		ParchmentImage->SetVisibility(DefaultParchmentVisibility);
	}
}
