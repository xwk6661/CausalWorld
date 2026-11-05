// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "AIWorldTypes.h"
#include "Character/AIWorldNPCCharacter.h"
#include "AIWorldSaveManager.generated.h"

class UWorld;
class AAIWorldCharacter;
class AAIWorldNPCCharacter;
class AAIWorldItemActor;

/**
 * Save slot categories inspired by The Elder Scrolls (Skyrim/Oblivion)
 */
UENUM(BlueprintType)
enum class ESaveSlotType : uint8
{
	Manual UMETA(DisplayName = "手动存档 (Manual)"),
	Quick  UMETA(DisplayName = "快速存档 (Quick)"),
	Auto   UMETA(DisplayName = "自动存档 (Auto)")
};

/**
 * Lightweight Header Metadata for instant indexing and save browser display (Spec: Elder Scrolls Header Block)
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FAISaveSlotMetadata
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SaveMetadata")
	FString SlotName;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SaveMetadata")
	ESaveSlotType SaveType = ESaveSlotType::Manual;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SaveMetadata")
	FString DisplayName;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SaveMetadata")
	int64 RealTimestamp = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SaveMetadata")
	FString DateFormatted;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SaveMetadata")
	float PlayTimeSeconds = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SaveMetadata")
	FString PlayTimeFormatted;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SaveMetadata")
	FString CharacterName = TEXT("探索者");

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SaveMetadata")
	int32 CharacterLevel = 1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SaveMetadata")
	float Health = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SaveMetadata")
	float MaxHealth = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SaveMetadata")
	FString LocationName = TEXT("北门哨卡");

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SaveMetadata")
	FString ActiveQuestSummary = TEXT("调查北门关卡");

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SaveMetadata")
	int32 SaveVersion = 2;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SaveMetadata")
	int64 FileSizeBytes = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SaveMetadata")
	bool bIsCorrupted = false;
};

/**
 * Player State Persistence Record
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FAIPlayerSaveRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	uint8 MovementMode = 1; // MOVE_Walking

	// SPECIAL Attributes
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	int32 Strength = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	int32 Perception = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	int32 Endurance = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	int32 Charisma = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	int32 Intelligence = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	int32 Agility = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	int32 Luck = 5;

	// Progression & Survival
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	int32 CharacterLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	int32 CurrentXP = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	int32 UnassignedSkillPoints = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	float CurrentHealth = 180.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	float CurrentActionPoints = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	float CurrentCarryWeight = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	TMap<FName, int32> SkillLevelUpPoints;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerSave")
	TMap<FName, int32> SkillModifiers;
};

/**
 * NPC State Persistence Record
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FAINPCSaveRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCSave")
	FName NPCID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCSave")
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCSave")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCSave")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCSave")
	float CurrentHealth = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCSave")
	bool bIsDead = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCSave")
	ENPCBehaviorPackage BehaviorPackage = ENPCBehaviorPackage::Sentry_Idle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCSave")
	FName CurrentDialogueNode = FName(TEXT("Greeting"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCSave")
	FLinearColor AvatarBaseColor = FLinearColor(0.12f, 0.28f, 0.65f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPCSave")
	bool bHasYielded = false;
};

/**
 * World Ground Item Persistence Record
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FAIWorldItemSaveRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemSave")
	FName ItemUniqueID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemSave")
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemSave")
	int32 Count = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemSave")
	bool bIsStolen = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemSave")
	FName OriginalOwnerID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemSave")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemSave")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemSave")
	bool bIsAsleep = true;
};

/**
 * UAIWorldSaveManager
 * Comprehensive Industrialized Save/Load Subsystem.
 * Complies with Elder Scrolls / Bethesda standards:
 *  - Header metadata parsing without full world load
 *  - Atomic write protection (.tmp -> .bak -> target)
 *  - Fallback recovery from corrupted saves
 *  - Multi-slot manual saves + rolling FIFO autosaves
 *  - Complete persistence for Player SPECIAL, WorldState GlobalFacts, NPC states, and dynamic items
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UAIWorldSaveManager : public UObject
{
	GENERATED_BODY()

public:
	UAIWorldSaveManager();

	/** Singleton/contextual accessor */
	static UAIWorldSaveManager* Get(const UObject* WorldContextObject);

	void Initialize(UWorld* InWorld);
	void TickPlayTime(float DeltaSeconds);

	/** Core File & Directory Paths */
	UFUNCTION(BlueprintPure, Category = "SaveSystem")
	FString GetSaveDirectory() const;

	UFUNCTION(BlueprintPure, Category = "SaveSystem")
	FString GetSaveFilePath(const FString& SlotName) const;

	/** Enumerate all available save slots by fast header inspection */
	UFUNCTION(BlueprintCallable, Category = "SaveSystem")
	void EnumerateSaveSlots(TArray<FAISaveSlotMetadata>& OutSlots, bool bSortByTimestamp = true);

	/** Fast read of save header metadata block */
	bool ReadSaveHeader(const FString& FilePath, FAISaveSlotMetadata& OutMeta);

	/** Save game state to specified slot */
	UFUNCTION(BlueprintCallable, Category = "SaveSystem")
	bool SaveGame(const FString& SlotName, ESaveSlotType SaveType = ESaveSlotType::Manual, const FString& CustomDisplayName = TEXT(""));

	/** Load game state from specified slot */
	UFUNCTION(BlueprintCallable, Category = "SaveSystem")
	bool LoadGame(const FString& SlotName);

	/** Delete save slot and its backups */
	UFUNCTION(BlueprintCallable, Category = "SaveSystem")
	bool DeleteSaveSlot(const FString& SlotName);

	/** Quick save to "QuickSave" */
	UFUNCTION(BlueprintCallable, Category = "SaveSystem")
	bool QuickSave();

	/** Quick load newest available save */
	UFUNCTION(BlueprintCallable, Category = "SaveSystem")
	bool QuickLoad();

	/** Trigger rolling 3-slot auto-save (FIFO: AutoSave_01 -> AutoSave_02 -> AutoSave_03) */
	UFUNCTION(BlueprintCallable, Category = "SaveSystem")
	bool TriggerAutoSave(const FString& ContextReason = TEXT(""));

	/** Generate next default manual slot name (e.g. Save_001, Save_002) */
	UFUNCTION(BlueprintCallable, Category = "SaveSystem")
	FString GenerateNewManualSlotName();

	/** Resolve descriptive location name for world position */
	UFUNCTION(BlueprintPure, Category = "SaveSystem")
	FString ResolveLocationName(const FVector& Location) const;

	UFUNCTION(BlueprintPure, Category = "SaveSystem")
	float GetAccumulatedPlayTime() const { return AccumulatedPlayTime; }

	UFUNCTION(BlueprintCallable, Category = "SaveSystem")
	void SetAccumulatedPlayTime(float InTime) { AccumulatedPlayTime = InTime; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SaveSystem")
	TArray<FAISaveSlotMetadata> CachedMetadataList;

private:
	UPROPERTY()
	TWeakObjectPtr<UWorld> CachedWorld;

	float AccumulatedPlayTime = 0.0f;
	int32 AutoSaveIndex = 1;
	int32 NextManualSlotIndex = 1;

	static FString FormatPlayTime(float TotalSeconds);
	static FString FormatTimestamp(int64 UnixTimestamp);
	static uint32 ComputePayloadChecksum(const FString& PayloadJson);
};
