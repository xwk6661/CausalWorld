// Copyright AIWorld Project. All Rights Reserved.

#include "ActionValidator.h"
#include "WorldState.h"

bool UActionValidator::ValidateMoveItem(const UWorldState* State, FName SourceContainerID, FName DestContainerID, FName ItemID, int32 Quantity, FString& OutReason)
{
	if (!State)
	{
		OutReason = TEXT("WorldState is null");
		return false;
	}

	if (Quantity <= 0)
	{
		OutReason = TEXT("Invalid quantity: <= 0");
		return false;
	}

	if (SourceContainerID == DestContainerID)
	{
		OutReason = TEXT("Source and Destination containers are identical");
		return false;
	}

	int32 Available = State->GetItemCount(SourceContainerID, ItemID);
	if (Available < Quantity)
	{
		OutReason = FString::Printf(TEXT("Insufficient items in container %s (Need %d, Has %d)"), *SourceContainerID.ToString(), Quantity, Available);
		return false;
	}

	OutReason = TEXT("Valid");
	return true;
}

bool UActionValidator::CheckTheft(const UWorldState* State, FName ActorID, FName SourceContainerID, FName ItemID, bool bWitnessPresent, FString& OutCrimeReason)
{
	if (!State)
	{
		return false;
	}

	// If source container is owned by someone else and Actor is not owner
	if (SourceContainerID != ActorID && SourceContainerID != FName(TEXT("Ground")))
	{
		if (bWitnessPresent)
		{
			OutCrimeReason = FString::Printf(TEXT("Witnessed theft of %s from %s by %s"), *ItemID.ToString(), *SourceContainerID.ToString(), *ActorID.ToString());
			return true;
		}
	}

	return false;
}
