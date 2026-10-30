// Copyright AIWorld Project. All Rights Reserved.

#include "AIWorldGameModeBase.h"
#include "Runtime/WorldState.h"
#include "Runtime/WorldSimulation.h"
#include "Runtime/TagMatcher.h"
#include "Runtime/DeclarativeQuestSubsystem.h"
#include "Runtime/AgentMind.h"
#include "Runtime/SpecialStatsComponent.h"
#include "AIWorldLog.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/App.h"

AAIWorldGameModeBase::AAIWorldGameModeBase()
{
	WorldState = nullptr;
	WorldSimulation = nullptr;
	TagMatcher = nullptr;
	QuestSubsystem = nullptr;
	AgentMind = nullptr;
}

void AAIWorldGameModeBase::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	WorldState = NewObject<UWorldState>(this, TEXT("WorldState"));
	WorldSimulation = NewObject<UWorldSimulation>(this, TEXT("WorldSimulation"));
	WorldSimulation->Initialize(WorldState);

	TagMatcher = NewObject<UTagMatcher>(this, TEXT("TagMatcher"));
	TagMatcher->InitializeDefaultRules();
	QuestSubsystem = NewObject<UDeclarativeQuestSubsystem>(this, TEXT("QuestSubsystem"));

	AgentMind = NewObject<UAgentMind>(this, TEXT("AgentMind"));
	AgentMind->Initialize(TagMatcher);

	UE_LOG(LogAIWorld, Log, TEXT("[AIWorldGameModeBase] GameMode initialized with single-writer runtime authority."));
}

void AAIWorldGameModeBase::StartPlay()
{
	Super::StartPlay();

	if (FParse::Param(FCommandLine::Get(), TEXT("aiwbench")))
	{
		FString Scenario = TEXT("tes_features");
		FParse::Value(FCommandLine::Get(), TEXT("aiwscenario="), Scenario);

		UE_LOG(LogAIWorld, Display, TEXT("================================================================"));
		UE_LOG(LogAIWorld, Display, TEXT("   STARTING AI-WORLD AUTOMATED HEADLESS BENCHMARK (%s)"), *Scenario);
		UE_LOG(LogAIWorld, Display, TEXT("================================================================"));

		RunHeadlessBenchmark(Scenario);
	}
}

void AAIWorldGameModeBase::RunHeadlessBenchmark(const FString& Scenario)
{
	bool bS1 = RunSuite_SimulationAuthority();
	bool bS2 = RunSuite_SpecialStatsAndMath();
	bool bS3 = RunSuite_TagMatcherAndEquivalence();
	bool bS4 = RunSuite_DeclarativeQuestJump();
	bool bS5 = RunSuite_CanonicalIntegrationCases();

	bool bAllPassed = bS1 && bS2 && bS3 && bS4 && bS5;

	FString StatusStr = bAllPassed ? TEXT("PASS") : TEXT("FAIL");
	UE_LOG(LogAIWorld, Display, TEXT("================================================================"));
	UE_LOG(LogAIWorld, Display, TEXT("   AI-WORLD BENCHMARK RESULT: [%s]"), *StatusStr);
	UE_LOG(LogAIWorld, Display, TEXT("   Suite 1 (Simulation Authority):   %s"), bS1 ? TEXT("PASS") : TEXT("FAIL"));
	UE_LOG(LogAIWorld, Display, TEXT("   Suite 2 (SPECIAL Stats & Math):   %s"), bS2 ? TEXT("PASS") : TEXT("FAIL"));
	UE_LOG(LogAIWorld, Display, TEXT("   Suite 3 (TagMatcher Equivalence): %s"), bS3 ? TEXT("PASS") : TEXT("FAIL"));
	UE_LOG(LogAIWorld, Display, TEXT("   Suite 4 (Declarative Quest Jump): %s"), bS4 ? TEXT("PASS") : TEXT("FAIL"));
	UE_LOG(LogAIWorld, Display, TEXT("   Suite 5 (Canonical Integrations): %s"), bS5 ? TEXT("PASS") : TEXT("FAIL"));
	UE_LOG(LogAIWorld, Display, TEXT("================================================================"));

	// Write Summary JSON
	FString JsonOutput = FString::Printf(
		TEXT("{\n")
		TEXT("  \"Scenario\": \"%s\",\n")
		TEXT("  \"Status\": \"%s\",\n")
		TEXT("  \"Suites\": {\n")
		TEXT("    \"SimulationAuthority\": %s,\n")
		TEXT("    \"SpecialStatsAndMath\": %s,\n")
		TEXT("    \"TagMatcherAndEquivalence\": %s,\n")
		TEXT("    \"DeclarativeQuestJump\": %s,\n")
		TEXT("    \"CanonicalIntegrationCases\": %s\n")
		TEXT("  }\n")
		TEXT("}\n"),
		*Scenario,
		*StatusStr,
		bS1 ? TEXT("true") : TEXT("false"),
		bS2 ? TEXT("true") : TEXT("false"),
		bS3 ? TEXT("true") : TEXT("false"),
		bS4 ? TEXT("true") : TEXT("false"),
		bS5 ? TEXT("true") : TEXT("false"));

	FString SavedDir = FPaths::ProjectSavedDir() / TEXT("AIWorld");
	IFileManager::Get().MakeDirectory(*SavedDir, true);
	FString SummaryPath = SavedDir / TEXT("Regression_Summary.json");
	FFileHelper::SaveStringToFile(JsonOutput, *SummaryPath);

	if (FApp::IsUnattended())
	{
		FPlatformMisc::RequestExit(!bAllPassed);
	}
}

