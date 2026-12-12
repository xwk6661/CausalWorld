// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWHUDRootWidget.h"

#include "Character/CWCharacter.h"
#include "Character/CWNPCCharacter.h"
#include "AI/CWAIController.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWCombatTypes.h"
#include "Combat/CWTargetingComponent.h"
#include "Core/HUD/CWHUDDialogueOverlay.h"
#include "Core/HUD/CWHUDLootingOverlay.h"
#include "Core/CWGameplayTypes.h"
#include "Dialogue/CWDialogueSession.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBoxSlot.h"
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
#include "UI/CWUIKitSubsystem.h"
#include "UI/CWUITheme.h"

namespace
{
	UCanvasPanelSlot* CanvasSlotOf(UWidget* Widget)
	{
		return Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr;
	}

	void SetSlotPos(UWidget* Widget, const FVector2D& Position)
	{
		if (UCanvasPanelSlot* Slot = CanvasSlotOf(Widget))
		{
			Slot->SetPosition(Position);
		}
	}

	void SetSlotPosSize(UWidget* Widget, const FVector2D& Position, const FVector2D& Size)
	{
		if (UCanvasPanelSlot* Slot = CanvasSlotOf(Widget))
		{
			Slot->SetPosition(Position);
			Slot->SetSize(Size);
		}
	}

	void SetFontSize(UTextBlock* Text, float Size)
	{
		if (!Text)
		{
			return;
		}
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = FMath::Max(6, FMath::RoundToInt(Size));
		Text->SetFont(Font);
	}

	void SetTextColor(UTextBlock* Text, const FLinearColor& Color)
	{
		if (Text)
		{
			Text->SetColorAndOpacity(FSlateColor(Color));
		}
	}

	FLinearColor WithAlpha(const FLinearColor& Color, float Alpha)
	{
		FLinearColor Result = Color;
		Result.A *= FMath::Clamp(Alpha, 0.0f, 1.0f);
		return Result;
	}

	void SetImageTint(UImage* Image, const FLinearColor& Color)
	{
		if (Image)
		{
			Image->SetColorAndOpacity(Color);
		}
	}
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

void UCWHUDRootWidget::RefreshQuestLog(ACWHUD* HUD, float ViewW, float ViewH,
	bool bOpen, bool bUMGActive, float S)
{
	if (!HUD || !ModalLayer || !QuestLogScrim || !QuestLogPanel || !QuestLogScroll || !QuestLogList)
	{
		return;
	}

	const bool bWasVisible = bLastQuestLogVisible;
	const bool bShow = bOpen && bUMGActive;
	bLastQuestLogVisible = bShow;
	bLastQuestLogUMGActive = bShow;
	QuestLogScrim->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	QuestLogPanel->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!bShow)
	{
		LastQuestLogQuestCount = 0;
		LastQuestLogObjectiveCount = 0;
		return;
	}

	const float ModalW = FMath::Min(780.0f * S, FMath::Max(320.0f * S, ViewW - 80.0f * S));
	const float ModalH = FMath::Min(540.0f * S, FMath::Max(260.0f * S, ViewH - 80.0f * S));
	SetSlotPosSize(QuestLogPanel, FVector2D::ZeroVector, FVector2D(ModalW, ModalH));

	const FCWModalChromeLayout L = FCWModalChromeLayout::Build(
		0.0f, 0.0f, ModalW, ModalH, 46.0f, 26.0f, 24.0f, 40.0f, S);

	SetSlotPosSize(QuestLogHeaderBg, FVector2D(L.BannerX, L.BannerY), FVector2D(L.BannerW, L.BannerH));
	SetSlotPosSize(QuestLogSubBg, FVector2D(L.ContentX, L.ContentY), FVector2D(L.ContentW, L.ContentH));
	SetSlotPosSize(QuestLogTitle, FVector2D(L.HeaderLeftX, L.BannerY + 10.0f * S),
		FVector2D(FMath::Min(360.0f * S, L.BannerW * 0.55f), 30.0f * S));
	SetSlotPosSize(QuestLogSubtitle, FVector2D(L.HeaderRightX - 280.0f * S, L.BannerY + 16.0f * S),
		FVector2D(280.0f * S, 20.0f * S));

	const float ScrollW = FMath::Max(180.0f * S, L.ContentW - 20.0f * S);
	const float ScrollH = FMath::Max(100.0f * S, L.ContentH - 26.0f * S);
	SetSlotPosSize(QuestLogScroll, FVector2D(L.ContentX + 10.0f * S, L.ContentY + 12.0f * S),
		FVector2D(ScrollW, ScrollH));
	SetSlotPosSize(QuestLogFooter, FVector2D(L.ContentX + 4.0f * S, L.FooterY),
		FVector2D(320.0f * S, 20.0f * S));

	SetFontSize(QuestLogTitle, 22.0f * S);
	SetFontSize(QuestLogSubtitle, 11.0f * S);
	SetFontSize(QuestLogFooter, 12.0f * S);
	SetFontSize(QuestLogEmpty, 13.0f * S);

	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	UCWQuestWebSubsystem* QuestWeb = UCWQuestWebSubsystem::Get(World);
	TArray<FCWQuestRuntimeState> Quests;
	if (GM && GM->WorldState && QuestWeb)
	{
		Quests = QuestWeb->GetAllQuestsSnapshot(GM->WorldState);
	}

	FString Signature = FString::Printf(TEXT("%d|%.3f|%.1f|%.1f"), Quests.Num(), S, ModalW, ModalH);
	LastQuestLogObjectiveCount = 0;
	for (const FCWQuestRuntimeState& Q : Quests)
	{
		Signature += FString::Printf(TEXT("|%s:%d:%d"), *Q.QuestID.ToString(),
			static_cast<int32>(Q.Lifecycle), Q.QuestEpoch);
		if (QuestWeb)
		{
			Signature += TEXT(":") + QuestWeb->GetQuestTitle(Q.QuestID);
		}
		for (const FCWQuestObjectiveRecord& Obj : Q.Objectives)
		{
			++LastQuestLogObjectiveCount;
			Signature += FString::Printf(TEXT(":%d:%d:%s"), static_cast<int32>(Obj.State),
				Obj.bIsDynamic ? 1 : 0, *Obj.LogSummary.ToString());
		}
	}
	LastQuestLogQuestCount = Quests.Num();

	const bool bNeedsRebuild = Signature != LastQuestLogSignature
		|| !FMath::IsNearlyEqual(LastQuestLogScale, S, 0.001f)
		|| QuestLogRows.Num() == 0;

	if (!bWasVisible)
	{
		QuestLogScroll->ScrollToStart();
	}
	QuestLogEmpty->SetVisibility(Quests.Num() == 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

	if (!bNeedsRebuild)
	{
		return;
	}

	const float CardW = FMath::Max(220.0f * S, L.ContentW - 44.0f * S);
	for (int32 RowIndex = 0; RowIndex < QuestLogRows.Num(); ++RowIndex)
	{
		FQuestLogRowWidgets& Row = QuestLogRows[RowIndex];
		if (!Quests.IsValidIndex(RowIndex))
		{
			Row.ObjectiveCount = 0;
			Row.RootSize->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}

		const FCWQuestRuntimeState& Q = Quests[RowIndex];
		const FString Title = QuestWeb ? QuestWeb->GetQuestTitle(Q.QuestID) : Q.QuestID.ToString();
		const bool bHasIcon = ApplyTextureOrTint(Row.QuestIcon, CWUIKitMap::QuestIcon(Q.QuestID), CWUITheme::GoldTitle);
		Row.QuestIcon->SetVisibility(bHasIcon ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

		const FLinearColor TitleCol = (Q.Lifecycle == ECWQuestLifecycle::Resolved)
			? CWUITheme::VitalAP
			: ((Q.Lifecycle == ECWQuestLifecycle::Failed) ? CWUITheme::VitalDanger : CWUITheme::GoldTitle);
		const FString TitleLine = bHasIcon ? Title : FString::Printf(TEXT("◆ %s"), *Title);
		Row.Title->SetText(FText::FromString(TitleLine));
		SetTextColor(Row.Title, TitleCol);
		SetFontSize(Row.Title, 16.0f * S);

		const float TitleX = (bHasIcon ? 36.0f : 12.0f) * S;
		SetSlotPosSize(Row.Title, FVector2D(TitleX, 7.0f * S),
			FVector2D(FMath::Max(80.0f * S, CardW - TitleX - 100.0f * S), 24.0f * S));

		Row.Epoch->SetText(FText::FromString(FString::Printf(TEXT("Epoch %d"), Q.QuestEpoch)));
		SetTextColor(Row.Epoch, CWUITheme::TextMuted);
		SetFontSize(Row.Epoch, 11.0f * S);
		const float EpochX = FMath::Min(TitleX + EstimateTextWidth(TitleLine, 16.0f * S) + 10.0f * S,
			FMath::Max(TitleX, CardW - 120.0f * S));
		SetSlotPosSize(Row.Epoch, FVector2D(EpochX, 11.0f * S), FVector2D(110.0f * S, 18.0f * S));

		const FLinearColor PillCol = (Q.Lifecycle == ECWQuestLifecycle::Resolved)
			? CWUITheme::VitalAP
			: ((Q.Lifecycle == ECWQuestLifecycle::Failed) ? CWUITheme::VitalDanger : CWUITheme::CyanAccent);
		Row.Pill->SetBrushColor(CWUITheme::ObsidianPanelBg);
		Row.Pill->SetPadding(FMargin(8.0f * S, 2.0f * S));
		Row.PillText->SetText(FText::FromString(FormatLifecycleBadge(static_cast<uint8>(Q.Lifecycle))));
		SetTextColor(Row.PillText, PillCol);
		SetFontSize(Row.PillText, 11.0f * S);

		const int32 ObjCount = FMath::Min(Q.Objectives.Num(), Row.Objectives.Num());
		Row.ObjectiveCount = ObjCount;
		Row.RootSize->SetHeightOverride(34.0f * S + ObjCount * 21.0f * S + 6.0f * S);
		if (UVerticalBoxSlot* RowSlot = Cast<UVerticalBoxSlot>(Row.RootSize->Slot))
		{
			RowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f * S));
		}

		for (int32 ObjIndex = 0; ObjIndex < Row.Objectives.Num(); ++ObjIndex)
		{
			FQuestLogObjectiveWidgets& ObjWidgets = Row.Objectives[ObjIndex];
			if (!Q.Objectives.IsValidIndex(ObjIndex))
			{
				ObjWidgets.Icon->SetVisibility(ESlateVisibility::Collapsed);
				ObjWidgets.Text->SetVisibility(ESlateVisibility::Collapsed);
				continue;
			}

			const FCWQuestObjectiveRecord& Objective = Q.Objectives[ObjIndex];
			const FLinearColor StateCol = (Objective.State == ECWQuestObjectiveState::Completed)
				? CWUITheme::VitalAP
				: ((Objective.State == ECWQuestObjectiveState::Invalidated)
					? CWUITheme::VitalDanger
					: CWUITheme::TextPrimary);

			FName BadgeId(TEXT("UI_QuestObj_Active"));
			if (Objective.State == ECWQuestObjectiveState::Completed)
			{
				BadgeId = FName(TEXT("UI_QuestObj_Completed"));
			}
			else if (Objective.State == ECWQuestObjectiveState::Invalidated)
			{
				BadgeId = FName(TEXT("UI_QuestObj_Invalidated"));
			}

			const bool bObjIcon = ApplyTextureOrTint(ObjWidgets.Icon, BadgeId, StateCol);
			ObjWidgets.Icon->SetVisibility(bObjIcon ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

			const float ObjY = (34.0f + ObjIndex * 21.0f) * S;
			const float ObjX = (bObjIcon ? 46.0f : 26.0f) * S;
			SetSlotPosSize(ObjWidgets.Icon, FVector2D(24.0f * S, ObjY + 1.0f * S), FVector2D(15.0f * S, 15.0f * S));
			SetSlotPosSize(ObjWidgets.Text, FVector2D(ObjX, ObjY),
				FVector2D(FMath::Max(80.0f * S, CardW - ObjX - 12.0f * S), 18.0f * S));
			ObjWidgets.Text->SetText(FText::FromString(FString::Printf(TEXT("%s %s%s"),
				*FormatObjectiveStateBadge(static_cast<uint8>(Objective.State)),
				Objective.bIsDynamic ? TEXT("[★动态] ") : TEXT(""),
				*Objective.LogSummary.ToString())));
			ObjWidgets.Text->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
			SetTextColor(ObjWidgets.Text, StateCol);
			SetFontSize(ObjWidgets.Text, 12.0f * S);
			ObjWidgets.Text->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}

		Row.RootSize->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}

	for (int32 RowIndex = Quests.Num(); RowIndex < QuestLogRows.Num(); ++RowIndex)
	{
		QuestLogRows[RowIndex].RootSize->SetVisibility(ESlateVisibility::Collapsed);
	}

	LastQuestLogSignature = Signature;
	LastQuestLogScale = S;
}

void UCWHUDRootWidget::RefreshDialogue(ACWHUD* HUD, float ViewW, float ViewH,
	bool bOpen, bool bUMGActive, float S)
{
	if (!HUD || !DialoguePanel || !DialogueContentPanel)
	{
		return;
	}

	const bool bShow = bOpen && bUMGActive;
	bLastDialogueVisible = bShow;
	bLastDialogueUMGActive = bShow;
	DialoguePanel->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!bShow)
	{
		LastDialogueChoiceCount = 0;
		LastDialogueVisibleChoiceCount = 0;
		LastDialogueHistoryCount = 0;
		LastDialogueSpeaker.Empty();
		LastDialogueBodyPreview.Empty();
		LastDialogueSubtitle.Empty();
		bLastDialogueSceneMode = false;
		bLastDialogueHistoryOpen = false;
		bLastDialogueTypewriterComplete = true;
		return;
	}

	auto EstimateWrappedLines = [](const FString& InText, float Width, float FontSize) -> int32
	{
		if (InText.IsEmpty() || Width <= 1.0f)
		{
			return 0;
		}
		const float TextWidth = UCWHUDRootWidget::EstimateTextWidth(InText, FontSize);
		return FMath::Max(1, FMath::CeilToInt(TextWidth / Width));
	};

	auto FillTemplate = [](const FString& Template, const FString& Arg)
	{
		FString Out = Template;
		Out.ReplaceInline(TEXT("%d"), *Arg);
		Out.ReplaceInline(TEXT("%s"), *Arg);
		return Out;
	};

	ACWNPCCharacter* NPC = HUD->CurrentDialogueNPC;
	ACWInteractableActor* SceneTarget = HUD->CurrentDialogueInteractable;
	const bool bSceneMode = SceneTarget != nullptr;
	UCWDialogueSession* Session = NPC ? NPC->DialogueSession : nullptr;

	const float ModalW = FMath::Max(360.0f * S, FMath::Min(980.0f * S, ViewW - 72.0f * S));
	const float ModalH = FMath::Max(240.0f * S, FMath::Min(428.0f * S, ViewH - 32.0f * S));
	SetSlotPosSize(DialoguePanel, FVector2D(0.0f, -16.0f * S), FVector2D(ModalW, ModalH));

	const FCWModalChromeLayout L = FCWModalChromeLayout::Build(
		0.0f, 0.0f, ModalW, ModalH, 44.0f, 10.0f, 24.0f, 44.0f, S);

	SetSlotPosSize(DialogueHeaderBg, FVector2D(L.BannerX, L.BannerY), FVector2D(L.BannerW, L.BannerH));

	FString BadgeChar = TEXT("民");
	FString DisplayTitle;
	FString SubtitleStr;
	FName CrestId = NAME_None;
	FName PortraitId = NAME_None;

	if (bSceneMode)
	{
		UWorld* World = HUD->GetWorld();
		ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
		const int32 RemItems = SceneTarget->GetRemainingContainerItemCount(GM ? GM->WorldState : nullptr);
		DisplayTitle = SceneTarget->DisplayName.IsEmpty()
			? SceneTarget->InteractableID.ToString()
			: SceneTarget->DisplayName.ToString();
		CrestId = CWUIKitMap::CrestForInteractable();

		if (SceneTarget->InteractableType == ECWInteractableType::Corpse)
		{
			BadgeChar = UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.Badge.Corpse")), TEXT("C"));
			SubtitleStr = RemItems > 0
				? FillTemplate(UCWContentRegistrySubsystem::ResolveMetadataString(
					HUD, FName(TEXT("HUD.Dialogue.Corpse.Remain")),
					TEXT("On-site inspection · %d item(s) to search")), FString::FromInt(RemItems))
				: UCWContentRegistrySubsystem::ResolveMetadataString(
					HUD, FName(TEXT("HUD.Dialogue.Corpse.Empty")), TEXT("On-site inspection · empty"));
		}
		else if (SceneTarget->InteractableType == ECWInteractableType::Fireplace)
		{
			BadgeChar = UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.Badge.Fireplace")), TEXT("F"));
			SubtitleStr = UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.FireplaceSubtitle")), TEXT("Facility · Evidence may be burned"));
		}
		else
		{
			BadgeChar = UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.Badge.Container")), TEXT("B"));
			SubtitleStr = RemItems > 0
				? FillTemplate(UCWContentRegistrySubsystem::ResolveMetadataString(
					HUD, FName(TEXT("HUD.Dialogue.Container.Remain")),
					TEXT("Container search · %d item(s) inside")), FString::FromInt(RemItems))
				: UCWContentRegistrySubsystem::ResolveMetadataString(
					HUD, FName(TEXT("HUD.Dialogue.Container.Empty")), TEXT("Container search · empty"));
		}
	}
	else if (NPC)
	{
		FString FactionName = TEXT("平民");
		const FName FactionID = NPC->SpecialStats ? NPC->SpecialStats->RoleName : NAME_None;
		if (const UCWContentRegistrySubsystem* Registry = UCWContentRegistrySubsystem::Get(HUD))
		{
			if (const FCWContentFactionSpec* FactionSpec = Registry->FindFactionSpec(FactionID))
			{
				if (!FactionSpec->DisplayName.IsEmpty())
				{
					FactionName = FactionSpec->DisplayName;
				}
			}
		}

		if (NPC->RoleTags.Contains(FName(TEXT("Role.Authority"))) || FactionID == FName(TEXT("Faction.Guard")))
		{
			BadgeChar = TEXT("执");
		}
		else if (NPC->RoleTags.Contains(FName(TEXT("Role.Clergy"))) || FactionID == FName(TEXT("Faction.Clergy")))
		{
			BadgeChar = TEXT("教");
		}
		else if (NPC->RoleTags.Contains(FName(TEXT("Role.Merchant"))) || FactionID == FName(TEXT("Faction.Merchant")))
		{
			BadgeChar = TEXT("商");
		}
		else if (NPC->RoleTags.Contains(FName(TEXT("Role.Outlaw"))) || FactionID == FName(TEXT("Faction.Outlaw")))
		{
			BadgeChar = TEXT("帮");
		}

		DisplayTitle = NPC->DisplayName.IsEmpty() ? NPC->NPCID.ToString() : NPC->DisplayName.ToString();
		FString EmotionStr = TEXT("神色平静");
		if (Session && Session->bHasActiveTopicResponse)
		{
			switch (Session->ActiveTopicEmotion)
			{
			case ECWEmotion::Rage: EmotionStr = TEXT("怒火中烧"); break;
			case ECWEmotion::Alert: EmotionStr = TEXT("严加戒备"); break;
			case ECWEmotion::Suspicious: EmotionStr = TEXT("心存疑虑"); break;
			case ECWEmotion::Panic: EmotionStr = TEXT("惊慌动摇"); break;
			case ECWEmotion::Greed: EmotionStr = TEXT("贪婪试探"); break;
			case ECWEmotion::Fearful: EmotionStr = TEXT("神情惶恐"); break;
			case ECWEmotion::Cooperative: EmotionStr = TEXT("愿意配合"); break;
			default: EmotionStr = TEXT("神色平静"); break;
			}
		}
		SubtitleStr = FString::Printf(TEXT("%s  ·  %s"), *FactionName, *EmotionStr);

		const FName CrestFactionId = FactionID;
		CrestId = CWUIKitMap::CrestForFaction(CrestFactionId);
		if (CrestId == FName(TEXT("UI_Fac_Neutral")))
		{
			CrestId = CWUIKitMap::CrestForBadgeChar(BadgeChar);
		}
		PortraitId = CWUIKitMap::PortraitForNPC(NPC->NPCID);
	}
	else
	{
		DisplayTitle = TEXT("对话");
		SubtitleStr = TEXT("对方正打量着你");
	}

