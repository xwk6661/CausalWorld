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
	BuildNotifications();
	BuildControlsHelp();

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

void UCWHUDRootWidget::BuildQuestLog()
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

	QuestLogScrim = MakeImage(TEXT("QuestLogScrim"), CWUITheme::ScreenScrim);
	AddFill(ModalLayer, QuestLogScrim);

	QuestLogPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("QuestLogPanel"));
	QuestLogPanel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	AddToPanel(ModalLayer, QuestLogPanel, FAnchors(0.5f, 0.5f, 0.5f, 0.5f),
		FVector2D(0.5f, 0.5f), FVector2D::ZeroVector, FVector2D(780.0f, 540.0f));

	QuestLogPanelBg = MakeImage(TEXT("QuestLogPanelBg"), CWUITheme::FallbackPanelBg);
	AddFill(QuestLogPanel, QuestLogPanelBg);

	QuestLogHeaderBg = MakeImage(TEXT("QuestLogHeaderBg"), CWUITheme::FallbackCardBg);
	AddToPanel(QuestLogPanel, QuestLogHeaderBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(24.0f, 28.0f), FVector2D(0.0f, 46.0f));

	QuestLogSubBg = MakeImage(TEXT("QuestLogSubBg"), CWUITheme::FallbackSubBg);
	AddToPanel(QuestLogPanel, QuestLogSubBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(24.0f, 82.0f), FVector2D(0.0f, 0.0f));

	QuestLogTitle = MakeText(TEXT("QuestLogTitle"), 22, CWUITheme::GoldTitle);
	QuestLogTitle->SetText(FText::FromString(TEXT("因果任务图谱")));
	AddToPanel(QuestLogPanel, QuestLogTitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(38.0f, 40.0f), FVector2D(360.0f, 30.0f));

	QuestLogSubtitle = MakeText(TEXT("QuestLogSubtitle"), 11, CWUITheme::TextMuted);
	QuestLogSubtitle->SetText(FText::FromString(TEXT("Dynamic Quest Web")));
	QuestLogSubtitle->SetJustification(ETextJustify::Right);
	AddToPanel(QuestLogPanel, QuestLogSubtitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(400.0f, 46.0f), FVector2D(280.0f, 20.0f));

	QuestLogScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("QuestLogScroll"));
	QuestLogScroll->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	QuestLogScroll->SetScrollBarVisibility(ESlateVisibility::Visible);
	AddToPanel(QuestLogPanel, QuestLogScroll, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(38.0f, 94.0f), FVector2D(-76.0f, -148.0f));

	QuestLogList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("QuestLogList"));
	QuestLogList->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	QuestLogScroll->AddChild(QuestLogList);

	QuestLogEmpty = MakeText(TEXT("QuestLogEmpty"), 13, CWUITheme::TextMuted);
	QuestLogEmpty->SetText(FText::FromString(TEXT("当前没有可追踪的任务。")));
	QuestLogEmpty->SetVisibility(ESlateVisibility::Collapsed);
	QuestLogList->AddChildToVerticalBox(QuestLogEmpty);

	constexpr int32 RowPoolSize = 12;
	constexpr int32 ObjectivePoolSize = 4;
	QuestLogRows.Reserve(RowPoolSize);
	for (int32 RowIndex = 0; RowIndex < RowPoolSize; ++RowIndex)
	{
		FQuestLogRowWidgets Row;
		Row.RootSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(),
			*FString::Printf(TEXT("QuestLogRowSize_%d"), RowIndex));
		Row.RootSize->SetHeightOverride(76.0f);
		Row.RootSize->SetVisibility(ESlateVisibility::Collapsed);
		if (UVerticalBoxSlot* RowSlot = QuestLogList->AddChildToVerticalBox(Row.RootSize))
		{
			RowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
		}

		Row.Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),
			*FString::Printf(TEXT("QuestLogRowCanvas_%d"), RowIndex));
		Row.Canvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Row.RootSize->SetContent(Row.Canvas);

		Row.CardBg = MakeImage(*FString::Printf(TEXT("QuestLogRowBg_%d"), RowIndex), CWUITheme::FallbackCardBg);
		AddFill(Row.Canvas, Row.CardBg);

		Row.QuestIcon = MakeImage(*FString::Printf(TEXT("QuestLogRowIcon_%d"), RowIndex), CWUITheme::GoldTitle);
		Row.QuestIcon->SetVisibility(ESlateVisibility::Collapsed);
		AddToPanel(Row.Canvas, Row.QuestIcon, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(10.0f, 7.0f), FVector2D(20.0f, 20.0f));

		Row.Title = MakeText(*FString::Printf(TEXT("QuestLogRowTitle_%d"), RowIndex), 16, CWUITheme::GoldTitle);
		AddToPanel(Row.Canvas, Row.Title, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(36.0f, 7.0f), FVector2D(520.0f, 24.0f));

		Row.Epoch = MakeText(*FString::Printf(TEXT("QuestLogRowEpoch_%d"), RowIndex), 11, CWUITheme::TextMuted);
		AddToPanel(Row.Canvas, Row.Epoch, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(180.0f, 11.0f), FVector2D::ZeroVector, true);

		Row.Pill = MakeBorder(*FString::Printf(TEXT("QuestLogRowPill_%d"), RowIndex),
			CWUITheme::ObsidianPanelBg, FMargin(8.0f, 2.0f));
		AddToPanel(Row.Canvas, Row.Pill, FAnchors(1.0f, 0.0f, 1.0f, 0.0f),
			FVector2D(1.0f, 0.0f), FVector2D(-12.0f, 8.0f), FVector2D::ZeroVector, true);

		Row.PillText = MakeText(*FString::Printf(TEXT("QuestLogRowPillText_%d"), RowIndex), 11, CWUITheme::CyanAccent);
		Row.PillText->SetJustification(ETextJustify::Center);
		Row.Pill->SetContent(Row.PillText);

		Row.Objectives.Reserve(ObjectivePoolSize);
		for (int32 ObjIndex = 0; ObjIndex < ObjectivePoolSize; ++ObjIndex)
		{
			FQuestLogObjectiveWidgets Obj;
			Obj.Icon = MakeImage(*FString::Printf(TEXT("QuestLogObjIcon_%d_%d"), RowIndex, ObjIndex),
				CWUITheme::TextPrimary);
			Obj.Icon->SetVisibility(ESlateVisibility::Collapsed);
			AddToPanel(Row.Canvas, Obj.Icon, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
				FVector2D(0.0f, 0.0f), FVector2D(24.0f, 0.0f), FVector2D(15.0f, 15.0f));

			Obj.Text = MakeText(*FString::Printf(TEXT("QuestLogObjText_%d_%d"), RowIndex, ObjIndex),
				12, CWUITheme::TextPrimary);
			Obj.Text->SetClipping(EWidgetClipping::ClipToBounds);
			AddToPanel(Row.Canvas, Obj.Text, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
				FVector2D(0.0f, 0.0f), FVector2D(46.0f, 0.0f), FVector2D(400.0f, 18.0f));
			Row.Objectives.Add(Obj);
		}

		QuestLogRows.Add(Row);
	}

	QuestLogFooter = MakeText(TEXT("QuestLogFooter"), 12, CWUITheme::TextSecondary);
	QuestLogFooter->SetText(FText::FromString(TEXT("[J / Esc] 关闭任务日志")));
	AddToPanel(QuestLogPanel, QuestLogFooter, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(30.0f, 500.0f), FVector2D(320.0f, 20.0f));
}

