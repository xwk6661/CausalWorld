// Copyright TheCovertWeb Project. All Rights Reserved.

#include "UI/CWDossierHeaderWidget.h"

#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "UI/CWUITheme.h"

UCWDossierHeaderWidget::UCWDossierHeaderWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UCWDossierHeaderWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (InventoryTabButton)
	{
		InventoryTabButton->OnClicked.AddUniqueDynamic(this, &UCWDossierHeaderWidget::HandleInventoryTabClicked);
	}
	if (CharacterTabButton)
	{
		CharacterTabButton->OnClicked.AddUniqueDynamic(this, &UCWDossierHeaderWidget::HandleCharacterTabClicked);
	}
	if (CloseButton)
	{
		CloseButton->OnClicked.AddUniqueDynamic(this, &UCWDossierHeaderWidget::HandleCloseButtonClicked);
	}
}

void UCWDossierHeaderWidget::ApplyHeader(const FText& BrandTitle, ECWDossierTab ActiveTab,
	const FText& StatusText, const FLinearColor& StatusColor, const FText& CloseLabel)
{
	if (BrandHeaderText && !BrandTitle.IsEmpty())
	{
		BrandHeaderText->SetText(BrandTitle);
	}

	const bool bInventoryActive = (ActiveTab == ECWDossierTab::Inventory);
	const bool bCharacterActive = (ActiveTab == ECWDossierTab::Character);

	if (InventoryTabText)
	{
		InventoryTabText->SetColorAndOpacity(FSlateColor(
			bInventoryActive ? CWUITheme::GoldTitle : CWUITheme::TextSecondary));
	}
	if (InventoryTabUnderline)
	{
		InventoryTabUnderline->SetVisibility(bInventoryActive
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	if (CharacterTabText)
	{
		CharacterTabText->SetColorAndOpacity(FSlateColor(
			bCharacterActive ? CWUITheme::GoldTitle : CWUITheme::TextSecondary));
	}
	if (CharacterTabUnderline)
	{
		CharacterTabUnderline->SetVisibility(bCharacterActive
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	if (StatusSummaryText)
	{
		StatusSummaryText->SetText(StatusText);
		StatusSummaryText->SetColorAndOpacity(FSlateColor(StatusColor));
	}

	if (CloseButtonText && !CloseLabel.IsEmpty())
	{
		CloseButtonText->SetText(CloseLabel);
	}
}

void UCWDossierHeaderWidget::HandleInventoryTabClicked()
{
	OnTabSelected.Broadcast(ECWDossierTab::Inventory);
}

void UCWDossierHeaderWidget::HandleCharacterTabClicked()
{
	OnTabSelected.Broadcast(ECWDossierTab::Character);
}

void UCWDossierHeaderWidget::HandleCloseButtonClicked()
{
	OnCloseClicked.Broadcast();
}
