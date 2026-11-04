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
UENUM(BlueprintType)
enum class ENPCBehaviorPackage : uint8
{
	Sentry_Idle       UMETA(DisplayName = "哨卡站岗 (Sentry)"),
	Combat_Melee      UMETA(DisplayName = "近战迎击 (Combat)"),
	Yield_OpenGate    UMETA(DisplayName = "妥协放行 (Yield)"),
	Dead_Ragdoll      UMETA(DisplayName = "阵亡 (Dead)")
};

UCLASS()
class CAUSALWORLD_API AAIWorldNPCCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AAIWorldNPCCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Behavior")
	ENPCBehaviorPackage CurrentBehaviorPackage = ENPCBehaviorPackage::Sentry_Idle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Behavior")
	FVector InitialSpawnLocation = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Behavior")
	float MeleeAttackCooldown = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Behavior")
	bool bHasYielded = false;

	/** P1-4: Dispatch reactive behavioral action package (UBTPackageDispatcher) */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Behavior")
	void DispatchBehaviorPackage(ENPCBehaviorPackage NewPackage);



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

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Combat")
	bool bIsNPCAttacking = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Combat")
	float NPCAttackTimer = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Combat")
	bool bDamageDeliveredThisSwing = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Combat")
	float DamageFlashTimer = 0.0f;

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Combat")
	void ReceiveDamage(float DamageAmount, AActor* Attacker);

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Combat")
	void Die();

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Combat")
	void Revive();

	UFUNCTION(BlueprintPure, Category = "AIWorld|Combat")
	bool IsDead() const { return bIsDead; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AIWorld|Appearance")
	FLinearColor AvatarBaseColor = FLinearColor(0.12f, 0.28f, 0.65f);

	UFUNCTION(BlueprintCallable, Category = "AIWorld|Appearance")
	void SetAvatarColor(FLinearColor NewColor);

	/** Check if this NPC can perceive a world location via sight or hearing */
	UFUNCTION(BlueprintPure, Category = "AIWorld|Perception")
	bool CanSeeLocation(const FVector& TargetLocation, float MaxSightDistance = 2500.0f, float FieldOfViewDegrees = 135.0f, const AActor* ExtraIgnoreActor = nullptr) const;

	/** Check if this NPC can see another actor (eye to chest raycast) */
	UFUNCTION(BlueprintPure, Category = "AIWorld|Perception")
	bool CanSeeActor(const AActor* TargetActor, float MaxSightDistance = 2500.0f, float FieldOfViewDegrees = 135.0f) const;

	/** Broadcast attack alert to nearby allied guards within line of sight or hearing */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Combat")
	void NotifyNearbyAlliesOfAttack(AActor* Attacker);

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
