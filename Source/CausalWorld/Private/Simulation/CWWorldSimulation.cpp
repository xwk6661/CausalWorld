// Copyright CausalWorld Project. All Rights Reserved.

#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
#include "Interaction/CWActionValidator.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Dom/JsonObject.h"
#include "Core/CWLog.h"

UCWWorldSimulation::UCWWorldSimulation()
{
	AuthoritativeState = nullptr;
}

void UCWWorldSimulation::Initialize(UCWWorldState* InState)
{
	AuthoritativeState = InState;
}

bool UCWWorldSimulation::MoveItem(FName SourceContainerID, FName DestContainerID, FName ItemID, int32 Quantity, bool bWitnessPresent, FName ActorID)
{
	if (!AuthoritativeState)
	{
		UE_LOG(LogCW, Error, TEXT("WorldSimulation::MoveItem: AuthoritativeState 为空，事务中止！"));
		return false;
	}

	// 1. 行为合法性前置拦截校验 (ActionValidator)
	FString Reason;
	if (!UCWActionValidator::ValidateMoveItem(AuthoritativeState, SourceContainerID, DestContainerID, ItemID, Quantity, Reason))
	{
		UE_LOG(LogCW, Warning, TEXT("WorldSimulation::MoveItem 事务被拦截: %s"), *Reason);
		return false;
	}

	// 2. 从源容器安全扣减 (逆向遍历扣除堆叠)
	TArray<FCWItemStack>& SourceStacks = AuthoritativeState->Containers.FindOrAdd(SourceContainerID).Stacks;
	int32 RemainingToDeduct = Quantity;
	bool bWasStolenInSource = false;
	bool bCanPlantInSource = false;
	FName OriginalOwner = SourceContainerID;
	float SourceUnitWeight = 1.0f;
	int32 SourceUnitValue = 10;

	for (int32 i = SourceStacks.Num() - 1; i >= 0 && RemainingToDeduct > 0; --i)
	{
		if (SourceStacks[i].ItemID == ItemID)
		{
			bWasStolenInSource = SourceStacks[i].bIsStolen;
			bCanPlantInSource = SourceStacks[i].bCanPlant;
			SourceUnitWeight = SourceStacks[i].UnitWeight;
			SourceUnitValue = SourceStacks[i].UnitValue;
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

	// 3. 盗窃行为判定：拿取他人所有权财物且操作者不是合法原主
	bool bNowStolen = bWasStolenInSource;
	if (ActorID != NAME_None && OriginalOwner != NAME_None && ActorID != OriginalOwner)
	{
		bNowStolen = true;
		if (bWitnessPresent)
		{
			// 存在目击者或守卫视线直视，原子追加 50 悬赏金币并广播盗窃罪行
			AddBounty(ActorID, 50);
			EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Theft"), false), ActorID, SourceContainerID, TEXT("{\"Reason\":\"TheftWitnessed\"}"));
		}
	}

	// 4. 向目标容器注入物品 (属性完全一致则合并堆叠，否则新增堆叠)
	TArray<FCWItemStack>& DestStacks = AuthoritativeState->Containers.FindOrAdd(DestContainerID).Stacks;
	bool bMerged = false;
	for (FCWItemStack& Stack : DestStacks)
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
		FCWItemStack NewStack;
		NewStack.ItemID = ItemID;
		NewStack.Count = Quantity;
		NewStack.UnitWeight = SourceUnitWeight;
		NewStack.UnitValue = SourceUnitValue;
		NewStack.bIsStolen = bNowStolen;
		NewStack.OriginalOwnerID = OriginalOwner;
		NewStack.bCanPlant = bCanPlantInSource;
		DestStacks.Add(NewStack);
	}

	// 5. 向全局发射不可变物品转移事件 Act.Item.Transferred
	FString PayloadJSON = FString::Printf(TEXT("{\"Item\":\"%s\",\"Qty\":%d,\"From\":\"%s\",\"To\":\"%s\",\"Stolen\":%s}"),
		*ItemID.ToString(), Quantity, *SourceContainerID.ToString(), *DestContainerID.ToString(), bNowStolen ? TEXT("true") : TEXT("false"));
	EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Item.Transferred"), false), ActorID, DestContainerID, PayloadJSON);

	return true;
}

void UCWWorldSimulation::AddItemStack(FName ContainerID, const FCWItemStack& NewStack)
{
	if (!AuthoritativeState)
	{
		return;
	}

	TArray<FCWItemStack>& Stacks = AuthoritativeState->Containers.FindOrAdd(ContainerID).Stacks;
	for (FCWItemStack& Stack : Stacks)
	{
		// 物品ID、红标状态与所有者均匹配时直接累加数量
		if (Stack.ItemID == NewStack.ItemID && Stack.bIsStolen == NewStack.bIsStolen && Stack.OriginalOwnerID == NewStack.OriginalOwnerID)
		{
			Stack.Count += NewStack.Count;
			return;
		}
	}
	Stacks.Add(NewStack);
}

bool UCWWorldSimulation::RemoveItemStack(FName ContainerID, FName ItemID, int32 Quantity)
{
	if (!AuthoritativeState || Quantity <= 0)
	{
		return false;
	}

	FCWItemStackContainer* Container = AuthoritativeState->Containers.Find(ContainerID);
	if (!Container)
	{
		return false;
	}

	// 统计总可用量
	int32 AvailableCount = 0;
	for (const FCWItemStack& Stack : Container->Stacks)
	{
		if (Stack.ItemID == ItemID)
		{
			AvailableCount += Stack.Count;
		}
	}

	if (AvailableCount < Quantity)
	{
		return false; // 库存不足，回滚返回
	}

	// 逆向安全扣减
	int32 RemainingToDeduct = Quantity;
	for (int32 i = Container->Stacks.Num() - 1; i >= 0 && RemainingToDeduct > 0; --i)
	{
		if (Container->Stacks[i].ItemID == ItemID)
		{
			if (Container->Stacks[i].Count <= RemainingToDeduct)
			{
				RemainingToDeduct -= Container->Stacks[i].Count;
				Container->Stacks.RemoveAt(i);
			}
			else
			{
				Container->Stacks[i].Count -= RemainingToDeduct;
				RemainingToDeduct = 0;
			}
		}
	}

	// 广播物品消耗事件 Act.Item.Consumed
	FString PayloadJSON = FString::Printf(TEXT("{\"Item\":\"%s\",\"Qty\":%d,\"Container\":\"%s\"}"),
		*ItemID.ToString(), Quantity, *ContainerID.ToString());
	EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Item.Consumed"), false), ContainerID, ContainerID, PayloadJSON);

	return true;
}

