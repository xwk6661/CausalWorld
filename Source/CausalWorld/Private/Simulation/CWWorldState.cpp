// Copyright CausalWorld Project. All Rights Reserved.

#include "Simulation/CWWorldState.h"

UCWWorldState::UCWWorldState()
{
}

bool UCWWorldState::HasItem(FName ContainerID, FName ItemID, int32 RequiredCount) const
{
	return GetItemCount(ContainerID, ItemID) >= RequiredCount;
}

int32 UCWWorldState::GetItemCount(FName ContainerID, FName ItemID) const
{
	const FCWItemStackContainer* ContainerPtr = Containers.Find(ContainerID);
	if (!ContainerPtr)
	{
		return 0;
	}

	int32 Total = 0;
	for (const FCWItemStack& Stack : ContainerPtr->Stacks)
	{
		if (Stack.ItemID == ItemID)
		{
			Total += Stack.Count;
		}
	}
	return Total;
}

bool UCWWorldState::HasGlobalFact(FName FactID) const
{
	return GlobalFacts.Contains(FactID);
}

FName UCWWorldState::MakeRelationKey(FName SubjectID, FName TargetID)
{
	return FName(*FString::Printf(TEXT("%s->%s"), *SubjectID.ToString(), *TargetID.ToString()));
}

FString UCWWorldState::GetWorldTruth(FName TruthKey, const FString& DefaultValue) const
{
	if (const FString* Found = WorldTruth.Find(TruthKey))
	{
		return *Found;
	}
	return DefaultValue;
}

bool UCWWorldState::IsWorldTruthTrue(FName TruthKey) const
{
	const FString Val = GetWorldTruth(TruthKey, TEXT("false"));
	return Val.Equals(TEXT("true"), ESearchCase::IgnoreCase) || Val == TEXT("1");
}

FString UCWWorldState::GetNPCBelief(FName BeliefKey, const FString& DefaultValue) const
{
	if (const FString* Found = NPCBeliefs.Find(BeliefKey))
	{
		return *Found;
	}
	for (const auto& SlicePair : IsolatedNPCBeliefs)
	{
		if (const FCWBeliefEntry* Entry = SlicePair.Value.Entries.Find(BeliefKey))
		{
			return Entry->Value;
		}
	}
	return DefaultValue;
}

bool UCWWorldState::IsNPCBeliefTrue(FName BeliefKey) const
{
	const FString Val = GetNPCBelief(BeliefKey, TEXT("false"));
	return Val.Equals(TEXT("true"), ESearchCase::IgnoreCase) || Val == TEXT("1");
}

bool UCWWorldState::HasIsolatedBelief(FName NPCID, FName BeliefKey) const
{
	if (const FCWBeliefSlice* Slice = IsolatedNPCBeliefs.Find(NPCID))
	{
		return Slice->Entries.Contains(BeliefKey);
	}
	return false;
}

FString UCWWorldState::GetIsolatedBeliefValue(FName NPCID, FName BeliefKey, const FString& DefaultValue) const
{
	if (const FCWBeliefSlice* Slice = IsolatedNPCBeliefs.Find(NPCID))
	{
		if (const FCWBeliefEntry* Entry = Slice->Entries.Find(BeliefKey))
		{
			return Entry->Value;
		}
	}
	return DefaultValue;
}

const FCWBeliefEntry* UCWWorldState::FindIsolatedBeliefEntry(FName NPCID, FName BeliefKey) const
{
	if (const FCWBeliefSlice* Slice = IsolatedNPCBeliefs.Find(NPCID))
	{
		return Slice->Entries.Find(BeliefKey);
	}
	return nullptr;
}

int32 UCWWorldState::GetRelation(FName SubjectID, FName TargetID, int32 DefaultValue) const
{
	if (const int32* Found = RelationMatrix.Find(MakeRelationKey(SubjectID, TargetID)))
	{
		return *Found;
	}
	return DefaultValue;
}

TArray<FCWWorldEvent> UCWWorldState::GetEventsSinceSeqID(int64 SinceSeqID) const
{
	TArray<FCWWorldEvent> OutEvents;
	for (const FCWWorldEvent& Evt : EventLog)
	{
		if (Evt.EventSeqID > SinceSeqID)
		{
			OutEvents.Add(Evt);
		}
	}
	return OutEvents;
}

float UCWWorldState::GetEntityHealth(FName EntityID, float DefaultMaxHealth) const
{
	const float* Found = EntityHealth.Find(EntityID);
	return Found ? *Found : DefaultMaxHealth;
}

void UCWWorldState::SetEntityHealth(FName EntityID, float NewHealth)
{
	EntityHealth.Add(EntityID, NewHealth);
	if (NewHealth <= 0.0f)
	{
		DeadEntities.Add(EntityID);
	}
}

void UCWWorldState::MarkEntityDead(FName EntityID)
{
	DeadEntities.Add(EntityID);
	EntityHealth.Add(EntityID, 0.0f);
}

void UCWWorldState::ResetState()
{
	Containers.Empty();
	GlobalFacts.Empty();
	WorldTruth.Empty();
	NPCBeliefs.Empty();
	IsolatedNPCBeliefs.Empty();
	RelationMatrix.Empty();
	EntityLocations.Empty();
	BountyLedger.Empty();
	EntityHealth.Empty();
	DeadEntities.Empty();
	ActorDeltas.Empty();
	EventLog.Empty();
	NextEventSeqID = 1;
}
