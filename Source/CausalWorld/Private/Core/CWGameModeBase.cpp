// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/CWGameModeBase.h"
#include "Core/CWBenchmarkRunner.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWWeaponDataAsset.h"
#include "Combat/CWTargetingComponent.h"
#include "Combat/ICWCombatEntityInterface.h"
#include "Simulation/WorldState.h"
#include "Simulation/WorldSimulation.h"
#include "Simulation/TagMatcher.h"
#include "Simulation/Quest/DeclarativeQuestSubsystem.h"
#include "Dialogue/AgentMind.h"
#include "Dialogue/SemanticProvider.h"
#include "Dialogue/CWTextAssembler.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "Simulation/SpecialStatsComponent.h"
#include "Interaction/CWSmartObjectComponent.h"
#include "Simulation/Quest/PreemptiveFactTracker.h"
#include "Interaction/InteractionFlowDispatcher.h"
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

ACWGameModeBase::ACWGameModeBase()
{
	WorldState = nullptr;
	WorldSimulation = nullptr;
	TagMatcher = nullptr;
	QuestSubsystem = nullptr;
	AgentMind = nullptr;
	SaveManager = nullptr;
	BenchmarkRunner = nullptr;

	// 优先使用标准化 BP_CWCharacter，若未加载则回退到 BP_AIWorldCharacter 或 C++ 原生类
	static ConstructorHelpers::FClassFinder<APawn> CWCharacterBPClass(TEXT("/Game/Core/Blueprints/BP_CWCharacter"));
	if (CWCharacterBPClass.Class != nullptr)
	{
		DefaultPawnClass = CWCharacterBPClass.Class;
	}
	else
	{
		static ConstructorHelpers::FClassFinder<APawn> PlayerPawnBPClass(TEXT("/Game/_ThirdParty/Legacy_AIWorld/BP_AIWorldCharacter"));
		if (PlayerPawnBPClass.Class != nullptr)
		{
			DefaultPawnClass = PlayerPawnBPClass.Class;
		}
		else
		{
			DefaultPawnClass = ACWCharacter::StaticClass();
		}
	}

	// 优先使用标准化 BP_CWHUD，若未加载则回退到原生 C++ CWHUD
	static ConstructorHelpers::FClassFinder<AHUD> CWHUDBPClass(TEXT("/Game/Core/Blueprints/BP_CWHUD"));
	if (CWHUDBPClass.Class != nullptr)
	{
		HUDClass = CWHUDBPClass.Class;
	}
	else
	{
		HUDClass = ACWHUD::StaticClass();
	}
}

void ACWGameModeBase::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// 1. 初始化单一真理源状态仓库 (WorldState SSOT)
	WorldState = NewObject<UWorldState>(this, TEXT("WorldState"));

	// 2. 初始化权威单写者世界模拟器 (WorldSimulation)
	WorldSimulation = NewObject<UWorldSimulation>(this, TEXT("WorldSimulation"));
	WorldSimulation->Initialize(WorldState);
	WorldSimulation->OnWorldEventEmitted.AddDynamic(this, &ACWGameModeBase::HandleLiveWorldEvent);

	// 3. 初始化语义等价标签匹配器并加载默认同义闭包规则
	TagMatcher = NewObject<UTagMatcher>(this, TEXT("TagMatcher"));
	TagMatcher->InitializeDefaultRules();

	// 4. 初始化声明式任务图谱子系统并挂载世界模拟器写出口
	QuestSubsystem = NewObject<UDeclarativeQuestSubsystem>(this, TEXT("QuestSubsystem"));
	QuestSubsystem->Initialize(WorldSimulation);

	// 5. 初始化 5-Slot 语义微图推理中枢
	AgentMind = NewObject<UAgentMind>(this, TEXT("AgentMind"));
	AgentMind->Initialize(TagMatcher);

	// 5.5 初始化 Step 2 异步语义路由、受控文本组装与通用调度器
	SemanticProvider = NewObject<UCWHttpSemanticProvider>(this, TEXT("SemanticProvider"));
	TextAssembler = NewObject<UCWTextAssembler>(this, TEXT("TextAssembler"));
	InteractionDispatcher = NewObject<UInteractionFlowDispatcher>(this, TEXT("InteractionDispatcher"));

	// 6. 初始化工业级存档管理器并绑定当前场景
	SaveManager = NewObject<UCWSaveManager>(this, TEXT("SaveManager"));
	SaveManager->Initialize(GetWorld());

	UE_LOG(LogCW, Log, TEXT("[CWGameModeBase] GameMode 初始化完毕，单写者因果权威与子系统装配就绪。"));
}


void ACWGameModeBase::StartPlay()
{
	Super::StartPlay();

	// Suppress on-screen debug warnings like 'NAVMESH NEEDS TO BE REBUILT'
	if (GEngine && GetWorld())
	{
		GEngine->Exec(GetWorld(), TEXT("DisableAllScreenMessages"));
	}

#if WITH_EDITOR
	if (FParse::Param(FCommandLine::Get(), TEXT("cwfixupblendspaces")))
	{
		UCWCombatComponent::FixupLocomotionBlendSpaces();
		FPlatformMisc::RequestExit(false);
		return;
	}
#endif

	if (FParse::Param(FCommandLine::Get(), TEXT("cwbench")) || FParse::Param(FCommandLine::Get(), TEXT("aiwbench")))
	{
		FString Scenario = TEXT("tes_features");
		if (!FParse::Value(FCommandLine::Get(), TEXT("cwscenario="), Scenario))
		{
			FParse::Value(FCommandLine::Get(), TEXT("aiwscenario="), Scenario);
		}

		UE_LOG(LogCW, Display, TEXT("================================================================"));
		UE_LOG(LogCW, Display, TEXT("   STARTING CAUSALWORLD AUTOMATED HEADLESS BENCHMARK (%s)"), *Scenario);
		UE_LOG(LogCW, Display, TEXT("================================================================"));

		RunHeadlessBenchmark(Scenario);
	}
	else
	{
		UWorld* World = GetWorld();
		FString MapName = World ? World->GetMapName() : TEXT("");
		if (World)
		{
			MapName.RemoveFromStart(World->StreamingLevelsPrefix);
		}
		if (MapName.Contains(TEXT("CombatArena")))
		{
			SetupCombatArenaScene();

			// 启动自检：玩家 Pawn 的实际控制权与战斗装配状态（3 秒后输出，覆盖登录/占控完成时点）
			if (World)
			{
				FTimerHandle StartupProbeHandle;
				World->GetTimerManager().SetTimer(StartupProbeHandle, [this]()
				{
					UWorld* ProbeWorld = GetWorld();
					APlayerController* PC = ProbeWorld ? ProbeWorld->GetFirstPlayerController() : nullptr;
					APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;

					UE_LOG(LogCW, Log, TEXT("[StartupProbe] 玩家控制器=%s 受控 Pawn=%s 类=%s"),
						PC ? TEXT("已创建") : TEXT("缺失"),
						PlayerPawn ? *PlayerPawn->GetName() : TEXT("缺失"),
						PlayerPawn ? *PlayerPawn->GetClass()->GetName() : TEXT("无"));

					if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PlayerPawn))
					{
						UCWCombatComponent* Combat = PlayerChar->GetCombatComponent();

						UE_LOG(LogCW, Log, TEXT("[StartupProbe] 战斗组件=%s 武器=%s 轻击招式=%d 段 重击蒙太奇=%s 战技蒙太奇=%s"),
							Combat ? TEXT("有效") : TEXT("缺失"),
							(Combat && Combat->GetCurrentWeapon()) ? *Combat->GetCurrentWeapon()->GetName() : TEXT("NONE"),
							Combat ? Combat->LightAttackCombo.Num() : 0,
							(Combat && Combat->HeavyAttack.Montage) ? *Combat->HeavyAttack.Montage->GetName() : TEXT("NONE"),
							(Combat && Combat->GetCurrentWeapon() && Combat->GetCurrentWeapon()->WeaponArt.Montage)
								? *Combat->GetCurrentWeapon()->WeaponArt.Montage->GetName() : TEXT("NONE"));

						// 可选端到端战斗探针：命令行加 -cwcombatprobe 时自动模拟一次完整三段连招，
						// 并沿途抓取引擎截图 + 记录位移，用于无人值守验证"跟手度 / 滑步 / 飞踢姿态"。
						if (FParse::Param(FCommandLine::Get(), TEXT("cwcombatprobe")) && Combat)
						{
							RunCombatVisualProbe();
						}

					// 确保 ArenaEnemy 已与玩家完成战斗锁定与战术 AI 激活
					for (TActorIterator<ACWNPCCharacter> It(ProbeWorld); It; ++It)
					{
						ACWNPCCharacter* Enemy = *It;
						if (Enemy && Enemy->NPCID == FName(TEXT("Arena_Enemy")))
						{
							if (ACWAIController* AICon = Enemy->GetCWAIController())
							{
								if (!AICon->GetThreatActor() || AICon->GetAlertLevel() != ECWAlertLevel::Hostile)
								{
									Enemy->bIsTrainingDummy = false;
									Enemy->CombatTarget = PlayerPawn;
									AICon->TriggerHostileCombat(PlayerPawn);
									UE_LOG(LogCW, Log, TEXT("[StartupProbe] 重新为竞技场对手绑定玩家目标并激活战斗"));
								}
							}
							break;
						}
					}
				}
				else if (!PlayerPawn && PC)
				{
					UE_LOG(LogCW, Error, TEXT("[StartupProbe] 玩家控制器存在但没有任何受控 Pawn —— 输入将无处投递，攻击必然无响应！"));
				}
			}, 3.0f, false);
			}
		}
		else if (MapName.Contains(TEXT("Mirehaven")))
		{
			SetupMirehavenAbbeyScene();
			if (FParse::Param(FCommandLine::Get(), TEXT("cwmirehavenprobe")))
			{
				RunMirehavenVisualProbe();
			}
		}
		else
		{
#if WITH_EDITOR
			static bool bFixedUpBlendSpacesOnce = false;
			if (!bFixedUpBlendSpacesOnce)
			{
				bFixedUpBlendSpacesOnce = true;
				UCWCombatComponent::FixupLocomotionBlendSpaces();
			}
#endif
			SetupPlayableDemoScene();
			if (FParse::Param(FCommandLine::Get(), TEXT("cwsandboxprobe")))
			{
				RunSandboxVisualProbe();
			}
		}
	}
}


