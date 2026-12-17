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
#include "Core/CWGameplayTypes.h"
#include "UI/CWUIKitSubsystem.h"
#include "UI/CWUITheme.h"
#include "Character/CWCharacter.h"
#include "Character/CWNPCCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Interaction/CWInteractionComponent.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWCombatTypes.h"
#include "Combat/CWTargetingComponent.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWHUD.h"
#include "Engine/World.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/CWInteractionComponent.h"
#include "Simulation/CWContentRegistrySubsystem.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWWorldClockSubsystem.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/Quest/CWQuestWebSubsystem.h"
#include "UI/CWUIKitMap.h"
#include "UI/CWHUDRootWidgetInternal.h"
#include "Core/CWProjectSettings.h"
#include "UI/CWOverheadBarkWidget.h"

using namespace CWHUDRootWidgetInternal;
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
void UCWHUDRootWidget::BuildOverheadBarkPool()
{
	if (TSubclassOf<UCWOverheadBarkWidget> BarkWBPClass = UCWProjectSettings::Get()->ResolveOverheadBarkWidgetClass())
	{
		CustomOverheadBarkWidgets.Reserve(6);
		for (int32 i = 0; i < 6; ++i)
		{
			UCWOverheadBarkWidget* BarkWidget = CreateWidget<UCWOverheadBarkWidget>(this, BarkWBPClass);
			if (!BarkWidget)
			{
				BarkWidget = WidgetTree->ConstructWidget<UCWOverheadBarkWidget>(
					BarkWBPClass, *FString::Printf(TEXT("WBP_CWOverheadBark_%d"), i));
				if (BarkWidget)
				{
					BarkWidget->SetPlayerContext(GetPlayerContext());
				}
			}
			if (!BarkWidget)
			{
				continue;
			}
			AddToPanel(HUDLayer, BarkWidget, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.5f, 1.0f),
				FVector2D::ZeroVector, FVector2D::ZeroVector, true);
			BarkWidget->SetVisibility(ESlateVisibility::Collapsed);
			CustomOverheadBarkWidgets.Add(BarkWidget);
		}
		if (CustomOverheadBarkWidgets.Num() > 0)
		{
			return;
		}
	}

	OverheadBarkWidgets.Reserve(6);
	for (int32 i = 0; i < 6; ++i)
	{
		FOverheadBarkWidgets Entry;
		Entry.Root = MakeBorder(*FString::Printf(TEXT("OverheadBarkBorder_%d"), i),
			FLinearColor(0.03f, 0.036f, 0.052f, 0.92f), FMargin(0.0f));
		AddToPanel(HUDLayer, Entry.Root, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.5f, 1.0f),
			FVector2D::ZeroVector, FVector2D::ZeroVector, true);

		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(),
			*FString::Printf(TEXT("OverheadBarkRow_%d"), i));
		Entry.Root->SetContent(Row);

		Entry.StripBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(),
			*FString::Printf(TEXT("OverheadBarkStripBox_%d"), i));
		Entry.StripBox->SetWidthOverride(4.0f);
		Entry.StripBox->SetMinDesiredHeight(34.0f);
		Entry.Strip = MakeImage(*FString::Printf(TEXT("OverheadBarkStrip_%d"), i), CWUITheme::GoldTitle);
		Entry.StripBox->SetContent(Entry.Strip);
		if (UHorizontalBoxSlot* StripSlot = Row->AddChildToHorizontalBox(Entry.StripBox))
		{
			StripSlot->SetPadding(FMargin(8.0f, 6.0f, 0.0f, 6.0f));
			StripSlot->SetVerticalAlignment(VAlign_Fill);
		}

		Entry.ContentBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(),
			*FString::Printf(TEXT("OverheadBarkContentBox_%d"), i));
		Entry.ContentBox->SetMaxDesiredWidth(270.0f);
		UVerticalBox* TextCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(),
			*FString::Printf(TEXT("OverheadBarkTextCol_%d"), i));
		Entry.ContentBox->SetContent(TextCol);

		Entry.SpeakerText = MakeText(*FString::Printf(TEXT("OverheadBarkSpeaker_%d"), i), 11, CWUITheme::GoldTitle);
		if (UVerticalBoxSlot* SpSlot = TextCol->AddChildToVerticalBox(Entry.SpeakerText))
		{
			SpSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 2.0f));
		}

		Entry.BodyText = MakeText(*FString::Printf(TEXT("OverheadBarkBody_%d"), i), 13, CWUITheme::TextPrimary);
		Entry.BodyText->SetAutoWrapText(true);
		TextCol->AddChildToVerticalBox(Entry.BodyText);

		if (UHorizontalBoxSlot* BodySlot = Row->AddChildToHorizontalBox(Entry.ContentBox))
		{
			BodySlot->SetPadding(FMargin(10.0f, 6.0f, 12.0f, 6.0f));
			BodySlot->SetVerticalAlignment(VAlign_Center);
		}

		Entry.TailGlyph = MakeText(*FString::Printf(TEXT("OverheadBarkTail_%d"), i), 11, CWUITheme::GoldTitle);
		Entry.TailGlyph->SetText(FText::FromString(TEXT("▼")));
		AddToPanel(HUDLayer, Entry.TailGlyph, FAnchors(0.0f, 0.0f, 0.0f, 0.0f), FVector2D(0.5f, 0.5f),
			FVector2D::ZeroVector, FVector2D::ZeroVector, true);

		Entry.Root->SetVisibility(ESlateVisibility::Collapsed);
		Entry.TailGlyph->SetVisibility(ESlateVisibility::Collapsed);
		OverheadBarkWidgets.Add(Entry);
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
	if (!LockedActor || !ProjectWorldToHUDCanvas(PC, LockedActor->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f), ScreenPos))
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
		if (!ProjectWorldToHUDCanvas(PC, Damage.WorldLocation + FVector(0.0f, 0.0f, Elapsed * 45.0f), ScreenLoc))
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
void UCWHUDRootWidget::RefreshOverheadBarks(
	ACWHUD* HUD, float ViewW, float ViewH, float S, float DeltaSeconds, bool bAdvanceLife)
{
	for (int32 i = HUD->ActiveOverheadBarks.Num() - 1; i >= 0; --i)
	{
		FCWOverheadBark& Bark = HUD->ActiveOverheadBarks[i];
		if (bAdvanceLife)
		{
			Bark.RemainingTime -= DeltaSeconds;
		}
		if (Bark.RemainingTime <= 0.0f || !Bark.SpeakerActor.IsValid())
		{
			HUD->ActiveOverheadBarks.RemoveAt(i);
		}
	}

	const bool bUseCustomBarkWidgets = CustomOverheadBarkWidgets.Num() > 0;
	const int32 PoolCapacity = bUseCustomBarkWidgets ? CustomOverheadBarkWidgets.Num() : OverheadBarkWidgets.Num();

	if (!bAdvanceLife)
	{
		if (bUseCustomBarkWidgets)
		{
			for (TObjectPtr<UCWOverheadBarkWidget>& BarkWidget : CustomOverheadBarkWidgets)
			{
				if (BarkWidget)
				{
					BarkWidget->SetVisibility(ESlateVisibility::Collapsed);
				}
			}
		}
		else
		{
			for (FOverheadBarkWidgets& Entry : OverheadBarkWidgets)
			{
				Entry.Root->SetVisibility(ESlateVisibility::Collapsed);
				Entry.TailGlyph->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
		return;
	}

	APlayerController* PC = HUD->GetOwningPlayerController();
	if (!PC)
	{
		return;
	}

	const ACWCharacter* PlayerChar = Cast<ACWCharacter>(PC->GetPawn());
	const AActor* FocusedNPC = (PlayerChar && PlayerChar->InteractionComponent)
		? static_cast<const AActor*>(PlayerChar->InteractionComponent->FocusedNPC)
		: nullptr;
	const FVector ViewOrigin = PC->PlayerCameraManager
		? PC->PlayerCameraManager->GetCameraLocation()
		: (PlayerChar ? PlayerChar->GetActorLocation() : FVector::ZeroVector);

	TArray<FVector2D> PlacedPositions;
	int32 Used = 0;
	for (int32 i = HUD->ActiveOverheadBarks.Num() - 1; i >= 0 && Used < PoolCapacity; --i)
	{
		const FCWOverheadBark& Bark = HUD->ActiveOverheadBarks[i];
		AActor* Speaker = Bark.SpeakerActor.Get();
		if (!Speaker)
		{
			continue;
		}

		// 距离裁剪：超过 26m 的远景 NPC 不在屏幕上悬浮 Bark，避免干扰前景视野
		if (FVector::DistSquared(ViewOrigin, Speaker->GetActorLocation()) > FMath::Square(2600.0f))
		{
			continue;
		}

		// 贴头锚点：优先挂接骨骼 head 插槽，回退胶囊体顶 + 22cm（紧贴角色头顶，不再高高悬空）
		FVector Anchor = Speaker->GetActorLocation() + FVector(0.0f, 0.0f, 108.0f);
		if (const ACWNPCCharacter* NPC = Cast<ACWNPCCharacter>(Speaker))
		{
			const USkeletalMeshComponent* SkelMesh = NPC->GetMesh();
			if (SkelMesh && SkelMesh->DoesSocketExist(TEXT("head")))
			{
				Anchor = SkelMesh->GetSocketLocation(TEXT("head")) + FVector(0.0f, 0.0f, 24.0f);
			}
			else if (const UCapsuleComponent* Capsule = NPC->GetCapsuleComponent())
			{
				Anchor = NPC->GetActorLocation() + FVector(0.0f, 0.0f, Capsule->GetScaledCapsuleHalfHeight() + 22.0f);
			}
			else
			{
				Anchor = NPC->GetOverheadPromptLocation();
			}
		}

		FVector2D ScreenPos = FVector2D::ZeroVector;
		if (!ProjectWorldToHUDCanvas(PC, Anchor, ScreenPos))
		{
			continue;
		}

		// 屏幕外裁剪（在 DPI 逻辑画布空间留出小幅边距）
		if (ScreenPos.X < -60.0f || ScreenPos.X > ViewW + 60.0f ||
			ScreenPos.Y < 40.0f || ScreenPos.Y > ViewH + 40.0f)
		{
			continue;
		}

		// 仅当该 NPC 恰好为当前 [E] 聚焦目标时向上小幅避让交互提示条
		const float FocusAvoidY = (FocusedNPC == Speaker) ? (30.0f * S) : 0.0f;
		float X = FMath::Clamp(ScreenPos.X, 150.0f * S, ViewW - 150.0f * S);
		float Y = FMath::Clamp(ScreenPos.Y - FocusAvoidY, 90.0f * S, ViewH - 60.0f * S);

		// 简易防重叠：多人同屏发言时向上错位
		for (const FVector2D& Prev : PlacedPositions)
		{
			if (FMath::Abs(X - Prev.X) < 220.0f * S && FMath::Abs(Y - Prev.Y) < 68.0f * S)
			{
				Y = FMath::Max(85.0f * S, Prev.Y - 72.0f * S);
			}
		}
		PlacedPositions.Add(FVector2D(X, Y));

		const float Elapsed = FMath::Max(0.0f, Bark.TotalDuration - Bark.RemainingTime);
		const float FadeIn = FMath::Clamp(Elapsed / 0.18f, 0.0f, 1.0f);
		const float FadeOut = FMath::Clamp(Bark.RemainingTime / 0.45f, 0.0f, 1.0f);
		const float Alpha = FMath::Min(FadeIn, FadeOut);

		const float MaxBarkWidth = FMath::Clamp(270.0f * S, 200.0f, ViewW * 0.34f);
		if (bUseCustomBarkWidgets)
		{
			if (UCWOverheadBarkWidget* BarkWidget = CustomOverheadBarkWidgets[Used])
			{
				BarkWidget->ApplyBarkData(Bark.SpeakerName, Bark.Message, Bark.AccentColor, Alpha, S, MaxBarkWidth);
				BarkWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
				SetSlotPos(BarkWidget, FVector2D(X, Y - 2.0f * S));
			}
		}
		else
		{
			FOverheadBarkWidgets& Entry = OverheadBarkWidgets[Used];
			Entry.SpeakerText->SetText(FText::FromString(Bark.SpeakerName));
			SetTextColor(Entry.SpeakerText, Bark.AccentColor);
			SetFontSize(Entry.SpeakerText, 11.0f * S);

			Entry.BodyText->SetText(FText::FromString(Bark.Message));
			SetTextColor(Entry.BodyText, CWUITheme::TextPrimary);
			SetFontSize(Entry.BodyText, 13.0f * S);

			Entry.ContentBox->SetMaxDesiredWidth(MaxBarkWidth);
			Entry.StripBox->SetMinDesiredHeight(34.0f * S);
			SetImageTint(Entry.Strip, Bark.AccentColor);

			Entry.Root->SetRenderOpacity(Alpha);
			Entry.Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			SetSlotPos(Entry.Root, FVector2D(X, Y - 10.0f * S));

			SetTextColor(Entry.TailGlyph, Bark.AccentColor);
			SetFontSize(Entry.TailGlyph, 11.0f * S);
			Entry.TailGlyph->SetRenderOpacity(Alpha);
			Entry.TailGlyph->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			SetSlotPos(Entry.TailGlyph, FVector2D(X, Y - 2.0f * S));
		}

		++Used;
	}

	if (bUseCustomBarkWidgets)
	{
		for (int32 i = Used; i < CustomOverheadBarkWidgets.Num(); ++i)
		{
			if (CustomOverheadBarkWidgets[i])
			{
				CustomOverheadBarkWidgets[i]->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
	}
	else
	{
		for (int32 i = Used; i < OverheadBarkWidgets.Num(); ++i)
		{
			OverheadBarkWidgets[i].Root->SetVisibility(ESlateVisibility::Collapsed);
			OverheadBarkWidgets[i].TailGlyph->SetVisibility(ESlateVisibility::Collapsed);
		}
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