	const float PortraitSize = 30.0f * S;
	const float PortraitX = L.HeaderLeftX;
	const float PortraitY = L.BannerY + (L.BannerH - PortraitSize) * 0.5f;
	bool bPortraitDrawn = false;
	if (!bSceneMode && NPC)
	{
		bPortraitDrawn = ApplyTextureOrTint(DialoguePortrait, PortraitId, CWUITheme::GoldTitle);
	}
	DialoguePortrait->SetVisibility(bPortraitDrawn
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SetSlotPosSize(DialoguePortrait, FVector2D(PortraitX, PortraitY), FVector2D(PortraitSize, PortraitSize));

	float HeaderTextX = L.HeaderLeftX + 6.0f * S;
	if (bPortraitDrawn)
	{
		const bool bCrestDrawn = ApplyTextureOrTint(DialogueCrest, CrestId, CWUITheme::GoldTitle);
		DialogueCrest->SetVisibility(bCrestDrawn
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		SetSlotPosSize(DialogueCrest,
			FVector2D(PortraitX + PortraitSize + 4.0f * S, PortraitY + (PortraitSize - 18.0f * S) * 0.5f),
			FVector2D(18.0f * S, 18.0f * S));
		DialogueHeaderBadge->SetVisibility(ESlateVisibility::Collapsed);
		HeaderTextX = PortraitX + PortraitSize + 28.0f * S;
	}
	else
	{
		const bool bCrestDrawn = ApplyTextureOrTint(DialogueCrest, CrestId, CWUITheme::GoldTitle);
		DialogueCrest->SetVisibility(bCrestDrawn
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		SetSlotPosSize(DialogueCrest,
			FVector2D(PortraitX, L.BannerY + (L.BannerH - 24.0f * S) * 0.5f),
			FVector2D(24.0f * S, 24.0f * S));
		DialogueHeaderBadge->SetVisibility(bCrestDrawn
			? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
		SetSlotPosSize(DialogueHeaderBadge,
			FVector2D(PortraitX, L.BannerY + (L.BannerH - 24.0f * S) * 0.5f),
			FVector2D(24.0f * S, 24.0f * S));
		DialogueHeaderBadgeText->SetText(FText::FromString(BadgeChar));
		SetFontSize(DialogueHeaderBadgeText, 14.0f * S);
		HeaderTextX = PortraitX + 34.0f * S;
	}

	DialogueTitle->SetText(FText::FromString(DisplayTitle));
	SetTextColor(DialogueTitle, CWUITheme::GoldTitle);
	SetFontSize(DialogueTitle, 18.0f * S);
	SetSlotPosSize(DialogueTitle, FVector2D(HeaderTextX, L.BannerY + 9.0f * S),
		FVector2D(FMath::Min(300.0f * S, L.BannerW * 0.4f), 28.0f * S));

	const float BtnH = 26.0f * S;
	const float CloseW = 104.0f * S;
	const float HistW = 112.0f * S;
	const float BtnY = L.BannerY + (L.BannerH - BtnH) * 0.5f;
	const float CloseX = L.HeaderRightX - CloseW;
	const float HistX = CloseX - HistW - 8.0f * S;

	float SubtitleX = 305.0f * S;
	bool bEmotionDrawn = false;
	if (!bSceneMode && Session)
	{
		bEmotionDrawn = ApplyTextureOrTint(DialogueEmotionIcon,
			CWUIKitMap::EmotionIcon(Session->ActiveTopicEmotion), CWUITheme::TextSecondary);
	}
	DialogueEmotionIcon->SetVisibility(bEmotionDrawn
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SetSlotPosSize(DialogueEmotionIcon,
		FVector2D(SubtitleX - 2.0f * S, L.BannerY + 13.0f * S),
		FVector2D(18.0f * S, 18.0f * S));
	if (bEmotionDrawn)
	{
		SubtitleX += 22.0f * S;
	}
	DialogueSubtitle->SetText(FText::FromString(SubtitleStr));
	SetTextColor(DialogueSubtitle, CWUITheme::TextSecondary);
	SetFontSize(DialogueSubtitle, 11.0f * S);
	SetSlotPosSize(DialogueSubtitle,
		FVector2D(SubtitleX, L.BannerY + 13.0f * S),
		FVector2D(FMath::Max(80.0f * S, HistX - SubtitleX - 8.0f * S), 20.0f * S));

	const TArray<FCWDialogueHistoryEntry>& ActiveHistory =
		(!bSceneMode && Session) ? Session->ConversationHistory : HUD->FallbackDialogueHistory;

	DialogueHistoryButton->SetVisibility(ESlateVisibility::Visible);
	SetSlotPosSize(DialogueHistoryButton, FVector2D(HistX, BtnY), FVector2D(HistW, BtnH));
	DialogueHistoryButtonText->SetText(FText::FromString(
		FString::Printf(TEXT("记录 (%d)"), ActiveHistory.Num())));
	SetTextColor(DialogueHistoryButtonText, HUD->bShowDialogueHistory ? CWUITheme::GoldTitle : CWUITheme::TextPrimary);
	SetFontSize(DialogueHistoryButtonText, 12.0f * S);

	DialogueCloseButton->SetVisibility(ESlateVisibility::Visible);
	SetSlotPosSize(DialogueCloseButton, FVector2D(CloseX, BtnY), FVector2D(CloseW, BtnH));
	SetFontSize(DialogueCloseButtonText, 12.0f * S);

	const float ContentW = L.ContentW;
	const float ContentH = FMath::Max(120.0f * S, ModalH - L.ContentY - 16.0f * S);
	SetSlotPosSize(DialogueContentPanel, FVector2D(L.ContentX, L.ContentY), FVector2D(ContentW, ContentH));

	const float SpeechH = 140.0f * S;
	SetSlotPosSize(DialogueSpeechBg, FVector2D::ZeroVector, FVector2D(ContentW, SpeechH));
	SetSlotPosSize(DialogueSpeechAccent, FVector2D::ZeroVector, FVector2D(4.0f * S, SpeechH));
	SetSlotPosSize(DialogueSpeechButton, FVector2D::ZeroVector, FVector2D(ContentW, SpeechH));

	FLinearColor AccentBarCol = CWUITheme::GoldBorder;
	FLinearColor BodyCol = FLinearColor(0.95f, 0.96f, 0.98f);
	FString NarrativeCue;
	FString BodyText;
	if (bSceneMode)
	{
		NarrativeCue = HUD->SceneDialogueCueText;
		BodyText = HUD->SceneDialogueBodyText;
		AccentBarCol = (SceneTarget->InteractableType == ECWInteractableType::Fireplace)
			? FLinearColor(1.0f, 0.48f, 0.18f)
			: FLinearColor(0.92f, 0.76f, 0.30f);
	}
	else if (Session && !Session->bIsEnded)
	{
		BodyText = Session->GetCurrentDialogueFullText();
		const ECWEmotion CurEmotion = Session->ActiveTopicEmotion;
		if (CurEmotion == ECWEmotion::Panic || CurEmotion == ECWEmotion::Fearful)
		{
			AccentBarCol = FLinearColor(1.0f, 0.82f, 0.25f);
			BodyCol = FLinearColor(1.0f, 0.94f, 0.72f);
		}
		else if (CurEmotion == ECWEmotion::Rage || CurEmotion == ECWEmotion::Hostile)
		{
			AccentBarCol = FLinearColor(0.95f, 0.30f, 0.30f);
			BodyCol = FLinearColor(1.0f, 0.72f, 0.72f);
		}
		else if (CurEmotion == ECWEmotion::Cooperative)
		{
			AccentBarCol = FLinearColor(0.35f, 0.92f, 0.52f);
			BodyCol = FLinearColor(0.82f, 1.0f, 0.86f);
		}
	}
	else
	{
		BodyText = TEXT("对方正打量着你，等待你开口。");
	}
	SetImageTint(DialogueSpeechAccent, AccentBarCol);

	if (BodyText != HUD->DialogueTypewriterFullText)
	{
		HUD->DialogueTypewriterFullText = BodyText;
		HUD->DialogueTypewriterVisibleCount = 0;
		HUD->DialogueTypewriterLastTickTime = FPlatformTime::Seconds();
		HUD->bDialogueTypewriterComplete = BodyText.IsEmpty();
	}
	else if (!HUD->bDialogueTypewriterComplete)
	{
		const double NowSec = FPlatformTime::Seconds();
		const int32 StepChars = FMath::FloorToInt((NowSec - HUD->DialogueTypewriterLastTickTime) * 48.0);
		if (StepChars > 0)
		{
			HUD->DialogueTypewriterVisibleCount = FMath::Min(
				BodyText.Len(), HUD->DialogueTypewriterVisibleCount + StepChars);
			HUD->DialogueTypewriterLastTickTime = NowSec;
			if (HUD->DialogueTypewriterVisibleCount >= BodyText.Len())
			{
				HUD->bDialogueTypewriterComplete = true;
			}
		}
	}

	const FString RenderedBodyText = HUD->bDialogueTypewriterComplete
		? BodyText
		: (BodyText.Left(HUD->DialogueTypewriterVisibleCount) + TEXT(" ▌"));

	float BodyStartY = 10.0f * S;
	if (!NarrativeCue.IsEmpty())
	{
		const float CueFont = 12.0f * S;
		const float CueWidth = FMath::Max(80.0f * S, ContentW - 32.0f * S);
		const int32 CueLines = FMath::Max(1,
			EstimateWrappedLines(NarrativeCue, CueWidth, CueFont));
		const float CueHeight = CueLines * 20.0f * S;
		DialogueCueText->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		DialogueCueText->SetText(FText::FromString(NarrativeCue));
		SetTextColor(DialogueCueText, FLinearColor(0.76f, 0.72f, 0.56f, 0.95f));
		SetFontSize(DialogueCueText, CueFont);
		SetSlotPosSize(DialogueCueText, FVector2D(16.0f * S, 10.0f * S),
			FVector2D(CueWidth, CueHeight));
		BodyStartY += CueHeight + 4.0f * S;
	}
	else
	{
		DialogueCueText->SetVisibility(ESlateVisibility::Collapsed);
	}

	DialogueBodyText->SetText(FText::FromString(RenderedBodyText));
	SetTextColor(DialogueBodyText, BodyCol);
	SetFontSize(DialogueBodyText, 14.0f * S);
	SetSlotPosSize(DialogueBodyText, FVector2D(16.0f * S, BodyStartY),
		FVector2D(FMath::Max(80.0f * S, ContentW - 32.0f * S),
			FMath::Max(24.0f * S, SpeechH - BodyStartY - 16.0f * S)));

	const bool bShowHistory = HUD->bShowDialogueHistory;
	DialogueSkipHint->SetVisibility((!bShowHistory && !HUD->bDialogueTypewriterComplete)
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SetSlotPosSize(DialogueSkipHint, FVector2D(ContentW - 224.0f * S, SpeechH - 24.0f * S),
		FVector2D(220.0f * S, 20.0f * S));
	SetFontSize(DialogueSkipHint, 10.0f * S);

	TArray<FCWDialogueChoice> Choices;
	TArray<FString> CustomTags;
	TArray<int32> ChoiceTiers;
	TArray<bool> VisitedFlags;
	if (bSceneMode)
	{
		UCWHUDDialogueOverlay::RefreshSceneDialogueOptions(HUD);
		for (int32 i = 0; i < HUD->SceneDialogueActionLabels.Num(); ++i)
		{
			FCWDialogueChoice SceneChoice;
			SceneChoice.ChoiceID = HUD->SceneDialogueActionIDs.IsValidIndex(i)
				? HUD->SceneDialogueActionIDs[i] : NAME_None;
			SceneChoice.ChoiceText = FText::FromString(HUD->SceneDialogueActionLabels[i]);
			Choices.Add(SceneChoice);
			CustomTags.Add(HUD->SceneDialogueActionTags.IsValidIndex(i)
				? HUD->SceneDialogueActionTags[i] : FString());
			ChoiceTiers.Add(0);
			VisitedFlags.Add(false);
		}
	}
	else if (Session && !Session->bIsEnded)
	{
		TArray<int32> UnusedIndices;
		UCWHUDDialogueOverlay::GetOrderedExecutableChoices(
			Session, Choices, UnusedIndices, ChoiceTiers, VisitedFlags);
	}

	if (Choices.Num() == 0)
	{
		FCWDialogueChoice ExitChoice;
		ExitChoice.ChoiceText = FText::FromString(TEXT("转身离开"));
		ExitChoice.bIsExit = true;
		Choices.Add(ExitChoice);
		CustomTags.Add(FString());
		ChoiceTiers.Add(5);
		VisitedFlags.Add(false);
	}

	const int32 TotalChoices = Choices.Num();
	const int32 MaxVisible = FMath::Clamp(HUD->MaxVisibleDialogueChoices, 1, 4);
	const int32 MaxScrollOffset = FMath::Max(0, TotalChoices - MaxVisible);
	HUD->DialogueScrollOffset = FMath::Clamp(HUD->DialogueScrollOffset, 0, MaxScrollOffset);
	const bool bNeedScrollBar = TotalChoices > MaxVisible;
	const float ScrollHintReserve = bNeedScrollBar ? 22.0f * S : 0.0f;
	const float CardGap = 6.0f * S;
	const float CardsStartY = SpeechH + 10.0f * S;
	const float AvailChoicesH = FMath::Max(MaxVisible * 28.0f * S,
		ContentH - CardsStartY - ScrollHintReserve);
	const float CardH = FMath::Min(44.0f * S,
		(AvailChoicesH - (MaxVisible - 1) * CardGap) / static_cast<float>(MaxVisible));
	const float ScrollBarW = 22.0f * S;
	const float CardW = bNeedScrollBar ? (ContentW - ScrollBarW - 8.0f * S) : ContentW;
	const int32 VisibleCount = FMath::Min(TotalChoices - HUD->DialogueScrollOffset, MaxVisible);

	for (int32 SlotIndex = 0; SlotIndex < DialogueChoices.Num(); ++SlotIndex)
	{
		FDialogueChoiceWidgets& ChoiceWidgets = DialogueChoices[SlotIndex];
		const int32 ChoiceIndex = HUD->DialogueScrollOffset + SlotIndex;
		const bool bValid = !bShowHistory && SlotIndex < VisibleCount && Choices.IsValidIndex(ChoiceIndex);
		ChoiceWidgets.Button->SetVisibility(bValid
			? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bValid)
		{
			continue;
		}

		const FCWDialogueChoice& Choice = Choices[ChoiceIndex];
		const float CardY = CardsStartY + SlotIndex * (CardH + CardGap);
		SetSlotPosSize(ChoiceWidgets.Button, FVector2D(0.0f, CardY), FVector2D(CardW, CardH));
		SetSlotPosSize(ChoiceWidgets.ContentCanvas, FVector2D::ZeroVector, FVector2D(CardW, CardH));

		const bool bVisitedTopic = VisitedFlags.IsValidIndex(ChoiceIndex) && VisitedFlags[ChoiceIndex];
		const int32 Tier = ChoiceTiers.IsValidIndex(ChoiceIndex) ? ChoiceTiers[ChoiceIndex] : 1;
		FLinearColor BaseTextCol = FLinearColor(0.95f, 0.96f, 0.98f);
		if (!bSceneMode)
		{
			if (Tier == 0)
			{
				BaseTextCol = FLinearColor(0.98f, 0.90f, 0.62f);
			}
			else if (Tier == 2)
			{
				BaseTextCol = FLinearColor(0.68f, 0.74f, 0.84f);
			}
			else if (Tier >= 4)
			{
				BaseTextCol = FLinearColor(0.62f, 0.68f, 0.78f);
			}
		}

		SetSlotPosSize(ChoiceWidgets.Accent, FVector2D::ZeroVector, FVector2D(5.0f * S, CardH));
		SetSlotPosSize(ChoiceWidgets.HotkeyBg,
			FVector2D(10.0f * S, (CardH - 26.0f * S) * 0.5f),
			FVector2D(32.0f * S, 26.0f * S));
		SetSlotPosSize(ChoiceWidgets.HotkeyText,
			FVector2D(10.0f * S, (CardH - 26.0f * S) * 0.5f),
			FVector2D(32.0f * S, 26.0f * S));
		ChoiceWidgets.HotkeyText->SetText(FText::FromString(FString::FromInt(SlotIndex + 1)));
		SetFontSize(ChoiceWidgets.HotkeyText, 14.0f * S);
		SetTextColor(ChoiceWidgets.HotkeyText, CWUITheme::GoldTitle);

		FString TagStr;
		FLinearColor TagCol = FLinearColor(0.65f, 0.72f, 0.80f);
		if (bSceneMode && CustomTags.IsValidIndex(ChoiceIndex) && !CustomTags[ChoiceIndex].IsEmpty())
		{
			TagStr = CustomTags[ChoiceIndex];
			const FString TagOpenContainer = UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.Tag.OpenContainer")), TEXT("Container"));
			const FString TagBurn = UCWContentRegistrySubsystem::ResolveMetadataString(
				HUD, FName(TEXT("HUD.Dialogue.Tag.Burn")), TEXT("DestroyEvidence"));
			if (TagStr == TagOpenContainer)
			{
				TagCol = FLinearColor(1.0f, 0.85f, 0.28f);
			}
			else if (TagStr == TagBurn)
			{
				TagCol = FLinearColor(1.0f, 0.45f, 0.22f);
			}
			else
			{
				TagCol = FLinearColor(0.35f, 0.92f, 1.0f);
			}
		}
		else
		{
			const FString ChoiceStr = Choice.ChoiceID.ToString();
			if (ChoiceStr.StartsWith(TEXT("Hook_")) || ChoiceStr.StartsWith(TEXT("Anchor_")))
			{
				TagStr = Choice.RequiredStatName.IsNone()
					? (ChoiceStr.StartsWith(TEXT("Hook_")) ? TEXT("关键钩子") : TEXT("关键锚点"))
					: FString::Printf(TEXT("[%s≥%d]"), *Choice.RequiredStatName.ToString(), Choice.RequiredMinStatValue);
				TagCol = Choice.RequiredStatName.IsNone()
					? FLinearColor(0.38f, 0.92f, 0.82f)
					: FLinearColor(0.95f, 0.72f, 0.28f);
			}
			else if (ChoiceStr.StartsWith(TEXT("Dyn_Present_")))
			{
				TagStr = TEXT("出示物证");
				TagCol = FLinearColor(0.42f, 0.88f, 0.62f);
			}
			else if (ChoiceStr.StartsWith(TEXT("Dyn_Claim_")))
			{
				TagStr = TEXT("质询线索");
				TagCol = FLinearColor(0.95f, 0.56f, 0.34f);
			}
			else if (ChoiceStr.StartsWith(TEXT("Dyn_Action_")) || Choice.Channel == ECWInteractionChannel::Channel2_AttributeCheck)
			{
				TagStr = Choice.RequiredStatName.IsNone()
					? TEXT("直接行动")
					: FString::Printf(TEXT("[%s≥%d]"), *Choice.RequiredStatName.ToString(), Choice.RequiredMinStatValue);
				TagCol = FLinearColor(0.95f, 0.72f, 0.28f);
			}
			else if (bVisitedTopic)
			{
				TagStr = TEXT("曾经谈过");
				TagCol = FLinearColor(0.56f, 0.64f, 0.76f);
			}
		}

		float TagW = 0.0f;
		if (!TagStr.IsEmpty())
		{
			TagW = FMath::Max(76.0f * S, EstimateTextWidth(TagStr, 11.0f * S) + 18.0f * S);
			ChoiceWidgets.TagPill->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			ChoiceWidgets.TagPill->SetPadding(FMargin(8.0f * S, 2.0f * S));
			SetSlotPosSize(ChoiceWidgets.TagPill,
				FVector2D(-14.0f * S, (CardH - 24.0f * S) * 0.5f),
				FVector2D(TagW, 24.0f * S));
			ChoiceWidgets.TagText->SetText(FText::FromString(TagStr));
			SetTextColor(ChoiceWidgets.TagText, TagCol);
			SetFontSize(ChoiceWidgets.TagText, 11.0f * S);
		}
		else
		{
			ChoiceWidgets.TagPill->SetVisibility(ESlateVisibility::Collapsed);
		}

		const float ChoiceTextW = FMath::Max(60.0f * S,
			CardW - 54.0f * S - (TagW > 0.0f ? TagW + 18.0f * S : 14.0f * S));
		ChoiceWidgets.ChoiceText->SetText(Choice.ChoiceText);
		SetTextColor(ChoiceWidgets.ChoiceText, BaseTextCol);
		SetFontSize(ChoiceWidgets.ChoiceText, 16.0f * S);
		SetSlotPosSize(ChoiceWidgets.ChoiceText,
			FVector2D(54.0f * S, (CardH - 26.0f * S) * 0.5f),
			FVector2D(ChoiceTextW, 26.0f * S));
	}

	if (bNeedScrollBar && !bShowHistory)
	{
		const float TrackX = CardW + 8.0f * S;
		const float ArrowH = 20.0f * S;
		const float TrackTotalH = MaxVisible * CardH + (MaxVisible - 1) * CardGap;
		const float UpY = CardsStartY;
		const float DownY = CardsStartY + TrackTotalH - ArrowH;
		const bool bCanScrollUp = HUD->DialogueScrollOffset > 0;
		const bool bCanScrollDown = HUD->DialogueScrollOffset < MaxScrollOffset;

		DialogueScrollUpButton->SetVisibility(ESlateVisibility::Visible);
		DialogueScrollDownButton->SetVisibility(ESlateVisibility::Visible);
		SetSlotPosSize(DialogueScrollUpButton, FVector2D(TrackX, UpY), FVector2D(ScrollBarW, ArrowH));
		SetSlotPosSize(DialogueScrollDownButton, FVector2D(TrackX, DownY), FVector2D(ScrollBarW, ArrowH));
		SetTextColor(DialogueScrollUpText, bCanScrollUp ? CWUITheme::GoldTitle : CWUITheme::TextMuted);
		SetTextColor(DialogueScrollDownText, bCanScrollDown ? CWUITheme::GoldTitle : CWUITheme::TextMuted);
		SetFontSize(DialogueScrollUpText, 11.0f * S);
		SetFontSize(DialogueScrollDownText, 11.0f * S);

		DialogueScrollHint->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		DialogueScrollHint->SetText(FText::FromString(FString::Printf(
			TEXT("滚轮 / ▲▼ 查看更多 (%d/%d)"), HUD->DialogueScrollOffset + 1, MaxScrollOffset + 1)));
		SetSlotPosSize(DialogueScrollHint,
			FVector2D(-28.0f * S, CardsStartY + TrackTotalH + 2.0f * S),
			FVector2D(220.0f * S, 20.0f * S));
		SetFontSize(DialogueScrollHint, 10.0f * S);
	}
	else
	{
		DialogueScrollUpButton->SetVisibility(ESlateVisibility::Collapsed);
		DialogueScrollDownButton->SetVisibility(ESlateVisibility::Collapsed);
		DialogueScrollHint->SetVisibility(ESlateVisibility::Collapsed);
	}

	DialogueSpeechButton->SetVisibility(bShowHistory
		? ESlateVisibility::Collapsed : ESlateVisibility::Visible);

	DialogueHistoryPanel->SetVisibility(bShowHistory
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (bShowHistory)
	{
		const float HistH = FMath::Max(80.0f * S, ContentH - 2.0f * S);
		SetSlotPosSize(DialogueHistoryPanel, FVector2D::ZeroVector, FVector2D(ContentW, HistH));
		SetSlotPosSize(DialogueHistoryTopLine, FVector2D::ZeroVector, FVector2D(0.0f, 1.2f * S));
		DialogueHistoryTitle->SetText(FText::FromString(
			TEXT("对话记录时间线（供回溯查证，再次点击右上角「记录」或按 [Esc] 返回）")));
		SetFontSize(DialogueHistoryTitle, 12.0f * S);
		SetSlotPosSize(DialogueHistoryTitle, FVector2D(14.0f * S, 8.0f * S),
			FVector2D(FMath::Max(200.0f * S, ContentW - 100.0f * S), 20.0f * S));

		DialogueHistoryUpButton->SetVisibility(ESlateVisibility::Visible);
		DialogueHistoryDownButton->SetVisibility(ESlateVisibility::Visible);
		SetSlotPosSize(DialogueHistoryUpButton,
			FVector2D(-72.0f * S, 6.0f * S), FVector2D(30.0f * S, 24.0f * S));
		SetSlotPosSize(DialogueHistoryDownButton,
			FVector2D(-36.0f * S, 6.0f * S), FVector2D(30.0f * S, 24.0f * S));
		SetFontSize(DialogueHistoryUpText, 11.0f * S);
		SetFontSize(DialogueHistoryDownText, 11.0f * S);

		const int32 MaxHistShow = DialogueHistoryRows.Num();
		const int32 MaxHistOffset = FMath::Max(0, ActiveHistory.Num() - MaxHistShow);
		HUD->DialogueHistoryScrollOffset = FMath::Clamp(
			HUD->DialogueHistoryScrollOffset, 0, MaxHistOffset);
		const bool bCanScrollHistUp = HUD->DialogueHistoryScrollOffset > 0;
		const bool bCanScrollHistDown = HUD->DialogueHistoryScrollOffset < MaxHistOffset;
		SetTextColor(DialogueHistoryUpText,
			bCanScrollHistUp ? CWUITheme::GoldTitle : CWUITheme::TextMuted);
		SetTextColor(DialogueHistoryDownText,
			bCanScrollHistDown ? CWUITheme::GoldTitle : CWUITheme::TextMuted);

		DialogueHistoryEmpty->SetVisibility(ActiveHistory.Num() == 0
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		SetSlotPosSize(DialogueHistoryEmpty, FVector2D(16.0f * S, 50.0f * S),
			FVector2D(FMath::Max(160.0f * S, ContentW - 32.0f * S), 20.0f * S));
		SetFontSize(DialogueHistoryEmpty, 13.0f * S);

		float RowY = 38.0f * S;
		const float MaxRowY = HistH - 6.0f * S;
		for (int32 RowIndex = 0; RowIndex < DialogueHistoryRows.Num(); ++RowIndex)
		{
			FDialogueHistoryRowWidgets& Row = DialogueHistoryRows[RowIndex];
			const int32 EntryIndex = HUD->DialogueHistoryScrollOffset + RowIndex;
			if (!ActiveHistory.IsValidIndex(EntryIndex) || RowY >= MaxRowY)
			{
				Row.Root->SetVisibility(ESlateVisibility::Collapsed);
				continue;
			}

			const FCWDialogueHistoryEntry& Entry = ActiveHistory[EntryIndex];
			const float LineFont = 12.0f * S;
			const float LineW = FMath::Max(80.0f * S, ContentW - 188.0f * S);
			const int32 LineCount = FMath::Max(1,
				EstimateWrappedLines(Entry.LineText, LineW, LineFont));
			const float RowH = FMath::Max(28.0f * S, LineCount * 20.0f * S + 8.0f * S);
			if (RowY + RowH > MaxRowY && RowIndex > 0)
			{
				Row.Root->SetVisibility(ESlateVisibility::Collapsed);
				continue;
			}

			Row.Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			SetSlotPosSize(Row.Root, FVector2D(0.0f, RowY), FVector2D(0.0f, RowH));

			const FLinearColor SpeakerCol = Entry.bIsPlayerLine
				? FLinearColor(0.98f, 0.84f, 0.38f)
				: FLinearColor(0.55f, 0.85f, 0.98f);
			const FLinearColor LineCol = Entry.bIsPlayerLine
				? FLinearColor(0.96f, 0.93f, 0.84f)
				: FLinearColor(0.88f, 0.91f, 0.96f);
			Row.Speaker->SetText(FText::FromString(FString::Printf(TEXT("[%s]"), *Entry.SpeakerName)));
			SetTextColor(Row.Speaker, SpeakerCol);
			SetFontSize(Row.Speaker, 11.0f * S);
			SetSlotPosSize(Row.Speaker, FVector2D(16.0f * S, 0.0f), FVector2D(148.0f * S, 20.0f * S));

			Row.Line->SetText(FText::FromString(Entry.LineText));
			SetTextColor(Row.Line, LineCol);
			SetFontSize(Row.Line, LineFont);
			SetSlotPosSize(Row.Line, FVector2D(168.0f * S, 0.0f),
				FVector2D(20.0f * S, RowH - 4.0f * S));

			SetSlotPosSize(Row.Divider, FVector2D(16.0f * S, RowH - 1.0f * S),
				FVector2D(16.0f * S, 1.0f * S));
			RowY += RowH;
		}
	}

	LastDialogueSpeaker = DisplayTitle;
	LastDialogueSubtitle = SubtitleStr;
	LastDialogueBodyPreview = BodyText.Left(120);
	LastDialogueChoiceCount = TotalChoices;
	LastDialogueVisibleChoiceCount = VisibleCount;
	LastDialogueHistoryCount = ActiveHistory.Num();
	bLastDialogueSceneMode = bSceneMode;
	bLastDialogueHistoryOpen = HUD->bShowDialogueHistory;
	bLastDialogueTypewriterComplete = HUD->bDialogueTypewriterComplete;
	LastDialogueScale = S;
}

void UCWHUDRootWidget::RefreshLooting(ACWHUD* HUD, float ViewW, float ViewH,
	bool bOpen, bool bUMGActive, float S)
{
	if (!HUD || !LootPanel || !LootScrim)
	{
		return;
	}

	const bool bShow = bOpen && bUMGActive;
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

	FName ContainerID;
	FString HeaderTitle;
	FString EmptyMsg;
	bool bIsInteractable = false;
	if (!UCWHUDLootingOverlay::GetLootingTargetInfo(HUD, ContainerID, HeaderTitle, EmptyMsg, bIsInteractable))
	{
		LootPanel->SetVisibility(ESlateVisibility::Collapsed);
		LootScrim->SetVisibility(ESlateVisibility::Collapsed);
		bLastLootVisible = false;
		bLastLootUMGActive = false;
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
	LootTitle->SetText(FText::FromString(HeaderTitle));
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

	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	const FCWItemStackContainer* Container = (GM && GM->WorldState) ? GM->WorldState->FindContainer(ContainerID) : nullptr;

	TArray<int32> ValidIndices;
	if (Container)
	{
		for (int32 StackIndex = 0; StackIndex < Container->Stacks.Num(); ++StackIndex)
		{
			if (Container->Stacks[StackIndex].Count > 0)
			{
				ValidIndices.Add(StackIndex);
			}
		}
	}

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
		const int32 SourceIndex = ValidIndices.IsValidIndex(RowIndex) ? ValidIndices[RowIndex] : INDEX_NONE;
		const bool bValid = SourceIndex != INDEX_NONE && (ItemY + RowH <= MaxItemY);
		Row.Button->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bValid)
		{
			Row.SourceIndex = INDEX_NONE;
			continue;
		}

		const FCWItemStack& Stack = Container->Stacks[SourceIndex];
		Row.SourceIndex = SourceIndex;
		++VisibleItems;

		SetSlotPosSize(Row.Button, FVector2D(RowX, ItemY), FVector2D(RowW, RowH));
		SetSlotPosSize(Row.Canvas, FVector2D::ZeroVector, FVector2D(RowW, RowH));
		SetSlotPosSize(Row.Icon, FVector2D(12.0f * S, 8.0f * S), FVector2D(28.0f * S, 28.0f * S));

		const bool bHasIcon = ApplyTextureOrTint(Row.Icon, CWUIKitMap::ItemIcon(Stack.ItemID), CWUITheme::TextSecondary);
		Row.Icon->SetVisibility(bHasIcon ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

		FString NameLabel = FString::Printf(TEXT("%s  x%d"),
			*FCWItemUtils::GetItemDisplayName(Stack.ItemID).ToString(), Stack.Count);
		if (Stack.bIsStolen)
		{
			NameLabel += TEXT("  [敏感/赃物]");
		}
		Row.Name->SetText(FText::FromString(NameLabel));
		SetTextColor(Row.Name, Stack.bIsStolen ? CWUITheme::VitalDanger : CWUITheme::TextPrimary);
		SetFontSize(Row.Name, 14.0f * S);
		SetSlotPosSize(Row.Name, FVector2D((bHasIcon ? 48.0f : 14.0f) * S, 11.0f * S),
			FVector2D(FMath::Max(100.0f * S, RowW - 320.0f * S), 22.0f * S));

		Row.Detail->SetText(FText::FromString(FString::Printf(TEXT("%.1f kg  ·  %d 币"),
			Stack.UnitWeight * Stack.Count, Stack.UnitValue * Stack.Count)));
		SetFontSize(Row.Detail, 11.0f * S);
		SetSlotPosSize(Row.Detail, FVector2D(RowW - 260.0f * S, 12.0f * S),
			FVector2D(160.0f * S, 20.0f * S));

		Row.Action->SetText(FText::FromString(TEXT("拾取")));
		SetFontSize(Row.Action, 12.0f * S);
		SetSlotPosSize(Row.Action, FVector2D(RowW - 84.0f * S, 12.0f * S),
			FVector2D(70.0f * S, 20.0f * S));

		ItemY += RowH + RowGap;
	}

	LootEmpty->SetVisibility(VisibleItems == 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SetSlotPosSize(LootEmpty, FVector2D(L.ContentX + 20.0f * S, L.ContentY + 30.0f * S),
		FVector2D(FMath::Max(180.0f * S, L.ContentW - 40.0f * S), 24.0f * S));
	LootEmpty->SetText(FText::FromString(EmptyMsg));

	const float TakeAllY = L.ContentY + L.ContentH + 8.0f * S;
	SetSlotPosSize(LootTakeAllButton, FVector2D(L.ContentX, TakeAllY), FVector2D(166.0f * S, 32.0f * S));
	SetSlotPosSize(LootFooter, FVector2D(L.ContentX + 184.0f * S, TakeAllY + 8.0f * S),
		FVector2D(FMath::Max(160.0f * S, L.ContentW - 184.0f * S), 20.0f * S));

	LastLootTitle = HeaderTitle;
	LastLootEmpty = EmptyMsg;
	LastLootItemCount = ValidIndices.Num();
	LastLootVisibleItemCount = VisibleItems;
}

void UCWHUDRootWidget::RefreshPickpocketing(ACWHUD* HUD, float ViewW, float ViewH,
	bool bOpen, bool bUMGActive, float S)
{
	if (!HUD || !PickpocketPanel || !PickpocketScrim)
	{
		return;
	}

	const bool bShow = bOpen && bUMGActive && HUD->CurrentPickpocketNPC && !HUD->CurrentPickpocketNPC->IsDead();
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

	ACWNPCCharacter* NPC = HUD->CurrentPickpocketNPC;
	const float ModalW = FMath::Max(360.0f * S, FMath::Min(660.0f * S, ViewW - 72.0f * S));
	const float ModalH = FMath::Max(300.0f * S, FMath::Min(520.0f * S, ViewH - 32.0f * S));
	SetSlotPosSize(PickpocketPanel, FVector2D::ZeroVector, FVector2D(ModalW, ModalH));

	const FCWModalChromeLayout L = FCWModalChromeLayout::Build(
		0.0f, 0.0f, ModalW, ModalH, 46.0f, 58.0f, 22.0f, 38.0f, S);

	SetSlotPosSize(PickpocketHeaderBg, FVector2D(L.BannerX, L.BannerY), FVector2D(L.BannerW, L.BannerH));
	const FString HeaderTitle = FString::Printf(TEXT("顺手牵羊 · %s"), *NPC->DisplayName.ToString());
	PickpocketTitle->SetText(FText::FromString(HeaderTitle));
	SetFontSize(PickpocketTitle, 18.0f * S);
	SetSlotPosSize(PickpocketTitle, FVector2D(L.HeaderLeftX, L.BannerY + 11.0f * S),
		FVector2D(FMath::Min(380.0f * S, L.BannerW - 150.0f * S), 28.0f * S));

	const float CloseW = 112.0f * S;
	const float CloseH = 28.0f * S;
	const float CloseX = L.HeaderRightX - CloseW;
	const float CloseY = L.BannerY + (L.BannerH - CloseH) * 0.5f;
	SetSlotPosSize(PickpocketCloseButton, FVector2D(CloseX, CloseY), FVector2D(CloseW, CloseH));
	SetFontSize(PickpocketCloseButtonText, 12.0f * S);

	APlayerController* PC = HUD->GetOwningPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	const int32 PlayerAGI = PlayerChar && PlayerChar->SpecialStats ? PlayerChar->SpecialStats->Agility : 5;
	const int32 PlayerSleight = PlayerChar && PlayerChar->SpecialStats ? PlayerChar->SpecialStats->GetSleight() : 15;
	const int32 TargetPER = NPC->SpecialStats ? NPC->SpecialStats->Perception : 5;
	const int32 TargetOBS = NPC->SpecialStats ? NPC->SpecialStats->GetObservation() : 10;

	SetSlotPosSize(PickpocketStatsBg, FVector2D(L.ContentX, L.ContentY), FVector2D(L.ContentW, 30.0f * S));
	PickpocketStatsText->SetText(FText::FromString(FString::Printf(
		TEXT("敏捷 %d · 巧手 %d   对阵   感知 %d · 警觉 %d"),
		PlayerAGI, PlayerSleight, TargetPER, TargetOBS)));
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
	SetTextColor(PickpocketStealTabText, !HUD->bPickpocketPlantTab ? CWUITheme::GoldTitle : CWUITheme::TextSecondary);
	SetTextColor(PickpocketPlantTabText, HUD->bPickpocketPlantTab ? CWUITheme::GoldTitle : CWUITheme::TextSecondary);

	const float ListY = TabY + TabH + 8.0f * S;
	const float ListH = FMath::Max(100.0f * S, (L.ContentY + L.ContentH) - ListY);
	SetSlotPosSize(PickpocketListBg, FVector2D(L.ContentX, ListY), FVector2D(L.ContentW, ListH));

	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	const FName PocketID = NPC->GetPocketContainerID();
	const FCWItemStackContainer* PocketCont = (GM && GM->WorldState) ? GM->WorldState->FindContainer(PocketID) : nullptr;
	const FCWItemStackContainer* PlayerInv = (GM && GM->WorldState)
		? GM->WorldState->FindContainer(FName(TEXT("Player_Inventory"))) : nullptr;

	TArray<int32> StealIndices;
	if (PocketCont)
	{
		for (int32 StackIndex = 0; StackIndex < PocketCont->Stacks.Num(); ++StackIndex)
		{
			if (PocketCont->Stacks[StackIndex].Count > 0)
			{
				StealIndices.Add(StackIndex);
			}
		}
	}

	TArray<int32> PlantIndices;
	if (PlayerInv)
	{
		for (int32 StackIndex = 0; StackIndex < PlayerInv->Stacks.Num(); ++StackIndex)
		{
			const FCWItemStack& Stack = PlayerInv->Stacks[StackIndex];
			if (Stack.Count > 0 && Stack.bCanPlant)
			{
				PlantIndices.Add(StackIndex);
			}
		}
	}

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
		const int32 SourceIndex = (HUD->bPickpocketPlantTab || !StealIndices.IsValidIndex(RowIndex))
			? INDEX_NONE : StealIndices[RowIndex];
		const bool bValid = SourceIndex != INDEX_NONE && (ItemY + RowH <= MaxRowY);
		Row.Button->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		Row.SourceIndex = bValid ? SourceIndex : INDEX_NONE;
		if (!bValid)
		{
			continue;
		}

		const FCWItemStack& Stack = PocketCont->Stacks[SourceIndex];
		++VisibleSteals;
		SetSlotPosSize(Row.Button, FVector2D(RowX, ItemY), FVector2D(RowW, RowH));
		SetSlotPosSize(Row.Canvas, FVector2D::ZeroVector, FVector2D(RowW, RowH));
		SetSlotPosSize(Row.Icon, FVector2D(12.0f * S, 9.0f * S), FVector2D(28.0f * S, 28.0f * S));

		const bool bHasIcon = ApplyTextureOrTint(Row.Icon, CWUIKitMap::ItemIcon(Stack.ItemID), CWUITheme::TextSecondary);
		Row.Icon->SetVisibility(bHasIcon ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

		Row.Name->SetText(FText::FromString(FString::Printf(TEXT("%s  x%d"),
			*FCWItemUtils::GetItemDisplayName(Stack.ItemID).ToString(), Stack.Count)));
		SetTextColor(Row.Name, CWUITheme::TextPrimary);
		SetFontSize(Row.Name, 14.0f * S);
		SetSlotPosSize(Row.Name, FVector2D((bHasIcon ? 48.0f : 14.0f) * S, 12.0f * S),
			FVector2D(FMath::Max(100.0f * S, RowW - 380.0f * S), 22.0f * S));

		const float StackWeight = Stack.UnitWeight * Stack.Count;
		const int32 StackValue = Stack.UnitValue * Stack.Count;
		Row.Detail->SetText(FText::FromString(FString::Printf(TEXT("%.1f kg  ·  %d 币"), StackWeight, StackValue)));
		SetFontSize(Row.Detail, 11.0f * S);
		SetSlotPosSize(Row.Detail, FVector2D(RowW - 330.0f * S, 13.0f * S),
			FVector2D(180.0f * S, 20.0f * S));

		const float Chance = UCWSpecialStatsComponent::EvaluatePickpocketSuccessChance(
			PlayerSleight, PlayerAGI, TargetPER, TargetOBS, StackWeight, StackValue);
		FLinearColor ChanceColor = CWUITheme::VitalAP;
		if (Chance < 50.0f)
		{
			ChanceColor = CWUITheme::VitalDanger;
		}
		else if (Chance < 75.0f)
		{
			ChanceColor = CWUITheme::GoldTitle;
		}
		Row.Action->SetText(FText::FromString(FString::Printf(TEXT("窃取 %.0f%%"), Chance)));
		SetTextColor(Row.Action, ChanceColor);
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
		const int32 SourceIndex = (!HUD->bPickpocketPlantTab || !PlantIndices.IsValidIndex(RowIndex))
			? INDEX_NONE : PlantIndices[RowIndex];
		const bool bValid = SourceIndex != INDEX_NONE && (PlantItemY + RowH <= MaxRowY);
		Row.Button->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		Row.SourceIndex = bValid ? SourceIndex : INDEX_NONE;
		if (!bValid)
		{
			continue;
		}

		const FCWItemStack& Stack = PlayerInv->Stacks[SourceIndex];
		++VisiblePlants;
		SetSlotPosSize(Row.Button, FVector2D(RowX, PlantItemY), FVector2D(RowW, RowH));
		SetSlotPosSize(Row.Canvas, FVector2D::ZeroVector, FVector2D(RowW, RowH));
		SetSlotPosSize(Row.Icon, FVector2D(12.0f * S, 9.0f * S), FVector2D(28.0f * S, 28.0f * S));

		const bool bHasIcon = ApplyTextureOrTint(Row.Icon, CWUIKitMap::ItemIcon(Stack.ItemID), CWUITheme::TextSecondary);
		Row.Icon->SetVisibility(bHasIcon ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

		Row.Name->SetText(FText::FromString(FCWItemUtils::GetItemDisplayName(Stack.ItemID).ToString()));
		SetTextColor(Row.Name, CWUITheme::TextPrimary);
		SetFontSize(Row.Name, 14.0f * S);
		SetSlotPosSize(Row.Name, FVector2D((bHasIcon ? 48.0f : 14.0f) * S, 12.0f * S),
			FVector2D(FMath::Max(100.0f * S, RowW - 260.0f * S), 22.0f * S));

		Row.Detail->SetText(FText::FromString(FString::Printf(TEXT("x%d  ·  %.1f kg"),
			Stack.Count, Stack.UnitWeight * Stack.Count)));
		SetFontSize(Row.Detail, 11.0f * S);
		SetSlotPosSize(Row.Detail, FVector2D(RowW - 250.0f * S, 13.0f * S),
			FVector2D(150.0f * S, 20.0f * S));

		Row.Action->SetText(FText::FromString(TEXT("暗中塞入")));
		SetTextColor(Row.Action, CWUITheme::VitalAP);
		SetFontSize(Row.Action, 12.0f * S);
		SetSlotPosSize(Row.Action, FVector2D(RowW - 128.0f * S, 12.0f * S),
			FVector2D(114.0f * S, 20.0f * S));

		PlantItemY += RowH + RowGap;
	}

	const bool bPlantTab = HUD->bPickpocketPlantTab;
	PickpocketEmpty->SetVisibility(((bPlantTab ? VisiblePlants : VisibleSteals) == 0)
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	PickpocketEmpty->SetText(FText::FromString(bPlantTab
		? TEXT("背包内暂无可塞入他人兜里的密匣、文书等栽赃物品。")
		: TEXT("目标随身口袋空空如也。")));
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
	PickpocketFooter->SetText(FText::FromString(bPlantTab
		? TEXT("点击物品行将物证栽赃入目标口袋  ·  [Esc] 收手退出")
		: TEXT("点击物品行下手窃取  ·  [Esc] 收手退出")));

	LastPickpocketTitle = HeaderTitle;
	LastPickpocketStealCount = StealIndices.Num();
	LastPickpocketVisibleStealCount = VisibleSteals;
	LastPickpocketPlantCount = PlantIndices.Num();
	bLastPickpocketPlantTab = bPlantTab;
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

void UCWHUDRootWidget::RefreshInventory(ACWHUD* HUD, float ViewW, float ViewH,
	bool bOpen, bool bUMGActive, bool bDocumentOpen, float S)
{
	if (!HUD || !InventoryPanel || !InventoryScrim)
	{
		return;
	}

	const bool bShow = bOpen && bUMGActive && !bDocumentOpen;
	bLastInventoryVisible = bShow;
	bLastInventoryUMGActive = bShow;
	InventoryScrim->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	InventoryPanel->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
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

	APlayerController* PC = HUD->GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	UCWSpecialStatsComponent* Stats = Pawn ? Pawn->FindComponentByClass<UCWSpecialStatsComponent>() : nullptr;
	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	const UCWWorldState* WS = GM ? GM->WorldState : nullptr;
	const FCWItemStackContainer* Inv = WS ? WS->FindContainer(FName(TEXT("Player_Inventory"))) : nullptr;
	if (Stats && Inv)
	{
		Stats->RecalculateCarryWeight(Inv->Stacks);
	}

	const float CurW = Stats ? Stats->CurrentCarryWeight : 0.0f;
	const float MaxW = Stats ? Stats->GetMaxCarryWeight() : 150.0f;
	const bool bOver = Stats ? Stats->IsOverencumbered() : false;
	const int32 CoinsCount = WS ? WS->GetItemCount(FName(TEXT("Player_Inventory")), FName(TEXT("Item_PlayerCoins"))) : 0;
	InventoryWealthText->SetText(FText::FromString(FString::Printf(
		TEXT("银币 %d   ·   负重 %.1f / %.1f kg%s"),
		CoinsCount, CurW, MaxW, bOver ? TEXT(" (已超重!)") : TEXT(""))));
	SetTextColor(InventoryWealthText, bOver ? CWUITheme::VitalDanger : CWUITheme::GoldTitle);
	SetFontSize(InventoryWealthText, 10.0f * S);
	SetSlotPosSize(InventoryWealthText, FVector2D(CloseX - 412.0f * S, TabY), FVector2D(400.0f * S, TabH));

	const float FilterY = L.ContentY;
	const float FilterH = 26.0f * S;
	const float FilterW = 108.0f * S;
	const float FilterGap = 8.0f * S;
	SetSlotPosSize(InventoryFilterBg, FVector2D(L.ContentX, FilterY),
		FVector2D(FMath::Min(L.ContentW, FilterW * 5.0f + FilterGap * 4.0f), FilterH));
	const bool bFilterChanged = (LastInventoryCategoryFilter != HUD->InventoryCategoryFilter);
	for (int32 FilterIndex = 0; FilterIndex < InventoryFilterButtons.Num(); ++FilterIndex)
	{
		const bool bSelected = (HUD->InventoryCategoryFilter == FilterIndex);
		const float FilterX = L.ContentX + FilterIndex * (FilterW + FilterGap);
		SetSlotPosSize(InventoryFilterButtons[FilterIndex], FVector2D(FilterX, FilterY),
			FVector2D(FilterW, FilterH));
		SetFontSize(InventoryFilterTexts[FilterIndex], 10.0f * S);
		SetTextColor(InventoryFilterTexts[FilterIndex],
			bSelected ? CWUITheme::GoldTitle : CWUITheme::TextSecondary);
		if (bFilterChanged && InventoryFilterButtons[FilterIndex])
		{
			FButtonStyle Style = InventoryFilterButtons[FilterIndex]->GetStyle();
			const FName NormalId = bSelected ? FName(TEXT("UI_Tab_FilterSelected")) : FName(TEXT("UI_Tab_NavInactive"));
			const FLinearColor FallbackNormal = bSelected
				? FLinearColor(0.32f, 0.25f, 0.12f, 0.95f) : FLinearColor(0.06f, 0.08f, 0.12f, 0.90f);
			Style.SetNormal(MakeAssetBrush(NormalId, FallbackNormal, true, CWUITheme::SpriteNormal, BtnMaxCornerPxOverride));
			Style.SetHovered(MakeAssetBrush(TEXT("UI_Tab_FilterSelected"),
				FLinearColor(0.38f, 0.30f, 0.14f, 0.95f), true, CWUITheme::SpriteHover, BtnMaxCornerPxOverride));
			Style.SetPressed(MakeAssetBrush(TEXT("UI_Tab_FilterSelected"),
				FLinearColor(0.38f, 0.30f, 0.14f, 0.95f), true, CWUITheme::SpriteHover, BtnMaxCornerPxOverride));
			InventoryFilterButtons[FilterIndex]->SetStyle(Style);
		}
	}
	LastInventoryCategoryFilter = HUD->InventoryCategoryFilter;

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

	TArray<int32> FilteredIndices;
	if (Inv)
	{
		for (int32 StackIndex = 0; StackIndex < Inv->Stacks.Num(); ++StackIndex)
		{
			if (Inv->Stacks[StackIndex].Count <= 0)
			{
				continue;
			}
			const FCWItemMetadata Meta = FCWItemUtils::GetItemMetadata(Inv->Stacks[StackIndex].ItemID);
			if (HUD->InventoryCategoryFilter == 0 ||
				(HUD->InventoryCategoryFilter == 1 && Meta.Category == ECWItemCategory::Consumable) ||
				(HUD->InventoryCategoryFilter == 2 && Meta.Category == ECWItemCategory::Document) ||
				(HUD->InventoryCategoryFilter == 3 && Meta.Category == ECWItemCategory::Evidence) ||
				(HUD->InventoryCategoryFilter == 4 && Meta.Category == ECWItemCategory::Misc))
			{
				FilteredIndices.Add(StackIndex);
			}
		}
	}

	if (FilteredIndices.Num() > 0 && !FilteredIndices.Contains(HUD->SelectedInventorySlotIndex))
	{
		HUD->SelectedInventorySlotIndex = FilteredIndices[0];
	}
	else if (FilteredIndices.Num() == 0)
	{
		HUD->SelectedInventorySlotIndex = INDEX_NONE;
	}

	auto GetRarityColor = [](ECWItemRarity Rarity) -> FLinearColor
	{
		switch (Rarity)
		{
		case ECWItemRarity::KeyItem:  return FLinearColor(0.80f, 0.63f, 0.28f, 1.0f);
		case ECWItemRarity::Rare:     return FLinearColor(0.30f, 0.56f, 0.74f, 1.0f);
		case ECWItemRarity::Uncommon: return FLinearColor(0.24f, 0.58f, 0.38f, 1.0f);
		default:                      return CWUITheme::TextPrimary;
		}
	};

	auto GetRarityLabel = [](ECWItemRarity Rarity) -> const TCHAR*
	{
		switch (Rarity)
		{
		case ECWItemRarity::KeyItem:  return TEXT("关键要物");
		case ECWItemRarity::Rare:     return TEXT("珍稀物事");
		case ECWItemRarity::Uncommon: return TEXT("精良物件");
		default:                      return TEXT("寻常杂物");
		}
	};

	auto GetCategoryLabel = [](ECWItemCategory Category) -> const TCHAR*
	{
		switch (Category)
		{
		case ECWItemCategory::Consumable: return TEXT("药剂与补给");
		case ECWItemCategory::Document:   return TEXT("文书与密信");
		case ECWItemCategory::Evidence:   return TEXT("物证与钥匙");
		default:                          return TEXT("财货与器具");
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
		const int32 Col = SlotIndex % 5;
		const int32 Row = SlotIndex / 5;
		const float SX = GridOriginX + Col * (SlotW + SlotGapX);
		const float SY = GridOriginY + Row * (SlotH + SlotGapY);
		const int32 BackingIndex = FilteredIndices.IsValidIndex(SlotIndex) ? FilteredIndices[SlotIndex] : INDEX_NONE;
		const bool bValid = BackingIndex != INDEX_NONE && Inv && Inv->Stacks.IsValidIndex(BackingIndex);
		SlotWidgets.SourceIndex = bValid ? BackingIndex : INDEX_NONE;
		SlotWidgets.Button->SetVisibility(bValid ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bValid)
		{
			continue;
		}

		++VisibleSlots;
		const FCWItemStack& Stack = Inv->Stacks[BackingIndex];
		const FCWItemMetadata Meta = FCWItemUtils::GetItemMetadata(Stack.ItemID);
		const bool bSelected = HUD->SelectedInventorySlotIndex == BackingIndex;
		const FLinearColor RarityColor = GetRarityColor(Meta.Rarity);

		SetSlotPosSize(SlotWidgets.Button, FVector2D(SX, SY), FVector2D(SlotW, SlotH));
		SlotWidgets.Button->SetBackgroundColor(bSelected
			? FLinearColor(1.0f, 0.92f, 0.68f, 1.0f)
			: FLinearColor::White);
		SetSlotPosSize(SlotWidgets.Canvas, FVector2D::ZeroVector, FVector2D(SlotW, SlotH));

		const float IconSize = FMath::Max(26.0f * S, FMath::Min(50.0f * S, SlotH * 0.55f));
		SetSlotPosSize(SlotWidgets.Icon, FVector2D(0.0f, 8.0f * S), FVector2D(IconSize, IconSize));
		const bool bHasIcon = ApplyTextureOrTint(SlotWidgets.Icon, CWUIKitMap::ItemIcon(Stack.ItemID),
			Meta.IconColor);
		SlotWidgets.Icon->SetVisibility(bHasIcon ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

		SlotWidgets.Name->SetText(FText::FromString(Meta.DisplayName.ToString()));
		SetTextColor(SlotWidgets.Name, bSelected ? CWUITheme::GoldTitle : CWUITheme::TextPrimary);
		SetFontSize(SlotWidgets.Name, 9.0f * S);
		SetSlotPosSize(SlotWidgets.Name, FVector2D(6.0f * S, SlotH - 28.0f * S),
			FVector2D(SlotW - 12.0f * S, 20.0f * S));

		SlotWidgets.Count->SetVisibility(Stack.Count > 1
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		SlotWidgets.Count->SetText(FText::FromString(FString::Printf(TEXT("×%d"), Stack.Count)));
		SetFontSize(SlotWidgets.Count, 8.0f * S);
		SetSlotPosSize(SlotWidgets.Count, FVector2D(-6.0f * S, SlotH - 27.0f * S),
			FVector2D(44.0f * S, 16.0f * S));

		SlotWidgets.Stolen->SetVisibility(Stack.bIsStolen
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

	bool bHasSelection = false;
	if (Inv && Inv->Stacks.IsValidIndex(HUD->SelectedInventorySlotIndex))
	{
		const FCWItemStack& SelectedStack = Inv->Stacks[HUD->SelectedInventorySlotIndex];
		const FCWItemMetadata SelectedMeta = FCWItemUtils::GetItemMetadata(SelectedStack.ItemID);
		const FLinearColor SelectedRarityColor = GetRarityColor(SelectedMeta.Rarity);
		bHasSelection = true;

		const bool bHasIcon = ApplyTextureOrTint(InventoryInspectorIcon,
			CWUIKitMap::ItemIcon(SelectedStack.ItemID), SelectedMeta.IconColor);
		InventoryInspectorIcon->SetVisibility(bHasIcon
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		InventoryInspectorName->SetText(FText::FromString(SelectedMeta.DisplayName.ToString()));
		SetTextColor(InventoryInspectorName, SelectedRarityColor);
		SetFontSize(InventoryInspectorName, 15.0f * S);
		InventoryInspectorMeta->SetText(FText::FromString(FString::Printf(TEXT("%s  ·  %s"),
			GetRarityLabel(SelectedMeta.Rarity), GetCategoryLabel(SelectedMeta.Category))));
		SetFontSize(InventoryInspectorMeta, 10.0f * S);
		InventoryInspectorStolen->SetVisibility(SelectedStack.bIsStolen
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		InventoryInspectorStolen->SetText(FText::FromString(FString::Printf(
			TEXT("⚠ 赃物（原主: %s）"), *SelectedStack.OriginalOwnerID.ToString())));
		SetFontSize(InventoryInspectorStolen, 9.0f * S);

		const bool bTinyWeight = SelectedStack.UnitWeight > 0.0f && SelectedStack.UnitWeight < 0.1f;
		const FString UnitWeightStr = bTinyWeight
			? FString::Printf(TEXT("%.2f kg"), SelectedStack.UnitWeight)
			: FString::Printf(TEXT("%.1f kg"), SelectedStack.UnitWeight);
		InventoryInspectorStats->SetText(FText::FromString(FString::Printf(
			TEXT("持有数量    %d 件\n单件重量    %s\n堆叠总重    %.2f kg\n估值单价    %d 枚\n总估值      %d 枚\n可交涉筹码  %s"),
			SelectedStack.Count, *UnitWeightStr,
			SelectedStack.UnitWeight * SelectedStack.Count,
			SelectedStack.UnitValue, SelectedStack.UnitValue * SelectedStack.Count,
			SelectedMeta.Category == ECWItemCategory::Consumable ? TEXT("常规补给") : TEXT("是"))));
		InventoryInspectorDescriptionTitle->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		InventoryInspectorDescription->SetText(SelectedMeta.Description);

		InventoryUseButton->SetVisibility(SelectedMeta.bUsable
			? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		const TCHAR* ActionLabel = SelectedMeta.bReadable ? TEXT("研读全文")
			: (SelectedStack.ItemID == FName(TEXT("Item_SedativeVial")) ? TEXT("自主鉴毒 / 审视") : TEXT("使用 / 消耗"));
		InventoryUseButtonText->SetText(FText::FromString(ActionLabel));
		InventoryDropButton->SetVisibility(ESlateVisibility::Visible);
		LastInventorySelectedName = SelectedMeta.DisplayName.ToString();
	}
	else
	{
		const bool bHasEmptyIcon = ApplyTextureOrTint(InventoryInspectorIcon,
			TEXT("UI_Icon_EmptyPouch"), CWUITheme::TextSecondary);
		InventoryInspectorIcon->SetVisibility(bHasEmptyIcon
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		InventoryInspectorName->SetText(FText::FromString(TEXT("该分类下行囊空空如也")));
		SetTextColor(InventoryInspectorName, CWUITheme::TextSecondary);
		SetFontSize(InventoryInspectorName, 14.0f * S);
		InventoryInspectorMeta->SetText(FText::FromString(
			TEXT("在场景中对准物件按 [E] 拾取，或切换上方物品分类筛选。")));
		SetFontSize(InventoryInspectorMeta, 10.0f * S);
		InventoryInspectorStolen->SetVisibility(ESlateVisibility::Collapsed);
		InventoryInspectorStats->SetText(FText::GetEmpty());
		InventoryInspectorDescriptionTitle->SetVisibility(ESlateVisibility::Collapsed);
		InventoryInspectorDescription->SetText(FText::GetEmpty());
		InventoryUseButton->SetVisibility(ESlateVisibility::Collapsed);
		InventoryDropButton->SetVisibility(ESlateVisibility::Collapsed);
		LastInventorySelectedName.Empty();
	}

	SetFontSize(InventoryFooter, 9.0f * S);
	SetSlotPosSize(InventoryFooter, FVector2D(L.ContentX + 4.0f * S, L.FooterY),
		FVector2D(FMath::Max(160.0f * S, L.ContentW - 8.0f * S), 18.0f * S));

	(void)PC;
	(void)bHasSelection;
	LastInventoryTotalCount = Inv ? Inv->Stacks.Num() : 0;
	LastInventoryFilteredCount = FilteredIndices.Num();
	LastInventoryVisibleSlotCount = VisibleSlots;
	LastInventoryFilterIndex = HUD->InventoryCategoryFilter;
}

void UCWHUDRootWidget::RefreshDocument(ACWHUD* HUD, float ViewW, float ViewH,
	bool bOpen, bool bUMGActive, float S)
{
	if (!HUD || !DocumentPanel || !DocumentScrim)
	{
		return;
	}

	const bool bShow = bOpen && bUMGActive;
	const bool bTitleChanged = LastDocumentTitle != HUD->ActiveDocumentTitle.ToString();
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
	const FName ParchmentId = CWUIKitMap::ParchmentForTitle(HUD->ActiveDocumentTitle.ToString());
	ApplyTextureOrTint(DocumentParchment, ParchmentId, FLinearColor(0.92f, 0.87f, 0.74f, 0.95f));

	DocumentTitle->SetText(HUD->ActiveDocumentTitle);
	SetFontSize(DocumentTitle, 16.0f * S);
	SetSlotPosSize(DocumentTitle, FVector2D(28.0f * S, 20.0f * S),
		FVector2D(FMath::Max(220.0f * S, ModalW - 380.0f * S), 32.0f * S));

	UWorld* World = HUD->GetWorld();
	APlayerController* PC = HUD->GetOwningPlayerController();
	APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
	const FVector ThreatOrigin = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector::ZeroVector;
	bool bThreat = false;
	if (World)
	{
		if (UCWSpatialRegistrySubsystem* Spatial = UCWSpatialRegistrySubsystem::Get(World))
		{
			TArray<ACWNPCCharacter*> NearbyNPCs;
			Spatial->QueryNPCsInRadius(ThreatOrigin, 3000.0f, NearbyNPCs, true);
			for (ACWNPCCharacter* NPC : NearbyNPCs)
			{
				if (NPC && NPC->GetCWAIController() &&
					NPC->GetCWAIController()->GetAlertLevel() == ECWAlertLevel::Hostile)
				{
					bThreat = true;
					break;
				}
			}
		}
	}
	DocumentWarning->SetVisibility(bThreat
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SetFontSize(DocumentWarning, 10.0f * S);
	SetSlotPosSize(DocumentWarning, FVector2D(ModalW - 358.0f * S, 26.0f * S),
		FVector2D(330.0f * S, 20.0f * S));

	const float ScrollY = 68.0f * S;
	const float CloseY = ModalH - 58.0f * S;
	const float ScrollH = FMath::Max(90.0f * S, CloseY - ScrollY - 8.0f * S);
	SetSlotPosSize(DocumentScroll, FVector2D(32.0f * S, ScrollY),
		FVector2D(ModalW - 64.0f * S, ScrollH));
	DocumentBody->SetText(HUD->ActiveDocumentBody);
	SetFontSize(DocumentBody, 12.0f * S);
	if (bTitleChanged)
	{
		DocumentScroll->SetScrollOffset(0.0f);
	}

	SetSlotPosSize(DocumentCloseButton, FVector2D((ModalW - 180.0f * S) * 0.5f, CloseY),
		FVector2D(180.0f * S, 38.0f * S));
	SetFontSize(DocumentCloseButtonText, 11.0f * S);
	DocumentCloseButtonText->SetText(FText::FromString(HUD->bIsInventoryActive
		? TEXT("✕ 放回行囊 [Esc]") : TEXT("✕ 关闭阅读 [Esc]")));

	LastDocumentTitle = HUD->ActiveDocumentTitle.ToString();
	LastDocumentBodyPreview = HUD->ActiveDocumentBody.ToString().Left(160);
	bLastDocumentThreat = bThreat;
}

void UCWHUDRootWidget::RefreshCharacterSheet(ACWHUD* HUD, float ViewW, float ViewH,
	bool bOpen, bool bUMGActive, float S)
{
	if (!HUD || !CharacterSheetPanel || !CharacterSheetScrim)
	{
		return;
	}

	const bool bShow = bOpen && bUMGActive;
	bLastCharacterSheetVisible = bShow;
	bLastCharacterSheetUMGActive = bShow;
	CharacterSheetScrim->SetVisibility(bShow
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	CharacterSheetPanel->SetVisibility(bShow
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!bShow)
	{
		LastCharacterSheetName.Empty();
		LastCharacterSheetLevel = 0;
		LastCharacterSheetStatCount = 0;
		LastCharacterSheetSkillCount = 0;
		LastCharacterSheetUnassignedStatPoints = 0;
		LastCharacterSheetUnassignedSkillPoints = 0;
		LastCharacterSheetBounty = 0;
		return;
	}

	const float ModalW = FMath::Min(CWUITheme::SharedModalBaseW * S, ViewW - 32.0f * S);
	const float ModalH = FMath::Min(CWUITheme::SharedModalBaseH * S, ViewH - 32.0f * S);
	SetSlotPosSize(CharacterSheetPanel, FVector2D::ZeroVector, FVector2D(ModalW, ModalH));

	const FCWModalChromeLayout L = FCWModalChromeLayout::Build(
		0.0f, 0.0f, ModalW, ModalH, 46.0f, 24.0f, 24.0f, 44.0f, S);
	SetSlotPosSize(CharacterSheetHeaderBg, FVector2D(L.BannerX, L.BannerY),
		FVector2D(L.BannerW, L.BannerH));

	const float TabH = 28.0f * S;
	const float TabW = 150.0f * S;
	const float TabY = L.BannerY + (L.BannerH - TabH) * 0.5f;
	SetSlotPosSize(CharacterSheetActiveTabBg, FVector2D(L.HeaderLeftX, TabY),
		FVector2D(TabW, TabH));
	SetSlotPosSize(CharacterSheetActiveTabText, FVector2D(L.HeaderLeftX, TabY),
		FVector2D(TabW, TabH));
	SetFontSize(CharacterSheetActiveTabText, 11.0f * S);

	const float InvTabX = L.HeaderLeftX + TabW + 10.0f * S;
	SetSlotPosSize(CharacterSheetInventoryTabButton, FVector2D(InvTabX, TabY),
		FVector2D(TabW, TabH));
	SetFontSize(CharacterSheetInventoryTabText, 11.0f * S);

	const float CloseW = 112.0f * S;
	const float CloseX = L.HeaderRightX - CloseW;
	SetSlotPosSize(CharacterSheetCloseButton, FVector2D(CloseX, TabY),
		FVector2D(CloseW, TabH));
	SetFontSize(CharacterSheetCloseButtonText, 10.0f * S);

	APlayerController* PC = HUD->GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	UCWSpecialStatsComponent* Stats = Pawn ? Pawn->FindComponentByClass<UCWSpecialStatsComponent>() : nullptr;
	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	const UCWWorldState* WS = GM ? GM->WorldState : nullptr;
	const FCWItemStackContainer* Inv = WS ? WS->FindContainer(FName(TEXT("Player_Inventory"))) : nullptr;
	if (Stats && Inv)
	{
		Stats->RecalculateCarryWeight(Inv->Stacks);
	}
	if (!Stats)
	{
		CharacterSheetLevelText->SetVisibility(ESlateVisibility::Collapsed);
		CharacterSheetXpTrack->SetVisibility(ESlateVisibility::Collapsed);
		CharacterSheetXpFill->SetVisibility(ESlateVisibility::Collapsed);
		LastCharacterSheetName.Empty();
		LastCharacterSheetLevel = 0;
		LastCharacterSheetStatCount = 0;
		LastCharacterSheetSkillCount = 0;
		LastCharacterSheetUnassignedStatPoints = 0;
		LastCharacterSheetUnassignedSkillPoints = 0;
		LastCharacterSheetBounty = 0;
		return;
	}

	const int32 MaxXP = FMath::Max(100, Stats->CharacterLevel * 100);
	const float LevelLeft = InvTabX + TabW + 16.0f * S;
	const float LevelRight = CloseX - 16.0f * S;
	const bool bShowLevel = (LevelRight - LevelLeft) > 120.0f * S;
	CharacterSheetLevelText->SetVisibility(bShowLevel
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	CharacterSheetXpTrack->SetVisibility(bShowLevel
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	CharacterSheetXpFill->SetVisibility(bShowLevel
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (bShowLevel)
	{
		CharacterSheetLevelText->SetText(FText::FromString(FString::Printf(
			TEXT("LV.%d  流浪调查者 · 经验 %d / %d"),
			Stats->CharacterLevel, Stats->CurrentXP, MaxXP)));
		SetFontSize(CharacterSheetLevelText, 10.0f * S);
		SetSlotPosSize(CharacterSheetLevelText, FVector2D(LevelLeft, TabY + 2.0f * S),
			FVector2D(LevelRight - LevelLeft, TabH - 6.0f * S));
		const float XpRatio = FMath::Clamp(
			static_cast<float>(Stats->CurrentXP) / static_cast<float>(MaxXP), 0.0f, 1.0f);
		const float XpY = TabY + TabH - 4.0f * S;
		SetSlotPosSize(CharacterSheetXpTrack, FVector2D(LevelLeft, XpY),
			FVector2D(LevelRight - LevelLeft, 3.0f * S));
		SetSlotPosSize(CharacterSheetXpFill, FVector2D(LevelLeft, XpY),
			FVector2D((LevelRight - LevelLeft) * XpRatio, 3.0f * S));
	}

	const float BodyY = L.ContentY;
	const float ColH = L.ContentH;
	const float LeftX = L.ContentX;
	const float LeftW = FMath::Min(272.0f * S, L.ContentW * 0.28f);
	const float MidW = FMath::Min(378.0f * S, L.ContentW * 0.38f);
	const float ColGap = 12.0f * S;
	const float MidX = LeftX + LeftW + ColGap;
	const float RightX = MidX + MidW + ColGap;
	const float RightW = FMath::Max(180.0f * S, L.ContentX + L.ContentW - RightX);

	SetSlotPosSize(CharacterSheetLeftPanelBg, FVector2D(LeftX, BodyY), FVector2D(LeftW, ColH));
	const float CrestX = LeftX + 14.0f * S;
	const float CrestY = BodyY + 12.0f * S;
	const float CrestW = LeftW - 28.0f * S;
	const float CrestH = 114.0f * S;
	SetSlotPosSize(CharacterSheetCrestBg, FVector2D(CrestX, CrestY), FVector2D(CrestW, CrestH));

	const float AvatarSize = 68.0f * S;
	const float AvatarX = CrestX + 14.0f * S;
	const float AvatarY = CrestY + 26.0f * S;
	const bool bPortrait = ApplyTextureOrTint(CharacterSheetPortrait,
		CWUIKitMap::PortraitForPlayer(), FLinearColor(0.18f, 0.24f, 0.34f, 0.95f));
	CharacterSheetPortrait->SetVisibility(bPortrait
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SetSlotPosSize(CharacterSheetPortrait, FVector2D(AvatarX, AvatarY),
		FVector2D(AvatarSize, AvatarSize));
	const bool bPortraitFrame = ApplyTextureOrTint(CharacterSheetPortraitFrame,
		TEXT("CMP_PortraitFrame_256"), CWUITheme::GoldTitle);
	CharacterSheetPortraitFrame->SetVisibility(bPortraitFrame
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	SetSlotPosSize(CharacterSheetPortraitFrame, FVector2D(AvatarX - 4.0f * S, AvatarY - 4.0f * S),
		FVector2D(AvatarSize + 8.0f * S, AvatarSize + 8.0f * S));

	const float NameX = AvatarX + AvatarSize + 14.0f * S;
	const float NameW = FMath::Max(60.0f * S, CrestX + CrestW - NameX - 34.0f * S);
	CharacterSheetNameText->SetText(FText::FromString(TEXT("无名旅人")));
	SetFontSize(CharacterSheetNameText, 12.0f * S);
	SetSlotPosSize(CharacterSheetNameText, FVector2D(NameX, AvatarY + 4.0f * S),
		FVector2D(NameW, 22.0f * S));
	SetSlotPosSize(CharacterSheetFactionIcon, FVector2D(CrestX + CrestW - 30.0f * S, AvatarY + 2.0f * S),
		FVector2D(22.0f * S, 22.0f * S));
	ApplyTextureOrTint(CharacterSheetFactionIcon, TEXT("UI_Fac_Neutral"), FLinearColor::White);
	CharacterSheetClassText->SetText(FText::FromString(FString::Printf(
		TEXT("等阶: Lv.%d 调查者"), Stats->CharacterLevel)));
	SetFontSize(CharacterSheetClassText, 9.0f * S);
	SetSlotPosSize(CharacterSheetClassText, FVector2D(NameX, AvatarY + 30.0f * S),
		FVector2D(NameW, 18.0f * S));
	const int32 CoinsCount = WS ? WS->GetItemCount(FName(TEXT("Player_Inventory")),
		FName(TEXT("Item_PlayerCoins"))) : 0;
	CharacterSheetCoinsText->SetText(FText::FromString(FString::Printf(
		TEXT("随身银币: %d 枚"), CoinsCount)));
	SetFontSize(CharacterSheetCoinsText, 9.0f * S);
	SetSlotPosSize(CharacterSheetCoinsText, FVector2D(NameX, AvatarY + 50.0f * S),
		FVector2D(NameW, 18.0f * S));

	const float VitalVals[3] = {
		Stats->CurrentHealth, Stats->CurrentActionPoints, Stats->CurrentCarryWeight
	};
	const float VitalMax[3] = {
		Stats->GetMaxHealth(), Stats->GetMaxActionPoints(), Stats->GetMaxCarryWeight()
	};
	const TCHAR* VitalLabels[3] = {
		TEXT("生命值 (HP)"), TEXT("行动力 / 耐力 (AP)"), TEXT("行囊负重")
	};
	const TCHAR* VitalKeys[3] = { TEXT("HP"), TEXT("AP"), TEXT("Carry") };
	const TCHAR* VitalUnits[3] = { TEXT(""), TEXT(""), TEXT("kg") };
	const FLinearColor VitalColors[3] = {
		CWUITheme::VitalHP, CWUITheme::VitalAP,
		Stats->IsOverencumbered() ? CWUITheme::VitalDanger : CWUITheme::VitalCarry
	};

	float LeftY = CrestY + CrestH + 16.0f * S;
	for (int32 VitalIndex = 0; VitalIndex < 3; ++VitalIndex)
	{
		ApplyTextureOrTint(CharacterSheetVitalIcons[VitalIndex],
			CWUIKitMap::VitalIcon(VitalKeys[VitalIndex]), CWUITheme::TextPrimary);
		SetSlotPosSize(CharacterSheetVitalIcons[VitalIndex],
			FVector2D(CrestX, LeftY - 2.0f * S), FVector2D(15.0f * S, 15.0f * S));
		CharacterSheetVitalLabels[VitalIndex]->SetText(FText::FromString(VitalLabels[VitalIndex]));
		SetFontSize(CharacterSheetVitalLabels[VitalIndex], 9.0f * S);
		SetSlotPosSize(CharacterSheetVitalLabels[VitalIndex],
			FVector2D(CrestX + 20.0f * S, LeftY), FVector2D(CrestW - 20.0f * S, 16.0f * S));
		CharacterSheetVitalValues[VitalIndex]->SetText(FText::FromString(FString::Printf(
			TEXT("%.0f / %.0f %s"), VitalVals[VitalIndex], VitalMax[VitalIndex], VitalUnits[VitalIndex])));
		SetFontSize(CharacterSheetVitalValues[VitalIndex], 9.0f * S);
		SetSlotPosSize(CharacterSheetVitalValues[VitalIndex],
			FVector2D(CrestX, LeftY), FVector2D(CrestW, 16.0f * S));
		LeftY += 18.0f * S;

		const float Ratio = FMath::Clamp(VitalVals[VitalIndex] /
			FMath::Max(1.0f, VitalMax[VitalIndex]), 0.0f, 1.0f);
		const float VitalBarH = 12.0f * S;
		const float VitalInsetX = 4.0f * S;
		const float VitalInsetY = 2.0f * S;
		SetSlotPosSize(CharacterSheetVitalTracks[VitalIndex],
			FVector2D(CrestX, LeftY), FVector2D(CrestW, VitalBarH));
		const float InnerVitalW = FMath::Max(0.0f, CrestW - VitalInsetX * 2.0f);
		const float FillW = VitalVals[VitalIndex] > 0.0f
			? FMath::Max(4.0f * S, InnerVitalW * Ratio) : 0.0f;
		SetSlotPosSize(CharacterSheetVitalFills[VitalIndex],
			FVector2D(CrestX + VitalInsetX, LeftY + VitalInsetY),
			FVector2D(FillW, FMath::Max(2.0f * S, VitalBarH - VitalInsetY * 2.0f)));
		SetImageTint(CharacterSheetVitalFills[VitalIndex], VitalColors[VitalIndex]);
		LeftY += 20.0f * S;
	}

	LeftY += 6.0f * S;
	SetSlotPosSize(CharacterSheetCombatTitle, FVector2D(CrestX, LeftY),
		FVector2D(CrestW, 18.0f * S));
	SetFontSize(CharacterSheetCombatTitle, 9.0f * S);
	LeftY += 22.0f * S;
	CharacterSheetCombatLines[0]->SetText(FText::FromString(FString::Printf(
		TEXT("• 徒手/近战基础伤害:  %.0f"), Stats->GetMeleeDamage())));
	CharacterSheetCombatLines[1]->SetText(FText::FromString(FString::Printf(
		TEXT("• 会心暴击几率 (Luck): %.1f%%"), Stats->GetCriticalChance())));
	CharacterSheetCombatLines[2]->SetText(FText::FromString(Stats->IsOverencumbered()
		? TEXT("• 机动状态: 超重迟缓 (禁止冲刺跳跃)")
		: TEXT("• 机动状态: 身轻如燕 (可翻滚疾奔)")));
	SetTextColor(CharacterSheetCombatLines[2],
		Stats->IsOverencumbered() ? CWUITheme::VitalDanger : CWUITheme::VitalAP);
	for (int32 LineIndex = 0; LineIndex < CharacterSheetCombatLines.Num(); ++LineIndex)
	{
		SetFontSize(CharacterSheetCombatLines[LineIndex], 8.0f * S);
		SetSlotPosSize(CharacterSheetCombatLines[LineIndex],
			FVector2D(CrestX + 4.0f * S, LeftY + LineIndex * 19.0f * S),
			FVector2D(CrestW - 4.0f * S, 16.0f * S));
	}
	LeftY += 78.0f * S;

	const int32 GuardBounty = WS ? WS->GetBounty(FName(TEXT("Player"))) : 0;
	const float ReputationH = 66.0f * S;
	const float ReputationH2 = FMath::Min(ReputationH,
		FMath::Max(0.0f, BodyY + ColH - LeftY - 8.0f * S));
	CharacterSheetReputationBg->SetVisibility(ReputationH2 >= 36.0f * S
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	CharacterSheetReputationTitle->SetVisibility(ReputationH2 >= 36.0f * S
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	CharacterSheetReputationBody->SetVisibility(ReputationH2 >= 36.0f * S
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (ReputationH2 >= 36.0f * S)
	{
		ApplyTextureOrTint(CharacterSheetReputationBg,
			GuardBounty > 0 ? TEXT("UI_Box_AlertRed") : TEXT("UI_Box_InfoCyan"),
			GuardBounty > 0 ? FLinearColor(0.22f, 0.05f, 0.06f, 0.90f)
				: FLinearColor(0.05f, 0.11f, 0.14f, 0.90f));
		SetSlotPosSize(CharacterSheetReputationBg, FVector2D(CrestX, LeftY),
			FVector2D(CrestW, ReputationH2));
		CharacterSheetReputationTitle->SetText(FText::FromString(GuardBounty > 0
			? TEXT("通缉警示 · 法网追查") : TEXT("地区声誉 · 清白良民")));
		SetTextColor(CharacterSheetReputationTitle,
			GuardBounty > 0 ? CWUITheme::VitalDanger : CWUITheme::MutedTeal);
		SetFontSize(CharacterSheetReputationTitle, 8.0f * S);
		SetSlotPosSize(CharacterSheetReputationTitle,
			FVector2D(CrestX + 12.0f * S, LeftY + 8.0f * S),
			FVector2D(CrestW - 24.0f * S, 16.0f * S));
		CharacterSheetReputationBody->SetText(FText::FromString(GuardBounty > 0
			? FString::Printf(TEXT("当前悬赏金：%d 枚银币（遇卫兵易被盘查）"), GuardBounty)
			: TEXT("无公开通缉悬赏，可自由通行公共区域。")));
		SetFontSize(CharacterSheetReputationBody, 8.0f * S);
		SetSlotPosSize(CharacterSheetReputationBody,
			FVector2D(CrestX + 12.0f * S, LeftY + 26.0f * S),
			FVector2D(CrestW - 24.0f * S, ReputationH2 - 30.0f * S));
	}

	SetSlotPosSize(CharacterSheetMiddlePanelBg, FVector2D(MidX, BodyY), FVector2D(MidW, ColH));
	SetSlotPosSize(CharacterSheetMiddleTitle, FVector2D(MidX + 16.0f * S, BodyY + 10.0f * S),
		FVector2D(MidW - 32.0f * S, 20.0f * S));
	SetFontSize(CharacterSheetMiddleTitle, 11.0f * S);
	if (Stats->UnassignedStatPoints > 0)
	{
		CharacterSheetStatPointBg->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		CharacterSheetStatPointText->SetJustification(ETextJustify::Center);
		SetTextColor(CharacterSheetStatPointText, FLinearColor(0.05f, 0.06f, 0.08f, 1.0f));
		CharacterSheetStatPointText->SetText(FText::FromString(FString::Printf(
			TEXT("待分配属性点: %d"), Stats->UnassignedStatPoints)));
		SetSlotPosSize(CharacterSheetStatPointBg,
			FVector2D(MidX + MidW - 132.0f * S, BodyY + 10.0f * S),
			FVector2D(118.0f * S, 22.0f * S));
		SetSlotPosSize(CharacterSheetStatPointText,
			FVector2D(MidX + MidW - 132.0f * S, BodyY + 13.0f * S),
			FVector2D(118.0f * S, 18.0f * S));
	}
	else
	{
		CharacterSheetStatPointBg->SetVisibility(ESlateVisibility::Collapsed);
		CharacterSheetStatPointText->SetJustification(ETextJustify::Right);
		SetTextColor(CharacterSheetStatPointText, CWUITheme::TextMuted);
		CharacterSheetStatPointText->SetText(FText::FromString(TEXT("待分配: 0 点")));
		SetSlotPosSize(CharacterSheetStatPointText,
			FVector2D(MidX + MidW - 132.0f * S, BodyY + 10.0f * S),
			FVector2D(118.0f * S, 18.0f * S));
	}
	SetFontSize(CharacterSheetStatPointText, 8.0f * S);

	const FName StatKeys[] = {
		FName(TEXT("Strength")), FName(TEXT("Perception")), FName(TEXT("Endurance")),
		FName(TEXT("Charisma")), FName(TEXT("Intelligence")), FName(TEXT("Agility")), FName(TEXT("Luck"))
	};
	const TCHAR* AttrCodes[] = { TEXT("S"), TEXT("P"), TEXT("E"), TEXT("C"), TEXT("I"), TEXT("A"), TEXT("L") };
	const int32 AttrVals[] = {
		Stats->Strength, Stats->Perception, Stats->Endurance,
		Stats->Charisma, Stats->Intelligence, Stats->Agility, Stats->Luck
	};
	const FString AttrEffects[] = {
		FString::Printf(TEXT("近战伤害+%.0f · 负重上限%.0fkg"), Stats->GetMeleeDamage(), Stats->GetMaxCarryWeight()),
		TEXT("侦测敏锐度 · 识破伪证与暗门细节"),
		FString::Printf(TEXT("生命上限 %.0f · 抗击打韧性"), Stats->GetMaxHealth()),
		FString::Printf(TEXT("口才加成 · 议价 %d · 对话威望"), Stats->GetBarter()),
		TEXT("因果推演 · 自主化验剧毒与破译密文"),
		FString::Printf(TEXT("行动力 %.0f AP · 潜行 %d"), Stats->GetMaxActionPoints(), Stats->GetSneak()),
		FString::Printf(TEXT("暴击几率 %.1f%% · 偷窃/投骰运气"), Stats->GetCriticalChance())
	};

	float SpecY = BodyY + 42.0f * S;
	const float CardH = 58.0f * S;
	for (int32 StatIndex = 0; StatIndex < CharacterStatRows.Num() && StatIndex < 7; ++StatIndex)
	{
		FCharacterStatRowWidgets& Row = CharacterStatRows[StatIndex];
		const float CX = MidX + 14.0f * S;
		const float CW = MidW - 28.0f * S;
		SetSlotPosSize(Row.RowBg, FVector2D(CX, SpecY), FVector2D(CW, CardH));
		SetSlotPosSize(Row.Icon, FVector2D(CX + 8.0f * S, SpecY + 10.0f * S),
			FVector2D(34.0f * S, 34.0f * S));
		ApplyTextureOrTint(Row.Icon, CWUIKitMap::AttributeIcon(AttrCodes[StatIndex][0]),
			CWUITheme::GoldTitle);
		SetSlotPosSize(Row.Name, FVector2D(CX + 52.0f * S, SpecY + 8.0f * S),
			FVector2D(160.0f * S, 18.0f * S));
		SetFontSize(Row.Name, 9.0f * S);

		const bool bCanRaise = (Stats->UnassignedStatPoints > 0 && AttrVals[StatIndex] < 10);
		const float BtnW = 44.0f * S;
		const float BtnH = 22.0f * S;
		const float BtnX = CX + CW - BtnW - 8.0f * S;
		const float BtnY = SpecY + 20.0f * S;
		const float ValueRight = bCanRaise ? (BtnX - 12.0f * S) : (CX + CW - 10.0f * S);
		Row.Value->SetText(FText::FromString(FString::Printf(TEXT("%d / 10"), AttrVals[StatIndex])));
		SetFontSize(Row.Value, 9.0f * S);
		SetSlotPosSize(Row.Value, FVector2D(CX + 52.0f * S, SpecY + 8.0f * S),
			FVector2D(FMath::Max(30.0f * S, ValueRight - (CX + 52.0f * S)), 18.0f * S));

		const float PipXStart = CX + 52.0f * S;
		const float PipY = SpecY + 29.0f * S;
		const float PipW = 19.0f * S;
		const float PipGap = 3.0f * S;
		for (int32 PipIndex = 0; PipIndex < Row.Pips.Num() && PipIndex < 10; ++PipIndex)
		{
			const bool bFilled = (PipIndex < AttrVals[StatIndex]);
			SetSlotPosSize(Row.Pips[PipIndex],
				FVector2D(PipXStart + PipIndex * (PipW + PipGap), PipY - 1.0f * S),
				FVector2D(PipW, 10.0f * S));
			ApplyTextureOrTint(Row.Pips[PipIndex],
				bFilled ? TEXT("UI_Pip_SpecialFull") : TEXT("UI_Pip_SpecialEmpty"),
				bFilled ? CWUITheme::GoldTitle : FLinearColor(0.08f, 0.10f, 0.15f, 0.95f));
			SetImageTint(Row.Pips[PipIndex], FLinearColor::White);
		}
		Row.Effect->SetText(FText::FromString(AttrEffects[StatIndex]));
		SetFontSize(Row.Effect, 8.0f * S);
		SetSlotPosSize(Row.Effect, FVector2D(CX + 52.0f * S, SpecY + 38.0f * S),
			FVector2D(FMath::Max(80.0f * S, CW - 62.0f * S), 16.0f * S));
		Row.PlusButton->SetVisibility(bCanRaise
			? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		SetSlotPosSize(Row.PlusButton, FVector2D(BtnX, BtnY), FVector2D(BtnW, BtnH));
		SetFontSize(Row.PlusText, 11.0f * S);
		SpecY += CardH + 3.0f * S;
	}

	SetSlotPosSize(CharacterSheetRightPanelBg, FVector2D(RightX, BodyY), FVector2D(RightW, ColH));
	SetSlotPosSize(CharacterSheetRightTitle, FVector2D(RightX + 16.0f * S, BodyY + 10.0f * S),
		FVector2D(RightW - 32.0f * S, 20.0f * S));
	SetFontSize(CharacterSheetRightTitle, 11.0f * S);
	if (Stats->UnassignedSkillPoints > 0)
	{
		CharacterSheetSkillPointBg->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		CharacterSheetSkillPointText->SetJustification(ETextJustify::Center);
		SetTextColor(CharacterSheetSkillPointText, FLinearColor(0.05f, 0.06f, 0.08f, 1.0f));
		CharacterSheetSkillPointText->SetText(FText::FromString(FString::Printf(
			TEXT("技能点: %d"), Stats->UnassignedSkillPoints)));
		SetSlotPosSize(CharacterSheetSkillPointBg,
			FVector2D(RightX + RightW - 102.0f * S, BodyY + 10.0f * S),
			FVector2D(88.0f * S, 22.0f * S));
		SetSlotPosSize(CharacterSheetSkillPointText,
			FVector2D(RightX + RightW - 102.0f * S, BodyY + 13.0f * S),
			FVector2D(88.0f * S, 18.0f * S));
	}
	else
	{
		CharacterSheetSkillPointBg->SetVisibility(ESlateVisibility::Collapsed);
		CharacterSheetSkillPointText->SetJustification(ETextJustify::Right);
		SetTextColor(CharacterSheetSkillPointText, CWUITheme::TextMuted);
		CharacterSheetSkillPointText->SetText(FText::FromString(TEXT("技能点: 0")));
		SetSlotPosSize(CharacterSheetSkillPointText,
			FVector2D(RightX + RightW - 102.0f * S, BodyY + 10.0f * S),
			FVector2D(88.0f * S, 18.0f * S));
	}
	SetFontSize(CharacterSheetSkillPointText, 8.0f * S);

	const FName SkillKeys[] = {
		FName(TEXT("Speech")), FName(TEXT("Barter")), FName(TEXT("Sneak")),
		FName(TEXT("Lockpick")), FName(TEXT("Sleight")), FName(TEXT("Melee")), FName(TEXT("Observation"))
	};
	float SkY = BodyY + 42.0f * S;
	const float SkH = 48.0f * S;
	for (int32 SkillIndex = 0; SkillIndex < CharacterSkillRows.Num() && SkillIndex < 7; ++SkillIndex)
	{
		FCharacterSkillRowWidgets& Row = CharacterSkillRows[SkillIndex];
		const float SX = RightX + 14.0f * S;
		const float SW = RightW - 28.0f * S;
		SetSlotPosSize(Row.RowBg, FVector2D(SX, SkY), FVector2D(SW, SkH));

		const int32 SkillValue = Stats->GetDerivedSkill(SkillKeys[SkillIndex]);
		const bool bCanRaise = (Stats->UnassignedSkillPoints > 0 && SkillValue < 100);
		const float BtnW = 44.0f * S;
		const float BtnH = 22.0f * S;
		const float BtnX = SX + SW - BtnW - 8.0f * S;
		const float BtnY = SkY + 13.0f * S;
		const float SkillIconSize = 26.0f * S;
		const bool bSkillIcon = ApplyTextureOrTint(Row.Icon,
			CWUIKitMap::SkillIcon(SkillKeys[SkillIndex].ToString()), CWUITheme::TextPrimary);
		Row.Icon->SetVisibility(bSkillIcon
			? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		SetSlotPosSize(Row.Icon, FVector2D(SX + 8.0f * S, SkY + 6.0f * S),
			FVector2D(SkillIconSize, SkillIconSize));
		const float SkTextX = SX + (bSkillIcon ? SkillIconSize + 14.0f * S : 10.0f * S);

		SetSlotPosSize(Row.Title, FVector2D(SkTextX, SkY + 3.0f * S),
			FVector2D(FMath::Max(80.0f * S, SW - (SkTextX - SX) - 70.0f * S), 16.0f * S));
		SetFontSize(Row.Title, 8.0f * S);
		const float ValueRight = bCanRaise ? (BtnX - 12.0f * S) : (SX + SW - 10.0f * S);
		Row.Value->SetText(FText::FromString(FString::Printf(TEXT("%d / 100"), SkillValue)));
		SetFontSize(Row.Value, 8.0f * S);
		SetSlotPosSize(Row.Value, FVector2D(SkTextX, SkY + 3.0f * S),
			FVector2D(FMath::Max(30.0f * S, ValueRight - SkTextX), 16.0f * S));
		SetFontSize(Row.Formula, 7.0f * S);
		SetSlotPosSize(Row.Formula, FVector2D(SkTextX, SkY + 21.0f * S),
			FVector2D(FMath::Max(80.0f * S, SW - (SkTextX - SX) - 8.0f * S), 14.0f * S));

		const float BarW = FMath::Max(40.0f * S, SW - 20.0f * S);
		const float BarH = 8.0f * S;
		const float BarY = SkY + SkH - 13.0f * S;
		const float SkInsetX = 3.0f * S;
		const float SkInsetY = 1.5f * S;
		SetSlotPosSize(Row.BarTrack, FVector2D(SX + 10.0f * S, BarY),
			FVector2D(BarW, BarH));
		const float Ratio = FMath::Clamp(static_cast<float>(SkillValue) / 100.0f, 0.0f, 1.0f);
		const float InnerSkillW = FMath::Max(0.0f, BarW - SkInsetX * 2.0f);
		const float SkillFillW = SkillValue > 0 ? FMath::Max(3.0f * S, InnerSkillW * Ratio) : 0.0f;
		SetSlotPosSize(Row.BarFill, FVector2D(SX + 10.0f * S + SkInsetX, BarY + SkInsetY),
			FVector2D(SkillFillW, FMath::Max(2.0f * S, BarH - SkInsetY * 2.0f)));
		SetImageTint(Row.BarFill, CWUITheme::SkillFill);

		Row.PlusButton->SetVisibility(bCanRaise
			? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		SetSlotPosSize(Row.PlusButton, FVector2D(BtnX, BtnY), FVector2D(BtnW, BtnH));
		SetFontSize(Row.PlusText, 11.0f * S);
		SkY += SkH + 3.0f * S;
	}

	const float TraitY = SkY + 4.0f * S;
	const float TraitH = (BodyY + ColH) - TraitY - 10.0f * S;
	const bool bShowTrait = TraitH >= 44.0f * S;
	CharacterSheetTraitBg->SetVisibility(bShowTrait
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	CharacterSheetTraitTitle->SetVisibility(bShowTrait
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	CharacterSheetTraitLine->SetVisibility(bShowTrait
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (bShowTrait)
	{
		SetSlotPosSize(CharacterSheetTraitBg, FVector2D(RightX + 14.0f * S, TraitY),
			FVector2D(RightW - 28.0f * S, TraitH));
		SetFontSize(CharacterSheetTraitTitle, 8.0f * S);
		SetSlotPosSize(CharacterSheetTraitTitle,
			FVector2D(RightX + 24.0f * S, TraitY + 8.0f * S),
			FVector2D(RightW - 48.0f * S, 16.0f * S));
		const bool bKnowsPoison = WS && WS->IsNPCBeliefTrue(
			FName(TEXT("Player")), FName(TEXT("Belief.Player.PoisonIsAconite")));
		const bool bExonerated = WS && WS->IsWorldTruthTrue(
			FName(TEXT("Truth.Player.Exonerated")));
		FString PerkLine = bKnowsPoison
			? TEXT("✔ [毒理实证] 已掌握乌头碱投毒真相")
			: TEXT("• [未解之谜] 毒药成分尚待鉴明");
		if (bExonerated)
		{
			PerkLine += TEXT("   ✔ [特许通行]");
		}
		CharacterSheetTraitLine->SetText(FText::FromString(PerkLine));
		SetTextColor(CharacterSheetTraitLine,
			bKnowsPoison ? CWUITheme::VitalAP : CWUITheme::TextSecondary);
		SetFontSize(CharacterSheetTraitLine, 8.0f * S);
		SetSlotPosSize(CharacterSheetTraitLine,
			FVector2D(RightX + 24.0f * S, TraitY + 30.0f * S),
			FVector2D(RightW - 48.0f * S, 16.0f * S));
	}

	SetFontSize(CharacterSheetFooter, 8.0f * S);
	SetSlotPosSize(CharacterSheetFooter, FVector2D(L.ContentX + 4.0f * S, L.FooterY),
		FVector2D(FMath::Max(160.0f * S, L.ContentW - 8.0f * S), 18.0f * S));

	LastCharacterSheetName = TEXT("无名旅人");
	LastCharacterSheetLevel = Stats->CharacterLevel;
	LastCharacterSheetStatCount = CharacterStatRows.Num();
	LastCharacterSheetSkillCount = CharacterSkillRows.Num();
	LastCharacterSheetUnassignedStatPoints = Stats->UnassignedStatPoints;
	LastCharacterSheetUnassignedSkillPoints = Stats->UnassignedSkillPoints;
	LastCharacterSheetBounty = GuardBounty;
}

namespace
{
	void AllocateCharacterStatPoint(ACWHUD* HUD, const FName& StatKey)
	{
		if (!HUD || StatKey.IsNone())
		{
			return;
		}
		APlayerController* PC = HUD->GetOwningPlayerController();
		APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		UCWSpecialStatsComponent* Stats =
			Pawn ? Pawn->FindComponentByClass<UCWSpecialStatsComponent>() : nullptr;
		if (Stats && Stats->AllocateStatPoint(StatKey))
		{
			HUD->ShowNotification(FString::Printf(TEXT("【属性提升】%s 属性已提升！剩余属性点: %d"),
				*StatKey.ToString(), Stats->UnassignedStatPoints),
				FLinearColor(1.0f, 0.88f, 0.25f), 2.5f);
		}
	}

	void AllocateCharacterSkillPoint(ACWHUD* HUD, const FName& SkillKey)
	{
		if (!HUD || SkillKey.IsNone())
		{
			return;
		}
		APlayerController* PC = HUD->GetOwningPlayerController();
		APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		UCWSpecialStatsComponent* Stats =
			Pawn ? Pawn->FindComponentByClass<UCWSpecialStatsComponent>() : nullptr;
		if (Stats && Stats->AllocateSkillPoint(SkillKey))
		{
			HUD->ShowNotification(FString::Printf(
				TEXT("【技能强化】%s 技能已提升至 %d！剩余技能点: %d"),
				*SkillKey.ToString(), Stats->GetDerivedSkill(SkillKey), Stats->UnassignedSkillPoints),
				FLinearColor(0.2f, 0.9f, 0.45f), 2.5f);
		}
	}
}

void UCWHUDRootWidget::HandleCharacterSheetCloseClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->CloseCharacterSheet();
	}
}

void UCWHUDRootWidget::HandleCharacterSheetInventoryTabClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->CloseCharacterSheet();
		HUD->OpenInventory();
	}
}

void UCWHUDRootWidget::HandleCharacterStatPlus0Clicked()
{
	AllocateCharacterStatPoint(GetCWHUD(), FName(TEXT("Strength")));
}

void UCWHUDRootWidget::HandleCharacterStatPlus1Clicked()
{
	AllocateCharacterStatPoint(GetCWHUD(), FName(TEXT("Perception")));
}

void UCWHUDRootWidget::HandleCharacterStatPlus2Clicked()
{
	AllocateCharacterStatPoint(GetCWHUD(), FName(TEXT("Endurance")));
}

void UCWHUDRootWidget::HandleCharacterStatPlus3Clicked()
{
	AllocateCharacterStatPoint(GetCWHUD(), FName(TEXT("Charisma")));
}

void UCWHUDRootWidget::HandleCharacterStatPlus4Clicked()
{
	AllocateCharacterStatPoint(GetCWHUD(), FName(TEXT("Intelligence")));
}

void UCWHUDRootWidget::HandleCharacterStatPlus5Clicked()
{
	AllocateCharacterStatPoint(GetCWHUD(), FName(TEXT("Agility")));
}

void UCWHUDRootWidget::HandleCharacterStatPlus6Clicked()
{
	AllocateCharacterStatPoint(GetCWHUD(), FName(TEXT("Luck")));
}

void UCWHUDRootWidget::HandleCharacterSkillPlus0Clicked()
{
	AllocateCharacterSkillPoint(GetCWHUD(), FName(TEXT("Speech")));
}

void UCWHUDRootWidget::HandleCharacterSkillPlus1Clicked()
{
	AllocateCharacterSkillPoint(GetCWHUD(), FName(TEXT("Barter")));
}

void UCWHUDRootWidget::HandleCharacterSkillPlus2Clicked()
{
	AllocateCharacterSkillPoint(GetCWHUD(), FName(TEXT("Sneak")));
}

void UCWHUDRootWidget::HandleCharacterSkillPlus3Clicked()
{
	AllocateCharacterSkillPoint(GetCWHUD(), FName(TEXT("Lockpick")));
}

void UCWHUDRootWidget::HandleCharacterSkillPlus4Clicked()
{
	AllocateCharacterSkillPoint(GetCWHUD(), FName(TEXT("Sleight")));
}

void UCWHUDRootWidget::HandleCharacterSkillPlus5Clicked()
{
	AllocateCharacterSkillPoint(GetCWHUD(), FName(TEXT("Melee")));
}

void UCWHUDRootWidget::HandleCharacterSkillPlus6Clicked()
{
	AllocateCharacterSkillPoint(GetCWHUD(), FName(TEXT("Observation")));
}

void UCWHUDRootWidget::HandleDialogueCloseClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->CloseDialogue();
	}
}

void UCWHUDRootWidget::HandleDialogueHistoryToggleClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->bShowDialogueHistory = !HUD->bShowDialogueHistory;
		HUD->DialogueHistoryScrollOffset = 0;
	}
}

void UCWHUDRootWidget::HandleDialogueHistoryUpClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->DialogueHistoryScrollOffset = FMath::Max(0, HUD->DialogueHistoryScrollOffset - 1);
	}
}

void UCWHUDRootWidget::HandleDialogueHistoryDownClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		++HUD->DialogueHistoryScrollOffset;
	}
}

void UCWHUDRootWidget::HandleDialogueSpeechClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		if (!HUD->bDialogueTypewriterComplete)
		{
			HUD->SkipDialogueTypewriter();
		}
	}
}

void UCWHUDRootWidget::HandleDialogueScrollUpClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->ScrollDialogueOptions(-1);
	}
}

void UCWHUDRootWidget::HandleDialogueScrollDownClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->ScrollDialogueOptions(1);
	}
}

void UCWHUDRootWidget::HandleDialogueOption0Clicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->ExecuteChannelOption(1);
	}
}

void UCWHUDRootWidget::HandleDialogueOption1Clicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->ExecuteChannelOption(2);
	}
}

void UCWHUDRootWidget::HandleDialogueOption2Clicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->ExecuteChannelOption(3);
	}
}

void UCWHUDRootWidget::HandleDialogueOption3Clicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->ExecuteChannelOption(4);
	}
}

void UCWHUDRootWidget::HandleLootCloseClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->CloseLooting();
	}
}

void UCWHUDRootWidget::HandleLootTakeAllClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->LootAllItems();
	}
}

void UCWHUDRootWidget::HandleLootRow0Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LootRows.IsValidIndex(0) && LootRows[0].SourceIndex != INDEX_NONE)
	{
		HUD->LootItem(LootRows[0].SourceIndex);
	}
}

void UCWHUDRootWidget::HandleLootRow1Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LootRows.IsValidIndex(1) && LootRows[1].SourceIndex != INDEX_NONE)
	{
		HUD->LootItem(LootRows[1].SourceIndex);
	}
}

void UCWHUDRootWidget::HandleLootRow2Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LootRows.IsValidIndex(2) && LootRows[2].SourceIndex != INDEX_NONE)
	{
		HUD->LootItem(LootRows[2].SourceIndex);
	}
}

void UCWHUDRootWidget::HandleLootRow3Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LootRows.IsValidIndex(3) && LootRows[3].SourceIndex != INDEX_NONE)
	{
		HUD->LootItem(LootRows[3].SourceIndex);
	}
}