void ACWGameModeBase::RunCombatVisualProbe()
{
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	if (!World || !PlayerChar)
	{
		UE_LOG(LogCW, Error, TEXT("[CombatProbe] 无法启动视觉探针：玩家角色缺失"));
		return;
	}

	// 1. 传送到假人正前方 220cm 并正对假人，确保飞踢姿态完整入画
	ACWNPCCharacter* Dummy = nullptr;
	for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
	{
		Dummy = *It;
		break;
	}
	if (Dummy)
	{
		const FVector DummyLoc = Dummy->GetActorLocation();
		FVector Dir = (DummyLoc - PlayerChar->GetActorLocation()).GetSafeNormal2D();
		if (Dir.IsNearlyZero())
		{
			Dir = FVector::ForwardVector;
		}
		const FVector Target = DummyLoc - Dir * 220.0f;
		PlayerChar->SetActorLocation(
			FVector(Target.X, Target.Y, PlayerChar->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
		PlayerChar->SetActorRotation(FRotator(0.0f, Dir.Rotation().Yaw, 0.0f));
	}

	UE_LOG(LogCW, Warning, TEXT("[CombatProbe] 探针起点位置=%s 速度=%s"),
		*PlayerChar->GetActorLocation().ToCompactString(), *PlayerChar->GetVelocity().ToCompactString());

	// 侧视机位：把控制旋转偏转 90°，让镜头从侧面观察第三段飞踢，便于核验"腿是否真的踢出"
	if (PC)
	{
		PC->SetControlRotation(FRotator(-10.0f, PlayerChar->GetActorRotation().Yaw + 90.0f, 0.0f));
	}

	TWeakObjectPtr<ACWCharacter> WeakChar(PlayerChar);
	TWeakObjectPtr<ACWGameModeBase> WeakThis(this);

	auto Snapshot = [WeakChar, WeakThis](const FString& Label)
	{
		if (!WeakChar.IsValid() || !WeakThis.IsValid())
		{
			return;
		}
		ACWCharacter* Char = WeakChar.Get();
		UCWCombatComponent* Combat = Char->GetCombatComponent();
		UE_LOG(LogCW, Warning, TEXT("[CombatProbe] %s | 位置=%s | 速度=%s | 状态=%d | 蒙太奇进度=%.2f"),
			*Label,
			*Char->GetActorLocation().ToCompactString(),
			*Char->GetVelocity().ToCompactString(),
			Combat ? (int32)Combat->CurrentCombatState : -1,
			Combat ? Combat->GetActiveAttackProgress() : -1.0f);
		FScreenshotRequest::RequestScreenshot(Label, false, false);
	};

	auto DoAttack = [WeakChar](const TCHAR* Tag)
	{
		if (!WeakChar.IsValid())
		{
			return;
		}
		UCWCombatComponent* Combat = WeakChar->GetCombatComponent();
		const bool bOk = Combat ? Combat->RequestLightAttack() : false;
		UE_LOG(LogCW, Warning, TEXT("[CombatProbe] %s 请求=轻击 结果=%s"), Tag, bOk ? TEXT("已出招") : TEXT("被拒绝"));
	};

	auto ScheduleAt = [World](float Delay, TFunction<void()> Fn)
	{
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, MoveTemp(Fn), Delay, false);
	};

	// 2. 自动三段连招时间轴（每段点击间隔 0.55s，模拟正常玩家节奏）
	ScheduleAt(0.30f, [Snapshot]() { Snapshot(TEXT("Probe_00_Idle")); });
	ScheduleAt(0.50f, [DoAttack]() { DoAttack(TEXT("[1段]")); });
	ScheduleAt(0.80f, [Snapshot]() { Snapshot(TEXT("Probe_01_Light1_Mid")); });
	ScheduleAt(1.05f, [DoAttack]() { DoAttack(TEXT("[2段]")); });
	ScheduleAt(1.35f, [Snapshot]() { Snapshot(TEXT("Probe_02_Light2_Mid")); });
	ScheduleAt(1.60f, [DoAttack]() { DoAttack(TEXT("[3段]")); });
	ScheduleAt(1.85f, [Snapshot]() { Snapshot(TEXT("Probe_03_Kick_A")); });
	ScheduleAt(2.15f, [Snapshot]() { Snapshot(TEXT("Probe_04_Kick_B")); });
	ScheduleAt(2.45f, [Snapshot]() { Snapshot(TEXT("Probe_05_Kick_C")); });
	ScheduleAt(2.90f, [Snapshot]() { Snapshot(TEXT("Probe_06_After")); });

	// 3. 输入链路去重验证：注入一次真实鼠标左键事件，日志中应当只出现一行 "[Input] OnLeftClick 派发"
	ScheduleAt(3.40f, [WeakThis]()
	{
		if (!WeakThis.IsValid())
		{
			return;
		}
		UWorld* W = WeakThis->GetWorld();
		APlayerController* ProbePC = W ? W->GetFirstPlayerController() : nullptr;
		if (ProbePC)
		{
			UE_LOG(LogCW, Warning, TEXT("[CombatProbe] >>> 注入单次鼠标左键按下事件，请核对下方 OnLeftClick 派发次数（应为 1）"));
			ProbePC->InputKey(FInputKeyParams(EKeys::LeftMouseButton, IE_Pressed, 1.0, false));
			ProbePC->InputKey(FInputKeyParams(EKeys::LeftMouseButton, IE_Released, 0.0, false));
		}
	});
}

void ACWGameModeBase::RunSandboxVisualProbe()
{
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	if (!World || !PlayerChar || !PC)
	{
		UE_LOG(LogCW, Error, TEXT("[SandboxProbe] 无法启动沙盒视觉探针：玩家或世界缺失"));
		return;
	}

	UE_LOG(LogCW, Warning, TEXT("[SandboxProbe] ================================================================"));
	UE_LOG(LogCW, Warning, TEXT("   STARTING SANDBOX VISUAL & INTERACTION MULTI-ANGLE PROBE"));
	UE_LOG(LogCW, Warning, TEXT("================================================================"));

	TWeakObjectPtr<ACWCharacter> WeakChar(PlayerChar);
	TWeakObjectPtr<APlayerController> WeakPC(PC);
	TWeakObjectPtr<ACWGameModeBase> WeakThis(this);

	auto Snapshot = [](const FString& Label)
	{
		UE_LOG(LogCW, Warning, TEXT("[SandboxProbe] >>> 抓取视口渲染截图: %s"), *Label);
		FScreenshotRequest::RequestScreenshot(Label, false, false);
	};

	auto ScheduleAt = [World](float Delay, TFunction<void()> Fn)
	{
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, MoveTemp(Fn), Delay, false);
	};

	// 0.8s: 场景全景初始视角 (从出生点眺望北门主街、哨卡与远景)
	ScheduleAt(0.8f, [WeakChar, WeakPC, Snapshot]()
	{
		if (!WeakChar.IsValid() || !WeakPC.IsValid()) return;
		WeakPC->SetControlRotation(FRotator(-4.0f, 90.0f, 0.0f));
		Snapshot(TEXT("Sandbox_01_SpawnOverview"));
	});

	// 2.0s: 传送至北门哨卡前方，正面聚焦【北门戒严告示牌】与要塞大门 (激活菱形角标与准星)
	ScheduleAt(2.0f, [WeakChar, WeakPC]()
	{
		if (!WeakChar.IsValid() || !WeakPC.IsValid()) return;
		WeakChar->SetActorLocation(FVector(190.0f, -2270.0f, 98.0f), false, nullptr, ETeleportType::TeleportPhysics);
		WeakPC->SetControlRotation(FRotator(-6.0f, 70.0f, 0.0f));
	});

	// 2.3s: 抓取告示牌与要塞大门截图 (避开传送瞬态动态模糊)
	ScheduleAt(2.3f, [Snapshot]()
	{
		Snapshot(TEXT("Sandbox_02_NoticeBoard_And_Gate"));
	});

	// 3.2s: 与北门守卫格雷格触发交互 -> 激活 0.35s 过肩特写运镜
	ScheduleAt(3.2f, [WeakChar, WeakPC, WeakThis]()
	{
		if (!WeakChar.IsValid() || !WeakPC.IsValid() || !WeakThis.IsValid()) return;
		WeakChar->SetActorLocation(FVector(160.0f, -2040.0f, 98.0f), false, nullptr, ETeleportType::TeleportPhysics);
		WeakPC->SetControlRotation(FRotator(0.0f, 90.0f, 0.0f));

		for (TActorIterator<ACWNPCCharacter> It(WeakThis->GetWorld()); It; ++It)
		{
			if (It->NPCID == FName(TEXT("Guard_Greg")))
			{
				if (ACWHUD* HUD = Cast<ACWHUD>(WeakPC->GetHUD()))
				{
					HUD->OpenDialogue(*It);
				}
				break;
			}
		}
	});

	// 3.8s: 抓取过肩特写对话机位截图 (运镜 0.35s 完成稳定入画)
	ScheduleAt(3.8f, [Snapshot]()
	{
		Snapshot(TEXT("Sandbox_03_Dialogue_OverTheShoulder"));
	});

	// 4.6s: 关闭对话机位，传送至东部暗巷，正面聚焦【暗巷宝箱】与黑市掮客弗里茨 (激活宝箱金黄角标)
	ScheduleAt(4.6f, [WeakChar, WeakPC, WeakThis]()
	{
		if (!WeakChar.IsValid() || !WeakPC.IsValid() || !WeakThis.IsValid()) return;
		if (ACWHUD* HUD = Cast<ACWHUD>(WeakPC->GetHUD()))
		{
			HUD->CloseDialogue();
		}
		WeakChar->SetActorLocation(FVector(780.0f, -2560.0f, 98.0f), false, nullptr, ETeleportType::TeleportPhysics);
		WeakPC->SetControlRotation(FRotator(-8.0f, 40.0f, 0.0f));
	});

	// 4.95s: 抓取暗巷宝箱与弗里茨截图 (避开传送瞬态模糊)
	ScheduleAt(4.95f, [Snapshot]()
	{
		Snapshot(TEXT("Sandbox_04_AlleyChest_And_Fritz"));
	});

	// 5.8s: 打开行囊面板 [I] (UCWInventoryWidget 现代 UMG 界面，展示烛台与负重结算)
	ScheduleAt(5.8f, [WeakPC, WeakThis, Snapshot]()
	{
		if (!WeakPC.IsValid() || !WeakThis.IsValid()) return;
		if (ACWHUD* HUD = Cast<ACWHUD>(WeakPC->GetHUD()))
		{
			HUD->OpenInventory();
		}
		Snapshot(TEXT("Sandbox_05_Inventory_Widget"));
	});

	// 6.8s: 关闭行囊，传送至北门通道正前方，派发 Act.Gate.Open 广播，展示大门旋转开启因果响应
	ScheduleAt(6.8f, [WeakChar, WeakPC, WeakThis]()
	{
		if (!WeakChar.IsValid() || !WeakPC.IsValid() || !WeakThis.IsValid()) return;
		if (ACWHUD* HUD = Cast<ACWHUD>(WeakPC->GetHUD()))
		{
			HUD->CloseInventory();
		}
		WeakChar->SetActorLocation(FVector(0.0f, -2050.0f, 98.0f), false, nullptr, ETeleportType::TeleportPhysics);
		WeakPC->SetControlRotation(FRotator(4.0f, 90.0f, 0.0f));

		if (WeakThis->WorldSimulation)
		{
			FWorldEvent GateEvt;
			GateEvt.EventTag = FGameplayTag::RequestGameplayTag(TEXT("Act.Gate.Open"), false);
			GateEvt.InstigatorID = FName(TEXT("Guard_Greg"));
			WeakThis->WorldSimulation->OnWorldEventEmitted.Broadcast(GateEvt);
		}

		for (TActorIterator<ACWInteractableActor> It(WeakThis->GetWorld()); It; ++It)
		{
			if (It->InteractableType == ECWInteractableType::Gate)
			{
				It->TriggerOpenGate();
				break;
			}
		}
	});

	// 8.2s: 抓取大门开启状态截图 (双扇铁皮大门向外旋转展开)
	ScheduleAt(8.2f, [Snapshot]()
	{
		Snapshot(TEXT("Sandbox_06_Gate_Opened"));
	});

	// 8.7s: 传送至开阔主干道，机位侧后方聚焦玩家，触发进入潜行半蹲模式
	ScheduleAt(8.7f, [WeakChar, WeakPC, WeakThis]()
	{
		if (!WeakChar.IsValid() || !WeakPC.IsValid() || !WeakThis.IsValid()) return;
		FVector TargetLoc = FVector(0.0f, -1450.0f, 98.0f);
		FHitResult GroundHit;
		FCollisionQueryParams GroundParams(SCENE_QUERY_STAT(ProbeCrouchTeleport), true);
		if (WeakThis->GetWorld()->LineTraceSingleByChannel(GroundHit, TargetLoc + FVector(0.f, 0.f, 300.f), TargetLoc - FVector(0.f, 0.f, 800.f), ECC_WorldStatic, GroundParams))
		{
			TargetLoc.Z = GroundHit.ImpactPoint.Z + 96.0f;
		}
		WeakChar->SetActorLocation(TargetLoc, false, nullptr, ETeleportType::TeleportPhysics);
		WeakPC->SetControlRotation(FRotator(-8.0f, 70.0f, 0.0f));
		WeakChar->SetStealthMode(true);
	});

	// 9.4s: 抓取玩家半蹲静止待机截图 (MM_Standing_To_Crouch 播毕，进入 MM_Crouch_Idle)
	ScheduleAt(9.4f, [WeakChar, Snapshot]()
	{
		if (WeakChar.IsValid())
		{
			USkeletalMeshComponent* Mesh = WeakChar->GetMesh();
			FVector FootL = Mesh ? Mesh->GetSocketLocation(FName(TEXT("foot_l"))) : FVector::ZeroVector;
			FVector FootR = Mesh ? Mesh->GetSocketLocation(FName(TEXT("foot_r"))) : FVector::ZeroVector;
			FVector BallL = Mesh ? Mesh->GetSocketLocation(FName(TEXT("ball_l"))) : FVector::ZeroVector;
			FVector BallR = Mesh ? Mesh->GetSocketLocation(FName(TEXT("ball_r"))) : FVector::ZeroVector;
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(ProbeFootCheck), true);
			Params.AddIgnoredActor(WeakChar.Get());
			float FloorZ = 0.f;
			if (WeakChar->GetWorld()->LineTraceSingleByChannel(Hit, WeakChar->GetActorLocation() + FVector(0,0,50), WeakChar->GetActorLocation() - FVector(0,0,200), ECC_WorldStatic, Params))
			{
				FloorZ = Hit.ImpactPoint.Z;
			}
			UE_LOG(LogCW, Warning, TEXT("[FootProbe][CrouchIdle] ActorZ=%.2f | MeshRelZ=%.2f, MeshWorldZ=%.2f | BallL=%.2f BallR=%.2f (DeltaL=%.2f DeltaR=%.2f) | FootL=%.2f FootR=%.2f | FloorZ=%.2f"),
				WeakChar->GetActorLocation().Z, Mesh ? Mesh->GetRelativeLocation().Z : 0.f, Mesh ? Mesh->GetComponentLocation().Z : 0.f,
				BallL.Z, BallR.Z, BallL.Z - FloorZ, BallR.Z - FloorZ, FootL.Z, FootR.Z, FloorZ);
		}
		Snapshot(TEXT("Sandbox_07_Player_Crouch_Idle"));
	});

	// 9.7s: 模拟按住 W 键潜行前进 (触发真实的 CWCharacter::Tick W 键每帧输入与 CharacterMovement 加速，驱动 BS_Crouch_Locomotion)
	ScheduleAt(9.7f, [WeakPC]()
	{
		if (WeakPC.IsValid())
		{
			WeakPC->InputKey(FInputKeyParams(EKeys::W, IE_Pressed, 1.0, false));
		}
	});

	// 10.35s: 抓取玩家潜行移动行走截图 + 记录骨盆相对胶囊体水平偏移、实时速度与加速度
	ScheduleAt(10.35f, [WeakChar, Snapshot]()
	{
		if (WeakChar.IsValid() && WeakChar->GetMesh())
		{
			USkeletalMeshComponent* Mesh = WeakChar->GetMesh();
			FVector Pelvis = Mesh->GetSocketLocation(FName(TEXT("pelvis")));
			FVector ActorLoc = WeakChar->GetActorLocation();
			FVector BallL = Mesh->GetSocketLocation(FName(TEXT("ball_l")));
			FVector BallR = Mesh->GetSocketLocation(FName(TEXT("ball_r")));
			float PelvisHorizDist = FVector::Dist2D(Pelvis, ActorLoc);
			float Vel2D = WeakChar->GetVelocity().Size2D();
			float Accel2D = WeakChar->GetCharacterMovement() ? WeakChar->GetCharacterMovement()->GetCurrentAcceleration().Size2D() : 0.0f;
			UE_LOG(LogCW, Warning, TEXT("[FootProbe][CrouchWalk] Vel2D=%.1f Accel2D=%.1f | PelvisHorizOffset=%.2fcm | BallLZ=%.2f BallRZ=%.2f"),
				Vel2D, Accel2D, PelvisHorizDist, BallL.Z, BallR.Z);
		}
		Snapshot(TEXT("Sandbox_08_Player_Crouch_Walking"));
	});

	// 10.6s: 松开 W 键并停止潜行推移
	ScheduleAt(10.6f, [WeakChar, WeakPC]()
	{
		if (WeakPC.IsValid())
		{
			WeakPC->InputKey(FInputKeyParams(EKeys::W, IE_Released, 0.0, false));
		}
		if (WeakChar.IsValid() && WeakChar->GetCharacterMovement())
		{
			WeakChar->GetCharacterMovement()->StopMovementImmediately();
		}
	});

	// 10.8s: 恢复站立行走模式 (触发 MM_Crouch_To_Stand 起立过渡，锁定 WASD 0.52s)
	ScheduleAt(10.8f, [WeakChar]()
	{
		if (WeakChar.IsValid())
		{
			WeakChar->SetStealthMode(false);
		}
	});

	// 11.55s: 抓取玩家起立完成站立待机截图 (起立过渡已于 ~11.32s 完全播毕，回归自然呼吸 MM_Idle)
	ScheduleAt(11.55f, [WeakChar, Snapshot]()
	{
		if (WeakChar.IsValid())
		{
			USkeletalMeshComponent* Mesh = WeakChar->GetMesh();
			FVector FootL = Mesh ? Mesh->GetSocketLocation(FName(TEXT("foot_l"))) : FVector::ZeroVector;
			FVector FootR = Mesh ? Mesh->GetSocketLocation(FName(TEXT("foot_r"))) : FVector::ZeroVector;
			FVector BallL = Mesh ? Mesh->GetSocketLocation(FName(TEXT("ball_l"))) : FVector::ZeroVector;
			FVector BallR = Mesh ? Mesh->GetSocketLocation(FName(TEXT("ball_r"))) : FVector::ZeroVector;
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(ProbeFootCheckStand), true);
			Params.AddIgnoredActor(WeakChar.Get());
			float FloorZ = 0.f;
			if (WeakChar->GetWorld()->LineTraceSingleByChannel(Hit, WeakChar->GetActorLocation() + FVector(0,0,50), WeakChar->GetActorLocation() - FVector(0,0,200), ECC_WorldStatic, Params))
			{
				FloorZ = Hit.ImpactPoint.Z;
			}
			UE_LOG(LogCW, Warning, TEXT("[FootProbe][Stand] ActorZ=%.2f | MeshRelZ=%.2f, MeshWorldZ=%.2f | BallL=%.2f BallR=%.2f (DeltaL=%.2f DeltaR=%.2f) | FootL=%.2f FootR=%.2f | FloorZ=%.2f"),
				WeakChar->GetActorLocation().Z, Mesh ? Mesh->GetRelativeLocation().Z : 0.f, Mesh ? Mesh->GetComponentLocation().Z : 0.f,
				BallL.Z, BallR.Z, BallL.Z - FloorZ, BallR.Z - FloorZ, FootL.Z, FootR.Z, FloorZ);
		}
		Snapshot(TEXT("Sandbox_09_Player_Stand_Up"));
	});

	// 12.0s: 结束探针
	ScheduleAt(12.0f, []()
	{
		UE_LOG(LogCW, Warning, TEXT("[SandboxProbe] === 探针流程全部完成，全量 9 张关键机位截图已生成于 Saved/Screenshots/ ==="));
		if (FParse::Param(FCommandLine::Get(), TEXT("cwsandboxprobeexit")))
		{
			FGenericPlatformMisc::RequestExit(false);
		}
	});
}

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

