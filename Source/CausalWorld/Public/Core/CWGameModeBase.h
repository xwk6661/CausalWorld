// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Core/CWTypes.h"
#include "CWGameModeBase.generated.h"

class UCWWorldState;
class UCWWorldSimulation;
class UCWTagMatcher;
class UCWDeclarativeQuestSubsystem;
class UCWAgentMind;
class UCWSaveManager;
class UCWBenchmarkRunner;
class UCWHttpSemanticProvider;
class UCWTextAssembler;
class UCWInteractionFlowDispatcher;

/**
 * @class ACWGameModeBase
 * @brief 因果世界主 GameMode 架构核心
 *
 * 承担因果世界生命周期初始化、单写真理源维护与自动化回归测试调度职责：
 * 1. 真理源与模拟器管理：初始化 UCWWorldState（SSOT 单一真理源）与 UCWWorldSimulation（权威单写者）；
 * 2. 子系统装配：实例化 UCWTagMatcher、UCWDeclarativeQuestSubsystem、UCWAgentMind 与 UCWSaveManager；
 * 3. 城镇生态与关卡实体动态生成 (SetupPlayableDemoScene)：生成 60m 领地棋盘、北门哨卡物理路障、守卫/商人/酒保 NPC 与掉落道具；
 * 4. 14 套端到端自动化无头基准测试调度（实现已拆分至 UCWBenchmarkRunner，GameMode 仅负责装配与转交）。
 */
UCLASS()
class CAUSALWORLD_API ACWGameModeBase : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACWGameModeBase();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;

	/** @brief 单一真理源只读状态仓库 (Single Source of Truth) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Simulation")
	UCWWorldState* WorldState;

	/** @brief 权威单写者因果世界模拟器 (Single-Writer Simulator) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Simulation")
	UCWWorldSimulation* WorldSimulation;

	/** @brief 语义标签闭包匹配器 (0 AI 成本快速门控) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Simulation")
	UCWTagMatcher* TagMatcher;

	/** @brief 声明式任务图谱与抢占式跳步子系统 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Simulation")
	UCWDeclarativeQuestSubsystem* QuestSubsystem;

	/** @brief 5-Slot 语义微图推理中枢 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Simulation")
	UCWAgentMind* AgentMind;

	/** @brief Step 2 异步语义路由供给器 (支持 Mock/HTTP 热切换与 CancelRequest) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Simulation")
	UCWHttpSemanticProvider* SemanticProvider;

	/** @brief Step 2 门禁后置受控台词组装器 (L1/L2/L3 + 4 条反疲劳裁剪) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Simulation")
	UCWTextAssembler* TextAssembler;

	/** @brief Step 2 通用交互与异步两拍仲裁调度器 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Simulation")
	UCWInteractionFlowDispatcher* InteractionDispatcher;

	/** @brief 工业级存档与读档管理子系统 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|SaveSystem")
	UCWSaveManager* SaveManager;

	/** @brief 无头自动化回归基准执行器（按需懒加载） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Testing")
	UCWBenchmarkRunner* BenchmarkRunner;

	/** @brief 动态初始化《黑盐修道院：雾锁驿站》Step 2 高密度沙盒场景 (Find-Or-Spawn) */
	UFUNCTION(BlueprintCallable, Category = "CW|Demo")
	void SetupMirehavenAbbeyScene();

	/**
	 * @brief 执行自动化无头回归基准测试矩阵 (-aiwbench -aiwscenario=...)
	 * @param Scenario 测试场景代号
	 */
	void RunHeadlessBenchmark(const FString& Scenario);

	/**
	 * @brief 动态初始化搭建可试玩演示场景（生成地面网格、地标、障碍物、物理道具与城镇生态 NPC）
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|Demo")
	void SetupPlayableDemoScene();

	/**
	 * @brief 动态初始化搭建独立战斗竞技场（纯净单地面、单敌人、单玩家）
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|Combat")
	void SetupCombatArenaScene();

	/**
	 * @brief 战斗视觉探针（仅 -cwcombatprobe 命令行开关下启用）
	 *
	 * 将玩家传送到假人正前方，自动打出完整三段连招，并在沿途播放引擎截图 + 记录位移/速度，
	 * 用于无人值守核验"连招跟手度 / 滑步漂移 / 第三段飞踢姿态"。
	 */
	void RunCombatVisualProbe();

	/**
	 * @brief 微型系统沙盒视觉与交互多角度校准探针（仅 -cwsandboxprobe 命令行开关下启用）
	 *
	 * 依次遍历出生点全景、北门告示牌聚焦、0.35s 过肩特写运镜、暗巷宝箱聚焦、UMG 背包面板与大门开启，
	 * 抓取视口渲染截图供自动化核验与肉眼精准校准。
	 */
	void RunSandboxVisualProbe();

	/** @brief 《黑盐修道院》多机位视觉与机制校准探针 (-cwmirehavenprobe) */
	void RunMirehavenVisualProbe();

	/**
	 * @brief 通用数据驱动最小接入示例场景装配
	 *
	 * 优先加载 /Game/SceneDefs/DA_MinimalSandbox 资产，缺失时回退读取
	 * Content/SceneDefs/MinimalSandbox.json 构建瞬态定义，全程不依赖每关 C++ SceneBuilder。
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|Demo")
	bool SetupMinimalSandboxScene();

	/** @brief 最小接入示例三机位视觉探针 (-cwminimalprobe) */
	void RunMinimalVisualProbe();

	/**
	 * @brief 监听单写者广播的实时世界事件并自动推进声明式任务图谱（DeclarativeQuestSubsystem）
	 */
	UFUNCTION()
	void HandleLiveWorldEvent(const FCWWorldEvent& EmittedEvent);
};