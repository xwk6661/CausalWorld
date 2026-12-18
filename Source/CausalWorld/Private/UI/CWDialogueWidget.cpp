#include "UI/CWDialogueWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/CWLog.h"
#include "Engine/Texture2D.h"
#include "UI/CWDialogueChoiceWidget.h"
#include "UI/CWUIKitSubsystem.h"
#include "UI/CWUITheme.h"

namespace
{
	void ApplyFontSize(UTextBlock* TextWidget, float Size)
	{
		if (!TextWidget)
		{
			return;
		}
		FSlateFontInfo FontInfo = TextWidget->GetFont();
		FontInfo.Size = FMath::Max(6, FMath::RoundToInt(Size));
		TextWidget->SetFont(FontInfo);
	}
}

void UCWDialogueWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (CloseButton)
	{
		CloseButton->OnClicked.AddUniqueDynamic(this, &UCWDialogueWidget::HandleCloseClicked);
	}
	if (HistoryToggleButton)
	{
		HistoryToggleButton->OnClicked.AddUniqueDynamic(this, &UCWDialogueWidget::HandleHistoryToggleClicked);
	}
	if (SpeechSkipButton)
	{
		SpeechSkipButton->OnClicked.AddUniqueDynamic(this, &UCWDialogueWidget::HandleSpeechSkipClicked);
	}
	if (ScrollUpButton)
	{
		ScrollUpButton->OnClicked.AddUniqueDynamic(this, &UCWDialogueWidget::HandleScrollUpClicked);
	}
	if (ScrollDownButton)
	{
		ScrollDownButton->OnClicked.AddUniqueDynamic(this, &UCWDialogueWidget::HandleScrollDownClicked);
	}
	if (HistoryUpButton)
	{
		HistoryUpButton->OnClicked.AddUniqueDynamic(this, &UCWDialogueWidget::HandleHistoryUpClicked);
	}
	if (HistoryDownButton)
	{
		HistoryDownButton->OnClicked.AddUniqueDynamic(this, &UCWDialogueWidget::HandleHistoryDownClicked);
	}

	EnsureChoicePool();
	EnsureHistoryPool();
}

void UCWDialogueWidget::EnsureChoicePool()
{
	if (!ChoicesContainer || ChoiceWidgetPool.Num() >= 4)
	{
		return;
	}

	if (!ChoiceWidgetClass)
	{
		if (!bLoggedMissingChoiceClass)
		{
			bLoggedMissingChoiceClass = true;
			UE_LOG(LogCW, Warning,
				TEXT("[CWDialogueWidget] ChoiceWidgetClass 未配置，请在 WBP_CWDialoguePanel 的 Class Defaults 中指定 WBP_CWDialogueChoice。"));
		}
		return;
	}

	ChoicesContainer->ClearChildren();
	ChoiceWidgetPool.Reserve(4);
	for (int32 i = 0; i < 4; ++i)
	{
		UCWDialogueChoiceWidget* ItemWidget = CreateWidget<UCWDialogueChoiceWidget>(this, ChoiceWidgetClass);
		if (!ItemWidget)
		{
			continue;
		}
		ItemWidget->OnChoiceSelected.AddUniqueDynamic(this, &UCWDialogueWidget::HandleChoiceSelected);
		ItemWidget->SetVisibility(ESlateVisibility::Collapsed);
		UPanelSlot* PanelSlot = ChoicesContainer->AddChild(ItemWidget);
		if (UVerticalBoxSlot* VSlot = Cast<UVerticalBoxSlot>(PanelSlot))
		{
			VSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
		}
		ChoiceWidgetPool.Add(ItemWidget);
	}
}

void UCWDialogueWidget::EnsureHistoryPool()
{
	if (!HistoryListContainer || !WidgetTree || HistoryRowTextPool.Num() >= 6)
	{
		return;
	}

	HistoryListContainer->ClearChildren();
	HistoryRowTextPool.Reserve(6);
	for (int32 i = 0; i < 6; ++i)
	{
		UTextBlock* RowText = WidgetTree->ConstructWidget<UTextBlock>(
			UTextBlock::StaticClass(),
			*FString::Printf(TEXT("DialogueHistoryEntry_%d"), i));
		if (!RowText)
		{
			continue;
		}
		RowText->SetAutoWrapText(true);
		RowText->SetVisibility(ESlateVisibility::Collapsed);
		UPanelSlot* PanelSlot = HistoryListContainer->AddChild(RowText);
		if (UVerticalBoxSlot* VSlot = Cast<UVerticalBoxSlot>(PanelSlot))
		{
			VSlot->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 6.0f));
		}
		HistoryRowTextPool.Add(RowText);
	}
}

