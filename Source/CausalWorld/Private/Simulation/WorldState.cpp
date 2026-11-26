// Copyright CausalWorld Project. All Rights Reserved.

#include "WorldState.h"

UWorldState::UWorldState()
{
}

bool UWorldState::HasItem(FName ContainerID, FName ItemID, int32 RequiredCount) const
{
	// 委托 GetItemCount 聚合统计该容器内所有同名堆叠的数量
	return GetItemCount(ContainerID, ItemID) >= RequiredCount;
}

int32 UWorldState::GetItemCount(FName ContainerID, FName ItemID) const
{
	const FItemStackContainer* ContainerPtr = Containers.Find(ContainerID);
	if (!ContainerPtr)
	{
		return 0;
	}

	int32 Total = 0;
	for (const FItemStack& Stack : ContainerPtr->Stacks)
	{
		if (Stack.ItemID == ItemID)
		{
			Total += Stack.Count;
		}
	}
	return Total;
}

bool UWorldState::HasGlobalFact(FName FactID) const
{
	return GlobalFacts.Contains(FactID);
}

FName UWorldState::MakeRelationKey(FName SubjectID, FName TargetID)
{
	return FName(*FString::Printf(TEXT("%s->%s"), *SubjectID.ToString(), *TargetID.ToString()));
}

FString UWorldState::GetWorldTruth(FName TruthKey, const FString& DefaultValue) const
{
	if (const FString* Found = WorldTruth.Find(TruthKey))
	{
		return *Found;
	}
	return DefaultValue;
}

bool UWorldState::IsWorldTruthTrue(FName TruthKey) const
{
	const FString Val = GetWorldTruth(TruthKey, TEXT("false"));
	return Val.Equals(TEXT("true"), ESearchCase::IgnoreCase) || Val == TEXT("1");
}

FString UWorldState::GetNPCBelief(FName BeliefKey, const FString& DefaultValue) const
{
	if (const FString* Found = NPCBeliefs.Find(BeliefKey))
	{
		return *Found;
	}
	return DefaultValue;
}

bool UWorldState::IsNPCBeliefTrue(FName BeliefKey) const
{
	const FString Val = GetNPCBelief(BeliefKey, TEXT("false"));
	return Val.Equals(TEXT("true"), ESearchCase::IgnoreCase) || Val == TEXT("1");
}

int32 UWorldState::GetRelation(FName SubjectID, FName TargetID, int32 DefaultValue) const
{
	if (const int32* Found = RelationMatrix.Find(MakeRelationKey(SubjectID, TargetID)))
	{
		return *Found;
	}
	return DefaultValue;
}

float UWorldState::GetEntityHealth(FName EntityID, float DefaultMaxHealth) const
{
	const float* Found = EntityHealth.Find(EntityID);
	return Found ? *Found : DefaultMaxHealth;
}

void UWorldState::SetEntityHealth(FName EntityID, float NewHealth)
{
	EntityHealth.Add(EntityID, NewHealth);
	// 若生命降为零，自动将实体加入死亡名单
	if (NewHealth <= 0.0f)
	{
		DeadEntities.Add(EntityID);
	}
}

void UWorldState::MarkEntityDead(FName EntityID)
{
	DeadEntities.Add(EntityID);
	EntityHealth.Add(EntityID, 0.0f);
}

void UWorldState::ResetState()
{
	// 完整清空所有容器、事实、定位、悬赏、生命与历史日志
	Containers.Empty();
	GlobalFacts.Empty();
	WorldTruth.Empty();
	NPCBeliefs.Empty();
	RelationMatrix.Empty();
	EntityLocations.Empty();
	BountyLedger.Empty();
	EntityHealth.Empty();
	DeadEntities.Empty();
	ActorDeltas.Empty();
	EventLog.Empty();
	NextEventSeqID = 1;
}
