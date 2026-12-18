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
#include "UI/CWUITheme.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "UI/CWUIKitMap.h"
#include "UI/CWHUDRootWidgetInternal.h"
#include "UI/CWHUDCharacterSheetController.h"
#include "UI/CWHUDStatusController.h"
#include "UI/CWDocumentController.h"
#include "UI/CWDialogueController.h"
#include "UI/CWDialogueWidget.h"
#include "UI/CWInventoryController.h"
#include "UI/CWInventoryScreenWidget.h"
#include "UI/CWLootingController.h"
#include "UI/CWPauseMenuController.h"
#include "UI/CWQuestLogController.h"

using namespace CWHUDRootWidgetInternal;
void UCWHUDRootWidget::BuildCompass()
{
	CompassHost = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CompassHost"));
	AddToCanvas(CompassHost, FAnchors(0.5f, 0.0f, 0.5f, 0.0f), FVector2D(0.5f, 0.0f), FVector2D(0.0f, 22.0f), FVector2D(420.0f, 90.0f));

	CompassTrack = MakeImage(TEXT("CompassTrack"), FLinearColor(0.012f, 0.016f, 0.025f, 0.78f));
	AddToPanel(CompassHost, CompassTrack, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(420.0f, 32.0f));

	CompassPointer = MakeImage(TEXT("CompassPointer"), CWUITheme::GoldTitle);
	AddToPanel(CompassHost, CompassPointer, FAnchors(0.5f, 0.0f, 0.5f, 0.0f), FVector2D(0.5f, 0.0f),
		FVector2D(0.0f, 28.0f), FVector2D(22.0f, 14.0f));

	CompassTickLabels.Reserve(8);
	CompassTickMarks.Reserve(8);
	for (int32 i = 0; i < 8; ++i)
	{
		UImage* Mark = MakeImage(*FString::Printf(TEXT("CompassTickMark_%d"), i), CWUITheme::TextPrimary);
		AddToPanel(CompassHost, Mark, FAnchors(0.5f, 0.0f, 0.5f, 0.0f), FVector2D(0.5f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(1.0f, 8.0f));
		Mark->SetVisibility(ESlateVisibility::Collapsed);
		CompassTickMarks.Add(Mark);

		UTextBlock* Label = MakeText(*FString::Printf(TEXT("CompassTickLabel_%d"), i), 11, CWUITheme::TextPrimary);
		AddToPanel(CompassHost, Label, FAnchors(0.5f, 0.0f, 0.5f, 0.0f), FVector2D(0.5f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D::ZeroVector, true);
		Label->SetVisibility(ESlateVisibility::Collapsed);
		CompassTickLabels.Add(Label);
	}

	CompassPoiLabels.Reserve(8);
	for (int32 i = 0; i < 8; ++i)
	{
		UTextBlock* Label = MakeText(*FString::Printf(TEXT("CompassPoiLabel_%d"), i), 10, CWUITheme::TextPrimary);
		AddToPanel(CompassHost, Label, FAnchors(0.5f, 0.0f, 0.5f, 0.0f), FVector2D(0.5f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D::ZeroVector, true);
		Label->SetVisibility(ESlateVisibility::Collapsed);
		CompassPoiLabels.Add(Label);
	}
}
void UCWHUDRootWidget::BuildCrosshair()
{
	CrosshairCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CrosshairCanvas"));
	AddToCanvas(CrosshairCanvas, FAnchors(0.5f, 0.5f, 0.5f, 0.5f), FVector2D(0.0f, 0.0f), FVector2D::ZeroVector, FVector2D::ZeroVector);

	CrosshairTexture = MakeImage(TEXT("CrosshairTexture"), CWUITheme::TextPrimary);
	AddToPanel(CrosshairCanvas, CrosshairTexture, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f),
		FVector2D(-12.0f, -12.0f), FVector2D(24.0f, 24.0f));

	CrosshairLines.Reserve(4);
	const FVector2D LinePos[4] = {
		FVector2D(-10.0f, -1.0f), FVector2D(4.0f, -1.0f),
		FVector2D(-1.0f, -10.0f), FVector2D(-1.0f, 4.0f)
	};
	const FVector2D LineSize[4] = {
		FVector2D(6.0f, 2.0f), FVector2D(6.0f, 2.0f),
		FVector2D(2.0f, 6.0f), FVector2D(2.0f, 6.0f)
	};
	for (int32 i = 0; i < 4; ++i)
	{
		UImage* Line = MakeImage(*FString::Printf(TEXT("CrosshairLine_%d"), i), CWUITheme::TextPrimary);
		AddToPanel(CrosshairCanvas, Line, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f), LinePos[i], LineSize[i]);
		CrosshairLines.Add(Line);
	}
}
void UCWHUDRootWidget::BuildStealthBadge()
{
	StealthBorder = MakeBorder(TEXT("StealthBorder"), FLinearColor(0.012f, 0.016f, 0.025f, 0.94f), FMargin(10.0f, 4.0f));
	AddToCanvas(StealthBorder, FAnchors(0.5f, 0.5f, 0.5f, 0.5f), FVector2D(0.5f, 1.0f), FVector2D(0.0f, -50.0f),
		FVector2D::ZeroVector, true);

	UHorizontalBox* Box = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("StealthRow"));
	StealthBorder->SetContent(Box);

	StealthIconBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("StealthIconBox"));
	StealthIconBox->SetWidthOverride(18.0f);
	StealthIconBox->SetHeightOverride(18.0f);
	StealthIcon = MakeImage(TEXT("StealthIcon"), CWUITheme::VitalAP);
	StealthIconBox->SetContent(StealthIcon);
	if (UHorizontalBoxSlot* HSlot = Box->AddChildToHorizontalBox(StealthIconBox))
	{
		HSlot->SetPadding(FMargin(0.0f, 0.0f, 6.0f, 0.0f));
		HSlot->SetVerticalAlignment(VAlign_Center);
	}

	StealthText = MakeText(TEXT("StealthText"), 12, CWUITheme::VitalAP);
	Box->AddChildToHorizontalBox(StealthText);
	StealthBorder->SetVisibility(ESlateVisibility::Collapsed);
}
void UCWHUDRootWidget::BuildPrompt()
{
	PromptBorder = MakeBorder(TEXT("PromptBorder"), FLinearColor(0.012f, 0.016f, 0.025f, 0.94f), FMargin(18.0f, 5.0f));
	AddToCanvas(PromptBorder, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.5f, 1.0f), FVector2D::ZeroVector,
		FVector2D::ZeroVector, true);

	UHorizontalBox* Box = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("PromptRow"));
	PromptBorder->SetContent(Box);

	PromptKeycapBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PromptKeycapBox"));
	PromptKeycapBox->SetWidthOverride(20.0f);
	PromptKeycapBox->SetHeightOverride(20.0f);
	PromptKeycap = MakeImage(TEXT("PromptKeycap"), FLinearColor(0.15f, 0.18f, 0.24f, 1.0f));
	PromptKeycapBox->SetContent(PromptKeycap);
	if (UHorizontalBoxSlot* HSlot = Box->AddChildToHorizontalBox(PromptKeycapBox))
	{
		HSlot->SetPadding(FMargin(0.0f, 0.0f, 6.0f, 0.0f));
		HSlot->SetVerticalAlignment(VAlign_Center);
	}
	PromptKeycapBox->SetVisibility(ESlateVisibility::Collapsed);

	PromptText = MakeText(TEXT("PromptText"), 14, CWUITheme::TextPrimary);
	Box->AddChildToHorizontalBox(PromptText);

	PromptAnchorGlyph = MakeText(TEXT("PromptAnchorGlyph"), 13, CWUITheme::GoldTitle, false);
	PromptAnchorGlyph->SetText(FText::FromString(TEXT("◆")));
	AddToCanvas(PromptAnchorGlyph, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector,
		FVector2D::ZeroVector, true);

	PromptSubBorder = MakeBorder(TEXT("PromptSubBorder"), FLinearColor(0.02f, 0.028f, 0.042f, 0.88f), FMargin(8.0f, 2.0f));
	PromptSubText = MakeText(TEXT("PromptSubText"), 11, CWUITheme::TextPrimary);
	PromptSubBorder->SetContent(PromptSubText);
	AddToCanvas(PromptSubBorder, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.5f, 0.0f), FVector2D::ZeroVector,
		FVector2D::ZeroVector, true);

	PromptBorder->SetVisibility(ESlateVisibility::Collapsed);
	PromptAnchorGlyph->SetVisibility(ESlateVisibility::Collapsed);
	PromptSubBorder->SetVisibility(ESlateVisibility::Collapsed);
}
void UCWHUDRootWidget::RefreshFromHUD(ACWHUD* HUD, bool bModalOpen,
	bool bQuestLogOpen, bool bQuestLogUMGActive,
	bool bDialogueOpen, bool bDialogueUMGActive,
	bool bLootingOpen, bool bLootingUMGActive,
	bool bPickpocketOpen, bool bPickpocketUMGActive,
	bool bPauseOpen, bool bPauseUMGActive,
	bool bInventoryOpen, bool bInventoryUMGActive,
	bool bDocumentOpen, bool bDocumentUMGActive,
	bool bCharacterSheetOpen, bool bCharacterSheetUMGActive)
{
	if (!HUD)
	{
		return;
	}

	EnsureProgrammaticWidgetTree();
	if (!bProgrammaticTreeBuilt)
	{
		return;
	}

	float ViewW = 1920.0f;
	float ViewH = 1080.0f;
	const FVector2D LocalSize = GetCachedGeometry().GetLocalSize();
	if (LocalSize.X > 1.0f && LocalSize.Y > 1.0f)
	{
		ViewW = static_cast<float>(LocalSize.X);
		ViewH = static_cast<float>(LocalSize.Y);
	}
	else if (GEngine && GEngine->GameViewport)
	{
		FVector2D ViewportSize;
		GEngine->GameViewport->GetViewportSize(ViewportSize);
		if (ViewportSize.X > 0.0f && ViewportSize.Y > 0.0f)
		{
			const float DPIScale = FMath::Max(0.01f, UWidgetLayoutLibrary::GetViewportScale(this));
			ViewW = static_cast<float>(ViewportSize.X) / DPIScale;
			ViewH = static_cast<float>(ViewportSize.Y) / DPIScale;
		}
	}
	const float S = CWUITheme::ComputeUIScale(ViewW, ViewH) * FMath::Clamp(UIScaleMultiplier, 0.5f, 2.0f);
	const bool bAdvanceLife = !bModalOpen;

	LastViewSize = FVector2D(ViewW, ViewH);
	LastUIScale = S;
	bLastHUDVisible = !bModalOpen;

	HUDLayer->SetVisibility(bModalOpen ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	NotificationLayer->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	const bool bShowQuestLogPanel = bQuestLogOpen && bQuestLogUMGActive;
	const bool bShowDialoguePanel = bDialogueOpen && bDialogueUMGActive;
	const bool bShowLootPanel = bLootingOpen && bLootingUMGActive;
	const bool bShowPickpocketPanel = bPickpocketOpen && bPickpocketUMGActive;
	const bool bShowPausePanel = bPauseOpen && bPauseUMGActive;
	const bool bShowInventoryPanel = bInventoryOpen && bInventoryUMGActive && !bDocumentOpen;
	const bool bShowDocumentPanel = bDocumentOpen && bDocumentUMGActive;
	const bool bShowCharacterSheetPanel = bCharacterSheetOpen && bCharacterSheetUMGActive;
	ModalLayer->SetVisibility((bShowQuestLogPanel || bShowDialoguePanel || bShowLootPanel ||
		bShowPickpocketPanel || bShowPausePanel || bShowInventoryPanel || bShowDocumentPanel ||
		bShowCharacterSheetPanel)
		? ESlateVisibility::SelfHitTestInvisible
		: ESlateVisibility::Collapsed);

	if (!bStaticBrushesApplied)
	{
		ApplyTextureOrTint(CompassTrack, TEXT("UI_Compass_Track"), FLinearColor(0.012f, 0.016f, 0.025f, 0.78f), true, 14.0f);
		ApplyTextureOrTint(CompassPointer, TEXT("UI_Compass_Pointer"), CWUITheme::GoldTitle);
		ApplyTextureOrTint(CrosshairTexture, TEXT("UI_Crosshair_Reticle"), CWUITheme::TextPrimary);
		ApplyTextureOrTint(PromptKeycap, TEXT("UI_Key_E"), FLinearColor(0.15f, 0.18f, 0.24f, 1.0f));
		if (SituationBorder)
		{
			SituationBorder->SetPadding(SideCardPadding);
			SituationBorder->SetBrush(MakeAssetBrush(TEXT("UI_Panel_SideCard"),
				FLinearColor(0.012f, 0.016f, 0.025f, 0.84f), true, CWUITheme::SpriteNormal, CardMaxCornerPxOverride));
		}
		ApplyTextureOrTint(SituationDivider, TEXT("UI_Divider_Gold"), CWUITheme::AntiqueBrass, true, 6.0f);
		if (LegendBorder)
		{
			LegendBorder->SetPadding(SideCardPadding);
			LegendBorder->SetBrush(MakeAssetBrush(TEXT("UI_Panel_SideCard"),
				FLinearColor(0.012f, 0.016f, 0.025f, 0.84f), true, CWUITheme::SpriteNormal, CardMaxCornerPxOverride));
		}
		if (ControlsBorder)
		{
			ControlsBorder->SetPadding(SideCardPadding);
			ControlsBorder->SetBrush(MakeAssetBrush(TEXT("UI_Panel_SideCard"),
				FLinearColor(0.012f, 0.016f, 0.025f, 0.94f), true, CWUITheme::SpriteNormal, CardMaxCornerPxOverride));
		}
		if (CombatBorder)
		{
			CombatBorder->SetBrush(MakeAssetBrush(TEXT("UI_Panel_SideCard"),
				FLinearColor(0.012f, 0.016f, 0.025f, 0.78f), true, CWUITheme::SpriteNormal, CardMaxCornerPxOverride));
		}
		if (PromptBorder)
		{
			PromptBorder->SetBrush(MakeAssetBrush(TEXT("UI_Prompt_FloatingBar"),
				FLinearColor(0.012f, 0.016f, 0.025f, 0.94f), true, CWUITheme::SpriteNormal, 14.0f));
		}
		if (StealthBorder)
		{
			StealthBorder->SetBrush(MakeAssetBrush(TEXT("UI_Prompt_FloatingBar"),
				FLinearColor(0.012f, 0.016f, 0.025f, 0.90f), true, CWUITheme::SpriteNormal, 14.0f));
		}
		if (CombatStateBorder)
		{
			CombatStateBorder->SetBrush(MakeAssetBrush(TEXT("UI_Prompt_FloatingBar"),
				FLinearColor(0.012f, 0.016f, 0.025f, 0.90f), true, CWUITheme::SpriteNormal, 12.0f));
		}
		for (FNotificationWidgets& Entry : NotificationWidgets)
		{
			if (Entry.Root)
			{
				Entry.Root->SetBrush(MakeAssetBrush(TEXT("UI_Toast_Notification"),
					FLinearColor(0.025f, 0.032f, 0.048f, 0.92f), true, CWUITheme::SpriteNormal, 16.0f));
			}
		}
		for (FStatRowWidgets& Row : CombatRows)
		{
			ApplyTextureOrTint(Row.BarBg, TEXT("UI_Bar_TrackFrame"), CWUITheme::FallbackPanelBg, true, 10.0f);
			ApplyTextureOrTint(Row.BarFill, TEXT("UI_Bar_FillSegment"), CWUITheme::TextPrimary, true, 6.0f);
		}
		ApplyTextureOrTint(EnemyHpBg, TEXT("UI_Bar_TrackFrame"), FLinearColor(0.02f, 0.03f, 0.06f, 0.88f), true, 10.0f);
		ApplyTextureOrTint(EnemyHpFill, TEXT("UI_Bar_FillSegment"), FLinearColor(0.9f, 0.25f, 0.2f, 0.9f), true, 6.0f);
		ApplyTextureOrTint(EnemyPoiseBg, TEXT("UI_Bar_TrackFrame"), FLinearColor(0.02f, 0.03f, 0.06f, 0.88f), true, 8.0f);
		ApplyTextureOrTint(EnemyPoiseFill, TEXT("UI_Bar_FillSegment"), FLinearColor(1.0f, 0.75f, 0.2f, 0.9f), true, 6.0f);
		ApplyTextureOrTint(QuestLogPanelBg, TEXT("UI_Panel_ModalGold"), CWUITheme::FallbackPanelBg, true, ModalMaxCornerPxOverride);
		ApplyTextureOrTint(QuestLogHeaderBg, TEXT("UI_Toast_Notification"), CWUITheme::FallbackCardBg, true, CardMaxCornerPxOverride);
		ApplyTextureOrTint(QuestLogSubBg, TEXT("UI_Panel_SubContainer"), CWUITheme::FallbackSubBg, true, CardMaxCornerPxOverride);
		ApplyTextureOrTint(DialoguePanelBg, TEXT("UI_Panel_ModalGold"), CWUITheme::FallbackPanelBg, true, ModalMaxCornerPxOverride);
		ApplyTextureOrTint(DialogueHeaderBg, TEXT("UI_Toast_Notification"), CWUITheme::FallbackCardBg, true, CardMaxCornerPxOverride);
		ApplyTextureOrTint(DialogueSpeechBg, TEXT("UI_Panel_SubContainer"), CWUITheme::FallbackSubBg, true, CardMaxCornerPxOverride);
		ApplyTextureOrTint(LootPanelBg, TEXT("UI_Panel_ModalGold"), CWUITheme::FallbackPanelBg, true, ModalMaxCornerPxOverride);
		ApplyTextureOrTint(LootHeaderBg, TEXT("UI_Toast_Notification"), CWUITheme::FallbackCardBg, true, CardMaxCornerPxOverride);
		ApplyTextureOrTint(LootSubBg, TEXT("UI_Panel_SubContainer"), CWUITheme::FallbackSubBg, true, CardMaxCornerPxOverride);
		ApplyTextureOrTint(PickpocketPanelBg, TEXT("UI_Panel_ModalGold"), CWUITheme::FallbackPanelBg, true, ModalMaxCornerPxOverride);
		ApplyTextureOrTint(PickpocketHeaderBg, TEXT("UI_Toast_Notification"), CWUITheme::FallbackCardBg, true, CardMaxCornerPxOverride);
		ApplyTextureOrTint(PickpocketListBg, TEXT("UI_Panel_SubContainer"), CWUITheme::FallbackSubBg, true, CardMaxCornerPxOverride);
		ApplyTextureOrTint(PausePanelBg, TEXT("UI_Panel_ModalGold"), CWUITheme::FallbackPanelBg, true, ModalMaxCornerPxOverride);
		ApplyTextureOrTint(PauseHeaderBg, TEXT("UI_Toast_Notification"), CWUITheme::FallbackCardBg, true, CardMaxCornerPxOverride);
		ApplyTextureOrTint(PauseCrest, TEXT("UI_Logo_BlackRiver_Crest"), CWUITheme::GoldTitle);
		ApplyTextureOrTint(SavePanelBg, TEXT("UI_Panel_ModalGold"), CWUITheme::FallbackPanelBg, true, ModalMaxCornerPxOverride);
		ApplyTextureOrTint(SaveHeaderBg, TEXT("UI_Toast_Notification"), CWUITheme::FallbackCardBg, true, CardMaxCornerPxOverride);
		ApplyTextureOrTint(LoadPanelBg, TEXT("UI_Panel_ModalBlue"), CWUITheme::FallbackPanelBg, true, ModalMaxCornerPxOverride);
		ApplyTextureOrTint(LoadHeaderBg, TEXT("UI_Toast_Notification"), CWUITheme::FallbackCardBg, true, CardMaxCornerPxOverride);
		ApplyTextureOrTint(InventoryPanelBg, TEXT("UI_Panel_ModalGold"), CWUITheme::FallbackPanelBg, true, ModalMaxCornerPxOverride);
		ApplyTextureOrTint(InventoryHeaderBg, TEXT("UI_Toast_Notification"), CWUITheme::FallbackCardBg, true, CardMaxCornerPxOverride);
		ApplyTextureOrTint(InventoryGridBg, TEXT("UI_Panel_SubContainer"), CWUITheme::FallbackSubBg, true, CardMaxCornerPxOverride);
		ApplyTextureOrTint(InventoryInspectorBg, TEXT("UI_Panel_SubContainer"), CWUITheme::FallbackSubBg, true, CardMaxCornerPxOverride);
		ApplyTextureOrTint(InventoryActiveTabBg, TEXT("UI_Tab_NavActive"), FLinearColor(0.56f, 0.42f, 0.14f, 0.96f), true, BtnMaxCornerPxOverride);
		ApplyTextureOrTint(DocumentFrame, TEXT("UI_Panel_DocFrame"), FLinearColor(0.10f, 0.08f, 0.06f, 0.98f), true, ModalMaxCornerPxOverride);
		ApplyTextureOrTint(CharacterSheetPanelBg, TEXT("UI_Panel_ModalGold"), CWUITheme::FallbackPanelBg, true, ModalMaxCornerPxOverride);
		ApplyTextureOrTint(CharacterSheetHeaderBg, TEXT("UI_Toast_Notification"), CWUITheme::FallbackCardBg, true, CardMaxCornerPxOverride);
		ApplyTextureOrTint(CharacterSheetActiveTabBg, TEXT("UI_Tab_NavActive"), FLinearColor(0.56f, 0.42f, 0.14f, 0.96f), true, BtnMaxCornerPxOverride);
		ApplyTextureOrTint(CharacterSheetLeftPanelBg, TEXT("UI_Panel_SubContainer"), CWUITheme::FallbackSubBg, true, CardMaxCornerPxOverride);
		ApplyTextureOrTint(CharacterSheetMiddlePanelBg, TEXT("UI_Panel_SubContainer"), CWUITheme::FallbackSubBg, true, CardMaxCornerPxOverride);
		ApplyTextureOrTint(CharacterSheetRightPanelBg, TEXT("UI_Panel_SubContainer"), CWUITheme::FallbackSubBg, true, CardMaxCornerPxOverride);
		for (TObjectPtr<UImage>& Track : CharacterSheetVitalTracks)
		{
			ApplyTextureOrTint(Track, TEXT("UI_Bar_TrackFrame"), CWUITheme::FallbackPanelBg, true, 10.0f);
		}
		for (TObjectPtr<UImage>& Fill : CharacterSheetVitalFills)
		{
			ApplyTextureOrTint(Fill, TEXT("UI_Bar_FillSegment"), CWUITheme::TextPrimary, true, 6.0f);
		}
		for (FCharacterSkillRowWidgets& SkillRow : CharacterSkillRows)
		{
			ApplyTextureOrTint(SkillRow.BarTrack, TEXT("UI_Bar_TrackFrame"), CWUITheme::FallbackPanelBg, true, 8.0f);
			ApplyTextureOrTint(SkillRow.BarFill, TEXT("UI_Bar_FillSegment"), CWUITheme::SkillFill, true, 5.0f);
		}
		for (FQuestLogRowWidgets& Row : QuestLogRows)
		{
			ApplyTextureOrTint(Row.CardBg, TEXT("UI_Row_ListCard"), CWUITheme::FallbackCardBg);
		}

		const TCHAR* IconKeys[4] = { TEXT("HP"), TEXT("AP"), TEXT("Stamina"), TEXT("Poise") };
		for (int32 i = 0; i < CombatRows.Num() && i < 4; ++i)
		{
			ApplyTextureOrTint(CombatRows[i].Icon, CWUIKitMap::VitalIcon(IconKeys[i]), CWUITheme::TextPrimary);
		}
		bStaticBrushesApplied = true;
		OnHUDThemeApplied();
	}

	// ---- 与视口/缩放绑定的固定几何 ----
	SetSlotPosSize(CompassHost, FVector2D(0.0f, 22.0f * S), FVector2D(420.0f * S, 90.0f * S));
	SetSlotPosSize(CompassTrack, FVector2D::ZeroVector, FVector2D(420.0f * S, 32.0f * S));
	SetSlotPosSize(CompassPointer, FVector2D(0.0f, 28.0f * S), FVector2D(22.0f * S, 14.0f * S));

	SetSlotPosSize(CombatBorder, FVector2D(16.0f * S, -16.0f * S), FVector2D(406.0f * S, 116.0f * S));
	SetSlotPos(CombatStateBorder, FVector2D(16.0f * S, -138.0f * S));
	SetSlotPosSize(ControlsBorder, FVector2D(24.0f * S, -24.0f * S), FVector2D(435.0f * S, 228.0f * S));
	SetSlotPosSize(EnemyCanvas, FVector2D(0.0f, 102.0f * S), FVector2D(280.0f * S, 40.0f * S));
	SetSlotPos(NotificationLayer->GetChildAt(0), FVector2D(0.0f, 70.0f * S));

	SituationSizeBox->SetWidthOverride(340.0f * S);
	SetSlotPos(SituationBorder, FVector2D(-24.0f * S, 24.0f * S));
	SetSlotPos(ControlsBorder, FVector2D(24.0f * S, -24.0f * S));

	SetFontSize(SituationTitle, 17.0f * S);
	SetFontSize(SituationFooter, 11.0f * S);
	for (TObjectPtr<UTextBlock>& Line : SituationLines)
	{
		SetFontSize(Line, 13.0f * S);
	}
	SetFontSize(PromptText, 14.0f * S);
	SetFontSize(PromptSubText, 11.0f * S);
	SetFontSize(StealthText, 12.0f * S);
	SetFontSize(CombatStateText, 11.0f * S);
	SetFontSize(EnemyText, 11.0f * S);
	SetFontSize(LockOnText, 11.0f * S);
	for (int32 i = 0; i < ControlLines.Num(); ++i)
	{
		SetFontSize(ControlLines[i], (i == 0 ? 13.0f : 11.0f) * S);
	}

	if (StatusController)
	{
		StatusController->Refresh(HUD, ViewW, ViewH, S, bAdvanceLife);
		const FCWHUDStatusViewModel& Status = StatusController->GetViewModel();
		RefreshCompass(Status, ViewW * 0.5f, 22.0f * S, S);
		RefreshCrosshair(Status, S);
		RefreshStealthBadge(Status, S);
		RefreshPrompt(Status, ViewW, ViewH, S);
		RefreshSituation(Status, ViewW, S);
		RefreshCombat(Status, S);
		RefreshEnemyBar(Status, ViewW, S);
		RefreshLockOn(Status, S);
		RefreshFloatingDamage(Status, S, bAdvanceLife);
		RefreshOverheadBarks(Status, ViewW, ViewH, S);
		RefreshNotifications(Status, ViewW, S);
		RefreshControlsHelp(Status);
	}
	if (QuestLogController)
	{
		QuestLogController->Refresh(HUD, bQuestLogOpen && bQuestLogUMGActive);
		RefreshQuestLog(QuestLogController->GetViewModel(), ViewW, ViewH, S);
	}
	if (CustomDialogueWidget)
	{
		if (!CustomDialogueController)
		{
			CustomDialogueController = NewObject<UCWDialogueController>(this);
			CustomDialogueController->Initialize(CustomDialogueWidget);
		}
		CustomDialogueController->Refresh(HUD, bShowDialoguePanel, S);
		RefreshDialogue(
			CustomDialogueController->GetViewModel(), ViewW, ViewH, S);
	}
	else if (RootDialogueController)
	{
		RootDialogueController->Refresh(HUD, bShowDialoguePanel, S);
		RefreshDialogue(
			RootDialogueController->GetViewModel(), ViewW, ViewH, S);
	}
	if (LootingController)
	{
		LootingController->Refresh(HUD,
			bLootingOpen && bLootingUMGActive,
			bPickpocketOpen && bPickpocketUMGActive);
		RefreshLooting(LootingController->GetLootingViewModel(), ViewW, ViewH, S);
		RefreshPickpocketing(LootingController->GetPickpocketViewModel(), ViewW, ViewH, S);
	}
	if (PauseMenuController)
	{
		PauseMenuController->Refresh(HUD, bPauseOpen && bPauseUMGActive);
		RefreshPauseMenu(PauseMenuController->GetViewModel(), ViewW, ViewH, S);
	}
	if (CustomInventoryScreenWidget && InventoryController && bShowInventoryPanel)
	{
		InventoryController->Refresh(HUD);
	}
	if (RootInventoryController)
	{
		RootInventoryController->Refresh(HUD);
		RefreshInventory(RootInventoryController->GetViewModel(),
			bShowInventoryPanel, ViewW, ViewH, S);
	}
	if (DocumentController)
	{
		DocumentController->Refresh(HUD, bDocumentOpen && bDocumentUMGActive);
		RefreshDocument(DocumentController->GetViewModel(), ViewW, ViewH, S);
	}
	if (CharacterSheetController)
	{
		CharacterSheetController->Refresh(HUD);
		RefreshCharacterSheet(CharacterSheetController->GetViewModel(),
			bShowCharacterSheetPanel, ViewW, ViewH, S);
	}
}
void UCWHUDRootWidget::RefreshCompass(
	const FCWHUDStatusViewModel& ViewModel, float CenterX, float TopY, float S)
{
	(void)CenterX;
	(void)TopY;
	const FCWCompassSurfaceViewModel& Compass = ViewModel.Compass;
	const float BarWidth = 420.0f * S;
	const float BarHeight = 32.0f * S;
	const float HalfFOV = FMath::Max(1.0f, Compass.HalfFOV);
	const float HalfWidth = BarWidth * 0.5f;
	const float TrackInnerHalf = FMath::Max(1.0f, HalfWidth - 26.0f * S);
	LastVisibleTickCount = 0;

	for (int32 Index = 0; Index < Compass.Headings.Num() && Index < CompassTickLabels.Num(); ++Index)
	{
		const FCWCompassHeadingViewModel& Heading = Compass.Headings[Index];
		const float DeltaYaw = FRotator::NormalizeAxis(Heading.Angle - Compass.CameraYaw);
		const bool bVisible = FMath::Abs(DeltaYaw) <= HalfFOV;
		if (!bVisible)
		{
			CompassTickLabels[Index]->SetVisibility(ESlateVisibility::Collapsed);
			CompassTickMarks[Index]->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}

		const float X = (DeltaYaw / HalfFOV) * TrackInnerHalf;
		const float TickH = (Heading.bMajor ? 8.0f : 4.0f) * S;
		const FLinearColor TickColor = Heading.bIsNorth ? CWUITheme::VitalDanger : CWUITheme::TextPrimary;
		CompassTickMarks[Index]->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		SetImageTint(CompassTickMarks[Index], TickColor);
		SetSlotPosSize(CompassTickMarks[Index], FVector2D(X, 3.0f * S), FVector2D(1.5f * S, TickH));
		CompassTickLabels[Index]->SetText(Heading.Label);
		SetTextColor(CompassTickLabels[Index], TickColor);
		SetFontSize(CompassTickLabels[Index], 11.0f * S);
		CompassTickLabels[Index]->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		SetSlotPos(CompassTickLabels[Index], FVector2D(X, TickH + 4.0f * S));
		++LastVisibleTickCount;
	}

	float LastRow0Right = -9999.0f;
	float LastRow1Right = -9999.0f;
	int32 UsedLabels = 0;
	for (const FCWCompassMarkerViewModel& Marker : Compass.Markers)
	{
		if (UsedLabels >= CompassPoiLabels.Num())
		{
			break;
		}
		const float ScreenX = (Marker.RelativeYaw / HalfFOV) * TrackInnerHalf;
		const FString LabelText = Marker.Label.ToString();
		const float FontSize = 10.0f * S;
		const float LabelWidth = EstimateTextWidth(LabelText, FontSize);
		const float LabelLeft = ScreenX - LabelWidth * 0.5f;
		int32 TargetRow = 0;
		if (LabelLeft < LastRow0Right + 10.0f * S)
		{
			if (LabelLeft < LastRow1Right + 10.0f * S)
			{
				continue;
			}
			TargetRow = 1;
		}
		const float LabelY = BarHeight + (TargetRow == 0 ? 13.0f : 31.0f) * S;
		UTextBlock* Label = CompassPoiLabels[UsedLabels];
		Label->SetText(Marker.Label);
		SetTextColor(Label, Marker.Color);
		SetFontSize(Label, FontSize);
		Label->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		SetSlotPos(Label, FVector2D(ScreenX, LabelY));
		if (TargetRow == 0)
		{
			LastRow0Right = LabelLeft + LabelWidth;
		}
		else
		{
			LastRow1Right = LabelLeft + LabelWidth;
		}
		++UsedLabels;
	}
	for (int32 Index = UsedLabels; Index < CompassPoiLabels.Num(); ++Index)
	{
		CompassPoiLabels[Index]->SetVisibility(ESlateVisibility::Collapsed);
	}
}
void UCWHUDRootWidget::RefreshCrosshair(
	const FCWHUDStatusViewModel& ViewModel, float S)
{
	const bool bVisible = ViewModel.Crosshair.bVisible;
	const bool bUseTexture = bVisible && ViewModel.Crosshair.bUseTexture;
	CrosshairTexture->SetVisibility(bUseTexture
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	for (TObjectPtr<UImage>& Line : CrosshairLines)
	{
		Line->SetVisibility(bVisible && !bUseTexture
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (bUseTexture)
	{
		SetSlotPosSize(CrosshairTexture, FVector2D(-12.0f * S, -12.0f * S), FVector2D(24.0f * S, 24.0f * S));
		return;
	}

	const FVector2D LinePos[4] = {
		FVector2D(-10.0f, -1.0f), FVector2D(4.0f, -1.0f),
		FVector2D(-1.0f, -10.0f), FVector2D(-1.0f, 4.0f)
	};
	const FVector2D LineSize[4] = {
		FVector2D(6.0f, 2.0f), FVector2D(6.0f, 2.0f),
		FVector2D(2.0f, 6.0f), FVector2D(2.0f, 6.0f)
	};
	for (int32 i = 0; i < CrosshairLines.Num() && i < 4; ++i)
	{
		SetSlotPosSize(CrosshairLines[i], LinePos[i] * S, LineSize[i] * S);
	}
}
void UCWHUDRootWidget::RefreshStealthBadge(
	const FCWHUDStatusViewModel& ViewModel, float S)
{
	const FCWStealthSurfaceViewModel& Stealth = ViewModel.Stealth;
	if (!Stealth.bVisible)
	{
		StealthBorder->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	ApplyTextureOrTint(StealthIcon, Stealth.IconAssetId, Stealth.Color);
	StealthIconBox->SetVisibility(Stealth.bShowIcon
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	StealthText->SetText(Stealth.bShowIcon ? Stealth.LabelText : Stealth.FallbackText);
	SetTextColor(StealthText, Stealth.Color);
	StealthBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	SetSlotPos(StealthBorder, FVector2D(0.0f, -50.0f * S));
}
void UCWHUDRootWidget::RefreshPrompt(
	const FCWHUDStatusViewModel& ViewModel, float ViewW, float ViewH, float S)
{
	const FCWPromptSurfaceViewModel& Prompt = ViewModel.Prompt;
	if (!Prompt.bVisible)
	{
		PromptBorder->SetVisibility(ESlateVisibility::Collapsed);
		PromptAnchorGlyph->SetVisibility(ESlateVisibility::Collapsed);
		PromptSubBorder->SetVisibility(ESlateVisibility::Collapsed);
		LastPromptText.Reset();
		return;
	}

	const float X = Prompt.ScreenPosition.X;
	const float Y = Prompt.ScreenPosition.Y;
	const float DiaSize = Prompt.AnchorSize;
	const bool bKeycap = Prompt.bKeycap;
	PromptKeycapBox->SetVisibility(bKeycap
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	PromptText->SetText(Prompt.Text);
	SetTextColor(PromptText, Prompt.TextColor);
	PromptBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	SetSlotPos(PromptBorder, FVector2D(X, Y - DiaSize * S - 8.0f * S));

	PromptAnchorGlyph->SetVisibility(Prompt.bProjected
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SetTextColor(PromptAnchorGlyph, Prompt.BorderColor);
	SetSlotPos(PromptAnchorGlyph, FVector2D(X, Y));

	PromptSubBorder->SetVisibility(Prompt.bShowSub
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (Prompt.bShowSub)
	{
		PromptSubText->SetText(Prompt.SubText);
		SetTextColor(PromptSubText, Prompt.SubTextColor);
		SetSlotPos(PromptSubBorder, FVector2D(
			FMath::Clamp(X, 140.0f * S, ViewW - 140.0f * S), Y + 12.0f * S));
	}
	LastPromptText = Prompt.Text.ToString();
}