void UCWHUDRootWidget::HandleLootRow4Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LootRows.IsValidIndex(4) && LootRows[4].SourceIndex != INDEX_NONE)
	{
		HUD->LootItem(LootRows[4].SourceIndex);
	}
}

void UCWHUDRootWidget::HandleLootRow5Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LootRows.IsValidIndex(5) && LootRows[5].SourceIndex != INDEX_NONE)
	{
		HUD->LootItem(LootRows[5].SourceIndex);
	}
}

void UCWHUDRootWidget::HandleLootRow6Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LootRows.IsValidIndex(6) && LootRows[6].SourceIndex != INDEX_NONE)
	{
		HUD->LootItem(LootRows[6].SourceIndex);
	}
}

void UCWHUDRootWidget::HandleLootRow7Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && LootRows.IsValidIndex(7) && LootRows[7].SourceIndex != INDEX_NONE)
	{
		HUD->LootItem(LootRows[7].SourceIndex);
	}
}

void UCWHUDRootWidget::HandlePickpocketCloseClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->ClosePickpocketing();
	}
}

void UCWHUDRootWidget::HandlePickpocketStealTabClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->SetPickpocketPlantMode(false);
	}
}

void UCWHUDRootWidget::HandlePickpocketPlantTabClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->SetPickpocketPlantMode(true);
	}
}