void UCWHUDRootWidget::BuildDialogue()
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

	DialoguePanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("DialoguePanel"));
	DialoguePanel->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(ModalLayer, DialoguePanel, FAnchors(0.5f, 1.0f, 0.5f, 1.0f),
		FVector2D(0.5f, 1.0f), FVector2D(0.0f, -16.0f), FVector2D(980.0f, 428.0f));

	DialoguePanelBg = MakeImage(TEXT("DialoguePanelBg"), CWUITheme::FallbackPanelBg);
	AddFill(DialoguePanel, DialoguePanelBg);

	DialogueHeaderBg = MakeImage(TEXT("DialogueHeaderBg"), FLinearColor(0.045f, 0.062f, 0.095f, 0.98f));
	AddToPanel(DialoguePanel, DialogueHeaderBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(24.0f, 28.0f), FVector2D(0.0f, 44.0f));

	DialogueHeaderBadge = MakeBorder(TEXT("DialogueHeaderBadge"),
		FLinearColor(0.65f, 0.48f, 0.16f, 0.95f), FMargin(0.0f));
	DialogueHeaderBadge->SetHorizontalAlignment(HAlign_Center);
	DialogueHeaderBadge->SetVerticalAlignment(VAlign_Center);
	DialogueHeaderBadge->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(DialoguePanel, DialogueHeaderBadge, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(24.0f, 24.0f));

	DialogueHeaderBadgeText = MakeText(TEXT("DialogueHeaderBadgeText"), 14, FLinearColor::White);
	DialogueHeaderBadgeText->SetJustification(ETextJustify::Center);
	DialogueHeaderBadge->SetContent(DialogueHeaderBadgeText);

	DialoguePortrait = MakeImage(TEXT("DialoguePortrait"), CWUITheme::GoldTitle);
	DialoguePortrait->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(DialoguePanel, DialoguePortrait, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(30.0f, 30.0f));

	DialogueCrest = MakeImage(TEXT("DialogueCrest"), CWUITheme::GoldTitle);
	DialogueCrest->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(DialoguePanel, DialogueCrest, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(18.0f, 18.0f));

	DialogueTitle = MakeText(TEXT("DialogueTitle"), 18, CWUITheme::GoldTitle);
	AddToPanel(DialoguePanel, DialogueTitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(300.0f, 26.0f));

	DialogueEmotionIcon = MakeImage(TEXT("DialogueEmotionIcon"), CWUITheme::TextSecondary);
	DialogueEmotionIcon->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(DialoguePanel, DialogueEmotionIcon, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(18.0f, 18.0f));

	DialogueSubtitle = MakeText(TEXT("DialogueSubtitle"), 11, CWUITheme::TextSecondary);
	AddToPanel(DialoguePanel, DialogueSubtitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(280.0f, 20.0f));

	DialogueHistoryButton = MakeButton(TEXT("DialogueHistoryButton"),
		TEXT("UI_Btn_PrimaryNormal"), TEXT("UI_Btn_PrimaryHover"),
		FLinearColor(0.08f, 0.11f, 0.17f, 0.92f), FLinearColor(0.24f, 0.40f, 0.56f, 0.95f), true);
	DialogueHistoryButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleDialogueHistoryToggleClicked);
	DialogueHistoryButtonText = MakeText(TEXT("DialogueHistoryButtonText"), 12, CWUITheme::TextPrimary);
	CenterButtonText(DialogueHistoryButton, DialogueHistoryButtonText);
	AddToPanel(DialoguePanel, DialogueHistoryButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(112.0f, 26.0f));

	DialogueCloseButton = MakeButton(TEXT("DialogueCloseButton"),
		TEXT("UI_Btn_DangerNormal"), TEXT("UI_Btn_DangerHover"),
		FLinearColor(0.10f, 0.13f, 0.18f, 0.90f), FLinearColor(0.75f, 0.18f, 0.18f, 0.95f), true);
	DialogueCloseButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleDialogueCloseClicked);
	DialogueCloseButtonText = MakeText(TEXT("DialogueCloseButtonText"), 12, CWUITheme::TextPrimary);
	DialogueCloseButtonText->SetText(FText::FromString(TEXT("✕ 离开 [Esc]")));
	CenterButtonText(DialogueCloseButton, DialogueCloseButtonText);
	AddToPanel(DialoguePanel, DialogueCloseButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(104.0f, 26.0f));

	DialogueContentPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("DialogueContentPanel"));
	DialogueContentPanel->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	AddToPanel(DialoguePanel, DialogueContentPanel, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f));

	DialogueSpeechBg = MakeImage(TEXT("DialogueSpeechBg"), CWUITheme::FallbackSubBg);
	AddToPanel(DialogueContentPanel, DialogueSpeechBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(0.0f, 140.0f));

	DialogueSpeechAccent = MakeImage(TEXT("DialogueSpeechAccent"), CWUITheme::GoldBorder);
	AddToPanel(DialogueContentPanel, DialogueSpeechAccent, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(4.0f, 140.0f));

	DialogueCueText = MakeText(TEXT("DialogueCueText"), 12, FLinearColor(0.76f, 0.72f, 0.56f, 0.95f));
	DialogueCueText->SetAutoWrapText(true);
	DialogueCueText->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(DialogueContentPanel, DialogueCueText, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(16.0f, 10.0f), FVector2D(0.0f, 30.0f));

	DialogueBodyText = MakeText(TEXT("DialogueBodyText"), 14, CWUITheme::TextPrimary);
	DialogueBodyText->SetAutoWrapText(true);
	AddToPanel(DialogueContentPanel, DialogueBodyText, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(16.0f, 10.0f), FVector2D(0.0f, 112.0f));

	DialogueSkipHint = MakeText(TEXT("DialogueSkipHint"), 10, FLinearColor(0.75f, 0.78f, 0.85f, 0.75f), false);
	DialogueSkipHint->SetText(FText::FromString(TEXT("▸ 点击文本区域快进全文")));
	DialogueSkipHint->SetJustification(ETextJustify::Right);
	DialogueSkipHint->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(DialogueContentPanel, DialogueSkipHint, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 118.0f), FVector2D(220.0f, 20.0f));

	DialogueSpeechButton = MakeButton(TEXT("DialogueSpeechButton"), NAME_None, NAME_None,
		FLinearColor(0.0f, 0.0f, 0.0f, 0.0f), FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
	DialogueSpeechButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleDialogueSpeechClicked);
	DialogueSpeechButton->SetVisibility(ESlateVisibility::Visible);
	AddToPanel(DialogueContentPanel, DialogueSpeechButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(0.0f, 140.0f));

	DialogueChoices.Reserve(4);
	for (int32 ChoiceIndex = 0; ChoiceIndex < 4; ++ChoiceIndex)
	{
		FDialogueChoiceWidgets Choice;
		Choice.Button = MakeButton(*FString::Printf(TEXT("DialogueChoiceButton_%d"), ChoiceIndex),
			TEXT("UI_Card_DialogueNormal"), TEXT("UI_Card_DialogueHover"),
			CWUITheme::FallbackCardBg, CWUITheme::FallbackCardHover, true);
		switch (ChoiceIndex)
		{
		case 0: Choice.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleDialogueOption0Clicked); break;
		case 1: Choice.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleDialogueOption1Clicked); break;
		case 2: Choice.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleDialogueOption2Clicked); break;
		default: Choice.Button->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleDialogueOption3Clicked); break;
		}
		AddToPanel(DialogueContentPanel, Choice.Button, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(0.0f, 44.0f));

		Choice.ContentCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),
			*FString::Printf(TEXT("DialogueChoiceCanvas_%d"), ChoiceIndex));
		Choice.ContentCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Choice.Button->SetContent(Choice.ContentCanvas);
		if (UButtonSlot* ButtonSlot = Cast<UButtonSlot>(Choice.ContentCanvas->Slot))
		{
			ButtonSlot->SetPadding(FMargin(0.0f));
			ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
			ButtonSlot->SetVerticalAlignment(VAlign_Fill);
		}

		Choice.Accent = MakeImage(*FString::Printf(TEXT("DialogueChoiceAccent_%d"), ChoiceIndex), CWUITheme::GoldTitle);
		Choice.Accent->SetVisibility(ESlateVisibility::Collapsed);
		AddToPanel(Choice.ContentCanvas, Choice.Accent, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(5.0f, 44.0f));

		Choice.HotkeyBg = MakeImage(*FString::Printf(TEXT("DialogueChoiceHotkeyBg_%d"), ChoiceIndex),
			FLinearColor(0.10f, 0.13f, 0.19f, 1.0f));
		ApplyTextureOrTint(Choice.HotkeyBg, TEXT("UI_Badge_HotkeySquare"), FLinearColor(0.10f, 0.13f, 0.19f, 1.0f));
		AddToPanel(Choice.ContentCanvas, Choice.HotkeyBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(10.0f, 9.0f), FVector2D(32.0f, 26.0f));

		Choice.HotkeyText = MakeText(*FString::Printf(TEXT("DialogueChoiceHotkey_%d"), ChoiceIndex), 14, CWUITheme::GoldTitle);
		Choice.HotkeyText->SetText(FText::FromString(FString::FromInt(ChoiceIndex + 1)));
		Choice.HotkeyText->SetJustification(ETextJustify::Center);
		AddToPanel(Choice.ContentCanvas, Choice.HotkeyText, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(10.0f, 9.0f), FVector2D(32.0f, 26.0f));

		Choice.ChoiceText = MakeText(*FString::Printf(TEXT("DialogueChoiceText_%d"), ChoiceIndex),
			16, FLinearColor(0.95f, 0.96f, 0.98f));
		Choice.ChoiceText->SetClipping(EWidgetClipping::ClipToBounds);
		Choice.ChoiceText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		AddToPanel(Choice.ContentCanvas, Choice.ChoiceText, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(54.0f, 9.0f), FVector2D(560.0f, 26.0f));

		Choice.TagPill = MakeBorder(*FString::Printf(TEXT("DialogueChoiceTagPill_%d"), ChoiceIndex),
			CWUITheme::ObsidianPanelBg, FMargin(8.0f, 2.0f));
		Choice.TagPill->SetVisibility(ESlateVisibility::Collapsed);
		AddToPanel(Choice.ContentCanvas, Choice.TagPill, FAnchors(1.0f, 0.0f, 1.0f, 0.0f),
			FVector2D(1.0f, 0.0f), FVector2D(-14.0f, 9.0f), FVector2D(76.0f, 24.0f));

		Choice.TagText = MakeText(*FString::Printf(TEXT("DialogueChoiceTagText_%d"), ChoiceIndex), 11,
			FLinearColor(0.65f, 0.72f, 0.80f));
		Choice.TagText->SetJustification(ETextJustify::Center);
		Choice.TagPill->SetContent(Choice.TagText);

		DialogueChoices.Add(Choice);
	}

	DialogueScrollUpButton = MakeButton(TEXT("DialogueScrollUpButton"),
		TEXT("UI_Badge_HotkeySquare"), TEXT("UI_Badge_HotkeySquare"),
		FLinearColor(0.06f, 0.08f, 0.12f, 0.88f), FLinearColor(0.18f, 0.22f, 0.30f, 0.95f), true,
		CWUITheme::SpriteNormal, CWUITheme::SpriteHover);
	DialogueScrollUpButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleDialogueScrollUpClicked);
	DialogueScrollUpText = MakeText(TEXT("DialogueScrollUpText"), 11, CWUITheme::GoldTitle);
	DialogueScrollUpText->SetText(FText::FromString(TEXT("▲")));
	CenterButtonText(DialogueScrollUpButton, DialogueScrollUpText);
	AddToPanel(DialogueContentPanel, DialogueScrollUpButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 150.0f), FVector2D(22.0f, 20.0f));

	DialogueScrollDownButton = MakeButton(TEXT("DialogueScrollDownButton"),
		TEXT("UI_Badge_HotkeySquare"), TEXT("UI_Badge_HotkeySquare"),
		FLinearColor(0.06f, 0.08f, 0.12f, 0.88f), FLinearColor(0.18f, 0.22f, 0.30f, 0.95f), true,
		CWUITheme::SpriteNormal, CWUITheme::SpriteHover);
	DialogueScrollDownButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleDialogueScrollDownClicked);
	DialogueScrollDownText = MakeText(TEXT("DialogueScrollDownText"), 11, CWUITheme::GoldTitle);
	DialogueScrollDownText->SetText(FText::FromString(TEXT("▼")));
	CenterButtonText(DialogueScrollDownButton, DialogueScrollDownText);
	AddToPanel(DialogueContentPanel, DialogueScrollDownButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 318.0f), FVector2D(22.0f, 20.0f));

	DialogueScrollHint = MakeText(TEXT("DialogueScrollHint"), 10, FLinearColor(0.72f, 0.78f, 0.86f, 0.90f));
	DialogueScrollHint->SetJustification(ETextJustify::Right);
	DialogueScrollHint->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(DialogueContentPanel, DialogueScrollHint, FAnchors(1.0f, 0.0f, 1.0f, 0.0f),
		FVector2D(1.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(220.0f, 20.0f));

	DialogueHistoryPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("DialogueHistoryPanel"));
	DialogueHistoryPanel->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(DialogueContentPanel, DialogueHistoryPanel, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f));

	DialogueHistoryBg = MakeImage(TEXT("DialogueHistoryBg"), FLinearColor(0.015f, 0.020f, 0.032f, 0.96f));
	AddFill(DialogueHistoryPanel, DialogueHistoryBg);

	DialogueHistoryTopLine = MakeImage(TEXT("DialogueHistoryTopLine"), CWUITheme::GoldBorder);
	AddToPanel(DialogueHistoryPanel, DialogueHistoryTopLine, FAnchors(0.0f, 0.0f, 1.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(0.0f, 1.2f));

	DialogueHistoryTitle = MakeText(TEXT("DialogueHistoryTitle"), 12, CWUITheme::GoldTitle);
	DialogueHistoryTitle->SetText(FText::FromString(TEXT("对话记录时间线（供回溯查证，再次点击右上角「记录」或按 [Esc] 返回）")));
	AddToPanel(DialogueHistoryPanel, DialogueHistoryTitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(14.0f, 8.0f), FVector2D(700.0f, 20.0f));

	DialogueHistoryUpButton = MakeButton(TEXT("DialogueHistoryUpButton"),
		TEXT("UI_Badge_HotkeySquare"), TEXT("UI_Badge_HotkeySquare"),
		FLinearColor(0.12f, 0.16f, 0.24f, 0.95f), FLinearColor(0.20f, 0.26f, 0.36f, 0.95f), true,
		CWUITheme::SpriteNormal, CWUITheme::SpriteHover);
	DialogueHistoryUpButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleDialogueHistoryUpClicked);
	DialogueHistoryUpText = MakeText(TEXT("DialogueHistoryUpText"), 11, CWUITheme::GoldTitle);
	DialogueHistoryUpText->SetText(FText::FromString(TEXT("▲")));
	CenterButtonText(DialogueHistoryUpButton, DialogueHistoryUpText);
	AddToPanel(DialogueHistoryPanel, DialogueHistoryUpButton, FAnchors(1.0f, 0.0f, 1.0f, 0.0f),
		FVector2D(1.0f, 0.0f), FVector2D(-72.0f, 6.0f), FVector2D(30.0f, 24.0f));

	DialogueHistoryDownButton = MakeButton(TEXT("DialogueHistoryDownButton"),
		TEXT("UI_Badge_HotkeySquare"), TEXT("UI_Badge_HotkeySquare"),
		FLinearColor(0.12f, 0.16f, 0.24f, 0.95f), FLinearColor(0.20f, 0.26f, 0.36f, 0.95f), true,
		CWUITheme::SpriteNormal, CWUITheme::SpriteHover);
	DialogueHistoryDownButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleDialogueHistoryDownClicked);
	DialogueHistoryDownText = MakeText(TEXT("DialogueHistoryDownText"), 11, CWUITheme::GoldTitle);
	DialogueHistoryDownText->SetText(FText::FromString(TEXT("▼")));
	CenterButtonText(DialogueHistoryDownButton, DialogueHistoryDownText);
	AddToPanel(DialogueHistoryPanel, DialogueHistoryDownButton, FAnchors(1.0f, 0.0f, 1.0f, 0.0f),
		FVector2D(1.0f, 0.0f), FVector2D(-36.0f, 6.0f), FVector2D(30.0f, 24.0f));

	DialogueHistoryEmpty = MakeText(TEXT("DialogueHistoryEmpty"), 13, FLinearColor(0.62f, 0.68f, 0.78f));
	DialogueHistoryEmpty->SetText(FText::FromString(TEXT("本次交谈尚未留下文字记录。")));
	DialogueHistoryEmpty->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(DialogueHistoryPanel, DialogueHistoryEmpty, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(16.0f, 50.0f), FVector2D(400.0f, 20.0f));

	DialogueHistoryRows.Reserve(6);
	for (int32 RowIndex = 0; RowIndex < 6; ++RowIndex)
	{
		FDialogueHistoryRowWidgets Row;
		Row.Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),
			*FString::Printf(TEXT("DialogueHistoryRow_%d"), RowIndex));
		Row.Root->SetVisibility(ESlateVisibility::Collapsed);
		AddToPanel(DialogueHistoryPanel, Row.Root, FAnchors(0.0f, 0.0f, 1.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 38.0f), FVector2D(0.0f, 44.0f));

		Row.Speaker = MakeText(*FString::Printf(TEXT("DialogueHistorySpeaker_%d"), RowIndex), 11,
			FLinearColor(0.55f, 0.85f, 0.98f));
		Row.Speaker->SetClipping(EWidgetClipping::ClipToBounds);
		Row.Speaker->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		AddToPanel(Row.Root, Row.Speaker, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(16.0f, 0.0f), FVector2D(148.0f, 20.0f));

		Row.Line = MakeText(*FString::Printf(TEXT("DialogueHistoryLine_%d"), RowIndex), 12,
			FLinearColor(0.88f, 0.91f, 0.96f));
		Row.Line->SetAutoWrapText(true);
		Row.Line->SetClipping(EWidgetClipping::ClipToBounds);
		AddToPanel(Row.Root, Row.Line, FAnchors(0.0f, 0.0f, 1.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(168.0f, 0.0f), FVector2D(20.0f, 40.0f));

		Row.Divider = MakeImage(*FString::Printf(TEXT("DialogueHistoryDivider_%d"), RowIndex),
			FLinearColor(0.22f, 0.26f, 0.34f, 0.6f));
		AddToPanel(Row.Root, Row.Divider, FAnchors(0.0f, 0.0f, 1.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(16.0f, 0.0f), FVector2D(-32.0f, 1.0f));

		DialogueHistoryRows.Add(Row);
	}
}

