// Copyright CausalWorld Project. All Rights Reserved.

#include "Combat/AnimNotifyState_CWWeaponTrace.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/ICWCombatEntityInterface.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"

UAnimNotifyState_CWWeaponTrace::UAnimNotifyState_CWWeaponTrace()
{
	TraceRadius = 7.0f;
	DamageOverride = 0.0f;
	PoiseDamageOverride = 0.0f;

	SocketNames.Add(FName(TEXT("weapon_base")));
	SocketNames.Add(FName(TEXT("weapon_mid")));
	SocketNames.Add(FName(TEXT("weapon_tip")));
}

void UAnimNotifyState_CWWeaponTrace::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	if (!MeshComp) return;

	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor) return;

	// 获取武器网格体与插槽点
	USceneComponent* WeaponComp = nullptr;
	TArray<FName> ActiveSockets = SocketNames;

	if (ICWCombatEntityInterface* Entity = Cast<ICWCombatEntityInterface>(OwnerActor))
	{
		WeaponComp = Entity->GetWeaponMeshComponent();
		TArray<FName> InterfaceSockets = Entity->GetWeaponTraceSockets();
		if (InterfaceSockets.Num() > 0)
		{
			ActiveSockets = InterfaceSockets;
		}
	}

	if (!WeaponComp)
	{
		WeaponComp = MeshComp;
	}

	TArray<FVector> StartPositions = SampleSocketLocations(WeaponComp, ActiveSockets);
	PreviousSocketPositionsMap.Add(MeshComp, StartPositions);
	HitActorsMap.Add(MeshComp, TSet<TWeakObjectPtr<AActor>>());

	// 驱动战斗组件进入活跃判定状态
	UCWCombatComponent* CombatComp = OwnerActor->FindComponentByClass<UCWCombatComponent>();
	if (CombatComp)
	{
		CombatComp->SetCombatState(ECWCombatActionState::ActiveDamage);
	}
}

