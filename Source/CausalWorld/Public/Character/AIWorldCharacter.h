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
class UAnimMontage;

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

	/** Whitebox melee weapon cylinder component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> MeleeWeaponMesh;

	// Combat State
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Combat")
	bool bIsAttacking = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Combat")
	float AttackTimer = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Combat")
	float AttackDuration = 0.36f;

	/** Optional animation montage for attack; falls back to whitebox procedural swing if nullptr */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Combat")
	TObjectPtr<UAnimMontage> AttackMontage;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Combat")
	bool bHitAppliedThisSwing = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Combat")
	float DamageFlashTimer = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|UI")
	double LastUIClosedTimestamp = 0.0;

	UFUNCTION(BlueprintPure, Category = "AIWorld|UI")
	bool IsInputBlockedForUI() const;

	UFUNCTION(BlueprintCallable, Category = "AIWorld|UI")
	void NotifyUIClosed();

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Combat")
	void StartMeleeAttack();

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Combat")
	void ReceiveDamage(float DamageAmount, AActor* Attacker);

	UFUNCTION(BlueprintPure, Category = "AIWorld|Combat")
	bool IsAttacking() const { return bIsAttacking; }

	virtual void Tick(float DeltaTime) override;

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** Spawns a physical item in front of player with launch impulse to test 0.6s sleep */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Gameplay")
	void DropTestItem();

	/** Update jump and walk speed based on overencumbrance */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Gameplay")
	void UpdateMovementConstraints();

	/** P1-7: Fast non-destructive delta save to disk */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|SaveLoad")
	void QuickSaveGame();

	/** P1-7: Fast state recovery from disk delta save */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|SaveLoad")
	void QuickLoadGame();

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
