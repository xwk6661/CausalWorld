// Copyright CausalWorld Project. All Rights Reserved.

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
#include "Json.h"
#include "Core/CWGameplayTypes.h"
#include "UI/CWUIKitSubsystem.h"
#include "UI/CWUITheme.h"
#include "Character/CWCharacter.h"
#include "Character/CWNPCCharacter.h"
#include "AI/CWAIController.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWCombatTypes.h"
#include "Combat/CWTargetingComponent.h"
#include "Core/HUD/CWHUDDialogueOverlay.h"
#include "Core/HUD/CWHUDLootingOverlay.h"
#include "Dialogue/CWDialogueSession.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWHUD.h"
#include "Core/CWSaveManager.h"
#include "Engine/World.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/CWInteractableActor.h"
#include "Interaction/CWInteractionComponent.h"
#include "Inventory/CWItemActor.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Simulation/CWContentRegistrySubsystem.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWSpatialRegistrySubsystem.h"
#include "Simulation/CWWorldClockSubsystem.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/Quest/CWQuestWebSubsystem.h"
#include "UI/CWUIKitMap.h"
#include "UI/CWHUDRootWidgetInternal.h"

using namespace CWHUDRootWidgetInternal;
void UCWHUDRootWidget::BuildPauseMenu()
{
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
void UCWHUDRootWidget::RefreshPauseMenu(ACWHUD* HUD, float ViewW, float ViewH,
	bool bOpen, bool bUMGActive, float S)
{
	if (!HUD || !PausePanel || !SavePanel || !LoadPanel)
	{
		return;
	}

	const bool bShow = bOpen && bUMGActive;
	const bool bMain = bShow && HUD->PauseSubMenuMode == ECWPauseSubMenuMode::Main;
	const bool bSave = bShow && HUD->PauseSubMenuMode == ECWPauseSubMenuMode::SaveGameBrowser;
	const bool bLoad = bShow && HUD->PauseSubMenuMode == ECWPauseSubMenuMode::LoadGameBrowser;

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

	APlayerController* PC = HUD->GetOwningPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;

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
		float TitleW = 0.0f;
		float TitleH = 0.0f;
		HUD->GetTextSize(TEXT("系统菜单"), TitleW, TitleH, nullptr, 1.18f * S);
		const float TitleGroupW = CrestSize + 10.0f * S + TitleW;
		const float TitleGroupX = (ModalW - TitleGroupW) * 0.5f;
		SetSlotPosSize(PauseCrest, FVector2D(TitleGroupX, L.BannerY + (L.BannerH - CrestSize) * 0.5f),
			FVector2D(CrestSize, CrestSize));
		SetFontSize(PauseTitle, 18.0f * S);
		SetSlotPosSize(PauseTitle,
			FVector2D(TitleGroupX + CrestSize + 10.0f * S, L.BannerY + (L.BannerH - 30.0f * S) * 0.5f),
			FVector2D(FMath::Max(120.0f * S, TitleW + 20.0f * S), 30.0f * S));

		float HP = 100.0f;
		float MaxHP = 100.0f;
		float AP = 83.0f;
		float MaxAP = 83.0f;
		float CurW = 0.0f;
		float MaxW = 150.0f;
		if (PlayerChar && PlayerChar->SpecialStats)
		{
			HP = PlayerChar->SpecialStats->CurrentHealth;
			MaxHP = PlayerChar->SpecialStats->GetMaxHealth();
			AP = PlayerChar->SpecialStats->CurrentActionPoints;
			MaxAP = PlayerChar->SpecialStats->GetMaxActionPoints();
			CurW = PlayerChar->SpecialStats->CurrentCarryWeight;
			MaxW = PlayerChar->SpecialStats->GetMaxCarryWeight();
		}
		const FString Summary = FString::Printf(
			TEXT("生命 %.0f/%.0f  ·  耐力 %.0f/%.0f  ·  负重 %.1f/%.1f kg"),
			HP, MaxHP, AP, MaxAP, CurW, MaxW);
		PauseSummary->SetText(FText::FromString(Summary));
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
		LastPauseSummary = Summary;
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
		const int32 DisplayCount = FMath::Min(HUD->CachedSaveSlots.Num(), SaveRows.Num());
		for (int32 RowIndex = 0; RowIndex < SaveRows.Num(); ++RowIndex)
		{
			FSaveRowWidgets& Row = SaveRows[RowIndex];
			const bool bValid = RowIndex < DisplayCount;
			Row.Button->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			if (!bValid)
			{
				Row.SourceIndex = INDEX_NONE;
				continue;
			}

			const FCWSaveSlotMetadata& SlotMeta = HUD->CachedSaveSlots[RowIndex];
			Row.SourceIndex = RowIndex;
			SetSlotPosSize(Row.Button, FVector2D(L.ContentX, SlotY), FVector2D(L.ContentW, RowH));
			SetSlotPosSize(Row.Canvas, FVector2D::ZeroVector, FVector2D(L.ContentW, RowH));

			const float IconSize = 44.0f * S;
			SetSlotPosSize(Row.Icon, FVector2D(12.0f * S, (RowH - IconSize) * 0.5f),
				FVector2D(IconSize, IconSize));
			const bool bHasIcon = ApplyTextureOrTint(Row.Icon,
				CWUIKitMap::LandmarkBadge(SlotMeta.LocationName),
				FLinearColor(0.84f, 0.88f, 0.90f, 0.95f));
			Row.Icon->SetVisibility(bHasIcon ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

			FString BadgeText = TEXT("手动");
			FLinearColor BadgeColor = CWUITheme::VitalAP;
			if (SlotMeta.SaveType == ECWSaveSlotType::Quick)
			{
				BadgeText = TEXT("快速");
				BadgeColor = FLinearColor(0.92f, 0.66f, 0.22f, 1.0f);
			}
			else if (SlotMeta.SaveType == ECWSaveSlotType::Auto)
			{
				BadgeText = TEXT("自动");
				BadgeColor = CWUITheme::MutedTeal;
			}
			Row.Badge->SetText(FText::FromString(BadgeText));
			SetTextColor(Row.Badge, BadgeColor);
			SetFontSize(Row.Badge, 9.0f * S);
			SetSlotPosSize(Row.Badge, FVector2D(72.0f * S, 8.0f * S), FVector2D(52.0f * S, 18.0f * S));

			const FString DisplayName = SlotMeta.DisplayName.IsEmpty() ? SlotMeta.SlotName : SlotMeta.DisplayName;
			Row.Name->SetText(FText::FromString(DisplayName));
			SetFontSize(Row.Name, 12.0f * S);
			SetSlotPosSize(Row.Name, FVector2D(128.0f * S, 7.0f * S),
				FVector2D(FMath::Max(140.0f * S, L.ContentW - 260.0f * S), 20.0f * S));

			Row.Detail->SetText(FText::FromString(FString::Printf(
				TEXT("区域: %s  ·  Lv.%d  ·  HP %.0f/%.0f"),
				*SlotMeta.LocationName, SlotMeta.CharacterLevel, SlotMeta.Health, SlotMeta.MaxHealth)));
			SetFontSize(Row.Detail, 9.0f * S);
			SetSlotPosSize(Row.Detail, FVector2D(72.0f * S, 28.0f * S),
				FVector2D(FMath::Max(180.0f * S, L.ContentW - 200.0f * S), 18.0f * S));

			const FString DateStr = SlotMeta.DateFormatted.StartsWith(TEXT("1970-"))
				? TEXT("早期记录") : SlotMeta.DateFormatted;
			const FString PlayStr = SlotMeta.PlayTimeFormatted.IsEmpty()
				? TEXT("--:--:--") : SlotMeta.PlayTimeFormatted;
			Row.Time->SetText(FText::FromString(FString::Printf(TEXT("%s  ·  游玩 %s"),
				*DateStr, *PlayStr)));
			SetFontSize(Row.Time, 9.0f * S);
			SetSlotPosSize(Row.Time, FVector2D(72.0f * S, 42.0f * S),
				FVector2D(FMath::Max(180.0f * S, L.ContentW - 200.0f * S), 16.0f * S));

			SetFontSize(Row.Action, 10.0f * S);
			SetSlotPosSize(Row.Action, FVector2D(L.ContentW - 110.0f * S, 20.0f * S),
				FVector2D(96.0f * S, 20.0f * S));
			SlotY += RowH + RowGap;
		}

		SaveEmpty->SetVisibility(DisplayCount == 0
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		SetFontSize(SaveEmpty, 11.0f * S);
		SetSlotPosSize(SaveEmpty, FVector2D(L.ContentX, L.ContentY + 56.0f * S),
			FVector2D(L.ContentW, 24.0f * S));

		const float BackW = 200.0f * S;
		const float BackH = 32.0f * S;
		SetSlotPosSize(SaveBackButton, FVector2D((ModalW - BackW) * 0.5f, L.FooterY - 34.0f * S),
			FVector2D(BackW, BackH));
		SetFontSize(SaveBackButtonText, 11.0f * S);

		LastSaveSlotCount = HUD->CachedSaveSlots.Num();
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
		const int32 DisplayCount = FMath::Min(HUD->CachedSaveSlots.Num(), LoadRows.Num());
		float SlotY = L.ContentY;
		for (int32 RowIndex = 0; RowIndex < LoadRows.Num(); ++RowIndex)
		{
			FLoadRowWidgets& Row = LoadRows[RowIndex];
			const bool bValid = RowIndex < DisplayCount;
			Row.LoadButton->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			Row.DeleteButton->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			if (!bValid)
			{
				Row.SourceIndex = INDEX_NONE;
				continue;
			}

			const FCWSaveSlotMetadata& SlotMeta = HUD->CachedSaveSlots[RowIndex];
			Row.SourceIndex = RowIndex;
			SetSlotPosSize(Row.LoadButton, FVector2D(L.ContentX, SlotY), FVector2D(LoadW, RowH));
			SetSlotPosSize(Row.Canvas, FVector2D::ZeroVector, FVector2D(LoadW, RowH));
			SetSlotPosSize(Row.DeleteButton,
				FVector2D(L.ContentX + LoadW + ActionGap, SlotY + (RowH - 30.0f * S) * 0.5f),
				FVector2D(DeleteW, 30.0f * S));
			SetFontSize(Row.DeleteButtonText, 10.0f * S);

			const float IconSize = 44.0f * S;
			SetSlotPosSize(Row.Icon, FVector2D(12.0f * S, (RowH - IconSize) * 0.5f),
				FVector2D(IconSize, IconSize));
			const bool bHasIcon = ApplyTextureOrTint(Row.Icon,
				CWUIKitMap::LandmarkBadge(SlotMeta.LocationName),
				FLinearColor(0.84f, 0.88f, 0.90f, 0.95f));
			Row.Icon->SetVisibility(bHasIcon ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

			FString BadgeText = TEXT("手动");
			FLinearColor BadgeColor = CWUITheme::VitalAP;
			if (SlotMeta.SaveType == ECWSaveSlotType::Quick)
			{
				BadgeText = TEXT("快速");
				BadgeColor = FLinearColor(0.92f, 0.66f, 0.22f, 1.0f);
			}
			else if (SlotMeta.SaveType == ECWSaveSlotType::Auto)
			{
				BadgeText = TEXT("自动");
				BadgeColor = CWUITheme::MutedTeal;
			}
			Row.Badge->SetText(FText::FromString(BadgeText));
			SetTextColor(Row.Badge, BadgeColor);
			SetFontSize(Row.Badge, 9.0f * S);
			SetSlotPosSize(Row.Badge, FVector2D(72.0f * S, 8.0f * S), FVector2D(52.0f * S, 18.0f * S));

			const FString DisplayName = SlotMeta.DisplayName.IsEmpty() ? SlotMeta.SlotName : SlotMeta.DisplayName;
			Row.Name->SetText(FText::FromString(DisplayName));
			SetFontSize(Row.Name, 12.0f * S);
			SetSlotPosSize(Row.Name, FVector2D(128.0f * S, 7.0f * S),
				FVector2D(FMath::Max(120.0f * S, LoadW - 250.0f * S), 20.0f * S));

			Row.Detail->SetText(FText::FromString(FString::Printf(
				TEXT("区域: %s  ·  Lv.%d  ·  HP %.0f/%.0f"),
				*SlotMeta.LocationName, SlotMeta.CharacterLevel, SlotMeta.Health, SlotMeta.MaxHealth)));
			SetFontSize(Row.Detail, 9.0f * S);
			SetSlotPosSize(Row.Detail, FVector2D(72.0f * S, 28.0f * S),
				FVector2D(FMath::Max(160.0f * S, LoadW - 190.0f * S), 18.0f * S));

			const FString DateStr = SlotMeta.DateFormatted.StartsWith(TEXT("1970-"))
				? TEXT("早期记录") : SlotMeta.DateFormatted;
			const FString PlayStr = SlotMeta.PlayTimeFormatted.IsEmpty()
				? TEXT("--:--:--") : SlotMeta.PlayTimeFormatted;
			Row.Time->SetText(FText::FromString(FString::Printf(TEXT("%s  ·  游玩 %s"),
				*DateStr, *PlayStr)));
			SetFontSize(Row.Time, 9.0f * S);
			SetSlotPosSize(Row.Time, FVector2D(72.0f * S, 42.0f * S),
				FVector2D(FMath::Max(160.0f * S, LoadW - 190.0f * S), 16.0f * S));

			SetFontSize(Row.Action, 10.0f * S);
			SetSlotPosSize(Row.Action, FVector2D(LoadW - 70.0f * S, 20.0f * S),
				FVector2D(58.0f * S, 20.0f * S));
			SlotY += RowH + RowGap;
		}

		LoadEmpty->SetVisibility(DisplayCount == 0
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		SetFontSize(LoadEmpty, 11.0f * S);
		SetSlotPosSize(LoadEmpty, FVector2D(L.ContentX, L.ContentY + 40.0f * S),
			FVector2D(L.ContentW, 24.0f * S));

		const float BackW = 200.0f * S;
		const float BackH = 32.0f * S;
		SetSlotPosSize(LoadBackButton, FVector2D((ModalW - BackW) * 0.5f, L.FooterY - 34.0f * S),
			FVector2D(BackW, BackH));
		SetFontSize(LoadBackButtonText, 11.0f * S);

		LastLoadSlotCount = HUD->CachedSaveSlots.Num();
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
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->ClosePauseMenu();
	}
}
void UCWHUDRootWidget::HandlePauseCharacterClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->ClosePauseMenu();
		HUD->OpenCharacterSheet();
	}
}
void UCWHUDRootWidget::HandlePauseInventoryClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->ClosePauseMenu();
		HUD->OpenInventory();
	}
}
void UCWHUDRootWidget::HandlePauseSaveClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->OpenSaveGameBrowser();
	}
}
void UCWHUDRootWidget::HandlePauseLoadClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->OpenLoadGameBrowser();
	}
}
void UCWHUDRootWidget::HandlePauseQuickSaveClicked()
{
	ACWHUD* HUD = GetCWHUD();
	if (!HUD)
	{
		return;
	}

	if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
	{
		SaveMgr->QuickSave();
	}
	else
	{
		APlayerController* PC = HUD->GetOwningPlayerController();
		if (ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr)
		{
			PlayerChar->QuickSaveGame();
		}
	}
}
void UCWHUDRootWidget::HandlePauseQuickLoadClicked()
{
	ACWHUD* HUD = GetCWHUD();
	if (!HUD)
	{
		return;
	}

	HUD->ClosePauseMenu();
	if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
	{
		SaveMgr->QuickLoad();
	}
	else
	{
		APlayerController* PC = HUD->GetOwningPlayerController();
		if (ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr)
		{
			PlayerChar->QuickLoadGame();
		}
	}
}
void UCWHUDRootWidget::HandlePauseQuitClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		UKismetSystemLibrary::QuitGame(HUD, HUD->GetOwningPlayerController(),
			EQuitPreference::Quit, false);
	}
}
void UCWHUDRootWidget::HandleSaveBackClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->BackToPauseMainMenu();
	}
}
void UCWHUDRootWidget::HandleSaveNewClicked()
{
	ACWHUD* HUD = GetCWHUD();
	if (!HUD)
	{
		return;
	}
	if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
	{
		const FString NewSlot = SaveMgr->GenerateNewManualSlotName();
		SaveMgr->SaveGame(NewSlot, ECWSaveSlotType::Manual);
		HUD->RefreshSaveSlotList();
	}
}
void UCWHUDRootWidget::HandleSaveRow0Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && SaveRows.IsValidIndex(0)
		&& HUD->CachedSaveSlots.IsValidIndex(SaveRows[0].SourceIndex))
	{
		if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
		{
			const FCWSaveSlotMetadata& SlotMeta = HUD->CachedSaveSlots[SaveRows[0].SourceIndex];
			SaveMgr->SaveGame(SlotMeta.SlotName, SlotMeta.SaveType, SlotMeta.DisplayName);
			HUD->RefreshSaveSlotList();
		}
	}
}
void UCWHUDRootWidget::HandleSaveRow1Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && SaveRows.IsValidIndex(1)
		&& HUD->CachedSaveSlots.IsValidIndex(SaveRows[1].SourceIndex))
	{
		if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
		{
			const FCWSaveSlotMetadata& SlotMeta = HUD->CachedSaveSlots[SaveRows[1].SourceIndex];
			SaveMgr->SaveGame(SlotMeta.SlotName, SlotMeta.SaveType, SlotMeta.DisplayName);
			HUD->RefreshSaveSlotList();
		}
	}
}
void UCWHUDRootWidget::HandleSaveRow2Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && SaveRows.IsValidIndex(2)
		&& HUD->CachedSaveSlots.IsValidIndex(SaveRows[2].SourceIndex))
	{
		if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
		{
			const FCWSaveSlotMetadata& SlotMeta = HUD->CachedSaveSlots[SaveRows[2].SourceIndex];
			SaveMgr->SaveGame(SlotMeta.SlotName, SlotMeta.SaveType, SlotMeta.DisplayName);
			HUD->RefreshSaveSlotList();
		}
	}
}
void UCWHUDRootWidget::HandleSaveRow3Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && SaveRows.IsValidIndex(3)
		&& HUD->CachedSaveSlots.IsValidIndex(SaveRows[3].SourceIndex))
	{
		if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
		{
			const FCWSaveSlotMetadata& SlotMeta = HUD->CachedSaveSlots[SaveRows[3].SourceIndex];
			SaveMgr->SaveGame(SlotMeta.SlotName, SlotMeta.SaveType, SlotMeta.DisplayName);
			HUD->RefreshSaveSlotList();
		}
	}
}
void UCWHUDRootWidget::HandleSaveRow4Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && SaveRows.IsValidIndex(4)
		&& HUD->CachedSaveSlots.IsValidIndex(SaveRows[4].SourceIndex))
	{
		if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
		{
			const FCWSaveSlotMetadata& SlotMeta = HUD->CachedSaveSlots[SaveRows[4].SourceIndex];
			SaveMgr->SaveGame(SlotMeta.SlotName, SlotMeta.SaveType, SlotMeta.DisplayName);
			HUD->RefreshSaveSlotList();
		}
	}
}
void UCWHUDRootWidget::HandleLoadBackClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->BackToPauseMainMenu();
	}
}
void UCWHUDRootWidget::HandleLoadRow0Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LoadRows.IsValidIndex(0)
		&& HUD->CachedSaveSlots.IsValidIndex(LoadRows[0].SourceIndex))
	{
		if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
		{
			const FString SlotName = HUD->CachedSaveSlots[LoadRows[0].SourceIndex].SlotName;
			HUD->ClosePauseMenu();
			SaveMgr->LoadGame(SlotName);
		}
	}
}
void UCWHUDRootWidget::HandleLoadRow1Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LoadRows.IsValidIndex(1)
		&& HUD->CachedSaveSlots.IsValidIndex(LoadRows[1].SourceIndex))
	{
		if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
		{
			const FString SlotName = HUD->CachedSaveSlots[LoadRows[1].SourceIndex].SlotName;
			HUD->ClosePauseMenu();
			SaveMgr->LoadGame(SlotName);
		}
	}
}
void UCWHUDRootWidget::HandleLoadRow2Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LoadRows.IsValidIndex(2)
		&& HUD->CachedSaveSlots.IsValidIndex(LoadRows[2].SourceIndex))
	{
		if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
		{
			const FString SlotName = HUD->CachedSaveSlots[LoadRows[2].SourceIndex].SlotName;
			HUD->ClosePauseMenu();
			SaveMgr->LoadGame(SlotName);
		}
	}
}
void UCWHUDRootWidget::HandleLoadRow3Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LoadRows.IsValidIndex(3)
		&& HUD->CachedSaveSlots.IsValidIndex(LoadRows[3].SourceIndex))
	{
		if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
		{
			const FString SlotName = HUD->CachedSaveSlots[LoadRows[3].SourceIndex].SlotName;
			HUD->ClosePauseMenu();
			SaveMgr->LoadGame(SlotName);
		}
	}
}
void UCWHUDRootWidget::HandleLoadRow4Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LoadRows.IsValidIndex(4)
		&& HUD->CachedSaveSlots.IsValidIndex(LoadRows[4].SourceIndex))
	{
		if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
		{
			const FString SlotName = HUD->CachedSaveSlots[LoadRows[4].SourceIndex].SlotName;
			HUD->ClosePauseMenu();
			SaveMgr->LoadGame(SlotName);
		}
	}
}
void UCWHUDRootWidget::HandleLoadRow5Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LoadRows.IsValidIndex(5)
		&& HUD->CachedSaveSlots.IsValidIndex(LoadRows[5].SourceIndex))
	{
		if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
		{
			const FString SlotName = HUD->CachedSaveSlots[LoadRows[5].SourceIndex].SlotName;
			HUD->ClosePauseMenu();
			SaveMgr->LoadGame(SlotName);
		}
	}
}
void UCWHUDRootWidget::HandleLoadDelete0Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LoadRows.IsValidIndex(0)
		&& HUD->CachedSaveSlots.IsValidIndex(LoadRows[0].SourceIndex))
	{
		if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
		{
			SaveMgr->DeleteSaveSlot(HUD->CachedSaveSlots[LoadRows[0].SourceIndex].SlotName);
			HUD->RefreshSaveSlotList();
		}
	}
}
void UCWHUDRootWidget::HandleLoadDelete1Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LoadRows.IsValidIndex(1)
		&& HUD->CachedSaveSlots.IsValidIndex(LoadRows[1].SourceIndex))
	{
		if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
		{
			SaveMgr->DeleteSaveSlot(HUD->CachedSaveSlots[LoadRows[1].SourceIndex].SlotName);
			HUD->RefreshSaveSlotList();
		}
	}
}
void UCWHUDRootWidget::HandleLoadDelete2Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LoadRows.IsValidIndex(2)
		&& HUD->CachedSaveSlots.IsValidIndex(LoadRows[2].SourceIndex))
	{
		if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
		{
			SaveMgr->DeleteSaveSlot(HUD->CachedSaveSlots[LoadRows[2].SourceIndex].SlotName);
			HUD->RefreshSaveSlotList();
		}
	}
}
void UCWHUDRootWidget::HandleLoadDelete3Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LoadRows.IsValidIndex(3)
		&& HUD->CachedSaveSlots.IsValidIndex(LoadRows[3].SourceIndex))
	{
		if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
		{
			SaveMgr->DeleteSaveSlot(HUD->CachedSaveSlots[LoadRows[3].SourceIndex].SlotName);
			HUD->RefreshSaveSlotList();
		}
	}
}
void UCWHUDRootWidget::HandleLoadDelete4Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LoadRows.IsValidIndex(4)
		&& HUD->CachedSaveSlots.IsValidIndex(LoadRows[4].SourceIndex))
	{
		if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
		{
			SaveMgr->DeleteSaveSlot(HUD->CachedSaveSlots[LoadRows[4].SourceIndex].SlotName);
			HUD->RefreshSaveSlotList();
		}
	}
}
void UCWHUDRootWidget::HandleLoadDelete5Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LoadRows.IsValidIndex(5)
		&& HUD->CachedSaveSlots.IsValidIndex(LoadRows[5].SourceIndex))
	{
		if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
		{
			SaveMgr->DeleteSaveSlot(HUD->CachedSaveSlots[LoadRows[5].SourceIndex].SlotName);
			HUD->RefreshSaveSlotList();
		}
	}
}
