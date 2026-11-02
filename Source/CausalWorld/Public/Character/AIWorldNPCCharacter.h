// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AIWorldTypes.h"
#include "AIWorldNPCCharacter.generated.h"

class USpecialStatsComponent;
class UAIWorldSmartObjectComponent;
class UStaticMeshComponent;
class UDialogueScriptAsset;
class UDialogueSession;
class UAnimMontage;

/**
 * AAIWorldNPCCharacter
 * Interactive NPC actor for dialogue and three-channel negotiation slices.
 * Equipped with USpecialStatsComponent, USmartObjectComponent, and UDialogueSession.
 */
UCLASS()
class CAUSALWORLD_API AAIWorldNPCCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AAIWorldNPCCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> AvatarMesh;

	/** Whitebox melee weapon cylinder component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> MeleeWeaponMesh;

	// Combat State
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Combat")
	bool bIsCombatActive = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Combat")
	TObjectPtr<UAnimMontage> AttackMontage;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Combat")
	bool bIsDead = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Combat")
	TWeakObjectPtr<AActor> CombatTarget;

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Combat")
	void ReceiveDamage(float DamageAmount, AActor* Attacker);

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Combat")
	void Die();

	UFUNCTION(BlueprintPure, Category = "AIWorld|Combat")
	bool IsDead() const { return bIsDead; }

	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|SPECIAL")
	TObjectPtr<USpecialStatsComponent> SpecialStats;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|SmartObject")
	TObjectPtr<UAIWorldSmartObjectComponent> SmartObject;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Dialogue")
	TObjectPtr<UDialogueScriptAsset> DialogueScript;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Dialogue")
	TObjectPtr<UDialogueSession> DialogueSession;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Dialogue")
	FString DialogueScriptRelativePath = TEXT("Dialogue/NorthGateGuard.dialogue");

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Dialogue")
	FName CurrentDialogueNode = FName(TEXT("Greeting"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|NPC")
	FName NPCID = FName(TEXT("Guard_Greg"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|NPC")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|NPC")
	int32 BaseNegotiationDifficulty = 60;

	virtual void BeginPlay() override;

	/** Set NPC's active dialogue node (state memory) */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Dialogue")
	void SetCurrentDialogueNode(FName NewNode) { CurrentDialogueNode = NewNode; }

	/** Initialize script asset and dialogue session */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Dialogue")
	void InitializeDialogue();

	/** Get 3D diamond box / nameplate overhead location */
	FVector GetOverheadPromptLocation() const;
};
