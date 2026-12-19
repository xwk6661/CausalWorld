// Copyright TheCovertWeb Project. All Rights Reserved.

#include "Core/Scene/CWArenaSceneBuilder.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWBenchmarkRunner.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWWeaponDataAsset.h"
#include "Combat/CWTargetingComponent.h"
#include "Combat/ICWCombatEntityInterface.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWTagMatcher.h"
#include "Dialogue/CWSemanticProvider.h"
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

#include "Core/CWProjectSettings.h"
#include "Character/CWCharacterAnimSetDataAsset.h"

void UCWArenaSceneBuilder::BuildArenaScene(ACWGameModeBase* GM)
{
	if (!GM) { return; }

	UWorld* World = GM->GetWorld();
	if (!World)
	{
		return;
	}

	UE_LOG(LogCW, Log, TEXT("[CombatArena] 初始化纯净独立战斗角斗场场景..."));

	// L1 配置层（NPC 类 / 备用武器 / 默认招式）
	const UCWProjectSettings* Cfg = UCWProjectSettings::Get();

	// 1. 获取玩家角色
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GM, 0);

	// 2. 寻找或动态初始化唯一的角斗场敌人
	ACWNPCCharacter* ArenaEnemy = nullptr;
	// 注：本文件内的 TActorIterator 均为「构建/装配期一次性扫描（非运行时热路径）」，
	// 按 WP-09 分批迁移策略保留（批3），不在每帧 Tick 中执行。
	for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
	{
		ArenaEnemy = *It;
		break;
	}

	// 3. 如果关卡中没有预置 NPC，则在玩家正前方 600cm 处动态生成一个
	if (!ArenaEnemy)
	{
		FVector SpawnLocation(0.f, 400.f, 108.f);
		FRotator SpawnRotation(0.f, -90.f, 0.f);
		if (PlayerPawn)
		{
			SpawnLocation = PlayerPawn->GetActorLocation() + PlayerPawn->GetActorForwardVector() * 600.0f;
			SpawnRotation = (-PlayerPawn->GetActorForwardVector()).Rotation();
		}

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

		UClass* EnemyClass = ACWNPCCharacter::StaticClass();
		UClass* BPEnemyClass = Cfg
			? Cfg->ResolveDefaultNPCClass(ACWNPCCharacter::StaticClass()).Get()
			: ACWNPCCharacter::StaticClass();
		if (BPEnemyClass)
		{
			EnemyClass = BPEnemyClass;
		}

		ArenaEnemy = World->SpawnActor<ACWNPCCharacter>(EnemyClass, SpawnLocation, SpawnRotation, SpawnParams);
	}


	if (ArenaEnemy)
	{
		ArenaEnemy->NPCID = FName(TEXT("Arena_Enemy"));
		ArenaEnemy->DisplayName = FText::FromString(TEXT("角斗试炼傀儡"));

		// 确保武器与战斗配置就绪
		UCWCombatComponent* CombatComp = ArenaEnemy->GetCombatComponent();
		if (CombatComp)
		{
			if (!CombatComp->DefaultWeapon)
			{
				// 默认徒手招式资产来自角色动作集（CharacterAnimSet->DefaultMoveset），不再硬编码 DA 路径
				UCWWeaponDataAsset* DefaultWeaponDA = nullptr;
				if (Cfg)
				{
					if (const UCWCharacterAnimSetDataAsset* AnimSet = Cfg->ResolveCharacterAnimSet())
					{
						DefaultWeaponDA = AnimSet->DefaultMoveset.LoadSynchronous();
					}
				}
				if (DefaultWeaponDA)
				{
					CombatComp->DefaultWeapon = DefaultWeaponDA;
					CombatComp->EquipWeapon(DefaultWeaponDA);
				}
			}

		}

		// 恢复活跃行为AI：配置为具备类魂真实战斗逻辑的试炼对手
		ArenaEnemy->bIsTrainingDummy = false;
		ArenaEnemy->DisplayName = FText::FromString(TEXT("角斗试炼武士"));

		// 为角斗场敌人装配骑士单手剑招式 (全套类魂轻重连击、格挡与单手剑专属移动 BlendSpace)
		if (UCWWeaponDataAsset* SwordWeapon = Cfg ? Cfg->ResolveSecondaryWeaponAsset() : nullptr)
		{
			ArenaEnemy->EquipWeapon(SwordWeapon);
		}

		// 任务 2 需求 1: 增加 NPC 血量，以便进行更充分的战斗测试
		if (ArenaEnemy->SpecialStats)
		{
			ArenaEnemy->SpecialStats->Endurance = 46; // 80 + 46 * 20 = 1000 HP 充沛血量，支持多轮充分测试
			ArenaEnemy->SpecialStats->CurrentHealth = ArenaEnemy->SpecialStats->GetMaxHealth();
			// 任务 2 需求 4: 将当前竞技场战斗所使用的 NPC 移动速度降低 50%
			ArenaEnemy->SpecialStats->CustomSpeedMultiplier = 0.5f;
		}
		if (GM->WorldSimulation)
		{
			GM->WorldSimulation->SyncEntityHealth(ArenaEnemy->NPCID, ArenaEnemy->SpecialStats ? ArenaEnemy->SpecialStats->GetMaxHealth() : 1000.0f);
		}

		if (ACWAIController* AICon = ArenaEnemy->GetCWAIController())
		{
			FCWAIPackage CombatPkg;
			CombatPkg.PackageName = FName(TEXT("Combat_ArenaDuel"));
			CombatPkg.PackageType = ECWAIPackageType::Combat;
			CombatPkg.CombatMode = ECWCombatMode::Melee;
			CombatPkg.CombatEngagementDistance = 240.0f;
			CombatPkg.AttackCooldownDuration = 2.4f;
			CombatPkg.MovementSpeed = 85.0f; // 竞技场 NPC 移速降低 50% (原 170.0f -> 85.0f)
			CombatPkg.AcceptanceRadius = 160.0f;
			CombatPkg.Priority = 100;
			CombatPkg.IdleBarks = {
				FText::FromString(TEXT("来吧，展示你的身手！")),
				FText::FromString(TEXT("拔剑吧！不要分心！")),
				FText::FromString(TEXT("看招！")),
				FText::FromString(TEXT("破绽太明显了！"))
			};

			AICon->RegisterPackages({ CombatPkg });

			if (PlayerPawn)
			{
				ArenaEnemy->CombatTarget = PlayerPawn;
				AICon->TriggerHostileCombat(PlayerPawn);
			}
		}

		ArenaEnemy->UpdateMovementConstraints();

		UE_LOG(LogCW, Log, TEXT("[CombatArena] 角斗场类魂高阶战斗对手就绪: %s (战术环绕、连招与即时防御反制激活)"), 
			*ArenaEnemy->GetName());
	}

	UE_LOG(LogCW, Log, TEXT("[CombatArena] 纯净战斗场景装配完毕 (1 地面, 1 玩家, 1 敌人)！"));
}


