// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AIWorldItemActor.generated.h"

class UStaticMeshComponent;

/**
 * AAIWorldItemActor
 * World representation of physical items with Chaos physics and 0.6s adaptive landing sleep.
 * Complies with UE5_客户端架构与自动化测试规约 §2.1.
 */
UCLASS()
class CAUSALWORLD_API AAIWorldItemActor : public AActor
{
	GENERATED_BODY()

public:
	AAIWorldItemActor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Item")
	FName ItemUniqueId = FName(TEXT("Item_Woodcutter_Axe"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Item")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Item")
	int32 Count = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Item")
	bool bIsStolen = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Item")
	FName OriginalOwnerID = FName(TEXT("Town"));

	/** Sleep and Physics states */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Physics")
	bool bIsAsleep = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Physics")
	bool bSimulatingPhysics = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Physics")
	float SleepDelaySeconds = 0.6f;

	/** Drop item at world location with optional launch impulse */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Item")
	void DropFrom(const FVector& SpawnLocation, const FVector& InitialVelocity = FVector::ZeroVector);

	/** Force item into sleep and disable pawn collision */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Item")
	void PutPhysicalItemToSleep();

	/** Wake item into physics simulation */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Item")
	void WakePhysicalItem();

	/** Get 3D diamond box overhead location */
	FVector GetOverheadPromptLocation() const { return GetActorLocation() + FVector(0.f, 0.f, 25.0f); }

	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION()
	void OnComponentHit(
		UPrimitiveComponent* HitComp,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		FVector NormalImpulse,
		const FHitResult& Hit);

protected:
	virtual void BeginPlay() override;

private:
	void ApplyStyle();

	FTimerHandle SleepTimerHandle;
	float RestAccumulatedTime = 0.0f;
	bool bHasAppliedStyle = false;
};
