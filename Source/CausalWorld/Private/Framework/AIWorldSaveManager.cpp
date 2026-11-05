// Copyright AIWorld Project. All Rights Reserved.

#include "Framework/AIWorldSaveManager.h"
#include "Framework/AIWorldGameModeBase.h"
#include "Character/AIWorldCharacter.h"
#include "Character/AIWorldNPCCharacter.h"
#include "Components/SpecialStatsComponent.h"
#include "Inventory/AIWorldItemActor.h"
#include "Simulation/WorldSimulation.h"
#include "Simulation/WorldState.h"
#include "Framework/AIWorldHUD.h"
#include "EngineUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/DateTime.h"
#include "HAL/PlatformFileManager.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonReader.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AIWorldLog.h"

UAIWorldSaveManager::UAIWorldSaveManager()
{
	AccumulatedPlayTime = 0.0f;
	AutoSaveIndex = 1;
	NextManualSlotIndex = 1;
}

UAIWorldSaveManager* UAIWorldSaveManager::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}

	UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	if (AAIWorldGameModeBase* GM = World->GetAuthGameMode<AAIWorldGameModeBase>())
	{
		if (GM->SaveManager)
		{
			return GM->SaveManager;
		}
	}

	// Fallback for isolated unit tests or early calls
	static TWeakObjectPtr<UAIWorldSaveManager> FallbackManager;
	if (!FallbackManager.IsValid() || FallbackManager->CachedWorld != World)
	{
		UAIWorldSaveManager* NewManager = NewObject<UAIWorldSaveManager>(World);
		NewManager->Initialize(World);
		FallbackManager = NewManager;
	}
	return FallbackManager.Get();
}

void UAIWorldSaveManager::Initialize(UWorld* InWorld)
{
	CachedWorld = InWorld;
	AccumulatedPlayTime = 0.0f;
}

void UAIWorldSaveManager::TickPlayTime(float DeltaSeconds)
{
	if (DeltaSeconds > 0.0f)
	{
		AccumulatedPlayTime += DeltaSeconds;
	}
}

FString UAIWorldSaveManager::GetSaveDirectory() const
{
	FString SaveDir = FPaths::ProjectSavedDir() / TEXT("SaveGames");
	IFileManager::Get().MakeDirectory(*SaveDir, true);
	return SaveDir;
}

FString UAIWorldSaveManager::GetSaveFilePath(const FString& SlotName) const
{
	FString CleanSlot = SlotName;
	if (CleanSlot.EndsWith(TEXT(".json")))
	{
		CleanSlot = FPaths::GetBaseFilename(CleanSlot);
	}
	return GetSaveDirectory() / (CleanSlot + TEXT(".json"));
}

FString UAIWorldSaveManager::FormatPlayTime(float TotalSeconds)
{
	int32 TotalSec = FMath::Max(0, FMath::FloorToInt(TotalSeconds));
	int32 Hours = TotalSec / 3600;
	int32 Minutes = (TotalSec % 3600) / 60;
	int32 Seconds = TotalSec % 60;
	return FString::Printf(TEXT("%02d:%02d:%02d"), Hours, Minutes, Seconds);
}

FString UAIWorldSaveManager::FormatTimestamp(int64 UnixTimestamp)
{
	FDateTime DateTime = FDateTime::FromUnixTimestamp(UnixTimestamp);
	return DateTime.ToString(TEXT("%Y-%m-%d %H:%M:%S"));
}

uint32 UAIWorldSaveManager::ComputePayloadChecksum(const FString& PayloadJson)
{
	return FCrc::StrCrc32(*PayloadJson);
}

FString UAIWorldSaveManager::ResolveLocationName(const FVector& Location) const
{
	struct FPOIEntry
	{
		FString Name;
		FVector Pos;
		float Radius;
	};

	static const FPOIEntry Landmarks[] = {
		{ TEXT("北门哨卡"), FVector(800.f, 0.f, 100.f), 650.0f },
		{ TEXT("中央广场"), FVector(100.f, -200.f, 100.f), 550.0f },
		{ TEXT("西侧工坊"), FVector(-400.f, 350.f, 100.f), 500.0f },
		{ TEXT("集市摊位"), FVector(0.f, 400.f, 100.f), 450.0f },
		{ TEXT("背街暗巷"), FVector(-500.f, -450.f, 100.f), 500.0f }
	};

	float BestDistSq = MAX_FLT;
	FString BestName = TEXT("城镇区域");

	for (const FPOIEntry& Entry : Landmarks)
	{
		float DistSq = FVector::DistSquared2D(Location, Entry.Pos);
		if (DistSq < FMath::Square(Entry.Radius) && DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestName = Entry.Name;
		}
	}
	return BestName;
}

