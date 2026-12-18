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
#include "UI/CWOverheadBarkWidget.h"
#include "UI/CWLootingController.h"
#include "UI/CWPauseMenuController.h"
#include "UI/CWDocumentController.h"
#include "UI/CWQuestLogController.h"
#include "UI/CWInventoryController.h"
#include "UI/CWDialogueController.h"
#include "UI/CWHUDCharacterSheetController.h"
#include "UI/CWHUDStatusController.h"
UCWHUDRootWidget::UCWHUDRootWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

TSharedRef<SWidget> UCWHUDRootWidget::RebuildWidget()
{
	EnsureProgrammaticWidgetTree();
	return Super::RebuildWidget();
}
void UCWHUDRootWidget::NativeConstruct()
{
	Super::NativeConstruct();
	EnsureProgrammaticWidgetTree();
}
void UCWHUDRootWidget::NativeDestruct()
{
	Super::NativeDestruct();
}
void UCWHUDRootWidget::EnsureProgrammaticWidgetTree()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("CWHUDWidgetTree"));
	}

	if (bProgrammaticTreeBuilt && WidgetTree->RootWidget)
	{
		return;
	}

	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("HUDRootCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = RootCanvas;

	if (!WhiteTexture)
	{
		WhiteTexture = UTexture2D::CreateTransient(1, 1, PF_B8G8R8A8);
		if (WhiteTexture && WhiteTexture->GetPlatformData() && WhiteTexture->GetPlatformData()->Mips.Num() > 0)
		{
			FTexture2DMipMap& Mip = WhiteTexture->GetPlatformData()->Mips[0];
			void* Data = Mip.BulkData.Lock(LOCK_READ_WRITE);
			if (Data)
			{
				FMemory::Memset(Data, 0xFF, 4);
			}
			Mip.BulkData.Unlock();
			WhiteTexture->UpdateResource();
		}
	}

	HUDLayer = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("HUDLayer"));
	HUDLayer->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* LayerSlot = RootCanvas->AddChildToCanvas(HUDLayer))
	{
		LayerSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		LayerSlot->SetAlignment(FVector2D(0.0f, 0.0f));
		LayerSlot->SetOffsets(FMargin(0.0f));
	}

	ModalLayer = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ModalLayer"));
	ModalLayer->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* LayerSlot = RootCanvas->AddChildToCanvas(ModalLayer))
	{
		LayerSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		LayerSlot->SetAlignment(FVector2D(0.0f, 0.0f));
		LayerSlot->SetOffsets(FMargin(0.0f));
	}

	NotificationLayer = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("NotificationLayer"));
	NotificationLayer->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* LayerSlot = RootCanvas->AddChildToCanvas(NotificationLayer))
	{
		LayerSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		LayerSlot->SetAlignment(FVector2D(0.0f, 0.0f));
		LayerSlot->SetOffsets(FMargin(0.0f));
	}

	BuildCompass();
	BuildQuestLog();
	BuildDialogue();
	BuildLooting();
	BuildPickpocketing();
	BuildPauseMenu();
	BuildSaveBrowser();
	BuildLoadBrowser();
	BuildInventory();
	BuildDocument();
	BuildCharacterSheet();
	BuildCrosshair();
	BuildStealthBadge();
	BuildPrompt();
	BuildSituationCard();
	BuildPerceptionLegend();
	BuildCombatPanel();
	BuildEnemyBar();
	BuildLockOn();
	BuildFloatingDamagePool();
	BuildOverheadBarkPool();
	BuildNotifications();
	BuildControlsHelp();

	QuestLogController = NewObject<UCWQuestLogController>(this);
	QuestLogController->Initialize(this);
	LootingController = NewObject<UCWLootingController>(this);
	LootingController->Initialize(this);
	PauseMenuController = NewObject<UCWPauseMenuController>(this);
	PauseMenuController->Initialize(this);
	DocumentController = NewObject<UCWDocumentController>(this);
	DocumentController->Initialize(this);
	RootInventoryController = NewObject<UCWInventoryController>(this);
	RootInventoryController->Initialize(nullptr);
	RootDialogueController = NewObject<UCWDialogueController>(this);
	RootDialogueController->Initialize(nullptr);
	CharacterSheetController = NewObject<UCWHUDCharacterSheetController>(this);
	StatusController = NewObject<UCWHUDStatusController>(this);

	bProgrammaticTreeBuilt = true;
}
UTextBlock* UCWHUDRootWidget::MakeText(const TCHAR* Name, int32 FontSize, const FLinearColor& Color, bool bShadow)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
	FSlateFontInfo FontInfo = Text->GetFont();
	FontInfo.Size = FontSize;
	Text->SetFont(FontInfo);
	Text->SetColorAndOpacity(FSlateColor(Color));
	Text->SetAutoWrapText(false);
	Text->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (bShadow)
	{
		Text->SetShadowOffset(FVector2D(1.0f, 1.0f));
		Text->SetShadowColorAndOpacity(CWUITheme::TextShadow);
	}
	return Text;
}
UImage* UCWHUDRootWidget::MakeImage(const TCHAR* Name, const FLinearColor& Color)
{
	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), Name);
	FSlateBrush Brush;
	Brush.SetResourceObject(WhiteTexture);
	Brush.DrawAs = ESlateBrushDrawType::Image;
	Brush.ImageSize = FVector2D(1.0f, 1.0f);
	Brush.TintColor = FSlateColor(Color);
	Image->SetBrush(Brush);
	Image->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	return Image;
}
UBorder* UCWHUDRootWidget::MakeBorder(const TCHAR* Name, const FLinearColor& Color, const FMargin& InPadding)
{
	UBorder* Border = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
	FSlateBrush Brush;
	Brush.SetResourceObject(WhiteTexture);
	Brush.DrawAs = ESlateBrushDrawType::Image;
	Brush.ImageSize = FVector2D(1.0f, 1.0f);
	Brush.TintColor = FSlateColor(Color);
	Border->SetBrush(Brush);
	Border->SetPadding(InPadding);
	Border->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	return Border;
}
UCanvasPanelSlot* UCWHUDRootWidget::AddToPanel(UCanvasPanel* Parent, UWidget* Child, const FAnchors& Anchors,
	const FVector2D& Alignment, const FVector2D& Position, const FVector2D& Size, bool bAutoSize)
{
	if (!Parent || !Child)
	{
		return nullptr;
	}
	UCanvasPanelSlot* CanvasSlot = Parent->AddChildToCanvas(Child);
	if (!CanvasSlot)
	{
		return nullptr;
	}
	CanvasSlot->SetAnchors(Anchors);
	CanvasSlot->SetAlignment(Alignment);
	if (bAutoSize)
	{
		CanvasSlot->SetAutoSize(true);
		CanvasSlot->SetPosition(Position);
	}
	else
	{
		CanvasSlot->SetPosition(Position);
		CanvasSlot->SetSize(Size);
	}
	return CanvasSlot;
}
UCanvasPanelSlot* UCWHUDRootWidget::AddToCanvas(UWidget* Child, const FAnchors& Anchors,
	const FVector2D& Alignment, const FVector2D& Position, const FVector2D& Size, bool bAutoSize)
{
	return AddToPanel(HUDLayer, Child, Anchors, Alignment, Position, Size, bAutoSize);
}
void UCWHUDRootWidget::RefreshThemeBrushes()
{
	bStaticBrushesApplied = false;
	LastInventoryCategoryFilter = -1;
}
bool UCWHUDRootWidget::ApplyTextureOrTint(UImage* Image, FName AssetId, const FLinearColor& FallbackTint,
	bool bNineSlice, float MaxCornerPx)
{
	if (!Image)
	{
		return false;
	}

	UTexture2D* Texture = nullptr;
	if (!AssetId.IsNone())
	{
		if (const TObjectPtr<UTexture2D>* OverridePtr = TextureOverrides.Find(AssetId))
		{
			Texture = OverridePtr->Get();
		}
	}
	if (!Texture)
	{
		UCWUIKitSubsystem* Kit = UCWUIKitSubsystem::Get(this);
		if (Kit && !AssetId.IsNone())
		{
			Texture = Kit->Resolve(AssetId);
		}
	}

	if (!Texture)
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(WhiteTexture);
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.ImageType = ESlateBrushImageType::FullColor;
		Brush.ImageSize = FVector2D(1.0f, 1.0f);
		Brush.TintColor = FSlateColor(FallbackTint);
		Image->SetBrush(Brush);
		return false;
	}

	Image->SetBrush(MakeAssetBrush(AssetId, FallbackTint, bNineSlice, CWUITheme::SpriteNormal, MaxCornerPx));
	return true;
}
FSlateBrush UCWHUDRootWidget::MakeAssetBrush(FName AssetId, const FLinearColor& FallbackTint,
	bool bNineSlice, const FLinearColor& AssetTint, float MaxCornerPx) const
{
	FSlateBrush Brush;
	UTexture2D* Texture = nullptr;
	if (!AssetId.IsNone())
	{
		if (const TObjectPtr<UTexture2D>* OverridePtr = TextureOverrides.Find(AssetId))
		{
			Texture = OverridePtr->Get();
		}
	}
	UCWUIKitSubsystem* Kit = UCWUIKitSubsystem::Get(this);
	if (!Texture && Kit && !AssetId.IsNone())
	{
		Texture = Kit->Resolve(AssetId);
	}

	if (!Texture)
	{
		Brush.SetResourceObject(WhiteTexture);
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.ImageType = ESlateBrushImageType::FullColor;
		Brush.ImageSize = FVector2D(1.0f, 1.0f);
		Brush.TintColor = FSlateColor(FallbackTint);
		return Brush;
	}

	const float TexW = static_cast<float>(FMath::Max(1, Texture->GetSizeX()));
	const float TexH = static_cast<float>(FMath::Max(1, Texture->GetSizeY()));
	Brush.SetResourceObject(Texture);
	Brush.ImageType = ESlateBrushImageType::FullColor;
	Brush.Tiling = ESlateBrushTileType::NoTile;
	Brush.Mirroring = ESlateBrushMirrorType::NoMirror;
	Brush.ImageSize = FVector2D(TexW, TexH);
	Brush.TintColor = FSlateColor(AssetTint);

	FVector4 Margins;
	bool bHasMargins = false;
	if (bNineSlice && !AssetId.IsNone())
	{
		if (const FVector4* OverrideMargins = NineSliceMarginOverrides.Find(AssetId))
		{
			Margins = *OverrideMargins;
			bHasMargins = (Margins.X > 0.0f || Margins.Y > 0.0f || Margins.Z > 0.0f || Margins.W > 0.0f);
		}
		else if (Kit && Kit->GetNineSlice(AssetId, Margins))
		{
			bHasMargins = true;
		}
	}
	if (bHasMargins)
	{
		Brush.DrawAs = ESlateBrushDrawType::Box;
		const float UvL = FMath::Clamp(Margins.X / TexW, 0.0f, 0.45f);
		const float UvT = FMath::Clamp(Margins.Y / TexH, 0.0f, 0.45f);
		const float UvR = FMath::Clamp(Margins.Z / TexW, 0.0f, 0.45f);
		const float UvB = FMath::Clamp(Margins.W / TexH, 0.0f, 0.45f);
		Brush.Margin = FMargin(UvL, UvT, UvR, UvB);

		const float MaxMarginSrc = FMath::Max(FMath::Max(Margins.X, Margins.Z), FMath::Max(Margins.Y, Margins.W));
		if (MaxCornerPx > 0.0f && MaxMarginSrc > MaxCornerPx)
		{
			const float CornerScale = MaxCornerPx / MaxMarginSrc;
			Brush.ImageSize = FVector2D(FMath::Max(1.0f, TexW * CornerScale), FMath::Max(1.0f, TexH * CornerScale));
		}
	}
	else
	{
		Brush.DrawAs = ESlateBrushDrawType::Image;
	}
	return Brush;
}
UButton* UCWHUDRootWidget::MakeButton(const TCHAR* Name, FName NormalAssetId, FName HoverAssetId,
	const FLinearColor& FallbackNormal, const FLinearColor& FallbackHovered, bool bNineSlice,
	const FLinearColor& NormalAssetTint, const FLinearColor& HoverAssetTint)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
	const float CornerCap = bNineSlice ? BtnMaxCornerPxOverride : 0.0f;
	FButtonStyle Style;
	Style.SetNormal(MakeAssetBrush(NormalAssetId, FallbackNormal, bNineSlice, NormalAssetTint, CornerCap));
	Style.SetHovered(MakeAssetBrush(HoverAssetId, FallbackHovered, bNineSlice, HoverAssetTint, CornerCap));
	Style.SetPressed(MakeAssetBrush(HoverAssetId, FallbackHovered, bNineSlice, HoverAssetTint, CornerCap));
	Style.SetDisabled(MakeAssetBrush(NormalAssetId, FallbackNormal, bNineSlice, NormalAssetTint, CornerCap));
	Style.SetNormalPadding(FMargin(0.0f));
	Style.SetPressedPadding(FMargin(0.0f));
	Button->SetStyle(Style);
	Button->SetClickMethod(EButtonClickMethod::MouseDown);
	Button->SetBackgroundColor(FLinearColor::White);
	Button->SetCursor(EMouseCursor::Hand);
	Button->SetVisibility(ESlateVisibility::Visible);
	return Button;
}
float UCWHUDRootWidget::EstimateTextWidth(const FString& Text, float FontSize)
{
	float Width = 0.0f;
	for (int32 i = 0; i < Text.Len(); ++i)
	{
		const TCHAR Ch = Text[i];
		Width += (Ch > 0x2E80) ? FontSize : FontSize * 0.56f;
	}
	return Width;
}
FString UCWHUDRootWidget::FormatLifecycleBadge(uint8 Lifecycle)
{
	switch (static_cast<ECWQuestLifecycle>(Lifecycle))
	{
	case ECWQuestLifecycle::Active:   return TEXT("活跃");
	case ECWQuestLifecycle::Resolved: return TEXT("已解决");
	case ECWQuestLifecycle::Failed:   return TEXT("已失败");
	default:                          return TEXT("潜伏");
	}
}
FString UCWHUDRootWidget::FormatObjectiveStateBadge(uint8 State)
{
	switch (static_cast<ECWQuestObjectiveState>(State))
	{
	case ECWQuestObjectiveState::Active:                        return TEXT("[进行中]");
	case ECWQuestObjectiveState::Completed:                     return TEXT("[已完成]");
	case ECWQuestObjectiveState::Invalidated:                   return TEXT("[前提已破坏]");
	case ECWQuestObjectiveState::SkippedResolved:               return TEXT("[已跳过收束]");
	case ECWQuestObjectiveState::ActivePendingNarrativeCatchup: return TEXT("[待叙事补述]");
	default:                                                    return TEXT("[未激活]");
	}
}
static int32 CountWidgetsRecursive(const UWidget* Widget)
{
	if (!Widget)
	{
		return 0;
	}
	int32 Count = 1;
	if (const UPanelWidget* Panel = Cast<UPanelWidget>(Widget))
	{
		for (int32 i = 0; i < Panel->GetChildrenCount(); ++i)
		{
			Count += CountWidgetsRecursive(Panel->GetChildAt(i));
		}
	}
	return Count;
}

