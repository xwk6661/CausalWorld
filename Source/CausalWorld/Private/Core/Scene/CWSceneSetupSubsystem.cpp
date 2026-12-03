// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/Scene/CWSceneSetupSubsystem.h"
#include "Core/Scene/CWTownSceneBuilder.h"
#include "Core/Scene/CWArenaSceneBuilder.h"
#include "Core/Scene/CWMirehavenSceneBuilder.h"
#include "Core/Scene/CWSceneDefinitionDataAsset.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWHUD.h"
#include "Core/CWLog.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWWorldClockSubsystem.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "Interaction/CWInteractableActor.h"
#include "Character/CWNPCCharacter.h"
#include "Character/CWCharacter.h"
#include "AI/CWAIController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "EngineUtils.h"

void UCWSceneSetupSubsystem::SetupTownSandbox(ACWGameModeBase* GM) { UCWTownSceneBuilder::BuildTownScene(GM); }
void UCWSceneSetupSubsystem::SetupCombatArena(ACWGameModeBase* GM) { UCWArenaSceneBuilder::BuildArenaScene(GM); }
void UCWSceneSetupSubsystem::SetupMirehavenAbbey(ACWGameModeBase* GM) { UCWMirehavenSceneBuilder::BuildMirehavenScene(GM); }

