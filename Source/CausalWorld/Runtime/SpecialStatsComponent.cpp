// Copyright AIWorld Project. All Rights Reserved.

#include "SpecialStatsComponent.h"
#include "WorldState.h"
#include "AIWorldLog.h"

USpecialStatsComponent::USpecialStatsComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	NPCGuid = FGuid::NewGuid();
}

int32 USpecialStatsComponent::GetDerivedSkill(FName SkillName) const
{
	int32 BaseValue = 10;
	if (SkillName == TEXT("Speech"))
	{
		BaseValue = 10 + (Charisma * 3) + (Intelligence * 1);
	}
	else if (SkillName == TEXT("Barter"))
	{
		BaseValue = 10 + (Charisma * 3) + (Luck * 1);
	}
	else if (SkillName == TEXT("Sneak"))
	{
		BaseValue = 10 + (Agility * 3) + (Perception * 1);
	}
	else if (SkillName == TEXT("Lockpick"))
	{
		BaseValue = 10 + (Perception * 2) + (Agility * 2);
	}
	else if (SkillName == TEXT("Sleight"))
	{
		BaseValue = 10 + (Agility * 3) + (Luck * 1);
	}
	else if (SkillName == TEXT("Melee"))
	{
		BaseValue = 10 + (Strength * 3) + (Endurance * 1);
	}
	else if (SkillName == TEXT("Observation"))
	{
		BaseValue = 10 + (Perception * 3) + (Intelligence * 1);
	}

	const int32* LevelUp = SkillLevelUpPoints.Find(SkillName);
	int32 LevelUpVal = LevelUp ? *LevelUp : 0;

	const int32* Mod = SkillModifiers.Find(SkillName);
	int32 ModVal = Mod ? *Mod : 0;

	return FMath::Clamp(BaseValue + LevelUpVal + ModVal, 0, 100);
}

void USpecialStatsComponent::AddMemory(const FMemoryEntry& NewMemory)
{
	if (NewMemory.Severity >= 50)
	{
		// AnchorLedger (Max 2)
		// If subject matches, update severity to max
		bool bFound = false;
		for (FMemoryEntry& Existing : AnchorLedger)
		{
			if (Existing.SubjectID == NewMemory.SubjectID)
			{
				if (NewMemory.Severity > Existing.Severity)
				{
					Existing = NewMemory;
				}
				bFound = true;
				break;
			}
		}

		if (!bFound)
		{
			if (AnchorLedger.Num() >= 2)
			{
				// Evict lowest severity, or oldest if equal
				int32 LowestIdx = 0;
				for (int32 i = 1; i < AnchorLedger.Num(); ++i)
				{
					if (AnchorLedger[i].Severity < AnchorLedger[LowestIdx].Severity)
					{
						LowestIdx = i;
					}
				}
				AnchorLedger.RemoveAt(LowestIdx);
			}
			AnchorLedger.Add(NewMemory);
		}
	}
	else
	{
		// RecentWindow (Max 3, FIFO)
		if (RecentWindow.Num() >= 3)
		{
			RecentWindow.RemoveAt(0);
		}
		RecentWindow.Add(NewMemory);
	}
}

void USpecialStatsComponent::ArchiveSettledMemories(FName QuestID, UWorldState* WorldState)
{
	for (int32 i = AnchorLedger.Num() - 1; i >= 0; --i)
	{
		if (AnchorLedger[i].LinkedQuestID == QuestID)
		{
			if (WorldState)
			{
				FSemanticEntry Fact;
				Fact.EntryID = FName(*FString::Printf(TEXT("Settled_%s_%s"), *QuestID.ToString(), *AnchorLedger[i].SubjectID.ToString()));
				Fact.PayloadType = EPayloadType::WorldFact;
				Fact.DisplayName = FText::FromString(FString::Printf(TEXT("恩怨已了结：%s"), *AnchorLedger[i].EventTag.ToString()));
				Fact.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag(TEXT("Cat.Fact.WorldAction"));
				Fact.AtomicTuple.SubjectEntityID = AnchorLedger[i].SubjectID;
				Fact.AtomicTuple.ActionOrEffectTag = AnchorLedger[i].EventTag;
				Fact.AtomicTuple.StateOrAuthTag = FGameplayTag::RequestGameplayTag(TEXT("Mod.Verified_Fact"));
				WorldState->GlobalFacts.Add(Fact.EntryID, Fact);
			}
			AnchorLedger.RemoveAt(i);
		}
	}
}

