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
	EntityLocations.Empty();
	BountyLedger.Empty();
	EntityHealth.Empty();
	DeadEntities.Empty();
	ActorDeltas.Empty();
	EventLog.Empty();
	NextEventSeqID = 1;
}
