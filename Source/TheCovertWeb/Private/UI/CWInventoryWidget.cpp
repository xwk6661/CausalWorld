// Copyright TheCovertWeb Project. All Rights Reserved.

#include "UI/CWInventoryWidget.h"
#include "Components/InvalidationBox.h"
#include "UI/CWInventoryWidgetController.h"

UCWInventoryWidget::UCWInventoryWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UCWInventoryWidget::EnsureController()
{
	if (!Controller)
	{
		Controller = NewObject<UCWInventoryWidgetController>(this);
		Controller->Initialize(this);
	}
}

void UCWInventoryWidget::InvalidateUIRetainedCache()
{
	if (RootInvalidationBox)
	{
		RootInvalidationBox->InvalidateLayoutAndVolatility();
	}
	InvalidateLayoutAndVolatility();
}

void UCWInventoryWidget::NativeConstruct()
{
	Super::NativeConstruct();
	EnsureController();
	Controller->Activate();
}

void UCWInventoryWidget::NativeDestruct()
{
	if (Controller)
	{
		Controller->Deactivate();
	}
	Super::NativeDestruct();
}

void UCWInventoryWidget::OnModalOpened()
{
	Super::OnModalOpened();
	EnsureController();
	Controller->Activate();
}

void UCWInventoryWidget::OnModalClosed()
{
	Super::OnModalClosed();
	if (Controller)
	{
		Controller->Deactivate();
	}
}

void UCWInventoryWidget::RefreshAllData()
{
	EnsureController();
	Controller->Refresh();
}

void UCWInventoryWidget::ApplyViewModel(const FCWInventoryWidgetViewModel& ViewModel)
{
	CurrentViewModel = ViewModel;
	BP_OnDataRefreshed();
	BP_OnStatsDataRefreshed();
	BP_OnInventoryDataRefreshed();
	InvalidateUIRetainedCache();
}

void UCWInventoryWidget::GetInventoryItemsData(TArray<FCWInventoryItemUIData>& OutItems) const
{
	OutItems = CurrentViewModel.Items;
}

void UCWInventoryWidget::GetAttributesData(TArray<FCWAttributeUIData>& OutAttributes) const
{
	OutAttributes = CurrentViewModel.CharacterSheet.Attributes;
}

void UCWInventoryWidget::GetSkillsData(TArray<FCWSkillUIData>& OutSkills) const
{
	OutSkills = CurrentViewModel.CharacterSheet.Skills;
}

void UCWInventoryWidget::GetProgressionData(FCWCharacterProgressionUIData& OutProgression) const
{
	OutProgression = CurrentViewModel.CharacterSheet.Progression;
}

bool UCWInventoryWidget::RequestAllocateStat(FName StatName)
{
	EnsureController();
	return Controller->RequestAllocateStat(StatName);
}

bool UCWInventoryWidget::RequestAllocateSkill(FName SkillName)
{
	EnsureController();
	return Controller->RequestAllocateSkill(SkillName);
}

bool UCWInventoryWidget::RequestDropItem(int32 SlotIndex)
{
	EnsureController();
	return Controller->RequestDropItem(SlotIndex);
}

bool UCWInventoryWidget::RequestUseItem(int32 SlotIndex)
{
	EnsureController();
	return Controller->RequestUseItem(SlotIndex);
}

void UCWInventoryWidget::RequestClose()
{
	EnsureController();
	Controller->RequestClose();
}
