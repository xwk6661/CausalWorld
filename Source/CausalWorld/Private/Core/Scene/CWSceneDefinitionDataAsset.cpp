// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/Scene/CWSceneDefinitionDataAsset.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Core/CWLog.h"

namespace CWSceneDefJson
{
	static FVector ReadVector(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, const FVector& Fallback)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Obj.IsValid() || !Obj->TryGetArrayField(Key, Arr) || !Arr || Arr->Num() < 3)
		{
			return Fallback;
		}
		return FVector((*Arr)[0]->AsNumber(), (*Arr)[1]->AsNumber(), (*Arr)[2]->AsNumber());
	}

	static FVector2D ReadVector2D(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, const FVector2D& Fallback)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Obj.IsValid() || !Obj->TryGetArrayField(Key, Arr) || !Arr || Arr->Num() < 2)
		{
			return Fallback;
		}
		return FVector2D((*Arr)[0]->AsNumber(), (*Arr)[1]->AsNumber());
	}

	static FString ReadString(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, const FString& Fallback = FString())
	{
		FString Value;
		if (Obj.IsValid() && Obj->TryGetStringField(Key, Value))
		{
			return Value;
		}
		return Fallback;
	}

	static bool ReadBool(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, bool bFallback)
	{
		bool bValue = bFallback;
		if (Obj.IsValid() && Obj->TryGetBoolField(Key, bValue))
		{
			return bValue;
		}
		return bFallback;
	}

	static int32 ReadInt(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, int32 Fallback)
	{
		int32 Value = Fallback;
		if (Obj.IsValid() && Obj->TryGetNumberField(Key, Value))
		{
			return Value;
		}
		return Fallback;
	}

	static float ReadFloat(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, float Fallback)
	{
		double Value = Fallback;
		if (Obj.IsValid() && Obj->TryGetNumberField(Key, Value))
		{
			return static_cast<float>(Value);
		}
		return Fallback;
	}

	static ECWInteractableType ReadInteractableType(const FString& Raw)
	{
		if (Raw.Equals(TEXT("Chest"), ESearchCase::IgnoreCase))      { return ECWInteractableType::Chest; }
		if (Raw.Equals(TEXT("NoticeBoard"), ESearchCase::IgnoreCase)) { return ECWInteractableType::NoticeBoard; }
		if (Raw.Equals(TEXT("Gate"), ESearchCase::IgnoreCase))       { return ECWInteractableType::Gate; }
		if (Raw.Equals(TEXT("Fireplace"), ESearchCase::IgnoreCase))  { return ECWInteractableType::Fireplace; }
		if (Raw.Equals(TEXT("Corpse"), ESearchCase::IgnoreCase))     { return ECWInteractableType::Corpse; }
		if (Raw.Equals(TEXT("WoodDoor"), ESearchCase::IgnoreCase))   { return ECWInteractableType::WoodDoor; }
		if (Raw.Equals(TEXT("VentHatch"), ESearchCase::IgnoreCase))  { return ECWInteractableType::VentHatch; }
		return ECWInteractableType::Generic;
	}

	static void ReadItem(const TSharedPtr<FJsonObject>& Obj, FCWSceneItemSpec& OutItem)
	{
		OutItem.ItemID = FName(*ReadString(Obj, TEXT("ItemID")));
		OutItem.Count = ReadInt(Obj, TEXT("Count"), 1);
		OutItem.UnitWeight = ReadFloat(Obj, TEXT("Weight"), 0.1f);
		OutItem.UnitValue = ReadInt(Obj, TEXT("Value"), 10);
		OutItem.bStolen = ReadBool(Obj, TEXT("bStolen"), false);
		OutItem.bCanPlant = ReadBool(Obj, TEXT("bCanPlant"), true);
	}

	static TArray<FName> ReadNameArray(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key)
	{
		TArray<FName> Result;
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (Obj.IsValid() && Obj->TryGetArrayField(Key, Arr) && Arr)
		{
			for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				if (V.IsValid())
				{
					Result.Add(FName(*V->AsString()));
				}
			}
		}
		return Result;
	}
}