void UAnimNotifyState_CWWeaponTrace::NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);

	if (!MeshComp) return;
	UWorld* World = MeshComp->GetWorld();
	if (!World) return;

	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor) return;

	USceneComponent* WeaponComp = nullptr;
	TArray<FName> ActiveSockets = SocketNames;

	if (ICWCombatEntityInterface* Entity = Cast<ICWCombatEntityInterface>(OwnerActor))
	{
		WeaponComp = Entity->GetWeaponMeshComponent();
		TArray<FName> InterfaceSockets = Entity->GetWeaponTraceSockets();
		if (InterfaceSockets.Num() > 0)
		{
			ActiveSockets = InterfaceSockets;
		}
	}

	if (!WeaponComp)
	{
		WeaponComp = MeshComp;
	}

	TArray<FVector> CurrentPositions = SampleSocketLocations(WeaponComp, ActiveSockets);
	TArray<FVector>* PrevPositionsPtr = PreviousSocketPositionsMap.Find(MeshComp);
	TSet<TWeakObjectPtr<AActor>>* HitActorsPtr = HitActorsMap.Find(MeshComp);

	if (!PrevPositionsPtr || !HitActorsPtr)
	{
		return;
	}

	UCWCombatComponent* CombatComp = OwnerActor->FindComponentByClass<UCWCombatComponent>();
	const float BaseDMG = DamageOverride > 0.0f ? DamageOverride : (CombatComp ? 25.0f : 20.0f);
	const float PoiseDMG = PoiseDamageOverride > 0.0f ? PoiseDamageOverride : (CombatComp ? 35.0f : 30.0f);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(OwnerActor);
	QueryParams.bTraceComplex = true;
	QueryParams.bReturnPhysicalMaterial = false;

	// 对每一个插槽，从上一帧位置向当前帧位置扫掠球体
	for (int32 i = 0; i < CurrentPositions.Num(); ++i)
	{
		FVector StartPos = (PrevPositionsPtr->IsValidIndex(i)) ? (*PrevPositionsPtr)[i] : CurrentPositions[i];
		FVector EndPos = CurrentPositions[i];
		FVector SwingDir = (EndPos - StartPos).GetSafeNormal();
		if (SwingDir.IsNearlyZero())
		{
			SwingDir = OwnerActor->GetActorForwardVector();
		}

		TArray<FHitResult> HitResults;
		bool bHit = World->SweepMultiByChannel(
			HitResults,
			StartPos,
			EndPos,
			FQuat::Identity,
			ECC_Pawn,
			FCollisionShape::MakeSphere(TraceRadius),
			QueryParams
		);

		if (bHit)
		{
			for (const FHitResult& Hit : HitResults)
			{
				AActor* Victim = Hit.GetActor();
				if (!Victim || Victim == OwnerActor)
				{
					continue;
				}

				// 精准物理判定校验：过滤虚空边缘假命中
				if (ACharacter* VictimChar = Cast<ACharacter>(Victim))
				{
					USkeletalMeshComponent* VictimMesh = VictimChar->GetMesh();
					FVector CoreLoc = (VictimMesh && VictimMesh->DoesSocketExist(FName(TEXT("spine_03"))))
						? VictimMesh->GetSocketLocation(FName(TEXT("spine_03")))
						: VictimChar->GetActorLocation();
					if (FVector::Dist2D(Hit.ImpactPoint, CoreLoc) > 60.0f)
					{
						continue;
					}
				}

				// 去重：本次挥砍每个目标只命中一次
				if (HitActorsPtr->Contains(Victim))
				{
					continue;
				}

				HitActorsPtr->Add(Victim);

				if (CombatComp)
				{
					CombatComp->ProcessPrecisionHit(Hit, SwingDir, BaseDMG, PoiseDMG);
				}
			}
		}
	}

	// 插槽之间横向连线扫掠 (防止在两插槽之间的极薄刀锋穿透目标)
	for (int32 i = 0; i < CurrentPositions.Num() - 1; ++i)
	{
		FVector SegmentStart = CurrentPositions[i];
		FVector SegmentEnd = CurrentPositions[i + 1];
		FVector SwingDir = OwnerActor->GetActorForwardVector();

		TArray<FHitResult> EdgeHits;
		bool bEdgeHit = World->SweepMultiByChannel(
			EdgeHits,
			SegmentStart,
			SegmentEnd,
			FQuat::Identity,
			ECC_Pawn,
			FCollisionShape::MakeSphere(TraceRadius * 0.8f),
			QueryParams
		);

		if (bEdgeHit)
		{
			for (const FHitResult& Hit : EdgeHits)
			{
				AActor* Victim = Hit.GetActor();
				if (!Victim || Victim == OwnerActor || HitActorsPtr->Contains(Victim))
				{
					continue;
				}

				HitActorsPtr->Add(Victim);

				if (CombatComp)
				{
					CombatComp->ProcessPrecisionHit(Hit, SwingDir, BaseDMG, PoiseDMG);
				}
			}
		}
	}

	// 更新上一帧位置
	*PrevPositionsPtr = CurrentPositions;
}

void UAnimNotifyState_CWWeaponTrace::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	if (!MeshComp) return;

	PreviousSocketPositionsMap.Remove(MeshComp);
	HitActorsMap.Remove(MeshComp);

	AActor* OwnerActor = MeshComp->GetOwner();
	if (OwnerActor)
	{
		UCWCombatComponent* CombatComp = OwnerActor->FindComponentByClass<UCWCombatComponent>();
		if (CombatComp && CombatComp->CurrentCombatState == ECWCombatActionState::ActiveDamage)
		{
			CombatComp->SetCombatState(ECWCombatActionState::Recovery);
		}
	}
}

TArray<FVector> UAnimNotifyState_CWWeaponTrace::SampleSocketLocations(USceneComponent* WeaponComp, const TArray<FName>& InSocketNames) const
{
	TArray<FVector> Locations;
	if (!WeaponComp) return Locations;

	for (const FName& SName : InSocketNames)
	{
		if (WeaponComp->DoesSocketExist(SName))
		{
			Locations.Add(WeaponComp->GetSocketLocation(SName));
		}
	}

	// 沿武器/拳部朝向分布 3 个采样点，覆盖真实拳风/刀身切削面
	if (Locations.Num() == 0)
	{
		const FVector Base = WeaponComp->GetComponentLocation();
		const FVector Fwd = WeaponComp->GetForwardVector();
		Locations.Add(Base);
		Locations.Add(Base + Fwd * 20.0f);
		Locations.Add(Base + Fwd * 40.0f);
	}

	return Locations;
}
