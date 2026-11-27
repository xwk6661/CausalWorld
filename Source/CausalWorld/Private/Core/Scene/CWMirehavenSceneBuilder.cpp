// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/CWGameModeBase.h"
#include "Core/CWBenchmarkRunner.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWWeaponDataAsset.h"
#include "Combat/CWTargetingComponent.h"
#include "Combat/ICWCombatEntityInterface.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWTagMatcher.h"
#include "Simulation/Quest/CWDeclarativeQuestSubsystem.h"
#include "Dialogue/CWAgentMind.h"
#include "Dialogue/CWSemanticProvider.h"
#include "Dialogue/CWMockSemanticProvider.h"
#include "Dialogue/CWHttpSemanticProvider.h"
#include "Dialogue/CWTextAssembler.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Interaction/CWSmartObjectComponent.h"
#include "Simulation/Quest/CWPreemptiveFactTracker.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Dialogue/CWDialogueTypes.h"
#include "Character/CWNPCCharacter.h"
#include "Character/CWCharacter.h"
#include "AI/CWAIController.h"
#include "AI/CWNPCAIDataAsset.h"
#include "Core/CWSaveManager.h"
#include "Core/CWHUD.h"
#include "Inventory/CWItemActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interaction/CWInteractionComponent.h"
#include "Interaction/CWInteractableActor.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMeshActor.h"
#include "Camera/CameraActor.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "EngineUtils.h"
#include "Core/CWLog.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/App.h"

#include "Core/Scene/CWMirehavenSceneBuilder.h"

