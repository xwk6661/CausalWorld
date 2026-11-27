// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/Benchmark/CWBenchmarkSimulationSuite.h"
// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/CWBenchmarkRunner.h"
#include "Core/CWGameModeBase.h"
#include "UI/CWInventoryWidget.h"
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
#include "Interaction/CWActionValidator.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "UI/CWOfferTrayWidget.h"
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
#include "Interaction/CWInteractionComponent.h"
#include "Interaction/CWInteractableActor.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerStart.h"
#include "EngineUtils.h"
#include "Core/CWLog.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/App.h"


bool UCWBenchmarkSimulationSuite::RunSimulationAuthority(UCWBenchmarkRunner* Runner)
{
	if (!Runner) { return false; }
	ACWGameModeBase* Owner = Runner->GetOwnerGameMode();
	UCWWorldState* WorldState = Runner->GetWorldState();
	UCWWorldSimulation* WorldSimulation = Runner->GetWorldSimulation();
	UCWTagMatcher* TagMatcher = Runner->GetTagMatcher();
	UCWDeclarativeQuestSubsystem* QuestSubsystem = Runner->GetQuestSubsystem();
	UCWAgentMind* AgentMind = Runner->GetAgentMind();
	UCWSaveManager* SaveManager = Runner->GetSaveManager();
	(void)Owner; (void)WorldState; (void)WorldSimulation; (void)TagMatcher;
	(void)QuestSubsystem; (void)AgentMind; (void)SaveManager;

	UE_LOG(LogCW, Display, TEXT(">>> [Suite 1] Simulation Authority & ActionValidator"));

	WorldState->ResetState();

	FName ContainerA(TEXT("Chest_A"));
	FName ContainerB(TEXT("Chest_B"));
	FName GoldItem(TEXT("Item_Gold_Coin"));

	FCWItemStack InitialStack;
	InitialStack.ItemID = GoldItem;
	InitialStack.Count = 10;
	InitialStack.bIsStolen = false;
	InitialStack.OriginalOwnerID = ContainerA;
	WorldSimulation->AddItemStack(ContainerA, InitialStack);

	// Test 1.1: Legitimate Move
	bool bMoveSuccess = WorldSimulation->MoveItem(ContainerA, ContainerB, GoldItem, 4);
	if (!bMoveSuccess || WorldState->GetItemCount(ContainerA, GoldItem) != 6 || WorldState->GetItemCount(ContainerB, GoldItem) != 4)
	{
		UE_LOG(LogCW, Error, TEXT("Suite 1 Fail: Legitimate MoveItem failed!"));
		return false;
	}

	// Test 1.2: Insufficient balance rejected
	bool bOverdraw = WorldSimulation->MoveItem(ContainerA, ContainerB, GoldItem, 100);
	if (bOverdraw)
	{
		UE_LOG(LogCW, Error, TEXT("Suite 1 Fail: Overdraw MoveItem succeeded unexpectedly!"));
		return false;
	}

	// Test 1.3: Theft Detection with Witness
	FName Thief(TEXT("PlayerThief"));
	bool bTheftMove = WorldSimulation->MoveItem(ContainerA, Thief, GoldItem, 2, true, Thief);
	if (!bTheftMove || WorldState->BountyLedger.FindRef(Thief) != 50)
	{
		UE_LOG(LogCW, Error, TEXT("Suite 1 Fail: Witnessed theft did not accrue bounty!"));
		return false;
	}

	UE_LOG(LogCW, Display, TEXT("✔ Suite 1 PASSED: Single-Writer authority, theft witness & atomic events consistent."));
	return true;
}



