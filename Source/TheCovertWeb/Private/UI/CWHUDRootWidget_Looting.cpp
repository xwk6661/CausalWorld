// Copyright TheCovertWeb Project. All Rights Reserved.

#include "UI/CWHUDRootWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "UI/CWUITheme.h"
#include "UI/CWLootingController.h"
#include "Core/CWProjectSettings.h"
#include "UI/CWLootingViewModel.h"
#include "UI/CWLootingWidget.h"
#include "UI/CWHUDRootWidgetInternal.h"

using namespace CWHUDRootWidgetInternal;
void UCWHUDRootWidget::BuildLooting()
{
	UCWLootingWidget* LootingWidget = nullptr;
	if (const UCWProjectSettings* Settings = UCWProjectSettings::Get())
	{
		if (const TSubclassOf<UCWLootingWidget> LootingClass = Settings->ResolveLootingWidgetClass())
		{
			LootingWidget = CreateWidget<UCWLootingWidget>(this, LootingClass);
		}
	}
	if (LootingWidget)
	{
		LootingWidget->OnLootingAction.AddUniqueDynamic(this, &UCWHUDRootWidget::HandleLootingWidgetAction);
		LootingWidget->SetVisibility(ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot* LootSlot = ModalLayer ? ModalLayer->AddChildToCanvas(LootingWidget) : nullptr)
		{
			LootSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
			LootSlot->SetAlignment(FVector2D(0.0f, 0.0f));
			LootSlot->SetOffsets(FMargin(0.0f));
			CustomLootingWidget = LootingWidget;
			return;
		}
	}

	auto AddFill = [this](UCanvasPanel* Parent, UWidget* Child)
	{
		if (!Parent || !Child)
		{
			return;
		}
		if (UCanvasPanelSlot* FillSlot = Parent->AddChildToCanvas(Child))
		{
			FillSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
			FillSlot->SetAlignment(FVector2D(0.0f, 0.0f));
			FillSlot->SetOffsets(FMargin(0.0f));
		}
	};

	auto CenterButtonText = [](UButton* Button, UTextBlock* Text)
	{
		if (!Button || !Text)
		{
			return;
		}
		Text->SetJustification(ETextJustify::Center);
		Button->SetContent(Text);
		if (UButtonSlot* ButtonSlot = Cast<UButtonSlot>(Text->Slot))
		{
			ButtonSlot->SetPadding(FMargin(0.0f));
			ButtonSlot->SetHorizontalAlignment(HAlign_Center);
			ButtonSlot->SetVerticalAlignment(VAlign_Center);
		}
	};

	LootScrim = MakeImage(TEXT("LootScrim"), CWUITheme::ScreenScrim);
	LootScrim->SetVisibility(ESlateVisibility::Collapsed);
	AddFill(ModalLayer, LootScrim);

	LootPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("LootPanel"));
	LootPanel->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(ModalLayer, LootPanel, FAnchors(0.5f, 0.5f, 0.5f, 0.5f),
		FVector2D(0.5f, 0.5f), FVector2D::ZeroVector, FVector2D(660.0f, 500.0f));

	LootPanelBg = MakeImage(TEXT("LootPanelBg"), CWUITheme::FallbackPanelBg);
	AddFill(LootPanel, LootPanelBg);

	LootHeaderBg = MakeImage(TEXT("LootHeaderBg"), CWUITheme::FallbackCardBg);
	AddToPanel(LootPanel, LootHeaderBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(24.0f, 28.0f), FVector2D(0.0f, 46.0f));

	LootTitle = MakeText(TEXT("LootTitle"), 18, CWUITheme::GoldTitle);
	LootTitle->SetText(FText::FromString(TEXT("搜刮")));
	AddToPanel(LootPanel, LootTitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(360.0f, 28.0f));

	LootCloseButton = MakeButton(TEXT("LootCloseButton"),
		TEXT("UI_Btn_DangerNormal"), TEXT("UI_Btn_DangerHover"),
		FLinearColor(0.10f, 0.13f, 0.18f, 0.90f), FLinearColor(0.75f, 0.18f, 0.18f, 0.95f), true);
	LootCloseButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLootCloseClicked);
	LootCloseButtonText = MakeText(TEXT("LootCloseButtonText"), 12, CWUITheme::TextPrimary);
	LootCloseButtonText->SetText(FText::FromString(TEXT("✕ 关闭 [Esc]")));
	CenterButtonText(LootCloseButton, LootCloseButtonText);
	AddToPanel(LootPanel, LootCloseButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(108.0f, 28.0f));

	LootSubBg = MakeImage(TEXT("LootSubBg"), CWUITheme::FallbackSubBg);
	AddToPanel(LootPanel, LootSubBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f));

	LootRows.Reserve(8);
	for (int32 RowIndex = 0; RowIndex < 8; ++RowIndex)
	{
		FLootRowWidgets Row;
		Row.Button = MakeButton(*FString::Printf(TEXT("LootRowButton_%d"), RowIndex),
			TEXT("UI_Row_ListCard"), TEXT("UI_Row_ListCard"),
			CWUITheme::FallbackCardBg, CWUITheme::FallbackCardHover, true,
			CWUITheme::SpriteNormal, CWUITheme::SpriteHover);
		switch (RowIndex)
		{
		case 0: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLootRow0Clicked); break;
		case 1: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLootRow1Clicked); break;
		case 2: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLootRow2Clicked); break;
		case 3: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLootRow3Clicked); break;
		case 4: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLootRow4Clicked); break;
		case 5: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLootRow5Clicked); break;
		case 6: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLootRow6Clicked); break;
		default: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLootRow7Clicked); break;
		}
		AddToPanel(LootPanel, Row.Button, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(0.0f, 44.0f));

		Row.Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),
			*FString::Printf(TEXT("LootRowCanvas_%d"), RowIndex));
		Row.Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Row.Button->SetContent(Row.Canvas);
		if (UButtonSlot* ButtonSlot = Cast<UButtonSlot>(Row.Canvas->Slot))
		{
			ButtonSlot->SetPadding(FMargin(0.0f));
			ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
			ButtonSlot->SetVerticalAlignment(VAlign_Fill);
		}

		Row.Icon = MakeImage(*FString::Printf(TEXT("LootRowIcon_%d"), RowIndex), CWUITheme::TextSecondary);
		AddToPanel(Row.Canvas, Row.Icon, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(12.0f, 8.0f), FVector2D(28.0f, 28.0f));

		Row.Name = MakeText(*FString::Printf(TEXT("LootRowName_%d"), RowIndex), 14, CWUITheme::TextPrimary);
		Row.Name->SetClipping(EWidgetClipping::ClipToBounds);
		Row.Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		AddToPanel(Row.Canvas, Row.Name, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(48.0f, 11.0f), FVector2D(240.0f, 22.0f));

		Row.Detail = MakeText(*FString::Printf(TEXT("LootRowDetail_%d"), RowIndex), 11, CWUITheme::TextSecondary);
		AddToPanel(Row.Canvas, Row.Detail, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 12.0f), FVector2D(180.0f, 20.0f));

		Row.Action = MakeText(*FString::Printf(TEXT("LootRowAction_%d"), RowIndex), 12, CWUITheme::GoldTitle);
		Row.Action->SetText(FText::FromString(TEXT("拾取")));
		Row.Action->SetJustification(ETextJustify::Right);
		AddToPanel(Row.Canvas, Row.Action, FAnchors(1.0f, 0.0f, 1.0f, 0.0f),
			FVector2D(1.0f, 0.0f), FVector2D(-14.0f, 12.0f), FVector2D(74.0f, 20.0f));

		LootRows.Add(Row);
	}

	LootEmpty = MakeText(TEXT("LootEmpty"), 13, CWUITheme::TextMuted);
	LootEmpty->SetText(FText::FromString(TEXT("(此容器内物品已全部取走)")));
	LootEmpty->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(LootPanel, LootEmpty, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(400.0f, 24.0f));

	LootTakeAllButton = MakeButton(TEXT("LootTakeAllButton"),
		TEXT("UI_Btn_ActionPositive"), TEXT("UI_Btn_PrimaryHover"),
		CWUITheme::FallbackCardHover, CWUITheme::GoldBorder, true);
	LootTakeAllButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLootTakeAllClicked);
	LootTakeAllButtonText = MakeText(TEXT("LootTakeAllButtonText"), 12, CWUITheme::TextPrimary);
	LootTakeAllButtonText->SetText(FText::FromString(TEXT("[R] 全部拾取")));
	CenterButtonText(LootTakeAllButton, LootTakeAllButtonText);
	AddToPanel(LootPanel, LootTakeAllButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(166.0f, 32.0f));

	LootFooter = MakeText(TEXT("LootFooter"), 11, CWUITheme::TextMuted);
	LootFooter->SetText(FText::FromString(TEXT("点击物品行收入行囊  ·  [R] 全部拾取  ·  [E/Esc] 关闭")));
	AddToPanel(LootPanel, LootFooter, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(420.0f, 20.0f));
}
void UCWHUDRootWidget::BuildPickpocketing()
{
	if (CustomLootingWidget)
	{
		return;
	}

	auto AddFill = [this](UCanvasPanel* Parent, UWidget* Child)
	{
		if (!Parent || !Child)
		{
			return;
		}
		if (UCanvasPanelSlot* FillSlot = Parent->AddChildToCanvas(Child))
		{
			FillSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
			FillSlot->SetAlignment(FVector2D(0.0f, 0.0f));
			FillSlot->SetOffsets(FMargin(0.0f));
		}
	};

	auto CenterButtonText = [](UButton* Button, UTextBlock* Text)
	{
		if (!Button || !Text)
		{
			return;
		}
		Text->SetJustification(ETextJustify::Center);
		Button->SetContent(Text);
		if (UButtonSlot* ButtonSlot = Cast<UButtonSlot>(Text->Slot))
		{
			ButtonSlot->SetPadding(FMargin(0.0f));
			ButtonSlot->SetHorizontalAlignment(HAlign_Center);
			ButtonSlot->SetVerticalAlignment(VAlign_Center);
		}
	};

	PickpocketScrim = MakeImage(TEXT("PickpocketScrim"), CWUITheme::ScreenScrim);
	PickpocketScrim->SetVisibility(ESlateVisibility::Collapsed);
	AddFill(ModalLayer, PickpocketScrim);

	PickpocketPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PickpocketPanel"));
	PickpocketPanel->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(ModalLayer, PickpocketPanel, FAnchors(0.5f, 0.5f, 0.5f, 0.5f),
		FVector2D(0.5f, 0.5f), FVector2D::ZeroVector, FVector2D(660.0f, 520.0f));

	PickpocketPanelBg = MakeImage(TEXT("PickpocketPanelBg"), CWUITheme::FallbackPanelBg);
	AddFill(PickpocketPanel, PickpocketPanelBg);

	PickpocketHeaderBg = MakeImage(TEXT("PickpocketHeaderBg"), CWUITheme::FallbackCardBg);
	AddToPanel(PickpocketPanel, PickpocketHeaderBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(24.0f, 28.0f), FVector2D(0.0f, 46.0f));

	PickpocketTitle = MakeText(TEXT("PickpocketTitle"), 18, CWUITheme::GoldTitle);
	PickpocketTitle->SetText(FText::FromString(TEXT("顺手牵羊")));
	AddToPanel(PickpocketPanel, PickpocketTitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(360.0f, 28.0f));

	PickpocketCloseButton = MakeButton(TEXT("PickpocketCloseButton"),
		TEXT("UI_Btn_DangerNormal"), TEXT("UI_Btn_DangerHover"),
		FLinearColor(0.10f, 0.13f, 0.18f, 0.90f), FLinearColor(0.75f, 0.18f, 0.18f, 0.95f), true);
	PickpocketCloseButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePickpocketCloseClicked);
	PickpocketCloseButtonText = MakeText(TEXT("PickpocketCloseButtonText"), 12, CWUITheme::TextPrimary);
	PickpocketCloseButtonText->SetText(FText::FromString(TEXT("✕ 收手 [Esc]")));
	CenterButtonText(PickpocketCloseButton, PickpocketCloseButtonText);
	AddToPanel(PickpocketPanel, PickpocketCloseButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(112.0f, 28.0f));

	PickpocketStatsBg = MakeImage(TEXT("PickpocketStatsBg"), CWUITheme::FallbackCardBg);
	AddToPanel(PickpocketPanel, PickpocketStatsBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(0.0f, 30.0f));

	PickpocketStatsText = MakeText(TEXT("PickpocketStatsText"), 12, CWUITheme::TextSecondary);
	AddToPanel(PickpocketPanel, PickpocketStatsText, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(560.0f, 22.0f));

	PickpocketStealTabButton = MakeButton(TEXT("PickpocketStealTabButton"),
		TEXT("UI_Tab_NavInactive"), TEXT("UI_Tab_NavActive"),
		CWUITheme::FallbackCardBg, CWUITheme::GoldBorder, true);
	PickpocketStealTabButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePickpocketStealTabClicked);
	PickpocketStealTabText = MakeText(TEXT("PickpocketStealTabText"), 12, CWUITheme::GoldTitle);
	PickpocketStealTabText->SetText(FText::FromString(TEXT("口袋窃取 (Steal)")));
	CenterButtonText(PickpocketStealTabButton, PickpocketStealTabText);
	AddToPanel(PickpocketPanel, PickpocketStealTabButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(280.0f, 28.0f));

	PickpocketPlantTabButton = MakeButton(TEXT("PickpocketPlantTabButton"),
		TEXT("UI_Tab_NavInactive"), TEXT("UI_Tab_NavActive"),
		CWUITheme::FallbackCardBg, CWUITheme::VitalAP, true);
	PickpocketPlantTabButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePickpocketPlantTabClicked);
	PickpocketPlantTabText = MakeText(TEXT("PickpocketPlantTabText"), 12, CWUITheme::TextSecondary);
	PickpocketPlantTabText->SetText(FText::FromString(TEXT("潜行塞入 / 栽赃 (Plant)")));
	CenterButtonText(PickpocketPlantTabButton, PickpocketPlantTabText);
	AddToPanel(PickpocketPanel, PickpocketPlantTabButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(280.0f, 28.0f));

	PickpocketListBg = MakeImage(TEXT("PickpocketListBg"), CWUITheme::FallbackSubBg);
	AddToPanel(PickpocketPanel, PickpocketListBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f));

	auto BuildPickpocketRows = [this](TArray<FPickpocketRowWidgets>& Rows,
		const TCHAR* Prefix, bool bPlantRows)
	{
		Rows.Reserve(6);
		for (int32 RowIndex = 0; RowIndex < 6; ++RowIndex)
		{
			FPickpocketRowWidgets Row;
			Row.Button = MakeButton(*FString::Printf(TEXT("%sRowButton_%d"), Prefix, RowIndex),
				TEXT("UI_Row_ListCard"), TEXT("UI_Row_ListCard"),
				CWUITheme::FallbackCardBg, CWUITheme::FallbackCardHover, true,
				CWUITheme::SpriteNormal, CWUITheme::SpriteHover);
			if (bPlantRows)
			{
				switch (RowIndex)
				{
				case 0: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePickpocketPlantRow0Clicked); break;
				case 1: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePickpocketPlantRow1Clicked); break;
				case 2: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePickpocketPlantRow2Clicked); break;
				case 3: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePickpocketPlantRow3Clicked); break;
				case 4: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePickpocketPlantRow4Clicked); break;
				default: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePickpocketPlantRow5Clicked); break;
				}
			}
			else
			{
				switch (RowIndex)
				{
				case 0: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePickpocketStealRow0Clicked); break;
				case 1: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePickpocketStealRow1Clicked); break;
				case 2: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePickpocketStealRow2Clicked); break;
				case 3: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePickpocketStealRow3Clicked); break;
				case 4: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePickpocketStealRow4Clicked); break;
				default: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePickpocketStealRow5Clicked); break;
				}
			}
			AddToPanel(PickpocketPanel, Row.Button, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
				FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(0.0f, 44.0f));

			Row.Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),
				*FString::Printf(TEXT("%sRowCanvas_%d"), Prefix, RowIndex));
			Row.Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			Row.Button->SetContent(Row.Canvas);
			if (UButtonSlot* ButtonSlot = Cast<UButtonSlot>(Row.Canvas->Slot))
			{
				ButtonSlot->SetPadding(FMargin(0.0f));
				ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
				ButtonSlot->SetVerticalAlignment(VAlign_Fill);
			}

			Row.Icon = MakeImage(*FString::Printf(TEXT("%sRowIcon_%d"), Prefix, RowIndex), CWUITheme::TextSecondary);
			AddToPanel(Row.Canvas, Row.Icon, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
				FVector2D(0.0f, 0.0f), FVector2D(12.0f, 8.0f), FVector2D(28.0f, 28.0f));

			Row.Name = MakeText(*FString::Printf(TEXT("%sRowName_%d"), Prefix, RowIndex), 14, CWUITheme::TextPrimary);
			Row.Name->SetClipping(EWidgetClipping::ClipToBounds);
			Row.Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
			AddToPanel(Row.Canvas, Row.Name, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
				FVector2D(0.0f, 0.0f), FVector2D(48.0f, 11.0f), FVector2D(210.0f, 22.0f));

			Row.Detail = MakeText(*FString::Printf(TEXT("%sRowDetail_%d"), Prefix, RowIndex), 11, CWUITheme::TextSecondary);
			AddToPanel(Row.Canvas, Row.Detail, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
				FVector2D(0.0f, 0.0f), FVector2D(0.0f, 12.0f), FVector2D(180.0f, 20.0f));

			Row.Action = MakeText(*FString::Printf(TEXT("%sRowAction_%d"), Prefix, RowIndex), 12,
				bPlantRows ? CWUITheme::VitalAP : CWUITheme::GoldTitle);
			Row.Action->SetText(FText::FromString(bPlantRows ? TEXT("暗中塞入") : TEXT("窃取")));
			Row.Action->SetJustification(ETextJustify::Right);
			AddToPanel(Row.Canvas, Row.Action, FAnchors(1.0f, 0.0f, 1.0f, 0.0f),
				FVector2D(1.0f, 0.0f), FVector2D(-14.0f, 12.0f), FVector2D(114.0f, 20.0f));

			Rows.Add(Row);
		}
	};

	BuildPickpocketRows(PickpocketStealRows, TEXT("PickpocketSteal"), false);
	BuildPickpocketRows(PickpocketPlantRows, TEXT("PickpocketPlant"), true);

	PickpocketEmpty = MakeText(TEXT("PickpocketEmpty"), 13, CWUITheme::TextMuted);
	PickpocketEmpty->SetText(FText::FromString(TEXT("目标随身口袋空空如也。")));
	PickpocketEmpty->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(PickpocketPanel, PickpocketEmpty, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(420.0f, 24.0f));

	PickpocketWarningBg = MakeImage(TEXT("PickpocketWarningBg"), FLinearColor(0.08f, 0.03f, 0.03f, 0.92f));
	AddToPanel(PickpocketPanel, PickpocketWarningBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(0.0f, 50.0f));

	PickpocketWarningText = MakeText(TEXT("PickpocketWarningText"), 12, CWUITheme::VitalDanger);
	PickpocketWarningText->SetText(FText::FromString(TEXT("失手被抓获将立即触发守卫追捕并追加悬赏")));
	AddToPanel(PickpocketPanel, PickpocketWarningText, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(560.0f, 20.0f));

	PickpocketFooter = MakeText(TEXT("PickpocketFooter"), 11, CWUITheme::TextSecondary);
	AddToPanel(PickpocketPanel, PickpocketFooter, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(560.0f, 20.0f));
}
void UCWHUDRootWidget::RefreshLooting(const FCWLootingViewModel& ViewModel,
	float ViewW, float ViewH, float S)
{
	if (CustomLootingWidget)
	{
		bLastLootVisible = ViewModel.bVisible;
		bLastLootUMGActive = ViewModel.bVisible;
		LastLootTitle = ViewModel.bVisible ? ViewModel.TitleText.ToString() : TEXT("");
		LastLootEmpty = ViewModel.bVisible ? ViewModel.EmptyText.ToString() : TEXT("");
		LastLootItemCount = ViewModel.bVisible ? ViewModel.TotalItemCount : 0;
		LastLootVisibleItemCount = ViewModel.bVisible ? FMath::Min(ViewModel.Rows.Num(), 8) : 0;
		CustomLootingWidget->ApplyLootingViewModel(ViewModel);
		return;
	}

	if (!LootPanel || !LootScrim)
	{
		return;
	}

	const bool bShow = ViewModel.bVisible;
	bLastLootVisible = bShow;
	bLastLootUMGActive = bShow;
	LootScrim->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	LootPanel->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!bShow)
	{
		for (FLootRowWidgets& Row : LootRows)
		{
			Row.Button->SetVisibility(ESlateVisibility::Collapsed);
			Row.SourceIndex = INDEX_NONE;
		}
		LastLootTitle.Empty();
		LastLootEmpty.Empty();
		LastLootItemCount = 0;
		LastLootVisibleItemCount = 0;
		return;
	}

	const float ModalW = FMath::Max(360.0f * S, FMath::Min(660.0f * S, ViewW - 72.0f * S));
	const float ModalH = FMath::Max(260.0f * S, FMath::Min(500.0f * S, ViewH - 32.0f * S));
	SetSlotPosSize(LootPanel, FVector2D::ZeroVector, FVector2D(ModalW, ModalH));

	const FCWModalChromeLayout L = FCWModalChromeLayout::Build(
		0.0f, 0.0f, ModalW, ModalH, 46.0f, 44.0f, 22.0f, 38.0f, S);

	SetSlotPosSize(LootHeaderBg, FVector2D(L.BannerX, L.BannerY), FVector2D(L.BannerW, L.BannerH));
	SetSlotPosSize(LootTitle, FVector2D(L.HeaderLeftX, L.BannerY + 11.0f * S),
		FVector2D(FMath::Min(360.0f * S, L.BannerW - 140.0f * S), 28.0f * S));
	LootTitle->SetText(ViewModel.TitleText);
	SetFontSize(LootTitle, 18.0f * S);

	const float CloseW = 108.0f * S;
	const float CloseH = 28.0f * S;
	const float CloseX = L.HeaderRightX - CloseW;
	const float CloseY = L.BannerY + (L.BannerH - CloseH) * 0.5f;
	SetSlotPosSize(LootCloseButton, FVector2D(CloseX, CloseY), FVector2D(CloseW, CloseH));
	SetFontSize(LootCloseButtonText, 12.0f * S);

	SetSlotPosSize(LootSubBg, FVector2D(L.ContentX, L.ContentY), FVector2D(L.ContentW, L.ContentH));
	SetFontSize(LootEmpty, 13.0f * S);
	SetFontSize(LootTakeAllButtonText, 12.0f * S);
	SetFontSize(LootFooter, 11.0f * S);

	const float RowX = L.ContentX + 12.0f * S;
	const float RowW = L.ContentW - 24.0f * S;
	const float RowH = 44.0f * S;
	const float RowGap = 6.0f * S;
	float ItemY = L.ContentY + 12.0f * S;
	const float MaxItemY = L.ContentY + L.ContentH - 12.0f * S;
	int32 VisibleItems = 0;

	for (int32 RowIndex = 0; RowIndex < LootRows.Num(); ++RowIndex)
	{
		FLootRowWidgets& Row = LootRows[RowIndex];
		const FCWLootRowViewModel* RowModel = ViewModel.Rows.IsValidIndex(RowIndex)
			? &ViewModel.Rows[RowIndex]
			: nullptr;
		const bool bValid = RowModel && RowModel->bVisible && (ItemY + RowH <= MaxItemY);
		Row.Button->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bValid)
		{
			Row.SourceIndex = INDEX_NONE;
			continue;
		}

		Row.SourceIndex = RowModel->SourceIndex;
		++VisibleItems;

		SetSlotPosSize(Row.Button, FVector2D(RowX, ItemY), FVector2D(RowW, RowH));
		SetSlotPosSize(Row.Canvas, FVector2D::ZeroVector, FVector2D(RowW, RowH));
		SetSlotPosSize(Row.Icon, FVector2D(12.0f * S, 8.0f * S), FVector2D(28.0f * S, 28.0f * S));

		const bool bHasIcon = ApplyTextureOrTint(
			Row.Icon, RowModel->IconAssetId, CWUITheme::TextSecondary);
		Row.Icon->SetVisibility(bHasIcon ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

		Row.Name->SetText(RowModel->NameText);
		SetTextColor(Row.Name, RowModel->NameColor);
		SetFontSize(Row.Name, 14.0f * S);
		SetSlotPosSize(Row.Name, FVector2D((bHasIcon ? 48.0f : 14.0f) * S, 11.0f * S),
			FVector2D(FMath::Max(100.0f * S, RowW - 320.0f * S), 22.0f * S));

		Row.Detail->SetText(RowModel->DetailText);
		SetFontSize(Row.Detail, 11.0f * S);
		SetSlotPosSize(Row.Detail, FVector2D(RowW - 260.0f * S, 12.0f * S),
			FVector2D(160.0f * S, 20.0f * S));

		Row.Action->SetText(RowModel->ActionText);
		SetTextColor(Row.Action, RowModel->ActionColor);
		SetFontSize(Row.Action, 12.0f * S);
		SetSlotPosSize(Row.Action, FVector2D(RowW - 84.0f * S, 12.0f * S),
			FVector2D(70.0f * S, 20.0f * S));

		ItemY += RowH + RowGap;
	}

	LootEmpty->SetVisibility(ViewModel.bShowEmpty
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SetSlotPosSize(LootEmpty, FVector2D(L.ContentX + 20.0f * S, L.ContentY + 30.0f * S),
		FVector2D(FMath::Max(180.0f * S, L.ContentW - 40.0f * S), 24.0f * S));
	LootEmpty->SetText(ViewModel.EmptyText);

	const float TakeAllY = L.ContentY + L.ContentH + 8.0f * S;
	SetSlotPosSize(LootTakeAllButton, FVector2D(L.ContentX, TakeAllY), FVector2D(166.0f * S, 32.0f * S));
	SetSlotPosSize(LootFooter, FVector2D(L.ContentX + 184.0f * S, TakeAllY + 8.0f * S),
		FVector2D(FMath::Max(160.0f * S, L.ContentW - 184.0f * S), 20.0f * S));

	LastLootTitle = ViewModel.TitleText.ToString();
	LastLootEmpty = ViewModel.EmptyText.ToString();
	LastLootItemCount = ViewModel.TotalItemCount;
	LastLootVisibleItemCount = VisibleItems;
}
void UCWHUDRootWidget::RefreshPickpocketing(const FCWPickpocketViewModel& ViewModel,
	float ViewW, float ViewH, float S)
{
	if (CustomLootingWidget)
	{
		bLastPickpocketVisible = ViewModel.bVisible;
		bLastPickpocketUMGActive = ViewModel.bVisible;
		LastPickpocketTitle = ViewModel.bVisible ? ViewModel.TitleText.ToString() : TEXT("");
		LastPickpocketStealCount = ViewModel.bVisible ? ViewModel.StealCount : 0;
		LastPickpocketVisibleStealCount = ViewModel.bVisible ? FMath::Min(ViewModel.StealRows.Num(), 6) : 0;
		LastPickpocketPlantCount = ViewModel.bVisible ? ViewModel.PlantCount : 0;
		bLastPickpocketPlantTab = ViewModel.bVisible && ViewModel.bPlantTab;
		CustomLootingWidget->ApplyPickpocketViewModel(ViewModel);
		return;
	}

	if (!PickpocketPanel || !PickpocketScrim)
	{
		return;
	}

	const bool bShow = ViewModel.bVisible;
	bLastPickpocketVisible = bShow;
	bLastPickpocketUMGActive = bShow;
	PickpocketScrim->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	PickpocketPanel->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!bShow)
	{
		for (FPickpocketRowWidgets& Row : PickpocketStealRows)
		{
			Row.Button->SetVisibility(ESlateVisibility::Collapsed);
			Row.SourceIndex = INDEX_NONE;
		}
		for (FPickpocketRowWidgets& Row : PickpocketPlantRows)
		{
			Row.Button->SetVisibility(ESlateVisibility::Collapsed);
			Row.SourceIndex = INDEX_NONE;
		}
		LastPickpocketTitle.Empty();
		LastPickpocketStealCount = 0;
		LastPickpocketVisibleStealCount = 0;
		LastPickpocketPlantCount = 0;
		bLastPickpocketPlantTab = false;
		return;
	}

	const float ModalW = FMath::Max(360.0f * S, FMath::Min(660.0f * S, ViewW - 72.0f * S));
	const float ModalH = FMath::Max(300.0f * S, FMath::Min(520.0f * S, ViewH - 32.0f * S));
	SetSlotPosSize(PickpocketPanel, FVector2D::ZeroVector, FVector2D(ModalW, ModalH));

	const FCWModalChromeLayout L = FCWModalChromeLayout::Build(
		0.0f, 0.0f, ModalW, ModalH, 46.0f, 58.0f, 22.0f, 38.0f, S);

	SetSlotPosSize(PickpocketHeaderBg, FVector2D(L.BannerX, L.BannerY), FVector2D(L.BannerW, L.BannerH));
	PickpocketTitle->SetText(ViewModel.TitleText);
	SetFontSize(PickpocketTitle, 18.0f * S);
	SetSlotPosSize(PickpocketTitle, FVector2D(L.HeaderLeftX, L.BannerY + 11.0f * S),
		FVector2D(FMath::Min(380.0f * S, L.BannerW - 150.0f * S), 28.0f * S));

	const float CloseW = 112.0f * S;
	const float CloseH = 28.0f * S;
	const float CloseX = L.HeaderRightX - CloseW;
	const float CloseY = L.BannerY + (L.BannerH - CloseH) * 0.5f;
	SetSlotPosSize(PickpocketCloseButton, FVector2D(CloseX, CloseY), FVector2D(CloseW, CloseH));
	SetFontSize(PickpocketCloseButtonText, 12.0f * S);

	SetSlotPosSize(PickpocketStatsBg, FVector2D(L.ContentX, L.ContentY), FVector2D(L.ContentW, 30.0f * S));
	PickpocketStatsText->SetText(ViewModel.StatsText);
	SetFontSize(PickpocketStatsText, 12.0f * S);
	SetSlotPosSize(PickpocketStatsText, FVector2D(L.ContentX + 16.0f * S, L.ContentY + 6.0f * S),
		FVector2D(FMath::Max(180.0f * S, L.ContentW - 32.0f * S), 20.0f * S));

	const float TabY = L.ContentY + 38.0f * S;
	const float TabW = (L.ContentW - 10.0f * S) * 0.5f;
	const float TabH = 28.0f * S;
	SetSlotPosSize(PickpocketStealTabButton, FVector2D(L.ContentX, TabY), FVector2D(TabW, TabH));
	SetSlotPosSize(PickpocketPlantTabButton, FVector2D(L.ContentX + TabW + 10.0f * S, TabY),
		FVector2D(TabW, TabH));
	SetFontSize(PickpocketStealTabText, 12.0f * S);
	SetFontSize(PickpocketPlantTabText, 12.0f * S);
	SetTextColor(PickpocketStealTabText, ViewModel.StealTabColor);
	SetTextColor(PickpocketPlantTabText, ViewModel.PlantTabColor);

	const float ListY = TabY + TabH + 8.0f * S;
	const float ListH = FMath::Max(100.0f * S, (L.ContentY + L.ContentH) - ListY);
	SetSlotPosSize(PickpocketListBg, FVector2D(L.ContentX, ListY), FVector2D(L.ContentW, ListH));

	const float RowX = L.ContentX + 10.0f * S;
	const float RowW = L.ContentW - 20.0f * S;
	const float RowH = 44.0f * S;
	const float RowGap = 6.0f * S;
	const float MaxRowY = ListY + ListH - 10.0f * S;
	float ItemY = ListY + 10.0f * S;
	int32 VisibleSteals = 0;

	for (int32 RowIndex = 0; RowIndex < PickpocketStealRows.Num(); ++RowIndex)
	{
		FPickpocketRowWidgets& Row = PickpocketStealRows[RowIndex];
		const FCWPickpocketRowViewModel* RowModel = ViewModel.StealRows.IsValidIndex(RowIndex)
			? &ViewModel.StealRows[RowIndex]
			: nullptr;
		const bool bValid = RowModel && RowModel->bVisible && (ItemY + RowH <= MaxRowY);
		Row.Button->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		Row.SourceIndex = bValid ? RowModel->SourceIndex : INDEX_NONE;
		if (!bValid)
		{
			continue;
		}

		++VisibleSteals;
		SetSlotPosSize(Row.Button, FVector2D(RowX, ItemY), FVector2D(RowW, RowH));
		SetSlotPosSize(Row.Canvas, FVector2D::ZeroVector, FVector2D(RowW, RowH));
		SetSlotPosSize(Row.Icon, FVector2D(12.0f * S, 9.0f * S), FVector2D(28.0f * S, 28.0f * S));

		const bool bHasIcon = ApplyTextureOrTint(
			Row.Icon, RowModel->IconAssetId, CWUITheme::TextSecondary);
		Row.Icon->SetVisibility(bHasIcon ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

		Row.Name->SetText(RowModel->NameText);
		SetTextColor(Row.Name, CWUITheme::TextPrimary);
		SetFontSize(Row.Name, 14.0f * S);
		SetSlotPosSize(Row.Name, FVector2D((bHasIcon ? 48.0f : 14.0f) * S, 12.0f * S),
			FVector2D(FMath::Max(100.0f * S, RowW - 380.0f * S), 22.0f * S));

		Row.Detail->SetText(RowModel->DetailText);
		SetFontSize(Row.Detail, 11.0f * S);
		SetSlotPosSize(Row.Detail, FVector2D(RowW - 330.0f * S, 13.0f * S),
			FVector2D(180.0f * S, 20.0f * S));

		Row.Action->SetText(RowModel->ActionText);
		SetTextColor(Row.Action, RowModel->ActionColor);
		SetFontSize(Row.Action, 12.0f * S);
		SetSlotPosSize(Row.Action, FVector2D(RowW - 128.0f * S, 12.0f * S),
			FVector2D(114.0f * S, 20.0f * S));

		ItemY += RowH + RowGap;
	}

	float PlantItemY = ListY + 10.0f * S;
	int32 VisiblePlants = 0;
	for (int32 RowIndex = 0; RowIndex < PickpocketPlantRows.Num(); ++RowIndex)
	{
		FPickpocketRowWidgets& Row = PickpocketPlantRows[RowIndex];
		const FCWPickpocketRowViewModel* RowModel = ViewModel.PlantRows.IsValidIndex(RowIndex)
			? &ViewModel.PlantRows[RowIndex]
			: nullptr;
		const bool bValid = RowModel && RowModel->bVisible && (PlantItemY + RowH <= MaxRowY);
		Row.Button->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		Row.SourceIndex = bValid ? RowModel->SourceIndex : INDEX_NONE;
		if (!bValid)
		{
			continue;
		}

		++VisiblePlants;
		SetSlotPosSize(Row.Button, FVector2D(RowX, PlantItemY), FVector2D(RowW, RowH));
		SetSlotPosSize(Row.Canvas, FVector2D::ZeroVector, FVector2D(RowW, RowH));
		SetSlotPosSize(Row.Icon, FVector2D(12.0f * S, 9.0f * S), FVector2D(28.0f * S, 28.0f * S));

		const bool bHasIcon = ApplyTextureOrTint(
			Row.Icon, RowModel->IconAssetId, CWUITheme::TextSecondary);
		Row.Icon->SetVisibility(bHasIcon ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

		Row.Name->SetText(RowModel->NameText);
		SetTextColor(Row.Name, CWUITheme::TextPrimary);
		SetFontSize(Row.Name, 14.0f * S);
		SetSlotPosSize(Row.Name, FVector2D((bHasIcon ? 48.0f : 14.0f) * S, 12.0f * S),
			FVector2D(FMath::Max(100.0f * S, RowW - 260.0f * S), 22.0f * S));

		Row.Detail->SetText(RowModel->DetailText);
		SetFontSize(Row.Detail, 11.0f * S);
		SetSlotPosSize(Row.Detail, FVector2D(RowW - 250.0f * S, 13.0f * S),
			FVector2D(150.0f * S, 20.0f * S));

		Row.Action->SetText(RowModel->ActionText);
		SetTextColor(Row.Action, RowModel->ActionColor);
		SetFontSize(Row.Action, 12.0f * S);
		SetSlotPosSize(Row.Action, FVector2D(RowW - 128.0f * S, 12.0f * S),
			FVector2D(114.0f * S, 20.0f * S));

		PlantItemY += RowH + RowGap;
	}

	PickpocketEmpty->SetVisibility(ViewModel.bShowEmpty
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	PickpocketEmpty->SetText(ViewModel.EmptyText);
	SetFontSize(PickpocketEmpty, 13.0f * S);
	SetSlotPosSize(PickpocketEmpty, FVector2D(L.ContentX + 18.0f * S, ListY + 22.0f * S),
		FVector2D(FMath::Max(180.0f * S, L.ContentW - 36.0f * S), 24.0f * S));

	const float WarningY = L.ContentY + L.ContentH + 8.0f * S;
	SetSlotPosSize(PickpocketWarningBg, FVector2D(L.ContentX, WarningY), FVector2D(L.ContentW, 50.0f * S));
	SetSlotPosSize(PickpocketWarningText, FVector2D(L.ContentX + 16.0f * S, WarningY + 7.0f * S),
		FVector2D(FMath::Max(180.0f * S, L.ContentW - 32.0f * S), 20.0f * S));
	SetFontSize(PickpocketWarningText, 12.0f * S);
	SetSlotPosSize(PickpocketFooter, FVector2D(L.ContentX + 16.0f * S, WarningY + 27.0f * S),
		FVector2D(FMath::Max(180.0f * S, L.ContentW - 32.0f * S), 20.0f * S));
	SetFontSize(PickpocketFooter, 11.0f * S);
	PickpocketFooter->SetText(ViewModel.FooterText);

	LastPickpocketTitle = ViewModel.TitleText.ToString();
	LastPickpocketStealCount = ViewModel.StealCount;
	LastPickpocketVisibleStealCount = VisibleSteals;
	LastPickpocketPlantCount = ViewModel.PlantCount;
	bLastPickpocketPlantTab = ViewModel.bPlantTab;
}
void UCWHUDRootWidget::HandleLootCloseClicked()
{
	if (LootingController)
	{
		LootingController->RequestCloseLooting();
	}
}
void UCWHUDRootWidget::HandleLootTakeAllClicked()
{
	if (LootingController)
	{
		LootingController->RequestTakeAll();
	}
}
void UCWHUDRootWidget::HandleLootRow0Clicked()
{
	if (LootingController && LootRows.IsValidIndex(0) && LootRows[0].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestLootRow(LootRows[0].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLootRow1Clicked()
{
	if (LootingController && LootRows.IsValidIndex(1) && LootRows[1].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestLootRow(LootRows[1].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLootRow2Clicked()
{
	if (LootingController && LootRows.IsValidIndex(2) && LootRows[2].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestLootRow(LootRows[2].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLootRow3Clicked()
{
	if (LootingController && LootRows.IsValidIndex(3) && LootRows[3].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestLootRow(LootRows[3].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLootRow4Clicked()
{
	if (LootingController && LootRows.IsValidIndex(4) && LootRows[4].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestLootRow(LootRows[4].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLootRow5Clicked()
{
	if (LootingController && LootRows.IsValidIndex(5) && LootRows[5].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestLootRow(LootRows[5].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLootRow6Clicked()
{
	if (LootingController && LootRows.IsValidIndex(6) && LootRows[6].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestLootRow(LootRows[6].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLootRow7Clicked()
{
	if (LootingController && LootRows.IsValidIndex(7) && LootRows[7].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestLootRow(LootRows[7].SourceIndex);
	}
}
void UCWHUDRootWidget::HandlePickpocketCloseClicked()
{
	if (LootingController)
	{
		LootingController->RequestClosePickpocket();
	}
}
void UCWHUDRootWidget::HandlePickpocketStealTabClicked()
{
	if (LootingController)
	{
		LootingController->RequestPickpocketTab(false);
	}
}
void UCWHUDRootWidget::HandlePickpocketPlantTabClicked()
{
	if (LootingController)
	{
		LootingController->RequestPickpocketTab(true);
	}
}
void UCWHUDRootWidget::HandlePickpocketStealRow0Clicked()
{
	if (LootingController && PickpocketStealRows.IsValidIndex(0)
		&& PickpocketStealRows[0].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestStealRow(PickpocketStealRows[0].SourceIndex);
	}
}
void UCWHUDRootWidget::HandlePickpocketStealRow1Clicked()
{
	if (LootingController && PickpocketStealRows.IsValidIndex(1)
		&& PickpocketStealRows[1].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestStealRow(PickpocketStealRows[1].SourceIndex);
	}
}
void UCWHUDRootWidget::HandlePickpocketStealRow2Clicked()
{
	if (LootingController && PickpocketStealRows.IsValidIndex(2)
		&& PickpocketStealRows[2].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestStealRow(PickpocketStealRows[2].SourceIndex);
	}
}
void UCWHUDRootWidget::HandlePickpocketStealRow3Clicked()
{
	if (LootingController && PickpocketStealRows.IsValidIndex(3)
		&& PickpocketStealRows[3].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestStealRow(PickpocketStealRows[3].SourceIndex);
	}
}
void UCWHUDRootWidget::HandlePickpocketStealRow4Clicked()
{
	if (LootingController && PickpocketStealRows.IsValidIndex(4)
		&& PickpocketStealRows[4].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestStealRow(PickpocketStealRows[4].SourceIndex);
	}
}
void UCWHUDRootWidget::HandlePickpocketStealRow5Clicked()
{
	if (LootingController && PickpocketStealRows.IsValidIndex(5)
		&& PickpocketStealRows[5].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestStealRow(PickpocketStealRows[5].SourceIndex);
	}
}
void UCWHUDRootWidget::HandlePickpocketPlantRow0Clicked()
{
	if (LootingController && PickpocketPlantRows.IsValidIndex(0)
		&& PickpocketPlantRows[0].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestPlantRow(PickpocketPlantRows[0].SourceIndex);
	}
}
void UCWHUDRootWidget::HandlePickpocketPlantRow1Clicked()
{
	if (LootingController && PickpocketPlantRows.IsValidIndex(1)
		&& PickpocketPlantRows[1].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestPlantRow(PickpocketPlantRows[1].SourceIndex);
	}
}
void UCWHUDRootWidget::HandlePickpocketPlantRow2Clicked()
{
	if (LootingController && PickpocketPlantRows.IsValidIndex(2)
		&& PickpocketPlantRows[2].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestPlantRow(PickpocketPlantRows[2].SourceIndex);
	}
}
void UCWHUDRootWidget::HandlePickpocketPlantRow3Clicked()
{
	if (LootingController && PickpocketPlantRows.IsValidIndex(3)
		&& PickpocketPlantRows[3].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestPlantRow(PickpocketPlantRows[3].SourceIndex);
	}
}
void UCWHUDRootWidget::HandlePickpocketPlantRow4Clicked()
{
	if (LootingController && PickpocketPlantRows.IsValidIndex(4)
		&& PickpocketPlantRows[4].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestPlantRow(PickpocketPlantRows[4].SourceIndex);
	}
}
void UCWHUDRootWidget::HandlePickpocketPlantRow5Clicked()
{
	if (LootingController && PickpocketPlantRows.IsValidIndex(5)
		&& PickpocketPlantRows[5].SourceIndex != INDEX_NONE)
	{
		LootingController->RequestPlantRow(PickpocketPlantRows[5].SourceIndex);
	}
}

void UCWHUDRootWidget::HandleLootingWidgetAction(ECWLootingAction Action, int32 Value)
{
	if (!LootingController)
	{
		return;
	}

	switch (Action)
	{
	case ECWLootingAction::Close:
		if (LootingController->GetPickpocketViewModel().bVisible)
		{
			LootingController->RequestClosePickpocket();
		}
		else
		{
			LootingController->RequestCloseLooting();
		}
		break;
	case ECWLootingAction::TakeAll:
		LootingController->RequestTakeAll();
		break;
	case ECWLootingAction::LootRow:
		LootingController->RequestLootRow(Value);
		break;
	case ECWLootingAction::SelectStealTab:
		LootingController->RequestPickpocketTab(false);
		break;
	case ECWLootingAction::SelectPlantTab:
		LootingController->RequestPickpocketTab(true);
		break;
	case ECWLootingAction::StealRow:
		LootingController->RequestStealRow(Value);
		break;
	case ECWLootingAction::PlantRow:
		LootingController->RequestPlantRow(Value);
		break;
	default:
		break;
	}
}