void UCWHUDRootWidget::HandlePickpocketStealRow0Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && PickpocketStealRows.IsValidIndex(0)
		&& PickpocketStealRows[0].SourceIndex != INDEX_NONE)
	{
		HUD->StealItem(PickpocketStealRows[0].SourceIndex);
	}
}

void UCWHUDRootWidget::HandlePickpocketStealRow1Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && PickpocketStealRows.IsValidIndex(1)
		&& PickpocketStealRows[1].SourceIndex != INDEX_NONE)
	{
		HUD->StealItem(PickpocketStealRows[1].SourceIndex);
	}
}

void UCWHUDRootWidget::HandlePickpocketStealRow2Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && PickpocketStealRows.IsValidIndex(2)
		&& PickpocketStealRows[2].SourceIndex != INDEX_NONE)
	{
		HUD->StealItem(PickpocketStealRows[2].SourceIndex);
	}
}

void UCWHUDRootWidget::HandlePickpocketStealRow3Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && PickpocketStealRows.IsValidIndex(3)
		&& PickpocketStealRows[3].SourceIndex != INDEX_NONE)
	{
		HUD->StealItem(PickpocketStealRows[3].SourceIndex);
	}
}

void UCWHUDRootWidget::HandlePickpocketStealRow4Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && PickpocketStealRows.IsValidIndex(4)
		&& PickpocketStealRows[4].SourceIndex != INDEX_NONE)
	{
		HUD->StealItem(PickpocketStealRows[4].SourceIndex);
	}
}