void UCWMirehavenSceneBuilder::BuildMirehavenScene(ACWGameModeBase* GM)
{
	if (!GM) { return; }

	UWorld* World = GM->GetWorld();
	if (!World)
	{
		return;
	}

	if (GM->WorldState)
	{
		GM->WorldState->ResetState();
	}

	// 1. 初始化玩家背包起始资产 (60 枚银币)
	if (GM->WorldSimulation)
	{
		FCWItemStack StartCoins(FName(TEXT("Item_PlayerCoins")), 60, false, FName(TEXT("Player")), 0.01f, 1);
		GM->WorldSimulation->AddItemStack(FName(TEXT("Player_Inventory")), StartCoins);

		// 双层真相与认知初始化：严密隔离客观 WorldTruth 与 NPC 局部认知
		GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.Culprit")), TEXT("NPC_CaravanMasterDorn"));
		GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.MessengerCause")), TEXT("AconitePoison"));
		GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.CipherBox.Destroyed")), TEXT("false"));
		GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.Player.Exonerated")), TEXT("false"));
		GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.Vent.Unlocked")), TEXT("false"));

		GM->WorldSimulation->SetNPCBelief(FName(TEXT("Belief.Vael.SuspectsPoison")), TEXT("false"));
		GM->WorldSimulation->SetNPCBelief(FName(TEXT("Belief.Player.PoisonIsAconite")), TEXT("false"));

		// 初始化 4x4 关系矩阵
		if (GM->WorldState)
		{
			GM->WorldState->RelationMatrix.Add(UCWWorldState::MakeRelationKey(FName(TEXT("NPC_InquisitorVael")), FName(TEXT("NPC_CaravanMasterDorn"))), 0);
			GM->WorldState->RelationMatrix.Add(UCWWorldState::MakeRelationKey(FName(TEXT("NPC_InquisitorVael")), FName(TEXT("NPC_AbbotCorvus"))), 25);
			GM->WorldState->RelationMatrix.Add(UCWWorldState::MakeRelationKey(FName(TEXT("NPC_AbbotCorvus")), FName(TEXT("NPC_ApothecaryNera"))), 10);
			GM->WorldState->RelationMatrix.Add(UCWWorldState::MakeRelationKey(FName(TEXT("NPC_CaravanMasterDorn")), FName(TEXT("NPC_AbbotCorvus"))), -10);
		}
	}

	// 2. 构建地面防坠兜底（若未从 .umap 加载静态地面）
	// 注：Python bake 脚本设置的是 Editor ActorLabel 与 Tag("MirehavenFloor")，运行时 GetName() 为 StaticMeshActor_X，
	// 因此必须检查 Tag 与几何包围盒，避免在已烘焙关卡中重复生成 Z=0 共面地面导致 Z-Fighting 闪烁。
	bool bHasFloor = false;
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		AStaticMeshActor* SMA = *It;
		if (!SMA)
		{
			continue;
		}
		bool bMatchFloor = SMA->ActorHasTag(FName(TEXT("MirehavenFloor")))
			|| SMA->GetName().Contains(TEXT("Mirehaven_Floor"))
			|| SMA->GetName().Contains(TEXT("Floor"));
#if WITH_EDITOR
		if (!bMatchFloor)
		{
			const FString Label = SMA->GetActorLabel();
			bMatchFloor = Label.Contains(TEXT("Mirehaven_Floor")) || Label.Contains(TEXT("Floor"));
		}
#endif
		if (!bMatchFloor)
		{
			FVector BoundsOrigin, BoundsExtent;
			SMA->GetActorBounds(false, BoundsOrigin, BoundsExtent);
			if (BoundsOrigin.Z <= 10.0f && BoundsExtent.Z <= 60.0f && (BoundsExtent.X >= 400.0f || BoundsExtent.Y >= 400.0f))
			{
				bMatchFloor = true;
			}
		}
		if (bMatchFloor)
		{
			bHasFloor = true;
			break;
		}
	}
	if (!bHasFloor)
	{
		if (UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
		{
			AStaticMeshActor* FloorActor = World->SpawnActor<AStaticMeshActor>(FVector(644.f, 0.f, -25.f), FRotator::ZeroRotator);
			if (FloorActor && FloorActor->GetStaticMeshComponent())
			{
				FloorActor->Tags.Add(FName(TEXT("MirehavenFloor")));
				FloorActor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				FloorActor->GetStaticMeshComponent()->SetStaticMesh(CubeMesh);
				FloorActor->GetStaticMeshComponent()->SetWorldScale3D(FVector(27.6f, 18.4f, 0.5f));
				if (UMaterialInterface* StoneMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/MI_Abbey_StoneFloor.MI_Abbey_StoneFloor")))
				{
					FloorActor->GetStaticMeshComponent()->SetMaterial(0, StoneMat);
				}
			}
		}
	}

	// 2.5 重置并注册《黑盐修道院》专属罗盘地标，彻底清除上一关卡城镇 POI 残留
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		if (ACWHUD* AIHUD = Cast<ACWHUD>(PC->GetHUD()))
		{
			AIHUD->ClearPOIs();
			AIHUD->RegisterPOI(FName(TEXT("修道院大堂")), FVector(391.f, 0.f, 50.f), FLinearColor(0.35f, 0.85f, 1.0f));
			AIHUD->RegisterPOI(FName(TEXT("草药地窖")), FVector(1012.f, -391.f, 50.f), FLinearColor(0.35f, 0.95f, 0.55f));
			AIHUD->RegisterPOI(FName(TEXT("马厩偏院")), FVector(1127.f, 276.f, 50.f), FLinearColor(1.0f, 0.82f, 0.28f));
			AIHUD->RegisterPOI(FName(TEXT("院长书房")), FVector(1403.f, 586.5f, 50.f), FLinearColor(0.82f, 0.52f, 1.0f));
			AIHUD->RegisterPOI(FName(TEXT("大堂壁炉")), FVector(529.f, 362.25f, 50.f), FLinearColor(1.0f, 0.42f, 0.15f));
			AIHUD->ShowNotification(TEXT("【雾锁修道院】先按 [E] 读左侧告示并勘验堂前信使尸体"), FLinearColor(0.35f, 0.90f, 1.0f), 5.0f);
		}
	}

	// 3. Find-Or-Spawn 辅助：保证既支持空白地基零资产加载，也无缝适配烘焙后的 L_MirehavenAbbey.umap
	auto FindOrSpawnProp = [World](FName PropID, ECWInteractableType Type, const FVector& Loc, const FRotator& Rot) -> ACWInteractableActor*
	{
		for (TActorIterator<ACWInteractableActor> It(World); It; ++It)
		{
			if ((*It)->InteractableID == PropID)
			{
				return *It;
			}
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACWInteractableActor* Prop = World->SpawnActor<ACWInteractableActor>(ACWInteractableActor::StaticClass(), Loc, Rot, Params);
		if (Prop)
		{
			Prop->InteractableID = PropID;
			Prop->SetInteractableType(Type);
		}
		return Prop;
	};

	auto FindOrSpawnNPC = [GM, World](FName InNPCID, const FString& DispName, FName Faction, const FVector& Loc, const FRotator& Rot) -> ACWNPCCharacter*
	{
		for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
		{
			if ((*It)->NPCID == InNPCID)
			{
				if (!(*It)->ActionRuleSet)
				{
					(*It)->ActionRuleSet = UCWActionRuleSetDataAsset::CreateMirehavenDefaultRuleSet(*It, InNPCID);
				}
				return *It;
			}
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACWNPCCharacter* NPC = World->SpawnActor<ACWNPCCharacter>(ACWNPCCharacter::StaticClass(), Loc, Rot, Params);
		if (NPC)
		{
			NPC->NPCID = InNPCID;
			NPC->DisplayName = FText::FromString(DispName);
			NPC->ActionRuleSet = UCWActionRuleSetDataAsset::CreateMirehavenDefaultRuleSet(NPC, InNPCID);
			if (NPC->SpecialStats)
			{
				NPC->SpecialStats->RoleName = Faction;
			}
			NPC->InitializePocketContainer();
			if (ACWAIController* AI = NPC->GetCWAIController())
			{
				FCWAIPackage SentryPkg;
				SentryPkg.PackageName = FName(*FString::Printf(TEXT("Sentry_%s"), *InNPCID.ToString()));
				SentryPkg.PackageType = ECWAIPackageType::Sentry;
				SentryPkg.Priority = 10;
				SentryPkg.AnchorLocation = Loc;
				SentryPkg.AcceptanceRadius = 90.0f;
				AI->RegisterPackages({ SentryPkg });
			}
		}
		return NPC;
	};

	// 4. 装配 4 名高反差原型 NPC（与烘焙关卡 1.15x 坐标完全一致）
	FindOrSpawnNPC(FName(TEXT("NPC_InquisitorVael")), TEXT("裁判官·维尔"), FName(TEXT("Faction.Guard")), FVector(391.f, -80.5f, 96.f), FRotator(0.f, 175.f, 0.f));
	FindOrSpawnNPC(FName(TEXT("NPC_AbbotCorvus")), TEXT("修道院长·科沃斯"), FName(TEXT("Faction.Official")), FVector(440.f, 145.f, 96.f), FRotator(0.f, -160.f, 0.f));
	FindOrSpawnNPC(FName(TEXT("NPC_ApothecaryNera")), TEXT("草药商·涅拉"), FName(TEXT("Faction.Merchant")), FVector(966.f, -396.75f, 96.f), FRotator(0.f, 150.f, 0.f));
	FindOrSpawnNPC(FName(TEXT("NPC_CaravanMasterDorn")), TEXT("商队领队·多恩"), FName(TEXT("Faction.Outlaw")), FVector(1104.f, 276.f, 96.f), FRotator(0.f, -145.f, 0.f));

	// 5. 装配三大分区可交互道具、遗体线索、壁炉销毁点与门禁暗道（严格使用专属性别与尺寸）
	if (ACWInteractableActor* Board = FindOrSpawnProp(FName(TEXT("Board_QuarantineDecree")), ECWInteractableType::NoticeBoard, FVector(92.f, -145.f, 0.f), FRotator(0.f, -145.f, 0.f)))
	{
		Board->DisplayName = FText::FromString(TEXT("修道院疫病封锁告示"));
		Board->InteractVerb = FText::FromString(TEXT("阅读"));
		Board->DocumentContent = FText::FromString(TEXT("【圣座封锁令】过境信使暴毙于修道院堂前，王室加密铁匣失踪。裁判官维尔全面封锁修道院，未获许可任何人不得离开！\n【脱身线索】\n1. 堂前信使遗体留有可疑药水；南侧【草药地窖】药商涅拉可辨识毒理、出售开锁器。\n2. 北侧【马厩偏院】商队领队多恩急于携货离开；【修道院长科沃斯】掌管钟楼暗道。\n3. 脱身出口：东侧【马厩后院木门】、【钟楼暗道木门】或地窖【潜行铁栅】。"));
	}

	if (ACWInteractableActor* Corpse = FindOrSpawnProp(FName(TEXT("Corpse_Messenger")), ECWInteractableType::Corpse, FVector(224.25f, 51.75f, 0.f), FRotator(0.f, 18.f, 0.f)))
	{
		Corpse->DisplayName = FText::FromString(TEXT("暴毙信使的尸体"));
		Corpse->InteractVerb = FText::FromString(TEXT("勘验"));
		Corpse->ContainedItemID = FName(TEXT("Item_SedativeVial"));
		Corpse->ContainedItemDisplayName = FText::FromString(TEXT("半瓶安神药水"));
		Corpse->ContainedItemCount = 1;
		Corpse->ContainedItemWeight = 0.4f;
		Corpse->bContainedItemStolen = false;
		Corpse->ContainedItemOwnerID = FName(TEXT("Corpse_Messenger"));
	}

	if (ACWInteractableActor* Hearth = FindOrSpawnProp(FName(TEXT("Prop_HearthFireplace")), ECWInteractableType::Fireplace, FVector(529.f, 362.25f, 0.f), FRotator(0.f, -90.f, 0.f)))
	{
		Hearth->DisplayName = FText::FromString(TEXT("修道院大堂壁炉"));
		Hearth->InteractVerb = FText::FromString(TEXT("投入销毁"));
	}

	if (ACWInteractableActor* DecoyCrate = FindOrSpawnProp(FName(TEXT("Chest_DecoyCrate")), ECWInteractableType::Chest, FVector(-207.f, 299.f, 0.f), FRotator(0.f, -30.f, 0.f)))
	{
		DecoyCrate->DisplayName = FText::FromString(TEXT("杂物贮藏木箱"));
		DecoyCrate->InteractVerb = FText::FromString(TEXT("搜寻"));
		DecoyCrate->ContainedItemID = FName(TEXT("Item_BlankDecoyBox"));
		DecoyCrate->ContainedItemDisplayName = FText::FromString(TEXT("上锁的空铁匣"));
		DecoyCrate->bContainedItemStolen = false;
		DecoyCrate->ContainedItemOwnerID = FName(TEXT("Player"));
	}

	if (ACWInteractableActor* CellarLedgerChest = FindOrSpawnProp(FName(TEXT("Chest_CellarLedger")), ECWInteractableType::Chest, FVector(1184.5f, -563.5f, 0.f), FRotator(0.f, 90.f, 0.f)))
	{
		CellarLedgerChest->DisplayName = FText::FromString(TEXT("地窖藏酒暗箱"));
		CellarLedgerChest->ContainedItemID = FName(TEXT("Item_CellarLedger"));
		CellarLedgerChest->ContainedItemDisplayName = FText::FromString(TEXT("修道院地窖私酒账本"));
		CellarLedgerChest->bContainedItemStolen = true;
		CellarLedgerChest->ContainedItemOwnerID = FName(TEXT("NPC_AbbotCorvus"));
	}

	if (ACWInteractableActor* DornCrate = FindOrSpawnProp(FName(TEXT("Chest_DornSupplyCrate")), ECWInteractableType::Chest, FVector(1276.5f, 224.25f, 0.f), FRotator(0.f, -110.f, 0.f)))
	{
		DornCrate->DisplayName = FText::FromString(TEXT("商队货车药箱"));
		DornCrate->ContainedItemID = FName(TEXT("Item_AconiteResidue"));
		DornCrate->ContainedItemDisplayName = FText::FromString(TEXT("乌头碱毒液残渣"));
		DornCrate->bContainedItemStolen = true;
		DornCrate->ContainedItemOwnerID = FName(TEXT("NPC_CaravanMasterDorn"));
	}

	if (ACWInteractableActor* StudyBox = FindOrSpawnProp(FName(TEXT("Chest_AbbotStudyBox")), ECWInteractableType::Chest, FVector(1454.75f, 546.25f, 0.f), FRotator(0.f, -90.f, 0.f)))
	{
		StudyBox->DisplayName = FText::FromString(TEXT("院长书房保险铁柜"));
		StudyBox->bIsLocked = true;
		StudyBox->RequiredKeyID = FName(TEXT("Item_StudyKey"));
		StudyBox->ContainedItemID = FName(TEXT("Item_CipherBox"));
		StudyBox->ContainedItemDisplayName = FText::FromString(TEXT("王室加密铁匣"));
		StudyBox->bContainedItemStolen = true;
		StudyBox->ContainedItemOwnerID = FName(TEXT("NPC_AbbotCorvus"));
	}

	if (ACWInteractableActor* BellGate = FindOrSpawnProp(FName(TEXT("Gate_BellTowerSecret")), ECWInteractableType::WoodDoor, FVector(690.f, 184.f, 0.f), FRotator::ZeroRotator))
	{
		BellGate->DisplayName = FText::FromString(TEXT("钟楼暗道木门"));
		BellGate->bIsLocked = true;
		BellGate->bAllowLockpickItem = false;
		BellGate->RequiredKeyID = FName(TEXT("Item_BellTowerKey"));
	}
	if (ACWInteractableActor* StudyDoor = FindOrSpawnProp(FName(TEXT("Gate_StudyDoor")), ECWInteractableType::WoodDoor, FVector(1196.f, 586.5f, 0.f), FRotator::ZeroRotator))
	{
		StudyDoor->DisplayName = FText::FromString(TEXT("院长书房门"));
		StudyDoor->bIsLocked = true;
		StudyDoor->bAllowLockpickItem = true;
		StudyDoor->RequiredKeyID = FName(TEXT("Item_StudyKey"));
	}
	if (ACWInteractableActor* VentGate = FindOrSpawnProp(FName(TEXT("Gate_CellarVent")), ECWInteractableType::VentHatch, FVector(1357.f, -506.f, 0.f), FRotator::ZeroRotator))
	{
		VentGate->DisplayName = FText::FromString(TEXT("地窖潜行铁栅"));
		VentGate->bIsLocked = true;
		VentGate->bRequireStealthCrouch = true;
		VentGate->bAllowLockpickItem = true;
		VentGate->RequiredKeyID = FName(TEXT("Item_LockpickSet"));
	}
	if (ACWInteractableActor* StableGate = FindOrSpawnProp(FName(TEXT("Gate_StableExit")), ECWInteractableType::WoodDoor, FVector(1587.f, 299.f, 0.f), FRotator::ZeroRotator))
	{
		StableGate->DisplayName = FText::FromString(TEXT("马厩后院木门"));
		StableGate->bIsLocked = true;
		StableGate->bAllowLockpickItem = false;
		StableGate->RequiredKeyID = FName(TEXT("Item_StableKey"));
	}

	// 6. 注册《黑盐修道院》声明式任务图谱 (Q1/Q2/Q3 支持跳步自愈)
	if (GM->QuestSubsystem)
	{
		auto AddNode = [GM](FName NodeID, const FString& Desc, ECWJumpablePolicy Policy)
		{
			FCWQuestCandidateNode Node;
			Node.NodeID = NodeID;
			Node.NodeHintText = FText::FromString(Desc);
			Node.JumpablePolicy = Policy;
			GM->QuestSubsystem->RegisterNode(Node);
		};
		AddNode(FName(TEXT("Q1_GatherClue")), TEXT("调查信使死因，查清安神药水与乌头碱毒物真相"), ECWJumpablePolicy::Full);
		AddNode(FName(TEXT("Q1_CaseVerdict")), TEXT("围绕毒杀案或疫病说展开听证与终局裁决"), ECWJumpablePolicy::Partial);
		AddNode(FName(TEXT("Q2_LocateBox")), TEXT("追踪失踪的王室加密铁匣真实下落"), ECWJumpablePolicy::Full);
		AddNode(FName(TEXT("Q2_DeliverOrScam")), TEXT("交还、欺诈掉包或销毁王室密匣"), ECWJumpablePolicy::Partial);
		AddNode(FName(TEXT("Q3_EscapeAbbey")), TEXT("通过正规手谕、暗道或地窖潜出封锁修道院"), ECWJumpablePolicy::Forbidden);
		GM->QuestSubsystem->LinearNodeOrder = {
			FName(TEXT("Q1_GatherClue")),
			FName(TEXT("Q1_CaseVerdict")),
			FName(TEXT("Q2_LocateBox")),
			FName(TEXT("Q2_DeliverOrScam")),
			FName(TEXT("Q3_EscapeAbbey"))
		};
		GM->QuestSubsystem->CurrentActiveNodeID = FName(TEXT("Q1_GatherClue"));
	}

	UE_LOG(LogCW, Display, TEXT("[MirehavenAbbey] 《黑盐修道院：雾锁驿站》Step 2 高密度交互沙盒装配完毕。"));
}


