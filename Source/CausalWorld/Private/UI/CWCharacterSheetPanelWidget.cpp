// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWCharacterSheetPanelWidget.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "UI/CWUITheme.h"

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

	FString Sig;
	for (const FCWAttributeUIData& Attr : ViewModel.Attributes)
	{
		Sig += FString::Printf(TEXT("|A:%s:%d:%d"), *Attr.AttributeName.ToString(), Attr.CurrentValue, Attr.bCanIncrease ? 1 : 0);
	}
	for (const FCWSkillUIData& Skill : ViewModel.Skills)
	{
		Sig += FString::Printf(TEXT("|S:%s:%d:%d"), *Skill.SkillName.ToString(), Skill.CurrentValue, Skill.bCanIncrease ? 1 : 0);
	}
	if (Sig == LastSignature || !WidgetTree)
	{
		return;
	}
	LastSignature = Sig;

	if (AttributeListBox)
	{
		StatRowNames.Reset();
		AttributeListBox->ClearChildren();
		const int32 StatCount = FMath::Min(ViewModel.Attributes.Num(), MaxStatRows);
		for (int32 i = 0; i < StatCount; ++i)
		{
			const FCWAttributeUIData& Attr = ViewModel.Attributes[i];
			const int32 BoundIdx = StatRowNames.Add(Attr.AttributeName);

			UHorizontalBox* RowBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Label->SetText(FText::FromString(FString::Printf(TEXT("%s  %d"), *Attr.DisplayName.ToString(), Attr.CurrentValue)));
			Label->SetColorAndOpacity(FSlateColor(CWUITheme::TextPrimary));
			if (UHorizontalBoxSlot* LabelSlot = RowBox->AddChildToHorizontalBox(Label))
			{
				LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			}

			if (Attr.bCanIncrease)
			{
				UButton* PlusBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
				PlusBtn->SetBackgroundColor(FLinearColor(0.24f, 0.44f, 0.24f, 0.92f));
				switch (BoundIdx)
				{
				case 0: PlusBtn->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleStatPlus0Clicked); break;
				case 1: PlusBtn->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleStatPlus1Clicked); break;
				case 2: PlusBtn->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleStatPlus2Clicked); break;
				case 3: PlusBtn->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleStatPlus3Clicked); break;
				case 4: PlusBtn->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleStatPlus4Clicked); break;
				case 5: PlusBtn->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleStatPlus5Clicked); break;
				case 6: PlusBtn->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleStatPlus6Clicked); break;
				default: break;
				}
				UTextBlock* PlusTxt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
				PlusTxt->SetText(FText::FromString(TEXT(" + ")));
				PlusTxt->SetColorAndOpacity(FSlateColor(FLinearColor::White));
				PlusBtn->AddChild(PlusTxt);
				RowBox->AddChildToHorizontalBox(PlusBtn);
			}

			if (UVerticalBoxSlot* RowSlot = AttributeListBox->AddChildToVerticalBox(RowBox))
			{
				RowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
			}
		}
	}

	if (SkillListBox)
	{
		SkillRowNames.Reset();
		SkillListBox->ClearChildren();
		const int32 SkillCount = FMath::Min(ViewModel.Skills.Num(), MaxSkillRows);
		for (int32 i = 0; i < SkillCount; ++i)
		{
			const FCWSkillUIData& Skill = ViewModel.Skills[i];
			const int32 BoundIdx = SkillRowNames.Add(Skill.SkillName);

			UHorizontalBox* RowBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Label->SetText(FText::FromString(FString::Printf(TEXT("%s  %d"), *Skill.DisplayName.ToString(), Skill.CurrentValue)));
			Label->SetColorAndOpacity(FSlateColor(CWUITheme::TextPrimary));
			if (UHorizontalBoxSlot* LabelSlot = RowBox->AddChildToHorizontalBox(Label))
			{
				LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			}

			if (Skill.bCanIncrease)
			{
				UButton* PlusBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
				PlusBtn->SetBackgroundColor(FLinearColor(0.24f, 0.44f, 0.24f, 0.92f));
				switch (BoundIdx)
				{
				case 0: PlusBtn->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleSkillPlus0Clicked); break;
				case 1: PlusBtn->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleSkillPlus1Clicked); break;
				case 2: PlusBtn->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleSkillPlus2Clicked); break;
				case 3: PlusBtn->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleSkillPlus3Clicked); break;
				case 4: PlusBtn->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleSkillPlus4Clicked); break;
				case 5: PlusBtn->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleSkillPlus5Clicked); break;
				case 6: PlusBtn->OnClicked.AddUniqueDynamic(this, &UCWCharacterSheetPanelWidget::HandleSkillPlus6Clicked); break;
				default: break;
				}
				UTextBlock* PlusTxt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
				PlusTxt->SetText(FText::FromString(TEXT(" + ")));
				PlusTxt->SetColorAndOpacity(FSlateColor(FLinearColor::White));
				PlusBtn->AddChild(PlusTxt);
				RowBox->AddChildToHorizontalBox(PlusBtn);
			}

			if (UVerticalBoxSlot* RowSlot = SkillListBox->AddChildToVerticalBox(RowBox))
			{
				RowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
			}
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
