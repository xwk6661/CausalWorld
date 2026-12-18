// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/CWCharacterSheetViewModel.h"
#include "UI/CWUserWidget.h"
#include "CWCharacterSheetPanelWidget.generated.h"

class UButton;
class UTextBlock;
class UVerticalBox;
class UWidget;
class UWidgetAnimation;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FCWCharacterSheetPanelActionSignature,
	ECWCharacterSheetPanelAction, Action,
	FName, TargetName);

UCLASS(Blueprintable, BlueprintType)
class CAUSALWORLD_API UCWCharacterSheetPanelWidget : public UCWUserWidget
{
	GENERATED_BODY()

public:
	UCWCharacterSheetPanelWidget(const FObjectInitializer& ObjectInitializer);

	virtual void NativeOnInitialized() override;
	void ApplyViewModel(const FCWCharacterSheetViewModel& ViewModel, bool bShow);

	UPROPERTY(BlueprintAssignable, Category = "CW|UI|CharacterSheet")
	FCWCharacterSheetPanelActionSignature OnCharacterSheetAction;

protected:
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|CharacterSheet", meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|CharacterSheet", meta = (BindWidget))
	TObjectPtr<UTextBlock> ClassText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|CharacterSheet", meta = (BindWidget))
	TObjectPtr<UTextBlock> LevelText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|CharacterSheet", meta = (BindWidget))
	TObjectPtr<UTextBlock> CoinsText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|CharacterSheet", meta = (BindWidget))
	TObjectPtr<UTextBlock> ReputationTitleText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|CharacterSheet", meta = (BindWidget))
	TObjectPtr<UTextBlock> ReputationBodyText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|CharacterSheet", meta = (BindWidget))
	TObjectPtr<UTextBlock> TraitText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|CharacterSheet", meta = (BindWidget))
	TObjectPtr<UTextBlock> FooterText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|CharacterSheet", meta = (BindWidget))
	TObjectPtr<UVerticalBox> AttributeListBox = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|CharacterSheet", meta = (BindWidget))
	TObjectPtr<UVerticalBox> SkillListBox = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|CharacterSheet", meta = (BindWidget))
	TObjectPtr<UButton> InventoryTabButton = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|CharacterSheet", meta = (BindWidget))
	TObjectPtr<UButton> CloseButton = nullptr;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "CW|UI|CharacterSheet", meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> Anim_OpenFade = nullptr;

private:
	static constexpr int32 MaxStatRows = 7;
	static constexpr int32 MaxSkillRows = 7;

	UFUNCTION() void HandleCloseClicked();
	UFUNCTION() void HandleInventoryTabClicked();

	UFUNCTION() void HandleStatPlus0Clicked();
	UFUNCTION() void HandleStatPlus1Clicked();
	UFUNCTION() void HandleStatPlus2Clicked();
	UFUNCTION() void HandleStatPlus3Clicked();
	UFUNCTION() void HandleStatPlus4Clicked();
	UFUNCTION() void HandleStatPlus5Clicked();
	UFUNCTION() void HandleStatPlus6Clicked();

	UFUNCTION() void HandleSkillPlus0Clicked();
	UFUNCTION() void HandleSkillPlus1Clicked();
	UFUNCTION() void HandleSkillPlus2Clicked();
	UFUNCTION() void HandleSkillPlus3Clicked();
	UFUNCTION() void HandleSkillPlus4Clicked();
	UFUNCTION() void HandleSkillPlus5Clicked();
	UFUNCTION() void HandleSkillPlus6Clicked();

	void CollectRows();
	void EmitAllocateStat(int32 RowIdx);
	void EmitAllocateSkill(int32 RowIdx);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> StatRowWidgets;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> StatLabelTexts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> StatPlusButtons;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> SkillRowWidgets;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> SkillLabelTexts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> SkillPlusButtons;

	TArray<FName> StatRowNames;
	TArray<FName> SkillRowNames;
	bool bWasVisible = false;
};