void UCWWorldSimulation::AddGlobalFact(const FCWSemanticEntry& Fact)
{
	if (!AuthoritativeState)
	{
		return;
	}

	AuthoritativeState->GlobalFacts.Add(Fact.EntryID, Fact);
	// 广播因果事实确立事件
	EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Cat.Fact.WorldAction"), false), FName(TEXT("System")), Fact.EntryID, Fact.DisplayName.ToString());
}

void UCWWorldSimulation::SetWorldTruth(FName TruthKey, const FString& Value)
{
	if (!AuthoritativeState || TruthKey.IsNone())
	{
		return;
	}
	AuthoritativeState->WorldTruth.Add(TruthKey, Value);
	UE_LOG(LogCW, Log, TEXT("[WorldTruth] %s = %s"), *TruthKey.ToString(), *Value);
}

namespace
{
	FName InferNPCIDFromLegacyBeliefKey(FName BeliefKey)
	{
		const FString KeyStr = BeliefKey.ToString();
		if (KeyStr.Contains(TEXT(".Vael.")) || KeyStr.Contains(TEXT("Vael")))
		{
			return FName(TEXT("NPC_InquisitorVael"));
		}
		if (KeyStr.Contains(TEXT(".Corvus.")) || KeyStr.Contains(TEXT("Corvus")))
		{
			return FName(TEXT("NPC_AbbotCorvus"));
		}
		if (KeyStr.Contains(TEXT(".Nera.")) || KeyStr.Contains(TEXT("Nera")))
		{
			return FName(TEXT("NPC_ApothecaryNera"));
		}
		if (KeyStr.Contains(TEXT(".Dorn.")) || KeyStr.Contains(TEXT("Dorn")))
		{
			return FName(TEXT("NPC_CaravanMasterDorn"));
		}
		return NAME_None;
	}
}

void UCWWorldSimulation::SetNPCBelief(FName BeliefKey, const FString& Value)
{
	if (!AuthoritativeState || BeliefKey.IsNone())
	{
		return;
	}
	AuthoritativeState->NPCBeliefs.Add(BeliefKey, Value);

	const FName InferredNPC = InferNPCIDFromLegacyBeliefKey(BeliefKey);
	if (!InferredNPC.IsNone())
	{
		FCWBeliefEntry Entry;
		Entry.Key = BeliefKey;
		Entry.Value = Value;
		Entry.Confidence = 1.0f;
		Entry.Source = ECWBeliefSource::PhysicalInspection;
		Entry.LastUpdatedSeqID = AuthoritativeState->NextEventSeqID;
		AuthoritativeState->IsolatedNPCBeliefs.FindOrAdd(InferredNPC).Entries.Add(BeliefKey, Entry);
	}

	const FString Payload = FString::Printf(TEXT("{\"Key\":\"%s\",\"Value\":\"%s\"}"), *BeliefKey.ToString(), *Value);
	EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Belief.Updated"), false), FName(TEXT("System")), BeliefKey, Payload);
}

void UCWWorldSimulation::SetIsolatedNPCBelief(
	FName NPCID,
	FName BeliefKey,
	const FString& Value,
	float Confidence,
	ECWBeliefSource Source,
	FName SourceActorID)
{
	if (!AuthoritativeState || NPCID.IsNone() || BeliefKey.IsNone())
	{
		return;
	}

	FCWBeliefEntry Entry;
	Entry.Key = BeliefKey;
	Entry.Value = Value;
	Entry.Confidence = FMath::Clamp(Confidence, 0.0f, 1.0f);
	Entry.Source = Source;
	Entry.SourceActorID = SourceActorID;
	Entry.LastUpdatedSeqID = AuthoritativeState->NextEventSeqID;

	AuthoritativeState->IsolatedNPCBeliefs.FindOrAdd(NPCID).Entries.Add(BeliefKey, Entry);
	AuthoritativeState->NPCBeliefs.Add(BeliefKey, Value);

	const FString Payload = FString::Printf(
		TEXT("{\"NPC\":\"%s\",\"Key\":\"%s\",\"Value\":\"%s\",\"Conf\":%.2f,\"Source\":%d}"),
		*NPCID.ToString(), *BeliefKey.ToString(), *Value, Entry.Confidence, static_cast<int32>(Source));
	EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Belief.Updated"), false), NPCID, BeliefKey, Payload);
}

void UCWWorldSimulation::ResetWorldState()
{
	if (AuthoritativeState)
	{
		AuthoritativeState->ResetState();
	}
}

void UCWWorldSimulation::SetSaveGameSeed(int64 NewSeed)
{
	if (AuthoritativeState)
	{
		AuthoritativeState->SaveGameSeed = NewSeed;
	}
}

void UCWWorldSimulation::EnsureContainerExists(FName ContainerID)
{
	if (AuthoritativeState && !ContainerID.IsNone())
	{
		AuthoritativeState->Containers.FindOrAdd(ContainerID);
	}
}

void UCWWorldSimulation::ClearContainer(FName ContainerID)
{
	if (AuthoritativeState && !ContainerID.IsNone())
	{
		AuthoritativeState->Containers.FindOrAdd(ContainerID).Stacks.Empty();
	}
}

void UCWWorldSimulation::SetContainerStacks(FName ContainerID, const TArray<FCWItemStack>& InStacks)
{
	if (AuthoritativeState && !ContainerID.IsNone())
	{
		AuthoritativeState->Containers.FindOrAdd(ContainerID).Stacks = InStacks;
	}
}

bool UCWWorldSimulation::TransferAllContainerItems(FName SourceContainerID, FName DestContainerID, bool bClearSource)
{
	if (!AuthoritativeState || SourceContainerID.IsNone() || DestContainerID.IsNone() || SourceContainerID == DestContainerID)
	{
		return false;
	}

	FCWItemStackContainer* SourceCont = AuthoritativeState->Containers.Find(SourceContainerID);
	if (!SourceCont)
	{
		return false;
	}

	FCWItemStackContainer& DestCont = AuthoritativeState->Containers.FindOrAdd(DestContainerID);
	DestCont.Stacks.Append(SourceCont->Stacks);
	if (bClearSource)
	{
		SourceCont->Stacks.Empty();
	}
	return true;
}

void UCWWorldSimulation::MarkEntityDead(FName TargetID)
{
	if (AuthoritativeState && !TargetID.IsNone())
	{
		AuthoritativeState->MarkEntityDead(TargetID);
	}
}

