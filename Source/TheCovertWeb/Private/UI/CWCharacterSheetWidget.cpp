// Copyright TheCovertWeb Project. All Rights Reserved.

#include "UI/CWCharacterSheetWidget.h"
#include "Components/InvalidationBox.h"
#include "UI/CWCharacterSheetController.h"

UCWCharacterSheetWidget::UCWCharacterSheetWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UCWCharacterSheetWidget::EnsureController()
{
	if (!Controller)
	{
		Controller = NewObject<UCWCharacterSheetController>(this);
		Controller->Initialize(this);
	}
}

void UCWCharacterSheetWidget::InvalidateUIRetainedCache()
{
	if (RootInvalidationBox)
	{
		RootInvalidationBox->InvalidateLayoutAndVolatility();
	}
	InvalidateLayoutAndVolatility();
}

void UCWCharacterSheetWidget::NativeConstruct()
{
	Super::NativeConstruct();
	EnsureController();
	Controller->Activate();
}

void UCWCharacterSheetWidget::NativeDestruct()
{
	if (Controller)
	{
		Controller->Deactivate();
	}
	Super::NativeDestruct();
}

void UCWCharacterSheetWidget::OnModalOpened()
{
	Super::OnModalOpened();
	EnsureController();
	Controller->Activate();
}

void UCWCharacterSheetWidget::OnModalClosed()
{
	Super::OnModalClosed();
	if (Controller)
	{
		Controller->Deactivate();
	}
}

void UCWCharacterSheetWidget::RefreshAllData()
{
	EnsureController();
	Controller->Refresh();
}

void UCWCharacterSheetWidget::ApplyViewModel(const FCWCharacterSheetViewModel& ViewModel)
{
	CurrentViewModel = ViewModel;
	BP_OnCharacterSheetRefreshed();
	InvalidateUIRetainedCache();
}

void UCWCharacterSheetWidget::GetAttributesData(TArray<FCWAttributeUIData>& OutAttributes) const
{
	OutAttributes = CurrentViewModel.Attributes;
}

void UCWCharacterSheetWidget::GetSkillsData(TArray<FCWSkillUIData>& OutSkills) const
{
	OutSkills = CurrentViewModel.Skills;
}

void UCWCharacterSheetWidget::GetProgressionData(FCWCharacterProgressionUIData& OutProgression) const
{
	OutProgression = CurrentViewModel.Progression;
}

bool UCWCharacterSheetWidget::RequestAllocateStat(FName StatName)
{
	EnsureController();
	return Controller->RequestAllocateStat(StatName);
}

bool UCWCharacterSheetWidget::RequestAllocateSkill(FName SkillName)
{
	EnsureController();
	return Controller->RequestAllocateSkill(SkillName);
}

void UCWCharacterSheetWidget::RequestSwitchToInventory()
{
	EnsureController();
	Controller->RequestSwitchToInventory();
}

void UCWCharacterSheetWidget::RequestClose()
{
	EnsureController();
	Controller->RequestClose();
}
