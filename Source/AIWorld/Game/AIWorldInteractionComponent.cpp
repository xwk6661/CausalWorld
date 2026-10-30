// Copyright AIWorld Project. All Rights Reserved.

#include "AIWorldInteractionComponent.h"
#include "AIWorldItemActor.h"
#include "AIWorldGameModeBase.h"
#include "Runtime/WorldSimulation.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "CollisionQueryParams.h"
#include "AIWorldLog.h"

UAIWorldInteractionComponent::UAIWorldInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	TraceDistance = 400.0f;
	MagneticSnapRadius = 50.0f;
	MagneticSnapMaxAngle = 15.0f;
	FocusedItem = nullptr;
}

void UAIWorldInteractionComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UAIWorldInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UpdateFocusedItem();
}

void UAIWorldInteractionComponent::UpdateFocusedItem()
{
	APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!OwnerPawn)
	{
		FocusedItem = nullptr;
		return;
	}

	FVector ViewLoc = OwnerPawn->GetActorLocation() + FVector(0.f, 0.f, 60.f);
	FRotator ViewRot = OwnerPawn->GetControlRotation();

	if (APlayerController* PC = Cast<APlayerController>(OwnerPawn->GetController()))
	{
		PC->GetPlayerViewPoint(ViewLoc, ViewRot);
	}

	FVector ViewDir = ViewRot.Vector();
	FocusedItem = FindBestInteractable(ViewLoc, ViewDir, OwnerPawn->GetActorLocation(), true);
}

AAIWorldItemActor* UAIWorldInteractionComponent::FindBestInteractable(
	const FVector& ViewLocation,
	const FVector& ViewDirection,
	const FVector& PawnLocation,
	bool bCheckOcclusion)
{
	UWorld* World = GetWorld();
	if (!World && GetOwner())
	{
		World = GetOwner()->GetWorld();
	}
	if (!World && GetOuter())
	{
		World = GetOuter()->GetWorld();
	}
	if (!World)
	{
		return nullptr;
	}

	const FVector NormDir = ViewDirection.GetSafeNormal();

	// In third-person, the camera is behind the pawn.
	// The ray must cover the distance from camera to pawn PLUS the player's 400cm reach.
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
			// Verify distance from the player is within reach (400cm)
			const float DistFromPawn = FVector::Dist(PawnLocation, DirectItem->GetActorLocation());
			if (DistFromPawn <= TraceDistance)
			{
				return DirectItem;
			}
		}
	}

	// 2. Magnetic soft snap (50cm perpendicular distance & 15 deg cone)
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

		// Check distance from PLAYER character (must be within player's reach)
		const float DistFromPawn = FVector::Dist(PawnLocation, ItemLoc);
		if (DistFromPawn > TraceDistance || DistFromPawn <= KINDA_SMALL_NUMBER)
		{
			continue;
		}

		// Check angle from camera crosshair
		const FVector DirFromCamera = (ItemLoc - ViewLocation).GetSafeNormal();
		const float Dot = FVector::DotProduct(NormDir, DirFromCamera);
		if (Dot < CosHalfAngle)
		{
			continue;
		}

		// Check perpendicular distance from crosshair line of sight
		const float PerpendicularDist = FMath::PointDistToLine(ItemLoc, NormDir, ViewLocation);
		if (PerpendicularDist > MagneticSnapRadius)
		{
			continue;
		}

		// 3. Line-of-sight obstruction check (from player chest to item)
		if (bCheckOcclusion)
		{
			FHitResult WallHit;
			FCollisionQueryParams OcclusionParams(SCENE_QUERY_STAT(InteractionOcclusionTrace), true);
			if (GetOwner())
			{
				OcclusionParams.AddIgnoredActor(GetOwner());
			}
			OcclusionParams.AddIgnoredActor(Candidate);

			const FVector ChestLoc = PawnLocation + FVector(0.f, 0.f, 60.f);
			bool bOccluded = World->LineTraceSingleByChannel(
				WallHit,
				ChestLoc,
				ItemLoc,
				ECC_Visibility,
				OcclusionParams);

			if (bOccluded && WallHit.bBlockingHit && WallHit.GetActor() != Candidate)
			{
				continue; // Obstructed by wall
			}
		}

		// Candidate qualifies; score by perpendicular distance with forward distance weight
		float Score = PerpendicularDist + (DistFromPawn * 0.05f);
		if (Score < BestScore)
		{
			BestScore = Score;
			BestCandidate = Candidate;
		}
	}

	return BestCandidate;
}

bool UAIWorldInteractionComponent::TryInteract()
{
	if (FocusedItem)
	{
		return InteractWithItem(FocusedItem);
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
		bool bTransferred = Sim->MoveItem(
			GroundContainerID,
			PlayerContainerID,
			ItemActor->ItemUniqueId,
			ItemActor->Count);

		if (!bTransferred)
		{
			UE_LOG(LogAIWorld, Warning, TEXT("[Interaction] Failed to transfer item %s via WorldSimulation."), *ItemActor->ItemUniqueId.ToString());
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