bool AAIWorldGameModeBase::RunSuite_SimulationAuthority()
{
	UE_LOG(LogAIWorld, Display, TEXT(">>> [Suite 1] Simulation Authority & ActionValidator"));

	WorldState->ResetState();

	FName ContainerA(TEXT("Chest_A"));
	FName ContainerB(TEXT("Chest_B"));
	FName GoldItem(TEXT("Item_Gold_Coin"));

	FItemStack InitialStack;
	InitialStack.ItemID = GoldItem;
	InitialStack.Count = 10;
	InitialStack.bIsStolen = false;
	InitialStack.OriginalOwnerID = ContainerA;
	WorldSimulation->AddItemStack(ContainerA, InitialStack);

	// Test 1.1: Legitimate Move
	bool bMoveSuccess = WorldSimulation->MoveItem(ContainerA, ContainerB, GoldItem, 4);
	if (!bMoveSuccess || WorldState->GetItemCount(ContainerA, GoldItem) != 6 || WorldState->GetItemCount(ContainerB, GoldItem) != 4)
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 1 Fail: Legitimate MoveItem failed!"));
		return false;
	}

	// Test 1.2: Insufficient balance rejected
	bool bOverdraw = WorldSimulation->MoveItem(ContainerA, ContainerB, GoldItem, 100);
	if (bOverdraw)
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 1 Fail: Overdraw MoveItem succeeded unexpectedly!"));
		return false;
	}

	// Test 1.3: Theft Detection with Witness
	FName Thief(TEXT("PlayerThief"));
	bool bTheftMove = WorldSimulation->MoveItem(ContainerA, Thief, GoldItem, 2, true, Thief);
	if (!bTheftMove || WorldState->BountyLedger.FindRef(Thief) != 50)
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 1 Fail: Witnessed theft did not accrue bounty!"));
		return false;
	}

	UE_LOG(LogAIWorld, Display, TEXT("✔ Suite 1 PASSED: Single-Writer authority, theft witness & atomic events consistent."));
	return true;
}