bool UAIWorldSaveManager::ReadSaveHeader(const FString& FilePath, FAISaveSlotMetadata& OutMeta)
{
	if (!FPaths::FileExists(FilePath))
	{
		return false;
	}

	FString JsonContent;
	if (!FFileHelper::LoadFileToString(JsonContent, *FilePath) || JsonContent.IsEmpty())
	{
		OutMeta.SlotName = FPaths::GetBaseFilename(FilePath);
		OutMeta.DisplayName = OutMeta.SlotName;
		OutMeta.bIsCorrupted = true;
		return false;
	}

	TSharedPtr<FJsonObject> RootObject;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonContent);
	if (!FJsonSerializer::Deserialize(Reader, RootObject) || !RootObject.IsValid())
	{
		OutMeta.SlotName = FPaths::GetBaseFilename(FilePath);
		OutMeta.DisplayName = OutMeta.SlotName;
		OutMeta.bIsCorrupted = true;
		return false;
	}

	OutMeta.FileSizeBytes = IFileManager::Get().FileSize(*FilePath);
	OutMeta.SlotName = FPaths::GetBaseFilename(FilePath);

	// Case A: Modern Elder Scrolls Structured Header
	const TSharedPtr<FJsonObject>* HeaderObj;
	if (RootObject->TryGetObjectField(TEXT("Header"), HeaderObj) && HeaderObj->IsValid())
	{
		OutMeta.SaveVersion = (*HeaderObj)->GetIntegerField(TEXT("SaveVersion"));
		OutMeta.SlotName = (*HeaderObj)->GetStringField(TEXT("SlotName"));
		FString TypeStr = (*HeaderObj)->GetStringField(TEXT("SaveType"));
		if (TypeStr == TEXT("Quick")) OutMeta.SaveType = ESaveSlotType::Quick;
		else if (TypeStr == TEXT("Auto")) OutMeta.SaveType = ESaveSlotType::Auto;
		else OutMeta.SaveType = ESaveSlotType::Manual;

		OutMeta.DisplayName = (*HeaderObj)->GetStringField(TEXT("DisplayName"));
		OutMeta.RealTimestamp = static_cast<int64>((*HeaderObj)->GetNumberField(TEXT("RealTimestamp")));
		OutMeta.DateFormatted = (*HeaderObj)->GetStringField(TEXT("DateFormatted"));
		OutMeta.PlayTimeSeconds = static_cast<float>((*HeaderObj)->GetNumberField(TEXT("PlayTimeSeconds")));
		OutMeta.PlayTimeFormatted = (*HeaderObj)->GetStringField(TEXT("PlayTimeFormatted"));
		OutMeta.CharacterName = (*HeaderObj)->GetStringField(TEXT("CharacterName"));
		OutMeta.CharacterLevel = (*HeaderObj)->GetIntegerField(TEXT("CharacterLevel"));
		OutMeta.Health = static_cast<float>((*HeaderObj)->GetNumberField(TEXT("Health")));
		OutMeta.MaxHealth = static_cast<float>((*HeaderObj)->GetNumberField(TEXT("MaxHealth")));
		OutMeta.LocationName = (*HeaderObj)->GetStringField(TEXT("LocationName"));
		OutMeta.ActiveQuestSummary = (*HeaderObj)->GetStringField(TEXT("ActiveQuestSummary"));
		OutMeta.bIsCorrupted = false;
		return true;
	}

	// Case B: Legacy Flat JSON compatibility fallback
	OutMeta.SaveVersion = 1;
	OutMeta.DisplayName = OutMeta.SlotName;
	OutMeta.SaveType = OutMeta.SlotName.Contains(TEXT("Quick")) ? ESaveSlotType::Quick :
		(OutMeta.SlotName.Contains(TEXT("Auto")) ? ESaveSlotType::Auto : ESaveSlotType::Manual);

	if (RootObject->HasField(TEXT("SaveTimestamp")))
	{
		OutMeta.RealTimestamp = static_cast<int64>(RootObject->GetNumberField(TEXT("SaveTimestamp")));
		OutMeta.DateFormatted = FormatTimestamp(OutMeta.RealTimestamp);
	}
	else
	{
		FDateTime ModTime = IFileManager::Get().GetTimeStamp(*FilePath);
		OutMeta.RealTimestamp = ModTime.ToUnixTimestamp();
		OutMeta.DateFormatted = ModTime.ToString(TEXT("%Y-%m-%d %H:%M:%S"));
	}
	OutMeta.LocationName = TEXT("城镇区域");
	OutMeta.CharacterName = TEXT("探索者");
	OutMeta.CharacterLevel = 1;
	OutMeta.Health = 100.f;
	OutMeta.MaxHealth = 100.f;
	OutMeta.bIsCorrupted = false;
	return true;
}

void UAIWorldSaveManager::EnumerateSaveSlots(TArray<FAISaveSlotMetadata>& OutSlots, bool bSortByTimestamp)
{
	OutSlots.Empty();
	FString SaveDir = GetSaveDirectory();

	TArray<FString> FoundFiles;
	IFileManager::Get().FindFiles(FoundFiles, *SaveDir, TEXT("*.json"));

	for (const FString& FileName : FoundFiles)
	{
		if (FileName.EndsWith(TEXT(".tmp")) || FileName.EndsWith(TEXT(".bak")))
		{
			continue;
		}

		FString FullPath = SaveDir / FileName;
		FAISaveSlotMetadata Meta;
		if (ReadSaveHeader(FullPath, Meta))
		{
			OutSlots.Add(Meta);
		}
	}

	if (bSortByTimestamp)
	{
		OutSlots.Sort([](const FAISaveSlotMetadata& A, const FAISaveSlotMetadata& B) {
			return A.RealTimestamp > B.RealTimestamp;
		});
	}

	CachedMetadataList = OutSlots;
}

FString UAIWorldSaveManager::GenerateNewManualSlotName()
{
	TArray<FAISaveSlotMetadata> Slots;
	EnumerateSaveSlots(Slots, false);

	int32 MaxIdx = 0;
	for (const FAISaveSlotMetadata& Slot : Slots)
	{
		if (Slot.SaveType == ESaveSlotType::Manual && Slot.SlotName.StartsWith(TEXT("Save_")))
		{
			FString NumStr = Slot.SlotName.RightChop(5);
			int32 Val = FCString::Atoi(*NumStr);
			if (Val > MaxIdx)
			{
				MaxIdx = Val;
			}
		}
	}
	return FString::Printf(TEXT("Save_%03d"), MaxIdx + 1);
}

