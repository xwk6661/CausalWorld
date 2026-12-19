#pragma once

#include "CoreMinimal.h"
#include "CWBarkViewModel.generated.h"

USTRUCT(BlueprintType)
struct FCWBarkViewModel
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Bark")
	FText Speaker;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Bark")
	FText Message;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Bark")
	FLinearColor AccentColor = FLinearColor::White;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Bark")
	float Opacity = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Bark")
	float UIScale = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Bark")
	float MaxWidth = 420.0f;
};