int32 UCWHUDRootWidget::CountWidgets() const
{
	return WidgetTree ? CountWidgetsRecursive(WidgetTree->RootWidget) : 0;
}
void UCWHUDRootWidget::DumpProbeJson(const TSharedRef<FJsonObject>& Out) const
{
	Out->SetBoolField(TEXT("tree_built"), bProgrammaticTreeBuilt);
	Out->SetNumberField(TEXT("widget_count"), CountWidgets());
	Out->SetNumberField(TEXT("viewport_w"), LastViewSize.X);
	Out->SetNumberField(TEXT("viewport_h"), LastViewSize.Y);
	Out->SetNumberField(TEXT("ui_scale"), LastUIScale);
	Out->SetNumberField(TEXT("visible_compass_ticks"), LastVisibleTickCount);
	Out->SetNumberField(TEXT("notification_count"), LastNotificationCount);
	Out->SetBoolField(TEXT("enemy_bar_visible"), bLastEnemyVisible);
	Out->SetBoolField(TEXT("hud_visible"), bLastHUDVisible);
	Out->SetBoolField(TEXT("quest_log_visible"), bLastQuestLogVisible);
	Out->SetBoolField(TEXT("quest_log_umg_active"), bLastQuestLogUMGActive);
	Out->SetNumberField(TEXT("quest_log_quest_count"), LastQuestLogQuestCount);
	Out->SetNumberField(TEXT("quest_log_objective_count"), LastQuestLogObjectiveCount);
	Out->SetBoolField(TEXT("dialogue_visible"), bLastDialogueVisible);
	Out->SetBoolField(TEXT("dialogue_umg_active"), bLastDialogueUMGActive);
	Out->SetBoolField(TEXT("dialogue_scene_mode"), bLastDialogueSceneMode);
	Out->SetBoolField(TEXT("dialogue_history_open"), bLastDialogueHistoryOpen);
	Out->SetBoolField(TEXT("dialogue_typewriter_complete"), bLastDialogueTypewriterComplete);
	Out->SetNumberField(TEXT("dialogue_choice_count"), LastDialogueChoiceCount);
	Out->SetNumberField(TEXT("dialogue_visible_choice_count"), LastDialogueVisibleChoiceCount);
	Out->SetNumberField(TEXT("dialogue_history_count"), LastDialogueHistoryCount);
	Out->SetStringField(TEXT("dialogue_speaker"), LastDialogueSpeaker);
	Out->SetStringField(TEXT("dialogue_subtitle"), LastDialogueSubtitle);
	Out->SetStringField(TEXT("dialogue_body_preview"), LastDialogueBodyPreview);
	Out->SetBoolField(TEXT("dialogue_wbp_active"), CustomDialogueWidget != nullptr);
	Out->SetBoolField(TEXT("inventory_wbp_active"), CustomInventoryScreenWidget != nullptr);
	Out->SetBoolField(TEXT("document_wbp_active"), CustomDocumentReaderWidget != nullptr);
	Out->SetBoolField(TEXT("quest_log_wbp_active"), CustomQuestLogWidget != nullptr);
	Out->SetBoolField(TEXT("pause_menu_wbp_active"), CustomPauseMenuWidget != nullptr);
	Out->SetBoolField(TEXT("looting_wbp_active"), CustomLootingWidget != nullptr);
	Out->SetBoolField(TEXT("character_sheet_wbp_active"), CustomCharacterSheetWidget != nullptr);
	Out->SetBoolField(TEXT("all_modal_wbp_active"),
		CustomDialogueWidget != nullptr
		&& CustomInventoryScreenWidget != nullptr
		&& CustomDocumentReaderWidget != nullptr
		&& CustomQuestLogWidget != nullptr
		&& CustomPauseMenuWidget != nullptr
		&& CustomLootingWidget != nullptr
		&& CustomCharacterSheetWidget != nullptr);
	Out->SetNumberField(TEXT("overhead_bark_wbp_count"), CustomOverheadBarkWidgets.Num());
	int32 VisibleOverheadBarkCount = 0;
	for (const TObjectPtr<UCWOverheadBarkWidget>& BarkWidget : CustomOverheadBarkWidgets)
	{
		if (BarkWidget && BarkWidget->GetVisibility() != ESlateVisibility::Collapsed)
		{
			++VisibleOverheadBarkCount;
		}
	}
	Out->SetNumberField(TEXT("visible_overhead_bark_count"), VisibleOverheadBarkCount);
	Out->SetBoolField(TEXT("looting_visible"), bLastLootVisible);
	Out->SetBoolField(TEXT("looting_umg_active"), bLastLootUMGActive);
	Out->SetStringField(TEXT("looting_title"), LastLootTitle);
	Out->SetStringField(TEXT("looting_empty"), LastLootEmpty);
	Out->SetNumberField(TEXT("looting_item_count"), LastLootItemCount);
	Out->SetNumberField(TEXT("looting_visible_item_count"), LastLootVisibleItemCount);
	Out->SetBoolField(TEXT("pickpocket_visible"), bLastPickpocketVisible);
	Out->SetBoolField(TEXT("pickpocket_umg_active"), bLastPickpocketUMGActive);
	Out->SetBoolField(TEXT("pickpocket_plant_tab"), bLastPickpocketPlantTab);
	Out->SetStringField(TEXT("pickpocket_title"), LastPickpocketTitle);
	Out->SetNumberField(TEXT("pickpocket_steal_count"), LastPickpocketStealCount);
	Out->SetNumberField(TEXT("pickpocket_visible_steal_count"), LastPickpocketVisibleStealCount);
	Out->SetNumberField(TEXT("pickpocket_plant_count"), LastPickpocketPlantCount);
	Out->SetBoolField(TEXT("pause_visible"), bLastPauseVisible);
	Out->SetBoolField(TEXT("pause_umg_active"), bLastPauseUMGActive);
	Out->SetStringField(TEXT("pause_mode"), LastPauseMode);
	Out->SetStringField(TEXT("pause_summary"), LastPauseSummary);
	Out->SetNumberField(TEXT("pause_button_count"), LastPauseButtonCount);
	Out->SetBoolField(TEXT("save_browser_visible"), bLastSaveBrowserVisible);
	Out->SetNumberField(TEXT("save_slot_count"), LastSaveSlotCount);
	Out->SetNumberField(TEXT("save_visible_slot_count"), LastSaveVisibleSlotCount);
	Out->SetBoolField(TEXT("load_browser_visible"), bLastLoadBrowserVisible);
	Out->SetNumberField(TEXT("load_slot_count"), LastLoadSlotCount);
	Out->SetNumberField(TEXT("load_visible_slot_count"), LastLoadVisibleSlotCount);
	Out->SetBoolField(TEXT("inventory_visible"), bLastInventoryVisible);
	Out->SetBoolField(TEXT("inventory_umg_active"), bLastInventoryUMGActive);
	Out->SetStringField(TEXT("inventory_selected_name"), LastInventorySelectedName);
	Out->SetNumberField(TEXT("inventory_total_count"), LastInventoryTotalCount);
	Out->SetNumberField(TEXT("inventory_filtered_count"), LastInventoryFilteredCount);
	Out->SetNumberField(TEXT("inventory_visible_slot_count"), LastInventoryVisibleSlotCount);
	Out->SetNumberField(TEXT("inventory_filter_index"), LastInventoryFilterIndex);
	Out->SetBoolField(TEXT("document_visible"), bLastDocumentVisible);
	Out->SetBoolField(TEXT("document_umg_active"), bLastDocumentUMGActive);
	Out->SetStringField(TEXT("document_title"), LastDocumentTitle);
	Out->SetStringField(TEXT("document_body_preview"), LastDocumentBodyPreview);
	Out->SetBoolField(TEXT("document_threat"), bLastDocumentThreat);
	Out->SetBoolField(TEXT("character_sheet_visible"), bLastCharacterSheetVisible);
	Out->SetBoolField(TEXT("character_sheet_umg_active"), bLastCharacterSheetUMGActive);
	Out->SetStringField(TEXT("character_sheet_name"), LastCharacterSheetName);
	Out->SetNumberField(TEXT("character_sheet_level"), LastCharacterSheetLevel);
	Out->SetNumberField(TEXT("character_sheet_stat_count"), LastCharacterSheetStatCount);
	Out->SetNumberField(TEXT("character_sheet_skill_count"), LastCharacterSheetSkillCount);
	Out->SetNumberField(TEXT("character_sheet_unassigned_stat_points"),
		LastCharacterSheetUnassignedStatPoints);
	Out->SetNumberField(TEXT("character_sheet_unassigned_skill_points"),
		LastCharacterSheetUnassignedSkillPoints);
	Out->SetNumberField(TEXT("character_sheet_bounty"), LastCharacterSheetBounty);
	Out->SetStringField(TEXT("situation_title"), LastSituationTitle);
	Out->SetStringField(TEXT("prompt_text"), LastPromptText);
	Out->SetStringField(TEXT("combat_state"), LastCombatState);

	TArray<TSharedPtr<FJsonValue>> LineArray;
	for (const FString& Line : LastSituationLines)
	{
		LineArray.Add(MakeShared<FJsonValueString>(Line));
	}
	Out->SetArrayField(TEXT("situation_lines"), LineArray);
}
