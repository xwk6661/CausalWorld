// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWInventoryWidget.h"
#include "Components/InvalidationBox.h"
#include "Character/CWCharacter.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWHUD.h"
#include "Core/CWLog.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
#include "Inventory/CWItemActor.h"

UCWInventoryWidget::UCWInventoryWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UCWInventoryWidget::InvalidateUIRetainedCache()
{
	if (RootInvalidationBox)
	{
		RootInvalidationBox->InvalidateLayoutAndVolatility();
	}
	InvalidateLayoutAndVolatility();
}

void UCWInventoryWidget::NativeConstruct()
{
	Super::NativeConstruct();
	BindToEvents();
	RefreshAllData();
}

void UCWInventoryWidget::NativeDestruct()
{
	UnbindFromEvents();
	Super::NativeDestruct();
}

void UCWInventoryWidget::OnModalOpened()
{
	Super::OnModalOpened();
	BindToEvents();
	RefreshAllData();
}

void UCWInventoryWidget::OnModalClosed()
{
	Super::OnModalClosed();
	UnbindFromEvents();
}

void UCWInventoryWidget::BindToEvents()
{
	if (bIsEventsBound)
	{
		return;
	}

	if (UCWSpecialStatsComponent* Stats = GetOwningSpecialStats())
	{
		Stats->OnSpecialStatsChanged.AddDynamic(this, &UCWInventoryWidget::HandleSpecialStatsChanged);
		Stats->OnCarryWeightChanged.AddDynamic(this, &UCWInventoryWidget::HandleCarryWeightChanged);
	}

	if (UCWWorldSimulation* Sim = GetWorldSimulation())
	{
		Sim->OnWorldEventEmitted.AddDynamic(this, &UCWInventoryWidget::HandleWorldEventEmitted);
	}

	bIsEventsBound = true;
}

void UCWInventoryWidget::UnbindFromEvents()
{
	if (!bIsEventsBound)
	{
		return;
	}

	if (UCWSpecialStatsComponent* Stats = GetOwningSpecialStats())
	{
		Stats->OnSpecialStatsChanged.RemoveDynamic(this, &UCWInventoryWidget::HandleSpecialStatsChanged);
		Stats->OnCarryWeightChanged.RemoveDynamic(this, &UCWInventoryWidget::HandleCarryWeightChanged);
	}

	if (UCWWorldSimulation* Sim = GetWorldSimulation())
	{
		Sim->OnWorldEventEmitted.RemoveDynamic(this, &UCWInventoryWidget::HandleWorldEventEmitted);
	}

	bIsEventsBound = false;
}

void UCWInventoryWidget::HandleSpecialStatsChanged()
{
	RefreshAllData();
}

void UCWInventoryWidget::HandleCarryWeightChanged(float CurrentWeight, float MaxWeight)
{
	RefreshAllData();
}

void UCWInventoryWidget::HandleWorldEventEmitted(const FCWWorldEvent& EmittedEvent)
{
	RefreshAllData();
}

void UCWInventoryWidget::RefreshAllData()
{
	BP_OnDataRefreshed();
	BP_OnStatsDataRefreshed();
	BP_OnInventoryDataRefreshed();
	InvalidateUIRetainedCache();
}

