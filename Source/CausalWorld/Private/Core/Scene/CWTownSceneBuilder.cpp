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

#include "Core/Scene/CWTownSceneBuilder.h"

static UMaterialInstanceDynamic* CreatePropMaterial(UObject* Outer, const FLinearColor& Color, float Roughness = 0.7f, float Metallic = 0.0f)
{
	UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!BaseMat)
	{
		BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environments/Materials/M_FlatCol.M_FlatCol"));
	}
	if (!BaseMat)
	{
		BaseMat = UMaterial::GetDefaultMaterial(MD_Surface);
	}
	if (!BaseMat)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* DynMat = UMaterialInstanceDynamic::Create(BaseMat, Outer);
	if (DynMat)
	{
		DynMat->SetVectorParameterValue(FName(TEXT("Color")), Color);
		DynMat->SetVectorParameterValue(FName(TEXT("BaseColor")), Color);
		DynMat->SetScalarParameterValue(FName(TEXT("Roughness")), Roughness);
		DynMat->SetScalarParameterValue(FName(TEXT("Metallic")), Metallic);
	}
	return DynMat;
}

static AStaticMeshActor* SpawnPropMeshPart(UWorld* World, UStaticMesh* Mesh, const FVector& WorldLoc, const FRotator& WorldRot, const FVector& Scale, const FLinearColor& Color, float Roughness = 0.7f, float Metallic = 0.0f)
{
	if (!World || !Mesh)
	{
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* SMA = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), WorldLoc, WorldRot, Params);
	if (!SMA)
	{
		return nullptr;
	}

	SMA->Tags.Add(FName(TEXT("CWThematicProp")));
	UStaticMeshComponent* SMC = SMA->GetStaticMeshComponent();
	if (SMC)
	{
		SMC->SetMobility(EComponentMobility::Movable);
		SMC->SetStaticMesh(Mesh);
		SMA->SetActorLocationAndRotation(WorldLoc, WorldRot);
		SMA->SetActorScale3D(Scale);
		SMC->SetCollisionObjectType(ECC_WorldStatic);
		SMC->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		SMC->SetCollisionResponseToAllChannels(ECR_Block);
		SMC->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		SMC->SetMaterial(0, CreatePropMaterial(SMA, Color, Roughness, Metallic));
	}
	return SMA;
}

