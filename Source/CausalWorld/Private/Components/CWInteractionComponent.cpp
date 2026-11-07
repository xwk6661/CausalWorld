// Copyright CausalWorld Project. All Rights Reserved.

#include "Components/CWInteractionComponent.h"
#include "Inventory/CWItemActor.h"
#include "Character/CWNPCCharacter.h"
#include "Character/CWCharacter.h"
#include "SpecialStatsComponent.h"
#include "Framework/CWHUD.h"
#include "Framework/CWGameModeBase.h"
#include "Framework/CWLog.h"
#include "WorldSimulation.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "CollisionQueryParams.h"

UCWInteractionComponent::UCWInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	TraceDistance = 400.0f;          // 4米射线探测
	MagneticSnapRadius = 50.0f;      // 50厘米软吸附半径
	MagneticSnapMaxAngle = 15.0f;    // 15度视锥夹角
	PlayerContainerID = FName(TEXT("Player_Inventory"));
	GroundContainerID = FName(TEXT("Ground"));

	FocusedItem = nullptr;
	FocusedNPC = nullptr;
}

void UCWInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// 每一帧更新准星所聚焦的最佳物理道具或 NPC 目标
	UpdateFocusedTargets();
}

void UCWInteractionComponent::UpdateFocusedTargets()
{
	APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!OwnerPawn)
	{
		FocusedItem = nullptr;
		FocusedNPC = nullptr;
		return;
	}

	FVector ViewLoc = OwnerPawn->GetActorLocation() + FVector(0.f, 0.f, 60.f);
	FRotator ViewRot = OwnerPawn->GetControlRotation();

	if (APlayerController* PC = Cast<APlayerController>(OwnerPawn->GetController()))
	{
		PC->GetPlayerViewPoint(ViewLoc, ViewRot);
	}

	const FVector ViewDir = ViewRot.Vector();
	const FVector PawnLoc = OwnerPawn->GetActorLocation();

	// 分别搜索视线内的最佳道具与最佳 NPC
	ACWItemActor* BestItem = FindBestInteractable(ViewLoc, ViewDir, PawnLoc, true);
	ACWNPCCharacter* BestNPC = FindBestNPC(ViewLoc, ViewDir, PawnLoc, true);

	// 若二者同时存在，优先聚焦物理距离更近者
	if (BestItem && BestNPC)
	{
		const float ItemDist = FVector::Dist(PawnLoc, BestItem->GetActorLocation());
		const float NPCDist = FVector::Dist(PawnLoc, BestNPC->GetActorLocation());

		if (ItemDist <= NPCDist)
		{
			FocusedItem = BestItem;
			FocusedNPC = nullptr;
		}
		else
		{
			FocusedNPC = BestNPC;
			FocusedItem = nullptr;
		}
	}
	else if (BestItem)
	{
		FocusedItem = BestItem;
		FocusedNPC = nullptr;
	}
	else if (BestNPC)
	{
		FocusedNPC = BestNPC;
		FocusedItem = nullptr;
	}
	else
	{
		FocusedItem = nullptr;
		FocusedNPC = nullptr;
	}
}

