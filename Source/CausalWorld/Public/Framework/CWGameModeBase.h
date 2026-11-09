// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CWGameModeBase.generated.h"

class UWorldState;
class UWorldSimulation;
class UTagMatcher;
class UDeclarativeQuestSubsystem;
class UAgentMind;
class UCWSaveManager;

/**
 * @class ACWGameModeBase
 * @brief 因果世界主 GameMode 架构核心
 *
 * 承担因果世界生命周期初始化、单写真理源维护与自动化回归测试调度职责：
 * 1. 真理源与模拟器管理：初始化 UWorldState（SSOT 单一真理源）与 UWorldSimulation（权威单写者）；
 * 2. 子系统装配：实例化 UTagMatcher、UDeclarativeQuestSubsystem、UAgentMind 与 UCWSaveManager；
 * 3. 城镇生态与关卡实体动态生成 (SetupPlayableDemoScene)：生成 60m 领地棋盘、北门哨卡物理路障、守卫/商人/酒保 NPC 与掉落道具；
 * 4. 11 套端到端自动化无头基准测试矩阵 (RunHeadlessBenchmark)：
 *    - Suite 1: Simulation Authority (事务原子性与事件派发)；
 *    - Suite 2: Special Stats & Math (7 维属性与口才派生)；
 *    - Suite 3: TagMatcher & Equivalence (等价闭包展开与快速门控)；
 *    - Suite 4: Declarative Quest Jump (抢占式跳步跃迁与 Forbidden 危机阻截)；
 *    - Suite 5: Canonical Integration Cases (三案典型场景推理)；
 *    - Suite 6: Immersion Mechanics (罗盘、射线磁吸与 0.6s 物理休眠)；
 *    - Suite 7: Three Channel Negotiation (三通道分流与三区段临界判定)；
 *    - Suite 8: RPG Inventory & Delta Save (老滚式背包载重、腐败与差分快照)；
 *    - Suite 9: Declarative Dialogue & Segmented Feedback (DSL 解析与 A+B+C 受控装配)；
 *    - Suite 10: Combat Framework & Damage Authority (近战打击与伤害写出口)；
 *    - Suite 11: P1 Core Framework & Mechanics (135°视锥、守卫联防互保与工业级存档).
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
	UWorldState* WorldState;

	/** @brief 权威单写者因果世界模拟器 (Single-Writer Simulator) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Simulation")
	UWorldSimulation* WorldSimulation;

	/** @brief 语义标签闭包匹配器 (0 AI 成本快速门控) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Simulation")
	UTagMatcher* TagMatcher;

	/** @brief 声明式任务图谱与抢占式跳步子系统 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Simulation")
	UDeclarativeQuestSubsystem* QuestSubsystem;

	/** @brief 5-Slot 语义微图推理中枢 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Simulation")
	UAgentMind* AgentMind;

	/** @brief 工业级存档与读档管理子系统 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|SaveSystem")
	UCWSaveManager* SaveManager;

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

private:
	// 12 套端到端自动化回归基准测试套件
	bool RunSuite_SimulationAuthority();
	bool RunSuite_SpecialStatsAndMath();
	bool RunSuite_TagMatcherAndEquivalence();
	bool RunSuite_DeclarativeQuestJump();
	bool RunSuite_CanonicalIntegrationCases();
	bool RunSuite_ImmersionMechanics();
	bool RunSuite_ThreeChannelNegotiation();
	bool RunSuite_RPGInventoryAndDeltaSave();
	bool RunSuite_DeclarativeDialogueAndSegmentedFeedback();
	bool RunSuite_CombatFrameworkAndDamageAuthority();
	bool RunSuite_P1CoreFrameworkAndMechanics();
	bool RunSuite_StealthAndPickpocketingMechanics();
	bool RunSuite_GenericBehaviorTreeAIFramework();
	bool RunSuite_SoulsCombatAndPrecisionTrace();
};

// ==========================================
// 向后兼容类型别名 (Deprecated Aliases)
// ==========================================
using AAIWorldGameModeBase = ACWGameModeBase;