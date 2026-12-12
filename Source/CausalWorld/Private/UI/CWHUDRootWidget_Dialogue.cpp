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