bool UCWDialogueWidget::ApplyUIKitTexture(
	UImage* TargetImage,
	FName AssetId,
	const FLinearColor& FallbackTint) const
{
	if (!TargetImage || AssetId.IsNone())
	{
		return false;
	}
	if (UCWUIKitSubsystem* UIKit = UCWUIKitSubsystem::Get(this))
	{
		if (UTexture2D* Tex = UIKit->Resolve(AssetId))
		{
			TargetImage->SetBrushFromTexture(Tex, false);
			TargetImage->SetColorAndOpacity(FLinearColor::White);
			return true;
		}
	}
	TargetImage->SetColorAndOpacity(FallbackTint);
	return false;
}

void UCWDialogueWidget::ApplyViewModel(const FCWDialogueViewModel& ViewModel)
{
	const float SafeScale = FMath::Clamp(ViewModel.UIScale, 0.5f, 2.5f);
	ProbeSnapshot.bVisible = ViewModel.bVisible;
	ProbeSnapshot.Scale = SafeScale;

	SetVisibility(ViewModel.bVisible
		? ESlateVisibility::SelfHitTestInvisible
		: ESlateVisibility::Collapsed);
	if (!ViewModel.bVisible)
	{
		if (bWasVisible)
		{
			bWasVisible = false;
			BP_OnDialogueClosed();
		}
		bWasTypewriterComplete = true;
		ProbeSnapshot = FCWDialogueProbeSnapshot();
		ProbeSnapshot.Scale = SafeScale;
		return;
	}

	EnsureChoicePool();
	EnsureHistoryPool();

	if (!bWasVisible)
	{
		bWasVisible = true;
		BP_OnDialogueOpened(ViewModel.TitleText, ViewModel.bSceneMode);
	}

	if (TitleText)
	{
		TitleText->SetText(ViewModel.TitleText);
		ApplyFontSize(TitleText, 18.0f * SafeScale);
	}
	if (SubtitleText)
	{
		SubtitleText->SetText(ViewModel.SubtitleText);
		ApplyFontSize(SubtitleText, 11.0f * SafeScale);
	}

	const bool bPortraitDrawn = PortraitImage
		&& ViewModel.bShowPortrait
		&& ApplyUIKitTexture(PortraitImage, ViewModel.PortraitAssetId, CWUITheme::GoldTitle);
	if (PortraitImage)
	{
		PortraitImage->SetVisibility(bPortraitDrawn
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
	}

	const bool bCrestDrawn = CrestImage
		&& ViewModel.bShowCrest
		&& ApplyUIKitTexture(CrestImage, ViewModel.CrestAssetId, CWUITheme::GoldTitle);
	if (CrestImage)
	{
		CrestImage->SetVisibility(bCrestDrawn
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
	}

	if (HeaderBadgeBorder)
	{
		const bool bShowFallbackBadge = ViewModel.bShowFallbackBadge
			&& !bPortraitDrawn
			&& !bCrestDrawn;
		HeaderBadgeBorder->SetVisibility(bShowFallbackBadge
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
		if (bShowFallbackBadge && HeaderBadgeText)
		{
			HeaderBadgeText->SetText(ViewModel.HeaderBadgeText);
		}
	}

	const bool bEmotionDrawn = EmotionIcon
		&& ViewModel.bShowEmotion
		&& ApplyUIKitTexture(EmotionIcon, ViewModel.EmotionAssetId, CWUITheme::TextSecondary);
	if (EmotionIcon)
	{
		EmotionIcon->SetVisibility(bEmotionDrawn
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
	}

	if (HistoryToggleText)
	{
		HistoryToggleText->SetText(ViewModel.HistoryToggleText);
		HistoryToggleText->SetColorAndOpacity(FSlateColor(ViewModel.HistoryToggleColor));
	}
	if (SpeechAccentBar)
	{
		SpeechAccentBar->SetColorAndOpacity(ViewModel.AccentBarColor);
	}
	if (CueText)
	{
		CueText->SetVisibility(ViewModel.bShowCue
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
		if (ViewModel.bShowCue)
		{
			CueText->SetText(ViewModel.CueText);
			ApplyFontSize(CueText, 12.0f * SafeScale);
		}
	}
	if (BodyText)
	{
		BodyText->SetText(ViewModel.BodyText);
		BodyText->SetColorAndOpacity(FSlateColor(ViewModel.BodyTextColor));
		ApplyFontSize(BodyText, 14.0f * SafeScale);
	}

	if (bWasTypewriterComplete && !ViewModel.bTypewriterComplete)
	{
		bWasTypewriterComplete = false;
	}
	if (ViewModel.bTypewriterComplete && !bWasTypewriterComplete)
	{
		bWasTypewriterComplete = true;
		BP_OnTypewriterCompleted();
	}

	if (SkipHintText)
	{
		SkipHintText->SetVisibility(ViewModel.bShowSkipHint
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
	}
	if (SpeechSkipButton)
	{
		SpeechSkipButton->SetVisibility(ViewModel.bHistoryOpen
			? ESlateVisibility::Collapsed
			: ESlateVisibility::Visible);
	}
	if (ChoicesContainer)
	{
		ChoicesContainer->SetVisibility(ViewModel.bShowChoices
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
	}

	const FCWDialogueChoiceViewModel HiddenChoice;
	for (int32 SlotIndex = 0; SlotIndex < ChoiceWidgetPool.Num(); ++SlotIndex)
	{
		if (UCWDialogueChoiceWidget* ChoiceWidget = ChoiceWidgetPool[SlotIndex])
		{
			ChoiceWidget->ApplyViewModel(
				ViewModel.Choices.IsValidIndex(SlotIndex)
					? ViewModel.Choices[SlotIndex]
					: HiddenChoice);
		}
	}

	if (ScrollUpButton)
	{
		ScrollUpButton->SetVisibility(ViewModel.bShowScrollControls
			? ESlateVisibility::Visible
			: ESlateVisibility::Collapsed);
	}
	if (ScrollDownButton)
	{
		ScrollDownButton->SetVisibility(ViewModel.bShowScrollControls
			? ESlateVisibility::Visible
			: ESlateVisibility::Collapsed);
	}
	if (ScrollHintText)
	{
		ScrollHintText->SetVisibility(ViewModel.bShowScrollControls
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
		if (ViewModel.bShowScrollControls)
		{
			ScrollHintText->SetText(ViewModel.ScrollHintText);
		}
	}

	if (HistoryPanel)
	{
		HistoryPanel->SetVisibility(ViewModel.bShowHistoryPanel
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
	}
	if (HistoryEmptyText)
	{
		HistoryEmptyText->SetVisibility(ViewModel.bShowHistoryEmpty
			? ESlateVisibility::SelfHitTestInvisible
			: ESlateVisibility::Collapsed);
		if (ViewModel.bShowHistoryEmpty)
		{
			HistoryEmptyText->SetText(ViewModel.HistoryEmptyText);
		}
	}
	for (int32 RowIndex = 0; RowIndex < HistoryRowTextPool.Num(); ++RowIndex)
	{
		UTextBlock* RowText = HistoryRowTextPool[RowIndex];
		if (!RowText)
		{
			continue;
		}
		const FCWDialogueHistoryRowViewModel* RowModel =
			ViewModel.HistoryRows.IsValidIndex(RowIndex) ? &ViewModel.HistoryRows[RowIndex] : nullptr;
		if (!RowModel || !RowModel->bVisible)
		{
			RowText->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		RowText->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		RowText->SetText(RowModel->Text);
		RowText->SetColorAndOpacity(FSlateColor(RowModel->TextColor));
		ApplyFontSize(RowText, 12.0f * FMath::Clamp(RowModel->UIScale, 0.5f, 2.5f));
	}

	ProbeSnapshot.Speaker = ViewModel.Speaker;
	ProbeSnapshot.Subtitle = ViewModel.Subtitle;
	ProbeSnapshot.BodyPreview = ViewModel.BodyPreview;
	ProbeSnapshot.ChoiceCount = ViewModel.ChoiceCount;
	ProbeSnapshot.VisibleChoiceCount = ViewModel.VisibleChoiceCount;
	ProbeSnapshot.HistoryCount = ViewModel.HistoryCount;
	ProbeSnapshot.bSceneMode = ViewModel.bSceneMode;
	ProbeSnapshot.bHistoryOpen = ViewModel.bHistoryOpen;
	ProbeSnapshot.bTypewriterComplete = ViewModel.bTypewriterComplete;
}

void UCWDialogueWidget::HandleCloseClicked()
{
	OnDialogueAction.Broadcast(ECWDialogueAction::Close, 0);
}

void UCWDialogueWidget::HandleHistoryToggleClicked()
{
	OnDialogueAction.Broadcast(ECWDialogueAction::ToggleHistory, 0);
}

void UCWDialogueWidget::HandleSpeechSkipClicked()
{
	OnDialogueAction.Broadcast(ECWDialogueAction::SkipTypewriter, 0);
}

void UCWDialogueWidget::HandleScrollUpClicked()
{
	OnDialogueAction.Broadcast(ECWDialogueAction::ScrollUp, 0);
}

void UCWDialogueWidget::HandleScrollDownClicked()
{
	OnDialogueAction.Broadcast(ECWDialogueAction::ScrollDown, 0);
}

void UCWDialogueWidget::HandleHistoryUpClicked()
{
	OnDialogueAction.Broadcast(ECWDialogueAction::HistoryUp, 0);
}

void UCWDialogueWidget::HandleHistoryDownClicked()
{
	OnDialogueAction.Broadcast(ECWDialogueAction::HistoryDown, 0);
}

void UCWDialogueWidget::HandleChoiceSelected(int32 SlotIndex)
{
	OnDialogueAction.Broadcast(ECWDialogueAction::SelectChoice, SlotIndex);
}
