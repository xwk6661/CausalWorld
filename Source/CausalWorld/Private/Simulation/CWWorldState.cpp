// Copyright CausalWorld Project. All Rights Reserved.

#include "Simulation/CWWorldState.h"

UCWWorldState::UCWWorldState()
{
}

bool UCWWorldState::HasItem(FName ContainerID, FName ItemID, int32 RequiredCount) const
{
	// 委托 GetItemCount 聚合统计该容器内所有同名堆叠的数量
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
	return DefaultValue;
}

bool UCWWorldState::IsNPCBeliefTrue(FName BeliefKey) const
{
	const FString Val = GetNPCBelief(BeliefKey, TEXT("false"));
	return Val.Equals(TEXT("true"), ESearchCase::IgnoreCase) || Val == TEXT("1");
}

int32 UCWWorldState::GetRelation(FName SubjectID, FName TargetID, int32 DefaultValue) const
{
	if (const int32* Found = RelationMatrix.Find(MakeRelationKey(SubjectID, TargetID)))
	{
		return *Found;
	}
	return DefaultValue;
}

float UCWWorldState::GetEntityHealth(FName EntityID, float DefaultMaxHealth) const
{
	const float* Found = EntityHealth.Find(EntityID);
	return Found ? *Found : DefaultMaxHealth;
}

void UCWWorldState::SetEntityHealth(FName EntityID, float NewHealth)
{
	EntityHealth.Add(EntityID, NewHealth);
	// 若生命降为零，自动将实体加入死亡名单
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