void ACWGameModeBase::SetupPlayableDemoScene()
{
	UWorld* World = GetWorld();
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

	if (WorldState)
	{
		WorldState->Containers.FindOrAdd(FName(TEXT("Player_Inventory")));
	}

	// 向单写者世界模拟器注册测试场景核心因果事实底账 (5D Semantic Fact Table)
	if (WorldSimulation)
	{
		WorldSimulation->AddGlobalFact(FSemanticEntry::MakeItem(
			FName(TEXT("Item_Bronze_Dagger")), FText::FromString(TEXT("古铜短剑")),
			FGameplayTag::RequestGameplayTag(TEXT("Item.Weapon"), false),
			FName(TEXT("Player")), FGameplayTag::RequestGameplayTag(TEXT("Act.Item.Possess"), false),
			FName(TEXT("Item_Bronze_Dagger")), FGameplayTag::RequestGameplayTag(TEXT("Mod.Weapon"), false), 10));

		WorldSimulation->AddGlobalFact(FSemanticEntry::MakeItem(
			FName(TEXT("Item_Silver_Candlestick")), FText::FromString(TEXT("领主银质烛台")),
			FGameplayTag::RequestGameplayTag(TEXT("Item.Valuable"), false),
			FName(TEXT("Lord_Manor")), FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Theft"), false),
			FName(TEXT("Item_Silver_Candlestick")), FGameplayTag::RequestGameplayTag(TEXT("Mod.Stolen"), false), 35));

		WorldSimulation->AddGlobalFact(FSemanticEntry::MakeClue(
			FName(TEXT("Clue_Secret_Ledger")), FText::FromString(TEXT("库尼什的隐秘欠据账本")),
			FGameplayTag::RequestGameplayTag(TEXT("Clue.Theft"), false),
			FName(TEXT("NPC_Kunesh")), FGameplayTag::RequestGameplayTag(TEXT("Act.Debt.Overdue"), false),
			FName(TEXT("Item_DebtContract")), FGameplayTag::RequestGameplayTag(TEXT("Mod.Confidential"), false), 25));

		WorldSimulation->AddGlobalFact(FSemanticEntry::MakeItem(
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

	// Register all pre-existing + fallback map items into WorldState Ground container
	if (WorldState)
	{
		int32 MapItemCount = 0;
		for (TActorIterator<ACWItemActor> It(World); It; ++It)
		{
			if (ACWItemActor* Item = *It)
			{
				WorldState->Containers.FindOrAdd(FName(TEXT("Ground"))).Stacks.AddUnique(
					FItemStack(Item->ItemUniqueId, Item->Count, Item->bIsStolen, Item->OriginalOwnerID));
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
	if (QuestSubsystem)
	{
		QuestSubsystem->RegisteredNodes.Empty();
		QuestSubsystem->LinearNodeOrder.Empty();
		QuestSubsystem->NodeStates.Empty();

		// 阶段 0: 调查起点 - 城镇漫游与哨卡戒严现状
		FQuestCandidateNode NodeStart;
		NodeStart.NodeID = FName(TEXT("Node_NorthGate_Start"));
		NodeStart.TargetNPCID = NAME_None;
		NodeStart.NodeHintText = FText::FromString(TEXT("城镇哨卡戒严，探寻通关出城的途径。"));
		QuestSubsystem->RegisterNode(NodeStart);

		// 阶段 1: 线索支线 - 西街木工坊查访 (库尼什)
		FQuestCandidateNode NodeKunesh;
		NodeKunesh.NodeID = FName(TEXT("Node_Investigate_Kunesh"));
		NodeKunesh.TargetNPCID = FName(TEXT("NPC_Kunesh"));
		NodeKunesh.JumpablePolicy = EJumpablePolicy::Full;
		NodeKunesh.NodeHintText = FText::FromString(TEXT("西街木工坊的库尼什神色慌张，可搜查工作台欠据或当面对质。"));
		NodeKunesh.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Inquire"), false));
		NodeKunesh.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Accuse"), false));
		QuestSubsystem->RegisterNode(NodeKunesh);

		// 阶段 2: 官方途径 - 执政司审讯与领主悬赏 (拉迪姆)
		FQuestCandidateNode NodeRadim;
		NodeRadim.NodeID = FName(TEXT("Node_Approach_Bailiff"));
		NodeRadim.TargetNPCID = FName(TEXT("NPC_Radim"));
		NodeRadim.JumpablePolicy = EJumpablePolicy::Full;
		NodeRadim.NodeHintText = FText::FromString(TEXT("治安官拉迪姆正在悬赏失窃银烛台，可呈递赃物换取合规通行手谕。"));
		NodeRadim.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Negotiate"), false));
		NodeRadim.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Inquire"), false));
		QuestSubsystem->RegisterNode(NodeRadim);

		// 阶段 3: 黑市走私 - 暗巷掮客弗里茨 (弗里茨)
		FQuestCandidateNode NodeFritz;
		NodeFritz.NodeID = FName(TEXT("Node_Fence_Blackmarket"));
		NodeFritz.TargetNPCID = FName(TEXT("NPC_Fritz"));
		NodeFritz.JumpablePolicy = EJumpablePolicy::Full;
		NodeFritz.NodeHintText = FText::FromString(TEXT("东巷黑市掮客弗里茨愿意接盘银烛台，换取大额金币与脱逃路线。"));
		NodeFritz.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Bribe"), false));
		NodeFritz.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Negotiate"), false));
		QuestSubsystem->RegisterNode(NodeFritz);

		// 阶段 4: 终局收束 - 北门哨卡放行检定 (Forbidden 叙事危机关键节点)
		FQuestCandidateNode NodeGate;
		NodeGate.NodeID = FName(TEXT("Node_Confront_NorthGate"));
		NodeGate.TargetNPCID = FName(TEXT("Guard_Greg"));
		NodeGate.JumpablePolicy = EJumpablePolicy::Forbidden;
		NodeGate.NodeHintText = FText::FromString(TEXT("北门哨卡：出示公堂手谕、双重证据闭环、金钱买通或徒手武力迫使其放行。"));
		NodeGate.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Persuade"), false));
		NodeGate.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Intimidate"), false));
		NodeGate.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Bribe"), false));
		QuestSubsystem->RegisterNode(NodeGate);

		// 阶段 5: 最终通关 - 城门大开
		FQuestCandidateNode NodeSuccess;
		NodeSuccess.NodeID = FName(TEXT("Node_Gate_Passed"));
		NodeSuccess.TargetNPCID = NAME_None;
		NodeSuccess.JumpablePolicy = EJumpablePolicy::Full;
		NodeSuccess.NodeHintText = FText::FromString(TEXT("北门哨卡路障已撤除，顺利通关出城！"));
		QuestSubsystem->RegisterNode(NodeSuccess);

		QuestSubsystem->CurrentActiveNodeID = FName(TEXT("Node_NorthGate_Start"));
		QuestSubsystem->CurrentStage = 1;
		UE_LOG(LogCW, Display, TEXT("   Pre-registered 5 Parallel Solution Nodes into DeclarativeQuestSubsystem for NorthGatePass."));
	}

	// Trigger initial AutoSave (Skyrim-style: milestone save upon starting/entering world)
	if (SaveManager)
	{
		SaveManager->TriggerAutoSave(TEXT("初抵城镇"));
	}
}

void ACWGameModeBase::RunHeadlessBenchmark(const FString& Scenario)
{
	if (!BenchmarkRunner)
	{
		BenchmarkRunner = NewObject<UCWBenchmarkRunner>(this, TEXT("CWBenchmarkRunner"));
		BenchmarkRunner->Initialize(this);
	}
	BenchmarkRunner->RunHeadlessBenchmark(Scenario);
}

void ACWGameModeBase::SetupCombatArenaScene()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	UE_LOG(LogCW, Log, TEXT("[CombatArena] 初始化纯净独立战斗角斗场场景..."));

	// 1. 获取玩家角色
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);

	// 2. 寻找或动态初始化唯一的角斗场敌人
	ACWNPCCharacter* ArenaEnemy = nullptr;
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
		UClass* BPEnemyClass = StaticLoadClass(ACWNPCCharacter::StaticClass(), nullptr, TEXT("/Game/Core/Blueprints/BP_CWNPCCharacter.BP_CWNPCCharacter_C"));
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
				UCWWeaponDataAsset* DefaultWeaponDA = Cast<UCWWeaponDataAsset>(
					StaticLoadObject(UCWWeaponDataAsset::StaticClass(), nullptr, TEXT("/Game/Combat/Data/DA_MannyCombat.DA_MannyCombat")));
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
		if (UCWWeaponDataAsset* SwordWeapon = LoadObject<UCWWeaponDataAsset>(nullptr, TEXT("/Game/Combat/Data/DA_SwordCombat.DA_SwordCombat")))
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
		if (WorldState)
		{
			WorldState->SetEntityHealth(ArenaEnemy->NPCID, ArenaEnemy->SpecialStats ? ArenaEnemy->SpecialStats->GetMaxHealth() : 1000.0f);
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

void ACWGameModeBase::HandleLiveWorldEvent(const FWorldEvent& EmittedEvent)
{
	if (!QuestSubsystem || QuestSubsystem->RegisteredNodes.Num() == 0 || !EmittedEvent.EventTag.IsValid())
	{
		return;
	}

	if (QuestSubsystem->CurrentActiveNodeID == FName(TEXT("Node_Gate_Passed")))
	{
		return;
	}

	FRouterOutput LiveRouter;
	LiveRouter.Tier = ETier::Decisive;
	LiveRouter.Emotion = EEmotion::Calm;
	LiveRouter.Feedback = EFeedback::FB_01;
	LiveRouter.GapReason = EGapReason::None;

	static const FGameplayTag GateOpenTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Gate.Open")), false);
	static const FGameplayTag DoorUnlockTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Door.Unlock")), false);
	static const FGameplayTag StealthUnlockTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Stealth.Unlocked")), false);
	static const FGameplayTag PermitIssuedTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Permit.Issued")), false);
	static const FGameplayTag FencedTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Item.Fenced")), false);
	static const FGameplayTag InspectedTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Item.Inspected")), false);
	static const FGameplayTag TheftTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Crime.Theft")), false);
	static const FGameplayTag PickpocketTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Crime.Pickpocket")), false);
	static const FGameplayTag DeathTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Combat.Death")), false);
	static const FGameplayTag FactActionTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Cat.Fact.WorldAction")), false);

	const FGameplayTag& Tag = EmittedEvent.EventTag;
	if (Tag == FactActionTag && EmittedEvent.TargetID == FName(TEXT("Fact.Milestone.NorthGatePassed")))
	{
		if (QuestSubsystem->CurrentActiveNodeID != FName(TEXT("Node_Confront_NorthGate")) &&
			QuestSubsystem->CurrentActiveNodeID != FName(TEXT("Node_Gate_Passed")))
		{
			QuestSubsystem->ExecutePreemptiveJump(FName(TEXT("Node_Confront_NorthGate")), LiveRouter);
		}
		QuestSubsystem->ExecutePreemptiveJump(FName(TEXT("Node_Gate_Passed")), LiveRouter);
	}
	else if (Tag == GateOpenTag || Tag == DoorUnlockTag || Tag == StealthUnlockTag ||
		(Tag == FactActionTag && EmittedEvent.TargetID == FName(TEXT("Fact.Guard.Yielded"))))
	{
		if (QuestSubsystem->CurrentActiveNodeID != FName(TEXT("Node_Confront_NorthGate")) &&
			QuestSubsystem->CurrentActiveNodeID != FName(TEXT("Node_Gate_Passed")))
		{
			QuestSubsystem->ExecutePreemptiveJump(FName(TEXT("Node_Confront_NorthGate")), LiveRouter);
		}
		QuestSubsystem->ExecutePreemptiveJump(FName(TEXT("Node_Gate_Passed")), LiveRouter);
	}
	else if (Tag == PermitIssuedTag)
	{
		QuestSubsystem->ExecutePreemptiveJump(FName(TEXT("Node_Approach_Bailiff")), LiveRouter);
	}
	else if (Tag == FencedTag)
	{
		QuestSubsystem->ExecutePreemptiveJump(FName(TEXT("Node_Fence_Blackmarket")), LiveRouter);
	}
	else if (Tag == InspectedTag || Tag == TheftTag || Tag == PickpocketTag ||
		(Tag == FactActionTag && EmittedEvent.TargetID == FName(TEXT("Clue_Secret_Ledger"))))
	{
		if (QuestSubsystem->CurrentActiveNodeID == FName(TEXT("Node_NorthGate_Start")))
		{
			QuestSubsystem->ExecutePreemptiveJump(FName(TEXT("Node_Investigate_Kunesh")), LiveRouter);
		}
	}
	else if (Tag == DeathTag && (EmittedEvent.TargetID == FName(TEXT("Guard_Greg")) || EmittedEvent.TargetID == FName(TEXT("Guard_Hans"))))
	{
		QuestSubsystem->ExecutePreemptiveJump(FName(TEXT("Node_Confront_NorthGate")), LiveRouter);
	}
	else if (QuestSubsystem->RegisteredNodes.Contains(FName(TEXT("Q3_EscapeAbbey"))))
	{
		// Step 2 黑盐修道院声明式任务图谱实时抢占自愈
		if (WorldState && WorldState->HasItem(FName(TEXT("Player_Inventory")), FName(TEXT("Item_CipherBox")), 1))
		{
			QuestSubsystem->NodeStates.Add(FName(TEXT("Q2_LocateBox")), EQuestNodeState::Completed);
		}
		if (Tag == GateOpenTag && (EmittedEvent.TargetID == FName(TEXT("Gate_BellTowerSecret")) ||
			EmittedEvent.TargetID == FName(TEXT("Gate_StableExit")) || EmittedEvent.TargetID == FName(TEXT("Gate_CellarVent"))))
		{
			QuestSubsystem->NodeStates.Add(FName(TEXT("Q3_EscapeAbbey")), EQuestNodeState::Completed);
		}
	}
}

void ACWGameModeBase::SetupMirehavenAbbeyScene()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (WorldState)
	{
		WorldState->ResetState();
	}

	// 1. 初始化玩家背包起始资产 (60 枚银币)
	if (WorldSimulation)
	{
		FItemStack StartCoins(FName(TEXT("Item_PlayerCoins")), 60, false, FName(TEXT("Player")), 0.01f, 1);
		WorldSimulation->AddItemStack(FName(TEXT("Player_Inventory")), StartCoins);

		// 双层真相与认知初始化：严密隔离客观 WorldTruth 与 NPC 局部认知
		WorldSimulation->SetWorldTruth(FName(TEXT("Truth.Culprit")), TEXT("NPC_CaravanMasterDorn"));
		WorldSimulation->SetWorldTruth(FName(TEXT("Truth.MessengerCause")), TEXT("AconitePoison"));
		WorldSimulation->SetWorldTruth(FName(TEXT("Truth.CipherBox.Destroyed")), TEXT("false"));
		WorldSimulation->SetWorldTruth(FName(TEXT("Truth.Player.Exonerated")), TEXT("false"));
		WorldSimulation->SetWorldTruth(FName(TEXT("Truth.Vent.Unlocked")), TEXT("false"));

		WorldSimulation->SetNPCBelief(FName(TEXT("Belief.Vael.SuspectsPoison")), TEXT("false"));
		WorldSimulation->SetNPCBelief(FName(TEXT("Belief.Player.PoisonIsAconite")), TEXT("false"));

		// 初始化 4x4 关系矩阵
		if (WorldState)
		{
			WorldState->RelationMatrix.Add(UWorldState::MakeRelationKey(FName(TEXT("NPC_InquisitorVael")), FName(TEXT("NPC_CaravanMasterDorn"))), 0);
			WorldState->RelationMatrix.Add(UWorldState::MakeRelationKey(FName(TEXT("NPC_InquisitorVael")), FName(TEXT("NPC_AbbotCorvus"))), 25);
			WorldState->RelationMatrix.Add(UWorldState::MakeRelationKey(FName(TEXT("NPC_AbbotCorvus")), FName(TEXT("NPC_ApothecaryNera"))), 10);
			WorldState->RelationMatrix.Add(UWorldState::MakeRelationKey(FName(TEXT("NPC_CaravanMasterDorn")), FName(TEXT("NPC_AbbotCorvus"))), -10);
		}
	}

	// 2. 构建地面防坠兜底（若未从 .umap 加载静态地面）
	bool bHasFloor = false;
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		if ((*It)->GetName().Contains(TEXT("Mirehaven_Floor")) || (*It)->GetName().Contains(TEXT("Floor")))
		{
			bHasFloor = true;
			break;
		}
	}
	if (!bHasFloor)
	{
		if (UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
		{
			AStaticMeshActor* FloorActor = World->SpawnActor<AStaticMeshActor>(FVector(560.f, 0.f, -25.f), FRotator::ZeroRotator);
			if (FloorActor && FloorActor->GetStaticMeshComponent())
			{
				FloorActor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				FloorActor->GetStaticMeshComponent()->SetStaticMesh(CubeMesh);
				FloorActor->GetStaticMeshComponent()->SetWorldScale3D(FVector(24.0f, 16.0f, 0.5f));
			}
		}
	}

	// 2.5 重置并注册《黑盐修道院》专属罗盘地标，彻底清除上一关卡城镇 POI 残留
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		if (ACWHUD* AIHUD = Cast<ACWHUD>(PC->GetHUD()))
		{
			AIHUD->ClearPOIs();
			AIHUD->RegisterPOI(FName(TEXT("修道院大堂")), FVector(340.f, 0.f, 50.f), FLinearColor(0.35f, 0.85f, 1.0f));
			AIHUD->RegisterPOI(FName(TEXT("草药地窖")), FVector(880.f, -340.f, 50.f), FLinearColor(0.35f, 0.95f, 0.55f));
			AIHUD->RegisterPOI(FName(TEXT("马厩偏院")), FVector(980.f, 240.f, 50.f), FLinearColor(1.0f, 0.82f, 0.28f));
			AIHUD->RegisterPOI(FName(TEXT("院长书房")), FVector(1220.f, 510.f, 50.f), FLinearColor(0.82f, 0.52f, 1.0f));
			AIHUD->RegisterPOI(FName(TEXT("大堂壁炉")), FVector(460.f, 315.f, 50.f), FLinearColor(1.0f, 0.42f, 0.15f));
			AIHUD->ShowNotification(TEXT("【雾锁修道院】已进入黑盐驿站，[E] 勘验信使遗体或开启通用筹码盘"), FLinearColor(0.35f, 0.90f, 1.0f), 4.0f);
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

	auto FindOrSpawnNPC = [this, World](FName InNPCID, const FString& DispName, FName Faction, const FVector& Loc, const FRotator& Rot) -> ACWNPCCharacter*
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

	// 4. 装配 4 名高反差原型 NPC（与烘焙关卡坐标完全一致）
	FindOrSpawnNPC(FName(TEXT("NPC_InquisitorVael")), TEXT("裁判官·维尔"), FName(TEXT("Faction.Guard")), FVector(340.f, -70.f, 96.f), FRotator(0.f, 175.f, 0.f));
	FindOrSpawnNPC(FName(TEXT("NPC_AbbotCorvus")), TEXT("修道院长·科沃斯"), FName(TEXT("Faction.Official")), FVector(420.f, 165.f, 96.f), FRotator(0.f, -160.f, 0.f));
	FindOrSpawnNPC(FName(TEXT("NPC_ApothecaryNera")), TEXT("草药商·涅拉"), FName(TEXT("Faction.Merchant")), FVector(840.f, -345.f, 96.f), FRotator(0.f, 150.f, 0.f));
	FindOrSpawnNPC(FName(TEXT("NPC_CaravanMasterDorn")), TEXT("商队领队·多恩"), FName(TEXT("Faction.Outlaw")), FVector(960.f, 240.f, 96.f), FRotator(0.f, -145.f, 0.f));

	// 5. 装配三大分区可交互道具、遗体线索、壁炉销毁点与门禁暗道（严格使用专属性别与尺寸）
	if (ACWInteractableActor* Board = FindOrSpawnProp(FName(TEXT("Board_QuarantineDecree")), ECWInteractableType::NoticeBoard, FVector(75.f, -145.f, 0.f), FRotator(0.f, -145.f, 0.f)))
	{
		Board->DisplayName = FText::FromString(TEXT("修道院疫病封锁告示"));
		Board->InteractVerb = FText::FromString(TEXT("阅读"));
		Board->DocumentContent = FText::FromString(TEXT("【圣座封锁令】过境信使暴毙于修道院堂前。裁判官维尔下令全面封锁大门，在查明死因与王室密匣下落前，任何人不得擅离！"));
	}

	if (ACWInteractableActor* Corpse = FindOrSpawnProp(FName(TEXT("Corpse_Messenger")), ECWInteractableType::Corpse, FVector(195.f, 45.f, 0.f), FRotator(0.f, 18.f, 0.f)))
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

	if (ACWInteractableActor* Hearth = FindOrSpawnProp(FName(TEXT("Prop_HearthFireplace")), ECWInteractableType::Fireplace, FVector(460.f, 315.f, 0.f), FRotator(0.f, -90.f, 0.f)))
	{
		Hearth->DisplayName = FText::FromString(TEXT("修道院大堂壁炉"));
		Hearth->InteractVerb = FText::FromString(TEXT("投入销毁"));
	}

	if (ACWInteractableActor* DecoyCrate = FindOrSpawnProp(FName(TEXT("Chest_DecoyCrate")), ECWInteractableType::Chest, FVector(-180.f, 260.f, 0.f), FRotator(0.f, -30.f, 0.f)))
	{
		DecoyCrate->DisplayName = FText::FromString(TEXT("杂物贮藏木箱"));
		DecoyCrate->InteractVerb = FText::FromString(TEXT("搜寻"));
		DecoyCrate->ContainedItemID = FName(TEXT("Item_BlankDecoyBox"));
		DecoyCrate->ContainedItemDisplayName = FText::FromString(TEXT("上锁的空铁匣"));
		DecoyCrate->bContainedItemStolen = false;
		DecoyCrate->ContainedItemOwnerID = FName(TEXT("Player"));
	}

	if (ACWInteractableActor* CellarLedgerChest = FindOrSpawnProp(FName(TEXT("Chest_CellarLedger")), ECWInteractableType::Chest, FVector(1030.f, -490.f, 0.f), FRotator(0.f, 90.f, 0.f)))
	{
		CellarLedgerChest->DisplayName = FText::FromString(TEXT("地窖藏酒暗箱"));
		CellarLedgerChest->ContainedItemID = FName(TEXT("Item_CellarLedger"));
		CellarLedgerChest->ContainedItemDisplayName = FText::FromString(TEXT("修道院地窖私酒账本"));
		CellarLedgerChest->bContainedItemStolen = true;
		CellarLedgerChest->ContainedItemOwnerID = FName(TEXT("NPC_AbbotCorvus"));
	}

	if (ACWInteractableActor* DornCrate = FindOrSpawnProp(FName(TEXT("Chest_DornSupplyCrate")), ECWInteractableType::Chest, FVector(1110.f, 195.f, 0.f), FRotator(0.f, -110.f, 0.f)))
	{
		DornCrate->DisplayName = FText::FromString(TEXT("商队货车药箱"));
		DornCrate->ContainedItemID = FName(TEXT("Item_AconiteResidue"));
		DornCrate->ContainedItemDisplayName = FText::FromString(TEXT("乌头碱毒液残渣"));
		DornCrate->bContainedItemStolen = true;
		DornCrate->ContainedItemOwnerID = FName(TEXT("NPC_CaravanMasterDorn"));
	}

	if (ACWInteractableActor* StudyBox = FindOrSpawnProp(FName(TEXT("Chest_AbbotStudyBox")), ECWInteractableType::Chest, FVector(1265.f, 475.f, 0.f), FRotator(0.f, -90.f, 0.f)))
	{
		StudyBox->DisplayName = FText::FromString(TEXT("院长书房保险铁柜"));
		StudyBox->bIsLocked = true;
		StudyBox->RequiredKeyID = FName(TEXT("Item_StudyKey"));
		StudyBox->ContainedItemID = FName(TEXT("Item_CipherBox"));
		StudyBox->ContainedItemDisplayName = FText::FromString(TEXT("王室加密铁匣"));
		StudyBox->bContainedItemStolen = true;
		StudyBox->ContainedItemOwnerID = FName(TEXT("NPC_AbbotCorvus"));
	}

	if (ACWInteractableActor* BellGate = FindOrSpawnProp(FName(TEXT("Gate_BellTowerSecret")), ECWInteractableType::WoodDoor, FVector(600.f, 160.f, 0.f), FRotator::ZeroRotator))
	{
		BellGate->DisplayName = FText::FromString(TEXT("钟楼暗道木门"));
		BellGate->bIsLocked = true;
		BellGate->RequiredKeyID = FName(TEXT("Item_BellTowerKey"));
	}
	if (ACWInteractableActor* StudyDoor = FindOrSpawnProp(FName(TEXT("Gate_StudyDoor")), ECWInteractableType::WoodDoor, FVector(1040.f, 510.f, 0.f), FRotator::ZeroRotator))
	{
		StudyDoor->DisplayName = FText::FromString(TEXT("院长书房门"));
		StudyDoor->bIsLocked = true;
		StudyDoor->RequiredKeyID = FName(TEXT("Item_StudyKey"));
	}
	if (ACWInteractableActor* VentGate = FindOrSpawnProp(FName(TEXT("Gate_CellarVent")), ECWInteractableType::VentHatch, FVector(1180.f, -440.f, 0.f), FRotator::ZeroRotator))
	{
		VentGate->DisplayName = FText::FromString(TEXT("地窖潜行铁栅"));
		VentGate->bIsLocked = true;
		VentGate->bRequireStealthCrouch = true;
		VentGate->RequiredKeyID = FName(TEXT("Item_LockpickSet"));
	}
	if (ACWInteractableActor* StableGate = FindOrSpawnProp(FName(TEXT("Gate_StableExit")), ECWInteractableType::WoodDoor, FVector(1380.f, 260.f, 0.f), FRotator::ZeroRotator))
	{
		StableGate->DisplayName = FText::FromString(TEXT("马厩后院木门"));
		StableGate->bIsLocked = true;
		StableGate->RequiredKeyID = FName(TEXT("Item_StableKey"));
	}

	// 6. 注册《黑盐修道院》声明式任务图谱 (Q1/Q2/Q3 支持跳步自愈)
	if (QuestSubsystem)
	{
		auto AddNode = [this](FName NodeID, const FString& Desc, EJumpablePolicy Policy)
		{
			FQuestCandidateNode Node;
			Node.NodeID = NodeID;
			Node.NodeHintText = FText::FromString(Desc);
			Node.JumpablePolicy = Policy;
			QuestSubsystem->RegisterNode(Node);
		};
		AddNode(FName(TEXT("Q1_GatherClue")), TEXT("调查信使死因，查清安神药水与乌头碱毒物真相"), EJumpablePolicy::Full);
		AddNode(FName(TEXT("Q1_CaseVerdict")), TEXT("围绕毒杀案或疫病说展开听证与终局裁决"), EJumpablePolicy::Partial);
		AddNode(FName(TEXT("Q2_LocateBox")), TEXT("追踪失踪的王室加密铁匣真实下落"), EJumpablePolicy::Full);
		AddNode(FName(TEXT("Q2_DeliverOrScam")), TEXT("交还、欺诈掉包或销毁王室密匣"), EJumpablePolicy::Partial);
		AddNode(FName(TEXT("Q3_EscapeAbbey")), TEXT("通过正规手谕、暗道或地窖潜出封锁修道院"), EJumpablePolicy::Forbidden);
		QuestSubsystem->LinearNodeOrder = {
			FName(TEXT("Q1_GatherClue")),
			FName(TEXT("Q1_CaseVerdict")),
			FName(TEXT("Q2_LocateBox")),
			FName(TEXT("Q2_DeliverOrScam")),
			FName(TEXT("Q3_EscapeAbbey"))
		};
		QuestSubsystem->CurrentActiveNodeID = FName(TEXT("Q1_GatherClue"));
	}

	UE_LOG(LogCW, Display, TEXT("[MirehavenAbbey] 《黑盐修道院：雾锁驿站》Step 2 高密度交互沙盒装配完毕。"));
}

void ACWGameModeBase::RunMirehavenVisualProbe()
{
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	if (!World || !PC || !PlayerChar)
	{
		return;
	}

	if (GEngine)
	{
		GEngine->Exec(World, TEXT("DisableAllScreenMessages"));
	}

	TWeakObjectPtr<ACWCharacter> WeakChar(PlayerChar);
	TWeakObjectPtr<APlayerController> WeakPC(PC);
	TWeakObjectPtr<ACWGameModeBase> WeakThis(this);

	auto Snapshot = [](const FString& Label)
	{
		UE_LOG(LogCW, Warning, TEXT("[MirehavenProbe] >>> Capture: %s"), *Label);
		FScreenshotRequest::RequestScreenshot(Label, false, false);
	};

	// 先预置演示用的线索/密匣样本于探针快照检查（确保筹码盘与栽赃栏清晰可检）
	auto ScheduleAt = [World](float Delay, TFunction<void()> Fn)
	{
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, MoveTemp(Fn), Delay, false);
	};

	ACameraActor* AerialCam = World->SpawnActor<ACameraActor>(FVector(560.0f, 0.0f, 1650.0f), FRotator(-84.0f, 0.0f, 0.0f));
	TWeakObjectPtr<ACameraActor> WeakCam(AerialCam);

	// 01: 玩家出生默认运行视角（先静置稳定 0.8s 消除动态模糊）
	ScheduleAt(0.8f, [WeakChar, WeakPC, Snapshot]()
	{
		if (!WeakChar.IsValid() || !WeakPC.IsValid()) return;
		WeakPC->SetViewTarget(WeakChar.Get());
		WeakChar->SetActorLocation(FVector(-120.0f, 0.0f, 96.0f), false, nullptr, ETeleportType::TeleportPhysics);
		WeakChar->SetActorRotation(FRotator(0.0f, 0.0f, 0.0f));
		WeakPC->SetControlRotation(FRotator(-6.0f, 0.0f, 0.0f));
	});
	ScheduleAt(1.35f, [Snapshot]() { Snapshot(TEXT("Mirehaven_01_PlayerView")); });

	// 02: 独立航拍相机高空正俯视图（Bird-Eye Top-Down 验证全部墙体/三分区布局）
	ScheduleAt(1.6f, [WeakPC, WeakCam]()
	{
		if (!WeakPC.IsValid() || !WeakCam.IsValid()) return;
		WeakCam->SetActorLocationAndRotation(FVector(560.0f, 0.0f, 1750.0f), FRotator(-86.0f, 0.0f, 0.0f));
		WeakPC->SetViewTarget(WeakCam.Get());
	});
	ScheduleAt(2.15f, [Snapshot]() { Snapshot(TEXT("Mirehaven_02_TopDown_Overview")); });

	// 03: 独立航拍相机侧向全景（Lateral 斜俯视三分区纵深、隔墙与门禁）
	ScheduleAt(2.4f, [WeakPC, WeakCam]()
	{
		if (!WeakPC.IsValid() || !WeakCam.IsValid()) return;
		WeakCam->SetActorLocationAndRotation(FVector(60.0f, -820.0f, 680.0f), FRotator(-28.0f, 44.0f, 0.0f));
		WeakPC->SetViewTarget(WeakCam.Get());
	});
	ScheduleAt(2.95f, [Snapshot]() { Snapshot(TEXT("Mirehaven_03_Lateral_Overview")); });

	// 04: 回到玩家视角：大堂前景近距（信使遗体 Corpse + 告示牌 + 维尔 + 科沃斯 + 钟楼门/壁炉）
	ScheduleAt(3.2f, [WeakChar, WeakPC]()
	{
		if (!WeakChar.IsValid() || !WeakPC.IsValid()) return;
		WeakPC->SetViewTarget(WeakChar.Get());
		WeakChar->SetActorLocation(FVector(35.0f, -20.0f, 96.0f), false, nullptr, ETeleportType::TeleportPhysics);
		WeakPC->SetControlRotation(FRotator(-10.0f, 12.0f, 0.0f));
	});
	ScheduleAt(3.75f, [Snapshot]() { Snapshot(TEXT("Mirehaven_04_Hall_Corpse_Actors")); });

	// 05: 地窖药商与铁栅通风口视角 (NPC_ApothecaryNera + 药桌酒桶 + VentHatch)
	ScheduleAt(4.0f, [WeakChar, WeakPC]()
	{
		if (!WeakChar.IsValid() || !WeakPC.IsValid()) return;
		WeakChar->SetActorLocation(FVector(690.0f, -260.0f, 96.0f), false, nullptr, ETeleportType::TeleportPhysics);
		WeakPC->SetControlRotation(FRotator(-6.0f, -22.0f, 0.0f));
	});
	ScheduleAt(4.55f, [Snapshot]() { Snapshot(TEXT("Mirehaven_05_Cellar_Nera_Vent")); });

	// 06: 马厩偏院与书房门视角 (NPC_CaravanMasterDorn + 干草垛/拴马桩 + WoodDoor)
	ScheduleAt(4.8f, [WeakChar, WeakPC]()
	{
		if (!WeakChar.IsValid() || !WeakPC.IsValid()) return;
		WeakChar->SetActorLocation(FVector(670.0f, 195.0f, 96.0f), false, nullptr, ETeleportType::TeleportPhysics);
		WeakPC->SetControlRotation(FRotator(-6.0f, 16.0f, 0.0f));
	});
	ScheduleAt(5.35f, [Snapshot]() { Snapshot(TEXT("Mirehaven_06_Stable_Dorn_StudyDoor")); });

	// 07: 裁判官维尔通用筹码组合盘 UI 特写（注入 2 件示例线索以展示完整筹码网格）
	ScheduleAt(5.6f, [WeakChar, WeakPC, WeakThis]()
	{
		if (!WeakChar.IsValid() || !WeakPC.IsValid() || !WeakThis.IsValid()) return;
		if (WeakThis->WorldSimulation)
		{
			FItemStack Vial(FName(TEXT("Item_SedativeVial")), 1, false, FName(TEXT("Player")), 0.3f, 10, false, true);
			FItemStack Cipher(FName(TEXT("Item_CipherBox")), 1, false, FName(TEXT("Player")), 0.5f, 100, false, true);
			WeakThis->WorldSimulation->AddItemStack(FName(TEXT("Player_Inventory")), Vial);
			WeakThis->WorldSimulation->AddItemStack(FName(TEXT("Player_Inventory")), Cipher);
		}
		WeakChar->SetActorLocation(FVector(150.0f, -110.0f, 96.0f), false, nullptr, ETeleportType::TeleportPhysics);
		for (TActorIterator<ACWNPCCharacter> It(WeakThis->GetWorld()); It; ++It)
		{
			if (It->NPCID == FName(TEXT("NPC_InquisitorVael")))
			{
				if (ACWHUD* HUD = Cast<ACWHUD>(WeakPC->GetHUD()))
				{
					HUD->OpenDialogue(*It);
				}
				break;
			}
		}
	});
	ScheduleAt(6.25f, [Snapshot]() { Snapshot(TEXT("Mirehaven_07_OfferTray_UI")); });

	// 08: 反向栽赃 (Plant) 双向扒窃面板展示 + 安全退出
	ScheduleAt(6.5f, [WeakChar, WeakPC, WeakThis]()
	{
		if (!WeakChar.IsValid() || !WeakPC.IsValid() || !WeakThis.IsValid()) return;
		if (ACWHUD* HUD = Cast<ACWHUD>(WeakPC->GetHUD()))
		{
			HUD->CloseDialogue();
			for (TActorIterator<ACWNPCCharacter> It(WeakThis->GetWorld()); It; ++It)
			{
				if (It->NPCID == FName(TEXT("NPC_AbbotCorvus")))
				{
					HUD->OpenPickpocketing(*It);
					HUD->SetPickpocketPlantMode(true);
					break;
				}
			}
		}
	});
	ScheduleAt(7.05f, [Snapshot]() { Snapshot(TEXT("Mirehaven_08_PlantPickpocket_UI")); });

	ScheduleAt(7.6f, [WeakCam]()
	{
		if (WeakCam.IsValid()) WeakCam->Destroy();
		UE_LOG(LogCW, Warning, TEXT("[MirehavenProbe] 所有多机位校准截图抓取完毕，安全退出。"));
		if (FParse::Param(FCommandLine::Get(), TEXT("cwmirehavenprobeexit")))
		{
			FPlatformMisc::RequestExit(false);
		}
	});
}