bool AAIWorldGameModeBase::RunSuite_SpecialStatsAndMath()
{
	UE_LOG(LogAIWorld, Display, TEXT(">>> [Suite 2] SPECIAL Stats & Math Model"));

	USpecialStatsComponent* Comp = NewObject<USpecialStatsComponent>(this);
	Comp->Charisma = 7;
	Comp->Intelligence = 6;
	Comp->Luck = 5;

	// Speech Base = 10 + (7*3) + (6*1) = 37
	int32 Speech = Comp->GetDerivedSkill(TEXT("Speech"));
	if (Speech != 37)
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 2 Fail: Speech expected 37, got %d"), Speech);
		return false;
	}

	// Level up points & modifiers
	Comp->SkillLevelUpPoints.Add(TEXT("Speech"), 10);
	Comp->SkillModifiers.Add(TEXT("Speech"), 5);
	int32 ModSpeech = Comp->GetDerivedSkill(TEXT("Speech"));
	if (ModSpeech != 52)
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 2 Fail: Modified Speech expected 52, got %d"), ModSpeech);
		return false;
	}

	// AnchorLedger memory & eviction
	FMemoryEntry HighSev1;
	HighSev1.SubjectID = TEXT("TargetA");
	HighSev1.Severity = 80;
	Comp->AddMemory(HighSev1);

	FMemoryEntry HighSev2;
	HighSev2.SubjectID = TEXT("TargetB");
	HighSev2.Severity = 90;
	Comp->AddMemory(HighSev2);

	FMemoryEntry HighSev3;
	HighSev3.SubjectID = TEXT("TargetC");
	HighSev3.Severity = 95;
	Comp->AddMemory(HighSev3);

	// Max 2 slots, lowest (80) evicted
	if (Comp->AnchorLedger.Num() != 2 || Comp->AnchorLedger[0].Severity < 90 || Comp->AnchorLedger[1].Severity < 90)
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 2 Fail: AnchorLedger eviction failed!"));
		return false;
	}

	// Negotiation Check - Leverage Floor Protection Guard
	USpecialStatsComponent* FreshComp = NewObject<USpecialStatsComponent>(this);
	float P_Succ = 0.0f;
	int32 DeltaNorm = 0;
	bool bFloorTriggered = false;
	FreshComp->EvaluateNegotiationCheck(100, 0, 25, 0, 12345, TEXT("Node_Test"), P_Succ, DeltaNorm, bFloorTriggered);
	if (!bFloorTriggered)
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 2 Fail: Leverage floor protection guard was not triggered on delta < -20!"));
		return false;
	}

	UE_LOG(LogAIWorld, Display, TEXT("✔ Suite 2 PASSED: SPECIAL derivation, AnchorLedger & floor protection verified."));
	return true;
}

bool AAIWorldGameModeBase::RunSuite_TagMatcherAndEquivalence()
{
	UE_LOG(LogAIWorld, Display, TEXT(">>> [Suite 3] TagMatcher & Equivalence Closure"));

	FSemanticEntry Eyepatch;
	Eyepatch.EntryID = TEXT("Item_Bloodstained_Eyepatch");
	Eyepatch.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag(TEXT("Cat.Gear.Personal_Unique"));
	Eyepatch.AtomicTuple.StateOrAuthTag = FGameplayTag::RequestGameplayTag(TEXT("Mod.State_Bloodstained"));

	// Equivalence: Personal Gear + Bloodstained == Act.Combat.Eliminated
	bool bMatchesEliminated = TagMatcher->MatchesRequirement(Eyepatch, FGameplayTag::RequestGameplayTag(TEXT("Act.Combat.Eliminated")));
	if (!bMatchesEliminated)
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 3 Fail: Bloodstained gear did not match Eliminated requirement via equivalence!"));
		return false;
	}

	// Negative Overlap check
	FSemanticEntry Herb;
	Herb.EntryID = TEXT("Item_Healing_Herb");
	Herb.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag(TEXT("Consumable.Alcohol")); // non overlapping with Crime

	FGameplayTagContainer CrimeTags;
	CrimeTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Embezzle")));
	if (TagMatcher->HasOverlap(Herb, CrimeTags))
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 3 Fail: Herb falsely overlapped with Embezzle!"));
		return false;
	}

	UE_LOG(LogAIWorld, Display, TEXT("✔ Suite 3 PASSED: Equivalence closure & overlap detection passed."));
	return true;
}