void UCWHUDRootWidget::HandlePickpocketStealRow5Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && PickpocketStealRows.IsValidIndex(5)
		&& PickpocketStealRows[5].SourceIndex != INDEX_NONE)
	{
		HUD->StealItem(PickpocketStealRows[5].SourceIndex);
	}
}

void UCWHUDRootWidget::HandlePickpocketPlantRow0Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && PickpocketPlantRows.IsValidIndex(0)
		&& PickpocketPlantRows[0].SourceIndex != INDEX_NONE)
	{
		HUD->PlantItem(PickpocketPlantRows[0].SourceIndex);
	}
}

void UCWHUDRootWidget::HandlePickpocketPlantRow1Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && PickpocketPlantRows.IsValidIndex(1)
		&& PickpocketPlantRows[1].SourceIndex != INDEX_NONE)
	{
		HUD->PlantItem(PickpocketPlantRows[1].SourceIndex);
	}
}

void UCWHUDRootWidget::HandlePickpocketPlantRow2Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && PickpocketPlantRows.IsValidIndex(2)
		&& PickpocketPlantRows[2].SourceIndex != INDEX_NONE)
	{
		HUD->PlantItem(PickpocketPlantRows[2].SourceIndex);
	}
}

void UCWHUDRootWidget::HandlePickpocketPlantRow3Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && PickpocketPlantRows.IsValidIndex(3)
		&& PickpocketPlantRows[3].SourceIndex != INDEX_NONE)
	{
		HUD->PlantItem(PickpocketPlantRows[3].SourceIndex);
	}
}

