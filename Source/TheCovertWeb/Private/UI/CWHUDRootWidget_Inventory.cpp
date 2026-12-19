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
#include "Core/CWProjectSettings.h"
#include "UI/CWInventoryController.h"
#include "UI/CWInventoryScreenWidget.h"
#include "UI/CWDocumentController.h"
#include "UI/CWDocumentReaderWidget.h"
#include "UI/CWDocumentViewModel.h"
#include "UI/CWHUDRootWidgetInternal.h"

using namespace CWHUDRootWidgetInternal;

void UCWHUDRootWidget::BuildInventory()
{
	// Stage 4：优先使用所见即所得的背包主界面 WBP（内部嵌套 WBP_CWInventorySlot 子部件）；
	// 仅当配置缺失/加载失败时才回退下方旧的 C++ 程序化构建。
	UCWInventoryScreenWidget* InventoryScreenWidget = nullptr;
	if (const UCWProjectSettings* Settings = UCWProjectSettings::Get())
	{
		if (const TSubclassOf<UCWInventoryScreenWidget> ScreenClass = Settings->ResolveInventoryScreenWidgetClass())
		{
			InventoryScreenWidget = CreateWidget<UCWInventoryScreenWidget>(this, ScreenClass);
		}
	}
	if (InventoryScreenWidget)
	{
		InventoryScreenWidget->SetVisibility(ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot* ScreenSlot = ModalLayer ? ModalLayer->AddChildToCanvas(InventoryScreenWidget) : nullptr)
		{
			ScreenSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
			ScreenSlot->SetAlignment(FVector2D(0.0f, 0.0f));
			ScreenSlot->SetOffsets(FMargin(0.0f));
			CustomInventoryScreenWidget = InventoryScreenWidget;
			InventoryController = NewObject<UCWInventoryController>(this);
			InventoryController->Initialize(CustomInventoryScreenWidget);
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

	InventoryScrim = MakeImage(TEXT("InventoryScrim"), CWUITheme::ScreenScrim);
	InventoryScrim->SetVisibility(ESlateVisibility::Collapsed);
	AddFill(ModalLayer, InventoryScrim);

	InventoryPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("InventoryPanel"));
	InventoryPanel->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(ModalLayer, InventoryPanel, FAnchors(0.5f, 0.5f, 0.5f, 0.5f),
		FVector2D(0.5f, 0.5f), FVector2D::ZeroVector, FVector2D(1040.0f, 610.0f));

	InventoryPanelBg = MakeImage(TEXT("InventoryPanelBg"), CWUITheme::FallbackPanelBg);
	AddFill(InventoryPanel, InventoryPanelBg);

	InventoryHeaderBg = MakeImage(TEXT("InventoryHeaderBg"), CWUITheme::FallbackCardBg);
	AddToPanel(InventoryPanel, InventoryHeaderBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(56.0f, 28.0f), FVector2D(928.0f, 48.0f));

	InventoryCharTabButton = MakeButton(TEXT("InventoryCharTabButton"),
		TEXT("UI_Tab_NavInactive"), TEXT("UI_Tab_NavActive"),
		CWUITheme::FallbackCardBg, CWUITheme::FallbackCardHover, true);
	InventoryCharTabButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventoryCharacterTabClicked);
	AddToPanel(InventoryPanel, InventoryCharTabButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(150.0f, 28.0f));
	InventoryCharTabText = MakeText(TEXT("InventoryCharTabText"), 12, CWUITheme::TextSecondary);
	InventoryCharTabText->SetText(FText::FromString(TEXT("角色档案 [K]")));
	CenterButtonText(InventoryCharTabButton, InventoryCharTabText);

	InventoryActiveTabBg = MakeImage(TEXT("InventoryActiveTabBg"), FLinearColor(0.56f, 0.42f, 0.14f, 0.96f));
	AddToPanel(InventoryPanel, InventoryActiveTabBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(150.0f, 28.0f));

	InventoryActiveTabText = MakeText(TEXT("InventoryActiveTabText"), 12, CWUITheme::TextPrimary);
	InventoryActiveTabText->SetText(FText::FromString(TEXT("随身行囊 [I]")));
	InventoryActiveTabText->SetJustification(ETextJustify::Center);
	AddToPanel(InventoryPanel, InventoryActiveTabText, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(150.0f, 28.0f));

	InventoryCloseButton = MakeButton(TEXT("InventoryCloseButton"),
		TEXT("UI_Btn_DangerNormal"), TEXT("UI_Btn_DangerHover"),
		CWUITheme::FallbackCardBg, FLinearColor(0.75f, 0.18f, 0.18f, 0.95f), true);
	InventoryCloseButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventoryCloseClicked);
	AddToPanel(InventoryPanel, InventoryCloseButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(112.0f, 28.0f));
	InventoryCloseButtonText = MakeText(TEXT("InventoryCloseButtonText"), 11, CWUITheme::TextPrimary);
	InventoryCloseButtonText->SetText(FText::FromString(TEXT("✕ 关闭 [Esc]")));
	CenterButtonText(InventoryCloseButton, InventoryCloseButtonText);

	InventoryWealthText = MakeText(TEXT("InventoryWealthText"), 11, CWUITheme::GoldTitle);
	InventoryWealthText->SetJustification(ETextJustify::Right);
	AddToPanel(InventoryPanel, InventoryWealthText, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(400.0f, 28.0f));

	InventoryFilterBg = MakeImage(TEXT("InventoryFilterBg"), FLinearColor(0.02f, 0.028f, 0.042f, 0.7f));
	AddToPanel(InventoryPanel, InventoryFilterBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(0.0f, 26.0f));

	const TCHAR* FilterLabels[] = {
		TEXT("全部物品"), TEXT("药剂补给"), TEXT("文书密信"), TEXT("物证钥匙"), TEXT("财货器具")
	};
	InventoryFilterButtons.Reserve(5);
	InventoryFilterTexts.Reserve(5);
	for (int32 FilterIndex = 0; FilterIndex < 5; ++FilterIndex)
	{
		UButton* Button = MakeButton(*FString::Printf(TEXT("InventoryFilterButton_%d"), FilterIndex),
			TEXT("UI_Tab_NavInactive"), TEXT("UI_Tab_FilterSelected"),
			CWUITheme::FallbackCardBg, CWUITheme::FallbackCardHover, true);
		switch (FilterIndex)
		{
		case 0: Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventoryFilter0Clicked); break;
		case 1: Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventoryFilter1Clicked); break;
		case 2: Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventoryFilter2Clicked); break;
		case 3: Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventoryFilter3Clicked); break;
		default: Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventoryFilter4Clicked); break;
		}
		AddToPanel(InventoryPanel, Button, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(108.0f, 26.0f));

		UTextBlock* Label = MakeText(*FString::Printf(TEXT("InventoryFilterText_%d"), FilterIndex),
			11, CWUITheme::TextSecondary);
		Label->SetText(FText::FromString(FilterLabels[FilterIndex]));
		CenterButtonText(Button, Label);

		InventoryFilterButtons.Add(Button);
		InventoryFilterTexts.Add(Label);
	}

	InventoryGridBg = MakeImage(TEXT("InventoryGridBg"), CWUITheme::FallbackSubBg);
	AddToPanel(InventoryPanel, InventoryGridBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(574.0f, 420.0f));

	InventoryInspectorBg = MakeImage(TEXT("InventoryInspectorBg"), CWUITheme::FallbackSubBg);
	AddToPanel(InventoryPanel, InventoryInspectorBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(384.0f, 420.0f));

	InventorySlots.Reserve(20);
	for (int32 SlotIndex = 0; SlotIndex < 20; ++SlotIndex)
	{
		FInventorySlotWidgets SlotWidgets;
		SlotWidgets.Button = MakeButton(*FString::Printf(TEXT("InventorySlotButton_%d"), SlotIndex),
			TEXT("CMP_Slot_Common"), TEXT("UI_Slot_Selected"),
			FLinearColor(0.036f, 0.048f, 0.074f, 0.94f), FLinearColor(0.11f, 0.16f, 0.25f, 0.98f), true);
		switch (SlotIndex)
		{
		case 0: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot0Clicked); break;
		case 1: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot1Clicked); break;
		case 2: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot2Clicked); break;
		case 3: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot3Clicked); break;
		case 4: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot4Clicked); break;
		case 5: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot5Clicked); break;
		case 6: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot6Clicked); break;
		case 7: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot7Clicked); break;
		case 8: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot8Clicked); break;
		case 9: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot9Clicked); break;
		case 10: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot10Clicked); break;
		case 11: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot11Clicked); break;
		case 12: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot12Clicked); break;
		case 13: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot13Clicked); break;
		case 14: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot14Clicked); break;
		case 15: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot15Clicked); break;
		case 16: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot16Clicked); break;
		case 17: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot17Clicked); break;
		case 18: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot18Clicked); break;
		default: SlotWidgets.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventorySlot19Clicked); break;
		}
		AddToPanel(InventoryPanel, SlotWidgets.Button, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(96.0f, 90.0f));

		SlotWidgets.Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),
			*FString::Printf(TEXT("InventorySlotCanvas_%d"), SlotIndex));
		SlotWidgets.Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		SlotWidgets.Button->SetContent(SlotWidgets.Canvas);
		if (UButtonSlot* ButtonSlot = Cast<UButtonSlot>(SlotWidgets.Canvas->Slot))
		{
			ButtonSlot->SetPadding(FMargin(0.0f));
			ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
			ButtonSlot->SetVerticalAlignment(VAlign_Fill);
		}

		SlotWidgets.Icon = MakeImage(*FString::Printf(TEXT("InventorySlotIcon_%d"), SlotIndex),
			CWUITheme::TextSecondary);
		AddToPanel(SlotWidgets.Canvas, SlotWidgets.Icon, FAnchors(0.5f, 0.0f, 0.5f, 0.0f),
			FVector2D(0.5f, 0.0f), FVector2D(0.0f, 10.0f), FVector2D(50.0f, 50.0f));

		SlotWidgets.Name = MakeText(*FString::Printf(TEXT("InventorySlotName_%d"), SlotIndex),
			10, CWUITheme::TextPrimary);
		SlotWidgets.Name->SetJustification(ETextJustify::Center);
		SlotWidgets.Name->SetClipping(EWidgetClipping::ClipToBounds);
		SlotWidgets.Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		AddToPanel(SlotWidgets.Canvas, SlotWidgets.Name, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(6.0f, 60.0f), FVector2D(84.0f, 20.0f));

		SlotWidgets.Count = MakeText(*FString::Printf(TEXT("InventorySlotCount_%d"), SlotIndex),
			9, CWUITheme::GoldTitle);
		SlotWidgets.Count->SetJustification(ETextJustify::Right);
		AddToPanel(SlotWidgets.Canvas, SlotWidgets.Count, FAnchors(1.0f, 0.0f, 1.0f, 0.0f),
			FVector2D(1.0f, 0.0f), FVector2D(-6.0f, 58.0f), FVector2D(44.0f, 16.0f));

		SlotWidgets.Stolen = MakeText(*FString::Printf(TEXT("InventorySlotStolen_%d"), SlotIndex),
			9, CWUITheme::VitalDanger);
		SlotWidgets.Stolen->SetText(FText::FromString(TEXT("赃")));
		AddToPanel(SlotWidgets.Canvas, SlotWidgets.Stolen, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(5.0f, 5.0f), FVector2D(18.0f, 16.0f));

		InventorySlots.Add(SlotWidgets);
	}

	InventoryInspectorIcon = MakeImage(TEXT("InventoryInspectorIcon"), CWUITheme::TextSecondary);
	AddToPanel(InventoryPanel, InventoryInspectorIcon, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(78.0f, 78.0f));

	InventoryInspectorName = MakeText(TEXT("InventoryInspectorName"), 17, CWUITheme::TextPrimary);
	InventoryInspectorName->SetClipping(EWidgetClipping::ClipToBounds);
	InventoryInspectorName->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	AddToPanel(InventoryPanel, InventoryInspectorName, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(280.0f, 26.0f));

	InventoryInspectorMeta = MakeText(TEXT("InventoryInspectorMeta"), 11, CWUITheme::TextSecondary);
	InventoryInspectorMeta->SetAutoWrapText(true);
	InventoryInspectorMeta->SetClipping(EWidgetClipping::ClipToBounds);
	AddToPanel(InventoryPanel, InventoryInspectorMeta, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(280.0f, 20.0f));

	InventoryInspectorStolen = MakeText(TEXT("InventoryInspectorStolen"), 10, CWUITheme::VitalDanger);
	InventoryInspectorStolen->SetClipping(EWidgetClipping::ClipToBounds);
	InventoryInspectorStolen->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	AddToPanel(InventoryPanel, InventoryInspectorStolen, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(300.0f, 20.0f));

	InventoryInspectorStats = MakeText(TEXT("InventoryInspectorStats"), 11, CWUITheme::TextPrimary);
	InventoryInspectorStats->SetAutoWrapText(false);
	AddToPanel(InventoryPanel, InventoryInspectorStats, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(352.0f, 76.0f));

	InventoryInspectorDescriptionTitle = MakeText(TEXT("InventoryInspectorDescriptionTitle"),
		12, CWUITheme::GoldTitle);
	InventoryInspectorDescriptionTitle->SetText(FText::FromString(TEXT("◆ 物品详述与因果用途")));
	AddToPanel(InventoryPanel, InventoryInspectorDescriptionTitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(352.0f, 20.0f));

	InventoryInspectorDescription = MakeText(TEXT("InventoryInspectorDescription"),
		11, CWUITheme::TextPrimary);
	InventoryInspectorDescription->SetAutoWrapText(true);
	InventoryInspectorDescription->SetClipping(EWidgetClipping::ClipToBounds);
	AddToPanel(InventoryPanel, InventoryInspectorDescription, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(352.0f, 150.0f));

	InventoryUseButton = MakeButton(TEXT("InventoryUseButton"),
		TEXT("UI_Btn_ActionPositive"), TEXT("UI_Btn_PrimaryHover"),
		CWUITheme::FallbackCardBg, CWUITheme::GoldBorder, true);
	InventoryUseButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventoryUseClicked);
	AddToPanel(InventoryPanel, InventoryUseButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(186.0f, 34.0f));
	InventoryUseButtonText = MakeText(TEXT("InventoryUseButtonText"), 11, CWUITheme::TextPrimary);
	InventoryUseButtonText->SetText(FText::FromString(TEXT("使用 / 研读")));
	CenterButtonText(InventoryUseButton, InventoryUseButtonText);

	InventoryDropButton = MakeButton(TEXT("InventoryDropButton"),
		TEXT("UI_Btn_DangerNormal"), TEXT("UI_Btn_DangerHover"),
		CWUITheme::FallbackCardBg, FLinearColor(0.45f, 0.08f, 0.08f, 0.96f), true);
	InventoryDropButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleInventoryDropClicked);
	AddToPanel(InventoryPanel, InventoryDropButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(148.0f, 34.0f));
	InventoryDropButtonText = MakeText(TEXT("InventoryDropButtonText"), 11, CWUITheme::TextPrimary);
	InventoryDropButtonText->SetText(FText::FromString(TEXT("丢弃 1 件 [R]")));
	CenterButtonText(InventoryDropButton, InventoryDropButtonText);

	InventoryFooter = MakeText(TEXT("InventoryFooter"), 10, CWUITheme::TextSecondary);
	InventoryFooter->SetText(FText::FromString(
		TEXT("[I/Tab] 关闭行囊  ·  [K] 切换角色属性档案  ·  点击槽位检视物品详述")));
	AddToPanel(InventoryPanel, InventoryFooter, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(800.0f, 20.0f));
}
void UCWHUDRootWidget::BuildDocument()
{
	UCWDocumentReaderWidget* ReaderWidget = nullptr;
	if (const UCWProjectSettings* Settings = UCWProjectSettings::Get())
	{
		if (const TSubclassOf<UCWDocumentReaderWidget> ReaderClass = Settings->ResolveDocumentReaderWidgetClass())
		{
			ReaderWidget = CreateWidget<UCWDocumentReaderWidget>(this, ReaderClass);
		}
	}
	if (ReaderWidget)
	{
		ReaderWidget->OnDocumentAction.AddUniqueDynamic(this, &UCWHUDRootWidget::HandleDocumentReaderAction);
		ReaderWidget->SetVisibility(ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot* ReaderSlot = ModalLayer ? ModalLayer->AddChildToCanvas(ReaderWidget) : nullptr)
		{
			ReaderSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
			ReaderSlot->SetAlignment(FVector2D(0.0f, 0.0f));
			ReaderSlot->SetOffsets(FMargin(0.0f));
			CustomDocumentReaderWidget = ReaderWidget;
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

	DocumentScrim = MakeImage(TEXT("DocumentScrim"), CWUITheme::ScreenScrim);
	DocumentScrim->SetVisibility(ESlateVisibility::Collapsed);
	AddFill(ModalLayer, DocumentScrim);

	DocumentPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("DocumentPanel"));
	DocumentPanel->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(ModalLayer, DocumentPanel, FAnchors(0.5f, 0.5f, 0.5f, 0.5f),
		FVector2D(0.5f, 0.5f), FVector2D::ZeroVector, FVector2D(740.0f, 500.0f));

	DocumentFrame = MakeImage(TEXT("DocumentFrame"), FLinearColor(0.10f, 0.08f, 0.06f, 0.98f));
	AddFill(DocumentPanel, DocumentFrame);

	DocumentParchment = MakeImage(TEXT("DocumentParchment"), FLinearColor(0.92f, 0.87f, 0.74f, 0.95f));
	AddToPanel(DocumentPanel, DocumentParchment, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(26.0f, 26.0f), FVector2D(688.0f, 448.0f));

	DocumentTitle = MakeText(TEXT("DocumentTitle"), 22, FLinearColor(0.28f, 0.12f, 0.05f), false);
	DocumentTitle->SetClipping(EWidgetClipping::ClipToBounds);
	DocumentTitle->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	AddToPanel(DocumentPanel, DocumentTitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(28.0f, 20.0f), FVector2D(520.0f, 32.0f));

	DocumentWarning = MakeText(TEXT("DocumentWarning"), 11, FLinearColor(0.75f, 0.10f, 0.10f), false);
	DocumentWarning->SetText(FText::FromString(TEXT("⚠ 附近存在敌对威胁，请留意自身安全")));
	DocumentWarning->SetJustification(ETextJustify::Right);
	DocumentWarning->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(DocumentPanel, DocumentWarning, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 26.0f), FVector2D(330.0f, 20.0f));

	DocumentScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("DocumentScroll"));
	DocumentScroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);
	AddToPanel(DocumentPanel, DocumentScroll, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(32.0f, 68.0f), FVector2D(676.0f, 374.0f));

	DocumentBody = MakeText(TEXT("DocumentBody"), 13, FLinearColor(0.18f, 0.12f, 0.07f), false);
	DocumentBody->SetAutoWrapText(true);
	DocumentScroll->AddChild(DocumentBody);

	DocumentCloseButton = MakeButton(TEXT("DocumentCloseButton"),
		TEXT("UI_Btn_DangerNormal"), TEXT("UI_Btn_DangerHover"),
		FLinearColor(0.38f, 0.24f, 0.12f, 0.9f), FLinearColor(0.85f, 0.25f, 0.18f, 0.95f), true);
	DocumentCloseButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleDocumentCloseClicked);
	AddToPanel(DocumentPanel, DocumentCloseButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(180.0f, 38.0f));
	DocumentCloseButtonText = MakeText(TEXT("DocumentCloseButtonText"), 12,
		FLinearColor(0.96f, 0.94f, 0.88f), false);
	DocumentCloseButtonText->SetText(FText::FromString(TEXT("✕ 关闭阅读 [Esc]")));
	CenterButtonText(DocumentCloseButton, DocumentCloseButtonText);
}
void UCWHUDRootWidget::RefreshInventory(
	const FCWInventoryScreenViewModel& ViewModel,
	bool bShow, float ViewW, float ViewH, float S)
{
	if (CustomInventoryScreenWidget && InventoryController)
	{
		bLastInventoryVisible = bShow;
		bLastInventoryUMGActive = bShow;
		CustomInventoryScreenWidget->SetVisibility(bShow
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		if (!bShow)
		{
			LastInventorySelectedName.Empty();
		}
		return;
	}

	if (!InventoryPanel || !InventoryScrim)
	{
		return;
	}

	bLastInventoryVisible = bShow;
	bLastInventoryUMGActive = bShow;
	InventoryScrim->SetVisibility(bShow
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	InventoryPanel->SetVisibility(bShow
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!bShow)
	{
		for (FInventorySlotWidgets& SlotWidgets : InventorySlots)
		{
			SlotWidgets.Button->SetVisibility(ESlateVisibility::Collapsed);
			SlotWidgets.SourceIndex = INDEX_NONE;
		}
		LastInventorySelectedName.Empty();
		LastInventoryTotalCount = 0;
		LastInventoryFilteredCount = 0;
		LastInventoryVisibleSlotCount = 0;
		LastInventoryFilterIndex = 0;
		return;
	}

	const float ModalW = FMath::Max(640.0f * S, FMath::Min(1040.0f * S, ViewW - 48.0f * S));
	const float ModalH = FMath::Max(440.0f * S, FMath::Min(610.0f * S, ViewH - 32.0f * S));
	SetSlotPosSize(InventoryPanel, FVector2D::ZeroVector, FVector2D(ModalW, ModalH));

	const FCWModalChromeLayout L = FCWModalChromeLayout::Build(
		0.0f, 0.0f, ModalW, ModalH, 48.0f, 26.0f, 22.0f, 44.0f, S);
	SetSlotPosSize(InventoryHeaderBg, FVector2D(L.BannerX, L.BannerY), FVector2D(L.BannerW, L.BannerH));

	const float TabH = 28.0f * S;
	const float TabW = 150.0f * S;
	const float TabY = L.BannerY + (L.BannerH - TabH) * 0.5f;
	SetSlotPosSize(InventoryCharTabButton, FVector2D(L.HeaderLeftX, TabY), FVector2D(TabW, TabH));
	SetFontSize(InventoryCharTabText, 11.0f * S);
	const float ActiveTabX = L.HeaderLeftX + TabW + 10.0f * S;
	SetSlotPosSize(InventoryActiveTabBg, FVector2D(ActiveTabX, TabY), FVector2D(TabW, TabH));
	SetFontSize(InventoryActiveTabText, 11.0f * S);
	SetSlotPosSize(InventoryActiveTabText, FVector2D(ActiveTabX, TabY), FVector2D(TabW, TabH));

	const float CloseW = 112.0f * S;
	const float CloseH = TabH;
	const float CloseX = L.HeaderRightX - CloseW;
	SetSlotPosSize(InventoryCloseButton, FVector2D(CloseX, TabY), FVector2D(CloseW, CloseH));
	SetFontSize(InventoryCloseButtonText, 10.0f * S);

	InventoryWealthText->SetText(ViewModel.Wealth.Text);
	SetTextColor(InventoryWealthText,
		ViewModel.Wealth.bOverweight ? CWUITheme::VitalDanger : CWUITheme::GoldTitle);
	SetFontSize(InventoryWealthText, 10.0f * S);
	SetSlotPosSize(InventoryWealthText, FVector2D(CloseX - 412.0f * S, TabY), FVector2D(400.0f * S, TabH));

	const float FilterY = L.ContentY;
	const float FilterH = 26.0f * S;
	const float FilterW = 108.0f * S;
	const float FilterGap = 8.0f * S;
	SetSlotPosSize(InventoryFilterBg, FVector2D(L.ContentX, FilterY),
		FVector2D(FMath::Min(L.ContentW, FilterW * 5.0f + FilterGap * 4.0f), FilterH));

	int32 SelectedFilterIndex = 0;
	for (int32 FilterIndex = 0; FilterIndex < ViewModel.Filters.Num(); ++FilterIndex)
	{
		if (ViewModel.Filters[FilterIndex].bSelected)
		{
			SelectedFilterIndex = FilterIndex;
			break;
		}
	}
	const bool bFilterChanged = (LastInventoryCategoryFilter != SelectedFilterIndex);
	for (int32 FilterIndex = 0; FilterIndex < InventoryFilterButtons.Num(); ++FilterIndex)
	{
		const bool bSelected = ViewModel.Filters.IsValidIndex(FilterIndex)
			&& ViewModel.Filters[FilterIndex].bSelected;
		const float FilterX = L.ContentX + FilterIndex * (FilterW + FilterGap);
		SetSlotPosSize(InventoryFilterButtons[FilterIndex], FVector2D(FilterX, FilterY),
			FVector2D(FilterW, FilterH));
		SetFontSize(InventoryFilterTexts[FilterIndex], 10.0f * S);
		SetTextColor(InventoryFilterTexts[FilterIndex],
			bSelected ? CWUITheme::GoldTitle : CWUITheme::TextSecondary);
		if (bFilterChanged && InventoryFilterButtons[FilterIndex])
		{
			FButtonStyle Style = InventoryFilterButtons[FilterIndex]->GetStyle();
			const FName NormalId = bSelected
				? FName(TEXT("UI_Tab_FilterSelected")) : FName(TEXT("UI_Tab_NavInactive"));
			const FLinearColor FallbackNormal = bSelected
				? FLinearColor(0.32f, 0.25f, 0.12f, 0.95f) : FLinearColor(0.06f, 0.08f, 0.12f, 0.90f);
			Style.SetNormal(MakeAssetBrush(NormalId, FallbackNormal, true,
				CWUITheme::SpriteNormal, BtnMaxCornerPxOverride));
			Style.SetHovered(MakeAssetBrush(TEXT("UI_Tab_FilterSelected"),
				FLinearColor(0.38f, 0.30f, 0.14f, 0.95f), true,
				CWUITheme::SpriteHover, BtnMaxCornerPxOverride));
			Style.SetPressed(MakeAssetBrush(TEXT("UI_Tab_FilterSelected"),
				FLinearColor(0.38f, 0.30f, 0.14f, 0.95f), true,
				CWUITheme::SpriteHover, BtnMaxCornerPxOverride));
			InventoryFilterButtons[FilterIndex]->SetStyle(Style);
		}
	}
	LastInventoryCategoryFilter = SelectedFilterIndex;
	LastInventoryFilterIndex = SelectedFilterIndex;

	const float BodyY = FilterY + FilterH + 8.0f * S;
	const float BodyBottom = L.ContentY + L.ContentH;
	const float BodyH = FMath::Max(160.0f * S, BodyBottom - BodyY);
	const float BodyW = L.ContentW;
	const float GridPanelW = FMath::Min(620.0f * S, BodyW * 0.60f);
	const float InspGap = 14.0f * S;
	const float InspW = FMath::Max(220.0f * S, BodyW - GridPanelW - InspGap);

	SetSlotPosSize(InventoryGridBg, FVector2D(L.ContentX, BodyY), FVector2D(GridPanelW, BodyH));
	SetSlotPosSize(InventoryInspectorBg, FVector2D(L.ContentX + GridPanelW + InspGap, BodyY),
		FVector2D(InspW, BodyH));

	auto RarityColor = [](ECWInventoryRarityTone Tone) -> FLinearColor
	{
		switch (Tone)
		{
		case ECWInventoryRarityTone::KeyItem:  return FLinearColor(0.80f, 0.63f, 0.28f, 1.0f);
		case ECWInventoryRarityTone::Rare:     return FLinearColor(0.30f, 0.56f, 0.74f, 1.0f);
		case ECWInventoryRarityTone::Uncommon: return FLinearColor(0.24f, 0.58f, 0.38f, 1.0f);
		default:                               return CWUITheme::TextPrimary;
		}
	};

	const float GridPad = 17.0f * S;
	const float SlotGapX = 10.0f * S;
	const float SlotGapY = 8.0f * S;
	const float SlotW = (GridPanelW - GridPad * 2.0f - SlotGapX * 4.0f) / 5.0f;
	const float SlotH = FMath::Max(58.0f * S,
		FMath::Min(90.0f * S, (BodyH - 28.0f * S - SlotGapY * 3.0f) / 4.0f));
	const float GridOriginX = L.ContentX + GridPad;
	const float GridOriginY = BodyY + 14.0f * S;
	int32 VisibleSlots = 0;

	for (int32 SlotIndex = 0; SlotIndex < InventorySlots.Num(); ++SlotIndex)
	{
		FInventorySlotWidgets& SlotWidgets = InventorySlots[SlotIndex];
		const FCWInventorySlotViewModel* SlotModel =
			ViewModel.Slots.IsValidIndex(SlotIndex) ? &ViewModel.Slots[SlotIndex] : nullptr;
		const int32 Col = SlotIndex % 5;
		const int32 Row = SlotIndex / 5;
		const float SX = GridOriginX + Col * (SlotW + SlotGapX);
		const float SY = GridOriginY + Row * (SlotH + SlotGapY);
		const bool bValid = SlotModel && SlotModel->bVisible;
		SlotWidgets.SourceIndex = bValid ? SlotModel->SourceIndex : INDEX_NONE;
		SlotWidgets.Button->SetVisibility(bValid
			? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bValid)
		{
			continue;
		}

		++VisibleSlots;
		const FLinearColor RarityCol = RarityColor(SlotModel->RarityTone);
		SetSlotPosSize(SlotWidgets.Button, FVector2D(SX, SY), FVector2D(SlotW, SlotH));
		SlotWidgets.Button->SetBackgroundColor(SlotModel->bSelected
			? FLinearColor(1.0f, 0.92f, 0.68f, 1.0f)
			: FLinearColor::White);
		SetSlotPosSize(SlotWidgets.Canvas, FVector2D::ZeroVector, FVector2D(SlotW, SlotH));

		const float IconSize = FMath::Max(26.0f * S, FMath::Min(50.0f * S, SlotH * 0.55f));
		SetSlotPosSize(SlotWidgets.Icon, FVector2D(0.0f, 8.0f * S), FVector2D(IconSize, IconSize));
		const bool bHasIcon = ApplyTextureOrTint(SlotWidgets.Icon, SlotModel->IconAssetId, RarityCol);
		SlotWidgets.Icon->SetVisibility(bHasIcon
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

		SlotWidgets.Name->SetText(SlotModel->DisplayName);
		SetTextColor(SlotWidgets.Name,
			SlotModel->bSelected ? CWUITheme::GoldTitle : CWUITheme::TextPrimary);
		SetFontSize(SlotWidgets.Name, 9.0f * S);
		SetSlotPosSize(SlotWidgets.Name, FVector2D(6.0f * S, SlotH - 28.0f * S),
			FVector2D(SlotW - 12.0f * S, 20.0f * S));

		SlotWidgets.Count->SetVisibility(SlotModel->bShowCount
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		SlotWidgets.Count->SetText(SlotModel->CountText);
		SetFontSize(SlotWidgets.Count, 8.0f * S);
		SetSlotPosSize(SlotWidgets.Count, FVector2D(-6.0f * S, SlotH - 27.0f * S),
			FVector2D(44.0f * S, 16.0f * S));

		SlotWidgets.Stolen->SetVisibility(SlotModel->bStolen
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	const float InspX = L.ContentX + GridPanelW + InspGap;
	const float InspPad = 18.0f * S;
	const float InspInnerW = InspW - InspPad * 2.0f;
	const float BigIconSize = 78.0f * S;
	SetSlotPosSize(InventoryInspectorIcon, FVector2D(InspX + InspPad, BodyY + 18.0f * S),
		FVector2D(BigIconSize, BigIconSize));

	const float InspTextX = InspX + InspPad + BigIconSize + 16.0f * S;
	const float InspTextW = FMath::Max(120.0f * S, InspX + InspW - InspPad - InspTextX);
	SetSlotPosSize(InventoryInspectorName, FVector2D(InspTextX, BodyY + 20.0f * S),
		FVector2D(InspTextW, 26.0f * S));
	SetSlotPosSize(InventoryInspectorMeta, FVector2D(InspTextX, BodyY + 48.0f * S),
		FVector2D(InspTextW, 44.0f * S));
	SetSlotPosSize(InventoryInspectorStolen, FVector2D(InspTextX, BodyY + 70.0f * S),
		FVector2D(InspTextW, 20.0f * S));

	const float InfoY = BodyY + 18.0f * S + BigIconSize + 16.0f * S;
	const float StatsH = 120.0f * S;
	SetSlotPosSize(InventoryInspectorStats, FVector2D(InspX + InspPad, InfoY),
		FVector2D(InspInnerW, StatsH));
	SetFontSize(InventoryInspectorStats, 10.0f * S);

	const float DescTitleY = InfoY + StatsH + 8.0f * S;
	SetSlotPosSize(InventoryInspectorDescriptionTitle, FVector2D(InspX + InspPad, DescTitleY),
		FVector2D(InspInnerW, 20.0f * S));
	SetFontSize(InventoryInspectorDescriptionTitle, 11.0f * S);

	const float DescY = DescTitleY + 24.0f * S;
	const float ButtonH = 34.0f * S;
	const float ButtonY = BodyY + BodyH - ButtonH - 16.0f * S;
	const float DescH = FMath::Max(40.0f * S, ButtonY - DescY - 12.0f * S);
	SetSlotPosSize(InventoryInspectorDescription, FVector2D(InspX + InspPad, DescY),
		FVector2D(InspInnerW, DescH));
	SetFontSize(InventoryInspectorDescription, 10.0f * S);

	const float DropW = FMath::Min(148.0f * S, InspInnerW);
	const float DropX = InspX + InspW - InspPad - DropW;
	SetSlotPosSize(InventoryDropButton, FVector2D(DropX, ButtonY), FVector2D(DropW, ButtonH));
	SetFontSize(InventoryDropButtonText, 10.0f * S);

	const float UseW = FMath::Min(186.0f * S, InspInnerW);
	SetSlotPosSize(InventoryUseButton, FVector2D(InspX + InspPad, ButtonY), FVector2D(UseW, ButtonH));
	SetFontSize(InventoryUseButtonText, 10.0f * S);

	const FCWInventoryInspectorViewModel& Inspector = ViewModel.Inspector;
	const FLinearColor InspRarity = RarityColor(Inspector.RarityTone);
	const bool bHasIcon = ApplyTextureOrTint(InventoryInspectorIcon, Inspector.IconAssetId,
		Inspector.bHasSelection ? InspRarity : CWUITheme::TextSecondary);
	InventoryInspectorIcon->SetVisibility(bHasIcon
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	InventoryInspectorName->SetText(Inspector.NameText);
	SetTextColor(InventoryInspectorName,
		Inspector.bHasSelection ? InspRarity : CWUITheme::TextSecondary);
	SetFontSize(InventoryInspectorName, (Inspector.bHasSelection ? 15.0f : 14.0f) * S);
	InventoryInspectorMeta->SetText(Inspector.MetaText);
	SetFontSize(InventoryInspectorMeta, 10.0f * S);
	InventoryInspectorStolen->SetVisibility(Inspector.bShowStolen
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	InventoryInspectorStolen->SetText(Inspector.StolenText);
	SetFontSize(InventoryInspectorStolen, 9.0f * S);
	InventoryInspectorStats->SetText(Inspector.StatsText);
	InventoryInspectorDescriptionTitle->SetVisibility(Inspector.bShowDescriptionTitle
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	InventoryInspectorDescription->SetText(Inspector.DescriptionText);
	InventoryUseButton->SetVisibility(Inspector.bShowUseButton
		? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	InventoryUseButtonText->SetText(Inspector.UseButtonText);
	InventoryDropButton->SetVisibility(Inspector.bShowDropButton
		? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	LastInventorySelectedName = Inspector.bHasSelection
		? Inspector.NameText.ToString() : FString();

	SetFontSize(InventoryFooter, 9.0f * S);
	SetSlotPosSize(InventoryFooter, FVector2D(L.ContentX + 4.0f * S, L.FooterY),
		FVector2D(FMath::Max(160.0f * S, L.ContentW - 8.0f * S), 18.0f * S));

	LastInventoryTotalCount = ViewModel.TotalCount;
	LastInventoryFilteredCount = ViewModel.FilteredCount;
	LastInventoryVisibleSlotCount = VisibleSlots;
}
void UCWHUDRootWidget::RefreshDocument(const FCWDocumentViewModel& ViewModel,
	float ViewW, float ViewH, float S)
{
	if (CustomDocumentReaderWidget)
	{
		bLastDocumentVisible = ViewModel.bVisible;
		bLastDocumentUMGActive = ViewModel.bVisible;
		CustomDocumentReaderWidget->ApplyViewModel(ViewModel);
		if (!ViewModel.bVisible)
		{
			LastDocumentTitle.Empty();
			LastDocumentBodyPreview.Empty();
			bLastDocumentThreat = false;
		}
		else
		{
			LastDocumentTitle = ViewModel.TitleText.ToString();
			LastDocumentBodyPreview = ViewModel.BodyText.ToString().Left(160);
			bLastDocumentThreat = ViewModel.bShowThreat;
		}
		return;
	}

	if (!DocumentPanel || !DocumentScrim)
	{
		return;
	}

	const bool bShow = ViewModel.bVisible;
	const bool bTitleChanged = LastDocumentTitle != ViewModel.TitleText.ToString();
	bLastDocumentVisible = bShow;
	bLastDocumentUMGActive = bShow;
	DocumentScrim->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	DocumentPanel->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!bShow)
	{
		LastDocumentTitle.Empty();
		LastDocumentBodyPreview.Empty();
		bLastDocumentThreat = false;
		return;
	}

	const float ModalW = FMath::Max(520.0f * S, FMath::Min(740.0f * S, ViewW - 44.0f * S));
	const float ModalH = FMath::Max(380.0f * S, FMath::Min(500.0f * S, ViewH - 32.0f * S));
	SetSlotPosSize(DocumentPanel, FVector2D::ZeroVector, FVector2D(ModalW, ModalH));

	const float FrameInset = 26.0f * S;
	SetSlotPosSize(DocumentParchment, FVector2D(FrameInset, FrameInset),
		FVector2D(ModalW - FrameInset * 2.0f, ModalH - FrameInset * 2.0f));
	ApplyTextureOrTint(DocumentParchment, ViewModel.ParchmentAssetId,
		FLinearColor(0.92f, 0.87f, 0.74f, 0.95f));

	DocumentTitle->SetText(ViewModel.TitleText);
	SetFontSize(DocumentTitle, 16.0f * S);
	SetSlotPosSize(DocumentTitle, FVector2D(28.0f * S, 20.0f * S),
		FVector2D(FMath::Max(220.0f * S, ModalW - 380.0f * S), 32.0f * S));

	DocumentWarning->SetVisibility(ViewModel.bShowThreat
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SetFontSize(DocumentWarning, 10.0f * S);
	SetSlotPosSize(DocumentWarning, FVector2D(ModalW - 358.0f * S, 26.0f * S),
		FVector2D(330.0f * S, 20.0f * S));

	const float ScrollY = 68.0f * S;
	const float CloseY = ModalH - 58.0f * S;
	const float ScrollH = FMath::Max(90.0f * S, CloseY - ScrollY - 8.0f * S);
	SetSlotPosSize(DocumentScroll, FVector2D(32.0f * S, ScrollY),
		FVector2D(ModalW - 64.0f * S, ScrollH));
	DocumentBody->SetText(ViewModel.BodyText);
	SetFontSize(DocumentBody, 12.0f * S);
	if (bTitleChanged)
	{
		DocumentScroll->SetScrollOffset(0.0f);
	}

	SetSlotPosSize(DocumentCloseButton, FVector2D((ModalW - 180.0f * S) * 0.5f, CloseY),
		FVector2D(180.0f * S, 38.0f * S));
	SetFontSize(DocumentCloseButtonText, 11.0f * S);
	DocumentCloseButtonText->SetText(ViewModel.CloseButtonText);

	LastDocumentTitle = ViewModel.TitleText.ToString();
	LastDocumentBodyPreview = ViewModel.BodyText.ToString().Left(160);
	bLastDocumentThreat = ViewModel.bShowThreat;
}
void UCWHUDRootWidget::HandleInventoryCloseClicked()
{
	if (RootInventoryController)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::Close, 0);
	}
}
void UCWHUDRootWidget::HandleInventoryCharacterTabClicked()
{
	if (RootInventoryController)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::OpenCharacterSheet, 0);
	}
}
void UCWHUDRootWidget::HandleInventoryFilter0Clicked()
{
	if (RootInventoryController)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SetFilter, 0);
	}
}
void UCWHUDRootWidget::HandleInventoryFilter1Clicked()
{
	if (RootInventoryController)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SetFilter, 1);
	}
}
void UCWHUDRootWidget::HandleInventoryFilter2Clicked()
{
	if (RootInventoryController)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SetFilter, 2);
	}
}
void UCWHUDRootWidget::HandleInventoryFilter3Clicked()
{
	if (RootInventoryController)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SetFilter, 3);
	}
}
void UCWHUDRootWidget::HandleInventoryFilter4Clicked()
{
	if (RootInventoryController)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SetFilter, 4);
	}
}
void UCWHUDRootWidget::HandleInventorySlot0Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(0)
		&& InventorySlots[0].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[0].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot1Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(1)
		&& InventorySlots[1].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[1].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot2Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(2)
		&& InventorySlots[2].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[2].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot3Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(3)
		&& InventorySlots[3].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[3].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot4Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(4)
		&& InventorySlots[4].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[4].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot5Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(5)
		&& InventorySlots[5].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[5].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot6Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(6)
		&& InventorySlots[6].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[6].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot7Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(7)
		&& InventorySlots[7].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[7].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot8Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(8)
		&& InventorySlots[8].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[8].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot9Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(9)
		&& InventorySlots[9].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[9].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot10Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(10)
		&& InventorySlots[10].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[10].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot11Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(11)
		&& InventorySlots[11].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[11].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot12Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(12)
		&& InventorySlots[12].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[12].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot13Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(13)
		&& InventorySlots[13].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[13].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot14Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(14)
		&& InventorySlots[14].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[14].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot15Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(15)
		&& InventorySlots[15].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[15].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot16Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(16)
		&& InventorySlots[16].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[16].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot17Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(17)
		&& InventorySlots[17].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[17].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot18Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(18)
		&& InventorySlots[18].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[18].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventorySlot19Clicked()
{
	if (RootInventoryController && InventorySlots.IsValidIndex(19)
		&& InventorySlots[19].SourceIndex != INDEX_NONE)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::SelectSlot, InventorySlots[19].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleInventoryUseClicked()
{
	if (RootInventoryController)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::UseSelected, 0);
	}
}
void UCWHUDRootWidget::HandleInventoryDropClicked()
{
	if (RootInventoryController)
	{
		RootInventoryController->RequestAction(ECWInventoryAction::DropSelected, 0);
	}
}

void UCWHUDRootWidget::HandleDocumentCloseClicked()
{
	if (DocumentController)
	{
		DocumentController->RequestClose();
	}
}

void UCWHUDRootWidget::HandleDocumentReaderAction(ECWDocumentAction Action)
{
	if (Action == ECWDocumentAction::Close && DocumentController)
	{
		DocumentController->RequestClose();
	}
}
