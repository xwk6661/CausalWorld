// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AIWorldInteractionComponent.generated.h"

class AAIWorldItemActor;
class UWorldSimulation;

/**
 * UAIWorldInteractionComponent
 * Implements 400cm viewpoint ray trace + 50cm magnetic soft snap + line-of-sight obstruction check.
 * Complies with UE5_客户端架构与自动化测试规约 §2.2.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class AIWORLD_API UAIWorldInteractionComponent : public UActorComponent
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

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/**
	 * Scans for interactable item using 400cm forward trace + 50cm magnetic cone.
	 * Can be called standalone for headless benchmark verification.
	 */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Interaction")
	AAIWorldItemActor* FindBestInteractable(
		const FVector& ViewLocation,
		const FVector& ViewDirection,
		const FVector& PawnLocation,
		bool bCheckOcclusion = true);

	/** Attempt to pick up the currently focused item */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Interaction")
	bool TryInteract();

	/** Interacts with a specific item directly */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Interaction")
	bool InteractWithItem(AAIWorldItemActor* ItemActor);

protected:
	virtual void BeginPlay() override;

private:
	void UpdateFocusedItem();
	UWorldSimulation* ResolveWorldSimulation() const;
};