void UCWHUDRootWidget::BuildLooting()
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

void UCWHUDRootWidget::BuildInventory()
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

void UCWHUDRootWidget::BuildCharacterSheet()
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

	CharacterSheetScrim = MakeImage(TEXT("CharacterSheetScrim"), CWUITheme::ScreenScrim);
	CharacterSheetScrim->SetVisibility(ESlateVisibility::Collapsed);
	AddFill(ModalLayer, CharacterSheetScrim);

	CharacterSheetPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),
		TEXT("CharacterSheetPanel"));
	CharacterSheetPanel->SetVisibility(ESlateVisibility::Collapsed);
	AddToPanel(ModalLayer, CharacterSheetPanel, FAnchors(0.5f, 0.5f, 0.5f, 0.5f),
		FVector2D(0.5f, 0.5f), FVector2D::ZeroVector, FVector2D(1040.0f, 610.0f));

	CharacterSheetPanelBg = MakeImage(TEXT("CharacterSheetPanelBg"), CWUITheme::FallbackPanelBg);
	AddFill(CharacterSheetPanel, CharacterSheetPanelBg);

	CharacterSheetHeaderBg = MakeImage(TEXT("CharacterSheetHeaderBg"), CWUITheme::FallbackCardBg);
	AddToPanel(CharacterSheetPanel, CharacterSheetHeaderBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(56.0f, 28.0f), FVector2D(928.0f, 48.0f));

	CharacterSheetActiveTabBg = MakeImage(TEXT("CharacterSheetActiveTabBg"),
		FLinearColor(0.56f, 0.42f, 0.14f, 0.96f));
	AddToPanel(CharacterSheetPanel, CharacterSheetActiveTabBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(150.0f, 28.0f));

	CharacterSheetActiveTabText = MakeText(TEXT("CharacterSheetActiveTabText"), 12, CWUITheme::TextPrimary);
	CharacterSheetActiveTabText->SetText(FText::FromString(TEXT("角色档案 [K]")));
	CharacterSheetActiveTabText->SetJustification(ETextJustify::Center);
	AddToPanel(CharacterSheetPanel, CharacterSheetActiveTabText, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(150.0f, 28.0f));

	CharacterSheetInventoryTabButton = MakeButton(TEXT("CharacterSheetInventoryTabButton"),
		TEXT("UI_Tab_NavInactive"), TEXT("UI_Tab_NavActive"),
		CWUITheme::FallbackCardBg, CWUITheme::FallbackCardHover, true);
	CharacterSheetInventoryTabButton->OnClicked.AddDynamic(this,
		&UCWHUDRootWidget::HandleCharacterSheetInventoryTabClicked);
	AddToPanel(CharacterSheetPanel, CharacterSheetInventoryTabButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(150.0f, 28.0f));
	CharacterSheetInventoryTabText = MakeText(TEXT("CharacterSheetInventoryTabText"), 12,
		CWUITheme::TextSecondary);
	CharacterSheetInventoryTabText->SetText(FText::FromString(TEXT("随身行囊 [I]")));
	CenterButtonText(CharacterSheetInventoryTabButton, CharacterSheetInventoryTabText);

	CharacterSheetCloseButton = MakeButton(TEXT("CharacterSheetCloseButton"),
		TEXT("UI_Btn_DangerNormal"), TEXT("UI_Btn_DangerHover"),
		CWUITheme::FallbackCardBg, FLinearColor(0.75f, 0.18f, 0.18f, 0.95f), true);
	CharacterSheetCloseButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleCharacterSheetCloseClicked);
	AddToPanel(CharacterSheetPanel, CharacterSheetCloseButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(112.0f, 28.0f));
	CharacterSheetCloseButtonText = MakeText(TEXT("CharacterSheetCloseButtonText"), 11, CWUITheme::TextPrimary);
	CharacterSheetCloseButtonText->SetText(FText::FromString(TEXT("✕ 关闭 [Esc]")));
	CenterButtonText(CharacterSheetCloseButton, CharacterSheetCloseButtonText);

	CharacterSheetLevelText = MakeText(TEXT("CharacterSheetLevelText"), 12, CWUITheme::GoldTitle);
	CharacterSheetLevelText->SetJustification(ETextJustify::Center);
	AddToPanel(CharacterSheetPanel, CharacterSheetLevelText, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(400.0f, 20.0f));
	CharacterSheetXpTrack = MakeImage(TEXT("CharacterSheetXpTrack"), CWUITheme::FallbackSubBg);
	AddToPanel(CharacterSheetPanel, CharacterSheetXpTrack, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(300.0f, 3.0f));
	CharacterSheetXpFill = MakeImage(TEXT("CharacterSheetXpFill"), CWUITheme::AntiqueBrass);
	AddToPanel(CharacterSheetPanel, CharacterSheetXpFill, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(120.0f, 3.0f));

	CharacterSheetLeftPanelBg = MakeImage(TEXT("CharacterSheetLeftPanelBg"), CWUITheme::FallbackSubBg);
	AddToPanel(CharacterSheetPanel, CharacterSheetLeftPanelBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(272.0f, 420.0f));
	CharacterSheetCrestBg = MakeImage(TEXT("CharacterSheetCrestBg"), CWUITheme::FallbackCardBg);
	AddToPanel(CharacterSheetPanel, CharacterSheetCrestBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(244.0f, 114.0f));
	CharacterSheetPortrait = MakeImage(TEXT("CharacterSheetPortrait"), FLinearColor(0.18f, 0.24f, 0.34f, 0.95f));
	AddToPanel(CharacterSheetPanel, CharacterSheetPortrait, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(68.0f, 68.0f));
	CharacterSheetPortraitFrame = MakeImage(TEXT("CharacterSheetPortraitFrame"), CWUITheme::GoldTitle);
	AddToPanel(CharacterSheetPanel, CharacterSheetPortraitFrame, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(76.0f, 76.0f));
	CharacterSheetFactionIcon = MakeImage(TEXT("CharacterSheetFactionIcon"), FLinearColor::White);
	AddToPanel(CharacterSheetPanel, CharacterSheetFactionIcon, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(22.0f, 22.0f));
	CharacterSheetNameText = MakeText(TEXT("CharacterSheetNameText"), 15, CWUITheme::GoldTitle);
	CharacterSheetNameText->SetClipping(EWidgetClipping::ClipToBounds);
	CharacterSheetNameText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	AddToPanel(CharacterSheetPanel, CharacterSheetNameText, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(130.0f, 22.0f));
	CharacterSheetClassText = MakeText(TEXT("CharacterSheetClassText"), 10, CWUITheme::TextSecondary);
	AddToPanel(CharacterSheetPanel, CharacterSheetClassText, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(140.0f, 18.0f));
	CharacterSheetCoinsText = MakeText(TEXT("CharacterSheetCoinsText"), 10, CWUITheme::GoldTitle);
	AddToPanel(CharacterSheetPanel, CharacterSheetCoinsText, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(140.0f, 18.0f));

	CharacterSheetVitalIcons.Reserve(3);
	CharacterSheetVitalLabels.Reserve(3);
	CharacterSheetVitalValues.Reserve(3);
	CharacterSheetVitalTracks.Reserve(3);
	CharacterSheetVitalFills.Reserve(3);
	for (int32 VitalIndex = 0; VitalIndex < 3; ++VitalIndex)
	{
		UImage* Icon = MakeImage(*FString::Printf(TEXT("CharacterSheetVitalIcon_%d"), VitalIndex),
			CWUITheme::TextPrimary);
		AddToPanel(CharacterSheetPanel, Icon, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(15.0f, 15.0f));
		UTextBlock* Label = MakeText(*FString::Printf(TEXT("CharacterSheetVitalLabel_%d"), VitalIndex),
			10, CWUITheme::TextPrimary);
		AddToPanel(CharacterSheetPanel, Label, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(160.0f, 16.0f));
		UTextBlock* Value = MakeText(*FString::Printf(TEXT("CharacterSheetVitalValue_%d"), VitalIndex),
			10, CWUITheme::TextPrimary);
		Value->SetJustification(ETextJustify::Right);
		AddToPanel(CharacterSheetPanel, Value, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(120.0f, 16.0f));
		UImage* Track = MakeImage(*FString::Printf(TEXT("CharacterSheetVitalTrack_%d"), VitalIndex),
			CWUITheme::FallbackSubBg);
		AddToPanel(CharacterSheetPanel, Track, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(220.0f, 12.0f));
		UImage* Fill = MakeImage(*FString::Printf(TEXT("CharacterSheetVitalFill_%d"), VitalIndex),
			CWUITheme::VitalHP);
		AddToPanel(CharacterSheetPanel, Fill, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(220.0f, 12.0f));
		CharacterSheetVitalIcons.Add(Icon);
		CharacterSheetVitalLabels.Add(Label);
		CharacterSheetVitalValues.Add(Value);
		CharacterSheetVitalTracks.Add(Track);
		CharacterSheetVitalFills.Add(Fill);
	}

	CharacterSheetCombatTitle = MakeText(TEXT("CharacterSheetCombatTitle"), 11, CWUITheme::GoldTitle);
	CharacterSheetCombatTitle->SetText(FText::FromString(TEXT("◆ 战斗与防御衍生评估")));
	AddToPanel(CharacterSheetPanel, CharacterSheetCombatTitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(220.0f, 18.0f));
	CharacterSheetCombatLines.Reserve(3);
	for (int32 LineIndex = 0; LineIndex < 3; ++LineIndex)
	{
		UTextBlock* Line = MakeText(*FString::Printf(TEXT("CharacterSheetCombatLine_%d"), LineIndex),
			9, CWUITheme::TextPrimary);
		Line->SetClipping(EWidgetClipping::ClipToBounds);
		Line->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		AddToPanel(CharacterSheetPanel, Line, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(230.0f, 16.0f));
		CharacterSheetCombatLines.Add(Line);
	}

	CharacterSheetReputationBg = MakeImage(TEXT("CharacterSheetReputationBg"),
		FLinearColor(0.05f, 0.11f, 0.14f, 0.90f));
	AddToPanel(CharacterSheetPanel, CharacterSheetReputationBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(220.0f, 66.0f));
	CharacterSheetReputationTitle = MakeText(TEXT("CharacterSheetReputationTitle"), 10, CWUITheme::MutedTeal);
	CharacterSheetReputationTitle->SetClipping(EWidgetClipping::ClipToBounds);
	CharacterSheetReputationTitle->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	AddToPanel(CharacterSheetPanel, CharacterSheetReputationTitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(210.0f, 18.0f));
	CharacterSheetReputationBody = MakeText(TEXT("CharacterSheetReputationBody"), 9, CWUITheme::TextPrimary);
	CharacterSheetReputationBody->SetAutoWrapText(true);
	CharacterSheetReputationBody->SetClipping(EWidgetClipping::ClipToBounds);
	AddToPanel(CharacterSheetPanel, CharacterSheetReputationBody, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(210.0f, 34.0f));

	CharacterSheetMiddlePanelBg = MakeImage(TEXT("CharacterSheetMiddlePanelBg"), CWUITheme::FallbackSubBg);
	AddToPanel(CharacterSheetPanel, CharacterSheetMiddlePanelBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(378.0f, 420.0f));
	CharacterSheetMiddleTitle = MakeText(TEXT("CharacterSheetMiddleTitle"), 13, CWUITheme::GoldTitle);
	CharacterSheetMiddleTitle->SetText(FText::FromString(TEXT("S.P.E.C.I.A.L. 天赋属性")));
	AddToPanel(CharacterSheetPanel, CharacterSheetMiddleTitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(220.0f, 20.0f));
	CharacterSheetStatPointBg = MakeImage(TEXT("CharacterSheetStatPointBg"),
		FLinearColor(0.56f, 0.42f, 0.14f, 0.90f));
	AddToPanel(CharacterSheetPanel, CharacterSheetStatPointBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(118.0f, 22.0f));
	CharacterSheetStatPointText = MakeText(TEXT("CharacterSheetStatPointText"), 9, CWUITheme::GoldTitle);
	CharacterSheetStatPointText->SetJustification(ETextJustify::Center);
	AddToPanel(CharacterSheetPanel, CharacterSheetStatPointText, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(118.0f, 22.0f));

	const TCHAR* StatCodes[] = { TEXT("S"), TEXT("P"), TEXT("E"), TEXT("C"), TEXT("I"), TEXT("A"), TEXT("L") };
	const FName StatKeys[] = {
		FName(TEXT("Strength")), FName(TEXT("Perception")), FName(TEXT("Endurance")),
		FName(TEXT("Charisma")), FName(TEXT("Intelligence")), FName(TEXT("Agility")), FName(TEXT("Luck"))
	};
	const TCHAR* StatNames[] = {
		TEXT("力量 Strength"), TEXT("感知 Perception"), TEXT("耐力 Endurance"),
		TEXT("魅力 Charisma"), TEXT("智力 Intelligence"), TEXT("敏捷 Agility"), TEXT("幸运 Luck")
	};

	CharacterStatRows.Reserve(7);
	for (int32 StatIndex = 0; StatIndex < 7; ++StatIndex)
	{
		FCharacterStatRowWidgets Row;
		Row.StatKey = StatKeys[StatIndex];
		Row.RowBg = MakeImage(*FString::Printf(TEXT("CharacterStatRowBg_%d"), StatIndex),
			CWUITheme::FallbackCardBg);
		AddToPanel(CharacterSheetPanel, Row.RowBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(350.0f, 58.0f));
		Row.Icon = MakeImage(*FString::Printf(TEXT("CharacterStatIcon_%d"), StatIndex),
			CWUITheme::TextPrimary);
		AddToPanel(CharacterSheetPanel, Row.Icon, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(34.0f, 34.0f));
		Row.Name = MakeText(*FString::Printf(TEXT("CharacterStatName_%d"), StatIndex),
			11, CWUITheme::TextPrimary);
		Row.Name->SetText(FText::FromString(StatNames[StatIndex]));
		AddToPanel(CharacterSheetPanel, Row.Name, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(150.0f, 18.0f));
		Row.Value = MakeText(*FString::Printf(TEXT("CharacterStatValue_%d"), StatIndex),
			11, CWUITheme::GoldTitle);
		Row.Value->SetJustification(ETextJustify::Right);
		AddToPanel(CharacterSheetPanel, Row.Value, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(100.0f, 18.0f));
		Row.Pips.Reserve(10);
		for (int32 PipIndex = 0; PipIndex < 10; ++PipIndex)
		{
			UImage* Pip = MakeImage(
				*FString::Printf(TEXT("CharacterStatPip_%d_%d"), StatIndex, PipIndex),
				CWUITheme::GoldTitle);
			AddToPanel(CharacterSheetPanel, Pip, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
				FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(19.0f, 8.0f));
			Row.Pips.Add(Pip);
		}
		Row.Effect = MakeText(*FString::Printf(TEXT("CharacterStatEffect_%d"), StatIndex),
			9, CWUITheme::TextSecondary);
		Row.Effect->SetClipping(EWidgetClipping::ClipToBounds);
		Row.Effect->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		AddToPanel(CharacterSheetPanel, Row.Effect, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(260.0f, 16.0f));
		Row.PlusButton = MakeButton(*FString::Printf(TEXT("CharacterStatPlus_%d"), StatIndex),
			TEXT("UI_Btn_ActionPositive"), TEXT("UI_Btn_PrimaryHover"),
			CWUITheme::FallbackCardBg, CWUITheme::GoldBorder, true);
		switch (StatIndex)
		{
		case 0: Row.PlusButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleCharacterStatPlus0Clicked); break;
		case 1: Row.PlusButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleCharacterStatPlus1Clicked); break;
		case 2: Row.PlusButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleCharacterStatPlus2Clicked); break;
		case 3: Row.PlusButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleCharacterStatPlus3Clicked); break;
		case 4: Row.PlusButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleCharacterStatPlus4Clicked); break;
		case 5: Row.PlusButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleCharacterStatPlus5Clicked); break;
		default: Row.PlusButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleCharacterStatPlus6Clicked); break;
		}
		AddToPanel(CharacterSheetPanel, Row.PlusButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(44.0f, 22.0f));
		Row.PlusText = MakeText(*FString::Printf(TEXT("CharacterStatPlusText_%d"), StatIndex),
			12, CWUITheme::TextPrimary);
		Row.PlusText->SetText(FText::FromString(TEXT("+")));
		CenterButtonText(Row.PlusButton, Row.PlusText);
		CharacterStatRows.Add(Row);
	}

	CharacterSheetRightPanelBg = MakeImage(TEXT("CharacterSheetRightPanelBg"), CWUITheme::FallbackSubBg);
	AddToPanel(CharacterSheetPanel, CharacterSheetRightPanelBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(338.0f, 420.0f));
	CharacterSheetRightTitle = MakeText(TEXT("CharacterSheetRightTitle"), 13, CWUITheme::GoldTitle);
	CharacterSheetRightTitle->SetText(FText::FromString(TEXT("核心博弈与探索技能")));
	AddToPanel(CharacterSheetPanel, CharacterSheetRightTitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(220.0f, 20.0f));
	CharacterSheetSkillPointBg = MakeImage(TEXT("CharacterSheetSkillPointBg"),
		FLinearColor(0.12f, 0.34f, 0.42f, 0.92f));
	AddToPanel(CharacterSheetPanel, CharacterSheetSkillPointBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(88.0f, 22.0f));
	CharacterSheetSkillPointText = MakeText(TEXT("CharacterSheetSkillPointText"), 9, CWUITheme::VitalAP);
	CharacterSheetSkillPointText->SetJustification(ETextJustify::Center);
	AddToPanel(CharacterSheetPanel, CharacterSheetSkillPointText, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(88.0f, 22.0f));

	const FName SkillKeys[] = {
		FName(TEXT("Speech")), FName(TEXT("Barter")), FName(TEXT("Sneak")),
		FName(TEXT("Lockpick")), FName(TEXT("Sleight")), FName(TEXT("Melee")), FName(TEXT("Observation"))
	};
	const TCHAR* SkillTitles[] = {
		TEXT("口才 · Speech"), TEXT("议价 · Barter"), TEXT("潜行 · Sneak"),
		TEXT("开锁 · Lockpick"), TEXT("妙手 · Sleight"), TEXT("近战 · Melee"), TEXT("侦测 · Observation")
	};
	const TCHAR* SkillFormulas[] = {
		TEXT("魅力 [C]"), TEXT("魅力 [C] + 智力 [I]"), TEXT("敏捷 [A]"),
		TEXT("感知 [P] + 敏捷 [A]"), TEXT("敏捷 [A] + 幸运 [L]"), TEXT("力量 [S] + 敏捷 [A]"), TEXT("感知 [P] + 智力 [I]")
	};

	CharacterSkillRows.Reserve(7);
	for (int32 SkillIndex = 0; SkillIndex < 7; ++SkillIndex)
	{
		FCharacterSkillRowWidgets Row;
		Row.SkillKey = SkillKeys[SkillIndex];
		Row.RowBg = MakeImage(*FString::Printf(TEXT("CharacterSkillRowBg_%d"), SkillIndex),
			CWUITheme::FallbackCardBg);
		AddToPanel(CharacterSheetPanel, Row.RowBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(310.0f, 48.0f));
		Row.Icon = MakeImage(*FString::Printf(TEXT("CharacterSkillIcon_%d"), SkillIndex),
			CWUITheme::TextPrimary);
		AddToPanel(CharacterSheetPanel, Row.Icon, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(26.0f, 26.0f));
		Row.BarTrack = MakeImage(*FString::Printf(TEXT("CharacterSkillBarTrack_%d"), SkillIndex),
			CWUITheme::FallbackSubBg);
		AddToPanel(CharacterSheetPanel, Row.BarTrack, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(260.0f, 6.0f));
		Row.BarFill = MakeImage(*FString::Printf(TEXT("CharacterSkillBarFill_%d"), SkillIndex),
			CWUITheme::SkillFill);
		AddToPanel(CharacterSheetPanel, Row.BarFill, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(200.0f, 6.0f));
		Row.Title = MakeText(*FString::Printf(TEXT("CharacterSkillTitle_%d"), SkillIndex),
			10, CWUITheme::TextPrimary);
		Row.Title->SetText(FText::FromString(SkillTitles[SkillIndex]));
		AddToPanel(CharacterSheetPanel, Row.Title, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(170.0f, 16.0f));
		Row.Value = MakeText(*FString::Printf(TEXT("CharacterSkillValue_%d"), SkillIndex),
			10, CWUITheme::MutedTeal);
		Row.Value->SetJustification(ETextJustify::Right);
		AddToPanel(CharacterSheetPanel, Row.Value, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(90.0f, 16.0f));
		Row.Formula = MakeText(*FString::Printf(TEXT("CharacterSkillFormula_%d"), SkillIndex),
			9, CWUITheme::TextMuted);
		Row.Formula->SetText(FText::FromString(SkillFormulas[SkillIndex]));
		AddToPanel(CharacterSheetPanel, Row.Formula, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(180.0f, 14.0f));
		Row.PlusButton = MakeButton(*FString::Printf(TEXT("CharacterSkillPlus_%d"), SkillIndex),
			TEXT("UI_Btn_ActionPositive"), TEXT("UI_Btn_PrimaryHover"),
			CWUITheme::FallbackCardBg, CWUITheme::GoldBorder, true);
		switch (SkillIndex)
		{
		case 0: Row.PlusButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleCharacterSkillPlus0Clicked); break;
		case 1: Row.PlusButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleCharacterSkillPlus1Clicked); break;
		case 2: Row.PlusButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleCharacterSkillPlus2Clicked); break;
		case 3: Row.PlusButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleCharacterSkillPlus3Clicked); break;
		case 4: Row.PlusButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleCharacterSkillPlus4Clicked); break;
		case 5: Row.PlusButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleCharacterSkillPlus5Clicked); break;
		default: Row.PlusButton->OnClicked.AddDynamic(this, &UCWHUDRootWidget::HandleCharacterSkillPlus6Clicked); break;
		}
		AddToPanel(CharacterSheetPanel, Row.PlusButton, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
			FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(44.0f, 22.0f));
		Row.PlusText = MakeText(*FString::Printf(TEXT("CharacterSkillPlusText_%d"), SkillIndex),
			12, CWUITheme::TextPrimary);
		Row.PlusText->SetText(FText::FromString(TEXT("+")));
		CenterButtonText(Row.PlusButton, Row.PlusText);
		CharacterSkillRows.Add(Row);
	}

	CharacterSheetTraitBg = MakeImage(TEXT("CharacterSheetTraitBg"), CWUITheme::FallbackCardBg);
	AddToPanel(CharacterSheetPanel, CharacterSheetTraitBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(310.0f, 60.0f));
	CharacterSheetTraitTitle = MakeText(TEXT("CharacterSheetTraitTitle"), 10, CWUITheme::GoldTitle);
	CharacterSheetTraitTitle->SetText(FText::FromString(TEXT("◆ 已觉醒因果认知特质")));
	AddToPanel(CharacterSheetPanel, CharacterSheetTraitTitle, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(280.0f, 16.0f));
	CharacterSheetTraitLine = MakeText(TEXT("CharacterSheetTraitLine"), 9, CWUITheme::TextSecondary);
	CharacterSheetTraitLine->SetClipping(EWidgetClipping::ClipToBounds);
	CharacterSheetTraitLine->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	AddToPanel(CharacterSheetPanel, CharacterSheetTraitLine, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(290.0f, 16.0f));

	CharacterSheetFooter = MakeText(TEXT("CharacterSheetFooter"), 9, CWUITheme::TextSecondary);
	CharacterSheetFooter->SetText(FText::FromString(
		TEXT("[K] 关闭档案  ·  [I] 切换至随身行囊  ·  点击 [+] 分配成长点数")));
	AddToPanel(CharacterSheetPanel, CharacterSheetFooter, FAnchors(0.0f, 0.0f, 0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(800.0f, 18.0f));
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

void UCWHUDRootWidget::BuildSituationCard()
{
	SituationBorder = MakeBorder(TEXT("SituationBorder"), FLinearColor(0.012f, 0.016f, 0.025f, 0.78f), SideCardPadding);
	AddToCanvas(SituationBorder, FAnchors(1.0f, 0.0f, 1.0f, 0.0f), FVector2D(1.0f, 0.0f), FVector2D(-24.0f, 24.0f),
		FVector2D::ZeroVector, true);

	SituationSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SituationSizeBox"));
	SituationSizeBox->SetWidthOverride(368.0f);
	SituationBorder->SetContent(SituationSizeBox);

	UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SituationVBox"));
	SituationSizeBox->SetContent(VBox);

	SituationTitle = MakeText(TEXT("SituationTitle"), 17, CWUITheme::GoldTitle);
	SituationTitle->SetAutoWrapText(true);
	if (UVerticalBoxSlot* VSlot = VBox->AddChildToVerticalBox(SituationTitle))
	{
		VSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 1.0f));
	}

	USizeBox* DividerBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SituationDividerBox"));
	DividerBox->SetHeightOverride(8.0f);
	SituationDivider = MakeImage(TEXT("SituationDivider"), CWUITheme::AntiqueBrass);
	DividerBox->SetContent(SituationDivider);
	if (UVerticalBoxSlot* VSlot = VBox->AddChildToVerticalBox(DividerBox))
	{
		VSlot->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 6.0f));
	}

	SituationBodyBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SituationBodyBox"));
	VBox->AddChildToVerticalBox(SituationBodyBox);

	SituationLines.Reserve(6);
	for (int32 i = 0; i < 6; ++i)
	{
		UTextBlock* Line = MakeText(*FString::Printf(TEXT("SituationLine_%d"), i), 13, CWUITheme::TextPrimary);
		Line->SetAutoWrapText(true);
		if (UVerticalBoxSlot* VSlot = SituationBodyBox->AddChildToVerticalBox(Line))
		{
			VSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 3.0f));
		}
		Line->SetVisibility(ESlateVisibility::Collapsed);
		SituationLines.Add(Line);
	}

	SituationFooter = MakeText(TEXT("SituationFooter"), 11, CWUITheme::TextSecondary);
	SituationFooter->SetAutoWrapText(true);
	if (UVerticalBoxSlot* VSlot = VBox->AddChildToVerticalBox(SituationFooter))
	{
		VSlot->SetPadding(FMargin(0.0f, 7.0f, 0.0f, 0.0f));
	}
}

