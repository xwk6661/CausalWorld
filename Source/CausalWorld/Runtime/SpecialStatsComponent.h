// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "AIWorldTypes.h"
#include "SpecialStatsComponent.generated.h"

class UWorldState;

/**
 * USpecialStatsComponent
 * Implements the 7 SPECIAL attributes, derived skill calculations,
 * dual-layer situational memory (AnchorLedger + RecentWindow),
 * anti-S/L deterministic random seed generator, and leverage check calculations.
 */
UCLASS(ClassGroup=(AIWorld), meta=(BlueprintSpawnableComponent))
class CAUSALWORLD_API USpecialStatsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USpecialStatsComponent();

	// ---------------------------------------------------------------------------
	// SPECIAL Attributes (1 ~ 10)
	// ---------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPECIAL")
	int32 Strength = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPECIAL")
	int32 Perception = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPECIAL")
	int32 Endurance = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPECIAL")
	int32 Charisma = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPECIAL")
	int32 Intelligence = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPECIAL")
	int32 Agility = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SPECIAL")
	int32 Luck = 5;

	// Level-up and dynamic modifiers
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skills")
	TMap<FName, int32> SkillLevelUpPoints;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skills")
	TMap<FName, int32> SkillModifiers;

	// ---------------------------------------------------------------------------
	// Survival, Progression & Inventory Mechanics
	// ---------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
	int32 CharacterLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
	int32 CurrentXP = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
	int32 UnassignedSkillPoints = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Survival")
	float CurrentHealth = 180.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Survival")
	float CurrentActionPoints = 80.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Survival")
	float CurrentCarryWeight = 0.0f;

	UFUNCTION(BlueprintPure, Category = "Survival")
	float GetMaxHealth() const { return 80.0f + (Endurance * 20.0f); }

	UFUNCTION(BlueprintPure, Category = "Survival")
	float GetMaxActionPoints() const { return 65.0f + (Agility * 3.0f); }

	UFUNCTION(BlueprintPure, Category = "Survival")
	float GetMaxCarryWeight() const { return 120.0f + (Strength * 15.0f); }

	UFUNCTION(BlueprintPure, Category = "Survival")
	float GetMeleeDamage() const { return 10.0f + (FMath::Max(0, Strength - 5) * 3.0f); }

	UFUNCTION(BlueprintPure, Category = "Survival")
	float GetCriticalChance() const { return Luck * 1.5f; }

	UFUNCTION(BlueprintPure, Category = "Survival")
	bool IsOverencumbered() const { return CurrentCarryWeight > GetMaxCarryWeight(); }

	UFUNCTION(BlueprintCallable, Category = "Survival")
	void TakeDamage(float DamageAmount)
	{
		CurrentHealth = FMath::Max(0.0f, CurrentHealth - DamageAmount);
	}

	UFUNCTION(BlueprintCallable, Category = "Survival")
	void Heal(float HealAmount)
	{
		CurrentHealth = FMath::Min(GetMaxHealth(), CurrentHealth + HealAmount);
	}

	UFUNCTION(BlueprintCallable, Category = "Survival")
	bool ConsumeActionPoints(float Amount)
	{
		if (CurrentActionPoints >= Amount)
		{
			CurrentActionPoints -= Amount;
			return true;
		}
		return false;
	}

	UFUNCTION(BlueprintCallable, Category = "Survival")
	void RegenerateActionPoints(float DeltaTime, float Rate = 15.0f)
	{
		CurrentActionPoints = FMath::Min(GetMaxActionPoints(), CurrentActionPoints + (Rate * DeltaTime));
	}

	UFUNCTION(BlueprintPure, Category = "Survival")
	bool IsDead() const { return CurrentHealth <= 0.0f; }

	UFUNCTION(BlueprintCallable, Category = "Survival")
	void RecalculateCarryWeight(const TArray<FItemStack>& Stacks);

	UFUNCTION(BlueprintCallable, Category = "Progression")
	bool AddXP(int32 Amount);

	// ---------------------------------------------------------------------------
	// Personality and Dialogue
	// ---------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FGameplayTag VoiceArchetypeTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	bool bPlayedTailInCurrentSession = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Personality")
	FGameplayTagContainer Traits;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Identity")
	FGuid NPCGuid;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Identity")
	FName RoleName;

	// ---------------------------------------------------------------------------
	// Dual-Layer Memory
	// ---------------------------------------------------------------------------
	/** AnchorLedger: Max 2 slots, high severity grievances (>= 50) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Memory")
	TArray<FMemoryEntry> AnchorLedger;

	/** RecentWindow: Max 3 slots, temporary events */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Memory")
	TArray<FMemoryEntry> RecentWindow;

	// ---------------------------------------------------------------------------
	// Semantic Payload Inventory (Held items, clues, facts)
	// ---------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Payloads")
	TArray<FSemanticEntry> SemanticEntries;

	// ---------------------------------------------------------------------------
	// Functions
	// ---------------------------------------------------------------------------

	/** Compute derived skill value (0 ~ 100) based on base formula + level-up + modifiers */
	UFUNCTION(BlueprintCallable, Category = "SPECIAL|Skills")
	int32 GetDerivedSkill(FName SkillName) const;

	int32 GetSpeech() const { return GetDerivedSkill(TEXT("Speech")); }
	int32 GetBarter() const { return GetDerivedSkill(TEXT("Barter")); }
	int32 GetSneak() const { return GetDerivedSkill(TEXT("Sneak")); }
	int32 GetLockpick() const { return GetDerivedSkill(TEXT("Lockpick")); }
	int32 GetSleight() const { return GetDerivedSkill(TEXT("Sleight")); }
	int32 GetMelee() const { return GetDerivedSkill(TEXT("Melee")); }
	int32 GetObservation() const { return GetDerivedSkill(TEXT("Observation")); }

	/** Memory management */
	UFUNCTION(BlueprintCallable, Category = "Memory")
	void AddMemory(const FMemoryEntry& NewMemory);

	UFUNCTION(BlueprintCallable, Category = "Memory")
	void ArchiveSettledMemories(FName QuestID, UWorldState* WorldState);

	/** Add semantic payload */
	UFUNCTION(BlueprintCallable, Category = "Payloads")
	void AddSemanticPayload(const FSemanticEntry& Entry);

	/** S/L Resistant Seed calculation: CityHash64(SaveSeed ^ NPC_GUID ^ QuestNodeID) */
	static uint64 ComputeCheckSeed(int64 SaveGameSeed, const FGuid& InNPCGuid, FName QuestNodeID);

	/** Evaluate three-zone negotiation check */
	bool EvaluateNegotiationCheck(
		int32 BaseDifficulty,
		int32 PersonalityMod,
		int32 LeveragePower,
		int32 BreakthroughMod,
		int64 SaveGameSeed,
		FName QuestNodeID,
		float& OutSuccessProbability,
		int32& OutDeltaNorm,
		bool& bOutTriggeredFloorProtection,
		int32 OverridePlayerSkill = -1,
		const FGuid& OverrideNPCGuid = FGuid()) const;
};