void UCWHUDRootWidget::HandlePickpocketPlantRow4Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && PickpocketPlantRows.IsValidIndex(4)
		&& PickpocketPlantRows[4].SourceIndex != INDEX_NONE)
	{
		HUD->PlantItem(PickpocketPlantRows[4].SourceIndex);
	}
}

void UCWHUDRootWidget::HandlePickpocketPlantRow5Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && PickpocketPlantRows.IsValidIndex(5)
		&& PickpocketPlantRows[5].SourceIndex != INDEX_NONE)
	{
		HUD->PlantItem(PickpocketPlantRows[5].SourceIndex);
	}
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

void UCWHUDRootWidget::HandleInventoryCloseClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->CloseInventory();
	}
}

void UCWHUDRootWidget::HandleInventoryCharacterTabClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->CloseInventory();
		HUD->OpenCharacterSheet();
	}
}

void UCWHUDRootWidget::HandleInventoryFilter0Clicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->InventoryCategoryFilter = 0;
		HUD->SelectedInventorySlotIndex = 0;
	}
}

void UCWHUDRootWidget::HandleInventoryFilter1Clicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->InventoryCategoryFilter = 1;
		HUD->SelectedInventorySlotIndex = 0;
	}
}

void UCWHUDRootWidget::HandleInventoryFilter2Clicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->InventoryCategoryFilter = 2;
		HUD->SelectedInventorySlotIndex = 0;
	}
}