void UCWHUDRootWidget::BuildPerceptionLegend()
{
	LegendBorder = MakeBorder(TEXT("PerceptionLegendBorder"), FLinearColor(0.012f, 0.016f, 0.025f, 0.78f), SideCardPadding);
	AddToCanvas(LegendBorder, FAnchors(1.0f, 0.0f, 1.0f, 0.0f), FVector2D(1.0f, 0.0f), FVector2D(-24.0f, 220.0f),
		FVector2D::ZeroVector, true);

	USizeBox* LegendSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PerceptionLegendSizeBox"));
	LegendSize->SetWidthOverride(344.0f);
	LegendBorder->SetContent(LegendSize);

	UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PerceptionLegendVBox"));
	LegendSize->SetContent(VBox);

	LegendTitle = MakeText(TEXT("PerceptionLegendTitle"), 14, CWUITheme::GoldTitle);
	LegendTitle->SetText(FText::FromString(TEXT("NPC 感知视野图例 [N 开关]")));
	VBox->AddChildToVerticalBox(LegendTitle);

	LegendLines.Reserve(4);
	const TCHAR* StaticLegend[4] = {
		TEXT("青色扇区：135° 视野 (8.5m)"),
		TEXT("黄色圆圈：听觉警戒圈 (3.5m)"),
		TEXT("绿线可见 / 红线遮挡 / 蓝线守卫联防"),
		TEXT("金色警觉 / 红色拔剑迎战")
	};
	for (int32 i = 0; i < 4; ++i)
	{
		UTextBlock* Line = MakeText(*FString::Printf(TEXT("PerceptionLegendLine_%d"), i), 11, CWUITheme::TextSecondary);
		Line->SetText(FText::FromString(StaticLegend[i]));
		if (UVerticalBoxSlot* VSlot = VBox->AddChildToVerticalBox(Line))
		{
			VSlot->SetPadding(FMargin(0.0f, 3.0f, 0.0f, 0.0f));
		}
		LegendLines.Add(Line);
	}
	LegendBorder->SetVisibility(ESlateVisibility::Collapsed);
}