static void SpawnThematicProp(UWorld* World, const FVector& Location, const FRotator& Rotation, const FString& PropType)
{
	if (!World)
	{
		return;
	}

	UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* CylinderMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	auto AddMeshPart = [&](UStaticMesh* InMesh, const FVector& RelLoc, const FRotator& RelRot, const FVector& RelScale, const FLinearColor& Color, float Roughness = 0.7f, float Metallic = 0.0f)
	{
		FVector WorldLoc = Location + Rotation.RotateVector(RelLoc);
		FRotator WorldRot = (Rotation.Quaternion() * RelRot.Quaternion()).Rotator();
		SpawnPropMeshPart(World, InMesh, WorldLoc, WorldRot, RelScale, Color, Roughness, Metallic);
	};

	if (PropType == TEXT("Brazier"))
	{
		// 哨卡古朴铜火盆 (石质基座 + 铸铁火盆 + 炽热炭火)
		AddMeshPart(CylinderMesh, FVector(0.f, 0.f, 25.f), FRotator::ZeroRotator, FVector(0.50f, 0.50f, 0.50f), FLinearColor(0.24f, 0.24f, 0.26f), 0.85f, 0.0f);
		AddMeshPart(CylinderMesh, FVector(0.f, 0.f, 55.f), FRotator::ZeroRotator, FVector(0.65f, 0.65f, 0.15f), FLinearColor(0.12f, 0.12f, 0.14f), 0.40f, 0.85f);
		AddMeshPart(CylinderMesh, FVector(0.f, 0.f, 62.f), FRotator::ZeroRotator, FVector(0.56f, 0.56f, 0.08f), FLinearColor(1.0f, 0.42f, 0.05f), 0.15f, 0.0f);
	}
	else if (PropType == TEXT("WeaponRack"))
	{
		// 哨卡卫兵武器架 (实木立柱 + 横木架 + 铁刃长枪)
		AddMeshPart(CubeMesh, FVector(0.f, -60.f, 75.f), FRotator::ZeroRotator, FVector(0.15f, 0.15f, 1.50f), FLinearColor(0.24f, 0.15f, 0.08f), 0.75f, 0.0f);
		AddMeshPart(CubeMesh, FVector(0.f, 60.f, 75.f), FRotator::ZeroRotator, FVector(0.15f, 0.15f, 1.50f), FLinearColor(0.24f, 0.15f, 0.08f), 0.75f, 0.0f);
		AddMeshPart(CubeMesh, FVector(0.f, 0.f, 120.f), FRotator::ZeroRotator, FVector(0.12f, 1.35f, 0.12f), FLinearColor(0.24f, 0.15f, 0.08f), 0.75f, 0.0f);
		AddMeshPart(CubeMesh, FVector(0.f, 0.f, 5.f), FRotator::ZeroRotator, FVector(0.40f, 1.45f, 0.10f), FLinearColor(0.24f, 0.15f, 0.08f), 0.75f, 0.0f);
		// 3 支倚立的长矛
		AddMeshPart(CylinderMesh, FVector(4.f, -30.f, 90.f), FRotator(6.f, 0.f, 0.f), FVector(0.05f, 0.05f, 1.80f), FLinearColor(0.45f, 0.32f, 0.18f), 0.7f, 0.0f);
		AddMeshPart(CylinderMesh, FVector(4.f, 0.f, 90.f), FRotator(6.f, 0.f, 0.f), FVector(0.05f, 0.05f, 1.80f), FLinearColor(0.45f, 0.32f, 0.18f), 0.7f, 0.0f);
		AddMeshPart(CylinderMesh, FVector(4.f, 30.f, 90.f), FRotator(6.f, 0.f, 0.f), FVector(0.05f, 0.05f, 1.80f), FLinearColor(0.45f, 0.32f, 0.18f), 0.7f, 0.0f);
		AddMeshPart(CubeMesh, FVector(10.f, -30.f, 175.f), FRotator(45.f, 0.f, 0.f), FVector(0.08f, 0.08f, 0.25f), FLinearColor(0.75f, 0.75f, 0.80f), 0.3f, 0.9f);
		AddMeshPart(CubeMesh, FVector(10.f, 0.f, 175.f), FRotator(45.f, 0.f, 0.f), FVector(0.08f, 0.08f, 0.25f), FLinearColor(0.75f, 0.75f, 0.80f), 0.3f, 0.9f);
		AddMeshPart(CubeMesh, FVector(10.f, 30.f, 175.f), FRotator(45.f, 0.f, 0.f), FVector(0.08f, 0.08f, 0.25f), FLinearColor(0.75f, 0.75f, 0.80f), 0.3f, 0.9f);
	}
	else if (PropType == TEXT("Barricade"))
	{
		// 防卫木制拒马 (尖桩交叉 + 横梁锁固)，统一追加 NorthGateBarrier 标记以便大门打开后统一收起碰撞
		auto TagBarricade = [](AStaticMeshActor* Part)
		{
			if (Part && !Part->ActorHasTag(FName(TEXT("NorthGateBarrier"))))
			{
				Part->Tags.Add(FName(TEXT("NorthGateBarrier")));
			}
		};
		TagBarricade(SpawnPropMeshPart(World, CylinderMesh, Location + Rotation.RotateVector(FVector(0.f, 0.f, 45.f)), (Rotation.Quaternion() * FRotator(35.f, 0.f, 0.f).Quaternion()).Rotator(), FVector(0.16f, 0.16f, 1.40f), FLinearColor(0.30f, 0.20f, 0.12f), 0.8f, 0.0f));
		TagBarricade(SpawnPropMeshPart(World, CylinderMesh, Location + Rotation.RotateVector(FVector(0.f, 0.f, 45.f)), (Rotation.Quaternion() * FRotator(-35.f, 0.f, 0.f).Quaternion()).Rotator(), FVector(0.16f, 0.16f, 1.40f), FLinearColor(0.30f, 0.20f, 0.12f), 0.8f, 0.0f));
		TagBarricade(SpawnPropMeshPart(World, CylinderMesh, Location + Rotation.RotateVector(FVector(0.f, 0.f, 45.f)), (Rotation.Quaternion() * FRotator(0.f, 0.f, 90.f).Quaternion()).Rotator(), FVector(0.14f, 0.14f, 1.90f), FLinearColor(0.26f, 0.16f, 0.10f), 0.8f, 0.0f));
	}
	else if (PropType == TEXT("WineBarrel"))
	{
		// 橡木货运木桶 (老橡木桶身 + 铁箍加固)
		AddMeshPart(CylinderMesh, FVector(0.f, 0.f, 42.f), FRotator::ZeroRotator, FVector(0.55f, 0.55f, 0.84f), FLinearColor(0.32f, 0.20f, 0.12f), 0.7f, 0.0f);
		AddMeshPart(CylinderMesh, FVector(0.f, 0.f, 62.f), FRotator::ZeroRotator, FVector(0.57f, 0.57f, 0.06f), FLinearColor(0.16f, 0.16f, 0.18f), 0.4f, 0.8f);
		AddMeshPart(CylinderMesh, FVector(0.f, 0.f, 22.f), FRotator::ZeroRotator, FVector(0.57f, 0.57f, 0.06f), FLinearColor(0.16f, 0.16f, 0.18f), 0.4f, 0.8f);
	}
	else if (PropType == TEXT("WoodCrate"))
	{
		// 铁包边货运木箱 (松木板材 + 铸铁包角)
		AddMeshPart(CubeMesh, FVector(0.f, 0.f, 32.f), FRotator::ZeroRotator, FVector(0.70f, 0.70f, 0.64f), FLinearColor(0.42f, 0.30f, 0.18f), 0.75f, 0.0f);
		AddMeshPart(CubeMesh, FVector(0.f, 0.f, 32.f), FRotator::ZeroRotator, FVector(0.72f, 0.72f, 0.10f), FLinearColor(0.18f, 0.18f, 0.20f), 0.35f, 0.85f);
	}
	else if (PropType == TEXT("AlleyTable"))
	{
		// 暗巷黑市交易台 (实木柜面 + 四脚支柱)
		AddMeshPart(CubeMesh, FVector(0.f, 0.f, 42.f), FRotator::ZeroRotator, FVector(0.75f, 1.50f, 0.08f), FLinearColor(0.34f, 0.22f, 0.14f), 0.75f, 0.0f);
		AddMeshPart(CubeMesh, FVector(-25.f, -55.f, 20.f), FRotator::ZeroRotator, FVector(0.12f, 0.12f, 0.40f), FLinearColor(0.28f, 0.18f, 0.10f), 0.8f, 0.0f);
		AddMeshPart(CubeMesh, FVector(-25.f, 55.f, 20.f), FRotator::ZeroRotator, FVector(0.12f, 0.12f, 0.40f), FLinearColor(0.28f, 0.18f, 0.10f), 0.8f, 0.0f);
		AddMeshPart(CubeMesh, FVector(25.f, -55.f, 20.f), FRotator::ZeroRotator, FVector(0.12f, 0.12f, 0.40f), FLinearColor(0.28f, 0.18f, 0.10f), 0.8f, 0.0f);
		AddMeshPart(CubeMesh, FVector(25.f, 55.f, 20.f), FRotator::ZeroRotator, FVector(0.12f, 0.12f, 0.40f), FLinearColor(0.28f, 0.18f, 0.10f), 0.8f, 0.0f);
	}
	else if (PropType == TEXT("MarketStall"))
	{
		// 杂货集市木质摊位 (长木案几 + 红白遮阳棚)
		AddMeshPart(CubeMesh, FVector(0.f, 0.f, 42.f), FRotator::ZeroRotator, FVector(0.90f, 2.20f, 0.84f), FLinearColor(0.40f, 0.28f, 0.16f), 0.75f, 0.0f);
		AddMeshPart(CubeMesh, FVector(0.f, 0.f, 165.f), FRotator(8.f, 0.f, 0.f), FVector(1.15f, 2.30f, 0.08f), FLinearColor(0.72f, 0.24f, 0.18f), 0.9f, 0.0f);
		AddMeshPart(CylinderMesh, FVector(-35.f, -95.f, 100.f), FRotator::ZeroRotator, FVector(0.08f, 0.08f, 1.25f), FLinearColor(0.28f, 0.18f, 0.10f), 0.8f, 0.0f);
		AddMeshPart(CylinderMesh, FVector(-35.f, 95.f, 100.f), FRotator::ZeroRotator, FVector(0.08f, 0.08f, 1.25f), FLinearColor(0.28f, 0.18f, 0.10f), 0.8f, 0.0f);
	}
	else if (PropType == TEXT("ChoppingStump"))
	{
		// 伐木工劈柴原木桩与堆叠柴薪
		AddMeshPart(CylinderMesh, FVector(0.f, 0.f, 28.f), FRotator::ZeroRotator, FVector(0.60f, 0.60f, 0.56f), FLinearColor(0.26f, 0.16f, 0.09f), 0.85f, 0.0f);
		AddMeshPart(CylinderMesh, FVector(45.f, -25.f, 12.f), FRotator(0.f, 0.f, 90.f), FVector(0.16f, 0.16f, 0.80f), FLinearColor(0.38f, 0.26f, 0.15f), 0.8f, 0.0f);
		AddMeshPart(CylinderMesh, FVector(45.f, 25.f, 12.f), FRotator(0.f, 0.f, 90.f), FVector(0.16f, 0.16f, 0.80f), FLinearColor(0.38f, 0.26f, 0.15f), 0.8f, 0.0f);
		AddMeshPart(CylinderMesh, FVector(45.f, 0.f, 32.f), FRotator(0.f, 0.f, 90.f), FVector(0.16f, 0.16f, 0.80f), FLinearColor(0.38f, 0.26f, 0.15f), 0.8f, 0.0f);
	}
	else if (PropType == TEXT("StoneMilestone"))
	{
		// 道路两旁石砌路标界碑
		AddMeshPart(CubeMesh, FVector(0.f, 0.f, 40.f), FRotator::ZeroRotator, FVector(0.35f, 0.35f, 0.80f), FLinearColor(0.45f, 0.45f, 0.47f), 0.85f, 0.0f);
		AddMeshPart(CubeMesh, FVector(0.f, 0.f, 85.f), FRotator(45.f, 0.f, 0.f), FVector(0.30f, 0.30f, 0.10f), FLinearColor(0.40f, 0.40f, 0.42f), 0.85f, 0.0f);
	}
}


