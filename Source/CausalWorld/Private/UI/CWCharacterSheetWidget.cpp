// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWCharacterSheetWidget.h"
#include "Components/InvalidationBox.h"
#include "Core/CWHUD.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWWorldState.h"

UCWCharacterSheetWidget::UCWCharacterSheetWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UCWCharacterSheetWidget::InvalidateUIRetainedCache()
{
	if (RootInvalidationBox)
	{
		RootInvalidationBox->InvalidateLayoutAndVolatility();
	}
	InvalidateLayoutAndVolatility();
}

void UCWCharacterSheetWidget::NativeConstruct()
{
	Super::NativeConstruct();
	BindToEvents();
	RefreshAllData();
}

void UCWCharacterSheetWidget::NativeDestruct()
{
	UnbindFromEvents();
	Super::NativeDestruct();
}

void UCWCharacterSheetWidget::OnModalOpened()
{
	Super::OnModalOpened();
	BindToEvents();
	RefreshAllData();
}

void UCWCharacterSheetWidget::OnModalClosed()
{
	Super::OnModalClosed();
	UnbindFromEvents();
}

void UCWCharacterSheetWidget::BindToEvents()
{
	if (bIsEventsBound)
	{
		return;
	}
	if (UCWSpecialStatsComponent* Stats = GetOwningSpecialStats())
	{
		Stats->OnSpecialStatsChanged.AddDynamic(this, &UCWCharacterSheetWidget::HandleSpecialStatsChanged);
		Stats->OnCarryWeightChanged.AddDynamic(this, &UCWCharacterSheetWidget::HandleCarryWeightChanged);
	}
	bIsEventsBound = true;
}

void UCWCharacterSheetWidget::UnbindFromEvents()
{
	if (!bIsEventsBound)
	{
		return;
	}
	if (UCWSpecialStatsComponent* Stats = GetOwningSpecialStats())
	{
		Stats->OnSpecialStatsChanged.RemoveDynamic(this, &UCWCharacterSheetWidget::HandleSpecialStatsChanged);
		Stats->OnCarryWeightChanged.RemoveDynamic(this, &UCWCharacterSheetWidget::HandleCarryWeightChanged);
	}
	bIsEventsBound = false;
}

void UCWCharacterSheetWidget::HandleSpecialStatsChanged()
{
	RefreshAllData();
}

void UCWCharacterSheetWidget::HandleCarryWeightChanged(float CurrentWeight, float MaxWeight)
{
	RefreshAllData();
}

void UCWCharacterSheetWidget::RefreshAllData()
{
	BP_OnCharacterSheetRefreshed();
	InvalidateUIRetainedCache();
}

void UCWCharacterSheetWidget::GetAttributesData(TArray<FCWAttributeUIData>& OutAttributes) const
{
	OutAttributes.Reset();
	UCWSpecialStatsComponent* Stats = GetOwningSpecialStats();
	if (!Stats)
	{
		return;
	}

	const bool bHasPoints = (Stats->UnassignedStatPoints > 0);
	struct FAttrMeta
	{
		FName Key;
		FText Name;
		int32 Val;
		FText Desc;
	};
	const FAttrMeta MetaList[] = {
		{ FName(TEXT("Strength")), FText::FromString(TEXT("力量 (Strength)")), Stats->Strength,
		  FText::FromString(FString::Printf(TEXT("近战伤害 +%.0f | 负重 %.0f kg"), Stats->GetMeleeDamage(), Stats->GetMaxCarryWeight())) },
		{ FName(TEXT("Perception")), FText::FromString(TEXT("感知 (Perception)")), Stats->Perception,
		  FText::FromString(TEXT("视听侦测 & 伪证识破")) },
		{ FName(TEXT("Endurance")), FText::FromString(TEXT("耐力 (Endurance)")), Stats->Endurance,
		  FText::FromString(FString::Printf(TEXT("生命上限 %.0f HP"), Stats->GetMaxHealth())) },
		{ FName(TEXT("Charisma")), FText::FromString(TEXT("魅力 (Charisma)")), Stats->Charisma,
		  FText::FromString(FString::Printf(TEXT("口才 %d | 议价 %d"), Stats->GetSpeech(), Stats->GetBarter())) },
		{ FName(TEXT("Intelligence")), FText::FromString(TEXT("智力 (Intelligence)")), Stats->Intelligence,
		  FText::FromString(TEXT("因果推演 & 毒理检验")) },
		{ FName(TEXT("Agility")), FText::FromString(TEXT("敏捷 (Agility)")), Stats->Agility,
		  FText::FromString(FString::Printf(TEXT("体力上限 %.0f AP | 潜行 %d"), Stats->GetMaxActionPoints(), Stats->GetSneak())) },
		{ FName(TEXT("Luck")), FText::FromString(TEXT("幸运 (Luck)")), Stats->Luck,
		  FText::FromString(FString::Printf(TEXT("暴击率 %.1f%%"), Stats->GetCriticalChance())) }
	};

	for (const FAttrMeta& M : MetaList)
	{
		FCWAttributeUIData Attr;
		Attr.AttributeName = M.Key;
		Attr.DisplayName = M.Name;
		Attr.CurrentValue = M.Val;
		Attr.bCanIncrease = bHasPoints && (M.Val < 10);
		Attr.Description = M.Desc;
		OutAttributes.Add(Attr);
	}
}