void UCWHUDRootWidget::BuildCombatPanel()
{
	CombatBorder = MakeBorder(TEXT("CombatBorder"), FLinearColor(0.012f, 0.016f, 0.025f, 0.62f), FMargin(0.0f));
	AddToCanvas(CombatBorder, FAnchors(0.0f, 1.0f, 0.0f, 1.0f), FVector2D(0.0f, 1.0f), FVector2D(16.0f, -16.0f),
		FVector2D(438.0f, 120.0f));

	UCanvasPanel* CombatCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CombatCanvas"));
	CombatBorder->SetContent(CombatCanvas);

	const TCHAR* RowNames[4] = { TEXT("生命值"), TEXT("行动点"), TEXT("精力值"), TEXT("架势韧性") };
	const TCHAR* IconKeys[4] = { TEXT("HP"), TEXT("AP"), TEXT("Stamina"), TEXT("Poise") };
	const float BarHeights[4] = { 14.0f, 10.0f, 10.0f, 7.0f };

	CombatRows.Reserve(4);
	for (int32 i = 0; i < 4; ++i)
	{
		FStatRowWidgets Row;
		Row.Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),
			*FString::Printf(TEXT("CombatRow_%d"), i));
		AddToPanel(CombatCanvas, Row.Root, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f),
			FVector2D(12.0f, 12.0f + i * 23.0f), FVector2D(382.0f, 23.0f));

		Row.Icon = MakeImage(*FString::Printf(TEXT("CombatIcon_%d"), i), CWUITheme::TextPrimary);
		AddToPanel(Row.Root, Row.Icon, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f),
			FVector2D(0.0f, 3.5f), FVector2D(16.0f, 16.0f));

		Row.Label = MakeText(*FString::Printf(TEXT("CombatLabel_%d"), i), 12, CWUITheme::TextPrimary);
		Row.Label->SetText(FText::FromString(RowNames[i]));
		AddToPanel(Row.Root, Row.Label, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f),
			FVector2D(24.0f, 3.0f), FVector2D(76.0f, 18.0f));

		const float BarTop = (23.0f - BarHeights[i]) * 0.5f;
		Row.BarBg = MakeImage(*FString::Printf(TEXT("CombatBarBg_%d"), i), CWUITheme::FallbackPanelBg);
		AddToPanel(Row.Root, Row.BarBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f),
			FVector2D(100.0f, BarTop), FVector2D(190.0f, BarHeights[i]));

		Row.BarFill = MakeImage(*FString::Printf(TEXT("CombatBarFill_%d"), i), CWUITheme::VitalHP);
		AddToPanel(Row.Root, Row.BarFill, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f),
			FVector2D(100.0f, BarTop), FVector2D(190.0f, BarHeights[i]));

		Row.Value = MakeText(*FString::Printf(TEXT("CombatValue_%d"), i), 12, CWUITheme::TextSecondary);
		Row.Value->SetJustification(ETextJustify::Right);
		AddToPanel(Row.Root, Row.Value, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f),
			FVector2D(292.0f, 3.0f), FVector2D(90.0f, 18.0f));

		CombatRows.Add(Row);
	}

	CombatStateBorder = MakeBorder(TEXT("CombatStateBorder"), FLinearColor(0.012f, 0.016f, 0.025f, 0.9f), FMargin(8.0f, 2.0f));
	CombatStateText = MakeText(TEXT("CombatStateText"), 11, CWUITheme::TextPrimary);
	CombatStateBorder->SetContent(CombatStateText);
	AddToCanvas(CombatStateBorder, FAnchors(0.0f, 1.0f, 0.0f, 1.0f), FVector2D(0.0f, 1.0f), FVector2D(16.0f, -138.0f),
		FVector2D::ZeroVector, true);
	CombatStateBorder->SetVisibility(ESlateVisibility::Collapsed);
}

