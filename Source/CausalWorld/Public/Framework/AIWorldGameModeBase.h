// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "AIWorldGameModeBase.generated.h"

class UWorldState;
class UWorldSimulation;
class UTagMatcher;
class UDeclarativeQuestSubsystem;
class UAgentMind;
class UAIWorldSaveManager;

/**
 * AAIWorldGameModeBase
 * Primary GameMode for AIWorld.
 * Supports headless benchmark runner (-aiwbench -aiwscenario=tes_features) and playable slice setup.
 */
UCLASS()
class CAUSALWORLD_API AAIWorldGameModeBase : public AGameModeBase
{
	GENERATED_BODY()

public:
	AAIWorldGameModeBase();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Simulation")
	UWorldState* WorldState;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Simulation")
	UWorldSimulation* WorldSimulation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Simulation")
	UTagMatcher* TagMatcher;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Simulation")
	UDeclarativeQuestSubsystem* QuestSubsystem;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|Simulation")
	UAgentMind* AgentMind;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AIWorld|SaveSystem")
	UAIWorldSaveManager* SaveManager;

	/** Executes automated headless regression suite */
	void RunHeadlessBenchmark(const FString& Scenario);

	/** Sets up playable demo scene with prototype floor, demo items, obstacles and POIs */
	UFUNCTION(BlueprintCallable, Category = "AIWorld|Demo")
	void SetupPlayableDemoScene();

private:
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
};