void UCWInventoryWidget::GetInventoryItemsData(TArray<FCWInventoryItemUIData>& OutItems) const
{
	OutItems.Reset();

	UCWWorldState* WS = GetWorldState();
	if (!WS)
	{
		return;
	}

	const FName PlayerInvID(TEXT("Player_Inventory"));
	const FCWItemStackContainer* Inv = WS->Containers.Find(PlayerInvID);
	if (!Inv)
	{
		return;
	}

	OutItems.Reserve(Inv->Stacks.Num());
	for (int32 i = 0; i < Inv->Stacks.Num(); ++i)
	{
		const FCWItemStack& Stack = Inv->Stacks[i];
		FCWInventoryItemUIData Data;
		Data.SlotIndex = i;
		Data.ItemID = Stack.ItemID;
		Data.DisplayName = FCWItemUtils::GetItemDisplayName(Stack.ItemID);
		Data.Count = Stack.Count;
		Data.UnitWeight = Stack.UnitWeight;
		Data.TotalWeight = Stack.UnitWeight * static_cast<float>(Stack.Count);
		Data.UnitValue = Stack.UnitValue;
		Data.bIsStolen = Stack.bIsStolen;
		Data.OriginalOwnerID = Stack.OriginalOwnerID;

		// 判定是否可消耗或阅读
		const FName ID = Stack.ItemID;
		Data.bCanUse = (ID == FName(TEXT("Item_HealthPotion")) ||
						ID == FName(TEXT("Item_BreadRation")) ||
						ID == FName(TEXT("Item_Bread")) ||
						ID == FName(TEXT("Item_KunishLedger")) ||
						ID == FName(TEXT("Clue_Secret_Ledger")) ||
						ID == FName(TEXT("Item_DebtContract")) ||
						ID == FName(TEXT("Item_TownClearance")) ||
						ID == FName(TEXT("Item_PassagePermit")));
		Data.bCanDrop = true;

		if (Data.bIsStolen)
		{
			Data.DescriptionText = FText::FromString(FString::Printf(TEXT("【脏物】原主: %s"), *Stack.OriginalOwnerID.ToString()));
		}
		else
		{
			Data.DescriptionText = FText::FromString(TEXT("合法私人物品"));
		}

		OutItems.Add(Data);
	}
}

void UCWInventoryWidget::GetAttributesData(TArray<FCWAttributeUIData>& OutAttributes) const
{
	OutAttributes.Reset();
	UCWSpecialStatsComponent* Stats = GetOwningSpecialStats();
	if (!Stats)
	{
		return;
	}

	const bool bHasPoints = (Stats->UnassignedStatPoints > 0);

	struct FAttrDesc
	{
		FName Key;
		FText Name;
		int32 Val;
		FText Desc;
	};

	const FAttrDesc Descs[] = {
		{ FName(TEXT("Strength")), FText::FromString(TEXT("力量 (Strength)")), Stats->Strength,
		  FText::FromString(FString::Printf(TEXT("伤害 +%.0f | 负重 +%.0f kg"), Stats->GetMeleeDamage(), Stats->GetMaxCarryWeight())) },
		{ FName(TEXT("Perception")), FText::FromString(TEXT("感知 (Perception)")), Stats->Perception,
		  FText::FromString(TEXT("视听敏锐度 & 识破伪证")) },
		{ FName(TEXT("Endurance")), FText::FromString(TEXT("耐力 (Endurance)")), Stats->Endurance,
		  FText::FromString(FString::Printf(TEXT("生命上限 %.0f HP"), Stats->GetMaxHealth())) },
		{ FName(TEXT("Charisma")), FText::FromString(TEXT("魅力 (Charisma)")), Stats->Charisma,
		  FText::FromString(FString::Printf(TEXT("口才 %d | 议价 %d"), Stats->GetSpeech(), Stats->GetBarter())) },
		{ FName(TEXT("Intelligence")), FText::FromString(TEXT("智力 (Intelligence)")), Stats->Intelligence,
		  FText::FromString(TEXT("战术推演 & 线索研判")) },
		{ FName(TEXT("Agility")), FText::FromString(TEXT("敏捷 (Agility)")), Stats->Agility,
		  FText::FromString(FString::Printf(TEXT("行动力 %.0f AP | 潜行 %d"), Stats->GetMaxActionPoints(), Stats->GetSneak())) },
		{ FName(TEXT("Luck")), FText::FromString(TEXT("幸运 (Luck)")), Stats->Luck,
		  FText::FromString(FString::Printf(TEXT("暴击率 %.1f%% | 投骰加成"), Stats->GetCriticalChance())) }
	};

	for (const auto& D : Descs)
	{
		FCWAttributeUIData Attr;
		Attr.AttributeName = D.Key;
		Attr.DisplayName = D.Name;
		Attr.CurrentValue = D.Val;
		Attr.bCanIncrease = bHasPoints && (D.Val < 10);
		Attr.Description = D.Desc;
		OutAttributes.Add(Attr);
	}
}