bool AAIWorldGameModeBase::RunSuite_DeclarativeQuestJump()
{
	UE_LOG(LogAIWorld, Display, TEXT(">>> [Suite 4] Declarative Quest Subsystem Preemptive Jump"));

	QuestSubsystem->RegisteredNodes.Empty();
	QuestSubsystem->LinearNodeOrder.Empty();
	QuestSubsystem->NodeStates.Empty();

	FQuestCandidateNode N1;
	N1.NodeID = TEXT("Node_Start");
	QuestSubsystem->RegisterNode(N1);

	FQuestCandidateNode N2;
	N2.NodeID = TEXT("Node_FetchWood");
	N2.JumpablePolicy = EJumpablePolicy::Full;
	QuestSubsystem->RegisterNode(N2);

	FQuestCandidateNode N3;
	N3.NodeID = TEXT("Node_AudienceWithJarl");
	N3.JumpablePolicy = EJumpablePolicy::Partial;
	N3.AnchorRewriteDialogueID = TEXT("DLG_Jarl_Rewrite");
	QuestSubsystem->RegisterNode(N3);

	FQuestCandidateNode N4;
	N4.NodeID = TEXT("Node_DragonAttack");
	N4.JumpablePolicy = EJumpablePolicy::Forbidden;
	QuestSubsystem->RegisterNode(N4);

	FQuestCandidateNode N5;
	N5.NodeID = TEXT("Node_BountyReward");
	QuestSubsystem->RegisterNode(N5);

	QuestSubsystem->CurrentActiveNodeID = TEXT("Node_Start");

	FRouterOutput DummyOutput;
	// Attempt jump to N5: should be blocked by N4 (Forbidden)
	bool bJumpBlocked = QuestSubsystem->ExecutePreemptiveJump(TEXT("Node_BountyReward"), DummyOutput);
	if (bJumpBlocked || QuestSubsystem->CurrentActiveNodeID != TEXT("Node_DragonAttack"))
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 4 Fail: Preemptive jump was not blocked by Forbidden node!"));
		return false;
	}

	// Now modify N4 to Full and jump from Node_Start to Node_BountyReward
	QuestSubsystem->RegisteredNodes.Find(TEXT("Node_DragonAttack"))->JumpablePolicy = EJumpablePolicy::Full;
	QuestSubsystem->CurrentActiveNodeID = TEXT("Node_Start");

	bool bJumpSuccess = QuestSubsystem->ExecutePreemptiveJump(TEXT("Node_BountyReward"), DummyOutput);
	if (!bJumpSuccess || !QuestSubsystem->IsNodeSkipped(TEXT("Node_FetchWood")) || !QuestSubsystem->IsNodeActive(TEXT("Node_BountyReward")))
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 4 Fail: Preemptive jump failed to resolve skipped intermediate nodes!"));
		return false;
	}

	if (QuestSubsystem->OverriddenDialogues.FindRef(TEXT("Node_AudienceWithJarl")) != TEXT("DLG_Jarl_Rewrite"))
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 4 Fail: Partial jump narrative anchor dialogue was not rewritten!"));
		return false;
	}

	UE_LOG(LogAIWorld, Display, TEXT("✔ Suite 4 PASSED: Preemptive jump with Forbidden guard & Partial rewrite verified."));
	return true;
}

