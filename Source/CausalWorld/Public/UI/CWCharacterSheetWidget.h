// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/CWUserWidget.h"
#include "UI/CWInventoryWidget.h"
#include "CWCharacterSheetWidget.generated.h"

class UInvalidationBox;

/**
 * @class UCWCharacterSheetWidget
 * @brief 独立商业级 RPG 角色属性与成长档案 UMG 控件 (快捷键 K)
 *
 * 采用与 UCWInventoryWidget 一致的 0-Tick 委托驱动 + UInvalidationBox 失效网格缓存，
 * 仅承载角色档案、7 维 SPECIAL 属性、7 大派生技能与状态/赏金数据，与背包物品彻底解耦。
 */
UCLASS(BlueprintType, Blueprintable)
class CAUSALWORLD_API UCWCharacterSheetWidget : public UCWUserWidget
{
	GENERATED_BODY()

public:
	UCWCharacterSheetWidget(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(BlueprintReadWrite, meta = (BindWidgetOptional), Category = "CW|Optimization")
	TObjectPtr<UInvalidationBox> RootInvalidationBox;

	UFUNCTION(BlueprintCallable, Category = "CW|Optimization")
	void InvalidateUIRetainedCache();

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void OnModalOpened() override;
	virtual void OnModalClosed() override;

	UFUNCTION(BlueprintCallable, Category = "CW|CharacterSheet")
	void RefreshAllData();

	UFUNCTION(BlueprintPure, Category = "CW|CharacterSheet")
	void GetAttributesData(TArray<FCWAttributeUIData>& OutAttributes) const;

	UFUNCTION(BlueprintPure, Category = "CW|CharacterSheet")
	void GetSkillsData(TArray<FCWSkillUIData>& OutSkills) const;

	UFUNCTION(BlueprintPure, Category = "CW|CharacterSheet")
	void GetProgressionData(FCWCharacterProgressionUIData& OutProgression) const;

	UFUNCTION(BlueprintCallable, Category = "CW|CharacterSheet")
	bool RequestAllocateStat(FName StatName);

	UFUNCTION(BlueprintCallable, Category = "CW|CharacterSheet")
	bool RequestAllocateSkill(FName SkillName);

	UFUNCTION(BlueprintCallable, Category = "CW|CharacterSheet")
	void RequestSwitchToInventory();

	UFUNCTION(BlueprintCallable, Category = "CW|CharacterSheet")
	void RequestClose();

	UFUNCTION(BlueprintImplementableEvent, Category = "CW|CharacterSheet", meta = (DisplayName = "On Character Sheet Refreshed"))
	void BP_OnCharacterSheetRefreshed();

protected:
	UFUNCTION()
	void HandleSpecialStatsChanged();

	UFUNCTION()
	void HandleCarryWeightChanged(float CurrentWeight, float MaxWeight);

private:
	void BindToEvents();
	void UnbindFromEvents();
	bool bIsEventsBound = false;
};
