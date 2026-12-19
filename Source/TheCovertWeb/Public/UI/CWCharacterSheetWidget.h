// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/CWUserWidget.h"
#include "UI/CWCharacterSheetViewModel.h"
#include "CWCharacterSheetWidget.generated.h"

class UCWCharacterSheetController;
class UInvalidationBox;

/**
 * @class UCWCharacterSheetWidget
 * @brief 独立商业级 RPG 角色属性与成长档案 UMG 控件 (快捷键 K)
 *
 * View 层纯呈现控件：不访问任何 Gameplay 后端或事件源；
 * 数据由 UCWCharacterSheetController 构建只读 ViewModel 后经 ApplyViewModel 注入。
 */
UCLASS(BlueprintType, Blueprintable)
class THECOVERTWEB_API UCWCharacterSheetWidget : public UCWUserWidget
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

	/** @brief 将只读呈现模型应用到控件 */
	void ApplyViewModel(const FCWCharacterSheetViewModel& ViewModel);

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

private:
	void EnsureController();

	UPROPERTY(Transient)
	TObjectPtr<UCWCharacterSheetController> Controller = nullptr;

	FCWCharacterSheetViewModel CurrentViewModel;
};
