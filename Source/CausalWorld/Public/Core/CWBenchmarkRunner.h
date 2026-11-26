// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "CWBenchmarkRunner.generated.h"

class ACWGameModeBase;
class UWorldState;
class UWorldSimulation;
class UTagMatcher;
class UDeclarativeQuestSubsystem;
class UAgentMind;
class UCWSaveManager;

/**
 * @class UCWBenchmarkRunner
 * @brief 无头自动化回归基准执行器（14 套端到端测试套件）
 *
 * 从 ACWGameModeBase 中拆出的独立测试执行器：仅持有只读/权威子系统指针，
 * 不参与运行时玩法逻辑，便于 CI 独立调度与主 GameMode 减重。
 * 覆盖：单写者因果、SPECIAL 数学、标签闭包、任务跳步、正典集成、沉浸机制、
 * 三通道交涉、RPG 背包与存档、SUDS 对白、近战伤害、P1 底座、潜行扒窃、
 * 通用行为树 AI 行为包、类魂战斗与精准扫掠。
 */
UCLASS()
class CAUSALWORLD_API UCWBenchmarkRunner : public UObject
{
	GENERATED_BODY()

public:
	/** @brief 绑定宿主 GameMode 并镜像其子系统指针 */
	void Initialize(ACWGameModeBase* InOwner);

	/** @brief 执行全部 14 套回归并写出 Summary/Cert 产物 */
	void RunHeadlessBenchmark(const FString& Scenario);

	virtual UWorld* GetWorld() const override;

	/** @brief UMG 测试委托回调 */
	UFUNCTION()
	void OnTestStatsChangedCallback() { bBenchStatsDelegateFired = true; }

	/** @brief UMG 负重委托回调 */
	UFUNCTION()
	void OnTestCarryWeightChangedCallback(float NewWeight, float MaxWeight) { bBenchWeightDelegateFired = true; }

private:
	bool bBenchStatsDelegateFired = false;
	bool bBenchWeightDelegateFired = false;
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
	bool RunSuite_Step2_MirehavenAndSevenSlot();

	UPROPERTY(Transient)
	TObjectPtr<ACWGameModeBase> Owner;

	UPROPERTY(Transient)
	TObjectPtr<UWorldState> WorldState;

	UPROPERTY(Transient)
	TObjectPtr<UWorldSimulation> WorldSimulation;

	UPROPERTY(Transient)
	TObjectPtr<UTagMatcher> TagMatcher;

	UPROPERTY(Transient)
	TObjectPtr<UDeclarativeQuestSubsystem> QuestSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UAgentMind> AgentMind;

	UPROPERTY(Transient)
	TObjectPtr<UCWSaveManager> SaveManager;
};
