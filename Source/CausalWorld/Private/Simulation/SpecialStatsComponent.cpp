// Copyright CausalWorld Project. All Rights Reserved.

#include "SpecialStatsComponent.h"
#include "WorldState.h"
#include "Core/CWLog.h"

USpecialStatsComponent::USpecialStatsComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	NPCGuid = FGuid::NewGuid();
}

int32 USpecialStatsComponent::GetDerivedSkill(FName SkillName) const
{
	// 1. 基础三层派生公式第一层：SPECIAL 裸值派生 (基线范围 14 ~ 50)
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

	// 2. 第二层：升级分配技能点数
	const int32* LevelUp = SkillLevelUpPoints.Find(SkillName);
	int32 LevelUpVal = LevelUp ? *LevelUp : 0;

	// 3. 第三层：装备/Buff 动态临时修正
	const int32* Mod = SkillModifiers.Find(SkillName);
	int32 ModVal = Mod ? *Mod : 0;

	// 限制在 0 ~ 100 整数区间
	return FMath::Clamp(BaseValue + LevelUpVal + ModVal, 0, 100);
}

void USpecialStatsComponent::AddMemory(const FMemoryEntry& NewMemory)
{
	if (NewMemory.Severity >= 50)
	{
		// 严重度 >= 50: 记入底账 AnchorLedger (容量上限 2 条)
		bool bFound = false;
		for (FMemoryEntry& Existing : AnchorLedger)
		{
			// 若同主体已有恩怨，取严重度更高者覆盖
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
			// 槽位已满时，淘汰严重度最低的一条
			if (AnchorLedger.Num() >= 2)
			{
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
		// 严重度 < 50: 记入近期滑动窗 RecentWindow (容量上限 3 条，标准 FIFO 淘汰)
		if (RecentWindow.Num() >= 3)
		{
			RecentWindow.RemoveAt(0);
		}
		RecentWindow.Add(NewMemory);
	}
}

void USpecialStatsComponent::ArchiveSettledMemories(FName QuestID, UWorldState* WorldState)
{
	// 任务结案时，将属于该任务的恩怨转化为全局因果事实，并从底账中移除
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
	// 采用 CityHash64 混合存盘种子、NPC GUID 与节点 ID，产生不可作弊的防 S/L 随机种子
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

	// 1. 统计底账中的严重恩怨威慑减益 (Severity >= 80 导致难度增加 +15)
	int32 AnchorDeterrenceMod = 0;
	for (const FMemoryEntry& Mem : AnchorLedger)
	{
		if (Mem.Severity >= 80)
		{
			AnchorDeterrenceMod += 15;
		}
	}

	// 2. 最终交涉门槛 = 基础难度 + 性格修正 - 恩怨威慑 - 呈递物证加成
	int32 FinalThreshold = BaseDifficulty + PersonalityMod - AnchorDeterrenceMod - LeveragePower;
	int32 PlayerSkill = (OverridePlayerSkill >= 0) ? OverridePlayerSkill : GetSpeech();
	int32 RawDelta = PlayerSkill - FinalThreshold;
	OutDeltaNorm = RawDelta + BreakthroughMod;

	// 3. 把柄保底机制 (Floor Protection): 差值悬殊 (RawDelta < -20) 但玩家出示了有效把柄，避免彻底翻脸
	if (RawDelta < -20 && LeveragePower > 0)
	{
		bOutTriggeredFloorProtection = true;
		OutSuccessProbability = 0.0f;
		return false;
	}

	// 4. 三区段临界区间判定
	if (OutDeltaNorm >= 0)
	{
		// 绝对绿区 (稳过 100%)
		OutSuccessProbability = 1.0f;
		return true;
	}
	else if (RawDelta >= -10)
	{
		// 临界博弈带 [-10, -1]: 基础 50% + 差值修正 + 幸运加成，并经防 S/L 随机种子判定
		float BaseP = 0.50f + (RawDelta * 0.04f) + (Luck * 0.05f);
		OutSuccessProbability = FMath::Clamp(BaseP, 0.10f, 0.90f);

		const FGuid& EffectiveGuid = OverrideNPCGuid.IsValid() ? OverrideNPCGuid : NPCGuid;
		uint64 Seed = ComputeCheckSeed(SaveGameSeed, EffectiveGuid, QuestNodeID);
		FRandomStream Rng(static_cast<int32>(Seed & 0x7FFFFFFF));
		float Roll = Rng.FRand();

		return Roll <= OutSuccessProbability;
	}
	else
	{
		// 绝对红区 (稳败 0%)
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

float USpecialStatsComponent::CalculateDerivedMovementSpeed(
	float InBaseSpeed, 
	bool bStealth, 
	float AdditionalMultiplier) const
{
	float EffectiveBase = InBaseSpeed;
	if (EffectiveBase <= 0.0f)
	{
		EffectiveBase = bStealth ? SneakWalkSpeed : BaseWalkSpeed;
	}

	// 1. 多属性基数加权 (Attribute Factor)
	// 敏捷 (Agility): 主移速影响属性，每点敏捷相对于基线 5 提供 ±3% 修正
	// 耐力 (Endurance): 辅助移速影响属性，每点耐力相对于基线 5 提供 ±1% 修正
	const float AgilityDelta = static_cast<float>(Agility - 5);
	const float EnduranceDelta = static_cast<float>(Endurance - 5);
	const float AttributeFactor = FMath::Max(0.5f, 1.0f + (AgilityDelta * AgilitySpeedModifierPerPoint) + (EnduranceDelta * EnduranceSpeedModifierPerPoint));

	// 2. 负重比例分段惩罚 (Encumbrance Factor)
	// 力量 (Strength): 间接提升最大负重上限 (GetMaxCarryWeight = 120 + Strength * 15)，从而稀释负重比
	const float MaxWeight = FMath::Max(1.0f, GetMaxCarryWeight());
	const float EncumbranceRatio = CurrentCarryWeight / MaxWeight;
	float EncumbranceFactor = 1.0f;

	if (EncumbranceRatio <= 0.50f)
	{
		// 轻载 (0% ~ 50%): 行动自如，无衰减
		EncumbranceFactor = 1.0f;
	}
	else if (EncumbranceRatio <= 0.75f)
	{
		// 中载 (50% ~ 75%): 轻度阻力，线性递减至 0.95
		EncumbranceFactor = 1.0f - ((EncumbranceRatio - 0.50f) * 0.20f);
	}
	else if (EncumbranceRatio <= 1.00f)
	{
		// 重载 (75% ~ 100%): 负重显著，线性衰减至 0.80
		EncumbranceFactor = 0.95f - ((EncumbranceRatio - 0.75f) * 0.60f);
	}
	else
	{
		// 超重 (> 100%): 严重惩罚，强制限制为 35% 移速
		EncumbranceFactor = 0.35f;
	}

	// 3. 潜行状态衰减 (Stealth Factor)
	// 当传入 InBaseSpeed > 0 时直接视为该模式指定基速，不额外乘以衰减乘数；若使用全局 BaseWalkSpeed 则折算 StealthSpeedMultiplier
	const float StealthFactor = (bStealth && InBaseSpeed <= 0.0f) ? StealthSpeedMultiplier : 1.0f;

	// 4. 综合计算派生移动速度
	float FinalSpeed = EffectiveBase * AttributeFactor * EncumbranceFactor * StealthFactor * CustomSpeedMultiplier * AdditionalMultiplier;

	// 若处于潜行模式，确保硬性上限不超过 220.0f (契约规约保底)
	if (bStealth)
	{
		FinalSpeed = FMath::Min(FinalSpeed, 220.0f);
	}

	// 保护下限与上限：最低保底 40 cm/s，最高封顶 1500 cm/s
	return FMath::Clamp(FinalSpeed, 40.0f, 1500.0f);
}

bool USpecialStatsComponent::AddXP(int32 Amount)
{
	if (Amount <= 0)
	{
		return false;
	}

	CurrentXP += Amount;
	bool bLeveledUp = false;

	// 连续升级支持：满足门槛则连续升级并每级获得 5 点自由分配技能点
	while (true)
	{
		const int32 RequiredXP = CharacterLevel * 100;
		if (RequiredXP > 0 && CurrentXP >= RequiredXP)
		{
			CurrentXP -= RequiredXP;
			CharacterLevel++;
			UnassignedSkillPoints += 5;
			bLeveledUp = true;
		}
		else
		{
			break;
		}
	}

	return bLeveledUp;
}

float USpecialStatsComponent::EvaluatePickpocketSuccessChance(
	int32 PlayerSleight,
	int32 PlayerAgility,
	int32 TargetPerception,
	int32 TargetObservation,
	float ItemWeight,
	int32 ItemValue,
	bool bTargetAsleep)
{
	// 基础成功概率：45%
	float Chance = 45.0f;

	// 玩家增益项：敏捷 (每点+3%) + 顺手牵羊/妙手技能 (每点+0.5%)
	Chance += (static_cast<float>(PlayerAgility) * 3.0f);
	Chance += (static_cast<float>(PlayerSleight) * 0.5f);

	// 目标阻抗项：目标感知 (每点-4%) + 目标观察技能 (每点-0.25%)
	Chance -= (static_cast<float>(TargetPerception) * 4.0f);
	Chance -= (static_cast<float>(TargetObservation) * 0.25f);

	// 道具物理阻抗项：单重阻抗 (每公斤-6%) + 贵重度警惕性阻抗 (每金币-0.05%)
	Chance -= (ItemWeight * 6.0f);
	Chance -= (static_cast<float>(ItemValue) * 0.05f);

	// 异常状态加成：沉睡或昏厥状态加成 +30%
	if (bTargetAsleep)
	{
		Chance += 30.0f;
	}

	// 经典 CRPG / D&D 规则保护区间：保留 5% 绝对失手率与 5% 奇迹成功率 (5% ~ 95%)
	return FMath::Clamp(Chance, 5.0f, 95.0f);
}