void UCWWorldSimulation::UpsertActorDelta(const FCWActorDeltaRecord& DeltaRecord)
{
	if (!AuthoritativeState || DeltaRecord.ActorPersistentID.IsNone())
	{
		return;
	}
	const int32 FoundIdx = AuthoritativeState->ActorDeltas.IndexOfByPredicate([&](const FCWActorDeltaRecord& R)
	{
		return R.ActorPersistentID == DeltaRecord.ActorPersistentID;
	});
	if (FoundIdx != INDEX_NONE)
	{
		AuthoritativeState->ActorDeltas[FoundIdx] = DeltaRecord;
	}
	else
	{
		AuthoritativeState->ActorDeltas.Add(DeltaRecord);
	}
}

int32 UCWWorldSimulation::ModifyRelation(FName SubjectID, FName TargetID, int32 DeltaOrAbsolute, bool bIsAbsolute)
{
	if (!AuthoritativeState || SubjectID.IsNone() || TargetID.IsNone())
	{
		return 0;
	}

	const FName RelKey = UCWWorldState::MakeRelationKey(SubjectID, TargetID);
	const int32 OldVal = AuthoritativeState->GetRelation(SubjectID, TargetID, 0);
	const int32 NewVal = FMath::Clamp(bIsAbsolute ? DeltaOrAbsolute : (OldVal + DeltaOrAbsolute), -100, 100);
	AuthoritativeState->RelationMatrix.Add(RelKey, NewVal);

	const FString Payload = FString::Printf(TEXT("{\"Subject\":\"%s\",\"Target\":\"%s\",\"Old\":%d,\"New\":%d}"),
		*SubjectID.ToString(), *TargetID.ToString(), OldVal, NewVal);
	EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Relation.Modified"), false), SubjectID, TargetID, Payload);
	return NewVal;
}

bool UCWWorldSimulation::PlantItem(FName SourceContainerID, FName TargetNPCID, FName ItemID, int32 Quantity, FName ActorID, bool bWitnessPresent)
{
	if (!AuthoritativeState || TargetNPCID.IsNone())
	{
		return false;
	}

	const FName TargetPocketID(*FString::Printf(TEXT("Pocket_%s"), *TargetNPCID.ToString()));

	// 先查源物品是否允许被栽赃，以及记录重量价值
	float UnitWeight = 0.2f;
	int32 UnitValue = 10;
	bool bCanPlant = false;
	FName OriginalOwner = NAME_None;
	if (const FCWItemStackContainer* SourceCont = AuthoritativeState->Containers.Find(SourceContainerID))
	{
		for (const FCWItemStack& Stk : SourceCont->Stacks)
		{
			if (Stk.ItemID == ItemID && Stk.Count >= Quantity)
			{
				UnitWeight = Stk.UnitWeight;
				UnitValue = Stk.UnitValue;
				bCanPlant = Stk.bCanPlant;
				OriginalOwner = Stk.OriginalOwnerID;
				break;
			}
		}
	}

	// 若未配置 bCanPlant 且属于标准栽赃物，做显式保护
	if (!bCanPlant)
	{
		const FString IDStr = ItemID.ToString();
		if (IDStr == TEXT("Item_SedativeVial") || IDStr == TEXT("Item_CipherBox") || IDStr == TEXT("Item_BlankDecoyBox") ||
			IDStr == TEXT("Item_CellarLedger") || IDStr == TEXT("Item_AconiteResidue"))
		{
			bCanPlant = true;
		}
	}

	if (!bCanPlant)
	{
		UE_LOG(LogCW, Warning, TEXT("[WorldSimulation::PlantItem] 物品 %s 不支持反向栽赃塞入！"), *ItemID.ToString());
		return false;
	}

	if (!RemoveItemStack(SourceContainerID, ItemID, Quantity))
	{
		return false;
	}

	FCWItemStack PlantedStack(ItemID, Quantity, true, OriginalOwner, UnitWeight, UnitValue, true, true);
	AddItemStack(TargetPocketID, PlantedStack);

	// 写入客观真值标记：Truth.ItemPlanted.<ItemID>.<TargetNPCID>
	const FName TruthKey(*FString::Printf(TEXT("Truth.ItemPlanted.%s.%s"), *ItemID.ToString(), *TargetNPCID.ToString()));
	SetWorldTruth(TruthKey, TEXT("true"));

	if (bWitnessPresent && !ActorID.IsNone())
	{
		AddBounty(ActorID, 50);
	}

	const FString Payload = FString::Printf(TEXT("{\"Item\":\"%s\",\"TargetNPC\":\"%s\",\"Qty\":%d,\"Witness\":%s}"),
		*ItemID.ToString(), *TargetNPCID.ToString(), Quantity, bWitnessPresent ? TEXT("true") : TEXT("false"));
	EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Item.Planted"), false), ActorID, TargetNPCID, Payload);
	return true;
}

bool UCWWorldSimulation::DestroyItemWithTruth(FName ContainerID, FName ItemID, int32 Quantity, FName TruthFlagKey, FName ActorID)
{
	if (!RemoveItemStack(ContainerID, ItemID, Quantity))
	{
		return false;
	}
	if (!TruthFlagKey.IsNone())
	{
		SetWorldTruth(TruthFlagKey, TEXT("true"));
	}
	const FString Payload = FString::Printf(TEXT("{\"Item\":\"%s\",\"Truth\":\"%s\"}"),
		*ItemID.ToString(), *TruthFlagKey.ToString());
	EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Item.Destroyed"), false), ActorID, ItemID, Payload);
	return true;
}

void UCWWorldSimulation::AddBounty(FName EntityID, int32 BountyDelta)
{
	if (!AuthoritativeState)
	{
		return;
	}

	int32& Current = AuthoritativeState->BountyLedger.FindOrAdd(EntityID);
	Current += BountyDelta;
	UE_LOG(LogCW, Log, TEXT("悬赏金额更新 [%s]: 当前 %d (+%d)"), *EntityID.ToString(), Current, BountyDelta);
}

FCWWorldEvent UCWWorldSimulation::EmitEvent(FGameplayTag EventTag, FName InstigatorID, FName TargetID, const FString& PayloadJSON)
{
	FCWWorldEvent Event;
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

	// 多播广播给监听者 (任务子系统、UI 通知、行为树等)
	if (OnWorldEventEmitted.IsBound())
	{
		OnWorldEventEmitted.Broadcast(Event);
	}

	return Event;
}

