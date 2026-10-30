// Copyright AIWorld Project. All Rights Reserved.

#include "WorldSimulation.h"
#include "WorldState.h"
#include "ActionValidator.h"
#include "AIWorldLog.h"

UWorldSimulation::UWorldSimulation()
{
	AuthoritativeState = nullptr;
}

void UWorldSimulation::Initialize(UWorldState* InState)
{
	AuthoritativeState = InState;
}

bool UWorldSimulation::MoveItem(FName SourceContainerID, FName DestContainerID, FName ItemID, int32 Quantity, bool bWitnessPresent, FName ActorID)
{
	if (!AuthoritativeState)
	{
		UE_LOG(LogAIWorld, Error, TEXT("WorldSimulation::MoveItem: AuthoritativeState is null!"));
		return false;
	}

	FString Reason;
	if (!UActionValidator::ValidateMoveItem(AuthoritativeState, SourceContainerID, DestContainerID, ItemID, Quantity, Reason))
	{
		UE_LOG(LogAIWorld, Warning, TEXT("WorldSimulation::MoveItem REJECTED: %s"), *Reason);
		return false;
	}

	// Deduct from Source
	TArray<FItemStack>& SourceStacks = AuthoritativeState->Containers.FindOrAdd(SourceContainerID).Stacks;
	int32 RemainingToDeduct = Quantity;
	bool bWasStolenInSource = false;
	FName OriginalOwner = SourceContainerID;

	for (int32 i = SourceStacks.Num() - 1; i >= 0 && RemainingToDeduct > 0; --i)
	{
		if (SourceStacks[i].ItemID == ItemID)
		{
			bWasStolenInSource = SourceStacks[i].bIsStolen;
			if (SourceStacks[i].OriginalOwnerID != NAME_None)
			{
				OriginalOwner = SourceStacks[i].OriginalOwnerID;
			}

			if (SourceStacks[i].Count <= RemainingToDeduct)
			{
				RemainingToDeduct -= SourceStacks[i].Count;
				SourceStacks.RemoveAt(i);
			}
			else
			{
				SourceStacks[i].Count -= RemainingToDeduct;
				RemainingToDeduct = 0;
			}
		}
	}

	// Check Theft
	bool bNowStolen = bWasStolenInSource;
	if (ActorID != NAME_None && ActorID != OriginalOwner && SourceContainerID != FName(TEXT("Ground")))
	{
		bNowStolen = true;
		FString CrimeReason;
		if (UActionValidator::CheckTheft(AuthoritativeState, ActorID, SourceContainerID, ItemID, bWitnessPresent, CrimeReason))
		{
			// Add Crime Event & Bounty
			AddBounty(ActorID, 50);
			EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Theft")), ActorID, SourceContainerID, CrimeReason);
		}
	}

	// Add to Destination
	TArray<FItemStack>& DestStacks = AuthoritativeState->Containers.FindOrAdd(DestContainerID).Stacks;
	bool bMerged = false;
	for (FItemStack& Stack : DestStacks)
	{
		if (Stack.ItemID == ItemID && Stack.bIsStolen == bNowStolen && Stack.OriginalOwnerID == OriginalOwner)
		{
			Stack.Count += Quantity;
			bMerged = true;
			break;
		}
	}

	if (!bMerged)
	{
		FItemStack NewStack;
		NewStack.ItemID = ItemID;
		NewStack.Count = Quantity;
		NewStack.bIsStolen = bNowStolen;
		NewStack.OriginalOwnerID = OriginalOwner;
		DestStacks.Add(NewStack);
	}

	// Emit Event.Item.Transferred
	FString PayloadJSON = FString::Printf(TEXT("{\"Item\":\"%s\",\"Qty\":%d,\"From\":\"%s\",\"To\":\"%s\",\"Stolen\":%s}"),
		*ItemID.ToString(), Quantity, *SourceContainerID.ToString(), *DestContainerID.ToString(), bNowStolen ? TEXT("true") : TEXT("false"));
	EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Item.Transferred"), false), ActorID, DestContainerID, PayloadJSON);

	return true;
}

void UWorldSimulation::AddItemStack(FName ContainerID, const FItemStack& NewStack)
{
	if (!AuthoritativeState)
	{
		return;
	}

	TArray<FItemStack>& Stacks = AuthoritativeState->Containers.FindOrAdd(ContainerID).Stacks;
	for (FItemStack& Stack : Stacks)
	{
		if (Stack.ItemID == NewStack.ItemID && Stack.bIsStolen == NewStack.bIsStolen && Stack.OriginalOwnerID == NewStack.OriginalOwnerID)
		{
			Stack.Count += NewStack.Count;
			return;
		}
	}
	Stacks.Add(NewStack);
}

void UWorldSimulation::AddGlobalFact(const FSemanticEntry& Fact)
{
	if (!AuthoritativeState)
	{
		return;
	}

	AuthoritativeState->GlobalFacts.Add(Fact.EntryID, Fact);
	EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Cat.Fact.WorldAction")), FName(TEXT("System")), Fact.EntryID, Fact.DisplayName.ToString());
}

void UWorldSimulation::AddBounty(FName EntityID, int32 BountyDelta)
{
	if (!AuthoritativeState)
	{
		return;
	}

	int32& Current = AuthoritativeState->BountyLedger.FindOrAdd(EntityID);
	Current += BountyDelta;
	UE_LOG(LogAIWorld, Log, TEXT("Bounty updated for %s: %d (+%d)"), *EntityID.ToString(), Current, BountyDelta);
}

FWorldEvent UWorldSimulation::EmitEvent(FGameplayTag EventTag, FName InstigatorID, FName TargetID, const FString& PayloadJSON)
{
	FWorldEvent Event;
	if (AuthoritativeState)
	{
		Event.EventSeqID = AuthoritativeState->NextEventSeqID++;
		Event.Timestamp = FPlatformTime::Seconds();
		Event.EventTag = EventTag;
		Event.InstigatorID = InstigatorID;
		Event.TargetID = TargetID;
		Event.PayloadJSON = PayloadJSON;
		AuthoritativeState->EventLog.Add(Event);
	}

	if (OnWorldEventEmitted.IsBound())
	{
		OnWorldEventEmitted.Broadcast(Event);
	}

	return Event;
}