bool UCWBenchmarkSimulationSuite::RunSpecialStatsAndMath(UCWBenchmarkRunner* Runner)
{
	if (!Runner) { return false; }
	ACWGameModeBase* Owner = Runner->GetOwnerGameMode();
	UCWWorldState* WorldState = Runner->GetWorldState();
	UCWWorldSimulation* WorldSimulation = Runner->GetWorldSimulation();
	UCWTagMatcher* TagMatcher = Runner->GetTagMatcher();
	UCWDeclarativeQuestSubsystem* QuestSubsystem = Runner->GetQuestSubsystem();
	UCWAgentMind* AgentMind = Runner->GetAgentMind();
	UCWSaveManager* SaveManager = Runner->GetSaveManager();
	(void)Owner; (void)WorldState; (void)WorldSimulation; (void)TagMatcher;
	(void)QuestSubsystem; (void)AgentMind; (void)SaveManager;

	UE_LOG(LogCW, Display, TEXT(">>> [Suite 2] SPECIAL Stats & Math Model"));

	UCWSpecialStatsComponent* Comp = NewObject<UCWSpecialStatsComponent>(Runner);
	Comp->Charisma = 7;
	Comp->Intelligence = 6;
	Comp->Luck = 5;

	// Speech Base = 10 + (7*3) + (6*1) = 37
	int32 Speech = Comp->GetDerivedSkill(TEXT("Speech"));
	if (Speech != 37)
	{
		UE_LOG(LogCW, Error, TEXT("Suite 2 Fail: Speech expected 37, got %d"), Speech);
		return false;
	}

	// Level up points & modifiers
	Comp->SkillLevelUpPoints.Add(TEXT("Speech"), 10);
	Comp->SkillModifiers.Add(TEXT("Speech"), 5);
	int32 ModSpeech = Comp->GetDerivedSkill(TEXT("Speech"));
	if (ModSpeech != 52)
	{
		UE_LOG(LogCW, Error, TEXT("Suite 2 Fail: Modified Speech expected 52, got %d"), ModSpeech);
		return false;
	}

	// AnchorLedger memory & eviction
	FCWMemoryEntry HighSev1;
	HighSev1.SubjectID = TEXT("TargetA");
	HighSev1.Severity = 80;
	Comp->AddMemory(HighSev1);

	FCWMemoryEntry HighSev2;
	HighSev2.SubjectID = TEXT("TargetB");
	HighSev2.Severity = 90;
	Comp->AddMemory(HighSev2);

	FCWMemoryEntry HighSev3;
	HighSev3.SubjectID = TEXT("TargetC");
	HighSev3.Severity = 95;
	Comp->AddMemory(HighSev3);

	// Max 2 slots, lowest (80) evicted
	if (Comp->AnchorLedger.Num() != 2 || Comp->AnchorLedger[0].Severity < 90 || Comp->AnchorLedger[1].Severity < 90)
	{
		UE_LOG(LogCW, Error, TEXT("Suite 2 Fail: AnchorLedger eviction failed!"));
		return false;
	}

	// Negotiation Check - Leverage Floor Protection Guard
	UCWSpecialStatsComponent* FreshComp = NewObject<UCWSpecialStatsComponent>(Runner);
	float P_Succ = 0.0f;
	int32 DeltaNorm = 0;
	bool bFloorTriggered = false;
	FreshComp->EvaluateNegotiationCheck(100, 0, 25, 0, 12345, TEXT("Node_Test"), P_Succ, DeltaNorm, bFloorTriggered);
	if (!bFloorTriggered)
	{
		UE_LOG(LogCW, Error, TEXT("Suite 2 Fail: Leverage floor protection guard was not triggered on delta < -20!"));
		return false;
	}

	UE_LOG(LogCW, Display, TEXT("✔ Suite 2 PASSED: SPECIAL derivation, AnchorLedger & floor protection verified."));
	return true;
}



bool UCWBenchmarkSimulationSuite::RunTagMatcherAndEquivalence(UCWBenchmarkRunner* Runner)
{
	if (!Runner) { return false; }
	ACWGameModeBase* Owner = Runner->GetOwnerGameMode();
	UCWWorldState* WorldState = Runner->GetWorldState();
	UCWWorldSimulation* WorldSimulation = Runner->GetWorldSimulation();
	UCWTagMatcher* TagMatcher = Runner->GetTagMatcher();
	UCWDeclarativeQuestSubsystem* QuestSubsystem = Runner->GetQuestSubsystem();
	UCWAgentMind* AgentMind = Runner->GetAgentMind();
	UCWSaveManager* SaveManager = Runner->GetSaveManager();
	(void)Owner; (void)WorldState; (void)WorldSimulation; (void)TagMatcher;
	(void)QuestSubsystem; (void)AgentMind; (void)SaveManager;

	UE_LOG(LogCW, Display, TEXT(">>> [Suite 3] TagMatcher & Equivalence Closure"));

	FCWSemanticEntry Eyepatch;
	Eyepatch.EntryID = TEXT("Item_Bloodstained_Eyepatch");
	Eyepatch.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag(TEXT("Cat.Gear.Personal_Unique"));
	Eyepatch.AtomicTuple.StateOrAuthTag = FGameplayTag::RequestGameplayTag(TEXT("Mod.State_Bloodstained"));

	// Equivalence: Personal Gear + Bloodstained == Act.Combat.Eliminated
	bool bMatchesEliminated = TagMatcher->MatchesRequirement(Eyepatch, FGameplayTag::RequestGameplayTag(TEXT("Act.Combat.Eliminated")));
	if (!bMatchesEliminated)
	{
		UE_LOG(LogCW, Error, TEXT("Suite 3 Fail: Bloodstained gear did not match Eliminated requirement via equivalence!"));
		return false;
	}

	// Negative Overlap check
	FCWSemanticEntry Herb;
	Herb.EntryID = TEXT("Item_Healing_Herb");
	Herb.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag(TEXT("Consumable.Alcohol")); // non overlapping with Crime

	FGameplayTagContainer CrimeTags;
	CrimeTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Embezzle")));
	if (TagMatcher->HasOverlap(Herb, CrimeTags))
	{
		UE_LOG(LogCW, Error, TEXT("Suite 3 Fail: Herb falsely overlapped with Embezzle!"));
		return false;
	}

	UE_LOG(LogCW, Display, TEXT("✔ Suite 3 PASSED: Equivalence closure & overlap detection passed."));
	return true;
}



