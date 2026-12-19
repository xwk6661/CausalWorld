// Copyright TheCovertWeb Project. All Rights Reserved.

#include "Combat/CWAnimNotifyStateParryWindow.h"
#include "Combat/CWCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"

void UCWAnimNotifyStateParryWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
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

void UCWAnimNotifyStateParryWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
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
