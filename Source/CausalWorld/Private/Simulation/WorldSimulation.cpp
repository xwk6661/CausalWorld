// Copyright CausalWorld Project. All Rights Reserved.

#include "WorldSimulation.h"
#include "WorldState.h"
#include "ActionValidator.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Dom/JsonObject.h"
#include "Framework/CWLog.h"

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
		UE_LOG(LogCW, Error, TEXT("WorldSimulation::MoveItem: AuthoritativeState 为空，事务中止！"));
		return false;
	}

	// 1. 行为合法性前置拦截校验 (ActionValidator)
	FString Reason;
	if (!UActionValidator::ValidateMoveItem(AuthoritativeState, SourceContainerID, DestContainerID, ItemID, Quantity, Reason))
	{
		UE_LOG(LogCW, Warning, TEXT("WorldSimulation::MoveItem 事务被拦截: %s"), *Reason);
		return false;
	}

	// 2. 从源容器安全扣减 (逆向遍历扣除堆叠)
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

	// 3. 盗窃行为判定：拿取他人所有权财物且操作者不是合法原主
	bool bNowStolen = bWasStolenInSource;
	if (ActorID != NAME_None && OriginalOwner != NAME_None && ActorID != OriginalOwner)
	{
		bNowStolen = true;
		if (bWitnessPresent)
		{
			// 存在目击者或守卫视线直视，原子追加 50 悬赏金币并广播盗窃罪行
			AddBounty(ActorID, 50);
			EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Theft")), ActorID, SourceContainerID, TEXT("{\"Reason\":\"TheftWitnessed\"}"));
		}
	}

	// 4. 向目标容器注入物品 (属性完全一致则合并堆叠，否则新增堆叠)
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

	// 5. 向全局发射不可变物品转移事件 Act.Item.Transferred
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
		// 物品ID、红标状态与所有者均匹配时直接累加数量
		if (Stack.ItemID == NewStack.ItemID && Stack.bIsStolen == NewStack.bIsStolen && Stack.OriginalOwnerID == NewStack.OriginalOwnerID)
		{
			Stack.Count += NewStack.Count;
			return;
		}
	}
	Stacks.Add(NewStack);
}

