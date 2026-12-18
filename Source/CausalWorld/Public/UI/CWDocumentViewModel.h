#pragma once

#include "CoreMinimal.h"
#include "CWDocumentViewModel.generated.h"

UENUM(BlueprintType)
enum class ECWDocumentAction : uint8
{
	Close
};

USTRUCT(BlueprintType)
struct FCWDocumentViewModel
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Document")
	bool bVisible = false;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Document")
	FText TitleText;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Document")
	FText BodyText;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Document")
	FText CloseButtonText;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Document")
	FName ParchmentAssetId = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Document")
	bool bShowThreat = false;
};
