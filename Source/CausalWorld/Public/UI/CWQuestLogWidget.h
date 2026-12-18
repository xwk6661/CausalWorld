// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/CWQuestLogViewModel.h"
#include "UI/CWUserWidget.h"
#include "CWQuestLogWidget.generated.h"

class UImage;
class UScrollBox;
class UTextBlock;
class UVerticalBox;
class UWidgetAnimation;

UCLASS(Blueprintable, BlueprintType)
class CAUSALWORLD_API UCWQuestLogWidget : public UCWUserWidget
{
	GENERATED_BODY()

public:
	UCWQuestLogWidget(const FObjectInitializer& ObjectInitializer);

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
	FString LastSignature;
	bool bWasVisible = false;
};
