// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWCharacterSheetPanelWidget.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

UCWCharacterSheetPanelWidget::UCWCharacterSheetPanelWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UCWCharacterSheetPanelWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (CloseButton)
	{
		CloseButton->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleCloseClicked);
	}
	if (InventoryTabButton)
	{
		InventoryTabButton->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleInventoryTabClicked);
	}

	CollectRows();
}

void UCWCharacterSheetPanelWidget::CollectRows()
{
	StatRowWidgets.Reset();
	StatLabelTexts.Reset();
	StatPlusButtons.Reset();
	SkillRowWidgets.Reset();
	SkillLabelTexts.Reset();
	SkillPlusButtons.Reset();
	if (!WidgetTree)
	{
		return;
	}

	auto FindWidget = [this](const FString& WidgetName) -> UWidget*
	{
		return WidgetTree->FindWidget(FName(*WidgetName));
	};

	for (int32 RowIdx = 0; RowIdx < MaxStatRows; ++RowIdx)
	{
		UWidget* RowWidget = FindWidget(FString::Printf(TEXT("StatRow%d"), RowIdx));
		UButton* PlusButton = Cast<UButton>(FindWidget(FString::Printf(TEXT("StatRow%dPlus"), RowIdx)));
		if (!RowWidget || !PlusButton)
		{
			continue;
		}
		StatRowWidgets.Add(RowWidget);
		StatLabelTexts.Add(Cast<UTextBlock>(FindWidget(FString::Printf(TEXT("StatRow%dLabel"), RowIdx))));
		StatPlusButtons.Add(PlusButton);
	}
	if (StatPlusButtons.IsValidIndex(0)) { StatPlusButtons[0]->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleStatPlus0Clicked); }
	if (StatPlusButtons.IsValidIndex(1)) { StatPlusButtons[1]->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleStatPlus1Clicked); }
	if (StatPlusButtons.IsValidIndex(2)) { StatPlusButtons[2]->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleStatPlus2Clicked); }
	if (StatPlusButtons.IsValidIndex(3)) { StatPlusButtons[3]->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleStatPlus3Clicked); }
	if (StatPlusButtons.IsValidIndex(4)) { StatPlusButtons[4]->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleStatPlus4Clicked); }
	if (StatPlusButtons.IsValidIndex(5)) { StatPlusButtons[5]->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleStatPlus5Clicked); }
	if (StatPlusButtons.IsValidIndex(6)) { StatPlusButtons[6]->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleStatPlus6Clicked); }

	for (int32 RowIdx = 0; RowIdx < MaxSkillRows; ++RowIdx)
	{
		UWidget* RowWidget = FindWidget(FString::Printf(TEXT("SkillRow%d"), RowIdx));
		UButton* PlusButton = Cast<UButton>(FindWidget(FString::Printf(TEXT("SkillRow%dPlus"), RowIdx)));
		if (!RowWidget || !PlusButton)
		{
			continue;
		}
		SkillRowWidgets.Add(RowWidget);
		SkillLabelTexts.Add(Cast<UTextBlock>(FindWidget(FString::Printf(TEXT("SkillRow%dLabel"), RowIdx))));
		SkillPlusButtons.Add(PlusButton);
	}
	if (SkillPlusButtons.IsValidIndex(0)) { SkillPlusButtons[0]->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleSkillPlus0Clicked); }
	if (SkillPlusButtons.IsValidIndex(1)) { SkillPlusButtons[1]->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleSkillPlus1Clicked); }
	if (SkillPlusButtons.IsValidIndex(2)) { SkillPlusButtons[2]->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleSkillPlus2Clicked); }
	if (SkillPlusButtons.IsValidIndex(3)) { SkillPlusButtons[3]->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleSkillPlus3Clicked); }
	if (SkillPlusButtons.IsValidIndex(4)) { SkillPlusButtons[4]->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleSkillPlus4Clicked); }
	if (SkillPlusButtons.IsValidIndex(5)) { SkillPlusButtons[5]->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleSkillPlus5Clicked); }
	if (SkillPlusButtons.IsValidIndex(6)) { SkillPlusButtons[6]->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleSkillPlus6Clicked); }
}