void UCWCharacterSheetWidget::GetSkillsData(TArray<FCWSkillUIData>& OutSkills) const
{
	OutSkills.Reset();
	UCWSpecialStatsComponent* Stats = GetOwningSpecialStats();
	if (!Stats)
	{
		return;
	}

	const bool bHasPoints = (Stats->UnassignedSkillPoints > 0);
	const TPair<FName, const TCHAR*> Skills[] = {
		{ FName(TEXT("Speech")), TEXT("口才 (Speech)") },
		{ FName(TEXT("Barter")), TEXT("议价 (Barter)") },
		{ FName(TEXT("Sneak")), TEXT("潜行 (Sneak)") },
		{ FName(TEXT("Lockpick")), TEXT("开锁 (Lockpick)") },
		{ FName(TEXT("Sleight")), TEXT("妙手 (Sleight)") },
		{ FName(TEXT("Melee")), TEXT("近战 (Melee)") },
		{ FName(TEXT("Observation")), TEXT("侦测 (Observation)") }
	};

	for (const auto& S : Skills)
	{
		FCWSkillUIData Entry;
		Entry.SkillName = S.Key;
		Entry.DisplayName = FText::FromString(S.Value);
		Entry.CurrentValue = Stats->GetDerivedSkill(S.Key);
		Entry.bCanIncrease = bHasPoints && (Entry.CurrentValue < 100);
		OutSkills.Add(Entry);
	}
}

void UCWCharacterSheetWidget::GetProgressionData(FCWCharacterProgressionUIData& OutProgression) const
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

bool UCWCharacterSheetWidget::RequestAllocateStat(FName StatName)
{
	UCWSpecialStatsComponent* Stats = GetOwningSpecialStats();
	if (!Stats)
	{
		return false;
	}
	const bool bOk = Stats->AllocateStatPoint(StatName);
	if (bOk)
	{
		RefreshAllData();
	}
	return bOk;
}

bool UCWCharacterSheetWidget::RequestAllocateSkill(FName SkillName)
{
	UCWSpecialStatsComponent* Stats = GetOwningSpecialStats();
	if (!Stats)
	{
		return false;
	}
	const bool bOk = Stats->AllocateSkillPoint(SkillName);
	if (bOk)
	{
		RefreshAllData();
	}
	return bOk;
}

void UCWCharacterSheetWidget::RequestSwitchToInventory()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (ACWHUD* HUD = Cast<ACWHUD>(PC->GetHUD()))
		{
			HUD->OpenInventory();
		}
	}
}

void UCWCharacterSheetWidget::RequestClose()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (ACWHUD* HUD = Cast<ACWHUD>(PC->GetHUD()))
		{
			HUD->CloseCharacterSheet();
		}
	}
}
