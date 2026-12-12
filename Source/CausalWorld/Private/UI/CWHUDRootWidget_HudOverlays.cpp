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
	else if (HUD->Canvas)
	{
		ViewW = FMath::Max(1.0f, HUD->Canvas->ClipX);
		ViewH = FMath::Max(1.0f, HUD->Canvas->ClipY);
	}

	const float S = CWUITheme::ComputeUIScale(ViewW, ViewH) * FMath::Clamp(UIScaleMultiplier, 0.5f, 2.0f);
	const float DeltaSeconds = (HUD->GetWorld() && HUD->GetWorld()->GetDeltaSeconds() > 0.0f)
		? HUD->GetWorld()->GetDeltaSeconds()
		: 0.016f;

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

	RefreshCompass(HUD, ViewW * 0.5f, 22.0f * S,
		(HUD->GetOwningPlayerController() && HUD->GetOwningPlayerController()->PlayerCameraManager)
			? HUD->GetOwningPlayerController()->PlayerCameraManager->GetCameraRotation().Yaw
			: 0.0f,
		(HUD->GetOwningPlayerController() && HUD->GetOwningPlayerController()->GetPawn())
			? HUD->GetOwningPlayerController()->GetPawn()->GetActorLocation()
			: FVector::ZeroVector,
		S);
	RefreshCrosshair(HUD, ViewW * 0.5f, ViewH * 0.5f, S);
	RefreshStealthBadge(HUD, ViewW * 0.5f, ViewH * 0.5f, S);
	RefreshPrompt(HUD, ViewW * 0.5f, ViewH * 0.5f, ViewW, ViewH, S);
	RefreshSituation(HUD, ViewW, S);
	RefreshCombat(HUD, ViewW, ViewH, S, DeltaSeconds);
	RefreshEnemyBar(HUD, ViewW, S);
	RefreshLockOn(HUD, S);
	RefreshFloatingDamage(HUD, S, DeltaSeconds, !bModalOpen);
	RefreshNotifications(HUD, ViewW, S, DeltaSeconds);
	RefreshControlsHelp(HUD, ViewH, S);
	RefreshQuestLog(HUD, ViewW, ViewH, bQuestLogOpen, bQuestLogUMGActive, S);
	RefreshDialogue(HUD, ViewW, ViewH, bDialogueOpen, bDialogueUMGActive, S);
	RefreshLooting(HUD, ViewW, ViewH, bLootingOpen, bLootingUMGActive, S);
	RefreshPickpocketing(HUD, ViewW, ViewH, bPickpocketOpen, bPickpocketUMGActive, S);
	RefreshPauseMenu(HUD, ViewW, ViewH, bPauseOpen, bPauseUMGActive, S);
	RefreshInventory(HUD, ViewW, ViewH, bInventoryOpen, bInventoryUMGActive, bDocumentOpen, S);
	RefreshDocument(HUD, ViewW, ViewH, bDocumentOpen, bDocumentUMGActive, S);
	RefreshCharacterSheet(HUD, ViewW, ViewH, bCharacterSheetOpen, bCharacterSheetUMGActive, S);
}
void UCWHUDRootWidget::RefreshCompass(ACWHUD* HUD, float CenterX, float TopY, float CameraYaw,
	const FVector& PawnLoc, float S)
{
	(void)CenterX;
	(void)TopY;
	struct FHeadingDef
	{
		FString Label;
		float Angle = 0.0f;
		bool bMajor = false;
		bool bIsNorth = false;
	};

	static const TCHAR* HeadingKeys[] = {
		TEXT("HUD.Compass.Dir.N"),  TEXT("HUD.Compass.Dir.NE"), TEXT("HUD.Compass.Dir.E"),  TEXT("HUD.Compass.Dir.SE"),
		TEXT("HUD.Compass.Dir.S"),  TEXT("HUD.Compass.Dir.SW"), TEXT("HUD.Compass.Dir.W"),  TEXT("HUD.Compass.Dir.NW")
	};
	static const TCHAR* HeadingFallbacks[] = {
		TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW")
	};
	static const float HeadingAngles[] = { 0.0f, 45.0f, 90.0f, 135.0f, 180.0f, -135.0f, -90.0f, -45.0f };
	static const bool HeadingMajor[] = { true, false, true, false, true, false, true, false };

	const UCWContentRegistrySubsystem* Registry = UCWContentRegistrySubsystem::Get(HUD);
	static TWeakObjectPtr<const UCWContentRegistrySubsystem> CachedRegistry;
	static FName CachedPackID = NAME_None;
	static TArray<FHeadingDef> CachedHeadings;

	const FName CurrentPackID = Registry ? Registry->GetActivePackID() : NAME_None;
	if (CachedHeadings.Num() != 8 || CachedRegistry.Get() != Registry || CachedPackID != CurrentPackID)
	{
		CachedHeadings.Reset(8);
		for (int32 i = 0; i < 8; ++i)
		{
			FHeadingDef Def;
			Def.Label = UCWContentRegistrySubsystem::ResolveMetadataString(HUD, FName(HeadingKeys[i]), HeadingFallbacks[i]);
			Def.Angle = HeadingAngles[i];
			Def.bMajor = HeadingMajor[i];
			Def.bIsNorth = (i == 0);
			CachedHeadings.Add(Def);
		}
		CachedRegistry = Registry;
		CachedPackID = CurrentPackID;
	}

	const float BarWidth = 420.0f * S;
	const float BarHeight = 32.0f * S;
	const float HalfFOV = FMath::Max(1.0f, HUD->CompassHalfFOV);
	const float HalfWidth = BarWidth * 0.5f;
	const float TrackInnerHalf = FMath::Max(1.0f, HalfWidth - 26.0f * S);
	LastVisibleTickCount = 0;

	for (int32 i = 0; i < CachedHeadings.Num() && i < CompassTickLabels.Num(); ++i)
	{
		const FHeadingDef& Heading = CachedHeadings[i];
		const float DeltaYaw = FRotator::NormalizeAxis(Heading.Angle - CameraYaw);
		const bool bVisible = FMath::Abs(DeltaYaw) <= HalfFOV;
		if (!bVisible)
		{
			CompassTickLabels[i]->SetVisibility(ESlateVisibility::Collapsed);
			CompassTickMarks[i]->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}

		const float X = (DeltaYaw / HalfFOV) * TrackInnerHalf;
		const float TickH = (Heading.bMajor ? 8.0f : 4.0f) * S;
		const FLinearColor TickColor = Heading.bIsNorth ? CWUITheme::VitalDanger : CWUITheme::TextPrimary;

		CompassTickMarks[i]->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		SetImageTint(CompassTickMarks[i], TickColor);
		SetSlotPosSize(CompassTickMarks[i], FVector2D(X, 3.0f * S), FVector2D(1.5f * S, TickH));

		CompassTickLabels[i]->SetText(FText::FromString(Heading.Label));
		SetTextColor(CompassTickLabels[i], TickColor);
		SetFontSize(CompassTickLabels[i], 11.0f * S);
		CompassTickLabels[i]->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		SetSlotPos(CompassTickLabels[i], FVector2D(X, TickH + 4.0f * S));
		++LastVisibleTickCount;
	}

	struct FPOIProjection
	{
		FName Name;
		FString Label;
		FLinearColor Color = CWUITheme::TextPrimary;
		float ScreenX = 0.0f;
	};

	TArray<FPOIProjection> VisiblePOIs;
	for (const FCWCompassPOI& POI : HUD->TrackedPOIs)
	{
		const FVector ToPOI = POI.WorldLocation - PawnLoc;
		const float POIYaw = FRotationMatrix::MakeFromX(ToPOI).Rotator().Yaw;
		const float DistMeters = ToPOI.Size() * 0.01f;

		const float DeltaYaw = FRotator::NormalizeAxis(POIYaw - CameraYaw);
		if (FMath::Abs(DeltaYaw) <= HalfFOV)
		{
			FPOIProjection Proj;
			Proj.Name = POI.Name;
			Proj.Label = FString::Printf(TEXT("▼ %s (%.0fm)"), *POI.Name.ToString(), DistMeters);
			Proj.Color = POI.MarkerColor;
			Proj.ScreenX = (DeltaYaw / HalfFOV) * TrackInnerHalf;
			VisiblePOIs.Add(Proj);
		}
	}

	VisiblePOIs.Sort([](const FPOIProjection& A, const FPOIProjection& B)
	{
		return A.ScreenX < B.ScreenX;
	});

	float LastRow0Right = -9999.0f;
	float LastRow1Right = -9999.0f;
	int32 UsedLabels = 0;
	for (const FPOIProjection& Item : VisiblePOIs)
	{
		if (UsedLabels >= CompassPoiLabels.Num())
		{
			break;
		}

		const float FontSize = 10.0f * S;
		const float LabelWidth = EstimateTextWidth(Item.Label, FontSize);
		const float LabelLeft = Item.ScreenX - LabelWidth * 0.5f;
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
		Label->SetText(FText::FromString(Item.Label));
		SetTextColor(Label, Item.Color);
		SetFontSize(Label, FontSize);
		Label->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		SetSlotPos(Label, FVector2D(Item.ScreenX, LabelY));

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
	for (int32 i = UsedLabels; i < CompassPoiLabels.Num(); ++i)
	{
		CompassPoiLabels[i]->SetVisibility(ESlateVisibility::Collapsed);
	}
}
void UCWHUDRootWidget::RefreshCrosshair(ACWHUD* HUD, float CenterX, float CenterY, float S)
{
	(void)CenterX;
	(void)CenterY;
	const bool bHasTexture = HUD->HasUIKitTexture(TEXT("UI_Crosshair_Reticle"));
	CrosshairTexture->SetVisibility(bHasTexture ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	for (TObjectPtr<UImage>& Line : CrosshairLines)
	{
		Line->SetVisibility(bHasTexture ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
	if (bHasTexture)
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
void UCWHUDRootWidget::RefreshStealthBadge(ACWHUD* HUD, float CenterX, float CenterY, float S)
{
	(void)CenterX;
	(void)CenterY;
	APlayerController* PC = HUD->GetOwningPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	if (!PlayerChar || !PlayerChar->IsInStealthMode())
	{
		StealthBorder->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	FName IconId = TEXT("UI_Stealth_Hidden");
	FString Label = TEXT("完全隐蔽 (HIDDEN)");
	FString Prefix = TEXT("[ · ] ");
	FLinearColor Color = CWUITheme::VitalAP;
	switch (PlayerChar->GetStealthState())
	{
	case ECWStealthState::Caution:
		IconId = TEXT("UI_Stealth_Caution");
		Label = TEXT("警觉察知 (CAUTION)");
		Prefix = TEXT("[ (·) ] ");
		Color = CWUITheme::GoldTitle;
		break;
	case ECWStealthState::Detected:
		IconId = TEXT("UI_Stealth_Detected");
		Label = TEXT("暴露曝光 (DETECTED)");
		Prefix = TEXT("[ <·> ] ");
		Color = CWUITheme::VitalDanger;
		break;
	default:
		break;
	}

	ApplyTextureOrTint(StealthIcon, IconId, Color);
	const bool bHasIcon = HUD->HasUIKitTexture(IconId);
	StealthIconBox->SetVisibility(bHasIcon ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	StealthText->SetText(FText::FromString(bHasIcon ? Label : Prefix + Label));
	SetTextColor(StealthText, Color);
	StealthBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	SetSlotPos(StealthBorder, FVector2D(0.0f, -50.0f * S));
}
void UCWHUDRootWidget::RefreshPrompt(ACWHUD* HUD, float CenterX, float CenterY, float ViewW, float ViewH, float S)
{
	APlayerController* PC = HUD->GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	UCWInteractionComponent* InteractComp = Pawn ? Pawn->FindComponentByClass<UCWInteractionComponent>() : nullptr;
	if (!InteractComp)
	{
		PromptBorder->SetVisibility(ESlateVisibility::Collapsed);
		PromptAnchorGlyph->SetVisibility(ESlateVisibility::Collapsed);
		PromptSubBorder->SetVisibility(ESlateVisibility::Collapsed);
		LastPromptText.Reset();
		return;
	}

	bool bShow = false;
	bool bShowSub = false;
	bool bProjected = false;
	FVector Anchor = FVector::ZeroVector;
	float DiaSize = 7.0f;
	FString Prompt;
	FLinearColor TextCol = CWUITheme::TextPrimary;
	FLinearColor BorderCol = CWUITheme::GoldTitle;
	FString SubText;
	FLinearColor SubCol = CWUITheme::VitalAP;

	if (InteractComp->FocusedNPC)
	{
		ACWNPCCharacter* NPC = InteractComp->FocusedNPC;
		const bool bDead = NPC->IsDead();
		int32 CorpseItemCount = 0;
		if (bDead)
		{
			if (UWorld* World = HUD->GetWorld())
			{
				if (ACWGameModeBase* GameMode = World->GetAuthGameMode<ACWGameModeBase>())
				{
					if (GameMode->WorldState)
					{
						const FName CorpseID = FName(*FString::Printf(TEXT("Corpse_%s"), *NPC->NPCID.ToString()));
						if (const FCWItemStackContainer* Container = GameMode->WorldState->FindContainer(CorpseID))
						{
							for (const FCWItemStack& Stack : Container->Stacks)
							{
								if (Stack.Count > 0)
								{
									++CorpseItemCount;
								}
							}
						}
					}
				}
			}
		}

		if (bDead)
		{
			if (CorpseItemCount > 0)
			{
				Prompt = FString::Printf(TEXT("[E] 搜刮 【%s】 (%d件)"), *NPC->DisplayName.ToString(), CorpseItemCount);
				TextCol = FLinearColor(1.0f, 0.88f, 0.35f, 1.0f);
				BorderCol = FLinearColor(1.0f, 0.82f, 0.2f, 0.88f);
			}
			else
			{
				Prompt = FString::Printf(TEXT("【%s】 [已搜刮一空]"), *NPC->DisplayName.ToString());
				TextCol = FLinearColor(0.65f, 0.65f, 0.65f, 0.9f);
				BorderCol = FLinearColor(0.4f, 0.4f, 0.4f, 0.6f);
			}
		}
		else
		{
			ACWCharacter* PlayerChar = Cast<ACWCharacter>(Pawn);
			const bool bStealthBehind = PlayerChar && PlayerChar->IsInStealthMode() && InteractComp->IsBehindActor(NPC);
			if (bStealthBehind)
			{
				Prompt = FString::Printf(TEXT("[E] 潜行搜扒 / 栽赃 【%s】"), *NPC->DisplayName.ToString());
				TextCol = FLinearColor(1.0f, 0.75f, 0.2f, 1.0f);
				BorderCol = FLinearColor(1.0f, 0.65f, 0.1f, 0.92f);

				bool bWitnessed = false;
				if (UWorld* World = HUD->GetWorld())
				{
					if (UCWSpatialRegistrySubsystem* Spatial = UCWSpatialRegistrySubsystem::Get(World))
					{
						TArray<ACWNPCCharacter*> Watchers;
						Spatial->QueryNPCsInRadius(Pawn ? Pawn->GetActorLocation() : NPC->GetActorLocation(),
							1200.0f, Watchers, true);
						for (ACWNPCCharacter* Other : Watchers)
						{
							if (Other && Other != NPC && Other->CanSeeActor(Pawn))
							{
								bWitnessed = true;
								break;
							}
						}
					}
				}
				bShowSub = true;
				SubText = bWitnessed ? TEXT("⚠ 旁人视线范围内 · 动手将被目击") : TEXT("✓ 视线盲区 · 可悄然窃取或塞物");
				SubCol = bWitnessed ? FLinearColor(1.0f, 0.38f, 0.28f, 1.0f) : FLinearColor(0.38f, 0.95f, 0.56f, 1.0f);
			}
			else
			{
				Prompt = FString::Printf(TEXT("[E] 对话 【%s】"), *NPC->DisplayName.ToString());
				TextCol = FLinearColor(0.35f, 0.95f, 1.0f, 1.0f);
				BorderCol = FLinearColor(0.2f, 0.8f, 1.0f, 0.85f);
			}
		}
		bShow = true;
		Anchor = NPC->GetOverheadPromptLocation();
		DiaSize = 7.0f;
	}
	else if (InteractComp->FocusedItem)
	{
		ACWItemActor* Item = InteractComp->FocusedItem;
		const FString Name = Item->DisplayName.IsEmpty() ? Item->ItemUniqueId.ToString() : Item->DisplayName.ToString();
		Prompt = FString::Printf(TEXT("[E] 拾取 %s"), *Name);
		TextCol = FLinearColor(0.3f, 1.0f, 0.4f, 1.0f);
		BorderCol = TextCol;
		if (Item->bIsStolen)
		{
			Prompt += TEXT(" [盗窃]");
			TextCol = FLinearColor(1.0f, 0.30f, 0.30f, 1.0f);
			BorderCol = TextCol;
		}
		bShow = true;
		Anchor = Item->GetOverheadPromptLocation();
		DiaSize = 6.0f;
	}
	else if (InteractComp->FocusedInteractable)
	{
		ACWInteractableActor* Interactable = InteractComp->FocusedInteractable;
		FLinearColor MainCol(0.35f, 0.95f, 1.0f, 1.0f);
		if (Interactable->InteractableType == ECWInteractableType::Chest ||
			Interactable->InteractableType == ECWInteractableType::Corpse)
		{
			MainCol = FLinearColor(1.0f, 0.85f, 0.25f, 1.0f);
		}
		else if (Interactable->IsGateLikeType())
		{
			MainCol = FLinearColor(0.35f, 1.0f, 0.55f, 1.0f);
		}
		Prompt = Interactable->GetFormattedPromptText();
		TextCol = MainCol;
		BorderCol = MainCol;
		bShow = true;
		Anchor = Interactable->GetOverheadPromptLocation();
		DiaSize = 7.0f;

		if (Interactable->bContainedItemStolen && Interactable->IsContainerLikeType() && !Interactable->bIsOpened)
		{
			bool bWitnessed = false;
			if (UWorld* World = HUD->GetWorld())
			{
				if (UCWSpatialRegistrySubsystem* Spatial = UCWSpatialRegistrySubsystem::Get(World))
				{
					TArray<ACWNPCCharacter*> Watchers;
					Spatial->QueryNPCsInRadius(Pawn ? Pawn->GetActorLocation() : Interactable->GetActorLocation(),
						1200.0f, Watchers, true);
					for (ACWNPCCharacter* Watcher : Watchers)
					{
						if (Watcher && Watcher->CanSeeActor(Pawn))
						{
							bWitnessed = true;
							break;
						}
					}
				}
			}
			bShowSub = true;
			SubText = bWitnessed ? TEXT("⚠ 处于他人视线中 · 取物将触发窃案") : TEXT("✓ 视线盲区 · 可悄然查探取物");
			SubCol = bWitnessed ? FLinearColor(1.0f, 0.38f, 0.28f, 1.0f) : FLinearColor(0.38f, 0.95f, 0.56f, 1.0f);
		}
	}

	if (!bShow)
	{
		PromptBorder->SetVisibility(ESlateVisibility::Collapsed);
		PromptAnchorGlyph->SetVisibility(ESlateVisibility::Collapsed);
		PromptSubBorder->SetVisibility(ESlateVisibility::Collapsed);
		LastPromptText.Reset();
		return;
	}

	FVector2D ScreenPos(CenterX, CenterY - 60.0f * S);
	bProjected = PC && PC->ProjectWorldLocationToScreen(Anchor, ScreenPos, true);
	float X = bProjected ? ScreenPos.X : CenterX;
	float Y = bProjected ? ScreenPos.Y : (CenterY - 40.0f * S);
	X = FMath::Clamp(X, 200.0f * S, ViewW - 200.0f * S);
	Y = FMath::Clamp(Y, 80.0f * S, ViewH - 30.0f * S);

	const bool bKeycap = Prompt.StartsWith(TEXT("[E] ")) && HUD->HasUIKitTexture(TEXT("UI_Key_E"));
	const FString DisplayPrompt = bKeycap ? Prompt.Mid(4) : Prompt;
	PromptKeycapBox->SetVisibility(bKeycap ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	PromptText->SetText(FText::FromString(DisplayPrompt));
	SetTextColor(PromptText, TextCol);
	PromptBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	SetSlotPos(PromptBorder, FVector2D(X, Y - DiaSize * S - 8.0f * S));

	PromptAnchorGlyph->SetVisibility(bProjected ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SetTextColor(PromptAnchorGlyph, BorderCol);
	SetSlotPos(PromptAnchorGlyph, FVector2D(X, Y));

	PromptSubBorder->SetVisibility(bShowSub ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (bShowSub)
	{
		PromptSubText->SetText(FText::FromString(SubText));
		SetTextColor(PromptSubText, SubCol);
		SetSlotPos(PromptSubBorder, FVector2D(FMath::Clamp(X, 140.0f * S, ViewW - 140.0f * S), Y + 12.0f * S));
	}
	LastPromptText = Prompt;
}