void UCWCharacterSheetPanelWidget::ApplyViewModel(const FCWCharacterSheetViewModel& ViewModel, bool bShow)
{
	const bool bVisible = bShow && ViewModel.bHasData;
	SetVisibility(bVisible ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);

	if (!bVisible)
	{
		bWasVisible = false;
		return;
	}

	if (!bWasVisible && Anim_OpenFade)
	{
		PlayAnimation(Anim_OpenFade);
	}
	bWasVisible = true;

	if (NameText) { NameText->SetText(ViewModel.NameText); }
	if (ClassText) { ClassText->SetText(ViewModel.ClassText); }
	if (LevelText) { LevelText->SetText(ViewModel.LevelText); }
	if (CoinsText) { CoinsText->SetText(ViewModel.CoinsText); }
	if (ReputationTitleText)
	{
		ReputationTitleText->SetText(ViewModel.ReputationTitle);
		ReputationTitleText->SetColorAndOpacity(FSlateColor(ViewModel.ReputationTitleColor));
	}
	if (ReputationBodyText) { ReputationBodyText->SetText(ViewModel.ReputationBody); }
	if (TraitText)
	{
		TraitText->SetText(ViewModel.TraitText);
		TraitText->SetColorAndOpacity(FSlateColor(ViewModel.TraitColor));
	}
	if (FooterText) { FooterText->SetText(ViewModel.FooterText); }

	StatRowNames.Reset();
	int32 VisibleStats = 0;
	for (const FCWAttributeUIData& Attr : ViewModel.Attributes)
	{
		if (!StatRowWidgets.IsValidIndex(VisibleStats))
		{
			break;
		}
		if (UTextBlock* Label = StatLabelTexts.IsValidIndex(VisibleStats)
			? StatLabelTexts[VisibleStats].Get() : nullptr)
		{
			Label->SetText(FText::FromString(FString::Printf(TEXT("%s  %d"),
				*Attr.DisplayName.ToString(), Attr.CurrentValue)));
		}
		if (UButton* PlusButton = StatPlusButtons.IsValidIndex(VisibleStats)
			? StatPlusButtons[VisibleStats].Get() : nullptr)
		{
			PlusButton->SetVisibility(Attr.bCanIncrease
				? ESlateVisibility::Visible
				: ESlateVisibility::Collapsed);
		}
		StatRowWidgets[VisibleStats]->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		StatRowNames.Add(Attr.AttributeName);
		++VisibleStats;
	}
	for (int32 RowIdx = VisibleStats; RowIdx < StatRowWidgets.Num(); ++RowIdx)
	{
		if (StatRowWidgets[RowIdx])
		{
			StatRowWidgets[RowIdx]->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	SkillRowNames.Reset();
	int32 VisibleSkills = 0;
	for (const FCWSkillUIData& Skill : ViewModel.Skills)
	{
		if (!SkillRowWidgets.IsValidIndex(VisibleSkills))
		{
			break;
		}
		if (UTextBlock* Label = SkillLabelTexts.IsValidIndex(VisibleSkills)
			? SkillLabelTexts[VisibleSkills].Get() : nullptr)
		{
			Label->SetText(FText::FromString(FString::Printf(TEXT("%s  %d"),
				*Skill.DisplayName.ToString(), Skill.CurrentValue)));
		}
		if (UButton* PlusButton = SkillPlusButtons.IsValidIndex(VisibleSkills)
			? SkillPlusButtons[VisibleSkills].Get() : nullptr)
		{
			PlusButton->SetVisibility(Skill.bCanIncrease
				? ESlateVisibility::Visible
				: ESlateVisibility::Collapsed);
		}
		SkillRowWidgets[VisibleSkills]->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		SkillRowNames.Add(Skill.SkillName);
		++VisibleSkills;
	}
	for (int32 RowIdx = VisibleSkills; RowIdx < SkillRowWidgets.Num(); ++RowIdx)
	{
		if (SkillRowWidgets[RowIdx])
		{
			SkillRowWidgets[RowIdx]->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

void UCWCharacterSheetPanelWidget::EmitAllocateStat(int32 RowIdx)
{
	if (StatRowNames.IsValidIndex(RowIdx))
	{
		OnCharacterSheetAction.Broadcast(ECWCharacterSheetPanelAction::AllocateStat, StatRowNames[RowIdx]);
	}
}

void UCWCharacterSheetPanelWidget::EmitAllocateSkill(int32 RowIdx)
{
	if (SkillRowNames.IsValidIndex(RowIdx))
	{
		OnCharacterSheetAction.Broadcast(ECWCharacterSheetPanelAction::AllocateSkill, SkillRowNames[RowIdx]);
	}
}

void UCWCharacterSheetPanelWidget::HandleCloseClicked() { OnCharacterSheetAction.Broadcast(ECWCharacterSheetPanelAction::Close, NAME_None); }
void UCWCharacterSheetPanelWidget::HandleInventoryTabClicked() { OnCharacterSheetAction.Broadcast(ECWCharacterSheetPanelAction::SwitchToInventory, NAME_None); }

void UCWCharacterSheetPanelWidget::HandleStatPlus0Clicked() { EmitAllocateStat(0); }
void UCWCharacterSheetPanelWidget::HandleStatPlus1Clicked() { EmitAllocateStat(1); }
void UCWCharacterSheetPanelWidget::HandleStatPlus2Clicked() { EmitAllocateStat(2); }
void UCWCharacterSheetPanelWidget::HandleStatPlus3Clicked() { EmitAllocateStat(3); }
void UCWCharacterSheetPanelWidget::HandleStatPlus4Clicked() { EmitAllocateStat(4); }
void UCWCharacterSheetPanelWidget::HandleStatPlus5Clicked() { EmitAllocateStat(5); }
void UCWCharacterSheetPanelWidget::HandleStatPlus6Clicked() { EmitAllocateStat(6); }

void UCWCharacterSheetPanelWidget::HandleSkillPlus0Clicked() { EmitAllocateSkill(0); }
void UCWCharacterSheetPanelWidget::HandleSkillPlus1Clicked() { EmitAllocateSkill(1); }
void UCWCharacterSheetPanelWidget::HandleSkillPlus2Clicked() { EmitAllocateSkill(2); }
void UCWCharacterSheetPanelWidget::HandleSkillPlus3Clicked() { EmitAllocateSkill(3); }
void UCWCharacterSheetPanelWidget::HandleSkillPlus4Clicked() { EmitAllocateSkill(4); }
void UCWCharacterSheetPanelWidget::HandleSkillPlus5Clicked() { EmitAllocateSkill(5); }
void UCWCharacterSheetPanelWidget::HandleSkillPlus6Clicked() { EmitAllocateSkill(6); }