void UCWTownSceneBuilder::BuildTownScene(ACWGameModeBase* GM)
{
	if (!GM) { return; }

	UWorld* World = GM->GetWorld();
	if (!World)
	{
		return;
	}

	UE_LOG(LogCW, Display, TEXT("================================================================"));
	UE_LOG(LogCW, Display, TEXT("   INITIALIZING AI-WORLD PLAYABLE EXPLORATION DEMO SCENE"));
	UE_LOG(LogCW, Display, TEXT("================================================================"));

	// 1. Setup Compass POIs in HUD
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		if (ACWHUD* AIHUD = Cast<ACWHUD>(PC->GetHUD()))
		{
			AIHUD->ClearPOIs();
			AIHUD->RegisterPOI(FName(TEXT("北门哨卡")), FVector(0.f, 2500.f, 50.f), FLinearColor(1.0f, 0.35f, 0.35f));
			AIHUD->RegisterPOI(FName(TEXT("东部黑市")), FVector(2500.f, 0.f, 50.f), FLinearColor(1.0f, 0.85f, 0.2f));
			AIHUD->RegisterPOI(FName(TEXT("南侧旅馆")), FVector(0.f, -2500.f, 50.f), FLinearColor(0.3f, 0.85f, 1.0f));
			AIHUD->RegisterPOI(FName(TEXT("西边伐木营地")), FVector(-2500.f, 0.f, 50.f), FLinearColor(0.4f, 1.0f, 0.4f));
		}
	}

	// 2. Resolve Player Start Origin
	FVector SpawnOrigin(0.f, 0.f, 100.f);
	FRotator SpawnRot(0.f, 0.f, 0.f);

	APlayerController* PC = World->GetFirstPlayerController();
	if (PC && PC->GetPawn())
	{
		SpawnOrigin = PC->GetPawn()->GetActorLocation();
		SpawnRot = PC->GetPawn()->GetActorRotation();
	}
	else
	{
		TArray<AActor*> PlayerStarts;
		UGameplayStatics::GetAllActorsOfClass(World, APlayerStart::StaticClass(), PlayerStarts);
		if (PlayerStarts.Num() > 0 && PlayerStarts[0])
		{
			SpawnOrigin = PlayerStarts[0]->GetActorLocation();
			SpawnRot = PlayerStarts[0]->GetActorRotation();
		}
	}

	UE_LOG(LogCW, Display, TEXT("   Player Spawn Origin: %s (Rot: %s)"), *SpawnOrigin.ToString(), *SpawnRot.ToString());

	FVector Forward = SpawnRot.Vector();
	if (Forward.IsNearlyZero())
	{
		Forward = FVector(1.f, 0.f, 0.f);
	}
	FVector Right = FRotationMatrix(SpawnRot).GetUnitAxis(EAxis::Y);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// Ground snap helper for items & props
	auto SnapItemToGround = [&](FVector Pos, float OffsetZ = 1.0f) -> FVector
	{
		FHitResult GroundHit;
		FCollisionQueryParams GroundParams(SCENE_QUERY_STAT(DemoSnapItemGround), true);
		if (World->LineTraceSingleByChannel(GroundHit, Pos + FVector(0.f, 0.f, 400.f), Pos - FVector(0.f, 0.f, 800.f), ECC_WorldStatic, GroundParams))
		{
			Pos.Z = GroundHit.ImpactPoint.Z + OffsetZ;
		}
		return Pos;
	};

	// Ground snap helper for humanoid characters (CapsuleHalfHeight = 96.0f)
	auto SnapCharacterToGround = [&](FVector Pos) -> FVector
	{
		FHitResult GroundHit;
		FCollisionQueryParams GroundParams(SCENE_QUERY_STAT(DemoSnapCharGround), true);
		if (World->LineTraceSingleByChannel(GroundHit, Pos + FVector(0.f, 0.f, 300.f), Pos - FVector(0.f, 0.f, 800.f), ECC_WorldStatic, GroundParams))
		{
			Pos.Z = GroundHit.ImpactPoint.Z + 98.0f; // 96.0f capsule half height + 2.0f safety margin
		}
		return Pos;
	};

	// Ensure player pawn itself is strictly grounded on the terrain
	if (PC && PC->GetPawn())
	{
		FVector GroundedPlayerPos = SnapCharacterToGround(SpawnOrigin);
		PC->GetPawn()->SetActorLocation(GroundedPlayerPos);
		SpawnOrigin = GroundedPlayerPos;

		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PC->GetPawn()))
		{
			if (PlayerChar->SpecialStats)
			{
				PlayerChar->SpecialStats->RoleName = FName(TEXT("Player"));
				PlayerChar->SpecialStats->FactionTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Faction.Civilian")), false);
			}
		}
	}

	// 0. Collect pre-existing actors placed in level (Find-Or-Spawn: preserve editor-placed layout & properties)
	TMap<FName, ACWNPCCharacter*> ExistingNPCs;
	for (TActorIterator<ACWNPCCharacter> NPCIt(World); NPCIt; ++NPCIt)
	{
		if (ACWNPCCharacter* NPC = *NPCIt)
		{
			if (!NPC->NPCID.IsNone())
			{
				ExistingNPCs.Add(NPC->NPCID, NPC);
			}
		}
	}

	TMap<FName, ACWItemActor*> ExistingItems;
	for (TActorIterator<ACWItemActor> ItemIt(World); ItemIt; ++ItemIt)
	{
		if (ACWItemActor* Item = *ItemIt)
		{
			if (!Item->ItemUniqueId.IsNone())
			{
				ExistingItems.Add(Item->ItemUniqueId, Item);
			}
		}
	}

	TMap<FName, ACWInteractableActor*> ExistingInteractables;
	for (TActorIterator<ACWInteractableActor> ActIt(World); ActIt; ++ActIt)
	{
		if (ACWInteractableActor* InteractAct = *ActIt)
		{
			if (!InteractAct->InteractableID.IsNone())
			{
				ExistingInteractables.Add(InteractAct->InteractableID, InteractAct);
			}
		}
	}

	bool bHasBakedThematicProps = false;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("CWThematicProp")))
		{
			bHasBakedThematicProps = true;
			if (It->GetName().Contains(TEXT("Barricade")) && !It->ActorHasTag(TEXT("NorthGateBarrier")))
			{
				It->Tags.Add(FName(TEXT("NorthGateBarrier")));
			}
		}
	}

	// Clean up legacy floating static meshes or out-of-place placeholder actors in town map (fallback for uncleaned maps)
	for (TActorIterator<AActor> ActIt(World); ActIt; ++ActIt)
	{
		AActor* Act = *ActIt;
		if (!Act || Act->IsA<ACharacter>() || Act->IsA<ACWItemActor>() || Act->IsA<ACWInteractableActor>() || Act->IsA<APlayerStart>() || Act->ActorHasTag(TEXT("CWThematicProp")))
		{
			continue;
		}

		const FString ActName = Act->GetName();

		// Hide legacy deprecated NPC actors that failed to load components
		if (ActName.Contains(TEXT("AIWorldNPCActor")))
		{
			Act->SetActorHiddenInGame(true);
			Act->SetActorEnableCollision(false);
			continue;
		}

		FVector Origin, Extent;
		Act->GetActorBounds(false, Origin, Extent);

		// 1. 清理主干道全线与城镇探索区遗留的所有未着色原型几何体 (Cube, Cylinder, 1M_Cube, BasicShape)
		if (AStaticMeshActor* SMA = Cast<AStaticMeshActor>(Act))
		{
			if (UStaticMeshComponent* SMC = SMA->GetStaticMeshComponent())
			{
				if (UStaticMesh* SM = SMC->GetStaticMesh())
				{
					const FString SMName = SM->GetName();
					if (SMName.Contains(TEXT("Cube")) || SMName.Contains(TEXT("Cylinder")) ||
					    SMName.Contains(TEXT("1M_Cube")) || SMName.Contains(TEXT("BasicShape")) ||
					    SMName.Contains(TEXT("Cone")) || SMName.Contains(TEXT("Sphere")))
					{
						// 保留真正的大面积平坦地面地板 (Z 极薄且 XY 面积广阔，中心贴近地面)
						bool bIsFloorPlane = (Extent.Z <= 40.0f && (Extent.X >= 900.0f || Extent.Y >= 900.0f) && Origin.Z <= 40.0f);
						if (!bIsFloorPlane)
						{
							Act->SetActorHiddenInGame(true);
							Act->SetActorEnableCollision(false);
							UE_LOG(LogCW, Log, TEXT("[DemoScene Cleaned Prototype Mesh] Act=%s Mesh=%s Loc=%s Extent=%s"),
								*ActName, *SMName, *Origin.ToString(), *Extent.ToString());
							continue;
						}
					}
				}
			}
		}

		// 2. 清理城关探索区空中悬浮孤岛网格体 (Gap 30cm ~ 700cm)
		if (Act->IsA<AStaticMeshActor>())
		{
			if (FVector::Dist2D(Origin, SpawnOrigin) < 6000.0f)
			{
				FHitResult Hit;
				FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(CleanFloatingMesh), true, Act);
				if (World->LineTraceSingleByChannel(Hit, Origin, Origin - FVector(0.f, 0.f, 2500.f), ECC_WorldStatic, TraceParams))
				{
					float BottomZ = Origin.Z - Extent.Z;
					float GapToGround = BottomZ - Hit.ImpactPoint.Z;

					if (GapToGround > 30.0f && GapToGround < 700.0f)
					{
						Act->SetActorHiddenInGame(true);
						Act->SetActorEnableCollision(false);
						UE_LOG(LogCW, Log, TEXT("[DemoScene] Hid out-of-place floating mesh: %s (Gap=%.1f)"), *ActName, GapToGround);
					}
				}
			}
		}
	}

	// 道具情境化安放 (优先复用关卡内已摆放实体，缺失时兜底生成)：
	auto EnsureGroundItem = [&](FName InItemID, const FString& InName, FName InOwnerID, const FVector& InPos, const FRotator& InRot)
	{
		if (ExistingItems.Contains(InItemID))
		{
			return;
		}
		ACWItemActor* NewItem = World->SpawnActor<ACWItemActor>(ACWItemActor::StaticClass(), InPos, InRot, SpawnParams);
		if (NewItem)
		{
			NewItem->ItemUniqueId = InItemID;
			NewItem->DisplayName = FText::FromString(InName);
			NewItem->OriginalOwnerID = InOwnerID;
			NewItem->bIsStolen = false;
			NewItem->ApplyStyle();
			NewItem->PutPhysicalItemToSleep();
			ExistingItems.Add(InItemID, NewItem);
		}
	};

	// 1. 古铜短剑 (放置于东部暗巷黑市贩货点)
	FVector Pos1 = SnapItemToGround(FVector(960.0f, -2530.0f, 15.0f), 15.0f);
	EnsureGroundItem(FName(TEXT("Item_Bronze_Dagger")), TEXT("古铜短剑"), FName(TEXT("Player")), Pos1, FRotator(0.f, -30.f, 0.f));

	// 2. 备用微调测试物 (伐木营地斧头)
	FVector Pos3 = SnapItemToGround(FVector(1450.0f, -3100.0f, 15.0f), 15.0f);
	EnsureGroundItem(FName(TEXT("Item_Woodcutter_Axe")), TEXT("木工伐木斧"), FName(TEXT("Town")), Pos3, FRotator(0.f, 45.f, 0.f));

	UE_LOG(LogCW, Display, TEXT("   Demo items ensured contextually: Pos1=%s, Pos3=%s"),
		*Pos1.ToString(), *Pos3.ToString());

	if (GM->WorldSimulation)
	{
		GM->WorldSimulation->EnsureContainerExists(FName(TEXT("Player_Inventory")));
	}

	// 向单写者世界模拟器注册测试场景核心因果事实底账 (5D Semantic Fact Table)
	if (GM->WorldSimulation)
	{
		GM->WorldSimulation->AddGlobalFact(FCWSemanticEntry::MakeItem(
			FName(TEXT("Item_Bronze_Dagger")), FText::FromString(TEXT("古铜短剑")),
			FGameplayTag::RequestGameplayTag(TEXT("Item.Weapon"), false),
			FName(TEXT("Player")), FGameplayTag::RequestGameplayTag(TEXT("Act.Item.Possess"), false),
			FName(TEXT("Item_Bronze_Dagger")), FGameplayTag::RequestGameplayTag(TEXT("Mod.Weapon"), false), 10));

		GM->WorldSimulation->AddGlobalFact(FCWSemanticEntry::MakeItem(
			FName(TEXT("Item_Silver_Candlestick")), FText::FromString(TEXT("领主银质烛台")),
			FGameplayTag::RequestGameplayTag(TEXT("Item.Valuable"), false),
			FName(TEXT("Lord_Manor")), FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Theft"), false),
			FName(TEXT("Item_Silver_Candlestick")), FGameplayTag::RequestGameplayTag(TEXT("Mod.Stolen"), false), 35));

		GM->WorldSimulation->AddGlobalFact(FCWSemanticEntry::MakeClue(
			FName(TEXT("Clue_Secret_Ledger")), FText::FromString(TEXT("库尼什的隐秘欠据账本")),
			FGameplayTag::RequestGameplayTag(TEXT("Clue.Theft"), false),
			FName(TEXT("NPC_Kunesh")), FGameplayTag::RequestGameplayTag(TEXT("Act.Debt.Overdue"), false),
			FName(TEXT("Item_DebtContract")), FGameplayTag::RequestGameplayTag(TEXT("Mod.Confidential"), false), 25));

		GM->WorldSimulation->AddGlobalFact(FCWSemanticEntry::MakeItem(
			FName(TEXT("Item_PassagePermit")), FText::FromString(TEXT("治安官公堂通行手谕")),
			FGameplayTag::RequestGameplayTag(TEXT("Item.Official"), false),
			FName(TEXT("NPC_Radim")), FGameplayTag::RequestGameplayTag(TEXT("Act.Permit.Issued"), false),
			FName(TEXT("Item_PassagePermit")), FGameplayTag::RequestGameplayTag(TEXT("Mod.Official"), false), 30));
	}

	// 3. Populate Town with Distinct Characters (Find-Or-Spawn: preserve editor-placed NPCs)
	auto SpawnTownNPC = [&](FName InID, const FString& InName, FName InRole, const FString& InDialoguePath,
		FVector InLocation, FRotator InRotation, FLinearColor InColor, FName InSmartObjID, FName InTraitTag = NAME_None) -> ACWNPCCharacter*
	{
		ACWNPCCharacter* TargetNPC = ExistingNPCs.FindRef(InID);
		if (TargetNPC)
		{
			if (TargetNPC->DisplayName.IsEmpty())
			{
				TargetNPC->DisplayName = FText::FromString(InName);
			}
			if (TargetNPC->DialogueScriptRelativePath.IsEmpty())
			{
				TargetNPC->DialogueScriptRelativePath = InDialoguePath;
			}
			TargetNPC->InitializeDialogue();
			if (TargetNPC->SpecialStats)
			{
				if (TargetNPC->SpecialStats->RoleName.IsNone())
				{
					TargetNPC->SpecialStats->RoleName = InRole;
				}
				if (!TargetNPC->SpecialStats->FactionTag.IsValid())
				{
					TargetNPC->SpecialStats->FactionTag = FGameplayTag::RequestGameplayTag(InRole, false);
				}
				if (InTraitTag != NAME_None)
				{
					TargetNPC->SpecialStats->Traits.AddTag(FGameplayTag::RequestGameplayTag(InTraitTag, false));
				}
			}
			if (TargetNPC->SmartObject && TargetNPC->SmartObject->SmartObjectID.IsNone())
			{
				TargetNPC->SmartObject->SmartObjectID = InSmartObjID;
			}
			UE_LOG(LogCW, Display, TEXT("   Bound Editor-Placed Town NPC: %s (%s) at %s"), *TargetNPC->DisplayName.ToString(), *InID.ToString(), *TargetNPC->GetActorLocation().ToString());
			return TargetNPC;
		}

		FVector GroundedLoc = SnapCharacterToGround(InLocation);
		ACWNPCCharacter* NewNPC = World->SpawnActor<ACWNPCCharacter>(
			ACWNPCCharacter::StaticClass(), GroundedLoc, InRotation, SpawnParams);
		if (NewNPC)
		{
			NewNPC->NPCID = InID;
			NewNPC->DisplayName = FText::FromString(InName);
			NewNPC->DialogueScriptRelativePath = InDialoguePath;
			NewNPC->SetAvatarColor(InColor);
			NewNPC->InitializeDialogue();

			if (NewNPC->SpecialStats)
			{
				NewNPC->SpecialStats->RoleName = InRole;
				NewNPC->SpecialStats->FactionTag = FGameplayTag::RequestGameplayTag(InRole, false);
				if (InTraitTag != NAME_None)
				{
					NewNPC->SpecialStats->Traits.AddTag(FGameplayTag::RequestGameplayTag(InTraitTag, false));
				}
			}
			if (NewNPC->SmartObject)
			{
				NewNPC->SmartObject->SmartObjectID = InSmartObjID;
			}
			ExistingNPCs.Add(InID, NewNPC);
			UE_LOG(LogCW, Display, TEXT("   Spawned Fallback Town NPC: %s (%s) at %s"), *InName, *InID.ToString(), *GroundedLoc.ToString());
		}
		return NewNPC;
	};

	// 3.1 North Gate Sentry Guards (Left: Hans, Right: Greg)
	// Symmetrically stationed at gate checkpoint facing south towards oncoming travellers
	FVector PosGuard1 = FVector(160.0f, -1900.0f, 98.0f);
	FRotator RotGuard1 = FRotator(0.f, -90.f, 0.f);
	ACWNPCCharacter* GuardGreg = SpawnTownNPC(
		FName(TEXT("Guard_Greg")), TEXT("北门哨卡守卫·格雷格"), FName(TEXT("Faction.Guard")),
		TEXT("Narrative/Dialogues/NorthGateGuard.dialogue"), PosGuard1, RotGuard1,
		FLinearColor(0.12f, 0.28f, 0.65f), FName(TEXT("SmartObject_Guard_Greg")), FName(TEXT("Trait.Craven")));
	if (GuardGreg)
	{
		if (GuardGreg->InlineAIPackages.Num() == 0)
		{
			FCWAIPackage PkgSentry;
			PkgSentry.PackageName = FName(TEXT("Sentry_NorthGateCheckpoint"));
			PkgSentry.PackageType = ECWAIPackageType::Sentry;
			PkgSentry.Priority = 20;
			PkgSentry.AnchorLocation = GuardGreg->GetActorLocation();
			PkgSentry.MovementSpeed = 0.0f;
			PkgSentry.DwellTimeMin = 4.0f;
			PkgSentry.DwellTimeMax = 8.0f;
			PkgSentry.IdleBarks.Add(FText::FromString(TEXT("北门哨卡一切正常。")));
			PkgSentry.IdleBarks.Add(FText::FromString(TEXT("出入城镇须持合规公堂手谕。")));
			GuardGreg->InlineAIPackages.Add(PkgSentry);

			FCWAIPackage PkgInvestigate;
			PkgInvestigate.PackageName = FName(TEXT("Investigate_SuspiciousNoise"));
			PkgInvestigate.PackageType = ECWAIPackageType::Investigate;
			PkgInvestigate.Priority = 50;
			PkgInvestigate.MovementSpeed = 200.0f;
			PkgInvestigate.DwellTimeMin = 3.0f;
			PkgInvestigate.DwellTimeMax = 5.0f;
			PkgInvestigate.ActivationBark = FText::FromString(TEXT("城门附近有异动！我得去看看。"));
			GuardGreg->InlineAIPackages.Add(PkgInvestigate);
		}

		if (ACWAIController* CWAI = GuardGreg->GetCWAIController())
		{
			CWAI->RegisterPackages(GuardGreg->InlineAIPackages);
		}
	}

	FVector PosGuard2 = FVector(-160.0f, -1900.0f, 98.0f);
	FRotator RotGuard2 = FRotator(0.f, -90.f, 0.f);
	ACWNPCCharacter* GuardHans = SpawnTownNPC(
		FName(TEXT("Guard_Hans")), TEXT("北门哨卡守卫·汉斯"), FName(TEXT("Faction.Guard")),
		TEXT("Narrative/Dialogues/NorthGateGuard_Hans.dialogue"), PosGuard2, RotGuard2,
		FLinearColor(0.18f, 0.42f, 0.58f), FName(TEXT("SmartObject_Guard_Hans")), FName(TEXT("Trait.Brave")));
	if (GuardHans)
	{
		if (GuardHans->InlineAIPackages.Num() == 0)
		{
			FCWAIPackage PkgSentry;
			PkgSentry.PackageName = FName(TEXT("Sentry_GatePost"));
			PkgSentry.PackageType = ECWAIPackageType::Sentry;
			PkgSentry.Priority = 10;
			PkgSentry.AnchorLocation = GuardHans->GetActorLocation();
			PkgSentry.MovementSpeed = 0.0f;
			PkgSentry.DwellTimeMin = 3.0f;
			PkgSentry.DwellTimeMax = 6.0f;
			PkgSentry.IdleBarks.Add(FText::FromString(TEXT("站住！接受盘查。")));
			PkgSentry.IdleBarks.Add(FText::FromString(TEXT("严防宵小之徒潜行溜过关卡。")));
			GuardHans->InlineAIPackages.Add(PkgSentry);

			FCWAIPackage PkgCombat;
			PkgCombat.PackageName = FName(TEXT("Combat_GateDefense"));
			PkgCombat.PackageType = ECWAIPackageType::Combat;
			PkgCombat.Priority = 100;
			PkgCombat.MovementSpeed = 270.0f;
			PkgCombat.ActivationBark = FText::FromString(TEXT("袭警重罪！格杀勿论！"));
			GuardHans->InlineAIPackages.Add(PkgCombat);
		}

		if (ACWAIController* CWAI = GuardHans->GetCWAIController())
		{
			CWAI->RegisterPackages(GuardHans->InlineAIPackages);
		}
		if (GuardHans->TerritoryEscalation)
		{
			FCWTerritoryZoneRule NorthGateRule;
			NorthGateRule.ZoneID = FName(TEXT("Zone_NorthGateRestricted"));
			NorthGateRule.ZoneCenter = FVector(0.0f, -2180.0f, 98.0f);
			NorthGateRule.ZoneRadius = 220.0f;
			NorthGateRule.GuardHomeAnchor = GuardHans->GetActorLocation();
			NorthGateRule.LeashDistance = 850.0f;
			NorthGateRule.RequiredPassFactTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Fact.Guard.Yielded")), false);
			NorthGateRule.RequiredInventoryPassItemID = FName(TEXT("Item_PassagePermit"));
			NorthGateRule.WarningGraceSeconds = 7.0f;
			GuardHans->TerritoryEscalation->ConfigureTerritoryRule(NorthGateRule);
		}
	}

	// 3.2 Carpenter / Debtor: Kunesh (Woodcutting Shed on West Street)
	FVector PosKunesh = SpawnOrigin - Forward * 350.0f - Right * 1450.0f;
	FRotator RotKunesh = FRotator(0.f, SpawnRot.Yaw + 75.f, 0.f);
	ACWNPCCharacter* DebtorKunesh = SpawnTownNPC(
		FName(TEXT("NPC_Kunesh")), TEXT("老赖木工·库尼什"), FName(TEXT("Faction.Civilian")),
		TEXT("Narrative/Dialogues/Kunesh.dialogue"), PosKunesh, RotKunesh,
		FLinearColor(0.55f, 0.38f, 0.22f), FName(TEXT("SmartObject_Kunesh")), FName(TEXT("Trait.Craven")));
	if (DebtorKunesh)
	{
		if (DebtorKunesh->InlineAIPackages.Num() == 0)
		{
			FCWAIPackage PkgWander;
			PkgWander.PackageName = FName(TEXT("Wander_Woodshed"));
			PkgWander.PackageType = ECWAIPackageType::Wander;
			PkgWander.Priority = 10;
			PkgWander.AnchorLocation = DebtorKunesh->GetActorLocation();
			PkgWander.WanderRadius = 350.0f;
			PkgWander.MovementSpeed = 130.0f;
			PkgWander.DwellTimeMin = 3.0f;
			PkgWander.DwellTimeMax = 6.0f;
			PkgWander.IdleBarks.Add(FText::FromString(TEXT("这把破斧头又钝了……真晦气。")));
			PkgWander.IdleBarks.Add(FText::FromString(TEXT("谁也别想从我这儿抠走一个铜板！")));
			DebtorKunesh->InlineAIPackages.Add(PkgWander);

			FCWAIPackage PkgFlee;
			PkgFlee.PackageName = FName(TEXT("Flee_CravenPanic"));
			PkgFlee.PackageType = ECWAIPackageType::Flee;
			PkgFlee.Priority = 80;
			PkgFlee.MovementSpeed = 380.0f;
			PkgFlee.ActivationBark = FText::FromString(TEXT("杀人啦！救命啊！守卫快救救我！"));
			DebtorKunesh->InlineAIPackages.Add(PkgFlee);
		}

		if (ACWAIController* CWAI = DebtorKunesh->GetCWAIController())
		{
			CWAI->RegisterPackages(DebtorKunesh->InlineAIPackages);
		}

		// 在木工坊工作台放置欠据线索道具 (Clue_Secret_Ledger)
		FVector PosLedger = SnapItemToGround(DebtorKunesh->GetActorLocation() + Forward * 60.0f + Right * 50.0f);
		EnsureGroundItem(FName(TEXT("Clue_Secret_Ledger")), TEXT("木工库尼什的隐秘欠据账本"), FName(TEXT("NPC_Kunesh")), PosLedger, FRotator::ZeroRotator);
	}

	// 3.3 Town Merchant: Alena (Marketplace Stall on Southwest Street)
	FVector PosAlena = SpawnOrigin - Forward * 1500.0f - Right * 800.0f;
	FRotator RotAlena = FRotator(0.f, SpawnRot.Yaw - 45.f, 0.f);
	ACWNPCCharacter* MerchantAlena = SpawnTownNPC(
		FName(TEXT("NPC_Alena")), TEXT("杂货商·阿廖娜"), FName(TEXT("Faction.Merchant")),
		TEXT("Narrative/Dialogues/Alena.dialogue"), PosAlena, RotAlena,
		FLinearColor(0.85f, 0.55f, 0.15f), FName(TEXT("SmartObject_Alena")));
	if (MerchantAlena)
	{
		if (MerchantAlena->InlineAIPackages.Num() == 0)
		{
			FCWAIPackage PkgWander;
			PkgWander.PackageName = FName(TEXT("Wander_Marketplace"));
			PkgWander.PackageType = ECWAIPackageType::Wander;
			PkgWander.Priority = 10;
			PkgWander.AnchorLocation = MerchantAlena->GetActorLocation();
			PkgWander.WanderRadius = 400.0f;
			PkgWander.MovementSpeed = 140.0f;
			PkgWander.DwellTimeMin = 2.0f;
			PkgWander.DwellTimeMax = 5.0f;
			PkgWander.IdleBarks.Add(FText::FromString(TEXT("新鲜草药、治疗药剂，物美价廉！")));
			PkgWander.IdleBarks.Add(FText::FromString(TEXT("出门在外的旅人，不备点金创药吗？")));
			MerchantAlena->InlineAIPackages.Add(PkgWander);

			FCWAIPackage PkgFlee;
			PkgFlee.PackageName = FName(TEXT("Flee_MerchantHelp"));
			PkgFlee.PackageType = ECWAIPackageType::Flee;
			PkgFlee.Priority = 80;
			PkgFlee.MovementSpeed = 360.0f;
			PkgFlee.ActivationBark = FText::FromString(TEXT("卫兵！光天化日之下有强盗行凶！"));
			MerchantAlena->InlineAIPackages.Add(PkgFlee);
		}

		if (ACWAIController* CWAI = MerchantAlena->GetCWAIController())
		{
			CWAI->RegisterPackages(MerchantAlena->InlineAIPackages);
		}
	}

	// 3.4 Town Bailiff: Radim (Law Enforcement, Southeast Magistrate Plaza)
	FVector PosRadim = SpawnOrigin - Forward * 1650.0f + Right * 850.0f;
	FRotator RotRadim = FRotator(0.f, SpawnRot.Yaw + 180.f, 0.f);
	ACWNPCCharacter* BailiffRadim = SpawnTownNPC(
		FName(TEXT("NPC_Radim")), TEXT("治安官·拉迪姆"), FName(TEXT("Faction.Guard")),
		TEXT("Narrative/Dialogues/BailiffRadim.dialogue"), PosRadim, RotRadim,
		FLinearColor(0.68f, 0.12f, 0.18f), FName(TEXT("SmartObject_Radim")));
	if (BailiffRadim)
	{
		if (BailiffRadim->BaseNegotiationDifficulty <= 50)
		{
			BailiffRadim->BaseNegotiationDifficulty = 75;
		}
		if (BailiffRadim->InlineAIPackages.Num() == 0)
		{
			const FVector RadimLoc = BailiffRadim->GetActorLocation();
			FCWAIPackage PkgPatrol;
			PkgPatrol.PackageName = FName(TEXT("Patrol_MagistratePlaza"));
			PkgPatrol.PackageType = ECWAIPackageType::Patrol;
			PkgPatrol.Priority = 10;
			PkgPatrol.PatrolMode = ECWPatrolMode::PingPong;
			PkgPatrol.PatrolWaypoints.Add(RadimLoc);
			PkgPatrol.PatrolWaypoints.Add(RadimLoc + Forward * 220.0f);
			PkgPatrol.PatrolWaypoints.Add(RadimLoc - Right * 200.0f);
			PkgPatrol.MovementSpeed = 160.0f;
			PkgPatrol.DwellTimeMin = 3.0f;
			PkgPatrol.DwellTimeMax = 5.0f;
			PkgPatrol.IdleBarks.Add(FText::FromString(TEXT("城镇治安不容任何破坏。")));
			PkgPatrol.IdleBarks.Add(FText::FromString(TEXT("领主府失窃烛台案，任何人有线索速来报案！")));
			BailiffRadim->InlineAIPackages.Add(PkgPatrol);

			FCWAIPackage PkgInvestigate;
			PkgInvestigate.PackageName = FName(TEXT("Investigate_CrimeScene"));
			PkgInvestigate.PackageType = ECWAIPackageType::Investigate;
			PkgInvestigate.Priority = 50;
			PkgInvestigate.MovementSpeed = 200.0f;
			PkgInvestigate.ActivationBark = FText::FromString(TEXT("公堂威严所在，何人在喧哗作乱？！"));
			BailiffRadim->InlineAIPackages.Add(PkgInvestigate);
		}

		if (ACWAIController* CWAI = BailiffRadim->GetCWAIController())
		{
			CWAI->RegisterPackages(BailiffRadim->InlineAIPackages);
		}

		// 在执政司公堂案几放置公堂文书手谕 (Item_PassagePermit)
		FVector PosPermit = SnapItemToGround(BailiffRadim->GetActorLocation() + Forward * 70.0f - Right * 40.0f);
		EnsureGroundItem(FName(TEXT("Item_PassagePermit")), TEXT("治安官公堂通行手谕"), FName(TEXT("NPC_Radim")), PosPermit, FRotator::ZeroRotator);
	}

	// 3.5 Black Market Fence: Fritz (East Shadow Alley)
	FVector PosFritz = FVector(860.0f, -2440.0f, 98.0f);
	FRotator RotFritz = FRotator(0.f, -40.f, 0.f);
	ACWNPCCharacter* FenceFritz = SpawnTownNPC(
		FName(TEXT("NPC_Fritz")), TEXT("黑市掮客·弗里茨"), FName(TEXT("Faction.Outlaw")),
		TEXT("Narrative/Dialogues/Fritz.dialogue"), PosFritz, RotFritz,
		FLinearColor(0.32f, 0.15f, 0.45f), FName(TEXT("SmartObject_Fritz")));
	if (FenceFritz)
	{
		if (FenceFritz->InlineAIPackages.Num() == 0)
		{
			FCWAIPackage PkgWander;
			PkgWander.PackageName = FName(TEXT("Wander_ShadowAlley"));
			PkgWander.PackageType = ECWAIPackageType::Wander;
			PkgWander.Priority = 10;
			PkgWander.AnchorLocation = FenceFritz->GetActorLocation();
			PkgWander.WanderRadius = 40.0f;
			PkgWander.MovementSpeed = 50.0f;
			PkgWander.DwellTimeMin = 10.0f;
			PkgWander.DwellTimeMax = 20.0f;
			PkgWander.IdleBarks.Add(FText::FromString(TEXT("嘘……有来路不明的货？我按高价收。")));
			PkgWander.IdleBarks.Add(FText::FromString(TEXT("少盯着我看，巡警还在到处搜查呢。")));
			FenceFritz->InlineAIPackages.Add(PkgWander);

			FCWAIPackage PkgFlee;
			PkgFlee.PackageName = FName(TEXT("Flee_Shadows"));
			PkgFlee.PackageType = ECWAIPackageType::Flee;
			PkgFlee.Priority = 80;
			PkgFlee.MovementSpeed = 370.0f;
			PkgFlee.ActivationBark = FText::FromString(TEXT("该死！点子扎手，先撤了！"));
			FenceFritz->InlineAIPackages.Add(PkgFlee);
		}

		if (ACWAIController* CWAI = FenceFritz->GetCWAIController())
		{
			CWAI->RegisterPackages(FenceFritz->InlineAIPackages);
		}
	}

	// Register all pre-existing + fallback map items into GM->WorldSimulation Ground container
	if (GM->WorldSimulation && GM->WorldState)
	{
		int32 MapItemCount = 0;
		for (TActorIterator<ACWItemActor> It(World); It; ++It)
		{
			if (ACWItemActor* Item = *It)
			{
				if (!GM->WorldState->HasItem(FName(TEXT("Ground")), Item->ItemUniqueId, Item->Count))
				{
					GM->WorldSimulation->AddItemStack(
						FName(TEXT("Ground")),
						FCWItemStack(Item->ItemUniqueId, Item->Count, Item->bIsStolen, Item->OriginalOwnerID));
				}
				MapItemCount++;
			}
		}
		UE_LOG(LogCW, Display, TEXT("   Registered %d items into Ground container."), MapItemCount);
	}

	// 3.6 Register Compass POIs on Player HUD (using actual actor locations)
	if (APlayerController* PCGuard = World->GetFirstPlayerController())
	{
		if (ACWHUD* AIHUD = Cast<ACWHUD>(PCGuard->GetHUD()))
		{
			AIHUD->RegisterPOI(FName(TEXT("北门守卫·格雷格")), GuardGreg ? GuardGreg->GetActorLocation() : PosGuard1, FLinearColor(0.2f, 0.85f, 1.0f));
			AIHUD->RegisterPOI(FName(TEXT("北门守卫·汉斯")), GuardHans ? GuardHans->GetActorLocation() : PosGuard2, FLinearColor(0.3f, 0.65f, 0.95f));
			AIHUD->RegisterPOI(FName(TEXT("木工坊·库尼什")), DebtorKunesh ? DebtorKunesh->GetActorLocation() : PosKunesh, FLinearColor(0.85f, 0.55f, 0.25f));
			AIHUD->RegisterPOI(FName(TEXT("杂货铺·阿廖娜")), MerchantAlena ? MerchantAlena->GetActorLocation() : PosAlena, FLinearColor(1.0f, 0.85f, 0.2f));
			AIHUD->RegisterPOI(FName(TEXT("执政司·拉迪姆")), BailiffRadim ? BailiffRadim->GetActorLocation() : PosRadim, FLinearColor(1.0f, 0.25f, 0.25f));
			AIHUD->RegisterPOI(FName(TEXT("黑市巷·弗里茨")), FenceFritz ? FenceFritz->GetActorLocation() : PosFritz, FLinearColor(0.65f, 0.3f, 0.85f));
		}
	}

	// 3.7 部署 M1 微型系统沙盒三类交互实体（Find-Or-Spawn）
	// A. 暗巷宝箱 (Container_AlleyChest) - 内置失窃纯银烛台 (3.5kg, 红标赃物)
	FVector ChestPos = SnapItemToGround(FVector(960.f, -2380.f, 15.f));
	ACWInteractableActor* AlleyChest = ExistingInteractables.FindRef(FName(TEXT("Container_AlleyChest")));
	if (AlleyChest)
	{
		ChestPos = AlleyChest->GetActorLocation();
		if (AlleyChest->ExtraContainedItems.Num() == 0)
		{
			AlleyChest->ExtraContainedItems = {
				FCWItemStack(FName(TEXT("Item_GoldCoin")), 15, true, FName(TEXT("Lord_Manor")), 0.01f, 1),
				FCWItemStack(FName(TEXT("Item_Potion_Health")), 1, false, FName(TEXT("Player")), 0.5f, 30)
			};
		}
		if (AlleyChest->InspectionLeadText.IsEmpty())
		{
			AlleyChest->InspectionLeadText = FText::FromString(TEXT("暗巷墙角一只被破旧帆布半遮住的雕花木箱，铜扣松动，箱盖缝隙里透出暗巷潮湿的霉味。"));
		}
		AlleyChest->ApplyVisualStyling();
	}
	else
	{
		AlleyChest = World->SpawnActor<ACWInteractableActor>(
			ACWInteractableActor::StaticClass(),
			ChestPos,
			FRotator(0.f, -45.f, 0.f),
			SpawnParams);
		if (AlleyChest)
		{
			AlleyChest->InteractableID = FName(TEXT("Container_AlleyChest"));
			AlleyChest->DisplayName = FText::FromString(TEXT("暗巷宝箱"));
			AlleyChest->InteractVerb = FText::FromString(TEXT("开启"));
			AlleyChest->InteractableType = ECWInteractableType::Chest;
			AlleyChest->ContainedItemID = FName(TEXT("Item_Silver_Candlestick"));
			AlleyChest->ContainedItemDisplayName = FText::FromString(TEXT("失窃的纯银烛台"));
			AlleyChest->ContainedItemCount = 1;
			AlleyChest->ContainedItemWeight = 3.5f;
			AlleyChest->bContainedItemStolen = true;
			AlleyChest->ExtraContainedItems = {
				FCWItemStack(FName(TEXT("Item_GoldCoin")), 15, true, FName(TEXT("Lord_Manor")), 0.01f, 1),
				FCWItemStack(FName(TEXT("Item_Potion_Health")), 1, false, FName(TEXT("Player")), 0.5f, 30)
			};
			AlleyChest->InspectionLeadText = FText::FromString(TEXT("暗巷墙角一只被破旧帆布半遮住的雕花木箱，铜扣松动，箱盖缝隙里透出暗巷潮湿的霉味。"));
			AlleyChest->ApplyVisualStyling();
			UE_LOG(LogCW, Display, TEXT("   [Sandbox M1] 兜底部署暗巷宝箱于: %s"), *ChestPos.ToString());
		}
	}

	// B. 城门告示牌 (Interactable_NoticeBoard) - 位于哨卡右侧路肩，微倾朝向进城旅者
	FVector NoticePos = SnapItemToGround(FVector(230.f, -2150.f, 15.f));
	ACWInteractableActor* NoticeBoard = ExistingInteractables.FindRef(FName(TEXT("Interactable_NoticeBoard")));
	if (NoticeBoard)
	{
		NoticePos = NoticeBoard->GetActorLocation();
		NoticeBoard->ApplyVisualStyling();
	}
	else
	{
		NoticeBoard = World->SpawnActor<ACWInteractableActor>(
			ACWInteractableActor::StaticClass(),
			NoticePos,
			FRotator(0.f, -70.f, 0.f),
			SpawnParams);
		if (NoticeBoard)
		{
			NoticeBoard->InteractableID = FName(TEXT("Interactable_NoticeBoard"));
			NoticeBoard->DisplayName = FText::FromString(TEXT("北门戒严告示牌"));
			NoticeBoard->InteractVerb = FText::FromString(TEXT("阅读"));
			NoticeBoard->SetInteractableType(ECWInteractableType::NoticeBoard);
			NoticeBoard->DocumentContent = FText::FromString(TEXT("【北门防卫军戒严通告】\n近日领主官邸遭窃，重要证物【纯银烛台】下落不明。\n全城实施一级宵禁，北门无通行手谕严禁出入！\n——守卫队长 格雷格"));
			NoticeBoard->ApplyVisualStyling();
			UE_LOG(LogCW, Display, TEXT("   [Sandbox M1] 兜底部署城门告示牌于: %s"), *NoticePos.ToString());
		}
	}

	// C. 北门机关防卫大门 (Actor_NorthGate) - 居中横跨主干道防卫通道 (X=0, Y=-1700, Yaw=90)
	FVector GatePos = SnapItemToGround(FVector(0.f, -1700.f, 15.f));
	ACWInteractableActor* NorthGate = ExistingInteractables.FindRef(FName(TEXT("Actor_NorthGate")));
	if (NorthGate)
	{
		GatePos = NorthGate->GetActorLocation();
		if (NorthGate->RequiredKeyID.IsNone())
		{
			NorthGate->RequiredKeyID = FName(TEXT("Item_GateKey"));
		}
		if (!NorthGate->RequiredFactTag.IsValid())
		{
			NorthGate->RequiredFactTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Fact.Guard.Yielded")), false);
		}
		NorthGate->ApplyVisualStyling();
	}
	else
	{
		NorthGate = World->SpawnActor<ACWInteractableActor>(
			ACWInteractableActor::StaticClass(),
			GatePos,
			FRotator(0.f, 90.f, 0.f),
			SpawnParams);
		if (NorthGate)
		{
			NorthGate->InteractableID = FName(TEXT("Actor_NorthGate"));
			NorthGate->DisplayName = FText::FromString(TEXT("北门防卫大门"));
			NorthGate->InteractVerb = FText::FromString(TEXT("推开"));
			NorthGate->SetInteractableType(ECWInteractableType::Gate);
			NorthGate->bIsLocked = true;
			NorthGate->RequiredKeyID = FName(TEXT("Item_GateKey"));
			NorthGate->RequiredFactTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Fact.Guard.Yielded")), false);
			NorthGate->ApplyVisualStyling();
			UE_LOG(LogCW, Display, TEXT("   [Sandbox M1] 兜底部署北门防卫大门于: %s"), *GatePos.ToString());
		}
	}

	// 注册环境实体罗盘 POI
	if (APlayerController* PCGuard = World->GetFirstPlayerController())
	{
		if (ACWHUD* AIHUD = Cast<ACWHUD>(PCGuard->GetHUD()))
		{
			AIHUD->RegisterPOI(FName(TEXT("暗巷宝箱")), ChestPos, FLinearColor(1.0f, 0.85f, 0.25f));
			AIHUD->RegisterPOI(FName(TEXT("戒严告示牌")), NoticePos, FLinearColor(0.35f, 0.95f, 1.0f));
			AIHUD->RegisterPOI(FName(TEXT("北门防卫大门")), GatePos, FLinearColor(0.4f, 1.0f, 0.5f));
		}
	}

	// 3.8 情境化部署中世纪主题环境物件 (若关卡内已固化 CWThematicProp 则跳过生成)
	if (!bHasBakedThematicProps)
	{
		// 北门哨卡
		SpawnThematicProp(World, SnapItemToGround(FVector(-220.f, -1950.f, 15.f)), FRotator::ZeroRotator, TEXT("Brazier"));
		SpawnThematicProp(World, SnapItemToGround(FVector(220.f, -1950.f, 15.f)), FRotator::ZeroRotator, TEXT("Brazier"));
		SpawnThematicProp(World, SnapItemToGround(FVector(240.f, -1880.f, 15.f)), FRotator(0.f, -90.f, 0.f), TEXT("WeaponRack"));
		SpawnThematicProp(World, SnapItemToGround(FVector(-280.f, -2050.f, 15.f)), FRotator(0.f, 25.f, 0.f), TEXT("Barricade"));
		SpawnThematicProp(World, SnapItemToGround(FVector(280.f, -2150.f, 15.f)), FRotator(0.f, -30.f, 0.f), TEXT("Barricade"));

		// 主干道路旁石质路碑与行道界桩
		SpawnThematicProp(World, SnapItemToGround(FVector(-380.f, -2400.f, 15.f)), FRotator::ZeroRotator, TEXT("StoneMilestone"));
		SpawnThematicProp(World, SnapItemToGround(FVector(380.f, -2400.f, 15.f)), FRotator::ZeroRotator, TEXT("StoneMilestone"));

		// 东部暗巷黑市
		SpawnThematicProp(World, SnapItemToGround(FVector(1040.f, -2340.f, 15.f)), FRotator::ZeroRotator, TEXT("WineBarrel"));
		SpawnThematicProp(World, SnapItemToGround(FVector(1010.f, -2300.f, 15.f)), FRotator::ZeroRotator, TEXT("WineBarrel"));
		SpawnThematicProp(World, SnapItemToGround(FVector(1080.f, -2320.f, 15.f)), FRotator::ZeroRotator, TEXT("WineBarrel"));
		SpawnThematicProp(World, SnapItemToGround(FVector(980.f, -2480.f, 15.f)), FRotator(0.f, 15.f, 0.f), TEXT("WoodCrate"));
		SpawnThematicProp(World, SnapItemToGround(FVector(960.f, -2520.f, 15.f)), FRotator(0.f, -10.f, 0.f), TEXT("WoodCrate"));
		SpawnThematicProp(World, SnapItemToGround(FVector(1020.f, -2500.f, 15.f)), FRotator(0.f, 35.f, 0.f), TEXT("WoodCrate"));
		SpawnThematicProp(World, SnapItemToGround(FVector(890.f, -2390.f, 15.f)), FRotator(0.f, -45.f, 0.f), TEXT("AlleyTable"));

		// 西南杂货铺阿廖娜
		SpawnThematicProp(World, SnapItemToGround(PosAlena + Forward * 50.f), FRotator(0.f, -45.f, 0.f), TEXT("MarketStall"));
		SpawnThematicProp(World, SnapItemToGround(PosAlena - Right * 120.f), FRotator::ZeroRotator, TEXT("WineBarrel"));
		SpawnThematicProp(World, SnapItemToGround(PosAlena + Right * 120.f), FRotator::ZeroRotator, TEXT("WoodCrate"));
		SpawnThematicProp(World, SnapItemToGround(PosAlena + Right * 180.f), FRotator(0.f, 25.f, 0.f), TEXT("WoodCrate"));

		// 西北木工坊库尼什
		SpawnThematicProp(World, SnapItemToGround(PosKunesh + Forward * 50.0f + Right * 120.0f), FRotator::ZeroRotator, TEXT("ChoppingStump"));
		SpawnThematicProp(World, SnapItemToGround(PosKunesh - Forward * 80.0f + Right * 140.0f), FRotator::ZeroRotator, TEXT("WoodCrate"));
		SpawnThematicProp(World, SnapItemToGround(PosKunesh - Forward * 130.0f + Right * 110.0f), FRotator::ZeroRotator, TEXT("WineBarrel"));
	}

	// 4. 预置《城镇暗流：失窃烛台与哨卡戒严》声明式任务图谱 (Declarative Quest Graph)
	if (GM->QuestSubsystem)
	{
		GM->QuestSubsystem->RegisteredNodes.Empty();
		GM->QuestSubsystem->LinearNodeOrder.Empty();
		GM->QuestSubsystem->NodeStates.Empty();

		// 阶段 0: 调查起点 - 城镇漫游与哨卡戒严现状
		FCWQuestCandidateNode NodeStart;
		NodeStart.NodeID = FName(TEXT("Node_NorthGate_Start"));
		NodeStart.TargetNPCID = NAME_None;
		NodeStart.NodeHintText = FText::FromString(TEXT("城镇哨卡戒严，探寻通关出城的途径。"));
		GM->QuestSubsystem->RegisterNode(NodeStart);

		// 阶段 1: 线索支线 - 西街木工坊查访 (库尼什)
		FCWQuestCandidateNode NodeKunesh;
		NodeKunesh.NodeID = FName(TEXT("Node_Investigate_Kunesh"));
		NodeKunesh.TargetNPCID = FName(TEXT("NPC_Kunesh"));
		NodeKunesh.JumpablePolicy = ECWJumpablePolicy::Full;
		NodeKunesh.NodeHintText = FText::FromString(TEXT("西街木工坊的库尼什神色慌张，可搜查工作台欠据或当面对质。"));
		NodeKunesh.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Inquire"), false));
		NodeKunesh.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Accuse"), false));
		GM->QuestSubsystem->RegisterNode(NodeKunesh);

		// 阶段 2: 官方途径 - 执政司审讯与领主悬赏 (拉迪姆)
		FCWQuestCandidateNode NodeRadim;
		NodeRadim.NodeID = FName(TEXT("Node_Approach_Bailiff"));
		NodeRadim.TargetNPCID = FName(TEXT("NPC_Radim"));
		NodeRadim.JumpablePolicy = ECWJumpablePolicy::Full;
		NodeRadim.NodeHintText = FText::FromString(TEXT("治安官拉迪姆正在悬赏失窃银烛台，可呈递赃物换取合规通行手谕。"));
		NodeRadim.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Negotiate"), false));
		NodeRadim.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Inquire"), false));
		GM->QuestSubsystem->RegisterNode(NodeRadim);

		// 阶段 3: 黑市走私 - 暗巷掮客弗里茨 (弗里茨)
		FCWQuestCandidateNode NodeFritz;
		NodeFritz.NodeID = FName(TEXT("Node_Fence_Blackmarket"));
		NodeFritz.TargetNPCID = FName(TEXT("NPC_Fritz"));
		NodeFritz.JumpablePolicy = ECWJumpablePolicy::Full;
		NodeFritz.NodeHintText = FText::FromString(TEXT("东巷黑市掮客弗里茨愿意接盘银烛台，换取大额金币与脱逃路线。"));
		NodeFritz.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Bribe"), false));
		NodeFritz.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Negotiate"), false));
		GM->QuestSubsystem->RegisterNode(NodeFritz);

		// 阶段 4: 终局收束 - 北门哨卡放行检定 (Forbidden 叙事危机关键节点)
		FCWQuestCandidateNode NodeGate;
		NodeGate.NodeID = FName(TEXT("Node_Confront_NorthGate"));
		NodeGate.TargetNPCID = FName(TEXT("Guard_Greg"));
		NodeGate.JumpablePolicy = ECWJumpablePolicy::Forbidden;
		NodeGate.NodeHintText = FText::FromString(TEXT("北门哨卡：出示公堂手谕、双重证据闭环、金钱买通或徒手武力迫使其放行。"));
		NodeGate.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Persuade"), false));
		NodeGate.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Intimidate"), false));
		NodeGate.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Bribe"), false));
		GM->QuestSubsystem->RegisterNode(NodeGate);

		// 阶段 5: 最终通关 - 城门大开
		FCWQuestCandidateNode NodeSuccess;
		NodeSuccess.NodeID = FName(TEXT("Node_Gate_Passed"));
		NodeSuccess.TargetNPCID = NAME_None;
		NodeSuccess.JumpablePolicy = ECWJumpablePolicy::Full;
		NodeSuccess.NodeHintText = FText::FromString(TEXT("北门哨卡路障已撤除，顺利通关出城！"));
		GM->QuestSubsystem->RegisterNode(NodeSuccess);

		GM->QuestSubsystem->CurrentActiveNodeID = FName(TEXT("Node_NorthGate_Start"));
		GM->QuestSubsystem->CurrentStage = 1;
		UE_LOG(LogCW, Display, TEXT("   Pre-registered 5 Parallel Solution Nodes into DeclarativeQuestSubsystem for NorthGatePass."));
	}

	// Trigger initial AutoSave (Skyrim-style: milestone save upon starting/entering world)
	if (GM->SaveManager)
	{
		GM->SaveManager->TriggerAutoSave(TEXT("初抵城镇"));
	}
}