ACWItemActor* UCWInteractionComponent::FindBestInteractable(
	const FVector& ViewLocation,
	const FVector& ViewDirection,
	const FVector& PawnLocation,
	bool bCheckOcclusion)
{
	UWorld* World = GetWorld();
	if (!World && GetOwner()) { World = GetOwner()->GetWorld(); }
	if (!World && GetOuter()) { World = GetOuter()->GetWorld(); }
	if (!World) { return nullptr; }

	const FVector NormDir = ViewDirection.GetSafeNormal();
	const float CamToPawnDist = FVector::Dist(ViewLocation, PawnLocation);
	const float TotalRayLength = CamToPawnDist + TraceDistance;
	const FVector TraceEnd = ViewLocation + (NormDir * TotalRayLength);

	// 1. 视口正中直接射线检测 (Direct Viewport Ray Trace)
	FHitResult DirectHit;
	FCollisionQueryParams DirectParams(SCENE_QUERY_STAT(InteractionDirectTrace), true);
	DirectParams.bTraceComplex = true;
	if (GetOwner())
	{
		DirectParams.AddIgnoredActor(GetOwner());
	}

	bool bHit = World->LineTraceSingleByChannel(
		DirectHit,
		ViewLocation,
		TraceEnd,
		ECC_Visibility,
		DirectParams);

	if (bHit && DirectHit.GetActor())
	{
		if (ACWItemActor* DirectItem = Cast<ACWItemActor>(DirectHit.GetActor()))
		{
			const float DistFromPawn = FVector::Dist(PawnLocation, DirectItem->GetActorLocation());
			if (DistFromPawn <= TraceDistance)
			{
				return DirectItem; // 准星正中直接击中，直接返回
			}
		}
	}

	// 2. 软性磁性吸附锥体判定 (50cm 半径 / 15° 视线锥角)
	ACWItemActor* BestCandidate = nullptr;
	float BestScore = MAX_FLT;
	const float CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(MagneticSnapMaxAngle));

	for (TActorIterator<ACWItemActor> It(World); It; ++It)
	{
		ACWItemActor* Candidate = *It;
		if (!Candidate || Candidate->IsHidden() || Candidate == GetOwner())
		{
			continue;
		}

		const FVector ItemLoc = Candidate->GetActorLocation();
		const float DistFromPawn = FVector::Dist(PawnLocation, ItemLoc);
		if (DistFromPawn > TraceDistance || DistFromPawn <= KINDA_SMALL_NUMBER)
		{
			continue;
		}

		// 视线夹角判定
		const FVector DirFromCamera = (ItemLoc - ViewLocation).GetSafeNormal();
		const float Dot = FVector::DotProduct(NormDir, DirFromCamera);
		if (Dot < CosHalfAngle)
		{
			continue;
		}

		// 射线垂直投影距离判定
		const FVector CrossVec = FVector::CrossProduct(NormDir, ItemLoc - ViewLocation);
		const float PerpendicularDist = CrossVec.Size();
		if (PerpendicularDist > MagneticSnapRadius)
		{
			continue;
		}

		// 3. 静态掩体遮挡检测 (防止隔墙吸附)
		if (bCheckOcclusion)
		{
			FHitResult WallHit;
			FCollisionQueryParams OccParams(SCENE_QUERY_STAT(InteractionOcclusionTrace), true);
			if (GetOwner()) { OccParams.AddIgnoredActor(GetOwner()); }
			OccParams.AddIgnoredActor(Candidate);

			const FVector PawnChestLoc = PawnLocation + FVector(0.f, 0.f, 40.0f);
			bool bOccluded = World->LineTraceSingleByChannel(
				WallHit,
				PawnChestLoc,
				ItemLoc,
				ECC_Visibility,
				OccParams);

			if (bOccluded && WallHit.bBlockingHit && WallHit.GetActor() != Candidate)
			{
				continue; // 被石墙或箱子完全阻挡
			}
		}

		// 计算最佳加权得分 (垂直距离越近越优先)
		float Score = PerpendicularDist + (DistFromPawn * 0.05f);
		if (Score < BestScore)
		{
			BestScore = Score;
			BestCandidate = Candidate;
		}
	}

	return BestCandidate;
}

ACWNPCCharacter* UCWInteractionComponent::FindBestNPC(
	const FVector& ViewLocation,
	const FVector& ViewDirection,
	const FVector& PawnLocation,
	bool bCheckOcclusion)
{
	UWorld* World = GetWorld();
	if (!World && GetOwner()) { World = GetOwner()->GetWorld(); }
	if (!World && GetOuter()) { World = GetOuter()->GetWorld(); }
	if (!World) { return nullptr; }

	const FVector NormDir = ViewDirection.GetSafeNormal();
	const float CamToPawnDist = FVector::Dist(ViewLocation, PawnLocation);
	const float TotalRayLength = CamToPawnDist + TraceDistance;
	const FVector TraceEnd = ViewLocation + (NormDir * TotalRayLength);

	// 1. 正向射线直接击中
	FHitResult DirectHit;
	FCollisionQueryParams DirectParams(SCENE_QUERY_STAT(NPCInteractionDirectTrace), true);
	DirectParams.bTraceComplex = true;
	if (GetOwner())
	{
		DirectParams.AddIgnoredActor(GetOwner());
	}

	bool bHit = World->LineTraceSingleByChannel(
		DirectHit,
		ViewLocation,
		TraceEnd,
		ECC_Visibility,
		DirectParams);

	if (bHit && DirectHit.GetActor())
	{
		if (ACWNPCCharacter* DirectNPC = Cast<ACWNPCCharacter>(DirectHit.GetActor()))
		{
			const float DistFromPawn = FVector::Dist(PawnLocation, DirectNPC->GetActorLocation());
			if (DistFromPawn <= TraceDistance)
			{
				return DirectNPC;
			}
		}
	}

	// 2. 软锥体辅助判定 (角度 20°)
	ACWNPCCharacter* BestNPC = nullptr;
	float BestDist = MAX_FLT;
	const float CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(FMath::Max(MagneticSnapMaxAngle, 20.0f)));

	for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
	{
		ACWNPCCharacter* Candidate = *It;
		if (!Candidate || Candidate == GetOwner())
		{
			continue;
		}

		const FVector NPCLoc = Candidate->GetActorLocation();
		const float DistFromPawn = FVector::Dist(PawnLocation, NPCLoc);
		if (DistFromPawn > TraceDistance)
		{
			continue;
		}

		const FVector DirFromCamera = (NPCLoc - ViewLocation).GetSafeNormal();
		const float Dot = FVector::DotProduct(NormDir, DirFromCamera);
		if (Dot < CosHalfAngle)
		{
			continue;
		}

		if (DistFromPawn < BestDist)
		{
			BestDist = DistFromPawn;
			BestNPC = Candidate;
		}
	}

	return BestNPC;
}