bool UWorldSimulation::RemoveItemStack(FName ContainerID, FName ItemID, int32 Quantity)
{
	if (!AuthoritativeState || Quantity <= 0)
	{
		return false;
	}

	FItemStackContainer* Container = AuthoritativeState->Containers.Find(ContainerID);
	if (!Container)
	{
		return false;
	}

	// 统计总可用量
	int32 AvailableCount = 0;
	for (const FItemStack& Stack : Container->Stacks)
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

void UWorldSimulation::AddGlobalFact(const FSemanticEntry& Fact)
{
	if (!AuthoritativeState)
	{
		return;
	}

	AuthoritativeState->GlobalFacts.Add(Fact.EntryID, Fact);
	// 广播因果事实确立事件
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
	UE_LOG(LogCW, Log, TEXT("悬赏金额更新 [%s]: 当前 %d (+%d)"), *EntityID.ToString(), Current, BountyDelta);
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

	// 多播广播给监听者 (任务子系统、UI 通知、行为树等)
	if (OnWorldEventEmitted.IsBound())
	{
		OnWorldEventEmitted.Broadcast(Event);
	}

	return Event;
}

void UWorldSimulation::ClearBounty(FName EntityID)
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

bool UWorldSimulation::ApplyDamage(FName AttackerID, FName TargetID, float DamageAmount, FGameplayTag DamageTypeTag, bool& bOutKilled)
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

bool UWorldSimulation::ExportDeltaSave(FString& OutJsonString) const
{
	if (!AuthoritativeState)
	{
		return false;
	}

	TSharedRef<FJsonObject> RootObject = MakeShared<FJsonObject>();
	RootObject->SetNumberField(TEXT("SaveTimestamp"), static_cast<double>(FPlatformTime::Seconds()));
	RootObject->SetNumberField(TEXT("SaveGameSeed"), static_cast<double>(AuthoritativeState->SaveGameSeed));

	// 1. 序列化全图容器 Containers
	TSharedRef<FJsonObject> ContainersObj = MakeShared<FJsonObject>();
	for (const auto& Pair : AuthoritativeState->Containers)
	{
		TArray<TSharedPtr<FJsonValue>> StacksArray;
		for (const FItemStack& Stack : Pair.Value.Stacks)
		{
			TSharedRef<FJsonObject> StackObj = MakeShared<FJsonObject>();
			StackObj->SetStringField(TEXT("ItemID"), Stack.ItemID.ToString());
			StackObj->SetNumberField(TEXT("Count"), Stack.Count);
			StackObj->SetBoolField(TEXT("bIsStolen"), Stack.bIsStolen);
			StackObj->SetStringField(TEXT("OriginalOwnerID"), Stack.OriginalOwnerID.ToString());
			StackObj->SetNumberField(TEXT("UnitWeight"), Stack.UnitWeight);
			StackObj->SetNumberField(TEXT("UnitValue"), Stack.UnitValue);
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
	for (const FActorDeltaRecord& Rec : AuthoritativeState->ActorDeltas)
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

	// 5. 序列化世界事实 GlobalFacts (保障任务进度无损恢复)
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

	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutJsonString);
	return FJsonSerializer::Serialize(RootObject, Writer);
}

bool UWorldSimulation::ImportDeltaSave(const FString& InJsonString)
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

	// 1. 还原 Containers
	const TSharedPtr<FJsonObject>* ContainersObj;
	if (RootObject->TryGetObjectField(TEXT("Containers"), ContainersObj))
	{
		AuthoritativeState->Containers.Empty();
		for (const auto& Pair : (*ContainersObj)->Values)
		{
			FName ContainerName(*Pair.Key);
			FItemStackContainer& NewContainer = AuthoritativeState->Containers.FindOrAdd(ContainerName);
			const TArray<TSharedPtr<FJsonValue>>* StacksArray;
			if (Pair.Value->TryGetArray(StacksArray))
			{
				for (const TSharedPtr<FJsonValue>& Val : *StacksArray)
				{
					const TSharedPtr<FJsonObject> StackObj = Val->AsObject();
					if (StackObj.IsValid())
					{
						FItemStack Stack;
						Stack.ItemID = FName(*StackObj->GetStringField(TEXT("ItemID")));
						Stack.Count = StackObj->GetIntegerField(TEXT("Count"));
						Stack.bIsStolen = StackObj->GetBoolField(TEXT("bIsStolen"));
						Stack.OriginalOwnerID = FName(*StackObj->GetStringField(TEXT("OriginalOwnerID")));
						if (StackObj->HasField(TEXT("UnitWeight")))
						{
							Stack.UnitWeight = StackObj->GetNumberField(TEXT("UnitWeight"));
						}
						if (StackObj->HasField(TEXT("UnitValue")))
						{
							Stack.UnitValue = StackObj->GetIntegerField(TEXT("UnitValue"));
						}
						NewContainer.Stacks.Add(Stack);
					}
				}
			}
		}
	}

	// 2. 还原 BountyLedger
	const TSharedPtr<FJsonObject>* BountyObj;
	if (RootObject->TryGetObjectField(TEXT("BountyLedger"), BountyObj))
	{
		AuthoritativeState->BountyLedger.Empty();
		for (const auto& Pair : (*BountyObj)->Values)
		{
			AuthoritativeState->BountyLedger.Add(FName(*Pair.Key), static_cast<int32>(Pair.Value->AsNumber()));
		}
	}

	// 3. 还原 ActorDeltas
	const TArray<TSharedPtr<FJsonValue>>* DeltasArray;
	if (RootObject->TryGetArrayField(TEXT("ActorDeltas"), DeltasArray))
	{
		AuthoritativeState->ActorDeltas.Empty();
		for (const auto& Val : *DeltasArray)
		{
			TSharedPtr<FJsonObject> RecObj = Val->AsObject();
			if (RecObj.IsValid())
			{
				FActorDeltaRecord Rec;
				Rec.ActorPersistentID = FName(*RecObj->GetStringField(TEXT("ActorID")));
				Rec.bPickedUp = RecObj->GetBoolField(TEXT("bPickedUp"));
				Rec.bPositionModified = RecObj->GetBoolField(TEXT("bPositionModified"));
				Rec.ModifiedLocation.X = RecObj->GetNumberField(TEXT("LocX"));
				Rec.ModifiedLocation.Y = RecObj->GetNumberField(TEXT("LocY"));
				Rec.ModifiedLocation.Z = RecObj->GetNumberField(TEXT("LocZ"));
				Rec.ModifiedRotation.Pitch = RecObj->GetNumberField(TEXT("Pitch"));
				Rec.ModifiedRotation.Yaw = RecObj->GetNumberField(TEXT("Yaw"));
				Rec.ModifiedRotation.Roll = RecObj->GetNumberField(TEXT("Roll"));
				AuthoritativeState->ActorDeltas.Add(Rec);
			}
		}
	}

	// 4. 还原 DeadEntities
	const TArray<TSharedPtr<FJsonValue>>* DeadArray;
	if (RootObject->TryGetArrayField(TEXT("DeadEntities"), DeadArray))
	{
		AuthoritativeState->DeadEntities.Empty();
		for (const auto& Val : *DeadArray)
		{
			AuthoritativeState->DeadEntities.Add(FName(*Val->AsString()));
		}
	}

	// 5. 还原 GlobalFacts
	const TSharedPtr<FJsonObject>* FactsObj;
	if (RootObject->TryGetObjectField(TEXT("GlobalFacts"), FactsObj))
	{
		AuthoritativeState->GlobalFacts.Empty();
		for (const auto& Pair : (*FactsObj)->Values)
		{
			const TSharedPtr<FJsonObject> FactObj = Pair.Value->AsObject();
			if (FactObj.IsValid())
			{
				FSemanticEntry Fact;
				Fact.EntryID = FName(*FactObj->GetStringField(TEXT("EntryID")));
				Fact.PayloadType = static_cast<EPayloadType>(FactObj->GetIntegerField(TEXT("PayloadType")));
				Fact.DisplayName = FText::FromString(FactObj->GetStringField(TEXT("DisplayName")));
				Fact.StackCount = FactObj->GetIntegerField(TEXT("StackCount"));
				Fact.LeveragePower = FactObj->GetIntegerField(TEXT("LeveragePower"));
				Fact.bConcealed = FactObj->GetBoolField(TEXT("bConcealed"));
				Fact.AuthenticityTag = static_cast<EAuthenticityTag>(FactObj->GetIntegerField(TEXT("AuthenticityTag")));
				Fact.PayloadForm = static_cast<EPayloadForm>(FactObj->GetIntegerField(TEXT("PayloadForm")));
				if (FactObj->HasField(TEXT("QuestTag")))
				{
					Fact.QuestTag = FGameplayTag::RequestGameplayTag(FName(*FactObj->GetStringField(TEXT("QuestTag"))), false);
				}
				AuthoritativeState->GlobalFacts.Add(Fact.EntryID, Fact);
			}
		}
	}

	// 6. 还原 EntityHealth
	const TSharedPtr<FJsonObject>* HealthObj;
	if (RootObject->TryGetObjectField(TEXT("EntityHealth"), HealthObj))
	{
		AuthoritativeState->EntityHealth.Empty();
		for (const auto& Pair : (*HealthObj)->Values)
		{
			AuthoritativeState->EntityHealth.Add(FName(*Pair.Key), static_cast<float>(Pair.Value->AsNumber()));
		}
	}

	// 广播读档恢复事件 Act.Save.Restored
	EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Save.Restored"), false), FName(TEXT("System")), NAME_None, TEXT("{\"Status\":\"Success\"}"));
	return true;
}
