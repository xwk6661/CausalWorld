// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "AIWorldTypes.h"
#include "WorldSimulation.generated.h"

class UWorldState;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWorldEventEmittedSignature, const FWorldEvent&, EmittedEvent);

/**
 * UWorldSimulation
 * The SOLE AUTHORITATIVE SINGLE-WRITER for the world state.
 * Any mutation to items, facts, or attributes must go through this class.
 */
UCLASS(BlueprintType)
class AIWORLD_API UWorldSimulation : public UObject
{
	GENERATED_BODY()

public:
	UWorldSimulation();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Simulation")
	UWorldState* AuthoritativeState;

	UPROPERTY(BlueprintAssignable, Category = "Simulation|Events")
	FOnWorldEventEmittedSignature OnWorldEventEmitted;

	void Initialize(UWorldState* InState);

	/** Single-writer transactional item transfer */
	UFUNCTION(BlueprintCallable, Category = "Simulation|Actions")
	bool MoveItem(FName SourceContainerID, FName DestContainerID, FName ItemID, int32 Quantity, bool bWitnessPresent = false, FName ActorID = NAME_None);

	/** Add stack directly into a container */
	UFUNCTION(BlueprintCallable, Category = "Simulation|Actions")
	void AddItemStack(FName ContainerID, const FItemStack& NewStack);

	/** Register global fact */
	UFUNCTION(BlueprintCallable, Category = "Simulation|Actions")
	void AddGlobalFact(const FSemanticEntry& Fact);

	/** Add bounty to an entity */
	UFUNCTION(BlueprintCallable, Category = "Simulation|Actions")
	void AddBounty(FName EntityID, int32 BountyDelta);

	/** Emit immutable world event */
	UFUNCTION(BlueprintCallable, Category = "Simulation|Events")
	FWorldEvent EmitEvent(FGameplayTag EventTag, FName InstigatorID, FName TargetID, const FString& PayloadJSON = TEXT("{}"));
};
