// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "AIWorldTypes.h"
#include "ActionValidator.generated.h"

class UWorldState;

UCLASS(BlueprintType)
class CAUSALWORLD_API UActionValidator : public UObject
{
	GENERATED_BODY()

public:
	/** Validate item transfer (e.g. source has item, count > 0) */
	static bool ValidateMoveItem(const UWorldState* State, FName SourceContainerID, FName DestContainerID, FName ItemID, int32 Quantity, FString& OutReason);

	/** Validate theft status: checks if item is taken from non-owner and if witnesses are present */
	static bool CheckTheft(const UWorldState* State, FName ActorID, FName SourceContainerID, FName ItemID, bool bWitnessPresent, FString& OutCrimeReason);
};