void UCWInventoryWidget::GetSkillsData(TArray<FCWSkillUIData>& OutSkills) const
{
	OutSkills.Reset();
	UCWSpecialStatsComponent* Stats = GetOwningSpecialStats();
	if (!Stats)
	{
		return;
	}

	const bool bHasPoints = (Stats->UnassignedSkillPoints > 0);

	struct FSkillDesc
	{
		FName Key;
		FText Name;
	};

	const FSkillDesc Descs[] = {
		{ FName(TEXT("Speech")), FText::FromString(TEXT("口才 (Speech)")) },
		{ FName(TEXT("Barter")), FText::FromString(TEXT("议价 (Barter)")) },
		{ FName(TEXT("Sneak")), FText::FromString(TEXT("潜行 (Sneak)")) },
		{ FName(TEXT("Lockpick")), FText::FromString(TEXT("开锁 (Lockpick)")) },
		{ FName(TEXT("Sleight")), FText::FromString(TEXT("妙手 (Sleight of Hand)")) },
		{ FName(TEXT("Melee")), FText::FromString(TEXT("近战 (Melee)")) },
		{ FName(TEXT("Observation")), FText::FromString(TEXT("侦测 (Observation)")) }
	};

	for (const auto& D : Descs)
	{
		FCWSkillUIData Skill;
		Skill.SkillName = D.Key;
		Skill.DisplayName = D.Name;
		Skill.CurrentValue = Stats->GetDerivedSkill(D.Key);
		Skill.bCanIncrease = bHasPoints && (Skill.CurrentValue < 100);
		OutSkills.Add(Skill);
	}
}

void UCWInventoryWidget::GetProgressionData(FCWCharacterProgressionUIData& OutProgression) const
{
	UCWSpecialStatsComponent* Stats = GetOwningSpecialStats();
	if (!Stats)
	{
		return;
	}

	OutProgression.Level = Stats->CharacterLevel;
	OutProgression.CurrentXP = Stats->CurrentXP;
	OutProgression.MaxXPForNextLevel = Stats->CharacterLevel * 100;
	OutProgression.UnassignedStatPoints = Stats->UnassignedStatPoints;
	OutProgression.UnassignedSkillPoints = Stats->UnassignedSkillPoints;

	OutProgression.CurrentHealth = Stats->CurrentHealth;
	OutProgression.MaxHealth = Stats->GetMaxHealth();
	OutProgression.CurrentActionPoints = Stats->CurrentActionPoints;
	OutProgression.MaxActionPoints = Stats->GetMaxActionPoints();

	OutProgression.CurrentCarryWeight = Stats->CurrentCarryWeight;
	OutProgression.MaxCarryWeight = Stats->GetMaxCarryWeight();
	OutProgression.bIsOverencumbered = Stats->IsOverencumbered();

	if (UCWWorldState* WS = GetWorldState())
	{
		if (int32* FoundBounty = WS->BountyLedger.Find(FName(TEXT("Player"))))
		{
			OutProgression.BountyAmount = *FoundBounty;
		}
	}
}

bool UCWInventoryWidget::RequestAllocateStat(FName StatName)
{
	UCWSpecialStatsComponent* Stats = GetOwningSpecialStats();
	if (!Stats)
	{
		return false;
	}

	const bool bSuccess = Stats->AllocateStatPoint(StatName);
	if (bSuccess)
	{
		RefreshAllData();
	}
	return bSuccess;
}

bool UCWInventoryWidget::RequestAllocateSkill(FName SkillName)
{
	UCWSpecialStatsComponent* Stats = GetOwningSpecialStats();
	if (!Stats)
	{
		return false;
	}

	const bool bSuccess = Stats->AllocateSkillPoint(SkillName);
	if (bSuccess)
	{
		RefreshAllData();
	}
	return bSuccess;
}

bool UCWInventoryWidget::RequestDropItem(int32 SlotIndex)
{
	ACWHUD* HUD = GetCWHUD();
	if (!HUD)
	{
		return false;
	}

	HUD->DropInventoryItem(SlotIndex);
	RefreshAllData();
	return true;
}

bool UCWInventoryWidget::RequestUseItem(int32 SlotIndex)
{
	ACWHUD* HUD = GetCWHUD();
	if (!HUD)
	{
		return false;
	}

	HUD->UseInventoryItem(SlotIndex);
	RefreshAllData();
	return true;
}

void UCWInventoryWidget::RequestClose()
{
	if (ACWHUD* HUD = GetCWHUD())
	{
		HUD->CloseInventory();
	}
}
