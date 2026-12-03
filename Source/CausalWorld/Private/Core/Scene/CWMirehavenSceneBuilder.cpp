// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/CWGameModeBase.h"
#include "Core/CWBenchmarkRunner.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWWeaponDataAsset.h"
#include "Combat/CWTargetingComponent.h"
#include "Combat/ICWCombatEntityInterface.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldClockSubsystem.h"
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
#include "AI/CWTerritoryEscalationComponent.h"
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

	if (GM->WorldSimulation)
	{
		GM->WorldSimulation->ResetWorldState();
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

		// 初始化各 NPC 独立隔离认知切片（Zero Omniscience）
		GM->WorldSimulation->SetIsolatedNPCBelief(FName(TEXT("NPC_InquisitorVael")), FName(TEXT("Belief.Vael.MessengerDead")), TEXT("true"), 1.0f, ECWBeliefSource::InitialKnowledge);
		GM->WorldSimulation->SetIsolatedNPCBelief(FName(TEXT("NPC_InquisitorVael")), FName(TEXT("Belief.Vael.AssumesPlague")), TEXT("true"), 0.7f, ECWBeliefSource::InitialKnowledge);
		GM->WorldSimulation->SetIsolatedNPCBelief(FName(TEXT("NPC_ApothecaryNera")), FName(TEXT("Belief.Nera.SuspectsPoison")), TEXT("true"), 0.6f, ECWBeliefSource::InitialKnowledge);
		GM->WorldSimulation->SetIsolatedNPCBelief(FName(TEXT("NPC_AbbotCorvus")), FName(TEXT("Belief.Corvus.HidesCipherBox")), TEXT("true"), 1.0f, ECWBeliefSource::InitialKnowledge);
		GM->WorldSimulation->SetIsolatedNPCBelief(FName(TEXT("NPC_CaravanMasterDorn")), FName(TEXT("Belief.Dorn.CarriesAconite")), TEXT("true"), 1.0f, ECWBeliefSource::InitialKnowledge);

		// 初始化 4x4 关系矩阵（通过单写者接口）
		GM->WorldSimulation->ModifyRelation(FName(TEXT("NPC_InquisitorVael")), FName(TEXT("NPC_CaravanMasterDorn")), 0, true);
		GM->WorldSimulation->ModifyRelation(FName(TEXT("NPC_InquisitorVael")), FName(TEXT("NPC_AbbotCorvus")), 25, true);
		GM->WorldSimulation->ModifyRelation(FName(TEXT("NPC_AbbotCorvus")), FName(TEXT("NPC_ApothecaryNera")), 10, true);
		GM->WorldSimulation->ModifyRelation(FName(TEXT("NPC_CaravanMasterDorn")), FName(TEXT("NPC_AbbotCorvus")), -10, true);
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
			AIHUD->ShowNotification(TEXT("【黑盐修道院】夜雾封锁了山门，大堂前似乎出了变故——先摸清周遭局势"), FLinearColor(0.35f, 0.90f, 1.0f), 4.8f);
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
				if (!(*It)->TopicCardAsset)
				{
					(*It)->InitializeDialogue();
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
			if (InNPCID == FName(TEXT("NPC_InquisitorVael"))) NPC->DialogueScriptRelativePath = TEXT("Narrative/Dialogues/Mirehaven_Vael.dialogue");
			else if (InNPCID == FName(TEXT("NPC_AbbotCorvus"))) NPC->DialogueScriptRelativePath = TEXT("Narrative/Dialogues/Mirehaven_Corvus.dialogue");
			else if (InNPCID == FName(TEXT("NPC_ApothecaryNera"))) NPC->DialogueScriptRelativePath = TEXT("Narrative/Dialogues/Mirehaven_Nera.dialogue");
			else if (InNPCID == FName(TEXT("NPC_CaravanMasterDorn"))) NPC->DialogueScriptRelativePath = TEXT("Narrative/Dialogues/Mirehaven_Dorn.dialogue");
			NPC->InitializeDialogue();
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

	// 4. 装配 4 名高反差原型 NPC（与烘焙关卡 1.15x 坐标完全一致），并叠加泛用 4 层日常作息与领地守护规则
	ACWNPCCharacter* VaelNPC = FindOrSpawnNPC(FName(TEXT("NPC_InquisitorVael")), TEXT("裁判官·维尔"), FName(TEXT("Faction.Guard")), FVector(391.f, -80.5f, 96.f), FRotator(0.f, 175.f, 0.f));
	ACWNPCCharacter* CorvusNPC = FindOrSpawnNPC(FName(TEXT("NPC_AbbotCorvus")), TEXT("修道院长·科沃斯"), FName(TEXT("Faction.Clergy")), FVector(440.f, 145.f, 96.f), FRotator(0.f, -160.f, 0.f));
	ACWNPCCharacter* NeraNPC = FindOrSpawnNPC(FName(TEXT("NPC_ApothecaryNera")), TEXT("草药商·涅拉"), FName(TEXT("Faction.Merchant")), FVector(966.f, -396.75f, 96.f), FRotator(0.f, 150.f, 0.f));
	ACWNPCCharacter* DornNPC = FindOrSpawnNPC(FName(TEXT("NPC_CaravanMasterDorn")), TEXT("商队领队·多恩"), FName(TEXT("Faction.Outlaw")), FVector(1104.f, 276.f, 96.f), FRotator(0.f, -145.f, 0.f));

	if (VaelNPC && VaelNPC->SpecialStats)
	{
		VaelNPC->SpecialStats->Traits.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Brave")), false));
		if (VaelNPC->TerritoryEscalation)
		{
			FCWTerritoryZoneRule StudyVaultRule;
			StudyVaultRule.ZoneID = FName(TEXT("Zone_AbbotStudyVault"));
			StudyVaultRule.ZoneCenter = FVector(1454.75f, 546.25f, 0.f);
			StudyVaultRule.ZoneRadius = 210.f;
			StudyVaultRule.GuardHomeAnchor = VaelNPC->GetActorLocation();
			StudyVaultRule.LeashDistance = 1100.f;
			StudyVaultRule.RequiredTruthOrBeliefKey = FName(TEXT("Truth.GateUnlocked.Gate_StudyDoor"));
			StudyVaultRule.RequiredInventoryPassItemID = FName(TEXT("Item_RoyalPass"));
			StudyVaultRule.WarningGraceSeconds = 8.0f;
			VaelNPC->TerritoryEscalation->ConfigureTerritoryRule(StudyVaultRule);
		}
	}
	if (CorvusNPC && CorvusNPC->SpecialStats)
	{
		CorvusNPC->SpecialStats->Traits.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Devout")), false));
		CorvusNPC->SpecialStats->Traits.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Craven")), false));
		if (ACWAIController* CorvusAI = CorvusNPC->GetCWAIController())
		{
			FCWAIPackage HearthPkg;
			HearthPkg.PackageName = FName(TEXT("Work_Corvus_HearthPray"));
			HearthPkg.PackageType = ECWAIPackageType::WorkStation;
			HearthPkg.Priority = 15;
			HearthPkg.bUseScheduleWindow = true;
			HearthPkg.ScheduleStartHour = 6.0f;
			HearthPkg.ScheduleEndHour = 22.0f;
			HearthPkg.DesiredSlotActionTag = FGameplayTag::RequestGameplayTag(FName(TEXT("SO.Work.WarmHands")), false);
			HearthPkg.SmartObjectSearchRadius = 900.0f;
			HearthPkg.DwellTimeMin = 5.0f;
			HearthPkg.DwellTimeMax = 9.0f;
			HearthPkg.WorkGestureOverride = FName(TEXT("Praying"));
			HearthPkg.bLoopWorkGesture = true;
			HearthPkg.AnchorLocation = CorvusNPC->GetActorLocation();
			HearthPkg.TraitUtilityModifiers.Add(FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Devout")), false), 10);
			CorvusAI->EnqueueDynamicPackage(HearthPkg);
		}
	}
	if (NeraNPC && NeraNPC->SpecialStats)
	{
		NeraNPC->SpecialStats->Traits.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Diligent")), false));
		if (ACWAIController* NeraAI = NeraNPC->GetCWAIController())
		{
			FCWAIPackage BrewPkg;
			BrewPkg.PackageName = FName(TEXT("Work_Nera_ApothecaryBrew"));
			BrewPkg.PackageType = ECWAIPackageType::WorkStation;
			BrewPkg.Priority = 16;
			BrewPkg.bUseScheduleWindow = true;
			BrewPkg.ScheduleStartHour = 7.0f;
			BrewPkg.ScheduleEndHour = 21.0f;
			BrewPkg.DesiredSlotActionTag = FGameplayTag::RequestGameplayTag(FName(TEXT("SO.Work.Brew")), false);
			BrewPkg.SmartObjectSearchRadius = 900.0f;
			BrewPkg.DwellTimeMin = 6.0f;
			BrewPkg.DwellTimeMax = 10.0f;
			BrewPkg.WorkGestureOverride = FName(TEXT("Working_On_Device"));
			BrewPkg.bLoopWorkGesture = true;
			BrewPkg.AnchorLocation = NeraNPC->GetActorLocation();
			NeraAI->EnqueueDynamicPackage(BrewPkg);
		}
	}
	if (DornNPC && DornNPC->SpecialStats)
	{
		DornNPC->SpecialStats->Traits.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Greedy")), false));
		if (ACWAIController* DornAI = DornNPC->GetCWAIController())
		{
			FCWAIPackage CratePkg;
			CratePkg.PackageName = FName(TEXT("Work_Dorn_CheckCargo"));
			CratePkg.PackageType = ECWAIPackageType::WorkStation;
			CratePkg.Priority = 16;
			CratePkg.DesiredSlotActionTag = FGameplayTag::RequestGameplayTag(FName(TEXT("SO.Work.Inspect")), false);
			CratePkg.SmartObjectSearchRadius = 700.0f;
			CratePkg.DwellTimeMin = 5.0f;
			CratePkg.DwellTimeMax = 8.0f;
			CratePkg.WorkGestureOverride = FName(TEXT("Kneeling_Inspecting"));
			CratePkg.bLoopWorkGesture = true;
			CratePkg.AnchorLocation = DornNPC->GetActorLocation();
			DornAI->EnqueueDynamicPackage(CratePkg);
		}
	}

	// 5. 装配三大分区可交互道具、遗体线索、壁炉销毁点与门禁暗道（严格使用专属性别与尺寸）
	if (ACWInteractableActor* Board = FindOrSpawnProp(FName(TEXT("Board_QuarantineDecree")), ECWInteractableType::NoticeBoard, FVector(92.f, -145.f, 0.f), FRotator(0.f, -145.f, 0.f)))
	{
		Board->DisplayName = FText::FromString(TEXT("修道院疫病封锁告示"));
		Board->InteractVerb = FText::FromString(TEXT("阅读"));
		Board->DocumentContent = FText::FromString(TEXT("【圣座封锁令 · 严禁擅离】\n奉宗教裁判所手谕：昨夜过境的王室急递信使暴毙于修道院堂前，随身机密要件下落不明。在裁判官维尔查清死因、追回失物前，黑盐修道院全境封锁，凡院内修道士、滞留行商与过客一概不得私离山门。\n擅闯马厩门、钟楼及地窖禁区者，一律以妨碍圣座查案论处。\n\n【驿站备忘残页】堂前石板尚留信使随身物件；南翼下阶通往草药房与地窖，北侧庭院驻有外来商队，偏殿东首系修道院长居所。"));
	}

	if (ACWInteractableActor* Corpse = FindOrSpawnProp(FName(TEXT("Corpse_Messenger")), ECWInteractableType::Corpse, FVector(224.25f, 51.75f, 0.f), FRotator(0.f, 18.f, 0.f)))
	{
		Corpse->DisplayName = FText::FromString(TEXT("暴毙信使的尸体"));
		Corpse->InteractVerb = FText::FromString(TEXT("勘验"));
		Corpse->ContainedItemID = FName(TEXT("Item_SedativeVial"));
		Corpse->ContainedItemDisplayName = FText::FromString(TEXT("残余毒药瓶"));
		Corpse->ContainedItemCount = 1;
		Corpse->ContainedItemWeight = 0.4f;
		Corpse->bContainedItemStolen = false;
		Corpse->ContainedItemOwnerID = FName(TEXT("Corpse_Messenger"));
		Corpse->ExtraContainedItems = {
			FCWItemStack(FName(TEXT("Item_MessengerPouchNote")), 1, false, FName(TEXT("Corpse_Messenger")), 0.05f, 0),
			FCWItemStack(FName(TEXT("Item_PlayerCoins")), 8, false, FName(TEXT("Corpse_Messenger")), 0.01f, 1),
			FCWItemStack(FName(TEXT("Item_Ration")), 1, false, FName(TEXT("Corpse_Messenger")), 0.3f, 5)
		};
		Corpse->InspectionLeadText = FText::FromString(TEXT("王室信使仰面倒在大堂侧室石板地上，深蓝邮差斗篷沾满山道泥泞。他右手仍死死抠着已经空了的贴身皮袋暗扣，面色铁青，嘴角干涸着一抹暗褐色液渍。"));
		Corpse->InvestigationPromptText = FText::FromString(TEXT("蹲下身仔细查验死状、伤口与衣襟残留痕迹"));
		Corpse->InvestigationResultText = FText::FromString(TEXT("【现场勘验结果】\n死者全身并无刀剑钝器外伤，但指甲与口唇呈典型急性生物碱中毒的暗青紫色；领口沾着一丝辛辣草药与马厩干草混杂的气息，腰间佩剑剑鞘空空如也——死前曾被人匆忙翻捡过。"));
		Corpse->InvestigationFactID = FName(TEXT("Fact_Mirehaven_CorpseExamined"));
		Corpse->InvestigationTruthKey = FName(TEXT("Truth.Corpse.Examined"));
	}

	if (ACWInteractableActor* Hearth = FindOrSpawnProp(FName(TEXT("Prop_HearthFireplace")), ECWInteractableType::Fireplace, FVector(529.f, 362.25f, 0.f), FRotator(0.f, -90.f, 0.f)))
	{
		Hearth->DisplayName = FText::FromString(TEXT("修道院大堂壁炉"));
		Hearth->InteractVerb = FText::FromString(TEXT("查看"));
		Hearth->InspectionLeadText = FText::FromString(TEXT("厚重的黑石壁炉里松柴毕剥作响，热浪扑面而来。灰烬底层压着几片尚未完全燃尽的焦黑羊皮纸角——只要把任何敏感文书或铁匣丢进去，便再难恢复原貌。"));
		Hearth->InvestigationPromptText = FText::FromString(TEXT("拨开炉灰检查残余灰烬与壁炉周边"));
		Hearth->InvestigationResultText = FText::FromString(TEXT("你用铁钳轻轻拨动炉灰，发现几片带有王室驿站火漆残痕的纸屑，看来昨夜曾有人慌忙在这里焚毁过信件。"));
		if (Hearth->SmartObjectComponent && Hearth->SmartObjectComponent->WorkSlots.Num() == 0)
		{
			Hearth->SmartObjectComponent->AddWorkSlot(
				FName(TEXT("Slot_Hearth_Warm")),
				FGameplayTag::RequestGameplayTag(FName(TEXT("SO.Work.WarmHands")), false),
				FVector(120.f, 0.f, 96.f),
				FRotator(0.f, 180.f, 0.f),
				FName(TEXT("Tender_Placement")),
				false);
		}
	}

	if (ACWInteractableActor* DecoyCrate = FindOrSpawnProp(FName(TEXT("Chest_DecoyCrate")), ECWInteractableType::Chest, FVector(-207.f, 299.f, 0.f), FRotator(0.f, -30.f, 0.f)))
	{
		DecoyCrate->DisplayName = FText::FromString(TEXT("杂物贮藏木箱"));
		DecoyCrate->InteractVerb = FText::FromString(TEXT("查看"));
		DecoyCrate->ContainedItemID = FName(TEXT("Item_BlankDecoyBox"));
		DecoyCrate->ContainedItemDisplayName = FText::FromString(TEXT("同款空木匣"));
		DecoyCrate->ContainedItemWeight = 1.5f;
		DecoyCrate->bContainedItemStolen = false;
		DecoyCrate->ContainedItemOwnerID = FName(TEXT("Player"));
		DecoyCrate->ExtraContainedItems = {
			FCWItemStack(FName(TEXT("Item_PlayerCoins")), 10, false, FName(TEXT("Player")), 0.01f, 1),
			FCWItemStack(FName(TEXT("Item_Ration")), 1, false, FName(TEXT("Player")), 0.3f, 5)
		};
		DecoyCrate->InspectionLeadText = FText::FromString(TEXT("一只堆在修道院门廊角落的旧松木箱，盖板蒙着薄灰，箱身系着粗糙麻绳。透过板缝能看到里面塞着一只仿制精巧、扣件相似的空木匣和些许日常杂物。"));
	}

	if (ACWInteractableActor* CellarLedgerChest = FindOrSpawnProp(FName(TEXT("Chest_CellarLedger")), ECWInteractableType::Chest, FVector(1184.5f, -563.5f, 0.f), FRotator(0.f, 90.f, 0.f)))
	{
		CellarLedgerChest->DisplayName = FText::FromString(TEXT("地窖藏酒暗箱"));
		CellarLedgerChest->InteractVerb = FText::FromString(TEXT("查看"));
		CellarLedgerChest->ContainedItemID = FName(TEXT("Item_CellarLedger"));
		CellarLedgerChest->ContainedItemDisplayName = FText::FromString(TEXT("地窖私酒账本"));
		CellarLedgerChest->ContainedItemWeight = 3.0f;
		CellarLedgerChest->bContainedItemStolen = true;
		CellarLedgerChest->ContainedItemOwnerID = FName(TEXT("NPC_AbbotCorvus"));
		CellarLedgerChest->ExtraContainedItems = {
			FCWItemStack(FName(TEXT("Item_OldVintageWine")), 1, true, FName(TEXT("NPC_AbbotCorvus")), 1.2f, 35),
			FCWItemStack(FName(TEXT("Item_PlayerCoins")), 12, true, FName(TEXT("NPC_AbbotCorvus")), 0.01f, 1)
		};
		CellarLedgerChest->InspectionLeadText = FText::FromString(TEXT("藏在橡木酒桶阴影后的带扣木箱，箱缝处隐约飘出浓郁的黑麦酒糟味与封蜡气味。箱盖边角刻着院长私用的圣徽缩记。"));
		CellarLedgerChest->InvestigationPromptText = FText::FromString(TEXT("仔细核对箱外的封蜡标记与酒桶批号"));
		CellarLedgerChest->InvestigationResultText = FText::FromString(TEXT("暗箱外侧的批号与地窖陈酿完全一致，上面还有修道院长科沃斯的私人印鉴——他显然长期利用圣座免税驿站的名义私酿走私酒水。"));
		CellarLedgerChest->InvestigationFactID = FName(TEXT("Fact_Mirehaven_CellarExamined"));
		if (CellarLedgerChest->SmartObjectComponent && CellarLedgerChest->SmartObjectComponent->WorkSlots.Num() == 0)
		{
			CellarLedgerChest->SmartObjectComponent->AddWorkSlot(
				FName(TEXT("Slot_Apothecary_Brew")),
				FGameplayTag::RequestGameplayTag(FName(TEXT("SO.Work.Brew")), false),
				FVector(120.f, 35.f, 96.f),
				FRotator(0.f, 180.f, 0.f),
				FName(TEXT("Working_On_Device")),
				false);
		}
	}

	if (ACWInteractableActor* DornCrate = FindOrSpawnProp(FName(TEXT("Chest_DornSupplyCrate")), ECWInteractableType::Chest, FVector(1276.5f, 224.25f, 0.f), FRotator(0.f, -110.f, 0.f)))
	{
		DornCrate->DisplayName = FText::FromString(TEXT("商队货车药箱"));
		DornCrate->InteractVerb = FText::FromString(TEXT("查看"));
		DornCrate->ContainedItemID = FName(TEXT("Item_AconiteResidue"));
		DornCrate->ContainedItemDisplayName = FText::FromString(TEXT("乌头碱残粉"));
		DornCrate->ContainedItemWeight = 0.1f;
		DornCrate->bContainedItemStolen = true;
		DornCrate->ContainedItemOwnerID = FName(TEXT("NPC_CaravanMasterDorn"));
		if (DornCrate->SmartObjectComponent && DornCrate->SmartObjectComponent->WorkSlots.Num() == 0)
		{
			DornCrate->SmartObjectComponent->AddWorkSlot(
				FName(TEXT("Slot_Cargo_Inspect")),
				FGameplayTag::RequestGameplayTag(FName(TEXT("SO.Work.Inspect")), false),
				FVector(105.f, 0.f, 96.f),
				FRotator(0.f, 180.f, 0.f),
				FName(TEXT("Kneeling_Inspecting")),
				false);
		}
		DornCrate->ExtraContainedItems = {
			FCWItemStack(FName(TEXT("Item_CaravanManifest")), 1, true, FName(TEXT("NPC_CaravanMasterDorn")), 0.05f, 0),
			FCWItemStack(FName(TEXT("Item_Potion_Health")), 1, true, FName(TEXT("NPC_CaravanMasterDorn")), 0.5f, 30)
		};
		DornCrate->InspectionLeadText = FText::FromString(TEXT("商队货车旁一只用黑油布半掩的铁皮药箱，锁扣被人撬松过。凑近便能闻到一股刺鼻的苦杏仁与干燥草根混杂的怪味，和常规行商货物截然不同。"));
		DornCrate->InvestigationPromptText = FText::FromString(TEXT("嗅闻药箱残留粉末并比对商队行囊痕迹"));
		DornCrate->InvestigationResultText = FText::FromString(TEXT("箱壁内侧沾着淡灰色结晶粉末，气味刺鼻——与大堂信使尸体嘴角和安神药瓶中的残留味道几乎同出一源！"));
		DornCrate->InvestigationFactID = FName(TEXT("Fact_Mirehaven_DornCrateExamined"));
	}

	if (ACWInteractableActor* StudyBox = FindOrSpawnProp(FName(TEXT("Chest_AbbotStudyBox")), ECWInteractableType::Chest, FVector(1454.75f, 546.25f, 0.f), FRotator(0.f, -90.f, 0.f)))
	{
		StudyBox->DisplayName = FText::FromString(TEXT("院长书房保险铁柜"));
		StudyBox->InteractVerb = FText::FromString(TEXT("开启"));
		StudyBox->bIsLocked = true;
		StudyBox->RequiredKeyID = FName(TEXT("Item_StudyKey"));
		StudyBox->ContainedItemID = FName(TEXT("Item_CipherBox"));
		StudyBox->ContainedItemDisplayName = FText::FromString(TEXT("王室加密铁匣"));
		StudyBox->ContainedItemWeight = 5.0f;
		StudyBox->bContainedItemStolen = true;
		StudyBox->ContainedItemOwnerID = FName(TEXT("NPC_AbbotCorvus"));
		StudyBox->ExtraContainedItems = {
			FCWItemStack(FName(TEXT("Item_AbbotDiaryPage")), 1, true, FName(TEXT("NPC_AbbotCorvus")), 0.05f, 0),
			FCWItemStack(FName(TEXT("Item_PlayerCoins")), 25, true, FName(TEXT("NPC_AbbotCorvus")), 0.01f, 1)
		};
		StudyBox->InspectionLeadText = FText::FromString(TEXT("一只嵌在院长书房墙角、包着厚重熟铁边的密柜。铁锁已被开启，门内透出沉甸甸的乌铁冷光与陈旧羊皮卷的霉味。"));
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

	// 7. 启动 5 分钟（300 秒）天亮封锁危机倒计时
	if (UCWWorldClockSubsystem* Clock = World->GetSubsystem<UCWWorldClockSubsystem>())
	{
		Clock->StartCrisisCountdown(300.0f);
	}

	UE_LOG(LogCW, Display, TEXT("[MirehavenAbbey] 《黑盐修道院：雾锁驿站》Step 2/v3.0 高密度交互沙盒装配完毕。"));
}