void UCWWorldSimulation::ClearBounty(FName EntityID)
{
	if (!AuthoritativeState)
	{
		return;
	}

	if (AuthoritativeState->BountyLedger.Contains(EntityID))
	{
		AuthoritativeState->BountyLedger.Remove(EntityID);
		EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Pardoned"), false), EntityID, NAME_None, TEXT("{\"Reason\":\"PaidFine\"}"));
		UE_LOG(LogCW, Log, TEXT("通缉悬赏已赦免撤销 [%s] (Pardoned)."), *EntityID.ToString());
	}
}

bool UCWWorldSimulation::ApplyDamage(FName AttackerID, FName TargetID, float DamageAmount, FGameplayTag DamageTypeTag, bool& bOutKilled)
{
	bOutKilled = false;
	if (!AuthoritativeState || DamageAmount <= 0.0f)
	{
		return false;
	}

	if (AuthoritativeState->IsEntityDead(TargetID))
	{
		return false; // 目标已阵亡，不再重复伤害
	}

	float CurrentHP = AuthoritativeState->GetEntityHealth(TargetID, 100.0f);
	float NewHP = FMath::Max(0.0f, CurrentHP - DamageAmount);
	AuthoritativeState->SetEntityHealth(TargetID, NewHP);

	FString HitPayload = FString::Printf(TEXT("{\"Damage\":%.1f,\"RemainingHP\":%.1f}"), DamageAmount, NewHP);
	EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Combat.Hit"), false), AttackerID, TargetID, HitPayload);

	// 若攻击守卫或平民，触发故意伤害罪行并追加 40 悬赏
	const FString TargetStr = TargetID.ToString();
	if (TargetStr.Contains(TEXT("Guard")) || TargetStr.Contains(TEXT("Citizen")))
	{
		AddBounty(AttackerID, 40);
		EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Assault"), false), AttackerID, TargetID, TEXT("{\"Reason\":\"AssaultOnCitizen\"}"));
	}

	// 生命归零，触发阵亡事件
	if (NewHP <= 0.0f)
	{
		bOutKilled = true;
		AuthoritativeState->MarkEntityDead(TargetID);
		EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Combat.Death"), false), AttackerID, TargetID, TEXT("{\"Status\":\"Killed\"}"));
	}

	return true;
}

void UCWWorldSimulation::SyncEntityHealth(FName TargetID, float NewHealth)
{
	if (!AuthoritativeState || TargetID.IsNone())
	{
		return;
	}

	const float ClampedHP = FMath::Max(0.0f, NewHealth);
	if (ClampedHP > 0.0f)
	{
		AuthoritativeState->DeadEntities.Remove(TargetID);
	}
	AuthoritativeState->SetEntityHealth(TargetID, ClampedHP);
}

bool UCWWorldSimulation::HealEntity(FName TargetID, float HealAmount, float MaxHealth, float& OutNewHealth)
{
	OutNewHealth = 0.0f;
	if (!AuthoritativeState || TargetID.IsNone() || HealAmount <= 0.0f)
	{
		return false;
	}

	if (AuthoritativeState->IsEntityDead(TargetID))
	{
		return false;
	}

	const float SafeMaxHealth = FMath::Max(1.0f, MaxHealth);
	const float CurrentHP = AuthoritativeState->GetEntityHealth(TargetID, SafeMaxHealth);
	OutNewHealth = FMath::Min(SafeMaxHealth, CurrentHP + HealAmount);
	AuthoritativeState->SetEntityHealth(TargetID, OutNewHealth);

	const FString HealPayload = FString::Printf(TEXT("{\"HealAmount\":%.1f,\"NewHP\":%.1f}"), HealAmount, OutNewHealth);
	EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Combat.Heal"), false), TargetID, TargetID, HealPayload);
	return true;
}