bool UCWInteractionComponent::TryInteract()
{
	if (FocusedItem)
	{
		return InteractWithItem(FocusedItem);
	}
	if (FocusedNPC)
	{
		return InteractWithNPC(FocusedNPC);
	}
	return false;
}

bool UCWInteractionComponent::InteractWithItem(ACWItemActor* ItemActor)
{
	if (!ItemActor)
	{
		return false;
	}

	UWorldSimulation* Sim = ResolveWorldSimulation();
	if (Sim)
	{
		// 检测 800cm 半径内是否有 NPC 目击此拾取动作
		bool bWitness = false;
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
			{
				if (GetOwner() && FVector::Dist(GetOwner()->GetActorLocation(), (*It)->GetActorLocation()) < 800.0f)
				{
					bWitness = true;
					break;
				}
			}
		}

		// 经由单写者将物品从地面转移至玩家行囊
		bool bTransferred = Sim->MoveItem(
			GroundContainerID,
			PlayerContainerID,
			ItemActor->ItemUniqueId,
			ItemActor->Count,
			bWitness,
			FName(TEXT("Player")));

		if (!bTransferred)
		{
			UE_LOG(LogCW, Warning, TEXT("[Interaction] 单写者拒绝转移物品: %s"), *ItemActor->ItemUniqueId.ToString());
		}

		// 重新统计玩家行囊负重并更新移动速度/跳跃约束
		if (ACWCharacter* Char = Cast<ACWCharacter>(GetOwner()))
		{
			if (Sim->AuthoritativeState)
			{
				if (FItemStackContainer* Inv = Sim->AuthoritativeState->Containers.Find(PlayerContainerID))
				{
					if (Char->SpecialStats)
					{
						Char->SpecialStats->RecalculateCarryWeight(Inv->Stacks);
					}
					Char->UpdateMovementConstraints();
				}
			}
		}
	}

	UE_LOG(LogCW, Log, TEXT("[Interaction] 拾取物品: %s (数量: %d, 红标赃物: %d)."),
		*ItemActor->ItemUniqueId.ToString(), ItemActor->Count, ItemActor->bIsStolen ? 1 : 0);

	if (FocusedItem == ItemActor)
	{
		FocusedItem = nullptr;
	}

	// 销毁场景中的物理掉落物 Actor
	ItemActor->SetActorHiddenInGame(true);
	ItemActor->SetActorEnableCollision(false);
	ItemActor->Destroy();

	return true;
}

bool UCWInteractionComponent::InteractWithNPC(ACWNPCCharacter* NPCActor)
{
	if (!NPCActor)
	{
		return false;
	}

	APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!OwnerPawn)
	{
		return false;
	}

	if (APlayerController* PC = Cast<APlayerController>(OwnerPawn->GetController()))
	{
		if (ACWHUD* AIHUD = Cast<ACWHUD>(PC->GetHUD()))
		{
			// 智能分流：若 NPC 已阵亡，呼出遗体搜刮面板；若存活，开启对白博弈会话
			if (NPCActor->IsDead())
			{
				AIHUD->OpenLooting(NPCActor);
				UE_LOG(LogCW, Log, TEXT("[Interaction] 开启遗体搜刮面板: %s"), *NPCActor->DisplayName.ToString());
				return true;
			}
			else
			{
				AIHUD->OpenDialogue(NPCActor);
				UE_LOG(LogCW, Log, TEXT("[Interaction] 开启对白交互会话: %s"), *NPCActor->DisplayName.ToString());
				return true;
			}
		}
	}

	return false;
}

UWorldSimulation* UCWInteractionComponent::ResolveWorldSimulation() const
{
	if (UWorld* World = GetWorld())
	{
		if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
		{
			return GM->WorldSimulation;
		}
	}
	return nullptr;
}
