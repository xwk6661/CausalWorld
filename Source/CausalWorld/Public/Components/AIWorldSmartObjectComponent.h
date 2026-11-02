// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "AIWorldTypes.h"
#include "AIWorldSmartObjectComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAlertStateChanged, EAlertState, NewState, float, CurrentScore);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnSmartObjectInteracted, FName, InstigatorID, const FGameplayTag&, ActionTag);

/**
 * UAIWorldSmartObjectComponent
 * Implements Module 3: Native tag interaction matching and 4-tier alert state tracking.
 * Operates with 0 AI cost, strictly within Runtime layer.
 */
UCLASS(ClassGroup = (AIWorld), meta = (BlueprintSpawnableComponent))
class CAUSALWORLD_API UAIWorldSmartObjectComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAIWorldSmartObjectComponent();

	/** Unique identifier for this smart object / NPC interactable */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SmartObject")
	FName SmartObjectID = NAME_None;

	/** Supported native interaction action tags (e.g. SmartObject.Talk, Tool.Pry, Consumable.Alcohol) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SmartObject")
	FGameplayTagContainer SupportedActionTags;

	/** Whether the smart object is currently usable */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SmartObject")
	bool bIsSmartObjectEnabled = true;

	/** Whether this object is already unlocked / resolved */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SmartObject")
	bool bIsResolved = false;

	// ---------------------------------------------------------------------------
	// Four-Stage Alert System (Module 3 §3.4)
	// Hidden(0) -> Caution(1-99) -> Detected(100) -> Danger(Combat)
	// ---------------------------------------------------------------------------
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Alert")
	float AlertScore = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Alert")
	EAlertState AlertState = EAlertState::Hidden;

	UPROPERTY(BlueprintAssignable, Category = "Alert")
	FOnAlertStateChanged OnAlertStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "SmartObject")
	FOnSmartObjectInteracted OnSmartObjectInteracted;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/**
	 * Attempt to execute native tag interaction (0 AI overhead).
	 * Checks if ActionTag matches any SupportedActionTags.
	 */
	UFUNCTION(BlueprintCallable, Category = "SmartObject")
	bool TryExecuteNativeTagInteraction(FName InstigatorID, const FGameplayTag& ActionTag);

	/** Add sensory / suspicion impulse to alert score */
	UFUNCTION(BlueprintCallable, Category = "Alert")
	void AddAlertImpulse(float Impulse);

	/** Decay alert over time when player is concealed */
	UFUNCTION(BlueprintCallable, Category = "Alert")
	void DecayAlert(float DeltaTime, float DecayRate = 15.0f);

	/** Force enter combat danger */
	UFUNCTION(BlueprintCallable, Category = "Alert")
	void TriggerDanger();

	/** Reset alert back to hidden */
	UFUNCTION(BlueprintCallable, Category = "Alert")
	void ResetAlert();

protected:
	void UpdateAlertStateFromScore();
};
