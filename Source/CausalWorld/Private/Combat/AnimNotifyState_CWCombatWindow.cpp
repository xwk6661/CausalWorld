// Copyright CausalWorld Project. All Rights Reserved.

#include "Combat/AnimNotifyState_CWCombatWindow.h"
#include "Combat/CWCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"

// -----------------------------------------------------------------------------
// Combo Window
// -----------------------------------------------------------------------------
void UAnimNotifyState_CWComboWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (MeshComp && MeshComp->GetOwner())
	{
		if (UCWCombatComponent* CombatComp = MeshComp->GetOwner()->FindComponentByClass<UCWCombatComponent>())
		{
			CombatComp->OpenComboWindow();
		}
	}
}

void UAnimNotifyState_CWComboWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	if (MeshComp && MeshComp->GetOwner())
	{
		if (UCWCombatComponent* CombatComp = MeshComp->GetOwner()->FindComponentByClass<UCWCombatComponent>())
		{
			CombatComp->CloseComboWindow();
		}
	}
}

// -----------------------------------------------------------------------------
// Parry Window
// -----------------------------------------------------------------------------
void UAnimNotifyState_CWParryWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (MeshComp && MeshComp->GetOwner())
	{
		if (UCWCombatComponent* CombatComp = MeshComp->GetOwner()->FindComponentByClass<UCWCombatComponent>())
		{
			CombatComp->bIsParryWindowOpen = true;
		}
	}
}

void UAnimNotifyState_CWParryWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	if (MeshComp && MeshComp->GetOwner())
	{
		if (UCWCombatComponent* CombatComp = MeshComp->GetOwner()->FindComponentByClass<UCWCombatComponent>())
		{
			CombatComp->bIsParryWindowOpen = false;
			if (CombatComp->CurrentCombatState == ECWCombatActionState::Parrying)
			{
				CombatComp->SetCombatState(ECWCombatActionState::Recovery);
			}
		}
	}
}

// -----------------------------------------------------------------------------
// I-Frame Window
// -----------------------------------------------------------------------------
void UAnimNotifyState_CWIFrame::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (MeshComp && MeshComp->GetOwner())
	{
		if (UCWCombatComponent* CombatComp = MeshComp->GetOwner()->FindComponentByClass<UCWCombatComponent>())
		{
			CombatComp->bIsIFrameActive = true;
		}
	}
}

void UAnimNotifyState_CWIFrame::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	if (MeshComp && MeshComp->GetOwner())
	{
		if (UCWCombatComponent* CombatComp = MeshComp->GetOwner()->FindComponentByClass<UCWCombatComponent>())
		{
			CombatComp->bIsIFrameActive = false;
		}
	}
}

// -----------------------------------------------------------------------------
// Hyper Armor Window
// -----------------------------------------------------------------------------
void UAnimNotifyState_CWHyperArmor::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (MeshComp && MeshComp->GetOwner())
	{
		if (UCWCombatComponent* CombatComp = MeshComp->GetOwner()->FindComponentByClass<UCWCombatComponent>())
		{
			CombatComp->bIsHyperArmorActive = true;
		}
	}
}

void UAnimNotifyState_CWHyperArmor::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	if (MeshComp && MeshComp->GetOwner())
	{
		if (UCWCombatComponent* CombatComp = MeshComp->GetOwner()->FindComponentByClass<UCWCombatComponent>())
		{
			CombatComp->bIsHyperArmorActive = false;
		}
	}
}