bool UCWSceneSetupSubsystem::SetupFromDefinition(ACWGameModeBase* GM, const UCWSceneDefinitionDataAsset* Definition)
{
	if (!GM || !Definition)
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	// ---------------- 1. 世界状态复位与初始播种（全部经由单写者） ----------------
	if (GM->WorldSimulation)
	{
		GM->WorldSimulation->ResetWorldState();

		if (Definition->StartingCoins > 0)
		{
			FCWItemStack Coins(FName(TEXT("Item_PlayerCoins")), Definition->StartingCoins, false, FName(TEXT("Player")), 0.01f, 1);
			GM->WorldSimulation->AddItemStack(FName(TEXT("Player_Inventory")), Coins);
		}

		for (const TPair<FName, FString>& Truth : Definition->WorldTruthSeeds)
		{
			GM->WorldSimulation->SetWorldTruth(Truth.Key, Truth.Value);
		}
	}

	if (Definition->CrisisSeconds > 0.0f)
	{
		if (UCWWorldClockSubsystem* Clock = World->GetSubsystem<UCWWorldClockSubsystem>())
		{
			Clock->StartCrisisCountdown(Definition->CrisisSeconds);
		}
	}

	// ---------------- 2. 兜底地面（关卡已有静态地面时不重复生成，避免 Z-Fighting） ----------------
	bool bHasFloor = false;
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		AStaticMeshActor* SMA = *It;
		if (SMA && (SMA->ActorHasTag(FName(TEXT("MinimalFloor"))) || SMA->GetName().Contains(TEXT("Floor"))))
		{
			bHasFloor = true;
			break;
		}
	}
	if (!bHasFloor)
	{
		if (UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
		{
			AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(Definition->GroundCenter, FRotator::ZeroRotator);
			if (Floor && Floor->GetStaticMeshComponent())
			{
				Floor->Tags.Add(FName(TEXT("MinimalFloor")));
				Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				Floor->GetStaticMeshComponent()->SetStaticMesh(CubeMesh);
				// 默认 Cube 为 100cm 立方体，因此缩放 = 半尺寸 * 2 / 100
				Floor->GetStaticMeshComponent()->SetWorldScale3D(FVector(
					Definition->GroundExtent.X * 2.0f / 100.0f,
					Definition->GroundExtent.Y * 2.0f / 100.0f,
					0.5f));
			}
		}
	}

	// ---------------- 3. 玩家落位（空白关卡兜底；已烘焙 PlayerStart 时仅做校正） ----------------
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		if (APawn* Pawn = PC->GetPawn())
		{
			Pawn->SetActorLocation(Definition->PlayerStartLocation, false, nullptr, ETeleportType::TeleportPhysics);
			PC->SetControlRotation(FRotator(0.0f, Definition->PlayerStartYaw, 0.0f));
		}
	}

	// ---------------- 4. NPC 装配（Find-Or-Spawn，支持编辑态实例复用） ----------------
	auto BuildRuleSet = [](ACWNPCCharacter* NPC, const FCWSceneNPCSpec& Spec) -> UCWActionRuleSetDataAsset*
	{
		UCWActionRuleSetDataAsset* RuleSet = NewObject<UCWActionRuleSetDataAsset>(NPC);
		RuleSet->NPCID = Spec.NPCID;
		if (const UEnum* VerbEnum = StaticEnum<ECWWorldVerb>())
		{
			for (const FName& VerbName : Spec.AllowedVerbs)
			{
				const int64 EnumValue = VerbEnum->GetValueByNameString(VerbName.ToString());
				if (EnumValue != INDEX_NONE)
				{
					RuleSet->AllowedVerbs.Add(static_cast<ECWWorldVerb>(EnumValue));
				}
			}
		}
		RuleSet->ValidTargets = Spec.ValidTargets;
		return RuleSet;
	};

	for (const FCWSceneNPCSpec& Spec : Definition->NPCs)
	{
		if (Spec.NPCID.IsNone())
		{
			continue;
		}

		ACWNPCCharacter* NPC = nullptr;
		for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
		{
			if ((*It)->NPCID == Spec.NPCID)
			{
				NPC = *It;
				break;
			}
		}
		if (!NPC)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			NPC = World->SpawnActor<ACWNPCCharacter>(
				ACWNPCCharacter::StaticClass(),
				Spec.Location,
				FRotator(0.0f, Spec.Yaw, 0.0f),
				Params);
		}
		if (!NPC)
		{
			UE_LOG(LogCW, Warning, TEXT("[SceneDef] NPC 生成失败: %s"), *Spec.NPCID.ToString());
			continue;
		}

		NPC->NPCID = Spec.NPCID;
		NPC->DisplayName = Spec.DisplayName;
		NPC->ActionRuleSet = BuildRuleSet(NPC, Spec);
		if (!Spec.DialogueScript.IsEmpty())
		{
			NPC->DialogueScriptRelativePath = Spec.DialogueScript;
		}
		NPC->InitializeDialogue();
		if (NPC->SpecialStats)
		{
			NPC->SpecialStats->RoleName = Spec.FactionTag;
		}

		// 随身口袋：先建容器，再按数据覆写堆叠
		NPC->InitializePocketContainer();
		if (Spec.PocketItems.Num() > 0 && GM->WorldSimulation)
		{
			TArray<FCWItemStack> Stacks;
			for (const FCWSceneItemSpec& Item : Spec.PocketItems)
			{
				FCWItemStack Stack(Item.ItemID, Item.Count, Item.bStolen, Spec.NPCID, Item.UnitWeight, Item.UnitValue);
				Stack.bCanPlant = Item.bCanPlant;
				Stacks.Add(Stack);
			}
			GM->WorldSimulation->SetContainerStacks(NPC->GetPocketContainerID(), Stacks);
		}

		// 严格隔离的初始局部信念（每个 NPC 只拥有自己那一片）
		if (GM->WorldSimulation)
		{
			for (const TPair<FName, FString>& Belief : Spec.InitialBeliefs)
			{
				GM->WorldSimulation->SetIsolatedNPCBelief(
					Spec.NPCID, Belief.Key, Belief.Value, 1.0f, ECWBeliefSource::InitialKnowledge);
			}
		}

		// 默认哨位行为包，避免 NPC 站立无行为
		if (ACWAIController* AI = NPC->GetCWAIController())
		{
			FCWAIPackage SentryPkg;
			SentryPkg.PackageName = FName(*FString::Printf(TEXT("Sentry_%s"), *Spec.NPCID.ToString()));
			SentryPkg.PackageType = ECWAIPackageType::Sentry;
			SentryPkg.Priority = 10;
			SentryPkg.AnchorLocation = Spec.Location;
			SentryPkg.AcceptanceRadius = 90.0f;
			AI->RegisterPackages({ SentryPkg });
		}
	}

	// ---------------- 5. 交互实体装配 ----------------
	auto FillStackArray = [](const TArray<FCWSceneItemSpec>& Specs, FName OwnerID) -> TArray<FCWItemStack>
	{
		TArray<FCWItemStack> Stacks;
		for (const FCWSceneItemSpec& Item : Specs)
		{
			FCWItemStack Stack(Item.ItemID, Item.Count, Item.bStolen, OwnerID, Item.UnitWeight, Item.UnitValue);
			Stack.bCanPlant = Item.bCanPlant;
			Stacks.Add(Stack);
		}
		return Stacks;
	};

	for (const FCWScenePropSpec& Spec : Definition->Props)
	{
		if (Spec.PropID.IsNone())
		{
			continue;
		}

		ACWInteractableActor* Prop = nullptr;
		for (TActorIterator<ACWInteractableActor> It(World); It; ++It)
		{
			if ((*It)->InteractableID == Spec.PropID)
			{
				Prop = *It;
				break;
			}
		}
		if (!Prop)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Prop = World->SpawnActor<ACWInteractableActor>(
				ACWInteractableActor::StaticClass(),
				Spec.Location,
				FRotator(0.0f, Spec.Yaw, 0.0f),
				Params);
		}
		if (!Prop)
		{
			UE_LOG(LogCW, Warning, TEXT("[SceneDef] 交互物生成失败: %s"), *Spec.PropID.ToString());
			continue;
		}

		Prop->InteractableID = Spec.PropID;
		Prop->SetInteractableType(Spec.Type);
		Prop->DisplayName = Spec.DisplayName;
		if (!Spec.InteractVerb.IsEmpty())
		{
			Prop->InteractVerb = Spec.InteractVerb;
		}
		Prop->bIsLocked = Spec.bIsLocked;
		Prop->RequiredKeyID = Spec.RequiredKeyID;
		Prop->bAllowLockpickItem = Spec.bAllowLockpickItem;
		Prop->bRequireStealthCrouch = Spec.bRequireStealthCrouch;

		if (!Spec.PrimaryItem.ItemID.IsNone())
		{
			Prop->ContainedItemID = Spec.PrimaryItem.ItemID;
			Prop->ContainedItemDisplayName = Spec.PrimaryItemDisplayName;
			Prop->ContainedItemCount = Spec.PrimaryItem.Count;
			Prop->ContainedItemWeight = Spec.PrimaryItem.UnitWeight;
			Prop->bContainedItemStolen = Spec.PrimaryItem.bStolen;
			Prop->ContainedItemOwnerID = Spec.OwnerID;
		}
		Prop->ExtraContainedItems = FillStackArray(Spec.ExtraItems, Spec.OwnerID);

		Prop->InspectionLeadText = Spec.InspectionLead;
		Prop->InvestigationPromptText = Spec.InvestigationPrompt;
		Prop->InvestigationResultText = Spec.InvestigationResult;
		Prop->InvestigationFactID = Spec.InvestigationFactID;
	}

	// ---------------- 6. 罗盘 POI 与开场提示 ----------------
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		if (ACWHUD* HUD = Cast<ACWHUD>(PC->GetHUD()))
		{
			HUD->ClearPOIs();
			for (const FCWSceneNPCSpec& Spec : Definition->NPCs)
			{
				HUD->RegisterPOI(FName(*Spec.DisplayName.ToString()), Spec.Location + FVector(0.f, 0.f, 50.f), FLinearColor(0.45f, 0.85f, 1.0f));
			}
			HUD->ShowNotification(
				FString::Printf(TEXT("【%s】由数据资产装配完成（NPC %d / 交互物 %d）"),
					*Definition->SceneName, Definition->NPCs.Num(), Definition->Props.Num()),
				FLinearColor(0.4f, 0.95f, 0.75f),
				4.5f);
		}
	}

	UE_LOG(LogCW, Display, TEXT("[SceneDef] 《%s》装配完毕：NPC=%d，交互物=%d，起始银币=%d。"),
		*Definition->SceneName, Definition->NPCs.Num(), Definition->Props.Num(), Definition->StartingCoins);
	return true;
}
