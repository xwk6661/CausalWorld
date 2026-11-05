// Copyright AIWorld Project. All Rights Reserved.

#include "WorldSimulation.h"
#include "WorldState.h"
#include "ActionValidator.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Dom/JsonObject.h"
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

	// Check Theft: taking items owned by someone else
	bool bNowStolen = bWasStolenInSource;
	if (ActorID != NAME_None && OriginalOwner != NAME_None && ActorID != OriginalOwner)
	{
		bNowStolen = true;
		if (bWitnessPresent)
		{
			// Add Crime Event & Bounty
			AddBounty(ActorID, 50);
			EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Theft")), ActorID, SourceContainerID, TEXT("{\"Reason\":\"TheftWitnessed\"}"));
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
		UE_LOG(LogAIWorld, Log, TEXT("Bounty cleared for %s (Pardoned)."), *EntityID.ToString());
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
		return false;
	}

	float CurrentHP = AuthoritativeState->GetEntityHealth(TargetID, 100.0f);
	float NewHP = FMath::Max(0.0f, CurrentHP - DamageAmount);
	AuthoritativeState->SetEntityHealth(TargetID, NewHP);

	FString HitPayload = FString::Printf(TEXT("{\"Damage\":%.1f,\"RemainingHP\":%.1f}"), DamageAmount, NewHP);
	EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Combat.Hit"), false), AttackerID, TargetID, HitPayload);

	// Assault on lawful guard or citizen adds crime bounty
	const FString TargetStr = TargetID.ToString();
	if (TargetStr.Contains(TEXT("Guard")) || TargetStr.Contains(TEXT("Citizen")))
	{
		AddBounty(AttackerID, 40);
		EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Assault"), false), AttackerID, TargetID, TEXT("{\"Reason\":\"AssaultOnCitizen\"}"));
	}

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

	// Containers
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

	// BountyLedger
	TSharedRef<FJsonObject> BountyObj = MakeShared<FJsonObject>();
	for (const auto& Pair : AuthoritativeState->BountyLedger)
	{
		BountyObj->SetNumberField(Pair.Key.ToString(), Pair.Value);
	}
	RootObject->SetObjectField(TEXT("BountyLedger"), BountyObj);

	// ActorDeltas (Player & World Actor locations/rotations)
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

	// DeadEntities
	TArray<TSharedPtr<FJsonValue>> DeadArray;
	for (const FName& DeadID : AuthoritativeState->DeadEntities)
	{
		DeadArray.Add(MakeShared<FJsonValueString>(DeadID.ToString()));
	}
	RootObject->SetArrayField(TEXT("DeadEntities"), DeadArray);

	// GlobalFacts (Preserve world quest milestones and facts)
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

	// EntityHealth (Preserve living entity dynamic health)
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

	// Restore Containers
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

	// Restore BountyLedger
	const TSharedPtr<FJsonObject>* BountyObj;
	if (RootObject->TryGetObjectField(TEXT("BountyLedger"), BountyObj))
	{
		AuthoritativeState->BountyLedger.Empty();
		for (const auto& Pair : (*BountyObj)->Values)
		{
			AuthoritativeState->BountyLedger.Add(FName(*Pair.Key), static_cast<int32>(Pair.Value->AsNumber()));
		}
	}

	// Restore ActorDeltas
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

	// Restore DeadEntities
	const TArray<TSharedPtr<FJsonValue>>* DeadArray;
	if (RootObject->TryGetArrayField(TEXT("DeadEntities"), DeadArray))
	{
		AuthoritativeState->DeadEntities.Empty();
		for (const auto& Val : *DeadArray)
		{
			AuthoritativeState->DeadEntities.Add(FName(*Val->AsString()));
		}
	}

	// Restore GlobalFacts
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

	// Restore EntityHealth
	const TSharedPtr<FJsonObject>* HealthObj;
	if (RootObject->TryGetObjectField(TEXT("EntityHealth"), HealthObj))
	{
		AuthoritativeState->EntityHealth.Empty();
		for (const auto& Pair : (*HealthObj)->Values)
		{
			AuthoritativeState->EntityHealth.Add(FName(*Pair.Key), static_cast<float>(Pair.Value->AsNumber()));
		}
	}

	EmitEvent(FGameplayTag::RequestGameplayTag(TEXT("Act.Save.Restored"), false), FName(TEXT("System")), NAME_None, TEXT("{\"Status\":\"Success\"}"));
	return true;
}
