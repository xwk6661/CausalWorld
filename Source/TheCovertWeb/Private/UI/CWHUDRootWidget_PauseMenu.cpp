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
#include "UI/CWPauseMenuController.h"
#include "Core/CWProjectSettings.h"
#include "UI/CWPauseMenuViewModel.h"
#include "UI/CWPauseMenuWidget.h"
#include "UI/CWHUDRootWidgetInternal.h"

using namespace CWHUDRootWidgetInternal;
void UCWHUDRootWidget::BuildPauseMenu()
{
	UCWPauseMenuWidget* PauseWidget = nullptr;
	if (const UCWProjectSettings* Settings = UCWProjectSettings::Get())
	{
		if (const TSubclassOf<UCWPauseMenuWidget> PauseClass = Settings->ResolvePauseMenuWidgetClass())
		{
			PauseWidget = CreateWidget<UCWPauseMenuWidget>(this, PauseClass);
		}
	}
	if (PauseWidget)
	{
		PauseWidget->OnPauseMenuAction.AddUniqueDynamic(this, &UCWHUDRootWidget::HandlePauseMenuWidgetAction);
		PauseWidget->SetVisibility(ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot* PauseSlot = ModalLayer ? ModalLayer->AddChildToCanvas(PauseWidget) : nullptr)
		{
			PauseSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
			PauseSlot->SetAlignment(FVector2D(0.0f, 0.0f));
			PauseSlot->SetOffsets(FMargin(0.0f));
			CustomPauseMenuWidget = PauseWidget;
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

	PauseScrim = MakeImage(TEXT("PauseScrim"), CWUITheme::ScreenScrim);
	PauseScrim->SetVisibility(ESlateVisibility::Collapsed);
	AddFill(ModalLayer, PauseScrim);

	PausePanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PausePanel"));
	PausePanel->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(ModalLayer, PausePanel, FAnchors(0.5f, 0.5f, 0.5f, 0.5f),
		FVector2D(0.5f, 0.5f), FVector2D::ZeroVector, FVector2D(468.0f, 584.0f));

	PausePanelBg = MakeImage(TEXT("PausePanelBg"), CWUITheme::FallbackPanelBg);
	AddFill(PausePanel, PausePanelBg);

	PauseHeaderBg = MakeImage(TEXT("PauseHeaderBg"), CWUITheme::FallbackCardBg);
	AddToPanel(PausePanel, PauseHeaderBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(40.0f, 28.0f), FVector2D(388.0f, 48.0f));

	PauseCrest = MakeImage(TEXT("PauseCrest"), CWUITheme::GoldTitle);
	AddToPanel(PausePanel, PauseCrest, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 37.0f), FVector2D(30.0f, 30.0f));

	PauseTitle = MakeText(TEXT("PauseTitle"), 22, CWUITheme::GoldTitle);
	PauseTitle->SetText(FText::FromString(TEXT("系统菜单")));
	AddToPanel(PausePanel, PauseTitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 35.0f), FVector2D(180.0f, 30.0f));

	PauseSummary = MakeText(TEXT("PauseSummary"), 12, CWUITheme::TextSecondary);
	AddToPanel(PausePanel, PauseSummary, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(42.0f, 90.0f), FVector2D(384.0f, 22.0f));

	const TCHAR* ButtonLabels[] = {
		TEXT("继续游戏"),
		TEXT("角色属性 [K]"),
		TEXT("随身行囊 [I]"),
		TEXT("储存进度"),
		TEXT("读取进度"),
		TEXT("快速保存"),
		TEXT("快速读取 [F9]"),
		TEXT("退出游戏")
	};

	PauseButtons.Reserve(8);
	PauseButtonTexts.Reserve(8);
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const bool bDanger = Index == 7;
		UButton* Button = MakeButton(*FString::Printf(TEXT("PauseButton_%d"), Index),
			bDanger ? FName(TEXT("UI_Btn_DangerNormal")) : FName(TEXT("UI_Btn_PrimaryNormal")),
			bDanger ? FName(TEXT("UI_Btn_DangerHover")) : FName(TEXT("UI_Btn_PrimaryHover")),
			CWUITheme::FallbackCardBg,
			bDanger ? FLinearColor(0.45f, 0.08f, 0.08f, 0.96f) : CWUITheme::FallbackCardHover,
			true);
		switch (Index)
		{
		case 0: Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePauseResumeClicked); break;
		case 1: Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePauseCharacterClicked); break;
		case 2: Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePauseInventoryClicked); break;
		case 3: Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePauseSaveClicked); break;
		case 4: Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePauseLoadClicked); break;
		case 5: Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePauseQuickSaveClicked); break;
		case 6: Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePauseQuickLoadClicked); break;
		default: Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandlePauseQuitClicked); break;
		}
		AddToPanel(PausePanel, Button, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(384.0f, 40.0f));

		UTextBlock* Label = MakeText(*FString::Printf(TEXT("PauseButtonText_%d"), Index), 14,
			CWUITheme::TextPrimary);
		Label->SetText(FText::FromString(ButtonLabels[Index]));
		CenterButtonText(Button, Label);

		PauseButtons.Add(Button);
		PauseButtonTexts.Add(Label);
	}

	PauseFooter = MakeText(TEXT("PauseFooter"), 11, CWUITheme::TextSecondary);
	PauseFooter->SetText(FText::FromString(TEXT("按 [Esc] 返回游戏")));
	PauseFooter->SetJustification(ETextJustify::Center);
	AddToPanel(PausePanel, PauseFooter, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(42.0f, 540.0f), FVector2D(384.0f, 20.0f));
}
void UCWHUDRootWidget::BuildSaveBrowser()
{
	if (CustomPauseMenuWidget)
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

	SaveScrim = MakeImage(TEXT("SaveScrim"), CWUITheme::ScreenScrim);
	SaveScrim->SetVisibility(ESlateVisibility::Collapsed);
	AddFill(ModalLayer, SaveScrim);

	SavePanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SavePanel"));
	SavePanel->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(ModalLayer, SavePanel, FAnchors(0.5f, 0.5f, 0.5f, 0.5f),
		FVector2D(0.5f, 0.5f), FVector2D::ZeroVector, FVector2D(720.0f, 580.0f));

	SavePanelBg = MakeImage(TEXT("SavePanelBg"), CWUITheme::FallbackPanelBg);
	AddFill(SavePanel, SavePanelBg);

	SaveHeaderBg = MakeImage(TEXT("SaveHeaderBg"), CWUITheme::FallbackCardBg);
	AddToPanel(SavePanel, SaveHeaderBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(60.0f, 28.0f), FVector2D(600.0f, 48.0f));

	SaveTitle = MakeText(TEXT("SaveTitle"), 20, CWUITheme::GoldTitle);
	SaveTitle->SetText(FText::FromString(TEXT("储存游戏")));
	AddToPanel(SavePanel, SaveTitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(80.0f, 38.0f), FVector2D(220.0f, 30.0f));

	SaveSubtitle = MakeText(TEXT("SaveSubtitle"), 10, CWUITheme::TextMuted);
	SaveSubtitle->SetText(FText::FromString(TEXT("选择存档槽位覆盖，或新建存档")));
	SaveSubtitle->SetJustification(ETextJustify::Right);
	AddToPanel(SavePanel, SaveSubtitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(280.0f, 44.0f), FVector2D(360.0f, 20.0f));

	SaveNewButton = MakeButton(TEXT("SaveNewButton"),
		TEXT("UI_Btn_PrimaryNormal"), TEXT("UI_Btn_PrimaryHover"),
		CWUITheme::FallbackCardBg, CWUITheme::FallbackCardHover, true);
	SaveNewButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleSaveNewClicked);
	AddToPanel(SavePanel, SaveNewButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(0.0f, 36.0f));
	SaveNewButtonText = MakeText(TEXT("SaveNewButtonText"), 12, CWUITheme::TextPrimary);
	SaveNewButtonText->SetText(FText::FromString(TEXT("+ 建立新存档槽位")));
	CenterButtonText(SaveNewButton, SaveNewButtonText);

	SaveRows.Reserve(5);
	for (int32 RowIndex = 0; RowIndex < 5; ++RowIndex)
	{
		FSaveRowWidgets Row;
		Row.Button = MakeButton(*FString::Printf(TEXT("SaveRowButton_%d"), RowIndex),
			TEXT("UI_Row_ListCard"), TEXT("UI_Row_ListCard"),
			CWUITheme::FallbackCardBg, CWUITheme::FallbackCardHover, true,
			CWUITheme::SpriteNormal, CWUITheme::SpriteHover);
		switch (RowIndex)
		{
		case 0: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleSaveRow0Clicked); break;
		case 1: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleSaveRow1Clicked); break;
		case 2: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleSaveRow2Clicked); break;
		case 3: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleSaveRow3Clicked); break;
		default: Row.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleSaveRow4Clicked); break;
		}
		AddToPanel(SavePanel, Row.Button, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(0.0f, 58.0f));

		Row.Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),
			*FString::Printf(TEXT("SaveRowCanvas_%d"), RowIndex));
		Row.Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Row.Button->SetContent(Row.Canvas);
		if (UButtonSlot* ButtonSlot = Cast<UButtonSlot>(Row.Canvas->Slot))
		{
			ButtonSlot->SetPadding(FMargin(0.0f));
			ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
			ButtonSlot->SetVerticalAlignment(VAlign_Fill);
		}

		Row.Icon = MakeImage(*FString::Printf(TEXT("SaveRowIcon_%d"), RowIndex), CWUITheme::TextSecondary);
		AddToPanel(Row.Canvas, Row.Icon, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(12.0f, 7.0f), FVector2D(44.0f, 44.0f));

		Row.Badge = MakeText(*FString::Printf(TEXT("SaveRowBadge_%d"), RowIndex), 10, CWUITheme::VitalAP);
		AddToPanel(Row.Canvas, Row.Badge, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(72.0f, 8.0f), FVector2D(52.0f, 18.0f));

		Row.Name = MakeText(*FString::Printf(TEXT("SaveRowName_%d"), RowIndex), 14, CWUITheme::TextPrimary);
		Row.Name->SetClipping(EWidgetClipping::ClipToBounds);
		Row.Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		AddToPanel(Row.Canvas, Row.Name, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(132.0f, 7.0f), FVector2D(380.0f, 20.0f));

		Row.Detail = MakeText(*FString::Printf(TEXT("SaveRowDetail_%d"), RowIndex), 11, CWUITheme::TextSecondary);
		Row.Detail->SetClipping(EWidgetClipping::ClipToBounds);
		Row.Detail->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		AddToPanel(Row.Canvas, Row.Detail, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(72.0f, 28.0f), FVector2D(480.0f, 18.0f));

		Row.Time = MakeText(*FString::Printf(TEXT("SaveRowTime_%d"), RowIndex), 10, CWUITheme::TextMuted);
		Row.Time->SetClipping(EWidgetClipping::ClipToBounds);
		Row.Time->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		AddToPanel(Row.Canvas, Row.Time, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(72.0f, 42.0f), FVector2D(480.0f, 16.0f));

		Row.Action = MakeText(*FString::Printf(TEXT("SaveRowAction_%d"), RowIndex), 11, CWUITheme::GoldTitle);
		Row.Action->SetText(FText::FromString(TEXT("覆盖保存")));
		Row.Action->SetJustification(ETextJustify::Right);
		AddToPanel(Row.Canvas, Row.Action, FAnchors(1.0f, 0.0f, 1.0f, 0.0f),
			FVector2D(1.0f, 0.0f), FVector2D(-14.0f, 20.0f), FVector2D(100.0f, 20.0f));

		SaveRows.Add(Row);
	}

	SaveEmpty = MakeText(TEXT("SaveEmpty"), 13, CWUITheme::TextMuted);
	SaveEmpty->SetText(FText::FromString(TEXT("暂无存档记录，点击上方【+ 建立新存档槽位】创建")));
	SaveEmpty->SetVisibility(ESlateVisibility::Collapsed);
	SaveEmpty->SetJustification(ETextJustify::Center);
	AddToPanel(SavePanel, SaveEmpty, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(40.0f, 160.0f), FVector2D(640.0f, 24.0f));

	SaveBackButton = MakeButton(TEXT("SaveBackButton"),
		TEXT("UI_Btn_PrimaryNormal"), TEXT("UI_Btn_PrimaryHover"),
		CWUITheme::FallbackCardBg, CWUITheme::FallbackCardHover, true);
	SaveBackButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleSaveBackClicked);
	AddToPanel(SavePanel, SaveBackButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(200.0f, 32.0f));
	SaveBackButtonText = MakeText(TEXT("SaveBackButtonText"), 12, CWUITheme::TextPrimary);
	SaveBackButtonText->SetText(FText::FromString(TEXT("返回主菜单 [Esc]")));
	CenterButtonText(SaveBackButton, SaveBackButtonText);
}
void UCWHUDRootWidget::BuildLoadBrowser()
{
	if (CustomPauseMenuWidget)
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

	LoadScrim = MakeImage(TEXT("LoadScrim"), CWUITheme::ScreenScrim);
	LoadScrim->SetVisibility(ESlateVisibility::Collapsed);
	AddFill(ModalLayer, LoadScrim);

	LoadPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("LoadPanel"));
	LoadPanel->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(ModalLayer, LoadPanel, FAnchors(0.5f, 0.5f, 0.5f, 0.5f),
		FVector2D(0.5f, 0.5f), FVector2D::ZeroVector, FVector2D(720.0f, 580.0f));

	LoadPanelBg = MakeImage(TEXT("LoadPanelBg"), CWUITheme::FallbackPanelBg);
	AddFill(LoadPanel, LoadPanelBg);

	LoadHeaderBg = MakeImage(TEXT("LoadHeaderBg"), CWUITheme::FallbackCardBg);
	AddToPanel(LoadPanel, LoadHeaderBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(60.0f, 28.0f), FVector2D(600.0f, 48.0f));

	LoadTitle = MakeText(TEXT("LoadTitle"), 20, CWUITheme::GoldTitle);
	LoadTitle->SetText(FText::FromString(TEXT("读取进度")));
	AddToPanel(LoadPanel, LoadTitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(80.0f, 38.0f), FVector2D(220.0f, 30.0f));

	LoadSubtitle = MakeText(TEXT("LoadSubtitle"), 10, CWUITheme::TextMuted);
	LoadSubtitle->SetText(FText::FromString(TEXT("选择存档槽位读取或删除")));
	LoadSubtitle->SetJustification(ETextJustify::Right);
	AddToPanel(LoadPanel, LoadSubtitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(280.0f, 44.0f), FVector2D(360.0f, 20.0f));

	LoadRows.Reserve(6);
	for (int32 RowIndex = 0; RowIndex < 6; ++RowIndex)
	{
		FLoadRowWidgets Row;
		Row.LoadButton = MakeButton(*FString::Printf(TEXT("LoadRowButton_%d"), RowIndex),
			TEXT("UI_Row_ListCard"), TEXT("UI_Row_ListCard"),
			CWUITheme::FallbackCardBg, CWUITheme::FallbackCardHover, true,
			CWUITheme::SpriteNormal, CWUITheme::SpriteHover);
		switch (RowIndex)
		{
		case 0: Row.LoadButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLoadRow0Clicked); break;
		case 1: Row.LoadButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLoadRow1Clicked); break;
		case 2: Row.LoadButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLoadRow2Clicked); break;
		case 3: Row.LoadButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLoadRow3Clicked); break;
		case 4: Row.LoadButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLoadRow4Clicked); break;
		default: Row.LoadButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLoadRow5Clicked); break;
		}
		AddToPanel(LoadPanel, Row.LoadButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(0.0f, 58.0f));

		Row.Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),
			*FString::Printf(TEXT("LoadRowCanvas_%d"), RowIndex));
		Row.Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Row.LoadButton->SetContent(Row.Canvas);
		if (UButtonSlot* ButtonSlot = Cast<UButtonSlot>(Row.Canvas->Slot))
		{
			ButtonSlot->SetPadding(FMargin(0.0f));
			ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
			ButtonSlot->SetVerticalAlignment(VAlign_Fill);
		}

		Row.Icon = MakeImage(*FString::Printf(TEXT("LoadRowIcon_%d"), RowIndex), CWUITheme::TextSecondary);
		AddToPanel(Row.Canvas, Row.Icon, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(12.0f, 7.0f), FVector2D(44.0f, 44.0f));

		Row.Badge = MakeText(*FString::Printf(TEXT("LoadRowBadge_%d"), RowIndex), 10, CWUITheme::VitalAP);
		AddToPanel(Row.Canvas, Row.Badge, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(72.0f, 8.0f), FVector2D(52.0f, 18.0f));

		Row.Name = MakeText(*FString::Printf(TEXT("LoadRowName_%d"), RowIndex), 14, CWUITheme::TextPrimary);
		Row.Name->SetClipping(EWidgetClipping::ClipToBounds);
		Row.Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		AddToPanel(Row.Canvas, Row.Name, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(132.0f, 7.0f), FVector2D(300.0f, 20.0f));

		Row.Detail = MakeText(*FString::Printf(TEXT("LoadRowDetail_%d"), RowIndex), 11, CWUITheme::TextSecondary);
		Row.Detail->SetClipping(EWidgetClipping::ClipToBounds);
		Row.Detail->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		AddToPanel(Row.Canvas, Row.Detail, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(72.0f, 28.0f), FVector2D(390.0f, 18.0f));

		Row.Time = MakeText(*FString::Printf(TEXT("LoadRowTime_%d"), RowIndex), 10, CWUITheme::TextMuted);
		Row.Time->SetClipping(EWidgetClipping::ClipToBounds);
		Row.Time->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		AddToPanel(Row.Canvas, Row.Time, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(72.0f, 42.0f), FVector2D(390.0f, 16.0f));

		Row.Action = MakeText(*FString::Printf(TEXT("LoadRowAction_%d"), RowIndex), 11, CWUITheme::GoldTitle);
		Row.Action->SetText(FText::FromString(TEXT("读取")));
		Row.Action->SetJustification(ETextJustify::Right);
		AddToPanel(Row.Canvas, Row.Action, FAnchors(1.0f, 0.0f, 1.0f, 0.0f),
			FVector2D(1.0f, 0.0f), FVector2D(-12.0f, 20.0f), FVector2D(60.0f, 20.0f));

		Row.DeleteButton = MakeButton(*FString::Printf(TEXT("LoadDeleteButton_%d"), RowIndex),
			TEXT("UI_Btn_DangerNormal"), TEXT("UI_Btn_DangerHover"),
			CWUITheme::FallbackCardBg, FLinearColor(0.45f, 0.08f, 0.08f, 0.96f), true);
		switch (RowIndex)
		{
		case 0: Row.DeleteButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLoadDelete0Clicked); break;
		case 1: Row.DeleteButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLoadDelete1Clicked); break;
		case 2: Row.DeleteButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLoadDelete2Clicked); break;
		case 3: Row.DeleteButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLoadDelete3Clicked); break;
		case 4: Row.DeleteButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLoadDelete4Clicked); break;
		default: Row.DeleteButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLoadDelete5Clicked); break;
		}
		AddToPanel(LoadPanel, Row.DeleteButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(66.0f, 30.0f));
		Row.DeleteButtonText = MakeText(*FString::Printf(TEXT("LoadDeleteText_%d"), RowIndex), 11,
			CWUITheme::TextPrimary);
		Row.DeleteButtonText->SetText(FText::FromString(TEXT("删除")));
		CenterButtonText(Row.DeleteButton, Row.DeleteButtonText);

		LoadRows.Add(Row);
	}

	LoadEmpty = MakeText(TEXT("LoadEmpty"), 13, CWUITheme::TextMuted);
	LoadEmpty->SetText(FText::FromString(TEXT("未找到任何存档文件，请先在游戏中或暂停菜单中保存")));
	LoadEmpty->SetVisibility(ESlateVisibility::Collapsed);
	LoadEmpty->SetJustification(ETextJustify::Center);
	AddToPanel(LoadPanel, LoadEmpty, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(40.0f, 160.0f), FVector2D(640.0f, 24.0f));

	LoadBackButton = MakeButton(TEXT("LoadBackButton"),
		TEXT("UI_Btn_PrimaryNormal"), TEXT("UI_Btn_PrimaryHover"),
		CWUITheme::FallbackCardBg, CWUITheme::FallbackCardHover, true);
	LoadBackButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleLoadBackClicked);
	AddToPanel(LoadPanel, LoadBackButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(200.0f, 32.0f));
	LoadBackButtonText = MakeText(TEXT("LoadBackButtonText"), 12, CWUITheme::TextPrimary);
	LoadBackButtonText->SetText(FText::FromString(TEXT("返回主菜单 [Esc]")));
	CenterButtonText(LoadBackButton, LoadBackButtonText);
}
void UCWHUDRootWidget::RefreshPauseMenu(const FCWPauseMenuViewModel& ViewModel,
	float ViewW, float ViewH, float S)
{
	if (CustomPauseMenuWidget)
	{
		const bool bShow = ViewModel.bVisible && ViewModel.Page != ECWPauseMenuPage::None;
		const bool bMain = bShow && ViewModel.Page == ECWPauseMenuPage::Main;
		const bool bSave = bShow && ViewModel.Page == ECWPauseMenuPage::Save;
		const bool bLoad = bShow && ViewModel.Page == ECWPauseMenuPage::Load;
		bLastPauseVisible = bShow;
		bLastPauseUMGActive = bShow;
		bLastSaveBrowserVisible = bSave;
		bLastLoadBrowserVisible = bLoad;
		LastPauseMode = bMain ? TEXT("Main") : (bSave ? TEXT("Save") : (bLoad ? TEXT("Load") : TEXT("")));
		LastPauseSummary = bShow ? ViewModel.SummaryText.ToString() : TEXT("");
		LastPauseButtonCount = bMain ? 8 : 0;
		LastSaveSlotCount = bShow ? ViewModel.SaveSlotCount : 0;
		LastSaveVisibleSlotCount = bSave ? FMath::Min(ViewModel.SaveRows.Num(), 5) : 0;
		LastLoadSlotCount = bShow ? ViewModel.LoadSlotCount : 0;
		LastLoadVisibleSlotCount = bLoad ? FMath::Min(ViewModel.LoadRows.Num(), 6) : 0;
		CustomPauseMenuWidget->ApplyViewModel(ViewModel);
		return;
	}

	if (!PausePanel || !SavePanel || !LoadPanel)
	{
		return;
	}

	const bool bShow = ViewModel.bVisible;
	const bool bMain = bShow && ViewModel.Page == ECWPauseMenuPage::Main;
	const bool bSave = bShow && ViewModel.Page == ECWPauseMenuPage::Save;
	const bool bLoad = bShow && ViewModel.Page == ECWPauseMenuPage::Load;

	bLastPauseVisible = bShow;
	bLastPauseUMGActive = bShow;
	bLastSaveBrowserVisible = bSave;
	bLastLoadBrowserVisible = bLoad;

	PauseScrim->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	PausePanel->SetVisibility(bMain ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SaveScrim->SetVisibility(bSave ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SavePanel->SetVisibility(bSave ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	LoadScrim->SetVisibility(bLoad ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	LoadPanel->SetVisibility(bLoad ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

	if (!bShow)
	{
		LastPauseMode.Empty();
		LastPauseSummary.Empty();
		LastPauseButtonCount = 0;
		LastSaveSlotCount = 0;
		LastSaveVisibleSlotCount = 0;
		LastLoadSlotCount = 0;
		LastLoadVisibleSlotCount = 0;
		for (FSaveRowWidgets& Row : SaveRows)
		{
			Row.Button->SetVisibility(ESlateVisibility::Collapsed);
			Row.SourceIndex = INDEX_NONE;
		}
		for (FLoadRowWidgets& Row : LoadRows)
		{
			Row.LoadButton->SetVisibility(ESlateVisibility::Collapsed);
			Row.DeleteButton->SetVisibility(ESlateVisibility::Collapsed);
			Row.SourceIndex = INDEX_NONE;
		}
		return;
	}

	if (bMain)
	{
		LastPauseMode = TEXT("Main");
		const float ModalW = FMath::Max(360.0f * S, FMath::Min(468.0f * S, ViewW - 48.0f * S));
		const float ModalH = FMath::Max(420.0f * S, FMath::Min(584.0f * S, ViewH - 36.0f * S));
		SetSlotPosSize(PausePanel, FVector2D::ZeroVector, FVector2D(ModalW, ModalH));

		const FCWModalChromeLayout L = FCWModalChromeLayout::Build(
			0.0f, 0.0f, ModalW, ModalH, 48.0f, 24.0f, 28.0f, 40.0f, S);
		SetSlotPosSize(PauseHeaderBg, FVector2D(L.BannerX, L.BannerY), FVector2D(L.BannerW, L.BannerH));

		const float CrestSize = 30.0f * S;
		const float TitleW = EstimateTextWidth(TEXT("系统菜单"), 18.0f * S);
		const float TitleGroupW = CrestSize + 10.0f * S + TitleW;
		const float TitleGroupX = (ModalW - TitleGroupW) * 0.5f;
		SetSlotPosSize(PauseCrest, FVector2D(TitleGroupX, L.BannerY + (L.BannerH - CrestSize) * 0.5f),
			FVector2D(CrestSize, CrestSize));
		SetFontSize(PauseTitle, 18.0f * S);
		SetSlotPosSize(PauseTitle,
			FVector2D(TitleGroupX + CrestSize + 10.0f * S, L.BannerY + (L.BannerH - 30.0f * S) * 0.5f),
			FVector2D(FMath::Max(120.0f * S, TitleW + 20.0f * S), 30.0f * S));

		PauseSummary->SetText(ViewModel.SummaryText);
		SetFontSize(PauseSummary, 10.0f * S);
		PauseSummary->SetJustification(ETextJustify::Center);
		SetSlotPosSize(PauseSummary, FVector2D(L.ContentX, L.ContentY), FVector2D(L.ContentW, 22.0f * S));

		const float BtnW = FMath::Min(384.0f * S, L.ContentW);
		const float BtnH = 40.0f * S;
		const float BtnGap = 8.0f * S;
		float BtnY = L.ContentY + 30.0f * S;
		const float BtnX = (ModalW - BtnW) * 0.5f;
		for (int32 Index = 0; Index < PauseButtons.Num(); ++Index)
		{
			SetSlotPosSize(PauseButtons[Index], FVector2D(BtnX, BtnY), FVector2D(BtnW, BtnH));
			SetFontSize(PauseButtonTexts[Index], 14.0f * S);
			BtnY += BtnH + BtnGap;
		}

		SetFontSize(PauseFooter, 10.0f * S);
		SetSlotPosSize(PauseFooter, FVector2D(L.ContentX, L.FooterY), FVector2D(L.ContentW, 18.0f * S));
		LastPauseSummary = ViewModel.SummaryText.ToString();
		LastPauseButtonCount = PauseButtons.Num();
		return;
	}

	LastPauseButtonCount = 0;

	if (bSave)
	{
		LastPauseMode = TEXT("SaveGameBrowser");
		const float ModalW = FMath::Max(520.0f * S, FMath::Min(720.0f * S, ViewW - 56.0f * S));
		const float ModalH = FMath::Max(420.0f * S, FMath::Min(580.0f * S, ViewH - 36.0f * S));
		SetSlotPosSize(SavePanel, FVector2D::ZeroVector, FVector2D(ModalW, ModalH));

		const FCWModalChromeLayout L = FCWModalChromeLayout::Build(
			0.0f, 0.0f, ModalW, ModalH, 48.0f, 24.0f, 26.0f, 24.0f, S);
		SetSlotPosSize(SaveHeaderBg, FVector2D(L.BannerX, L.BannerY), FVector2D(L.BannerW, L.BannerH));
		SetFontSize(SaveTitle, 16.0f * S);
		SetSlotPosSize(SaveTitle, FVector2D(L.HeaderLeftX, L.BannerY + (L.BannerH - 30.0f * S) * 0.5f),
			FVector2D(220.0f * S, 30.0f * S));
		SetFontSize(SaveSubtitle, 9.0f * S);
		SetSlotPosSize(SaveSubtitle, FVector2D(L.HeaderRightX - 360.0f * S, L.BannerY + 16.0f * S),
			FVector2D(360.0f * S, 20.0f * S));

		const float NewH = 36.0f * S;
		SetSlotPosSize(SaveNewButton, FVector2D(L.ContentX, L.ContentY), FVector2D(L.ContentW, NewH));
		SetFontSize(SaveNewButtonText, 11.0f * S);

		float SlotY = L.ContentY + NewH + 10.0f * S;
		const float RowH = 58.0f * S;
		const float RowGap = 5.0f * S;
		const int32 DisplayCount = FMath::Min(ViewModel.SaveRows.Num(), SaveRows.Num());
		for (int32 RowIndex = 0; RowIndex < SaveRows.Num(); ++RowIndex)
		{
			FSaveRowWidgets& Row = SaveRows[RowIndex];
			const bool bValid = RowIndex < DisplayCount && ViewModel.SaveRows[RowIndex].bVisible;
			Row.Button->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			if (!bValid)
			{
				Row.SourceIndex = INDEX_NONE;
				continue;
			}

			const FCWSaveSlotRowViewModel& SlotModel = ViewModel.SaveRows[RowIndex];
			Row.SourceIndex = SlotModel.SourceIndex;
			SetSlotPosSize(Row.Button, FVector2D(L.ContentX, SlotY), FVector2D(L.ContentW, RowH));
			SetSlotPosSize(Row.Canvas, FVector2D::ZeroVector, FVector2D(L.ContentW, RowH));

			const float IconSize = 44.0f * S;
			SetSlotPosSize(Row.Icon, FVector2D(12.0f * S, (RowH - IconSize) * 0.5f),
				FVector2D(IconSize, IconSize));
			const bool bHasIcon = ApplyTextureOrTint(Row.Icon, SlotModel.IconAssetId,
				FLinearColor(0.84f, 0.88f, 0.90f, 0.95f));
			Row.Icon->SetVisibility(bHasIcon ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

			Row.Badge->SetText(SlotModel.BadgeText);
			SetTextColor(Row.Badge, SlotModel.BadgeColor);
			SetFontSize(Row.Badge, 9.0f * S);
			SetSlotPosSize(Row.Badge, FVector2D(72.0f * S, 8.0f * S), FVector2D(52.0f * S, 18.0f * S));

			Row.Name->SetText(SlotModel.NameText);
			SetFontSize(Row.Name, 12.0f * S);
			SetSlotPosSize(Row.Name, FVector2D(128.0f * S, 7.0f * S),
				FVector2D(FMath::Max(140.0f * S, L.ContentW - 260.0f * S), 20.0f * S));

			Row.Detail->SetText(SlotModel.DetailText);
			SetFontSize(Row.Detail, 9.0f * S);
			SetSlotPosSize(Row.Detail, FVector2D(72.0f * S, 28.0f * S),
				FVector2D(FMath::Max(180.0f * S, L.ContentW - 200.0f * S), 18.0f * S));

			Row.Time->SetText(SlotModel.TimeText);
			SetFontSize(Row.Time, 9.0f * S);
			SetSlotPosSize(Row.Time, FVector2D(72.0f * S, 42.0f * S),
				FVector2D(FMath::Max(180.0f * S, L.ContentW - 200.0f * S), 16.0f * S));

			SetFontSize(Row.Action, 10.0f * S);
			SetSlotPosSize(Row.Action, FVector2D(L.ContentW - 110.0f * S, 20.0f * S),
				FVector2D(96.0f * S, 20.0f * S));
			SlotY += RowH + RowGap;
		}

		SaveEmpty->SetVisibility(ViewModel.SaveRows.Num() == 0
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		SaveEmpty->SetText(ViewModel.SaveEmptyText);
		SetFontSize(SaveEmpty, 11.0f * S);
		SetSlotPosSize(SaveEmpty, FVector2D(L.ContentX, L.ContentY + 56.0f * S),
			FVector2D(L.ContentW, 24.0f * S));

		const float BackW = 200.0f * S;
		const float BackH = 32.0f * S;
		SetSlotPosSize(SaveBackButton, FVector2D((ModalW - BackW) * 0.5f, L.FooterY - 34.0f * S),
			FVector2D(BackW, BackH));
		SetFontSize(SaveBackButtonText, 11.0f * S);

		LastSaveSlotCount = ViewModel.SaveSlotCount;
		LastSaveVisibleSlotCount = DisplayCount;
		LastLoadSlotCount = 0;
		LastLoadVisibleSlotCount = 0;
		return;
	}

	if (bLoad)
	{
		LastPauseMode = TEXT("LoadGameBrowser");
		const float ModalW = FMath::Max(520.0f * S, FMath::Min(720.0f * S, ViewW - 56.0f * S));
		const float ModalH = FMath::Max(420.0f * S, FMath::Min(580.0f * S, ViewH - 36.0f * S));
		SetSlotPosSize(LoadPanel, FVector2D::ZeroVector, FVector2D(ModalW, ModalH));

		const FCWModalChromeLayout L = FCWModalChromeLayout::Build(
			0.0f, 0.0f, ModalW, ModalH, 48.0f, 24.0f, 26.0f, 24.0f, S);
		SetSlotPosSize(LoadHeaderBg, FVector2D(L.BannerX, L.BannerY), FVector2D(L.BannerW, L.BannerH));
		SetFontSize(LoadTitle, 16.0f * S);
		SetSlotPosSize(LoadTitle, FVector2D(L.HeaderLeftX, L.BannerY + (L.BannerH - 30.0f * S) * 0.5f),
			FVector2D(220.0f * S, 30.0f * S));
		SetFontSize(LoadSubtitle, 9.0f * S);
		SetSlotPosSize(LoadSubtitle, FVector2D(L.HeaderRightX - 360.0f * S, L.BannerY + 16.0f * S),
			FVector2D(360.0f * S, 20.0f * S));

		const float RowH = 58.0f * S;
		const float RowGap = 5.0f * S;
		const float DeleteW = 66.0f * S;
		const float ActionGap = 8.0f * S;
		const float LoadW = L.ContentW - DeleteW - ActionGap;
		const int32 DisplayCount = FMath::Min(ViewModel.LoadRows.Num(), LoadRows.Num());
		float SlotY = L.ContentY;
		for (int32 RowIndex = 0; RowIndex < LoadRows.Num(); ++RowIndex)
		{
			FLoadRowWidgets& Row = LoadRows[RowIndex];
			const bool bValid = RowIndex < DisplayCount && ViewModel.LoadRows[RowIndex].bVisible;
			Row.LoadButton->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			Row.DeleteButton->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			if (!bValid)
			{
				Row.SourceIndex = INDEX_NONE;
				continue;
			}

			const FCWSaveSlotRowViewModel& SlotModel = ViewModel.LoadRows[RowIndex];
			Row.SourceIndex = SlotModel.SourceIndex;
			SetSlotPosSize(Row.LoadButton, FVector2D(L.ContentX, SlotY), FVector2D(LoadW, RowH));
			SetSlotPosSize(Row.Canvas, FVector2D::ZeroVector, FVector2D(LoadW, RowH));
			SetSlotPosSize(Row.DeleteButton,
				FVector2D(L.ContentX + LoadW + ActionGap, SlotY + (RowH - 30.0f * S) * 0.5f),
				FVector2D(DeleteW, 30.0f * S));
			SetFontSize(Row.DeleteButtonText, 10.0f * S);

			const float IconSize = 44.0f * S;
			SetSlotPosSize(Row.Icon, FVector2D(12.0f * S, (RowH - IconSize) * 0.5f),
				FVector2D(IconSize, IconSize));
			const bool bHasIcon = ApplyTextureOrTint(Row.Icon, SlotModel.IconAssetId,
				FLinearColor(0.84f, 0.88f, 0.90f, 0.95f));
			Row.Icon->SetVisibility(bHasIcon ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

			Row.Badge->SetText(SlotModel.BadgeText);
			SetTextColor(Row.Badge, SlotModel.BadgeColor);
			SetFontSize(Row.Badge, 9.0f * S);
			SetSlotPosSize(Row.Badge, FVector2D(72.0f * S, 8.0f * S), FVector2D(52.0f * S, 18.0f * S));

			Row.Name->SetText(SlotModel.NameText);
			SetFontSize(Row.Name, 12.0f * S);
			SetSlotPosSize(Row.Name, FVector2D(128.0f * S, 7.0f * S),
				FVector2D(FMath::Max(120.0f * S, LoadW - 250.0f * S), 20.0f * S));

			Row.Detail->SetText(SlotModel.DetailText);
			SetFontSize(Row.Detail, 9.0f * S);
			SetSlotPosSize(Row.Detail, FVector2D(72.0f * S, 28.0f * S),
				FVector2D(FMath::Max(160.0f * S, LoadW - 190.0f * S), 18.0f * S));

			Row.Time->SetText(SlotModel.TimeText);
			SetFontSize(Row.Time, 9.0f * S);
			SetSlotPosSize(Row.Time, FVector2D(72.0f * S, 42.0f * S),
				FVector2D(FMath::Max(160.0f * S, LoadW - 190.0f * S), 16.0f * S));

			SetFontSize(Row.Action, 10.0f * S);
			SetSlotPosSize(Row.Action, FVector2D(LoadW - 70.0f * S, 20.0f * S),
				FVector2D(58.0f * S, 20.0f * S));
			SlotY += RowH + RowGap;
		}

		LoadEmpty->SetVisibility(ViewModel.LoadRows.Num() == 0
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		LoadEmpty->SetText(ViewModel.LoadEmptyText);
		SetFontSize(LoadEmpty, 11.0f * S);
		SetSlotPosSize(LoadEmpty, FVector2D(L.ContentX, L.ContentY + 40.0f * S),
			FVector2D(L.ContentW, 24.0f * S));

		const float BackW = 200.0f * S;
		const float BackH = 32.0f * S;
		SetSlotPosSize(LoadBackButton, FVector2D((ModalW - BackW) * 0.5f, L.FooterY - 34.0f * S),
			FVector2D(BackW, BackH));
		SetFontSize(LoadBackButtonText, 11.0f * S);

		LastLoadSlotCount = ViewModel.LoadSlotCount;
		LastLoadVisibleSlotCount = DisplayCount;
		LastSaveSlotCount = 0;
		LastSaveVisibleSlotCount = 0;
		return;
	}

	LastPauseMode = TEXT("None");
	LastSaveSlotCount = 0;
	LastSaveVisibleSlotCount = 0;
	LastLoadSlotCount = 0;
	LastLoadVisibleSlotCount = 0;
}
void UCWHUDRootWidget::HandlePauseResumeClicked()
{
	if (PauseMenuController)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::Resume, 0);
	}
}
void UCWHUDRootWidget::HandlePauseCharacterClicked()
{
	if (PauseMenuController)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::OpenCharacterSheet, 0);
	}
}
void UCWHUDRootWidget::HandlePauseInventoryClicked()
{
	if (PauseMenuController)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::OpenInventory, 0);
	}
}
void UCWHUDRootWidget::HandlePauseSaveClicked()
{
	if (PauseMenuController)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::OpenSaveBrowser, 0);
	}
}
void UCWHUDRootWidget::HandlePauseLoadClicked()
{
	if (PauseMenuController)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::OpenLoadBrowser, 0);
	}
}
void UCWHUDRootWidget::HandlePauseQuickSaveClicked()
{
	if (PauseMenuController)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::QuickSave, 0);
	}
}
void UCWHUDRootWidget::HandlePauseQuickLoadClicked()
{
	if (PauseMenuController)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::QuickLoad, 0);
	}
}
void UCWHUDRootWidget::HandlePauseQuitClicked()
{
	if (PauseMenuController)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::Quit, 0);
	}
}
void UCWHUDRootWidget::HandleSaveBackClicked()
{
	if (PauseMenuController)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::BackToMain, 0);
	}
}
void UCWHUDRootWidget::HandleSaveNewClicked()
{
	if (PauseMenuController)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::NewSave, 0);
	}
}
void UCWHUDRootWidget::HandleSaveRow0Clicked()
{
	if (PauseMenuController && SaveRows.IsValidIndex(0)
		&& SaveRows[0].SourceIndex != INDEX_NONE)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::SaveSlot, SaveRows[0].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleSaveRow1Clicked()
{
	if (PauseMenuController && SaveRows.IsValidIndex(1)
		&& SaveRows[1].SourceIndex != INDEX_NONE)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::SaveSlot, SaveRows[1].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleSaveRow2Clicked()
{
	if (PauseMenuController && SaveRows.IsValidIndex(2)
		&& SaveRows[2].SourceIndex != INDEX_NONE)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::SaveSlot, SaveRows[2].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleSaveRow3Clicked()
{
	if (PauseMenuController && SaveRows.IsValidIndex(3)
		&& SaveRows[3].SourceIndex != INDEX_NONE)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::SaveSlot, SaveRows[3].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleSaveRow4Clicked()
{
	if (PauseMenuController && SaveRows.IsValidIndex(4)
		&& SaveRows[4].SourceIndex != INDEX_NONE)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::SaveSlot, SaveRows[4].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLoadBackClicked()
{
	if (PauseMenuController)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::BackToMain, 0);
	}
}
void UCWHUDRootWidget::HandleLoadRow0Clicked()
{
	if (PauseMenuController && LoadRows.IsValidIndex(0)
		&& LoadRows[0].SourceIndex != INDEX_NONE)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::LoadSlot, LoadRows[0].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLoadRow1Clicked()
{
	if (PauseMenuController && LoadRows.IsValidIndex(1)
		&& LoadRows[1].SourceIndex != INDEX_NONE)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::LoadSlot, LoadRows[1].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLoadRow2Clicked()
{
	if (PauseMenuController && LoadRows.IsValidIndex(2)
		&& LoadRows[2].SourceIndex != INDEX_NONE)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::LoadSlot, LoadRows[2].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLoadRow3Clicked()
{
	if (PauseMenuController && LoadRows.IsValidIndex(3)
		&& LoadRows[3].SourceIndex != INDEX_NONE)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::LoadSlot, LoadRows[3].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLoadRow4Clicked()
{
	if (PauseMenuController && LoadRows.IsValidIndex(4)
		&& LoadRows[4].SourceIndex != INDEX_NONE)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::LoadSlot, LoadRows[4].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLoadRow5Clicked()
{
	if (PauseMenuController && LoadRows.IsValidIndex(5)
		&& LoadRows[5].SourceIndex != INDEX_NONE)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::LoadSlot, LoadRows[5].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLoadDelete0Clicked()
{
	if (PauseMenuController && LoadRows.IsValidIndex(0)
		&& LoadRows[0].SourceIndex != INDEX_NONE)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::DeleteSlot, LoadRows[0].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLoadDelete1Clicked()
{
	if (PauseMenuController && LoadRows.IsValidIndex(1)
		&& LoadRows[1].SourceIndex != INDEX_NONE)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::DeleteSlot, LoadRows[1].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLoadDelete2Clicked()
{
	if (PauseMenuController && LoadRows.IsValidIndex(2)
		&& LoadRows[2].SourceIndex != INDEX_NONE)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::DeleteSlot, LoadRows[2].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLoadDelete3Clicked()
{
	if (PauseMenuController && LoadRows.IsValidIndex(3)
		&& LoadRows[3].SourceIndex != INDEX_NONE)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::DeleteSlot, LoadRows[3].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLoadDelete4Clicked()
{
	if (PauseMenuController && LoadRows.IsValidIndex(4)
		&& LoadRows[4].SourceIndex != INDEX_NONE)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::DeleteSlot, LoadRows[4].SourceIndex);
	}
}
void UCWHUDRootWidget::HandleLoadDelete5Clicked()
{
	if (PauseMenuController && LoadRows.IsValidIndex(5)
		&& LoadRows[5].SourceIndex != INDEX_NONE)
	{
		PauseMenuController->Dispatch(ECWPauseMenuAction::DeleteSlot, LoadRows[5].SourceIndex);
	}
}

void UCWHUDRootWidget::HandlePauseMenuWidgetAction(ECWPauseMenuAction Action, int32 Value)
{
	if (PauseMenuController)
	{
		PauseMenuController->Dispatch(Action, Value);
	}
}
