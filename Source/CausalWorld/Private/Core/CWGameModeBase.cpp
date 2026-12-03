// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/CWGameModeBase.h"
#include "Core/Scene/CWSceneSetupSubsystem.h"
#include "Core/Scene/CWSceneDefinitionDataAsset.h"
#include "Core/Scene/CWVisualProbeSubsystem.h"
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
#include "AI/CWKnowledgePropagationSubsystem.h"
#include "AI/CWCognitiveScheduler.h"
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
	WorldState = NewObject<UCWWorldState>(this, TEXT("WorldState"));

	// 2. 初始化权威单写者世界模拟器 (WorldSimulation)
	WorldSimulation = NewObject<UCWWorldSimulation>(this, TEXT("WorldSimulation"));
	WorldSimulation->Initialize(WorldState);
	WorldSimulation->OnWorldEventEmitted.AddDynamic(this, &ACWGameModeBase::HandleLiveWorldEvent);
	if (UWorld* World = GetWorld())
	{
		if (UCWKnowledgePropagationSubsystem* KnowledgeBus = World->GetSubsystem<UCWKnowledgePropagationSubsystem>())
		{
			KnowledgeBus->BindToWorldSimulation(WorldSimulation);
		}
		if (UCWCognitiveScheduler* CogScheduler = World->GetSubsystem<UCWCognitiveScheduler>())
		{
			CogScheduler->BindToWorldSimulation(WorldSimulation);
		}
	}

	// 3. 初始化语义等价标签匹配器并加载默认同义闭包规则
	TagMatcher = NewObject<UCWTagMatcher>(this, TEXT("TagMatcher"));
	TagMatcher->InitializeDefaultRules();

	// 4. 初始化声明式任务图谱子系统并挂载世界模拟器写出口
	QuestSubsystem = NewObject<UCWDeclarativeQuestSubsystem>(this, TEXT("QuestSubsystem"));
	QuestSubsystem->Initialize(WorldSimulation);

	// 5. 初始化 5-Slot 语义微图推理中枢
	AgentMind = NewObject<UCWAgentMind>(this, TEXT("AgentMind"));
	AgentMind->Initialize(TagMatcher);

	// 5.5 初始化 Step 2 异步语义路由、受控文本组装与通用调度器
	SemanticProvider = NewObject<UCWHttpSemanticProvider>(this, TEXT("SemanticProvider"));
	TextAssembler = NewObject<UCWTextAssembler>(this, TEXT("TextAssembler"));
	InteractionDispatcher = NewObject<UCWInteractionFlowDispatcher>(this, TEXT("InteractionDispatcher"));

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
		else if (MapName.Contains(TEXT("MinimalSandbox")))
		{
			SetupMinimalSandboxScene();
			if (FParse::Param(FCommandLine::Get(), TEXT("cwminimalprobe")))
			{
				RunMinimalVisualProbe();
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



void ACWGameModeBase::RunHeadlessBenchmark(const FString& Scenario)
{
	if (!BenchmarkRunner)
	{
		BenchmarkRunner = NewObject<UCWBenchmarkRunner>(this, TEXT("CWBenchmarkRunner"));
		BenchmarkRunner->Initialize(this);
	}
	BenchmarkRunner->RunHeadlessBenchmark(Scenario);
}


void ACWGameModeBase::HandleLiveWorldEvent(const FCWWorldEvent& EmittedEvent)
{
	if (!QuestSubsystem || QuestSubsystem->RegisteredNodes.Num() == 0 || !EmittedEvent.EventTag.IsValid())
	{
		return;
	}

	if (QuestSubsystem->CurrentActiveNodeID == FName(TEXT("Node_Gate_Passed")))
	{
		return;
	}

	FCWRouterOutput LiveRouter;
	LiveRouter.Tier = ECWTier::Decisive;
	LiveRouter.Emotion = ECWEmotion::Calm;
	LiveRouter.Feedback = ECWFeedback::FB_01;
	LiveRouter.GapReason = ECWGapReason::None;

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
			QuestSubsystem->NodeStates.Add(FName(TEXT("Q2_LocateBox")), ECWQuestNodeState::Completed);
		}
		if (Tag == GateOpenTag && (EmittedEvent.TargetID == FName(TEXT("Gate_BellTowerSecret")) ||
			EmittedEvent.TargetID == FName(TEXT("Gate_StableExit")) || EmittedEvent.TargetID == FName(TEXT("Gate_CellarVent"))))
		{
			QuestSubsystem->NodeStates.Add(FName(TEXT("Q3_EscapeAbbey")), ECWQuestNodeState::Completed);
		}
	}
}


void ACWGameModeBase::SetupPlayableDemoScene()
{
	if (UWorld* W = GetWorld()) { if (auto* Sub = W->GetSubsystem<UCWSceneSetupSubsystem>()) { Sub->SetupTownSandbox(this); } }
}
void ACWGameModeBase::SetupCombatArenaScene()
{
	if (UWorld* W = GetWorld()) { if (auto* Sub = W->GetSubsystem<UCWSceneSetupSubsystem>()) { Sub->SetupCombatArena(this); } }
}
void ACWGameModeBase::SetupMirehavenAbbeyScene()
{
	if (UWorld* W = GetWorld()) { if (auto* Sub = W->GetSubsystem<UCWSceneSetupSubsystem>()) { Sub->SetupMirehavenAbbey(this); } }
}
void ACWGameModeBase::RunCombatVisualProbe()
{
	if (UWorld* W = GetWorld()) { if (auto* Sub = W->GetSubsystem<UCWVisualProbeSubsystem>()) { Sub->RunCombatVisualProbe(this); } }
}
void ACWGameModeBase::RunSandboxVisualProbe()
{
	if (UWorld* W = GetWorld()) { if (auto* Sub = W->GetSubsystem<UCWVisualProbeSubsystem>()) { Sub->RunSandboxVisualProbe(this); } }
}
void ACWGameModeBase::RunMirehavenVisualProbe()
{
	if (UWorld* W = GetWorld()) { if (auto* Sub = W->GetSubsystem<UCWVisualProbeSubsystem>()) { Sub->RunMirehavenVisualProbe(this); } }
}
bool ACWGameModeBase::SetupMinimalSandboxScene()
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return false;
	}

	// 通道一：优先使用编辑器烘焙 / 策划配置的 DataAsset
	UCWSceneDefinitionDataAsset* Definition = LoadObject<UCWSceneDefinitionDataAsset>(
		nullptr, TEXT("/Game/SceneDefs/DA_MinimalSandbox.DA_MinimalSandbox"));

	// 通道二：资产缺失时回退读取 Content/SceneDefs/*.json（纯命令行 / CI 可复现）
	if (!Definition)
	{
		FString LoadError;
		Definition = UCWSceneDefinitionDataAsset::LoadFromJsonFile(this, TEXT("SceneDefs/MinimalSandbox.json"), LoadError);
		if (!Definition)
		{
			UE_LOG(LogCW, Error, TEXT("[MinimalSandbox] 场景定义加载失败: %s"), *LoadError);
			return false;
		}
	}

	if (UCWSceneSetupSubsystem* Sub = W->GetSubsystem<UCWSceneSetupSubsystem>())
	{
		return Sub->SetupFromDefinition(this, Definition);
	}
	return false;
}
void ACWGameModeBase::RunMinimalVisualProbe()
{
	if (UWorld* W = GetWorld()) { if (auto* Sub = W->GetSubsystem<UCWVisualProbeSubsystem>()) { Sub->RunMinimalVisualProbe(this); } }
}