bool UCWWorldSimulation::ExportDeltaSave(FString& OutJsonString) const
{
	if (!AuthoritativeState)
	{
		return false;
	}

	TSharedRef<FJsonObject> RootObject = MakeShared<FJsonObject>();
	RootObject->SetNumberField(TEXT("SaveTimestamp"), static_cast<double>(FPlatformTime::Seconds()));
	RootObject->SetStringField(TEXT("SaveGameSeed"), FString::Printf(TEXT("%lld"), AuthoritativeState->SaveGameSeed));
	RootObject->SetNumberField(TEXT("SaveGameSeed_Num"), static_cast<double>(AuthoritativeState->SaveGameSeed));

	// 1. 序列化全图容器 Containers
	TSharedRef<FJsonObject> ContainersObj = MakeShared<FJsonObject>();
	for (const auto& Pair : AuthoritativeState->Containers)
	{
		TArray<TSharedPtr<FJsonValue>> StacksArray;
		for (const FCWItemStack& Stack : Pair.Value.Stacks)
		{
			TSharedRef<FJsonObject> StackObj = MakeShared<FJsonObject>();
			StackObj->SetStringField(TEXT("ItemID"), Stack.ItemID.ToString());
			StackObj->SetNumberField(TEXT("Count"), Stack.Count);
			StackObj->SetBoolField(TEXT("bIsStolen"), Stack.bIsStolen);
			StackObj->SetStringField(TEXT("OriginalOwnerID"), Stack.OriginalOwnerID.ToString());
			StackObj->SetNumberField(TEXT("UnitWeight"), Stack.UnitWeight);
			StackObj->SetNumberField(TEXT("UnitValue"), Stack.UnitValue);
			StackObj->SetBoolField(TEXT("bIsPlanted"), Stack.bIsPlanted);
			StackObj->SetBoolField(TEXT("bCanPlant"), Stack.bCanPlant);
			StacksArray.Add(MakeShared<FJsonValueObject>(StackObj));
		}
		ContainersObj->SetArrayField(Pair.Key.ToString(), StacksArray);
	}
	RootObject->SetObjectField(TEXT("Containers"), ContainersObj);

	// 2. 序列化全域通缉悬赏 BountyLedger
	TSharedRef<FJsonObject> BountyObj = MakeShared<FJsonObject>();
	for (const auto& Pair : AuthoritativeState->BountyLedger)
	{
		BountyObj->SetNumberField(Pair.Key.ToString(), Pair.Value);
	}
	RootObject->SetObjectField(TEXT("BountyLedger"), BountyObj);

	// 3. 序列化 Actor 位姿变动 ActorDeltas
	TArray<TSharedPtr<FJsonValue>> DeltasArray;
	for (const FCWActorDeltaRecord& Rec : AuthoritativeState->ActorDeltas)
	{
		TSharedRef<FJsonObject> RecObj = MakeShared<FJsonObject>();
		RecObj->SetStringField(TEXT("ActorID"), Rec.ActorPersistentID.ToString());
		RecObj->SetBoolField(TEXT("bPickedUp"), Rec.bPickedUp);
		RecObj->SetBoolField(TEXT("bPositionModified"), Rec.bPositionModified);
		RecObj->SetNumberField(TEXT("LocX"), Rec.ModifiedLocation.X);
		RecObj->SetNumberField(TEXT("LocY"), Rec.ModifiedLocation.Y);
		RecObj->SetNumberField(TEXT("LocZ"), Rec.ModifiedLocation.Z);
		RecObj->SetNumberField(TEXT("Pitch"), Rec.ModifiedRotation.Pitch);
		RecObj->SetNumberField(TEXT("Yaw"), Rec.ModifiedRotation.Yaw);
		RecObj->SetNumberField(TEXT("Roll"), Rec.ModifiedRotation.Roll);
		DeltasArray.Add(MakeShared<FJsonValueObject>(RecObj));
	}
	RootObject->SetArrayField(TEXT("ActorDeltas"), DeltasArray);

	// 4. 序列化死亡名单 DeadEntities
	TArray<TSharedPtr<FJsonValue>> DeadArray;
	for (const FName& DeadID : AuthoritativeState->DeadEntities)
	{
		DeadArray.Add(MakeShared<FJsonValueString>(DeadID.ToString()));
	}
	RootObject->SetArrayField(TEXT("DeadEntities"), DeadArray);

	// 5. 序列化世界事实 GlobalFacts (保障任务进度与证据链无损恢复)
	TSharedRef<FJsonObject> FactsObj = MakeShared<FJsonObject>();
	for (const auto& Pair : AuthoritativeState->GlobalFacts)
	{
		TSharedRef<FJsonObject> FactObj = MakeShared<FJsonObject>();
		FactObj->SetStringField(TEXT("EntryID"), Pair.Value.EntryID.ToString());
		FactObj->SetNumberField(TEXT("PayloadType"), static_cast<int32>(Pair.Value.PayloadType));
		FactObj->SetStringField(TEXT("DisplayName"), Pair.Value.DisplayName.ToString());
		FactObj->SetNumberField(TEXT("StackCount"), Pair.Value.StackCount);
		FactObj->SetNumberField(TEXT("LeveragePower"), Pair.Value.LeveragePower);
		FactObj->SetBoolField(TEXT("bConcealed"), Pair.Value.bConcealed);
		FactObj->SetNumberField(TEXT("AuthenticityTag"), static_cast<int32>(Pair.Value.AuthenticityTag));
		FactObj->SetNumberField(TEXT("PayloadForm"), static_cast<int32>(Pair.Value.PayloadForm));
		if (Pair.Value.QuestTag.IsValid())
		{
			FactObj->SetStringField(TEXT("QuestTag"), Pair.Value.QuestTag.ToString());
		}

		// P0-2: 序列化 NativeFuncTags, AtomicTuple, ForgeryFlawTag
		TArray<TSharedPtr<FJsonValue>> NativeTagsArray;
		for (const FGameplayTag& Tag : Pair.Value.NativeFuncTags)
		{
			NativeTagsArray.Add(MakeShared<FJsonValueString>(Tag.ToString()));
		}
		FactObj->SetArrayField(TEXT("NativeFuncTags"), NativeTagsArray);

		if (Pair.Value.ForgeryFlawTag.IsValid())
		{
			FactObj->SetStringField(TEXT("ForgeryFlawTag"), Pair.Value.ForgeryFlawTag.ToString());
		}

		TSharedRef<FJsonObject> TupleObj = MakeShared<FJsonObject>();
		if (Pair.Value.AtomicTuple.CategoryTag.IsValid())
		{
			TupleObj->SetStringField(TEXT("CategoryTag"), Pair.Value.AtomicTuple.CategoryTag.ToString());
		}
		TupleObj->SetStringField(TEXT("SubjectEntityID"), Pair.Value.AtomicTuple.SubjectEntityID.ToString());
		if (Pair.Value.AtomicTuple.ActionOrEffectTag.IsValid())
		{
			TupleObj->SetStringField(TEXT("ActionOrEffectTag"), Pair.Value.AtomicTuple.ActionOrEffectTag.ToString());
		}
		TupleObj->SetStringField(TEXT("ObjectEntityID"), Pair.Value.AtomicTuple.ObjectEntityID.ToString());
		if (Pair.Value.AtomicTuple.StateOrAuthTag.IsValid())
		{
			TupleObj->SetStringField(TEXT("StateOrAuthTag"), Pair.Value.AtomicTuple.StateOrAuthTag.ToString());
		}
		FactObj->SetObjectField(TEXT("AtomicTuple"), TupleObj);

		FactsObj->SetObjectField(Pair.Key.ToString(), FactObj);
	}
	RootObject->SetObjectField(TEXT("GlobalFacts"), FactsObj);

	// 6. 序列化活动实体生命值 EntityHealth
	TSharedRef<FJsonObject> HealthObj = MakeShared<FJsonObject>();
	for (const auto& Pair : AuthoritativeState->EntityHealth)
	{
		HealthObj->SetNumberField(Pair.Key.ToString(), Pair.Value);
	}
	RootObject->SetObjectField(TEXT("EntityHealth"), HealthObj);

	// 7. Step 2: 序列化 WorldTruth, NPCBeliefs, RelationMatrix
	TSharedRef<FJsonObject> TruthObj = MakeShared<FJsonObject>();
	for (const auto& Pair : AuthoritativeState->WorldTruth)
	{
		TruthObj->SetStringField(Pair.Key.ToString(), Pair.Value);
	}
	RootObject->SetObjectField(TEXT("WorldTruth"), TruthObj);

	TSharedRef<FJsonObject> BeliefsObj = MakeShared<FJsonObject>();
	for (const auto& Pair : AuthoritativeState->NPCBeliefs)
	{
		BeliefsObj->SetStringField(Pair.Key.ToString(), Pair.Value);
	}
	RootObject->SetObjectField(TEXT("NPCBeliefs"), BeliefsObj);

	TSharedRef<FJsonObject> RelObj = MakeShared<FJsonObject>();
	for (const auto& Pair : AuthoritativeState->RelationMatrix)
	{
		RelObj->SetNumberField(Pair.Key.ToString(), Pair.Value);
	}
	RootObject->SetObjectField(TEXT("RelationMatrix"), RelObj);

	TSharedRef<FJsonObject> IsolatedObj = MakeShared<FJsonObject>();
	for (const auto& SlicePair : AuthoritativeState->IsolatedNPCBeliefs)
	{
		TArray<TSharedPtr<FJsonValue>> EntriesArr;
		for (const auto& EntryPair : SlicePair.Value.Entries)
		{
			TSharedRef<FJsonObject> EObj = MakeShared<FJsonObject>();
			EObj->SetStringField(TEXT("Key"), EntryPair.Value.Key.ToString());
			EObj->SetStringField(TEXT("Value"), EntryPair.Value.Value);
			EObj->SetNumberField(TEXT("Confidence"), EntryPair.Value.Confidence);
			EObj->SetNumberField(TEXT("Source"), static_cast<int32>(EntryPair.Value.Source));
			EObj->SetStringField(TEXT("SourceActorID"), EntryPair.Value.SourceActorID.ToString());
			EObj->SetNumberField(TEXT("LastUpdatedSeqID"), static_cast<double>(EntryPair.Value.LastUpdatedSeqID));
			EntriesArr.Add(MakeShared<FJsonValueObject>(EObj));
		}
		IsolatedObj->SetArrayField(SlicePair.Key.ToString(), EntriesArr);
	}
	RootObject->SetObjectField(TEXT("IsolatedNPCBeliefs"), IsolatedObj);

	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutJsonString);
	return FJsonSerializer::Serialize(RootObject, Writer);
}

