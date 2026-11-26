// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/CWSaveManager.h"
#include "Core/CWGameModeBase.h"
#include "Character/CWCharacter.h"
#include "Character/CWNPCCharacter.h"
#include "Simulation/SpecialStatsComponent.h"
#include "Inventory/CWItemActor.h"
#include "Simulation/WorldSimulation.h"
#include "Simulation/WorldState.h"
#include "Core/CWHUD.h"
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
#include "Core/CWLog.h"

UCWSaveManager::UCWSaveManager()
{
	AccumulatedPlayTime = 0.0f;
	AutoSaveIndex = 1;
	NextManualSlotIndex = 1;
}

UCWSaveManager* UCWSaveManager::Get(const UObject* WorldContextObject)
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

	if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
	{
		if (GM->SaveManager)
		{
			return GM->SaveManager;
		}
	}

	// 针对无 GameMode 的独立单元测试或极早期调用的单例降级兜底
	static TWeakObjectPtr<UCWSaveManager> FallbackManager;
	if (!FallbackManager.IsValid() || FallbackManager->CachedWorld != World)
	{
		UCWSaveManager* NewManager = NewObject<UCWSaveManager>(World);
		NewManager->Initialize(World);
		FallbackManager = NewManager;
	}
	return FallbackManager.Get();
}

void UCWSaveManager::Initialize(UWorld* InWorld)
{
	CachedWorld = InWorld;
	AccumulatedPlayTime = 0.0f;
	IFileManager::Get().MakeDirectory(*GetSaveDirectory(), true);
}

void UCWSaveManager::TickPlayTime(float DeltaSeconds)
{
	if (DeltaSeconds > 0.0f)
	{
		AccumulatedPlayTime += DeltaSeconds;
	}
}

FString UCWSaveManager::GetSaveDirectory() const
{
	return FPaths::ProjectSavedDir() / TEXT("SaveGames");
}

FString UCWSaveManager::GetSaveFilePath(const FString& SlotName) const
{
	FString CleanSlot = SlotName;
	if (CleanSlot.EndsWith(TEXT(".json")))
	{
		CleanSlot = FPaths::GetBaseFilename(CleanSlot);
	}
	return GetSaveDirectory() / (CleanSlot + TEXT(".json"));
}

FString UCWSaveManager::FormatPlayTime(float TotalSeconds)
{
	int32 TotalSec = FMath::Max(0, FMath::FloorToInt(TotalSeconds));
	int32 Hours = TotalSec / 3600;
	int32 Minutes = (TotalSec % 3600) / 60;
	int32 Seconds = TotalSec % 60;
	return FString::Printf(TEXT("%02d:%02d:%02d"), Hours, Minutes, Seconds);
}

FString UCWSaveManager::FormatTimestamp(int64 UnixTimestamp)
{
	FDateTime DateTime = FDateTime::FromUnixTimestamp(UnixTimestamp);
	return DateTime.ToString(TEXT("%Y-%m-%d %H:%M:%S"));
}

uint32 UCWSaveManager::ComputePayloadChecksum(const FString& PayloadJson)
{
	return FCrc::StrCrc32(*PayloadJson);
}

