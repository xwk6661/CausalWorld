// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/CWQuestLogViewModel.h"
#include "UI/CWUserWidget.h"
#include "CWQuestLogWidget.generated.h"

class UImage;
class UScrollBox;
class UTextBlock;
class UVerticalBox;
class UWidget;
class UWidgetAnimation;

UCLASS(Blueprintable, BlueprintType)
class THECOVERTWEB_API UCWQuestLogWidget : public UCWUserWidget
{
	GENERATED_BODY()

public:
	UCWQuestLogWidget(const FObjectInitializer& ObjectInitializer);

	virtual void NativeOnInitialized() override;
	void ApplyViewModel(const FCWQuestLogViewModel& ViewModel);

protected:
	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|QuestLog", meta = (BindWidget))
	TObjectPtr<UTextBlock> TitleText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|QuestLog", meta = (BindWidget))
	TObjectPtr<UTextBlock> SubtitleText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|QuestLog", meta = (BindWidget))
	TObjectPtr<UTextBlock> EmptyText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|QuestLog", meta = (BindWidget))
	TObjectPtr<UTextBlock> FooterText = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|QuestLog", meta = (BindWidget))
	TObjectPtr<UScrollBox> QuestListScroll = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|QuestLog", meta = (BindWidget))
	TObjectPtr<UVerticalBox> QuestListBox = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|QuestLog", meta = (BindWidgetOptional))
	TObjectPtr<UImage> PanelBgImage = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|QuestLog", meta = (BindWidgetOptional))
	TObjectPtr<UImage> HeaderBgImage = nullptr;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "CW|UI|QuestLog", meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> Anim_OpenFade = nullptr;

private:
	static constexpr int32 MaxQuestCards = 12;
	static constexpr int32 MaxObjectivesPerCard = 4;

	void CollectCardWidgets();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> QuestCardWidgets;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> QuestCardTitles;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> QuestCardLifecycles;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> QuestCardEpochs;

	// Flat table: card index * MaxObjectivesPerCard + objective index.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> QuestCardObjectives;

	bool bWasVisible = false;
};