bool UAIWorldSaveManager::SaveGame(const FString& SlotName, ESaveSlotType SaveType, const FString& CustomDisplayName)
{
	UWorld* World = CachedWorld.IsValid() ? CachedWorld.Get() : (GetWorld() ? GetWorld() : nullptr);
	if (!World)
	{
		UE_LOG(LogAIWorld, Warning, TEXT("[SaveManager] SaveGame failed: World is null"));
		return false;
	}

	AAIWorldGameModeBase* GM = World->GetAuthGameMode<AAIWorldGameModeBase>();
	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		UE_LOG(LogAIWorld, Warning, TEXT("[SaveManager] SaveGame failed: WorldSimulation or WorldState not ready"));
		return false;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	AAIWorldCharacter* PlayerChar = PC ? Cast<AAIWorldCharacter>(PC->GetPawn()) : nullptr;

	// 1. Gather Player State
	FAIPlayerSaveRecord PlayerRec;
	if (PlayerChar)
	{
		PlayerRec.Location = PlayerChar->GetActorLocation();
		PlayerRec.Rotation = PlayerChar->GetActorRotation();
		if (PlayerChar->GetCharacterMovement())
		{
			PlayerRec.MovementMode = static_cast<uint8>(PlayerChar->GetCharacterMovement()->MovementMode);
		}

		if (PlayerChar->SpecialStats)
		{
			PlayerRec.Strength = PlayerChar->SpecialStats->Strength;
			PlayerRec.Perception = PlayerChar->SpecialStats->Perception;
			PlayerRec.Endurance = PlayerChar->SpecialStats->Endurance;
			PlayerRec.Charisma = PlayerChar->SpecialStats->Charisma;
			PlayerRec.Intelligence = PlayerChar->SpecialStats->Intelligence;
			PlayerRec.Agility = PlayerChar->SpecialStats->Agility;
			PlayerRec.Luck = PlayerChar->SpecialStats->Luck;

			PlayerRec.CharacterLevel = PlayerChar->SpecialStats->CharacterLevel;
			PlayerRec.CurrentXP = PlayerChar->SpecialStats->CurrentXP;
			PlayerRec.UnassignedSkillPoints = PlayerChar->SpecialStats->UnassignedSkillPoints;

			PlayerRec.CurrentHealth = PlayerChar->SpecialStats->CurrentHealth;
			PlayerRec.CurrentActionPoints = PlayerChar->SpecialStats->CurrentActionPoints;
			PlayerRec.CurrentCarryWeight = PlayerChar->SpecialStats->CurrentCarryWeight;

			PlayerRec.SkillLevelUpPoints = PlayerChar->SpecialStats->SkillLevelUpPoints;
			PlayerRec.SkillModifiers = PlayerChar->SpecialStats->SkillModifiers;
		}

		// Also update ActorDeltas for Player_Pawn in WorldState
		FActorDeltaRecord PawnDelta;
		PawnDelta.ActorPersistentID = FName(TEXT("Player_Pawn"));
		PawnDelta.bPositionModified = true;
		PawnDelta.ModifiedLocation = PlayerRec.Location;
		PawnDelta.ModifiedRotation = PlayerRec.Rotation;

		int32 FoundPawnIdx = GM->WorldState->ActorDeltas.IndexOfByPredicate([](const FActorDeltaRecord& R) {
			return R.ActorPersistentID == FName(TEXT("Player_Pawn"));
		});
		if (FoundPawnIdx != INDEX_NONE)
		{
			GM->WorldState->ActorDeltas[FoundPawnIdx] = PawnDelta;
		}
		else
		{
			GM->WorldState->ActorDeltas.Add(PawnDelta);
		}
	}

	// 2. Export Authoritative World Simulation Delta
	FString WorldDeltaJson;
	if (!GM->WorldSimulation->ExportDeltaSave(WorldDeltaJson))
	{
		UE_LOG(LogAIWorld, Error, TEXT("[SaveManager] Failed to export WorldSimulation delta"));
		return false;
	}

	TSharedPtr<FJsonObject> WorldDeltaObj;
	TSharedRef<TJsonReader<>> DeltaReader = TJsonReaderFactory<>::Create(WorldDeltaJson);
	FJsonSerializer::Deserialize(DeltaReader, WorldDeltaObj);

	// 3. Gather NPC State Records
	TArray<TSharedPtr<FJsonValue>> NPCArray;
	for (TActorIterator<AAIWorldNPCCharacter> NPCIt(World); NPCIt; ++NPCIt)
	{
		AAIWorldNPCCharacter* NPC = *NPCIt;
		if (NPC)
		{
			TSharedRef<FJsonObject> NPCObj = MakeShared<FJsonObject>();
			NPCObj->SetStringField(TEXT("NPCID"), NPC->NPCID.ToString());
			NPCObj->SetStringField(TEXT("DisplayName"), NPC->DisplayName.ToString());
			NPCObj->SetNumberField(TEXT("LocX"), NPC->GetActorLocation().X);
			NPCObj->SetNumberField(TEXT("LocY"), NPC->GetActorLocation().Y);
			NPCObj->SetNumberField(TEXT("LocZ"), NPC->GetActorLocation().Z);
			NPCObj->SetNumberField(TEXT("Pitch"), NPC->GetActorRotation().Pitch);
			NPCObj->SetNumberField(TEXT("Yaw"), NPC->GetActorRotation().Yaw);
			NPCObj->SetNumberField(TEXT("Roll"), NPC->GetActorRotation().Roll);
			NPCObj->SetNumberField(TEXT("BehaviorPackage"), static_cast<int32>(NPC->CurrentBehaviorPackage));
			NPCObj->SetStringField(TEXT("CurrentDialogueNode"), NPC->CurrentDialogueNode.ToString());
			NPCObj->SetBoolField(TEXT("bIsDead"), NPC->IsDead());
			NPCObj->SetBoolField(TEXT("bHasYielded"), NPC->bHasYielded);

			float NPCHealth = NPC->SpecialStats ? NPC->SpecialStats->CurrentHealth : 100.0f;
			NPCObj->SetNumberField(TEXT("CurrentHealth"), NPCHealth);

			NPCObj->SetNumberField(TEXT("ColorR"), NPC->AvatarBaseColor.R);
			NPCObj->SetNumberField(TEXT("ColorG"), NPC->AvatarBaseColor.G);
			NPCObj->SetNumberField(TEXT("ColorB"), NPC->AvatarBaseColor.B);

			NPCArray.Add(MakeShared<FJsonValueObject>(NPCObj));
		}
	}

	// 4. Gather World Ground Items
	TArray<TSharedPtr<FJsonValue>> ItemArray;
	for (TActorIterator<AAIWorldItemActor> ItemIt(World); ItemIt; ++ItemIt)
	{
		AAIWorldItemActor* Item = *ItemIt;
		if (Item)
		{
			TSharedRef<FJsonObject> ItemObj = MakeShared<FJsonObject>();
			ItemObj->SetStringField(TEXT("ItemUniqueID"), Item->ItemUniqueId.ToString());
			ItemObj->SetStringField(TEXT("DisplayName"), Item->DisplayName.ToString());
			ItemObj->SetNumberField(TEXT("Count"), Item->Count);
			ItemObj->SetBoolField(TEXT("bIsStolen"), Item->bIsStolen);
			ItemObj->SetStringField(TEXT("OriginalOwnerID"), Item->OriginalOwnerID.ToString());
			ItemObj->SetNumberField(TEXT("LocX"), Item->GetActorLocation().X);
			ItemObj->SetNumberField(TEXT("LocY"), Item->GetActorLocation().Y);
			ItemObj->SetNumberField(TEXT("LocZ"), Item->GetActorLocation().Z);
			ItemObj->SetNumberField(TEXT("Pitch"), Item->GetActorRotation().Pitch);
			ItemObj->SetNumberField(TEXT("Yaw"), Item->GetActorRotation().Yaw);
			ItemObj->SetNumberField(TEXT("Roll"), Item->GetActorRotation().Roll);
			ItemObj->SetBoolField(TEXT("bIsAsleep"), Item->bIsAsleep);
			ItemObj->SetBoolField(TEXT("bHiddenInGame"), Item->IsHidden());
			ItemArray.Add(MakeShared<FJsonValueObject>(ItemObj));
		}
	}

	// 5. Gather World Interactive Props State (e.g. NorthGateBarrier)
	TSharedRef<FJsonObject> WorldPropsObj = MakeShared<FJsonObject>();
	bool bGateBarrierRetracted = false;
	for (TActorIterator<AActor> ActIt(World); ActIt; ++ActIt)
	{
		if (ActIt->ActorHasTag(FName(TEXT("NorthGateBarrier"))))
		{
			bGateBarrierRetracted = ActIt->IsHidden();
			break;
		}
	}
	WorldPropsObj->SetBoolField(TEXT("NorthGateBarrier_Retracted"), bGateBarrierRetracted);

	// 6. Assemble Full Payload
	TSharedRef<FJsonObject> PayloadObj = MakeShared<FJsonObject>();
	if (WorldDeltaObj.IsValid())
	{
		PayloadObj->SetObjectField(TEXT("WorldDelta"), WorldDeltaObj);
	}

	TSharedRef<FJsonObject> PlayerObj = MakeShared<FJsonObject>();
	PlayerObj->SetNumberField(TEXT("LocX"), PlayerRec.Location.X);
	PlayerObj->SetNumberField(TEXT("LocY"), PlayerRec.Location.Y);
	PlayerObj->SetNumberField(TEXT("LocZ"), PlayerRec.Location.Z);
	PlayerObj->SetNumberField(TEXT("Pitch"), PlayerRec.Rotation.Pitch);
	PlayerObj->SetNumberField(TEXT("Yaw"), PlayerRec.Rotation.Yaw);
	PlayerObj->SetNumberField(TEXT("Roll"), PlayerRec.Rotation.Roll);
	PlayerObj->SetNumberField(TEXT("MovementMode"), PlayerRec.MovementMode);

	PlayerObj->SetNumberField(TEXT("Strength"), PlayerRec.Strength);
	PlayerObj->SetNumberField(TEXT("Perception"), PlayerRec.Perception);
	PlayerObj->SetNumberField(TEXT("Endurance"), PlayerRec.Endurance);
	PlayerObj->SetNumberField(TEXT("Charisma"), PlayerRec.Charisma);
	PlayerObj->SetNumberField(TEXT("Intelligence"), PlayerRec.Intelligence);
	PlayerObj->SetNumberField(TEXT("Agility"), PlayerRec.Agility);
	PlayerObj->SetNumberField(TEXT("Luck"), PlayerRec.Luck);

	PlayerObj->SetNumberField(TEXT("CharacterLevel"), PlayerRec.CharacterLevel);
	PlayerObj->SetNumberField(TEXT("CurrentXP"), PlayerRec.CurrentXP);
	PlayerObj->SetNumberField(TEXT("UnassignedSkillPoints"), PlayerRec.UnassignedSkillPoints);
	PlayerObj->SetNumberField(TEXT("CurrentHealth"), PlayerRec.CurrentHealth);
	PlayerObj->SetNumberField(TEXT("CurrentActionPoints"), PlayerRec.CurrentActionPoints);
	PlayerObj->SetNumberField(TEXT("CurrentCarryWeight"), PlayerRec.CurrentCarryWeight);

	TSharedRef<FJsonObject> SkillUpObj = MakeShared<FJsonObject>();
	for (const auto& Pair : PlayerRec.SkillLevelUpPoints)
	{
		SkillUpObj->SetNumberField(Pair.Key.ToString(), Pair.Value);
	}
	PlayerObj->SetObjectField(TEXT("SkillLevelUpPoints"), SkillUpObj);

	TSharedRef<FJsonObject> SkillModObj = MakeShared<FJsonObject>();
	for (const auto& Pair : PlayerRec.SkillModifiers)
	{
		SkillModObj->SetNumberField(Pair.Key.ToString(), Pair.Value);
	}
	PlayerObj->SetObjectField(TEXT("SkillModifiers"), SkillModObj);

	PayloadObj->SetObjectField(TEXT("Player"), PlayerObj);
	PayloadObj->SetArrayField(TEXT("NPCs"), NPCArray);
	PayloadObj->SetArrayField(TEXT("WorldItems"), ItemArray);
	PayloadObj->SetObjectField(TEXT("WorldProps"), WorldPropsObj);

	FString PayloadString;
	TSharedRef<TJsonWriter<>> PayloadWriter = TJsonWriterFactory<>::Create(&PayloadString);
	FJsonSerializer::Serialize(PayloadObj, PayloadWriter);

	// 7. Assemble Elder Scrolls Header Block
	int64 NowUnix = FDateTime::UtcNow().ToUnixTimestamp();
	FString LocationName = ResolveLocationName(PlayerRec.Location);

	FString TypeStr = TEXT("Manual");
	if (SaveType == ESaveSlotType::Quick) TypeStr = TEXT("Quick");
	else if (SaveType == ESaveSlotType::Auto) TypeStr = TEXT("Auto");

	FString FinalDisplayName = CustomDisplayName;
	if (FinalDisplayName.IsEmpty())
	{
		if (SaveType == ESaveSlotType::Quick)
		{
			FinalDisplayName = FString::Printf(TEXT("快速存档 · %s"), *LocationName);
		}
		else if (SaveType == ESaveSlotType::Auto)
		{
			FinalDisplayName = FString::Printf(TEXT("自动存档 · %s"), *LocationName);
		}
		else
		{
			FinalDisplayName = FString::Printf(TEXT("%s · %s"), *SlotName, *LocationName);
		}
	}

	TSharedRef<FJsonObject> HeaderObj = MakeShared<FJsonObject>();
	HeaderObj->SetNumberField(TEXT("SaveVersion"), 2);
	HeaderObj->SetStringField(TEXT("SlotName"), SlotName);
	HeaderObj->SetStringField(TEXT("SaveType"), TypeStr);
	HeaderObj->SetStringField(TEXT("DisplayName"), FinalDisplayName);
	HeaderObj->SetNumberField(TEXT("RealTimestamp"), static_cast<double>(NowUnix));
	HeaderObj->SetStringField(TEXT("DateFormatted"), FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M:%S")));
	HeaderObj->SetNumberField(TEXT("PlayTimeSeconds"), AccumulatedPlayTime);
	HeaderObj->SetStringField(TEXT("PlayTimeFormatted"), FormatPlayTime(AccumulatedPlayTime));
	HeaderObj->SetStringField(TEXT("CharacterName"), TEXT("旅行者·亨利"));
	HeaderObj->SetNumberField(TEXT("CharacterLevel"), PlayerRec.CharacterLevel);
	HeaderObj->SetNumberField(TEXT("Health"), PlayerRec.CurrentHealth);
	HeaderObj->SetNumberField(TEXT("MaxHealth"), 80.0f + (PlayerRec.Endurance * 20.0f));
	HeaderObj->SetStringField(TEXT("LocationName"), LocationName);
	HeaderObj->SetStringField(TEXT("ActiveQuestSummary"), TEXT("主线: 调查北门哨卡"));
	HeaderObj->SetNumberField(TEXT("Checksum"), static_cast<double>(ComputePayloadChecksum(PayloadString)));

	// 8. Assemble Root Object & Atomic Disk Writing
	TSharedRef<FJsonObject> RootObject = MakeShared<FJsonObject>();
	RootObject->SetObjectField(TEXT("Header"), HeaderObj);
	RootObject->SetObjectField(TEXT("Payload"), PayloadObj);

	// Also mirror top-level fields for backwards-compatibility with legacy Suite 8 and Suite 11 assertions
	if (WorldDeltaObj.IsValid())
	{
		for (const auto& Pair : WorldDeltaObj->Values)
		{
			RootObject->SetField(Pair.Key, Pair.Value);
		}
	}

	FString FullJsonString;
	TSharedRef<TJsonWriter<>> RootWriter = TJsonWriterFactory<>::Create(&FullJsonString);
	if (!FJsonSerializer::Serialize(RootObject, RootWriter))
	{
		UE_LOG(LogAIWorld, Error, TEXT("[SaveManager] Failed to serialize RootObject to JSON"));
		return false;
	}

	FString TargetFilePath = GetSaveFilePath(SlotName);
	FString TempFilePath = TargetFilePath + TEXT(".tmp");
	FString BakFilePath = TargetFilePath + TEXT(".bak");

	// Write to temporary file first (Crash Safety)
	if (!FFileHelper::SaveStringToFile(FullJsonString, *TempFilePath))
	{
		UE_LOG(LogAIWorld, Error, TEXT("[SaveManager] Failed to write temp save file to %s"), *TempFilePath);
		return false;
	}

	// Verify temp file exists and has size
	if (!FPaths::FileExists(TempFilePath) || IFileManager::Get().FileSize(*TempFilePath) <= 0)
	{
		UE_LOG(LogAIWorld, Error, TEXT("[SaveManager] Temp save file verification failed (%s)"), *TempFilePath);
		IFileManager::Get().Delete(*TempFilePath);
		return false;
	}

	// Backup existing target file if present
	if (FPaths::FileExists(TargetFilePath))
	{
		IFileManager::Get().Copy(*BakFilePath, *TargetFilePath);
	}

	// Atomic replace target file with temp file
	if (!IFileManager::Get().Move(*TargetFilePath, *TempFilePath, true, true))
	{
		UE_LOG(LogAIWorld, Error, TEXT("[SaveManager] Failed to atomically move temp save to %s"), *TargetFilePath);
		return false;
	}

	UE_LOG(LogAIWorld, Display, TEXT("[SaveManager] Successfully saved game to %s (Slot: %s, Display: %s, Size: %lld bytes)"),
		*TargetFilePath, *SlotName, *FinalDisplayName, IFileManager::Get().FileSize(*TargetFilePath));

	if (AAIWorldHUD* AIHUD = PC ? Cast<AAIWorldHUD>(PC->GetHUD()) : nullptr)
	{
		FString ToastMsg = FString::Printf(TEXT("【系统存档】游戏进度已成功储存：%s"), *FinalDisplayName);
		AIHUD->ShowNotification(ToastMsg, FLinearColor(0.2f, 1.0f, 0.45f));
	}

	return true;
}

bool UAIWorldSaveManager::LoadGame(const FString& SlotName)
{
	UWorld* World = CachedWorld.IsValid() ? CachedWorld.Get() : (GetWorld() ? GetWorld() : nullptr);
	if (!World)
	{
		UE_LOG(LogAIWorld, Warning, TEXT("[SaveManager] LoadGame failed: World is null"));
		return false;
	}

	AAIWorldGameModeBase* GM = World->GetAuthGameMode<AAIWorldGameModeBase>();
	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		UE_LOG(LogAIWorld, Warning, TEXT("[SaveManager] LoadGame failed: WorldSimulation or WorldState not ready"));
		return false;
	}

	FString TargetFilePath = GetSaveFilePath(SlotName);
	FString BakFilePath = TargetFilePath + TEXT(".bak");

	// Fallback to backup file if primary save does not exist
	if (!FPaths::FileExists(TargetFilePath))
	{
		if (FPaths::FileExists(BakFilePath))
		{
			UE_LOG(LogAIWorld, Warning, TEXT("[SaveManager] Primary save missing, falling back to backup file %s"), *BakFilePath);
			IFileManager::Get().Copy(*TargetFilePath, *BakFilePath);
		}
		else
		{
			UE_LOG(LogAIWorld, Warning, TEXT("[SaveManager] Save file not found at %s"), *TargetFilePath);
			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				if (AAIWorldHUD* AIHUD = Cast<AAIWorldHUD>(PC->GetHUD()))
				{
					AIHUD->ShowNotification(TEXT("【系统读取】未找到该存档文件！"), FLinearColor(1.0f, 0.35f, 0.35f));
				}
			}
			return false;
		}
	}

	FString JsonContent;
	if (!FFileHelper::LoadFileToString(JsonContent, *TargetFilePath))
	{
		UE_LOG(LogAIWorld, Error, TEXT("[SaveManager] Failed to read save file %s"), *TargetFilePath);
		return false;
	}

	TSharedPtr<FJsonObject> RootObject;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonContent);
	if (!FJsonSerializer::Deserialize(Reader, RootObject) || !RootObject.IsValid())
	{
		// Corrupted primary file recovery from .bak
		if (FPaths::FileExists(BakFilePath))
		{
			UE_LOG(LogAIWorld, Warning, TEXT("[SaveManager] Save corrupted, attempting automatic recovery from %s"), *BakFilePath);
			FFileHelper::LoadFileToString(JsonContent, *BakFilePath);
			Reader = TJsonReaderFactory<>::Create(JsonContent);
			if (!FJsonSerializer::Deserialize(Reader, RootObject) || !RootObject.IsValid())
			{
				UE_LOG(LogAIWorld, Error, TEXT("[SaveManager] Backup save file is also corrupted!"));
				return false;
			}
			// Automatically repair primary file on disk
			IFileManager::Get().Copy(*TargetFilePath, *BakFilePath, true);
		}
		else
		{
			UE_LOG(LogAIWorld, Error, TEXT("[SaveManager] Failed to deserialize JSON from %s"), *TargetFilePath);
			return false;
		}
	}

	// 1. Restore WorldSimulation Delta State
	bool bWorldRestored = false;
	const TSharedPtr<FJsonObject>* PayloadObj;
	if (RootObject->TryGetObjectField(TEXT("Payload"), PayloadObj) && PayloadObj->IsValid())
	{
		const TSharedPtr<FJsonObject>* DeltaObj;
		if ((*PayloadObj)->TryGetObjectField(TEXT("WorldDelta"), DeltaObj))
		{
			FString DeltaJson;
			TSharedRef<TJsonWriter<>> DeltaWriter = TJsonWriterFactory<>::Create(&DeltaJson);
			FJsonSerializer::Serialize((*DeltaObj).ToSharedRef(), DeltaWriter);
			bWorldRestored = GM->WorldSimulation->ImportDeltaSave(DeltaJson);
		}
	}
	else
	{
		// Legacy flat format fallback
		bWorldRestored = GM->WorldSimulation->ImportDeltaSave(JsonContent);
	}

	if (!bWorldRestored)
	{
		UE_LOG(LogAIWorld, Error, TEXT("[SaveManager] ImportDeltaSave failed for %s"), *TargetFilePath);
		return false;
	}

	// 2. Restore Player State & Attributes
	APlayerController* PC = World->GetFirstPlayerController();
	AAIWorldCharacter* PlayerChar = PC ? Cast<AAIWorldCharacter>(PC->GetPawn()) : nullptr;

	if (PlayerChar)
	{
		bool bPlayerHandledFromPayload = false;
		if (PayloadObj && PayloadObj->IsValid())
		{
			const TSharedPtr<FJsonObject>* PlayerJson;
			if ((*PayloadObj)->TryGetObjectField(TEXT("Player"), PlayerJson) && PlayerJson->IsValid())
			{
				bPlayerHandledFromPayload = true;
				FVector Pos(
					(*PlayerJson)->GetNumberField(TEXT("LocX")),
					(*PlayerJson)->GetNumberField(TEXT("LocY")),
					(*PlayerJson)->GetNumberField(TEXT("LocZ"))
				);
				FRotator Rot(
					(*PlayerJson)->GetNumberField(TEXT("Pitch")),
					(*PlayerJson)->GetNumberField(TEXT("Yaw")),
					(*PlayerJson)->GetNumberField(TEXT("Roll"))
				);
				PlayerChar->SetActorLocationAndRotation(Pos, Rot, false, nullptr, ETeleportType::ResetPhysics);

				if (PlayerChar->GetCharacterMovement())
				{
					uint8 Mode = static_cast<uint8>((*PlayerJson)->GetIntegerField(TEXT("MovementMode")));
					PlayerChar->GetCharacterMovement()->SetMovementMode(static_cast<EMovementMode>(Mode));
				}

				if (PlayerChar->SpecialStats)
				{
					PlayerChar->SpecialStats->Strength = (*PlayerJson)->GetIntegerField(TEXT("Strength"));
					PlayerChar->SpecialStats->Perception = (*PlayerJson)->GetIntegerField(TEXT("Perception"));
					PlayerChar->SpecialStats->Endurance = (*PlayerJson)->GetIntegerField(TEXT("Endurance"));
					PlayerChar->SpecialStats->Charisma = (*PlayerJson)->GetIntegerField(TEXT("Charisma"));
					PlayerChar->SpecialStats->Intelligence = (*PlayerJson)->GetIntegerField(TEXT("Intelligence"));
					PlayerChar->SpecialStats->Agility = (*PlayerJson)->GetIntegerField(TEXT("Agility"));
					PlayerChar->SpecialStats->Luck = (*PlayerJson)->GetIntegerField(TEXT("Luck"));

					PlayerChar->SpecialStats->CharacterLevel = (*PlayerJson)->GetIntegerField(TEXT("CharacterLevel"));
					PlayerChar->SpecialStats->CurrentXP = (*PlayerJson)->GetIntegerField(TEXT("CurrentXP"));
					PlayerChar->SpecialStats->UnassignedSkillPoints = (*PlayerJson)->GetIntegerField(TEXT("UnassignedSkillPoints"));

					PlayerChar->SpecialStats->CurrentHealth = static_cast<float>((*PlayerJson)->GetNumberField(TEXT("CurrentHealth")));
					PlayerChar->SpecialStats->CurrentActionPoints = static_cast<float>((*PlayerJson)->GetNumberField(TEXT("CurrentActionPoints")));

					const TSharedPtr<FJsonObject>* SkillUpObj;
					if ((*PlayerJson)->TryGetObjectField(TEXT("SkillLevelUpPoints"), SkillUpObj))
					{
						PlayerChar->SpecialStats->SkillLevelUpPoints.Empty();
						for (const auto& Pair : (*SkillUpObj)->Values)
						{
							PlayerChar->SpecialStats->SkillLevelUpPoints.Add(FName(*Pair.Key), static_cast<int32>(Pair.Value->AsNumber()));
						}
					}

					const TSharedPtr<FJsonObject>* SkillModObj;
					if ((*PlayerJson)->TryGetObjectField(TEXT("SkillModifiers"), SkillModObj))
					{
						PlayerChar->SpecialStats->SkillModifiers.Empty();
						for (const auto& Pair : (*SkillModObj)->Values)
						{
							PlayerChar->SpecialStats->SkillModifiers.Add(FName(*Pair.Key), static_cast<int32>(Pair.Value->AsNumber()));
						}
					}
				}
			}
		}

		if (!bPlayerHandledFromPayload)
		{
			// Fallback: restore from ActorDeltas
			const FActorDeltaRecord* PlayerDelta = GM->WorldState->ActorDeltas.FindByPredicate([](const FActorDeltaRecord& R) {
				return R.ActorPersistentID == FName(TEXT("Player_Pawn"));
			});
			if (PlayerDelta && PlayerDelta->bPositionModified)
			{
				PlayerChar->SetActorLocationAndRotation(PlayerDelta->ModifiedLocation, PlayerDelta->ModifiedRotation, false, nullptr, ETeleportType::ResetPhysics);
			}
			if (PlayerChar->SpecialStats)
			{
				PlayerChar->SpecialStats->CurrentHealth = FMath::Max(PlayerChar->SpecialStats->CurrentHealth, 50.0f);
			}
		}

		// Revive visual mesh and walking mode
		if (PlayerChar->AvatarMesh)
		{
			PlayerChar->AvatarMesh->SetRelativeLocation(FVector::ZeroVector);
			PlayerChar->AvatarMesh->SetRelativeRotation(FRotator::ZeroRotator);
			if (UMaterialInstanceDynamic* DynMat = Cast<UMaterialInstanceDynamic>(PlayerChar->AvatarMesh->GetMaterial(0)))
			{
				DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.5f, 0.85f));
			}
		}

		// Recalculate carry weight & movement constraints
		if (PlayerChar->SpecialStats)
		{
			const FItemStackContainer* PlayerInv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory")));
			if (PlayerInv)
			{
				PlayerChar->SpecialStats->RecalculateCarryWeight(PlayerInv->Stacks);
			}
			else
			{
				PlayerChar->SpecialStats->RecalculateCarryWeight(TArray<FItemStack>());
			}
			PlayerChar->UpdateMovementConstraints();
		}
	}

	// 3. Restore NPC State Records
	if (PayloadObj && PayloadObj->IsValid())
	{
		const TArray<TSharedPtr<FJsonValue>>* NPCArray;
		if ((*PayloadObj)->TryGetArrayField(TEXT("NPCs"), NPCArray))
		{
			for (const auto& Val : *NPCArray)
			{
				TSharedPtr<FJsonObject> NPCObj = Val->AsObject();
				if (!NPCObj.IsValid()) continue;

				FName InID = FName(*NPCObj->GetStringField(TEXT("NPCID")));
				for (TActorIterator<AAIWorldNPCCharacter> NPCIt(World); NPCIt; ++NPCIt)
				{
					AAIWorldNPCCharacter* NPC = *NPCIt;
					if (NPC && NPC->NPCID == InID)
					{
						FVector Pos(
							NPCObj->GetNumberField(TEXT("LocX")),
							NPCObj->GetNumberField(TEXT("LocY")),
							NPCObj->GetNumberField(TEXT("LocZ"))
						);
						FRotator Rot(
							NPCObj->GetNumberField(TEXT("Pitch")),
							NPCObj->GetNumberField(TEXT("Yaw")),
							NPCObj->GetNumberField(TEXT("Roll"))
						);
						NPC->SetActorLocationAndRotation(Pos, Rot, false, nullptr, ETeleportType::ResetPhysics);

						bool bDead = NPCObj->GetBoolField(TEXT("bIsDead"));
						if (bDead && !NPC->IsDead())
						{
							NPC->Die();
						}
						else if (!bDead && NPC->IsDead())
						{
							NPC->Revive();
						}

						if (NPCObj->HasField(TEXT("CurrentHealth")) && NPC->SpecialStats)
						{
							NPC->SpecialStats->CurrentHealth = static_cast<float>(NPCObj->GetNumberField(TEXT("CurrentHealth")));
						}

						if (NPCObj->HasField(TEXT("BehaviorPackage")))
						{
							ENPCBehaviorPackage Pkg = static_cast<ENPCBehaviorPackage>(NPCObj->GetIntegerField(TEXT("BehaviorPackage")));
							NPC->DispatchBehaviorPackage(Pkg);
						}

						if (NPCObj->HasField(TEXT("CurrentDialogueNode")))
						{
							NPC->CurrentDialogueNode = FName(*NPCObj->GetStringField(TEXT("CurrentDialogueNode")));
						}

						if (NPCObj->HasField(TEXT("bHasYielded")))
						{
							NPC->bHasYielded = NPCObj->GetBoolField(TEXT("bHasYielded"));
						}

						if (NPCObj->HasField(TEXT("ColorR")))
						{
							FLinearColor Color(
								NPCObj->GetNumberField(TEXT("ColorR")),
								NPCObj->GetNumberField(TEXT("ColorG")),
								NPCObj->GetNumberField(TEXT("ColorB"))
							);
							NPC->SetAvatarColor(Color);
						}
						break;
					}
				}
			}
		}
	}
	else
	{
		// Fallback for dead entities from WorldState
		for (TActorIterator<AAIWorldNPCCharacter> NPCIt(World); NPCIt; ++NPCIt)
		{
			AAIWorldNPCCharacter* NPC = *NPCIt;
			if (NPC)
			{
				bool bDead = GM->WorldState->DeadEntities.Contains(NPC->NPCID);
				if (bDead && !NPC->IsDead()) NPC->Die();
				else if (!bDead && NPC->IsDead()) NPC->Revive();
			}
		}
	}

	// 4. Restore Ground Items
	TArray<FItemStack> GroundStacks;
	if (const FItemStackContainer* GroundCont = GM->WorldState->Containers.Find(FName(TEXT("Ground"))))
	{
		GroundStacks = GroundCont->Stacks;
	}

	for (TActorIterator<AAIWorldItemActor> It(World); It; ++It)
	{
		AAIWorldItemActor* ItemActor = *It;
		if (ItemActor)
		{
			bool bStillOnGround = GroundStacks.ContainsByPredicate([ItemActor](const FItemStack& S) {
				return S.ItemID == ItemActor->ItemUniqueId && S.Count > 0;
			});
			ItemActor->SetActorHiddenInGame(!bStillOnGround);
			ItemActor->SetActorEnableCollision(bStillOnGround);
		}
	}

	// 5. Restore World Props (NorthGateBarrier)
	if (PayloadObj && PayloadObj->IsValid())
	{
		const TSharedPtr<FJsonObject>* PropsObj;
		if ((*PayloadObj)->TryGetObjectField(TEXT("WorldProps"), PropsObj) && PropsObj->IsValid())
		{
			if ((*PropsObj)->HasField(TEXT("NorthGateBarrier_Retracted")))
			{
				bool bRetracted = (*PropsObj)->GetBoolField(TEXT("NorthGateBarrier_Retracted"));
				for (TActorIterator<AActor> ActIt(World); ActIt; ++ActIt)
				{
					if (ActIt->ActorHasTag(FName(TEXT("NorthGateBarrier"))))
					{
						ActIt->SetActorHiddenInGame(bRetracted);
						ActIt->SetActorEnableCollision(!bRetracted);
						break;
					}
				}
			}
		}
	}

	// 6. Restore Accumulated Play Time
	const TSharedPtr<FJsonObject>* HeaderObj;
	FString DisplayName = SlotName;
	if (RootObject->TryGetObjectField(TEXT("Header"), HeaderObj) && HeaderObj->IsValid())
	{
		AccumulatedPlayTime = static_cast<float>((*HeaderObj)->GetNumberField(TEXT("PlayTimeSeconds")));
		DisplayName = (*HeaderObj)->GetStringField(TEXT("DisplayName"));
	}

	UE_LOG(LogAIWorld, Display, TEXT("[SaveManager] Successfully loaded game state from %s (DisplayName: %s)"), *TargetFilePath, *DisplayName);

	if (AAIWorldHUD* AIHUD = PC ? Cast<AAIWorldHUD>(PC->GetHUD()) : nullptr)
	{
		FString ToastMsg = FString::Printf(TEXT("【系统读取】进度加载成功：%s"), *DisplayName);
		AIHUD->ShowNotification(ToastMsg, FLinearColor(1.0f, 0.85f, 0.25f));
	}

	return true;
}