FString UCWSaveManager::ResolveLocationName(const FVector& Location) const
{
	struct FPOIEntry
	{
		FString Name;
		FVector Pos;
		float Radius;
	};

	// 预设城镇关键地标兴趣点半径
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

bool UCWSaveManager::ReadSaveHeader(const FString& FilePath, FCWSaveSlotMetadata& OutMeta)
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

	// 情况 A: 现代老滚式结构化 Header 头部解析
	const TSharedPtr<FJsonObject>* HeaderObj;
	if (RootObject->TryGetObjectField(TEXT("Header"), HeaderObj) && HeaderObj && (*HeaderObj).IsValid())
	{
		int32 SaveVer = 2;
		(*HeaderObj)->TryGetNumberField(TEXT("SaveVersion"), SaveVer);
		OutMeta.SaveVersion = SaveVer;

		(*HeaderObj)->TryGetStringField(TEXT("SlotName"), OutMeta.SlotName);
		FString TypeStr;
		(*HeaderObj)->TryGetStringField(TEXT("SaveType"), TypeStr);
		if (TypeStr == TEXT("Quick")) OutMeta.SaveType = ESaveSlotType::Quick;
		else if (TypeStr == TEXT("Auto")) OutMeta.SaveType = ESaveSlotType::Auto;
		else OutMeta.SaveType = ESaveSlotType::Manual;

		(*HeaderObj)->TryGetStringField(TEXT("DisplayName"), OutMeta.DisplayName);
		double RealTime = 0.0;
		(*HeaderObj)->TryGetNumberField(TEXT("RealTimestamp"), RealTime);
		OutMeta.RealTimestamp = static_cast<int64>(RealTime);
		(*HeaderObj)->TryGetStringField(TEXT("DateFormatted"), OutMeta.DateFormatted);

		double PlayTimeSec = 0.0;
		(*HeaderObj)->TryGetNumberField(TEXT("PlayTimeSeconds"), PlayTimeSec);
		OutMeta.PlayTimeSeconds = static_cast<float>(PlayTimeSec);
		(*HeaderObj)->TryGetStringField(TEXT("PlayTimeFormatted"), OutMeta.PlayTimeFormatted);

		(*HeaderObj)->TryGetStringField(TEXT("CharacterName"), OutMeta.CharacterName);
		int32 CharLevel = 1;
		(*HeaderObj)->TryGetNumberField(TEXT("CharacterLevel"), CharLevel);
		OutMeta.CharacterLevel = CharLevel;

		double HealthNum = 100.0, MaxHealthNum = 100.0;
		(*HeaderObj)->TryGetNumberField(TEXT("Health"), HealthNum);
		(*HeaderObj)->TryGetNumberField(TEXT("MaxHealth"), MaxHealthNum);
		OutMeta.Health = static_cast<float>(HealthNum);
		OutMeta.MaxHealth = static_cast<float>(MaxHealthNum);

		(*HeaderObj)->TryGetStringField(TEXT("LocationName"), OutMeta.LocationName);
		(*HeaderObj)->TryGetStringField(TEXT("ActiveQuestSummary"), OutMeta.ActiveQuestSummary);
		OutMeta.bIsCorrupted = false;
		return true;
	}

	// 情况 B: 扁平化老版本兼容回退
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

void UCWSaveManager::EnumerateSaveSlots(TArray<FCWSaveSlotMetadata>& OutSlots, bool bSortByTimestamp)
{
	OutSlots.Empty();
	FString SaveDir = GetSaveDirectory();

	TArray<FString> FoundFiles;
	IFileManager::Get().FindFiles(FoundFiles, *SaveDir, TEXT("*.json"));

	for (const FString& FileName : FoundFiles)
	{
		// 忽略临时文件与备份文件
		if (FileName.Contains(TEXT(".tmp")) || FileName.Contains(TEXT(".bak")))
		{
			continue;
		}

		FString FullPath = SaveDir / FileName;
		FCWSaveSlotMetadata Meta;
		if (ReadSaveHeader(FullPath, Meta))
		{
			OutSlots.Add(Meta);
		}
	}

	// 按真实时间戳降序排序（最新存档居首）
	if (bSortByTimestamp)
	{
		OutSlots.Sort([](const FCWSaveSlotMetadata& A, const FCWSaveSlotMetadata& B) {
			return A.RealTimestamp > B.RealTimestamp;
		});
	}

	CachedMetadataList = OutSlots;
}

FString UCWSaveManager::GenerateNewManualSlotName()
{
	TArray<FCWSaveSlotMetadata> Slots;
	EnumerateSaveSlots(Slots, false);

	int32 MaxIdx = 0;
	for (const FCWSaveSlotMetadata& Slot : Slots)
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

bool UCWSaveManager::SaveGame(const FString& SlotName, ESaveSlotType SaveType, const FString& CustomDisplayName)
{
	UWorld* World = CachedWorld.IsValid() ? CachedWorld.Get() : (GetWorld() ? GetWorld() : nullptr);
	if (!World)
	{
		UE_LOG(LogCW, Warning, TEXT("[SaveManager] 保存失败：World 指针为空"));
		return false;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		UE_LOG(LogCW, Warning, TEXT("[SaveManager] 保存失败：WorldSimulation 或 WorldState 尚未就绪"));
		return false;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;

	// 1. 采集玩家核心状态与 SPECIAL 属性
	FCWPlayerSaveRecord PlayerRec;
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

		PlayerRec.bIsStealthMode = PlayerChar->IsInStealthMode();

		// 同步更新 WorldState 中 Player_Pawn 的位移增量快照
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

	// 2. 导出因果权威世界模拟器增量快照
	FString WorldDeltaJson;
	if (!GM->WorldSimulation->ExportDeltaSave(WorldDeltaJson))
	{
		UE_LOG(LogCW, Error, TEXT("[SaveManager] 导出 WorldSimulation 增量存档失败"));
		return false;
	}

	TSharedPtr<FJsonObject> WorldDeltaObj;
	TSharedRef<TJsonReader<>> DeltaReader = TJsonReaderFactory<>::Create(WorldDeltaJson);
	FJsonSerializer::Deserialize(DeltaReader, WorldDeltaObj);

	// 3. 采集世界所有 NPC 的状态记录（位置、血量、存活、行为包、对话节点、着色）
	TArray<TSharedPtr<FJsonValue>> NPCArray;
	for (TActorIterator<ACWNPCCharacter> NPCIt(World); NPCIt; ++NPCIt)
	{
		ACWNPCCharacter* NPC = *NPCIt;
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

	// 4. 采集地面物理动态道具状态（休眠状态、坐标、原主）
	TArray<TSharedPtr<FJsonValue>> ItemArray;
	for (TActorIterator<ACWItemActor> ItemIt(World); ItemIt; ++ItemIt)
	{
		ACWItemActor* Item = *ItemIt;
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

	// 5. 采集关卡交互实体道具状态（如北门哨卡路障开启状态）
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

	// 6. 装配完整 Payload 数据包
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

	PlayerObj->SetBoolField(TEXT("bIsStealthMode"), PlayerRec.bIsStealthMode);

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

	// 7. 装配老滚式轻量级 Header 元数据块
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

	// 8. 组装根对象并执行原子磁盘写入 (.tmp -> .bak -> target)
	TSharedRef<FJsonObject> RootObject = MakeShared<FJsonObject>();
	RootObject->SetObjectField(TEXT("Header"), HeaderObj);
	RootObject->SetObjectField(TEXT("Payload"), PayloadObj);

	// 平铺镜像字段（向后兼容基准测试套件断言）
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
		UE_LOG(LogCW, Error, TEXT("[SaveManager] 序列化 RootObject 至 JSON 失败"));
		return false;
	}

	FString TargetFilePath = GetSaveFilePath(SlotName);
	FString TempFilePath = TargetFilePath + TEXT(".tmp");
	FString BakFilePath = TargetFilePath + TEXT(".bak");

	// 确保存档根目录存在
	IFileManager::Get().MakeDirectory(*GetSaveDirectory(), true);

	// 步骤一：先写入临时文件，杜绝写入中断导致源文件损坏
	if (!FFileHelper::SaveStringToFile(FullJsonString, *TempFilePath))
	{
		UE_LOG(LogCW, Error, TEXT("[SaveManager] 写入临时存档文件失败: %s"), *TempFilePath);
		return false;
	}

	// 步骤二：校验临时文件完整性
	if (!FPaths::FileExists(TempFilePath) || IFileManager::Get().FileSize(*TempFilePath) <= 0)
	{
		UE_LOG(LogCW, Error, TEXT("[SaveManager] 临时存档文件校验失败 (%s)"), *TempFilePath);
		IFileManager::Get().Delete(*TempFilePath);
		return false;
	}

	// 步骤三：若已有旧存档，先行生成 .bak 备份副本
	if (FPaths::FileExists(TargetFilePath))
	{
		IFileManager::Get().Copy(*BakFilePath, *TargetFilePath);
	}

	// 步骤四：原子移动覆盖正式存档文件
	if (!IFileManager::Get().Move(*TargetFilePath, *TempFilePath, true, true))
	{
		UE_LOG(LogCW, Error, TEXT("[SaveManager] 原子移动临时存档至正式目标失败: %s"), *TargetFilePath);
		return false;
	}

	UE_LOG(LogCW, Display, TEXT("[SaveManager] 游戏进度成功保存至 %s (槽位: %s, 标题: %s, 大小: %lld 字节)"),
		*TargetFilePath, *SlotName, *FinalDisplayName, IFileManager::Get().FileSize(*TargetFilePath));

	if (ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
	{
		FString ToastMsg = FString::Printf(TEXT("【系统存档】游戏进度已成功储存：%s"), *FinalDisplayName);
		AIHUD->ShowNotification(ToastMsg, FLinearColor(0.2f, 1.0f, 0.45f));
	}

	return true;
}

bool UCWSaveManager::LoadGame(const FString& SlotName)
{
	UWorld* World = CachedWorld.IsValid() ? CachedWorld.Get() : (GetWorld() ? GetWorld() : nullptr);
	if (!World)
	{
		UE_LOG(LogCW, Warning, TEXT("[SaveManager] 读取失败：World 为空"));
		return false;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		UE_LOG(LogCW, Warning, TEXT("[SaveManager] 读取失败：WorldSimulation 或 WorldState 尚未就绪"));
		return false;
	}

	FString TargetFilePath = GetSaveFilePath(SlotName);
	FString BakFilePath = TargetFilePath + TEXT(".bak");

	// 若主存档不存在，尝试从 .bak 备份中回溯恢复
	if (!FPaths::FileExists(TargetFilePath))
	{
		if (FPaths::FileExists(BakFilePath))
		{
			UE_LOG(LogCW, Warning, TEXT("[SaveManager] 主存档缺失，自动从备份副本 %s 中回溯恢复"), *BakFilePath);
			IFileManager::Get().Copy(*TargetFilePath, *BakFilePath);
		}
		else
		{
			UE_LOG(LogCW, Warning, TEXT("[SaveManager] 未找到存档文件: %s"), *TargetFilePath);
			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				if (ACWHUD* AIHUD = Cast<ACWHUD>(PC->GetHUD()))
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
		UE_LOG(LogCW, Error, TEXT("[SaveManager] 读取存档文件失败: %s"), *TargetFilePath);
		return false;
	}

	TSharedPtr<FJsonObject> RootObject;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonContent);
	bool bDeserializeSuccess = FJsonSerializer::Deserialize(Reader, RootObject) && RootObject.IsValid();

	// P0-3: 校验和检查 (Checksum Validation)
	bool bChecksumMatch = true;
	if (bDeserializeSuccess)
	{
		const TSharedPtr<FJsonObject>* HeaderCheckObj;
		if (RootObject->TryGetObjectField(TEXT("Header"), HeaderCheckObj) && HeaderCheckObj && (*HeaderCheckObj).IsValid())
		{
			double StoredChecksumVal = 0.0;
			if ((*HeaderCheckObj)->TryGetNumberField(TEXT("Checksum"), StoredChecksumVal) && StoredChecksumVal != 0.0)
			{
				const uint32 StoredChecksum = static_cast<uint32>(StoredChecksumVal);
				const TSharedPtr<FJsonObject>* PayloadCheckObj;
				if (RootObject->TryGetObjectField(TEXT("Payload"), PayloadCheckObj) && PayloadCheckObj && (*PayloadCheckObj).IsValid())
				{
					FString LoadedPayloadString;
					TSharedRef<TJsonWriter<>> PayloadWriter = TJsonWriterFactory<>::Create(&LoadedPayloadString);
					FJsonSerializer::Serialize((*PayloadCheckObj).ToSharedRef(), PayloadWriter);
					const uint32 ComputedChecksum = ComputePayloadChecksum(LoadedPayloadString);
					if (ComputedChecksum != StoredChecksum)
					{
						UE_LOG(LogCW, Warning, TEXT("[SaveManager] 存档校验和不匹配 (存储值: %u, 计算值: %u)，触发备份恢复: %s"),
							StoredChecksum, ComputedChecksum, *SlotName);
						bChecksumMatch = false;
					}
				}
			}
		}
	}

	if (!bDeserializeSuccess || !bChecksumMatch)
	{
		// 主文件损坏或校验和失败时自动尝试从 .bak 容灾恢复
		if (FPaths::FileExists(BakFilePath))
		{
			UE_LOG(LogCW, Warning, TEXT("[SaveManager] 主存档已损坏或被篡改，启动自动容灾恢复: %s"), *BakFilePath);
			FFileHelper::LoadFileToString(JsonContent, *BakFilePath);
			Reader = TJsonReaderFactory<>::Create(JsonContent);
			if (!FJsonSerializer::Deserialize(Reader, RootObject) || !RootObject.IsValid())
			{
				UE_LOG(LogCW, Error, TEXT("[SaveManager] 备份镜像同样损坏，无法恢复！"));
				return false;
			}
			// 自动修复主存档文件
			IFileManager::Get().Copy(*TargetFilePath, *BakFilePath, true);
		}
		else
		{
			UE_LOG(LogCW, Error, TEXT("[SaveManager] 反序列化 JSON 失败且无备份: %s"), *TargetFilePath);
			return false;
		}
	}

	// 1. 恢复 WorldSimulation 增量因果状态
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
		bWorldRestored = GM->WorldSimulation->ImportDeltaSave(JsonContent);
	}

	if (!bWorldRestored)
	{
		UE_LOG(LogCW, Error, TEXT("[SaveManager] ImportDeltaSave 执行失败: %s"), *TargetFilePath);
		return false;
	}

	// 2. 恢复玩家实体坐标与 SPECIAL 属性
	APlayerController* PC = World->GetFirstPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;

	if (PlayerChar)
	{
		bool bPlayerHandledFromPayload = false;
		if (PayloadObj && PayloadObj->IsValid())
		{
			const TSharedPtr<FJsonObject>* PlayerJson;
			if ((*PayloadObj)->TryGetObjectField(TEXT("Player"), PlayerJson) && PlayerJson->IsValid())
			{
				bPlayerHandledFromPayload = true;
				double PLocX = 0, PLocY = 0, PLocZ = 0;
				(*PlayerJson)->TryGetNumberField(TEXT("LocX"), PLocX);
				(*PlayerJson)->TryGetNumberField(TEXT("LocY"), PLocY);
				(*PlayerJson)->TryGetNumberField(TEXT("LocZ"), PLocZ);
				FVector Pos(PLocX, PLocY, PLocZ);

				double PPitch = 0, PYaw = 0, PRoll = 0;
				(*PlayerJson)->TryGetNumberField(TEXT("Pitch"), PPitch);
				(*PlayerJson)->TryGetNumberField(TEXT("Yaw"), PYaw);
				(*PlayerJson)->TryGetNumberField(TEXT("Roll"), PRoll);
				FRotator Rot(PPitch, PYaw, PRoll);
				PlayerChar->SetActorLocationAndRotation(Pos, Rot, false, nullptr, ETeleportType::ResetPhysics);

				if (PlayerChar->GetCharacterMovement())
				{
					int32 Mode = 1;
					if ((*PlayerJson)->TryGetNumberField(TEXT("MovementMode"), Mode))
					{
						PlayerChar->GetCharacterMovement()->SetMovementMode(static_cast<EMovementMode>(Mode));
					}
				}

				if (PlayerChar->SpecialStats)
				{
					(*PlayerJson)->TryGetNumberField(TEXT("Strength"), PlayerChar->SpecialStats->Strength);
					(*PlayerJson)->TryGetNumberField(TEXT("Perception"), PlayerChar->SpecialStats->Perception);
					(*PlayerJson)->TryGetNumberField(TEXT("Endurance"), PlayerChar->SpecialStats->Endurance);
					(*PlayerJson)->TryGetNumberField(TEXT("Charisma"), PlayerChar->SpecialStats->Charisma);
					(*PlayerJson)->TryGetNumberField(TEXT("Intelligence"), PlayerChar->SpecialStats->Intelligence);
					(*PlayerJson)->TryGetNumberField(TEXT("Agility"), PlayerChar->SpecialStats->Agility);
					(*PlayerJson)->TryGetNumberField(TEXT("Luck"), PlayerChar->SpecialStats->Luck);

					(*PlayerJson)->TryGetNumberField(TEXT("CharacterLevel"), PlayerChar->SpecialStats->CharacterLevel);
					(*PlayerJson)->TryGetNumberField(TEXT("CurrentXP"), PlayerChar->SpecialStats->CurrentXP);
					(*PlayerJson)->TryGetNumberField(TEXT("UnassignedSkillPoints"), PlayerChar->SpecialStats->UnassignedSkillPoints);

					double PHPVal = 100.0, PAPVal = 100.0;
					if ((*PlayerJson)->TryGetNumberField(TEXT("CurrentHealth"), PHPVal))
					{
						PlayerChar->SpecialStats->CurrentHealth = static_cast<float>(PHPVal);
						if (GM && GM->WorldSimulation)
						{
							GM->WorldSimulation->SyncEntityHealth(FName(TEXT("Player")), PlayerChar->SpecialStats->CurrentHealth);
						}
						else if (GM && GM->WorldState)
						{
							GM->WorldState->SetEntityHealth(FName(TEXT("Player")), PlayerChar->SpecialStats->CurrentHealth);
						}
						PlayerChar->SpecialStats->OnSpecialStatsChanged.Broadcast();
					}
					if ((*PlayerJson)->TryGetNumberField(TEXT("CurrentActionPoints"), PAPVal))
					{
						PlayerChar->SpecialStats->CurrentActionPoints = static_cast<float>(PAPVal);
					}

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

					if ((*PlayerJson)->HasField(TEXT("bIsStealthMode")))
					{
						PlayerChar->SetStealthMode((*PlayerJson)->GetBoolField(TEXT("bIsStealthMode")));
					}
				}
			}
		}

		if (!bPlayerHandledFromPayload)
		{
			// 扁平回退：从 ActorDeltas 恢复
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

		// 复位角色网格姿态与着色 (若处于潜行模式则保持半蹲偏移)
		if (PlayerChar->AvatarMesh)
		{
			if (!PlayerChar->IsInStealthMode())
			{
				PlayerChar->AvatarMesh->SetRelativeLocation(FVector::ZeroVector);
				PlayerChar->AvatarMesh->SetRelativeRotation(FRotator::ZeroRotator);
			}
			if (UMaterialInstanceDynamic* DynMat = Cast<UMaterialInstanceDynamic>(PlayerChar->AvatarMesh->GetMaterial(0)))
			{
				DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.5f, 0.85f));
			}
		}

		// 重新计算负重与移动约束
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

	// 3. 恢复所有 NPC 状态记录
	if (PayloadObj && PayloadObj->IsValid())
	{
		const TArray<TSharedPtr<FJsonValue>>* NPCArray;
		if ((*PayloadObj)->TryGetArrayField(TEXT("NPCs"), NPCArray))
		{
			for (const auto& Val : *NPCArray)
			{
				TSharedPtr<FJsonObject> NPCObj = Val->AsObject();
				if (!NPCObj.IsValid()) continue;

				FString InIDStr;
				if (!NPCObj->TryGetStringField(TEXT("NPCID"), InIDStr)) continue;
				FName InID(*InIDStr);

				for (TActorIterator<ACWNPCCharacter> NPCIt(World); NPCIt; ++NPCIt)
				{
					ACWNPCCharacter* NPC = *NPCIt;
					if (NPC && NPC->NPCID == InID)
					{
						double NLocX = 0, NLocY = 0, NLocZ = 0;
						NPCObj->TryGetNumberField(TEXT("LocX"), NLocX);
						NPCObj->TryGetNumberField(TEXT("LocY"), NLocY);
						NPCObj->TryGetNumberField(TEXT("LocZ"), NLocZ);
						FVector Pos(NLocX, NLocY, NLocZ);

						double NPitch = 0, NYaw = 0, NRoll = 0;
						NPCObj->TryGetNumberField(TEXT("Pitch"), NPitch);
						NPCObj->TryGetNumberField(TEXT("Yaw"), NYaw);
						NPCObj->TryGetNumberField(TEXT("Roll"), NRoll);
						FRotator Rot(NPitch, NYaw, NRoll);
						NPC->SetActorLocationAndRotation(Pos, Rot, false, nullptr, ETeleportType::ResetPhysics);

						bool bDead = false;
						NPCObj->TryGetBoolField(TEXT("bIsDead"), bDead);
						if (bDead && !NPC->IsDead())
						{
							NPC->Die();
						}
						else if (!bDead && NPC->IsDead())
						{
							// P1-1: 读档复活同步权威世界状态
							NPC->Revive();
						}

						if (NPCObj->HasField(TEXT("CurrentHealth")) && NPC->SpecialStats)
						{
							double NpcHP = 100.0;
							if (NPCObj->TryGetNumberField(TEXT("CurrentHealth"), NpcHP))
							{
								NPC->SpecialStats->CurrentHealth = static_cast<float>(NpcHP);
								if (!bDead && GM)
								{
									if (GM->WorldSimulation)
									{
										GM->WorldSimulation->SyncEntityHealth(NPC->NPCID, NPC->SpecialStats->CurrentHealth);
									}
									else if (GM->WorldState)
									{
										GM->WorldState->SetEntityHealth(NPC->NPCID, NPC->SpecialStats->CurrentHealth);
									}
								}
								NPC->SpecialStats->OnSpecialStatsChanged.Broadcast();
							}
						}

						if (NPCObj->HasField(TEXT("BehaviorPackage")))
						{
							int32 PkgVal = 0;
							if (NPCObj->TryGetNumberField(TEXT("BehaviorPackage"), PkgVal))
							{
								ENPCBehaviorPackage Pkg = static_cast<ENPCBehaviorPackage>(PkgVal);
								NPC->DispatchBehaviorPackage(Pkg);
							}
						}

						if (NPCObj->HasField(TEXT("CurrentDialogueNode")))
						{
							FString NodeStr;
							if (NPCObj->TryGetStringField(TEXT("CurrentDialogueNode"), NodeStr))
							{
								NPC->CurrentDialogueNode = FName(*NodeStr);
							}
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
		for (TActorIterator<ACWNPCCharacter> NPCIt(World); NPCIt; ++NPCIt)
		{
			ACWNPCCharacter* NPC = *NPCIt;
			if (NPC)
			{
				bool bDead = GM->WorldState->DeadEntities.Contains(NPC->NPCID);
				if (bDead && !NPC->IsDead()) NPC->Die();
				else if (!bDead && NPC->IsDead()) NPC->Revive();
			}
		}
	}

	// 4. 恢复地面物品可见性与休眠
	TArray<FItemStack> GroundStacks;
	if (const FItemStackContainer* GroundCont = GM->WorldState->Containers.Find(FName(TEXT("Ground"))))
	{
		GroundStacks = GroundCont->Stacks;
	}

	for (TActorIterator<ACWItemActor> It(World); It; ++It)
	{
		ACWItemActor* ItemActor = *It;
		if (ItemActor)
		{
			bool bStillOnGround = GroundStacks.ContainsByPredicate([ItemActor](const FItemStack& S) {
				return S.ItemID == ItemActor->ItemUniqueId && S.Count > 0;
			});
			ItemActor->SetActorHiddenInGame(!bStillOnGround);
			ItemActor->SetActorEnableCollision(bStillOnGround);
		}
	}

	// 5. 恢复关卡交互路障状态 (NorthGateBarrier)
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

	// 6. 恢复累计游玩时间
	const TSharedPtr<FJsonObject>* HeaderObj;
	FString DisplayName = SlotName;
	if (RootObject->TryGetObjectField(TEXT("Header"), HeaderObj) && HeaderObj->IsValid())
	{
		AccumulatedPlayTime = static_cast<float>((*HeaderObj)->GetNumberField(TEXT("PlayTimeSeconds")));
		DisplayName = (*HeaderObj)->GetStringField(TEXT("DisplayName"));
	}

	UE_LOG(LogCW, Display, TEXT("[SaveManager] 游戏进度成功读取恢复: %s (标题: %s)"), *TargetFilePath, *DisplayName);

	if (ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
	{
		FString ToastMsg = FString::Printf(TEXT("【系统读取】进度加载成功：%s"), *DisplayName);
		AIHUD->ShowNotification(ToastMsg, FLinearColor(1.0f, 0.85f, 0.25f));
	}

	return true;
}

bool UCWSaveManager::DeleteSaveSlot(const FString& SlotName)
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

	UE_LOG(LogCW, Display, TEXT("[SaveManager] 删除存档槽位 %s (结果: %d)"), *SlotName, bDeleted);
	return bDeleted;
}

bool UCWSaveManager::QuickSave()
{
	return SaveGame(TEXT("QuickSave"), ESaveSlotType::Quick, TEXT("快速存档 (QuickSave)"));
}

bool UCWSaveManager::QuickLoad()
{
	TArray<FCWSaveSlotMetadata> Slots;
	EnumerateSaveSlots(Slots, true);

	if (Slots.Num() > 0)
	{
		// 自动寻找并恢复时间戳最新的存档
		return LoadGame(Slots[0].SlotName);
	}

	// 保底寻找 QuickSave 槽位
	if (FPaths::FileExists(GetSaveFilePath(TEXT("QuickSave"))))
	{
		return LoadGame(TEXT("QuickSave"));
	}

	UE_LOG(LogCW, Warning, TEXT("[SaveManager] QuickLoad 失败：未检索到任何有效可用存档"));
	return false;
}

bool UCWSaveManager::TriggerAutoSave(const FString& ContextReason)
{
	FString SlotName = FString::Printf(TEXT("AutoSave_%02d"), AutoSaveIndex);
	FString ReasonText = ContextReason.IsEmpty() ? TEXT("探索推进") : ContextReason;
	FString DisplayName = FString::Printf(TEXT("自动存档 %d · %s"), AutoSaveIndex, *ReasonText);

	bool bSuccess = SaveGame(SlotName, ESaveSlotType::Auto, DisplayName);
	if (bSuccess)
	{
		// 3 槽位 FIFO 自动轮转 (1 -> 2 -> 3 -> 1)
		AutoSaveIndex = (AutoSaveIndex % 3) + 1;
	}
	return bSuccess;
}