bool UCWBenchmarkSimulationSuite::RunDeclarativeQuestJump(UCWBenchmarkRunner* Runner)
{
	if (!Runner) { return false; }
	ACWGameModeBase* Owner = Runner->GetOwnerGameMode();
	UCWWorldState* WorldState = Runner->GetWorldState();
	UCWWorldSimulation* WorldSimulation = Runner->GetWorldSimulation();
	UCWTagMatcher* TagMatcher = Runner->GetTagMatcher();
	UCWDeclarativeQuestSubsystem* QuestSubsystem = Runner->GetQuestSubsystem();
	UCWAgentMind* AgentMind = Runner->GetAgentMind();
	UCWSaveManager* SaveManager = Runner->GetSaveManager();
	(void)Owner; (void)WorldState; (void)WorldSimulation; (void)TagMatcher;
	(void)QuestSubsystem; (void)AgentMind; (void)SaveManager;

	UE_LOG(LogCW, Display, TEXT(">>> [Suite 4] Declarative Quest Subsystem Preemptive Jump"));

	QuestSubsystem->RegisteredNodes.Empty();
	QuestSubsystem->LinearNodeOrder.Empty();
	QuestSubsystem->NodeStates.Empty();

	FCWQuestCandidateNode N1;
	N1.NodeID = TEXT("Node_Start");
	QuestSubsystem->RegisterNode(N1);

	FCWQuestCandidateNode N2;
	N2.NodeID = TEXT("Node_FetchWood");
	N2.JumpablePolicy = ECWJumpablePolicy::Full;
	QuestSubsystem->RegisterNode(N2);

	FCWQuestCandidateNode N3;
	N3.NodeID = TEXT("Node_AudienceWithJarl");
	N3.JumpablePolicy = ECWJumpablePolicy::Partial;
	N3.AnchorRewriteDialogueID = TEXT("DLG_Jarl_Rewrite");
	QuestSubsystem->RegisterNode(N3);

	FCWQuestCandidateNode N4;
	N4.NodeID = TEXT("Node_DragonAttack");
	N4.JumpablePolicy = ECWJumpablePolicy::Forbidden;
	QuestSubsystem->RegisterNode(N4);

	FCWQuestCandidateNode N5;
	N5.NodeID = TEXT("Node_BountyReward");
	QuestSubsystem->RegisterNode(N5);

	QuestSubsystem->CurrentActiveNodeID = TEXT("Node_Start");

	FCWRouterOutput DummyOutput;
	// Attempt jump to N5: should be blocked by N4 (Forbidden)
	bool bJumpBlocked = QuestSubsystem->ExecutePreemptiveJump(TEXT("Node_BountyReward"), DummyOutput);
	if (bJumpBlocked || QuestSubsystem->CurrentActiveNodeID != TEXT("Node_DragonAttack"))
	{
		UE_LOG(LogCW, Error, TEXT("Suite 4 Fail: Preemptive jump was not blocked by Forbidden node!"));
		return false;
	}

	// Now modify N4 to Full and jump from Node_Start to Node_BountyReward
	QuestSubsystem->RegisteredNodes.Find(TEXT("Node_DragonAttack"))->JumpablePolicy = ECWJumpablePolicy::Full;
	QuestSubsystem->CurrentActiveNodeID = TEXT("Node_Start");

	bool bJumpSuccess = QuestSubsystem->ExecutePreemptiveJump(TEXT("Node_BountyReward"), DummyOutput);
	if (!bJumpSuccess || !QuestSubsystem->IsNodeSkipped(TEXT("Node_FetchWood")) || !QuestSubsystem->IsNodeActive(TEXT("Node_BountyReward")))
	{
		UE_LOG(LogCW, Error, TEXT("Suite 4 Fail: Preemptive jump failed to resolve skipped intermediate nodes!"));
		return false;
	}

	if (QuestSubsystem->OverriddenDialogues.FindRef(TEXT("Node_AudienceWithJarl")) != TEXT("DLG_Jarl_Rewrite"))
	{
		UE_LOG(LogCW, Error, TEXT("Suite 4 Fail: Partial jump narrative anchor dialogue was not rewritten!"));
		return false;
	}

	UE_LOG(LogCW, Display, TEXT("✔ Suite 4 PASSED: Preemptive jump with Forbidden guard & Partial rewrite verified."));
	return true;
}


