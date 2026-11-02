// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AIWorldInteractionComponent.generated.h"

class AAIWorldItemActor;
class AAIWorldNPCCharacter;
class UWorldSimulation;

/**
 * UAIWorldInteractionComponent
 * Implements 400cm viewpoint ray trace + 50cm magnetic soft snap + line-of-sight obstruction check.
 * Supports dual interaction targets: physical items (pickup) and NPCs (dialogue/negotiation).
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class CAUSALWORLD_API UAIWorldInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAIWorldInteractionComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Interaction")
	float TraceDistance = 400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Interaction")
	float MagneticSnapRadius = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Interaction")
	float MagneticSnapMaxAngle = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Interaction")
	FName PlayerContainerID = FName(TEXT("Player_Inventory"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Interaction")
	FName GroundContainerID = FName(TEXT("Ground"));

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Interaction")
	TObjectPtr<AAIWorldItemActor> FocusedItem;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Interaction")
	TObjectPtr<AAIWorldNPCCharacter> FocusedNPC;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Scans for interactable item using 400cm forward trace + 50cm magnetic cone */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Interaction")
	AAIWorldItemActor* FindBestInteractable(
		const FVector& ViewLocation,
		const FVector& ViewDirection,
		const FVector& PawnLocation,
		bool bCheckOcclusion = true);

	/** Scans for interactable NPC */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Interaction")
	AAIWorldNPCCharacter* FindBestNPC(
		const FVector& ViewLocation,
		const FVector& ViewDirection,
		const FVector& PawnLocation,
		bool bCheckOcclusion = true);

	/** Attempt interaction with currently focused item or NPC */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Interaction")
	bool TryInteract();

	/** Interacts with a specific item directly */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Interaction")
	bool InteractWithItem(AAIWorldItemActor* ItemActor);

	/** Interacts with an NPC directly (opens dialogue) */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Interaction")
	bool InteractWithNPC(AAIWorldNPCCharacter* NPCActor);

	UWorldSimulation* ResolveWorldSimulation() const;

private:
	void UpdateFocusedTargets();
};
