// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AIWorldCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UAIWorldInteractionComponent;
class USpecialStatsComponent;
class UStaticMeshComponent;

/**
 * AAIWorldCharacter
 * Third-person player character with over-the-shoulder camera, interaction component,
 * and SPECIAL stats attributes for dialogue and negotiation.
 * Complies with UE5_客户端架构与自动化测试规约 §2.2.
 */
UCLASS()
class CAUSALWORLD_API AAIWorldCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AAIWorldCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Interaction")
	TObjectPtr<UAIWorldInteractionComponent> InteractionComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|SPECIAL")
	TObjectPtr<USpecialStatsComponent> SpecialStats;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> AvatarMesh;

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** Spawns a physical item in front of player with launch impulse to test 0.6s sleep */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Gameplay")
	void DropTestItem();

	/** Update jump and walk speed based on overencumbrance */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Gameplay")
	void UpdateMovementConstraints();

protected:
	virtual void BeginPlay() override;

	void MoveForward(float Value);
	void MoveRight(float Value);
	void Turn(float Value);
	void LookUp(float Value);

	void OnInteract();
	void OnDropItem();
	void OnToggleInventory();

	void OnKeyOne();
	void OnKeyTwo();
	void OnKeyThree();
	void OnKeyFour();
	void OnKeyEscape();
	void OnLeftClick();
};
