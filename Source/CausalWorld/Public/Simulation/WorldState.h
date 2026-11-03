// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "AIWorldTypes.h"
#include "WorldState.generated.h"

/**
 * UWorldState
 * Single source of truth for the world simulation.
 * Pure C++ runtime logic, decoupled from Actor/UMG presentation.
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UWorldState : public UObject
{
	GENERATED_BODY()

public:
	UWorldState();

	/** Global savegame / world random seed for deterministic checks */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldState")
	int64 SaveGameSeed = 0x123456789ABCDEF0LL;

	/** Containers in the world: ContainerID -> ItemStacks */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	TMap<FName, FItemStackContainer> Containers;

	/** Global facts recorded in the world (e.g. "Fact_Camp_Cleared") */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	TMap<FName, FSemanticEntry> GlobalFacts;

	/** Active entity locations: EntityID -> LocationID */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	TMap<FName, FName> EntityLocations;

	/** Entity health tracking: EntityID -> CurrentHealth */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	TMap<FName, float> EntityHealth;

	/** Confirmed dead entities in world simulation */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	TSet<FName> DeadEntities;

	bool IsEntityDead(FName EntityID) const { return DeadEntities.Contains(EntityID); }
	float GetEntityHealth(FName EntityID, float DefaultMaxHealth = 100.0f) const;
	void SetEntityHealth(FName EntityID, float NewHealth);
	void MarkEntityDead(FName EntityID);

	/** Crime bounty ledger: EntityID -> BountyAmount */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	TMap<FName, int32> BountyLedger;

	/** Actor delta records (Player/NPC positions, rotations, deltas) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	TArray<FActorDeltaRecord> ActorDeltas;

	/** Immutable history of all emitted world events */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	TArray<FWorldEvent> EventLog;

	/** Monotonically increasing sequence ID */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	int64 NextEventSeqID = 1;

	// Helper query methods
	bool HasItem(FName ContainerID, FName ItemID, int32 RequiredCount = 1) const;
	int32 GetItemCount(FName ContainerID, FName ItemID) const;
	bool HasGlobalFact(FName FactID) const;
	void ResetState();
};