bool UCWWorldSimulation::ImportDeltaSave(const FString& InJsonString)
{
	if (!AuthoritativeState || InJsonString.IsEmpty())
	{
		return false;
	}

	TSharedPtr<FJsonObject> RootObject;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(InJsonString);
	if (!FJsonSerializer::Deserialize(Reader, RootObject) || !RootObject.IsValid())
	{
		return false;
	}

	// P0-1: 还原随机种子 SaveGameSeed (支持字符串无损与历史数值容错)
	FString SeedStr;
	if (RootObject->TryGetStringField(TEXT("SaveGameSeed"), SeedStr))
	{
		AuthoritativeState->SaveGameSeed = FCString::Atoi64(*SeedStr);
	}
	else
	{
		double SeedVal = 0.0;
		if (RootObject->TryGetNumberField(TEXT("SaveGameSeed"), SeedVal) || RootObject->TryGetNumberField(TEXT("SaveGameSeed_Num"), SeedVal))
		{
			AuthoritativeState->SaveGameSeed = static_cast<int64>(SeedVal);
		}
	}

	// P2-2: 事务性恢复——先反序列化至临时局部变量，成功后再原子赋予权威状态，避免半途失败留下半清空世界
	TMap<FName, FCWItemStackContainer> TempContainers;
	TMap<FName, int32> TempBounty;
	TArray<FCWActorDeltaRecord> TempDeltas;
	TSet<FName> TempDead;
	TMap<FName, FCWSemanticEntry> TempFacts;
	TMap<FName, float> TempHealth;

	bool bHasContainers = false;
	bool bHasBounty = false;
	bool bHasDeltas = false;
	bool bHasDead = false;
	bool bHasFacts = false;
	bool bHasHealth = false;

	// 1. 还原 Containers
	const TSharedPtr<FJsonObject>* ContainersObj;
	if (RootObject->TryGetObjectField(TEXT("Containers"), ContainersObj) && ContainersObj && (*ContainersObj).IsValid())
	{
		bHasContainers = true;
		for (const auto& Pair : (*ContainersObj)->Values)
		{
			FName ContainerName(*Pair.Key);
			FCWItemStackContainer& NewContainer = TempContainers.FindOrAdd(ContainerName);
			const TArray<TSharedPtr<FJsonValue>>* StacksArray;
			if (Pair.Value->TryGetArray(StacksArray) && StacksArray)
			{
				for (const TSharedPtr<FJsonValue>& Val : *StacksArray)
				{
					const TSharedPtr<FJsonObject> StackObj = Val->AsObject();
					if (StackObj.IsValid())
					{
						FCWItemStack Stack;
						FString ItemIDStr;
						if (StackObj->TryGetStringField(TEXT("ItemID"), ItemIDStr))
						{
							Stack.ItemID = FName(*ItemIDStr);
						}
						int32 CountVal = 1;
						if (StackObj->TryGetNumberField(TEXT("Count"), CountVal))
						{
							Stack.Count = CountVal;
						}
						bool bStolenVal = false;
						if (StackObj->TryGetBoolField(TEXT("bIsStolen"), bStolenVal))
						{
							Stack.bIsStolen = bStolenVal;
						}
						FString OwnerStr;
						if (StackObj->TryGetStringField(TEXT("OriginalOwnerID"), OwnerStr))
						{
							Stack.OriginalOwnerID = FName(*OwnerStr);
						}
						double WeightVal = 0.0;
						if (StackObj->TryGetNumberField(TEXT("UnitWeight"), WeightVal))
						{
							Stack.UnitWeight = static_cast<float>(WeightVal);
						}
						int32 ValueVal = 0;
						if (StackObj->TryGetNumberField(TEXT("UnitValue"), ValueVal))
						{
							Stack.UnitValue = ValueVal;
						}
						StackObj->TryGetBoolField(TEXT("bIsPlanted"), Stack.bIsPlanted);
						StackObj->TryGetBoolField(TEXT("bCanPlant"), Stack.bCanPlant);
						NewContainer.Stacks.Add(Stack);
					}
				}
			}
		}
	}

	// 2. 还原 BountyLedger
	const TSharedPtr<FJsonObject>* BountyObj;
	if (RootObject->TryGetObjectField(TEXT("BountyLedger"), BountyObj) && BountyObj && (*BountyObj).IsValid())
	{
		bHasBounty = true;
		for (const auto& Pair : (*BountyObj)->Values)
		{
			double BountyNum = 0.0;
			if (Pair.Value.IsValid() && Pair.Value->TryGetNumber(BountyNum))
			{
				TempBounty.Add(FName(*Pair.Key), static_cast<int32>(BountyNum));
			}
		}
	}

	// 3. 还原 ActorDeltas
	const TArray<TSharedPtr<FJsonValue>>* DeltasArray;
	if (RootObject->TryGetArrayField(TEXT("ActorDeltas"), DeltasArray) && DeltasArray)
	{
		bHasDeltas = true;
		for (const auto& Val : *DeltasArray)
		{
			TSharedPtr<FJsonObject> RecObj = Val->AsObject();
			if (RecObj.IsValid())
			{
				FCWActorDeltaRecord Rec;
				FString ActorIDStr;
				if (RecObj->TryGetStringField(TEXT("ActorID"), ActorIDStr))
				{
					Rec.ActorPersistentID = FName(*ActorIDStr);
				}
				RecObj->TryGetBoolField(TEXT("bPickedUp"), Rec.bPickedUp);
				RecObj->TryGetBoolField(TEXT("bPositionModified"), Rec.bPositionModified);
				RecObj->TryGetNumberField(TEXT("LocX"), Rec.ModifiedLocation.X);
				RecObj->TryGetNumberField(TEXT("LocY"), Rec.ModifiedLocation.Y);
				RecObj->TryGetNumberField(TEXT("LocZ"), Rec.ModifiedLocation.Z);
				RecObj->TryGetNumberField(TEXT("Pitch"), Rec.ModifiedRotation.Pitch);
				RecObj->TryGetNumberField(TEXT("Yaw"), Rec.ModifiedRotation.Yaw);
				RecObj->TryGetNumberField(TEXT("Roll"), Rec.ModifiedRotation.Roll);
				TempDeltas.Add(Rec);
			}
		}
	}

	// 4. 还原 DeadEntities
	const TArray<TSharedPtr<FJsonValue>>* DeadArray;
	if (RootObject->TryGetArrayField(TEXT("DeadEntities"), DeadArray) && DeadArray)
	{
		bHasDead = true;
		for (const auto& Val : *DeadArray)
		{
			if (Val.IsValid())
			{
				TempDead.Add(FName(*Val->AsString()));
			}
		}
	}

	// 5. 还原 GlobalFacts (P0-2: 完整恢复 NativeFuncTags, AtomicTuple, ForgeryFlawTag)
	const TSharedPtr<FJsonObject>* FactsObj;
	if (RootObject->TryGetObjectField(TEXT("GlobalFacts"), FactsObj) && FactsObj && (*FactsObj).IsValid())
	{
		bHasFacts = true;
		for (const auto& Pair : (*FactsObj)->Values)
		{
			const TSharedPtr<FJsonObject> FactObj = Pair.Value->AsObject();
			if (FactObj.IsValid())
			{
				FCWSemanticEntry Fact;
				FString EntryIDStr;
				if (FactObj->TryGetStringField(TEXT("EntryID"), EntryIDStr))
				{
					Fact.EntryID = FName(*EntryIDStr);
				}
				else
				{
					Fact.EntryID = FName(*Pair.Key);
				}

				int32 PTypeVal = 0;
				if (FactObj->TryGetNumberField(TEXT("PayloadType"), PTypeVal))
				{
					Fact.PayloadType = static_cast<ECWPayloadType>(PTypeVal);
				}

				FString DispNameStr;
				if (FactObj->TryGetStringField(TEXT("DisplayName"), DispNameStr))
				{
					Fact.DisplayName = FText::FromString(DispNameStr);
				}

				FactObj->TryGetNumberField(TEXT("StackCount"), Fact.StackCount);
				FactObj->TryGetNumberField(TEXT("LeveragePower"), Fact.LeveragePower);
				FactObj->TryGetBoolField(TEXT("bConcealed"), Fact.bConcealed);

				int32 AuthTagVal = 0;
				if (FactObj->TryGetNumberField(TEXT("AuthenticityTag"), AuthTagVal))
				{
					Fact.AuthenticityTag = static_cast<ECWAuthenticityTag>(AuthTagVal);
				}

				int32 PFormVal = 0;
				if (FactObj->TryGetNumberField(TEXT("PayloadForm"), PFormVal))
				{
					Fact.PayloadForm = static_cast<ECWPayloadForm>(PFormVal);
				}

				FString QuestTagStr;
				if (FactObj->TryGetStringField(TEXT("QuestTag"), QuestTagStr) && !QuestTagStr.IsEmpty())
				{
					Fact.QuestTag = FGameplayTag::RequestGameplayTag(FName(*QuestTagStr), false);
				}

				// P0-2: 还原 NativeFuncTags
				const TArray<TSharedPtr<FJsonValue>>* NativeTagsArray;
				if (FactObj->TryGetArrayField(TEXT("NativeFuncTags"), NativeTagsArray) && NativeTagsArray)
				{
					for (const auto& TagVal : *NativeTagsArray)
					{
						if (TagVal.IsValid())
						{
							FString TStr = TagVal->AsString();
							if (!TStr.IsEmpty())
							{
								Fact.NativeFuncTags.AddTag(FGameplayTag::RequestGameplayTag(FName(*TStr), false));
							}
						}
					}
				}

				// P0-2: 还原 ForgeryFlawTag
				FString FlawTagStr;
				if (FactObj->TryGetStringField(TEXT("ForgeryFlawTag"), FlawTagStr) && !FlawTagStr.IsEmpty())
				{
					Fact.ForgeryFlawTag = FGameplayTag::RequestGameplayTag(FName(*FlawTagStr), false);
				}

				// P0-2: 还原 5D AtomicTuple
				const TSharedPtr<FJsonObject>* TupleObj;
				if (FactObj->TryGetObjectField(TEXT("AtomicTuple"), TupleObj) && TupleObj && (*TupleObj).IsValid())
				{
					FString CatStr, SubStr, ActStr, ObjStr, StateStr;
					if ((*TupleObj)->TryGetStringField(TEXT("CategoryTag"), CatStr) && !CatStr.IsEmpty())
					{
						Fact.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag(FName(*CatStr), false);
					}
					if ((*TupleObj)->TryGetStringField(TEXT("SubjectEntityID"), SubStr))
					{
						Fact.AtomicTuple.SubjectEntityID = FName(*SubStr);
					}
					if ((*TupleObj)->TryGetStringField(TEXT("ActionOrEffectTag"), ActStr) && !ActStr.IsEmpty())
					{
						Fact.AtomicTuple.ActionOrEffectTag = FGameplayTag::RequestGameplayTag(FName(*ActStr), false);
					}
					if ((*TupleObj)->TryGetStringField(TEXT("ObjectEntityID"), ObjStr))
					{
						Fact.AtomicTuple.ObjectEntityID = FName(*ObjStr);
					}
					if ((*TupleObj)->TryGetStringField(TEXT("StateOrAuthTag"), StateStr) && !StateStr.IsEmpty())
					{
						Fact.AtomicTuple.StateOrAuthTag = FGameplayTag::RequestGameplayTag(FName(*StateStr), false);
					}
				}

				TempFacts.Add(Fact.EntryID, Fact);
			}
		}
	}

	// 6. 还原 EntityHealth
	const TSharedPtr<FJsonObject>* HealthObj;
	if (RootObject->TryGetObjectField(TEXT("EntityHealth"), HealthObj) && HealthObj && (*HealthObj).IsValid())
	{
		bHasHealth = true;
		for (const auto& Pair : (*HealthObj)->Values)
		{
			double HealthVal = 100.0;
			if (Pair.Value.IsValid() && Pair.Value->TryGetNumber(HealthVal))
			{
				TempHealth.Add(FName(*Pair.Key), static_cast<float>(HealthVal));
			}
		}
	}

	// 7. Step 2: 还原 WorldTruth, NPCBeliefs, RelationMatrix
	TMap<FName, FString> TempTruth;
	TMap<FName, FString> TempBeliefs;
	TMap<FName, int32> TempRelations;
	bool bHasTruth = false;
	bool bHasBeliefs = false;
	bool bHasRelations = false;

	const TSharedPtr<FJsonObject>* TruthObj;
	if (RootObject->TryGetObjectField(TEXT("WorldTruth"), TruthObj) && TruthObj && (*TruthObj).IsValid())
	{
		bHasTruth = true;
		for (const auto& Pair : (*TruthObj)->Values)
		{
			if (Pair.Value.IsValid())
			{
				TempTruth.Add(FName(*Pair.Key), Pair.Value->AsString());
			}
		}
	}
	const TSharedPtr<FJsonObject>* BeliefsObj;
	if (RootObject->TryGetObjectField(TEXT("NPCBeliefs"), BeliefsObj) && BeliefsObj && (*BeliefsObj).IsValid())
	{
		bHasBeliefs = true;
		for (const auto& Pair : (*BeliefsObj)->Values)
		{
			if (Pair.Value.IsValid())
			{
				TempBeliefs.Add(FName(*Pair.Key), Pair.Value->AsString());
			}
		}
	}
	const TSharedPtr<FJsonObject>* RelObj;
	if (RootObject->TryGetObjectField(TEXT("RelationMatrix"), RelObj) && RelObj && (*RelObj).IsValid())
	{
		bHasRelations = true;
		for (const auto& Pair : (*RelObj)->Values)
		{
			double RelNum = 0.0;
			if (Pair.Value.IsValid() && Pair.Value->TryGetNumber(RelNum))
			{
				TempRelations.Add(FName(*Pair.Key), static_cast<int32>(RelNum));
			}
		}
	}

	TMap<FName, FCWBeliefSlice> TempIsolatedBeliefs;
	bool bHasIsolatedBeliefs = false;
	const TSharedPtr<FJsonObject>* IsolatedJsonObj;
	if (RootObject->TryGetObjectField(TEXT("IsolatedNPCBeliefs"), IsolatedJsonObj) && IsolatedJsonObj && (*IsolatedJsonObj).IsValid())
	{
		bHasIsolatedBeliefs = true;
		for (const auto& SlicePair : (*IsolatedJsonObj)->Values)
		{
			if (!SlicePair.Value.IsValid())
			{
				continue;
			}
			const TArray<TSharedPtr<FJsonValue>>* EntriesArr = nullptr;
			if (SlicePair.Value->TryGetArray(EntriesArr) && EntriesArr)
			{
				FCWBeliefSlice Slice;
				for (const TSharedPtr<FJsonValue>& Val : *EntriesArr)
				{
					TSharedPtr<FJsonObject> EObj = Val->AsObject();
					if (!EObj.IsValid())
					{
						continue;
					}
					FCWBeliefEntry Entry;
					FString KeyStr, SrcActorStr;
					if (EObj->TryGetStringField(TEXT("Key"), KeyStr))
					{
						Entry.Key = FName(*KeyStr);
					}
					EObj->TryGetStringField(TEXT("Value"), Entry.Value);
					double ConfVal = 1.0;
					if (EObj->TryGetNumberField(TEXT("Confidence"), ConfVal))
					{
						Entry.Confidence = static_cast<float>(ConfVal);
					}
					int32 SrcInt = 0;
					if (EObj->TryGetNumberField(TEXT("Source"), SrcInt))
					{
						Entry.Source = static_cast<ECWBeliefSource>(SrcInt);
					}
					if (EObj->TryGetStringField(TEXT("SourceActorID"), SrcActorStr))
					{
						Entry.SourceActorID = FName(*SrcActorStr);
					}
					double SeqNum = 0.0;
					if (EObj->TryGetNumberField(TEXT("LastUpdatedSeqID"), SeqNum))
					{
						Entry.LastUpdatedSeqID = static_cast<int64>(SeqNum);
					}
					if (!Entry.Key.IsNone())
					{
						Slice.Entries.Add(Entry.Key, Entry);
					}
				}
				TempIsolatedBeliefs.Add(FName(*SlicePair.Key), MoveTemp(Slice));
			}
		}
	}

	// P2-2: 全部解析成功，安全应用至 AuthoritativeState
	if (bHasContainers)
	{
		AuthoritativeState->Containers = MoveTemp(TempContainers);
	}
	if (bHasBounty)
	{
		AuthoritativeState->BountyLedger = MoveTemp(TempBounty);
	}
	if (bHasDeltas)
	{
		AuthoritativeState->ActorDeltas = MoveTemp(TempDeltas);
	}
	if (bHasDead)
	{
		AuthoritativeState->DeadEntities = MoveTemp(TempDead);
	}
	if (bHasFacts)
	{
		AuthoritativeState->GlobalFacts = MoveTemp(TempFacts);
	}
	if (bHasHealth)
	{
		AuthoritativeState->EntityHealth = MoveTemp(TempHealth);
	}
	if (bHasTruth)
	{
		AuthoritativeState->WorldTruth = MoveTemp(TempTruth);
	}
	if (bHasBeliefs)
	{
		AuthoritativeState->NPCBeliefs = MoveTemp(TempBeliefs);
	}
	if (bHasRelations)
	{
		AuthoritativeState->RelationMatrix = MoveTemp(TempRelations);
	}
	if (bHasIsolatedBeliefs)
	{
		AuthoritativeState->IsolatedNPCBeliefs = MoveTemp(TempIsolatedBeliefs);
	}

	// 广播读档恢复事件 Act.Save.Restored
	EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Save.Restored"), false), FName(TEXT("System")), NAME_None, TEXT("{\"Status\":\"Success\"}"));
	return true;
}