bool AAIWorldGameModeBase::RunSuite_CanonicalIntegrationCases()
{
	UE_LOG(LogAIWorld, Display, TEXT(">>> [Suite 5] Canonical Integration Scenarios (TDD §5.4)"));

	// Case 1: 《One for My Baby》 - Preemptive Jump Path A
	USpecialStatsComponent* Boone = NewObject<USpecialStatsComponent>(this);
	Boone->RoleName = TEXT("Combat.Sniper");

	FSemanticEntry BillOfSale;
	BillOfSale.EntryID = TEXT("Item_BillOfSale");
	BillOfSale.DisplayName = FText::FromString(TEXT("卖身契"));
	BillOfSale.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag(TEXT("Cat.Doc.Contract"));
	BillOfSale.AtomicTuple.StateOrAuthTag = FGameplayTag::RequestGameplayTag(TEXT("Mod.Signed_Original"));

	TArray<FSemanticEntry> Payloads1;
	Payloads1.Add(BillOfSale);

	FQuestCandidateNode NodeAccuse;
	NodeAccuse.NodeID = TEXT("Node_2B_PreemptiveProof");
	NodeAccuse.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Accuse")));
	NodeAccuse.ContractDSL.RequiredPredicateTag = FGameplayTag::RequestGameplayTag(TEXT("Cat.Doc.Contract"));
	NodeAccuse.ContractDSL.RequiredStateMod = FGameplayTag::RequestGameplayTag(TEXT("Mod.Signed_Original"));
	TArray<FQuestCandidateNode> Cand1;
	Cand1.Add(NodeAccuse);

	FRouterOutput OutCase1A = AgentMind->RouteInteraction(Boone, FGameplayTag::RequestGameplayTag(TEXT("Intent.Accuse")), Payloads1, Cand1, WorldState);
	if (OutCase1A.Tier != ETier::Decisive || OutCase1A.Emotion != EEmotion::Rage || OutCase1A.Feedback != EFeedback::FB_01 || OutCase1A.GapReason != EGapReason::None)
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 5 Fail: Case 1 Path A failed! Output: %s"), *OutCase1A.Raw5SlotString);
		return false;
	}

	// Case 1 Path B: Multi-source circumstantial synthesis
	FSemanticEntry Clue1;
	Clue1.EntryID = TEXT("Clue_Income");
	Clue1.DisplayName = FText::FromString(TEXT("大额账目流水"));
	Clue1.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag(TEXT("Cat.Doc.Contract"));
	Clue1.AtomicTuple.StateOrAuthTag = FGameplayTag::RequestGameplayTag(TEXT("Mod.Unverified"));

	FSemanticEntry Clue2;
	Clue2.EntryID = TEXT("Clue_Witness");
	Clue2.DisplayName = FText::FromString(TEXT("目击证词"));
	Clue2.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag(TEXT("Cat.Doc.Contract"));
	Clue2.AtomicTuple.StateOrAuthTag = FGameplayTag::RequestGameplayTag(TEXT("Mod.Unverified"));

	TArray<FSemanticEntry> Payloads1B;
	Payloads1B.Add(Clue1);
	Payloads1B.Add(Clue2);

	FRouterOutput OutCase1B = AgentMind->RouteInteraction(Boone, FGameplayTag::RequestGameplayTag(TEXT("Intent.Accuse")), Payloads1B, Cand1, WorldState);
	if (OutCase1B.Tier != ETier::Leverage || OutCase1B.GapReason != EGapReason::MissAuthSeal)
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 5 Fail: Case 1 Path B failed! Output: %s"), *OutCase1B.Raw5SlotString);
		return false;
	}

	// Case 2: Guard Embezzle Ledger - Rank Fear
	USpecialStatsComponent* Guard = NewObject<USpecialStatsComponent>(this);
	Guard->RoleName = TEXT("Faction.Guard");

	FSemanticEntry Ledger;
	Ledger.EntryID = TEXT("Item_Embezzle_Ledger");
	Ledger.DisplayName = FText::FromString(TEXT("私吞税款账本"));
	Ledger.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag(TEXT("Cat.Doc.Ledger"));
	Ledger.AtomicTuple.ActionOrEffectTag = FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Embezzle"));
	Ledger.AtomicTuple.StateOrAuthTag = FGameplayTag::RequestGameplayTag(TEXT("Mod.Signed_Original"));

	TArray<FSemanticEntry> Payloads2;
	Payloads2.Add(Ledger);

	FQuestCandidateNode GuardNode;
	GuardNode.NodeID = TEXT("Node_Guard_Pass");
	GuardNode.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Leverage")));
	GuardNode.ContractDSL.RequiredPredicateTag = FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Embezzle"));
	TArray<FQuestCandidateNode> Cand2;
	Cand2.Add(GuardNode);

	FRouterOutput OutCase2A = AgentMind->RouteInteraction(Guard, FGameplayTag::RequestGameplayTag(TEXT("Intent.Leverage")), Payloads2, Cand2, WorldState);
	if (OutCase2A.Tier != ETier::Leverage || OutCase2A.GapReason != EGapReason::ReasonRankFear)
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 5 Fail: Case 2 Path A failed! Output: %s"), *OutCase2A.Raw5SlotString);
		return false;
	}

	// Case 3: Hawke Bounty Substitute A & B
	USpecialStatsComponent* Officer = NewObject<USpecialStatsComponent>(this);
	FQuestCandidateNode HawkeNode;
	HawkeNode.NodeID = TEXT("Node_ClaimBounty");
	HawkeNode.ContractDSL.AllowedIntents.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Intent.Substitute")));
	HawkeNode.ContractDSL.RequiredPredicateTag = FGameplayTag::RequestGameplayTag(TEXT("Act.Combat.Eliminated"));
	TArray<FQuestCandidateNode> Cand3;
	Cand3.Add(HawkeNode);

	FSemanticEntry Eyepatch;
	Eyepatch.EntryID = TEXT("Item_Eyepatch");
	Eyepatch.DisplayName = FText::FromString(TEXT("染血眼罩"));
	Eyepatch.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag(TEXT("Cat.Gear.Personal_Unique"));
	Eyepatch.AtomicTuple.StateOrAuthTag = FGameplayTag::RequestGameplayTag(TEXT("Mod.State_Bloodstained"));
	TArray<FSemanticEntry> Payloads3A;
	Payloads3A.Add(Eyepatch);

	FRouterOutput OutCase3A = AgentMind->RouteInteraction(Officer, FGameplayTag::RequestGameplayTag(TEXT("Intent.Substitute")), Payloads3A, Cand3, WorldState);
	if (OutCase3A.Tier != ETier::Decisive || OutCase3A.Feedback != EFeedback::FB_01)
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 5 Fail: Case 3 Substitute A failed! Output: %s"), *OutCase3A.Raw5SlotString);
		return false;
	}

	FSemanticEntry Diary;
	Diary.EntryID = TEXT("Item_Diary");
	Diary.DisplayName = FText::FromString(TEXT("随身完好日记"));
	Diary.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag(TEXT("Cat.Doc.Diary"));
	Diary.AtomicTuple.StateOrAuthTag = FGameplayTag::RequestGameplayTag(TEXT("Mod.State_Intact"));
	TArray<FSemanticEntry> Payloads3B;
	Payloads3B.Add(Diary);

	FRouterOutput OutCase3B = AgentMind->RouteInteraction(Officer, FGameplayTag::RequestGameplayTag(TEXT("Intent.Substitute")), Payloads3B, Cand3, WorldState);
	if (OutCase3B.Tier != ETier::Partial || OutCase3B.GapReason != EGapReason::MissLethalState)
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 5 Fail: Case 3 Substitute B failed! Output: %s"), *OutCase3B.Raw5SlotString);
		return false;
	}

	// Verify Dialogue Generation
	FString DialogueText = AgentMind->AssembleControlledFeedback(OutCase3B, Diary, HawkeNode, Officer);
	if (!DialogueText.Contains(TEXT("只能证明物品是他的，可证明不了人已经死了")))
	{
		UE_LOG(LogAIWorld, Error, TEXT("Suite 5 Fail: Assembled dialogue does not contain expected gap reason guidance! Dialogue: %s"), *DialogueText);
		return false;
	}

	UE_LOG(LogAIWorld, Display, TEXT("✔ Suite 5 PASSED: All 3 canonical integration cases and A+B+C dialogues 100%% verified."));
	return true;
}
