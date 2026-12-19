// Copyright TheCovertWeb Project. All Rights Reserved.

#include "Character/CWAnimNotifyStateSpawnProp.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"

void UCWAnimNotifyStateSpawnProp::NotifyBegin(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	float TotalDuration,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	if (!MeshComp || PropMesh.IsNull())
	{
		return;
	}

	AActor* Owner = MeshComp->GetOwner();
	if (!Owner)
	{
		return;
	}

	// 清理可能残留的旧挂件
	if (TWeakObjectPtr<UStaticMeshComponent>* Existing = SpawnedProps.Find(MeshComp))
	{
		if (Existing->IsValid())
		{
			(*Existing)->DestroyComponent();
		}
		SpawnedProps.Remove(MeshComp);
	}

	UStaticMesh* LoadedMesh = PropMesh.LoadSynchronous();
	if (!LoadedMesh)
	{
		return;
	}

	UStaticMeshComponent* PropComp = NewObject<UStaticMeshComponent>(Owner);
	if (!PropComp)
	{
		return;
	}

	PropComp->SetStaticMesh(LoadedMesh);
	PropComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PropComp->SetGenerateOverlapEvents(false);
	PropComp->RegisterComponent();
	PropComp->AttachToComponent(MeshComp, FAttachmentTransformRules::SnapToTargetNotIncludingScale, AttachSocketName);
	PropComp->SetRelativeTransform(RelativeTransform);

	SpawnedProps.Add(MeshComp, PropComp);
}

void UCWAnimNotifyStateSpawnProp::NotifyEnd(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	if (!MeshComp)
	{
		return;
	}

	if (TWeakObjectPtr<UStaticMeshComponent>* Existing = SpawnedProps.Find(MeshComp))
	{
		if (Existing->IsValid())
		{
			(*Existing)->DestroyComponent();
		}
		SpawnedProps.Remove(MeshComp);
	}
}