void USpecialStatsComponent::AddSemanticPayload(const FSemanticEntry& Entry)
{
	for (FSemanticEntry& Existing : SemanticEntries)
	{
		if (Existing.EntryID == Entry.EntryID)
		{
			Existing.StackCount += Entry.StackCount;
			return;
		}
	}
	SemanticEntries.Add(Entry);
}

uint64 USpecialStatsComponent::ComputeCheckSeed(int64 SaveGameSeed, const FGuid& InNPCGuid, FName QuestNodeID)
{
	uint64 GuidHash = CityHash64(reinterpret_cast<const char*>(&InNPCGuid), sizeof(FGuid));
	FString NodeStr = QuestNodeID.ToString();
	FTCHARToUTF8 Converter(*NodeStr);
	uint64 NodeHash = CityHash64(Converter.Get(), Converter.Length());

	return static_cast<uint64>(SaveGameSeed) ^ GuidHash ^ NodeHash;
}

bool USpecialStatsComponent::EvaluateNegotiationCheck(
	int32 BaseDifficulty,
	int32 PersonalityMod,
	int32 LeveragePower,
	int32 BreakthroughMod,
	int64 SaveGameSeed,
	FName QuestNodeID,
	float& OutSuccessProbability,
	int32& OutDeltaNorm,
	bool& bOutTriggeredFloorProtection,
	int32 OverridePlayerSkill,
	const FGuid& OverrideNPCGuid) const
{
	bOutTriggeredFloorProtection = false;

	// Deduce Anchor deterrence
	int32 AnchorDeterrenceMod = 0;
	for (const FMemoryEntry& Mem : AnchorLedger)
	{
		if (Mem.Severity >= 80)
		{
			AnchorDeterrenceMod += 15;
		}
	}

	int32 FinalThreshold = BaseDifficulty + PersonalityMod - AnchorDeterrenceMod - LeveragePower;
	int32 PlayerSkill = (OverridePlayerSkill >= 0) ? OverridePlayerSkill : GetSpeech();
	int32 RawDelta = PlayerSkill - FinalThreshold;
	OutDeltaNorm = RawDelta + BreakthroughMod;

	// Check Leverage Floor Protection Guard: if difference is catastrophic (RawDelta < -20), degrade to PARTIAL
	if (RawDelta < -20 && LeveragePower > 0)
	{
		bOutTriggeredFloorProtection = true;
		OutSuccessProbability = 0.0f;
		return false;
	}

	if (OutDeltaNorm >= 0)
	{
		// Absolute Green Success (100%)
		OutSuccessProbability = 1.0f;
		return true;
	}
	else if (RawDelta >= -10)
	{
		// Stalemate critical band [-10, -1]
		float BaseP = 0.50f + (RawDelta * 0.04f) + (Luck * 0.05f);
		OutSuccessProbability = FMath::Clamp(BaseP, 0.10f, 0.90f);

		// Roll using anti-S/L seed
		const FGuid& EffectiveGuid = OverrideNPCGuid.IsValid() ? OverrideNPCGuid : NPCGuid;
		uint64 Seed = ComputeCheckSeed(SaveGameSeed, EffectiveGuid, QuestNodeID);
		FRandomStream Rng(static_cast<int32>(Seed & 0x7FFFFFFF));
		float Roll = Rng.FRand();

		return Roll <= OutSuccessProbability;
	}
	else
	{
		// Absolute failure zone
		OutSuccessProbability = 0.0f;
		return false;
	}
}

void USpecialStatsComponent::RecalculateCarryWeight(const TArray<FItemStack>& Stacks)
{
	float Total = 0.0f;
	for (const FItemStack& Stack : Stacks)
	{
		Total += (Stack.UnitWeight * static_cast<float>(Stack.Count));
	}
	CurrentCarryWeight = Total;
}

bool USpecialStatsComponent::AddXP(int32 Amount)
{
	if (Amount <= 0)
	{
		return false;
	}

	CurrentXP += Amount;
	const int32 RequiredXP = CharacterLevel * 100;
	if (CurrentXP >= RequiredXP)
	{
		CurrentXP -= RequiredXP;
		CharacterLevel++;
		UnassignedSkillPoints += 5;
		return true;
	}
	return false;
}