void UCWHUDRootWidget::BuildEnemyBar()
{
	EnemyCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("EnemyBarCanvas"));
	AddToCanvas(EnemyCanvas, FAnchors(0.5f, 0.0f, 0.5f, 0.0f), FVector2D(0.5f, 0.0f), FVector2D(0.0f, 102.0f),
		FVector2D(280.0f, 40.0f));

	EnemyHpBg = MakeImage(TEXT("EnemyHpBg"), FLinearColor(0.02f, 0.03f, 0.06f, 0.88f));
	AddToPanel(EnemyCanvas, EnemyHpBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(280.0f, 14.0f));

	EnemyHpFill = MakeImage(TEXT("EnemyHpFill"), FLinearColor(0.9f, 0.25f, 0.2f, 0.9f));
	AddToPanel(EnemyCanvas, EnemyHpFill, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f),
		FVector2D(0.0f, 0.0f), FVector2D(280.0f, 14.0f));

	EnemyText = MakeText(TEXT("EnemyText"), 11, CWUITheme::TextPrimary);
	AddToPanel(EnemyCanvas, EnemyText, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f),
		FVector2D(6.0f, -1.0f), FVector2D(268.0f, 16.0f));

	EnemyPoiseBg = MakeImage(TEXT("EnemyPoiseBg"), FLinearColor(0.02f, 0.03f, 0.06f, 0.88f));
	AddToPanel(EnemyCanvas, EnemyPoiseBg, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f),
		FVector2D(0.0f, 16.0f), FVector2D(280.0f, 7.0f));

	EnemyPoiseFill = MakeImage(TEXT("EnemyPoiseFill"), FLinearColor(1.0f, 0.75f, 0.2f, 0.9f));
	AddToPanel(EnemyCanvas, EnemyPoiseFill, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f),
		FVector2D(0.0f, 16.0f), FVector2D(280.0f, 7.0f));

	EnemyCanvas->SetVisibility(ESlateVisibility::Collapsed);
}