void UCWHUDRootWidget::HandleInventoryFilter3Clicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->InventoryCategoryFilter = 3;
		HUD->SelectedInventorySlotIndex = 0;
	}
}

void UCWHUDRootWidget::HandleInventoryFilter4Clicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->InventoryCategoryFilter = 4;
		HUD->SelectedInventorySlotIndex = 0;
	}
}

void UCWHUDRootWidget::HandleInventorySlot0Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(0)
		&& InventorySlots[0].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[0].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot1Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(1)
		&& InventorySlots[1].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[1].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot2Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(2)
		&& InventorySlots[2].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[2].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot3Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(3)
		&& InventorySlots[3].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[3].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot4Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(4)
		&& InventorySlots[4].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[4].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot5Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(5)
		&& InventorySlots[5].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[5].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot6Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(6)
		&& InventorySlots[6].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[6].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot7Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(7)
		&& InventorySlots[7].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[7].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot8Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(8)
		&& InventorySlots[8].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[8].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot9Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(9)
		&& InventorySlots[9].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[9].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot10Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(10)
		&& InventorySlots[10].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[10].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot11Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(11)
		&& InventorySlots[11].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[11].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot12Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(12)
		&& InventorySlots[12].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[12].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot13Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(13)
		&& InventorySlots[13].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[13].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot14Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(14)
		&& InventorySlots[14].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[14].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot15Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(15)
		&& InventorySlots[15].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[15].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot16Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(16)
		&& InventorySlots[16].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[16].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot17Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(17)
		&& InventorySlots[17].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[17].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot18Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(18)
		&& InventorySlots[18].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[18].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventorySlot19Clicked()
{
	if (ACWHUD* HUD = GetCWHUD(); HUD && InventorySlots.IsValidIndex(19)
		&& InventorySlots[19].SourceIndex != INDEX_NONE)
	{
		HUD->SelectedInventorySlotIndex = InventorySlots[19].SourceIndex;
	}
}

void UCWHUDRootWidget::HandleInventoryUseClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->UseInventoryItem(HUD->SelectedInventorySlotIndex);
	}
}

void UCWHUDRootWidget::HandleInventoryDropClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->DropInventoryItem(HUD->SelectedInventorySlotIndex);
	}
}

void UCWHUDRootWidget::HandleDocumentCloseClicked()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->CloseDocumentReader();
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