UCWSceneDefinitionDataAsset* UCWSceneDefinitionDataAsset::LoadFromJsonFile(UObject* Outer, const FString& RelativePath, FString& OutError)
{
	OutError.Reset();

	const FString FullPath = FPaths::ProjectContentDir() / RelativePath;
	FString RawJson;
	if (!FFileHelper::LoadFileToString(RawJson, *FullPath))
	{
		OutError = FString::Printf(TEXT("场景定义文件不存在或无法读取: %s"), *FullPath);
		return nullptr;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(RawJson);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		OutError = FString::Printf(TEXT("场景定义 JSON 解析失败: %s"), *FullPath);
		return nullptr;
	}

	UCWSceneDefinitionDataAsset* Def = NewObject<UCWSceneDefinitionDataAsset>(Outer ? Outer : GetTransientPackage());
	Def->SceneName = CWSceneDefJson::ReadString(Root, TEXT("SceneName"), FString(TEXT("UnnamedScene")));

	const TSharedPtr<FJsonObject>* PlayerStartObj = nullptr;
	if (Root->TryGetObjectField(TEXT("PlayerStart"), PlayerStartObj) && PlayerStartObj)
	{
		Def->PlayerStartLocation = CWSceneDefJson::ReadVector(*PlayerStartObj, TEXT("Location"), Def->PlayerStartLocation);
		Def->PlayerStartYaw = CWSceneDefJson::ReadFloat(*PlayerStartObj, TEXT("Yaw"), Def->PlayerStartYaw);
	}

	const TSharedPtr<FJsonObject>* GroundObj = nullptr;
	if (Root->TryGetObjectField(TEXT("Ground"), GroundObj) && GroundObj)
	{
		Def->GroundCenter = CWSceneDefJson::ReadVector(*GroundObj, TEXT("Center"), Def->GroundCenter);
		Def->GroundExtent = CWSceneDefJson::ReadVector2D(*GroundObj, TEXT("Extent"), Def->GroundExtent);
	}

	Def->StartingCoins = CWSceneDefJson::ReadInt(Root, TEXT("StartingCoins"), Def->StartingCoins);
	Def->CrisisSeconds = CWSceneDefJson::ReadFloat(Root, TEXT("CrisisSeconds"), Def->CrisisSeconds);

	const TSharedPtr<FJsonObject>* TruthObj = nullptr;
	if (Root->TryGetObjectField(TEXT("WorldTruth"), TruthObj) && TruthObj)
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*TruthObj)->Values)
		{
			Def->WorldTruthSeeds.Add(FName(*Pair.Key), Pair.Value.IsValid() ? Pair.Value->AsString() : FString());
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* NPCSpecs = nullptr;
	if (Root->TryGetArrayField(TEXT("NPCs"), NPCSpecs) && NPCSpecs)
	{
		for (const TSharedPtr<FJsonValue>& Value : *NPCSpecs)
		{
			const TSharedPtr<FJsonObject> Obj = Value.IsValid() ? Value->AsObject() : nullptr;
			if (!Obj.IsValid())
			{
				continue;
			}
			FCWSceneNPCSpec Spec;
			Spec.NPCID = FName(*CWSceneDefJson::ReadString(Obj, TEXT("NPCID")));
			Spec.DisplayName = FText::FromString(CWSceneDefJson::ReadString(Obj, TEXT("DisplayName")));
			Spec.FactionTag = FName(*CWSceneDefJson::ReadString(Obj, TEXT("Faction"), TEXT("Faction.Civilian")));
			Spec.Location = CWSceneDefJson::ReadVector(Obj, TEXT("Location"), FVector::ZeroVector);
			Spec.Yaw = CWSceneDefJson::ReadFloat(Obj, TEXT("Yaw"), 0.0f);
			Spec.DialogueScript = CWSceneDefJson::ReadString(Obj, TEXT("DialogueScript"));
			Spec.AllowedVerbs = CWSceneDefJson::ReadNameArray(Obj, TEXT("AllowedVerbs"));
			Spec.ValidTargets = CWSceneDefJson::ReadNameArray(Obj, TEXT("ValidTargets"));

			const TSharedPtr<FJsonObject>* BeliefsObj = nullptr;
			if (Obj->TryGetObjectField(TEXT("InitialBeliefs"), BeliefsObj) && BeliefsObj)
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*BeliefsObj)->Values)
				{
					Spec.InitialBeliefs.Add(FName(*Pair.Key), Pair.Value.IsValid() ? Pair.Value->AsString() : FString());
				}
			}

			const TArray<TSharedPtr<FJsonValue>>* PocketArr = nullptr;
			if (Obj->TryGetArrayField(TEXT("PocketItems"), PocketArr) && PocketArr)
			{
				for (const TSharedPtr<FJsonValue>& ItemValue : *PocketArr)
				{
					if (ItemValue.IsValid() && ItemValue->AsObject().IsValid())
					{
						FCWSceneItemSpec Item;
						CWSceneDefJson::ReadItem(ItemValue->AsObject(), Item);
						Spec.PocketItems.Add(Item);
					}
				}
			}
			Def->NPCs.Add(Spec);
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* PropSpecs = nullptr;
	if (Root->TryGetArrayField(TEXT("Props"), PropSpecs) && PropSpecs)
	{
		for (const TSharedPtr<FJsonValue>& Value : *PropSpecs)
		{
			const TSharedPtr<FJsonObject> Obj = Value.IsValid() ? Value->AsObject() : nullptr;
			if (!Obj.IsValid())
			{
				continue;
			}
			FCWScenePropSpec Spec;
			Spec.PropID = FName(*CWSceneDefJson::ReadString(Obj, TEXT("PropID")));
			Spec.Type = CWSceneDefJson::ReadInteractableType(CWSceneDefJson::ReadString(Obj, TEXT("Type"), TEXT("Chest")));
			Spec.DisplayName = FText::FromString(CWSceneDefJson::ReadString(Obj, TEXT("DisplayName")));
			Spec.InteractVerb = FText::FromString(CWSceneDefJson::ReadString(Obj, TEXT("InteractVerb")));
			Spec.Location = CWSceneDefJson::ReadVector(Obj, TEXT("Location"), FVector::ZeroVector);
			Spec.Yaw = CWSceneDefJson::ReadFloat(Obj, TEXT("Yaw"), 0.0f);
			Spec.bIsLocked = CWSceneDefJson::ReadBool(Obj, TEXT("bIsLocked"), false);
			Spec.RequiredKeyID = FName(*CWSceneDefJson::ReadString(Obj, TEXT("RequiredKeyID")));
			Spec.bAllowLockpickItem = CWSceneDefJson::ReadBool(Obj, TEXT("bAllowLockpickItem"), true);
			Spec.bRequireStealthCrouch = CWSceneDefJson::ReadBool(Obj, TEXT("bRequireStealthCrouch"), false);
			Spec.PrimaryItemDisplayName = FText::FromString(CWSceneDefJson::ReadString(Obj, TEXT("PrimaryItemName")));
			Spec.OwnerID = FName(*CWSceneDefJson::ReadString(Obj, TEXT("OwnerID")));
			Spec.InspectionLead = FText::FromString(CWSceneDefJson::ReadString(Obj, TEXT("InspectionLead")));
			Spec.InvestigationPrompt = FText::FromString(CWSceneDefJson::ReadString(Obj, TEXT("InvestigationPrompt")));
			Spec.InvestigationResult = FText::FromString(CWSceneDefJson::ReadString(Obj, TEXT("InvestigationResult")));
			Spec.InvestigationFactID = FName(*CWSceneDefJson::ReadString(Obj, TEXT("InvestigationFactID")));

			const TSharedPtr<FJsonObject>* PrimaryObj = nullptr;
			if (Obj->TryGetObjectField(TEXT("PrimaryItem"), PrimaryObj) && PrimaryObj)
			{
				CWSceneDefJson::ReadItem(*PrimaryObj, Spec.PrimaryItem);
			}

			const TArray<TSharedPtr<FJsonValue>>* ExtraArr = nullptr;
			if (Obj->TryGetArrayField(TEXT("ExtraItems"), ExtraArr) && ExtraArr)
			{
				for (const TSharedPtr<FJsonValue>& ItemValue : *ExtraArr)
				{
					if (ItemValue.IsValid() && ItemValue->AsObject().IsValid())
					{
						FCWSceneItemSpec Item;
						CWSceneDefJson::ReadItem(ItemValue->AsObject(), Item);
						Spec.ExtraItems.Add(Item);
					}
				}
			}
			Def->Props.Add(Spec);
		}
	}

	UE_LOG(LogCW, Display, TEXT("[SceneDef] 已从数据装配定义: %s (NPC=%d, Props=%d)"),
		*Def->SceneName, Def->NPCs.Num(), Def->Props.Num());

	return Def;
}