void UCWHUDRootWidget::BuildLockOn()
{
	LockOnCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("LockOnCanvas"));
	AddToCanvas(LockOnCanvas, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D::ZeroVector, FVector2D(100.0f, 60.0f));

	LockOnImage = MakeImage(TEXT("LockOnImage"), CWUITheme::GoldTitle);
	AddToPanel(LockOnCanvas, LockOnImage, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f),
		FVector2D(38.0f, 22.0f), FVector2D(24.0f, 24.0f));

	LockOnText = MakeText(TEXT("LockOnText"), 11, CWUITheme::GoldTitle);
	LockOnText->SetText(FText::FromString(TEXT("◆ 锁定")));
	LockOnText->SetJustification(ETextJustify::Center);
	AddToPanel(LockOnCanvas, LockOnText, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.0f, 0.0f),
		FVector2D(0.0f, 2.0f), FVector2D(100.0f, 16.0f));

	LockOnCanvas->SetVisibility(ESlateVisibility::Collapsed);
}

void UCWHUDRootWidget::BuildFloatingDamagePool()
{
	FloatingDamageTexts.Reserve(8);
	for (int32 i = 0; i < 8; ++i)
	{
		UTextBlock* Text = MakeText(*FString::Printf(TEXT("FloatingDamage_%d"), i), 16, CWUITheme::VitalDanger);
		AddToCanvas(Text, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector,
			FVector2D::ZeroVector, true);
		Text->SetVisibility(ESlateVisibility::Collapsed);
		FloatingDamageTexts.Add(Text);
	}
}