void UCWHUDRootWidget::RefreshSituation(ACWHUD* HUD, float ViewW, float S)
{
	(void)ViewW;
	struct FSituationLine
	{
		FString Text;
		FLinearColor Color = CWUITheme::TextPrimary;
	};

	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GameMode = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	FString MapName = World ? World->GetMapName() : TEXT("");
	if (World)
	{
		MapName.RemoveFromStart(World->StreamingLevelsPrefix);
	}
	const UCWContentRegistrySubsystem* Registry = UCWContentRegistrySubsystem::Get(World);
	const bool bHasContentPack = Registry && Registry->HasLoadedContentPack();
	const bool bIsArena = MapName.Contains(TEXT("CombatArena"));
	const bool bIsMinimal = MapName.Contains(TEXT("MinimalSandbox"));
	UCWQuestWebSubsystem* QuestWeb = UCWQuestWebSubsystem::Get(World);

	TArray<FSituationLine> Lines;
	FString HeaderTitle;
	FString FooterHint = TEXT("[E] 交互 · [C] 潜行 · [K] 档案 · [I] 行囊");
	bool bUseQuestStrip = false;
	int32 QuestBlocks = 0;

	if (bHasContentPack && !bIsMinimal)
	{
		HeaderTitle = Registry->GetActiveSceneName();
		if (const UCWWorldClockSubsystem* Clock = World ? World->GetSubsystem<UCWWorldClockSubsystem>() : nullptr)
		{
			if (Clock->IsCrisisActive() || Clock->IsCrisisExpired())
			{
				const int32 RemSec = FMath::CeilToInt(Clock->GetCrisisRemainingSeconds());
				HeaderTitle = Clock->IsCrisisExpired()
					? FString::Printf(TEXT("%s · 倒计时截止 (00:00)"), *Registry->GetActiveSceneName())
					: FString::Printf(TEXT("%s · 危机倒计时 %02d:%02d"), *Registry->GetActiveSceneName(), RemSec / 60, RemSec % 60);
			}
		}

		bool bEscaped = false;
		if (GameMode && GameMode->WorldState)
		{
			const FString ExitFact = Registry->GetMetadataString(FName(TEXT("ExitMilestoneFactID")));
			bEscaped = !ExitFact.IsEmpty() && GameMode->WorldState->HasGlobalFact(FName(*ExitFact));
		}

		if (bEscaped)
		{
			Lines.Add({ TEXT("★ 已突破封锁！达成核心撤离里程碑"), CWUITheme::VitalAP });
			Lines.Add({ TEXT("可继续自由探索，或按 [Esc] 重新开始"), CWUITheme::TextSecondary });
			FooterHint = TEXT("[Esc] 重新开始 · [K] 档案 · [I] 行囊");
		}
		else if (QuestWeb && GameMode && GameMode->WorldState)
		{
			bUseQuestStrip = true;
			for (const FCWQuestRuntimeState& Quest : QuestWeb->GetAllQuestsSnapshot(GameMode->WorldState))
			{
				if (Quest.Lifecycle != ECWQuestLifecycle::Active && QuestBlocks > 0)
				{
					continue;
				}
				++QuestBlocks;
				if (QuestBlocks >= 2)
				{
					break;
				}
			}
		}
		else
		{
			Lines.Add({ TEXT("当前局势：摸清各方线索并寻找突破手段"), CWUITheme::GoldTitle });
			Lines.Add({ TEXT("记事：与在场人物交涉或勘验现场遗物"), CWUITheme::TextPrimary });
		}
	}
	else if (bIsArena)
	{
		HeaderTitle = TEXT("训练竞技场 · 类魂实战");
		Lines.Add({ TEXT("纯净战斗测试场景：格挡 / 弹反 / 闪避 / 三段连招"), CWUITheme::TextPrimary });
		Lines.Add({ TEXT("对手状态：敏捷环绕待战"), CWUITheme::CyanAccent });
		FooterHint = TEXT("[Q] 锁定对手 · [左键] 连击 · [F] 弹反");
	}
	else if (bIsMinimal)
	{
		HeaderTitle = TEXT("最小接入示例 · 数据驱动沙盒");
		Lines.Add({ TEXT("装配来源：SceneDefs/MinimalSandbox.json"), CWUITheme::TextPrimary });

		FString GateStr = TEXT("库房门：需火漆印交涉，或取得库房钥匙");
		FLinearColor GateColor = CWUITheme::TextSecondary;
		if (GameMode && GameMode->WorldState)
		{
			const bool bGateOpened = GameMode->WorldState->IsWorldTruthTrue(FName(TEXT("Truth.GateUnlocked.Gate_Min_Storehouse")));
			const bool bHasKey = GameMode->WorldState->HasItem(FName(TEXT("Player_Inventory")), FName(TEXT("Item_Min_StoreKey")), 1);
			if (bGateOpened)
			{
				GateStr = TEXT("库房门：已放行");
				GateColor = CWUITheme::VitalAP;
			}
			else if (bHasKey)
			{
				GateStr = TEXT("库房门：已取得钥匙，可直接开启");
				GateColor = CWUITheme::CyanAccent;
			}
		}
		Lines.Add({ GateStr, GateColor });
		FooterHint = TEXT("[E] 交互 / 交涉 · [C] 潜行 · [F8] 因果遥测");
	}
	else
	{
		HeaderTitle = UCWContentRegistrySubsystem::ResolveMetadataString(HUD, FName(TEXT("HUD.Compass.TownTitle")), TEXT("Town Watch"));
		Lines.Add({
			UCWContentRegistrySubsystem::ResolveMetadataString(HUD, FName(TEXT("HUD.Compass.Curfew")), TEXT("Movement restricted.")),
			CWUITheme::TextPrimary });

		FString HeldStr = UCWContentRegistrySubsystem::ResolveMetadataString(
			HUD, FName(TEXT("HUD.Compass.NoPermit")), TEXT("Papers: no passage writ held"));
		FLinearColor HeldColor = CWUITheme::TextSecondary;

		if (GameMode && GameMode->WorldState)
		{
			if (const FCWItemStackContainer* Inv = GameMode->WorldState->FindContainer(FName(TEXT("Player_Inventory"))))
			{
				bool bHasPermit = false;
				bool bHasCandle = false;
				bool bHasDagger = false;
				for (const FCWItemStack& Stack : Inv->Stacks)
				{
					if (Stack.ItemID == FName(TEXT("Item_PassagePermit"))) { bHasPermit = true; }
					if (Stack.ItemID == FName(TEXT("Item_Silver_Candlestick"))) { bHasCandle = true; }
					if (Stack.ItemID == FName(TEXT("Item_Bronze_Dagger"))) { bHasDagger = true; }
				}
				if (bHasPermit)
				{
					HeldStr = UCWContentRegistrySubsystem::ResolveMetadataString(
						HUD, FName(TEXT("HUD.Compass.HeldPermit")), TEXT("Papers: magistrate writ"));
					HeldColor = CWUITheme::VitalAP;
				}
				else if (bHasCandle)
				{
					HeldStr = UCWContentRegistrySubsystem::ResolveMetadataString(
						HUD, FName(TEXT("HUD.Compass.HeldCandle")), TEXT("Papers: lordship candlestick"));
					HeldColor = CWUITheme::GoldTitle;
				}
				else if (bHasDagger)
				{
					HeldStr = UCWContentRegistrySubsystem::ResolveMetadataString(
						HUD, FName(TEXT("HUD.Compass.HeldDagger")), TEXT("Kit: bronze dagger"));
					HeldColor = CWUITheme::CyanAccent;
				}
			}
		}
		Lines.Add({ HeldStr, HeldColor });
		FooterHint = TEXT("对准人物或物件按 [E] 交互 · [K] 档案 · [I] 行囊");
	}

	if (bUseQuestStrip && QuestWeb && GameMode && GameMode->WorldState)
	{
		const TArray<FCWQuestRuntimeState> AllQuests = QuestWeb->GetAllQuestsSnapshot(GameMode->WorldState);
		int32 ShownCount = 0;
		for (const FCWQuestRuntimeState& Quest : AllQuests)
		{
			if (Quest.Lifecycle != ECWQuestLifecycle::Active && ShownCount > 0)
			{
				continue;
			}

			const FString Title = QuestWeb->GetQuestTitle(Quest.QuestID);
			const FString LifeLabel = FormatLifecycleBadge(static_cast<uint8>(Quest.Lifecycle));
			const FLinearColor HeaderCol = (Quest.Lifecycle == ECWQuestLifecycle::Resolved)
				? CWUITheme::VitalAP : CWUITheme::GoldTitle;
			Lines.Add({ FString::Printf(TEXT("◆ %s  [%s]"), *Title, *LifeLabel), HeaderCol });

			FString BestObj = (Quest.Lifecycle == ECWQuestLifecycle::Resolved)
				? TEXT("所有关键因果已闭环收束")
				: TEXT("自由查证并推动局势变化");
			FString BestPrefix = (Quest.Lifecycle == ECWQuestLifecycle::Resolved) ? TEXT("✓ ") : TEXT("• ");
			FLinearColor ObjCol = (Quest.Lifecycle == ECWQuestLifecycle::Resolved)
				? CWUITheme::VitalAP : CWUITheme::CyanAccent;

			for (const FCWQuestObjectiveRecord& Obj : Quest.Objectives)
			{
				if (Obj.State == ECWQuestObjectiveState::Active ||
					Obj.State == ECWQuestObjectiveState::ActivePendingNarrativeCatchup)
				{
					BestPrefix = Obj.bIsDynamic ? TEXT("★ [动态] ") : TEXT("• ");
					BestObj = Obj.LogSummary.ToString();
					ObjCol = Obj.bIsDynamic ? CWUITheme::GoldTitle : CWUITheme::CyanAccent;
					break;
				}
				if (Obj.State == ECWQuestObjectiveState::Invalidated)
				{
					BestPrefix = TEXT("! ");
					BestObj = FString::Printf(TEXT("%s (%s)"), *Obj.LogSummary.ToString(),
						*FormatObjectiveStateBadge(static_cast<uint8>(Obj.State)));
					ObjCol = CWUITheme::VitalDanger;
				}
			}
			Lines.Add({ BestPrefix + BestObj, ObjCol });

			++ShownCount;
			if (ShownCount >= 2)
			{
				break;
			}
		}
	}

	SituationTitle->SetText(FText::FromString(HeaderTitle));
	SituationFooter->SetText(FText::FromString(FooterHint));
	LastSituationTitle = HeaderTitle;
	LastSituationLines.Reset();

	for (int32 i = 0; i < SituationLines.Num(); ++i)
	{
		if (Lines.IsValidIndex(i))
		{
			SituationLines[i]->SetText(FText::FromString(Lines[i].Text));
			SetTextColor(SituationLines[i], Lines[i].Color);
			SituationLines[i]->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			LastSituationLines.Add(Lines[i].Text);
		}
		else
		{
			SituationLines[i]->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	const bool bLegend = ACWNPCCharacter::IsGlobalPerceptionVisualizerEnabled();
	LegendBorder->SetVisibility(bLegend ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (bLegend)
	{
		const FVector2D CardSize = SituationBorder->GetCachedGeometry().GetLocalSize();
		SetSlotPos(LegendBorder, FVector2D(-24.0f * S, 24.0f * S + FMath::Max(60.0f, static_cast<float>(CardSize.Y)) + 10.0f * S));
		for (TObjectPtr<UTextBlock>& Line : LegendLines)
		{
			SetFontSize(Line, 11.0f * S);
		}
		SetFontSize(LegendTitle, 14.0f * S);
	}
}

void UCWHUDRootWidget::RefreshCombat(ACWHUD* HUD, float ViewW, float ViewH, float S, float DeltaSeconds)
{
	(void)ViewW;
	(void)ViewH;
	APlayerController* PC = HUD->GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	ACWCharacter* PlayerChar = Cast<ACWCharacter>(Pawn);
	if (!PlayerChar || !PlayerChar->SpecialStats)
	{
		CombatBorder->SetVisibility(ESlateVisibility::Collapsed);
		CombatStateBorder->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	const UCWSpecialStatsComponent* Stats = PlayerChar->SpecialStats;
	float CurrentStamina = 100.0f;
	float MaxStamina = 100.0f;
	float CurrentPoise = 100.0f;
	float MaxPoise = 100.0f;
	ECWCombatActionState CombatState = ECWCombatActionState::Idle;
	if (PlayerChar->CombatComponent)
	{
		CurrentStamina = PlayerChar->CombatComponent->CurrentStamina;
		MaxStamina = PlayerChar->CombatComponent->MaxStamina;
		CurrentPoise = PlayerChar->CombatComponent->CurrentPoise;
		MaxPoise = PlayerChar->CombatComponent->MaxPoise;
		CombatState = PlayerChar->CombatComponent->CurrentCombatState;
	}

	const float Values[4] = {
		Stats->CurrentHealth, Stats->CurrentActionPoints, CurrentStamina, CurrentPoise
	};
	const float MaxValues[4] = {
		Stats->GetMaxHealth(), Stats->GetMaxActionPoints(), MaxStamina, MaxPoise
	};
	const FLinearColor Colors[4] = {
		CWUITheme::VitalHP, CWUITheme::VitalAP, CWUITheme::SkillFill,
		(CurrentPoise <= 25.0f) ? CWUITheme::VitalDanger : CWUITheme::VitalCarry
	};
	const float BarHeights[4] = { 14.0f, 10.0f, 10.0f, 7.0f };

	CombatBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	SetSlotPosSize(CombatBorder, FVector2D(16.0f * S, -16.0f * S), FVector2D(438.0f * S, 120.0f * S));
	for (int32 i = 0; i < CombatRows.Num() && i < 4; ++i)
	{
		FStatRowWidgets& Row = CombatRows[i];
		const float Pct = FMath::Clamp(Values[i] / FMath::Max(1.0f, MaxValues[i]), 0.0f, 1.0f);
		const bool bLow = Pct <= 0.25f;
		const FLinearColor LabelCol = bLow ? CWUITheme::VitalDanger : CWUITheme::TextPrimary;
		const float BarTop = (23.0f - BarHeights[i]) * 0.5f;
		const float FillInsetX = 4.0f * S;
		const float FillInsetY = FMath::Min(2.0f * S, BarHeights[i] * 0.22f * S);
		const float FillMaxW = FMath::Max(0.0f, 190.0f * S - FillInsetX * 2.0f);
		const float FillH = FMath::Max(2.0f * S, BarHeights[i] * S - FillInsetY * 2.0f);

		SetSlotPosSize(Row.Root, FVector2D(38.0f * S, (14.0f + i * 23.0f) * S), FVector2D(384.0f * S, 23.0f * S));
		SetSlotPosSize(Row.Icon, FVector2D(0.0f, (23.0f - 16.0f) * 0.5f * S), FVector2D(16.0f * S, 16.0f * S));
		SetSlotPosSize(Row.Label, FVector2D(24.0f * S, 3.0f * S), FVector2D(76.0f * S, 18.0f * S));
		SetSlotPosSize(Row.BarBg, FVector2D(100.0f * S, BarTop * S), FVector2D(190.0f * S, BarHeights[i] * S));
		SetSlotPosSize(Row.BarFill, FVector2D(100.0f * S + FillInsetX, BarTop * S + FillInsetY),
			FVector2D(FillMaxW * Pct, FillH));
		SetSlotPosSize(Row.Value, FVector2D(292.0f * S, 3.0f * S), FVector2D(90.0f * S, 18.0f * S));

		SetTextColor(Row.Label, LabelCol);
		SetTextColor(Row.Value, bLow ? CWUITheme::VitalDanger : CWUITheme::TextSecondary);
		SetFontSize(Row.Label, 12.0f * S);
		SetFontSize(Row.Value, 12.0f * S);
		Row.Value->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"),
			FMath::RoundToInt(Values[i]), FMath::RoundToInt(MaxValues[i]))));
		SetImageTint(Row.BarFill, Colors[i]);
	}

	FString StateBadge = TEXT("【常态 空闲】");
	FLinearColor StateCol(0.5f, 0.85f, 0.5f);
	switch (CombatState)
	{
	case ECWCombatActionState::Windup:
		StateBadge = TEXT("【攻击 抬手蓄力】"); StateCol = FLinearColor(1.0f, 0.75f, 0.2f); break;
	case ECWCombatActionState::ActiveDamage:
		StateBadge = TEXT("【劈砍 判定激活中】"); StateCol = FLinearColor(1.0f, 0.25f, 0.25f); break;
	case ECWCombatActionState::Recovery:
		StateBadge = TEXT("【后摇 恢复中】"); StateCol = FLinearColor(0.7f, 0.7f, 0.4f); break;
	case ECWCombatActionState::Blocking:
		StateBadge = TEXT("【举盾 防御姿态 (免伤85%)】"); StateCol = FLinearColor(0.2f, 0.65f, 1.0f); break;
	case ECWCombatActionState::Parrying:
		StateBadge = TEXT("【完美弹反 招架帧生效中！】"); StateCol = FLinearColor(1.0f, 0.85f, 0.1f); break;
	case ECWCombatActionState::Dodge:
		StateBadge = TEXT("【翻滚闪避 无敌帧生效中！】"); StateCol = FLinearColor(0.3f, 1.0f, 0.9f); break;
	case ECWCombatActionState::Staggered:
		StateBadge = TEXT("【受创 轻度硬直】"); StateCol = FLinearColor(0.95f, 0.45f, 0.45f); break;
	case ECWCombatActionState::PoiseBroken:
		StateBadge = TEXT("【架势崩溃 破防虚弱大硬直！】"); StateCol = FLinearColor(1.0f, 0.15f, 0.15f); break;
	case ECWCombatActionState::Deflected:
		StateBadge = TEXT("【弹刀 被弹反反冲僵直！】"); StateCol = FLinearColor(1.0f, 0.5f, 0.15f); break;
	default:
		break;
	}
	LastCombatState = StateBadge;
	CombatStateBorder->SetVisibility(CombatState != ECWCombatActionState::Idle
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	CombatStateText->SetText(FText::FromString(StateBadge));
	SetTextColor(CombatStateText, StateCol);
	SetSlotPos(CombatStateBorder, FVector2D(16.0f * S, -138.0f * S));

	if (HUD->HitMarkerTimer > 0.0f)
	{
		HUD->HitMarkerTimer -= DeltaSeconds;
	}
}

void UCWHUDRootWidget::RefreshEnemyBar(ACWHUD* HUD, float ViewW, float S)
{
	(void)ViewW;
	APlayerController* PC = HUD->GetOwningPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	ACWNPCCharacter* TargetNPC = HUD->CurrentDialogueNPC;
	if (!TargetNPC && PlayerChar && PlayerChar->InteractionComponent)
	{
		TargetNPC = PlayerChar->InteractionComponent->FocusedNPC;
	}

	if (!TargetNPC || !TargetNPC->SpecialStats)
	{
		EnemyCanvas->SetVisibility(ESlateVisibility::Collapsed);
		bLastEnemyVisible = false;
		return;
	}

	const float HP = TargetNPC->SpecialStats->CurrentHealth;
	const float MaxHP = TargetNPC->SpecialStats->GetMaxHealth();
	const float Pct = FMath::Clamp(HP / FMath::Max(1.0f, MaxHP), 0.0f, 1.0f);
	const FLinearColor HPColor = TargetNPC->IsDead()
		? FLinearColor(0.35f, 0.35f, 0.35f, 0.9f) : FLinearColor(0.9f, 0.25f, 0.2f, 0.9f);

	SetSlotPosSize(EnemyHpBg, FVector2D::ZeroVector, FVector2D(280.0f * S, 14.0f * S));
	SetSlotPosSize(EnemyHpFill, FVector2D::ZeroVector, FVector2D(280.0f * S * Pct, 14.0f * S));
	SetImageTint(EnemyHpFill, HPColor);
	SetSlotPosSize(EnemyText, FVector2D(6.0f * S, -1.0f * S), FVector2D(268.0f * S, 16.0f * S));

	const FString Name = TargetNPC->DisplayName.IsEmpty() ? TargetNPC->NPCID.ToString() : TargetNPC->DisplayName.ToString();
	EnemyText->SetText(FText::FromString(FString::Printf(TEXT("%s [%d/%d]"),
		*Name, FMath::RoundToInt(HP), FMath::RoundToInt(MaxHP))));

	if (TargetNPC->CombatComponent)
	{
		const float PoisePct = FMath::Clamp(TargetNPC->CombatComponent->CurrentPoise /
			FMath::Max(1.0f, TargetNPC->CombatComponent->MaxPoise), 0.0f, 1.0f);
		SetSlotPosSize(EnemyPoiseBg, FVector2D(0.0f, 16.0f * S), FVector2D(280.0f * S, 7.0f * S));
		SetSlotPosSize(EnemyPoiseFill, FVector2D(0.0f, 16.0f * S), FVector2D(280.0f * S * PoisePct, 7.0f * S));
		EnemyPoiseBg->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		EnemyPoiseFill->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	else
	{
		EnemyPoiseBg->SetVisibility(ESlateVisibility::Collapsed);
		EnemyPoiseFill->SetVisibility(ESlateVisibility::Collapsed);
	}

	EnemyCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	bLastEnemyVisible = true;
}

void UCWHUDRootWidget::RefreshLockOn(ACWHUD* HUD, float S)
{
	APlayerController* PC = HUD->GetOwningPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	if (!PlayerChar || !PlayerChar->TargetingComponent || !PlayerChar->TargetingComponent->IsLockedOn())
	{
		LockOnCanvas->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	AActor* LockedActor = PlayerChar->TargetingComponent->GetLockedTarget();
	FVector2D ScreenPos;
	if (!LockedActor || !PC->ProjectWorldLocationToScreen(LockedActor->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f), ScreenPos))
	{
		LockOnCanvas->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	LockOnCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	SetSlotPosSize(LockOnCanvas, FVector2D(ScreenPos.X - 50.0f * S, ScreenPos.Y - 30.0f * S), FVector2D(100.0f * S, 60.0f * S));
	SetSlotPosSize(LockOnImage, FVector2D(38.0f * S, 22.0f * S), FVector2D(24.0f * S, 24.0f * S));
	SetSlotPosSize(LockOnText, FVector2D(0.0f, 2.0f * S), FVector2D(100.0f * S, 16.0f * S));
}

void UCWHUDRootWidget::RefreshFloatingDamage(ACWHUD* HUD, float S, float DeltaSeconds, bool bAdvanceLife)
{
	if (!bAdvanceLife)
	{
		for (TObjectPtr<UTextBlock>& Text : FloatingDamageTexts)
		{
			Text->SetVisibility(ESlateVisibility::Collapsed);
		}
		return;
	}

	APlayerController* PC = HUD->GetOwningPlayerController();
	if (!PC)
	{
		return;
	}

	for (int32 i = HUD->ActiveFloatingDamages.Num() - 1; i >= 0; --i)
	{
		FCWFloatingDamage& Damage = HUD->ActiveFloatingDamages[i];
		Damage.RemainingLife -= DeltaSeconds;
		if (Damage.RemainingLife <= 0.0f)
		{
			HUD->ActiveFloatingDamages.RemoveAt(i);
		}
	}

	int32 Used = 0;
	for (int32 i = HUD->ActiveFloatingDamages.Num() - 1; i >= 0 && Used < FloatingDamageTexts.Num(); --i)
	{
		FCWFloatingDamage& Damage = HUD->ActiveFloatingDamages[i];
		const float Elapsed = 0.9f - Damage.RemainingLife;
		FVector2D ScreenLoc;
		if (!PC->ProjectWorldLocationToScreen(Damage.WorldLocation + FVector(0.0f, 0.0f, Elapsed * 45.0f), ScreenLoc))
		{
			continue;
		}

		UTextBlock* Text = FloatingDamageTexts[Used];
		const float Fade = FMath::Clamp(Damage.RemainingLife / 0.4f, 0.0f, 1.0f);
		const FLinearColor Color = Damage.bCritical
			? FLinearColor(1.0f, 0.85f, 0.1f, 1.0f) : FLinearColor(1.0f, 0.25f, 0.25f, 1.0f);
		Text->SetText(FText::FromString(Damage.bCritical
			? FString::Printf(TEXT("-%d 暴击!"), FMath::RoundToInt(Damage.Damage))
			: FString::Printf(TEXT("-%d"), FMath::RoundToInt(Damage.Damage))));
		SetTextColor(Text, Color);
		Text->SetRenderOpacity(Fade);
		SetFontSize(Text, (Damage.bCritical ? 18.0f : 16.0f) * S);
		Text->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		SetSlotPos(Text, FVector2D(ScreenLoc.X, ScreenLoc.Y));
		++Used;
	}
	for (int32 i = Used; i < FloatingDamageTexts.Num(); ++i)
	{
		FloatingDamageTexts[i]->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UCWHUDRootWidget::RefreshNotifications(ACWHUD* HUD, float ViewW, float S, float DeltaSeconds)
{
	for (int32 i = HUD->ActiveNotifications.Num() - 1; i >= 0; --i)
	{
		FCWHUDNotification& Notification = HUD->ActiveNotifications[i];
		Notification.RemainingTime -= DeltaSeconds;
		if (Notification.RemainingTime <= 0.0f)
		{
			HUD->ActiveNotifications.RemoveAt(i);
		}
	}

	int32 Used = 0;
	for (int32 i = HUD->ActiveNotifications.Num() - 1; i >= 0 && Used < NotificationWidgets.Num(); --i)
	{
		FNotificationWidgets& Entry = NotificationWidgets[Used];
		const FCWHUDNotification& Notification = HUD->ActiveNotifications[i];
		const float Alpha = FMath::Clamp(Notification.RemainingTime / 0.4f, 0.0f, 1.0f);

		Entry.Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Entry.Root->SetRenderOpacity(Alpha);
		Entry.Text->SetText(FText::FromString(Notification.Message));
		SetTextColor(Entry.Text, CWUITheme::TextPrimary);
		SetFontSize(Entry.Text, 14.0f * S);
		Entry.StripBox->SetHeightOverride(30.0f * S);
		Entry.TextBox->SetWidthOverride(FMath::Clamp(470.0f * S, 300.0f, ViewW - 120.0f));
		SetImageTint(Entry.Strip, Notification.Color);
		++Used;
	}
	for (int32 i = Used; i < NotificationWidgets.Num(); ++i)
	{
		NotificationWidgets[i].Root->SetVisibility(ESlateVisibility::Collapsed);
	}
	LastNotificationCount = HUD->ActiveNotifications.Num();
}

void UCWHUDRootWidget::RefreshControlsHelp(ACWHUD* HUD, float ViewH, float S)
{
	(void)ViewH;
	(void)S;
	ControlsBorder->SetVisibility(HUD->bShowControlsHelp
		? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}