bool UAIWorldSaveManager::DeleteSaveSlot(const FString& SlotName)
{
	FString TargetFilePath = GetSaveFilePath(SlotName);
	FString BakFilePath = TargetFilePath + TEXT(".bak");
	FString TempFilePath = TargetFilePath + TEXT(".tmp");

	bool bDeleted = false;
	if (FPaths::FileExists(TargetFilePath))
	{
		bDeleted = IFileManager::Get().Delete(*TargetFilePath);
	}
	if (FPaths::FileExists(BakFilePath))
	{
		IFileManager::Get().Delete(*BakFilePath);
	}
	if (FPaths::FileExists(TempFilePath))
	{
		IFileManager::Get().Delete(*TempFilePath);
	}

	UE_LOG(LogAIWorld, Display, TEXT("[SaveManager] Deleted save slot %s (Result: %d)"), *SlotName, bDeleted);
	return bDeleted;
}

bool UAIWorldSaveManager::QuickSave()
{
	return SaveGame(TEXT("QuickSave"), ESaveSlotType::Quick, TEXT("快速存档 (QuickSave)"));
}

bool UAIWorldSaveManager::QuickLoad()
{
	TArray<FAISaveSlotMetadata> Slots;
	EnumerateSaveSlots(Slots, true);

	if (Slots.Num() > 0)
	{
		// Load the most recent save slot (newest timestamp)
		return LoadGame(Slots[0].SlotName);
	}

	// Fallback to "QuickSave" if file exists
	if (FPaths::FileExists(GetSaveFilePath(TEXT("QuickSave"))))
	{
		return LoadGame(TEXT("QuickSave"));
	}

	UE_LOG(LogAIWorld, Warning, TEXT("[SaveManager] QuickLoad failed: No available save slots found"));
	return false;
}

bool UAIWorldSaveManager::TriggerAutoSave(const FString& ContextReason)
{
	FString SlotName = FString::Printf(TEXT("AutoSave_%02d"), AutoSaveIndex);
	FString ReasonText = ContextReason.IsEmpty() ? TEXT("探索推进") : ContextReason;
	FString DisplayName = FString::Printf(TEXT("自动存档 %d · %s"), AutoSaveIndex, *ReasonText);

	bool bSuccess = SaveGame(SlotName, ESaveSlotType::Auto, DisplayName);
	if (bSuccess)
	{
		// Cycle rolling index (1 -> 2 -> 3 -> 1)
		AutoSaveIndex = (AutoSaveIndex % 3) + 1;
	}
	return bSuccess;
}
