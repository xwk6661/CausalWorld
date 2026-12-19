// Copyright TheCovertWeb Project. All Rights Reserved.

#include "Combat/CWAnimNotifyStateComboWindow.h"
#include "Combat/CWCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"

void UCWAnimNotifyStateComboWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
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

void UCWAnimNotifyStateComboWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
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