void UCWHUDRootWidget::BuildNotifications()
{
	UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("NotificationVBox"));
	AddToPanel(NotificationLayer, VBox, FAnchors(0.5f, 0.0f, 0.5f, 0.0f), FVector2D(0.5f, 0.0f),
		FVector2D(0.0f, 70.0f), FVector2D::ZeroVector, true);

	NotificationWidgets.Reserve(4);
	for (int32 i = 0; i < 4; ++i)
	{
		FNotificationWidgets Entry;
		Entry.Root = MakeBorder(*FString::Printf(TEXT("NotificationBorder_%d"), i),
			FLinearColor(0.025f, 0.032f, 0.048f, 0.9f), FMargin(0.0f));
		if (UVerticalBoxSlot* VSlot = VBox->AddChildToVerticalBox(Entry.Root))
		{
			VSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
			VSlot->SetHorizontalAlignment(HAlign_Center);
		}

		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(),
			*FString::Printf(TEXT("NotificationRow_%d"), i));
		Entry.Root->SetContent(Row);

		Entry.StripBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(),
			*FString::Printf(TEXT("NotificationStripBox_%d"), i));
		Entry.StripBox->SetWidthOverride(5.0f);
		Entry.StripBox->SetHeightOverride(30.0f);
		Entry.Strip = MakeImage(*FString::Printf(TEXT("NotificationStrip_%d"), i), CWUITheme::VitalAP);
		Entry.StripBox->SetContent(Entry.Strip);
		if (UHorizontalBoxSlot* StripSlot = Row->AddChildToHorizontalBox(Entry.StripBox))
		{
			StripSlot->SetPadding(FMargin(12.0f, 6.0f, 0.0f, 6.0f));
			StripSlot->SetVerticalAlignment(VAlign_Center);
		}

		Entry.TextBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(),
			*FString::Printf(TEXT("NotificationTextBox_%d"), i));
		Entry.TextBox->SetWidthOverride(470.0f);
		Entry.Text = MakeText(*FString::Printf(TEXT("NotificationText_%d"), i), 14, CWUITheme::TextPrimary);
		Entry.Text->SetAutoWrapText(true);
		Entry.TextBox->SetContent(Entry.Text);
		if (UHorizontalBoxSlot* HSlot = Row->AddChildToHorizontalBox(Entry.TextBox))
		{
			HSlot->SetPadding(FMargin(14.0f, 6.0f, 16.0f, 6.0f));
			HSlot->SetVerticalAlignment(VAlign_Center);
		}

		Entry.Root->SetVisibility(ESlateVisibility::Collapsed);
		NotificationWidgets.Add(Entry);
	}
}

void UCWHUDRootWidget::BuildControlsHelp()
{
	ControlsBorder = MakeBorder(TEXT("ControlsHelpBorder"), FLinearColor(0.012f, 0.016f, 0.025f, 0.94f), SideCardPadding);
	AddToCanvas(ControlsBorder, FAnchors(0.0f, 1.0f, 0.0f, 1.0f), FVector2D(0.0f, 1.0f), FVector2D(24.0f, -24.0f),
		FVector2D(435.0f, 228.0f));

	UVerticalBox* VBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ControlsHelpVBox"));
	ControlsBorder->SetContent(VBox);

	const TCHAR* Lines[] = {
		TEXT("◆ 类魂战斗操作指南 (Souls-Like Combat)"),
		TEXT("• [Q / 鼠标中键] 类魂锁定敌对目标 | 鼠标左右微滑切锁"),
		TEXT("• [鼠标左键] 轻攻击连招 (三段) | [X] 重攻击蓄力劈砍"),
		TEXT("• [鼠标右键 按住] 举盾防御 (免伤85%) | [F] 完美招架弹反"),
		TEXT("• [V] 武器专属战技 (Weapon Art) | [Z] 切换武器库"),
		TEXT("• [空格 Space / Alt] 战术翻滚闪避 (0.35s 无敌帧)"),
		TEXT("• [W/A/S/D] 角色移动 | [CapsLock] 步行/慢跑 | [ [ / ] ] 微调移速"),
		TEXT("• [C] 潜行下蹲绕背扒窃 | [E] 拾取/交涉 | [K] 角色属性 | [I/Tab] 行囊"),
		TEXT("• [G] 慢放模式 (0.2x/0.05x) | [B] 碰撞箱可视化 | [N] 感知图例")
	};

	for (int32 i = 0; i < UE_ARRAY_COUNT(Lines); ++i)
	{
		const bool bHeader = (i == 0);
		UTextBlock* Line = MakeText(*FString::Printf(TEXT("ControlsHelpLine_%d"), i),
			bHeader ? 13 : 11, bHeader ? CWUITheme::GoldTitle : CWUITheme::TextPrimary);
		Line->SetText(FText::FromString(Lines[i]));
		Line->SetAutoWrapText(true);
		if (UVerticalBoxSlot* VSlot = VBox->AddChildToVerticalBox(Line))
		{
			VSlot->SetPadding(FMargin(0.0f, bHeader ? 0.0f : 2.0f, 0.0f, 0.0f));
		}
		ControlLines.Add(Line);
	}
	ControlsBorder->SetVisibility(ESlateVisibility::Collapsed);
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
