// Copyright AIWorld Project. All Rights Reserved.

#include "AIWorldInteractionComponent.h"
#include "AIWorldItemActor.h"
#include "AIWorldNPCCharacter.h"
#include "AIWorldCharacter.h"
#include "SpecialStatsComponent.h"
#include "AIWorldHUD.h"
#include "AIWorldGameModeBase.h"
#include "AIWorldLog.h"
#include "WorldSimulation.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "CollisionQueryParams.h"

UAIWorldInteractionComponent::UAIWorldInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	TraceDistance = 400.0f;
	MagneticSnapRadius = 50.0f;
	MagneticSnapMaxAngle = 15.0f;
	PlayerContainerID = FName(TEXT("Player_Inventory"));
	GroundContainerID = FName(TEXT("Ground"));

	FocusedItem = nullptr;
	FocusedNPC = nullptr;
}

void UAIWorldInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UpdateFocusedTargets();
}

void UAIWorldInteractionComponent::UpdateFocusedTargets()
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

	AAIWorldItemActor* BestItem = FindBestInteractable(ViewLoc, ViewDir, PawnLoc, true);
	AAIWorldNPCCharacter* BestNPC = FindBestNPC(ViewLoc, ViewDir, PawnLoc, true);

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

AAIWorldItemActor* UAIWorldInteractionComponent::FindBestInteractable(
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

	// 1. Direct viewport ray trace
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
		if (AAIWorldItemActor* DirectItem = Cast<AAIWorldItemActor>(DirectHit.GetActor()))
		{
			const float DistFromPawn = FVector::Dist(PawnLocation, DirectItem->GetActorLocation());
			if (DistFromPawn <= TraceDistance)
			{
				return DirectItem;
			}
		}
	}

	// 2. Magnetic soft snap
	AAIWorldItemActor* BestCandidate = nullptr;
	float BestScore = MAX_FLT;
	const float CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(MagneticSnapMaxAngle));

	for (TActorIterator<AAIWorldItemActor> It(World); It; ++It)
	{
		AAIWorldItemActor* Candidate = *It;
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

		const FVector DirFromCamera = (ItemLoc - ViewLocation).GetSafeNormal();
		const float Dot = FVector::DotProduct(NormDir, DirFromCamera);
		if (Dot < CosHalfAngle)
		{
			continue;
		}

		const FVector CrossVec = FVector::CrossProduct(NormDir, ItemLoc - ViewLocation);
		const float PerpendicularDist = CrossVec.Size();
		if (PerpendicularDist > MagneticSnapRadius)
		{
			continue;
		}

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
				continue;
			}
		}

		float Score = PerpendicularDist + (DistFromPawn * 0.05f);
		if (Score < BestScore)
		{
			BestScore = Score;
			BestCandidate = Candidate;
		}
	}

	return BestCandidate;
}

AAIWorldNPCCharacter* UAIWorldInteractionComponent::FindBestNPC(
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

	// Direct trace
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
		if (AAIWorldNPCCharacter* DirectNPC = Cast<AAIWorldNPCCharacter>(DirectHit.GetActor()))
		{
			const float DistFromPawn = FVector::Dist(PawnLocation, DirectNPC->GetActorLocation());
			if (DistFromPawn <= TraceDistance)
			{
				return DirectNPC;
			}
		}
	}

	// Soft cone check for NPC
	AAIWorldNPCCharacter* BestNPC = nullptr;
	float BestDist = MAX_FLT;
	const float CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(FMath::Max(MagneticSnapMaxAngle, 20.0f)));

	for (TActorIterator<AAIWorldNPCCharacter> It(World); It; ++It)
	{
		AAIWorldNPCCharacter* Candidate = *It;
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

bool UAIWorldInteractionComponent::TryInteract()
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

bool UAIWorldInteractionComponent::InteractWithItem(AAIWorldItemActor* ItemActor)
{
	if (!ItemActor)
	{
		return false;
	}

	UWorldSimulation* Sim = ResolveWorldSimulation();
	if (Sim)
	{
		// Detect if any NPC is within 800cm witnessing the pickup
		bool bWitness = false;
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<AAIWorldNPCCharacter> It(World); It; ++It)
			{
				if (GetOwner() && FVector::Dist(GetOwner()->GetActorLocation(), (*It)->GetActorLocation()) < 800.0f)
				{
					bWitness = true;
					break;
				}
			}
		}

		bool bTransferred = Sim->MoveItem(
			GroundContainerID,
			PlayerContainerID,
			ItemActor->ItemUniqueId,
			ItemActor->Count,
			bWitness,
			FName(TEXT("Player")));

		if (!bTransferred)
		{
			UE_LOG(LogAIWorld, Warning, TEXT("[Interaction] Failed to transfer item %s via WorldSimulation."), *ItemActor->ItemUniqueId.ToString());
		}

		// Update Player SPECIAL carry weight and movement constraints
		if (AAIWorldCharacter* Char = Cast<AAIWorldCharacter>(GetOwner()))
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

	UE_LOG(LogAIWorld, Log, TEXT("[Interaction] Picked up item: %s (Count: %d, Stolen: %d)."),
		*ItemActor->ItemUniqueId.ToString(), ItemActor->Count, ItemActor->bIsStolen ? 1 : 0);

	if (FocusedItem == ItemActor)
	{
		FocusedItem = nullptr;
	}

	ItemActor->SetActorHiddenInGame(true);
	ItemActor->SetActorEnableCollision(false);
	ItemActor->Destroy();

	return true;
}

bool UAIWorldInteractionComponent::InteractWithNPC(AAIWorldNPCCharacter* NPCActor)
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
		if (AAIWorldHUD* AIHUD = Cast<AAIWorldHUD>(PC->GetHUD()))
		{
			if (NPCActor->IsDead())
			{
				AIHUD->OpenLooting(NPCActor);
				UE_LOG(LogAIWorld, Log, TEXT("[Interaction] Opened corpse looting for dead NPC: %s"), *NPCActor->DisplayName.ToString());
				return true;
			}
			else
			{
				AIHUD->OpenDialogue(NPCActor);
				UE_LOG(LogAIWorld, Log, TEXT("[Interaction] Opened dialogue with NPC: %s"), *NPCActor->DisplayName.ToString());
				return true;
			}
		}
	}

	return false;
}

UWorldSimulation* UAIWorldInteractionComponent::ResolveWorldSimulation() const
{
	if (UWorld* World = GetWorld())
	{
		if (AAIWorldGameModeBase* GM = World->GetAuthGameMode<AAIWorldGameModeBase>())
		{
			return GM->WorldSimulation;
		}
	}
	return nullptr;
}
