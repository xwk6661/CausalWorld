// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/Benchmark/CWBenchmarkNarrativeSuite.h"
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
#include "Dialogue/CWDialogueScriptAsset.h"
#include "Dialogue/CWDialogueSession.h"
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


bool UCWBenchmarkNarrativeSuite::RunDeclarativeDialogue(UCWBenchmarkRunner* Runner)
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

	UE_LOG(LogCW, Display, TEXT("--- Running Suite 9: Declarative SUDS-Like Dialogue DSL & A+B+C Segmented Fusion ---"));

	// 9.1 External Script File Loading & Node Parsing
	UCWDialogueScriptAsset* Script = NewObject<UCWDialogueScriptAsset>(Runner);
	bool bLoaded = Script->LoadFromFile(TEXT("Narrative/Dialogues/NorthGateGuard.dialogue"));
	if (!bLoaded)
	{
		UE_LOG(LogCW, Error, TEXT("Suite 9 Fail: Failed to load external script 'Narrative/Dialogues/NorthGateGuard.dialogue'!"));
		return false;
	}

	const FCWDialogueNode* GreetingNode = Script->FindNode(FName(TEXT("Greeting")));
	if (!GreetingNode || GreetingNode->Choices.Num() < 3)
	{
		UE_LOG(LogCW, Error, TEXT("Suite 9 Fail: Greeting node missing or insufficient choices!"));
		return false;
	}
	UE_LOG(LogCW, Display, TEXT("  ✔ 9.1 External Script Loading & Multi-Node Parsing Verified (%d nodes parsed)."), Script->Nodes.Num());

	// 9.2 Segmented Dialogue Fusion (A: Attitude Prefix + B: Core + C: Tail)
	FString A_Prefix = GreetingNode->GetAttitudePrefixA();
	if (GreetingNode->Emotion != ECWEmotion::Alert || !A_Prefix.Contains(TEXT("戒备")) && !A_Prefix.Contains(TEXT("剑柄")))
	{
		UE_LOG(LogCW, Error, TEXT("Suite 9 Fail: Segment A posture prefix derivation mismatch!"));
		return false;
	}

	FString FullText = GreetingNode->GetFullDialogueText(true);
	if (!FullText.Contains(A_Prefix) || !FullText.Contains(GreetingNode->DialogueText.ToString()) || !FullText.Contains(GreetingNode->TailText.ToString()))
	{
		UE_LOG(LogCW, Error, TEXT("Suite 9 Fail: A+B+C segmented fusion failed!"));
		return false;
	}
	UE_LOG(LogCW, Display, TEXT("  ✔ 9.2 Segmented A+B+C Fusion Verified: '%s'"), *FullText.Left(50));

	// 9.3 Conditional Choice Visibility & SPECIAL Requirement
	ACWCharacter* TestPlayer = NewObject<ACWCharacter>(Runner);
	ACWNPCCharacter* TestNPC = NewObject<ACWNPCCharacter>(Runner);
	TestNPC->InitializeDialogue();

	UCWDialogueSession* Session = NewObject<UCWDialogueSession>(Runner);
	Session->StartSession(Script, FName(TEXT("Greeting")), TestNPC, TestPlayer);

	TArray<FCWDialogueChoice> Choices = Session->GetAvailableChoices();
	int32 CandlestickChoiceIndex = -1;
	int32 ThreatenChoiceIndex = -1;

	for (int32 i = 0; i < Choices.Num(); ++i)
	{
		if (Choices[i].RequiredItemID == FName(TEXT("Item_Silver_Candlestick")))
		{
			CandlestickChoiceIndex = i;
		}
		if (Choices[i].RequiredStatName == FName(TEXT("Strength")))
		{
			ThreatenChoiceIndex = i;
		}
	}

	if (CandlestickChoiceIndex < 0 || ThreatenChoiceIndex < 0)
	{
		UE_LOG(LogCW, Error, TEXT("Suite 9 Fail: Target conditional choices not found in available list!"));
		return false;
	}

	// Player has no candlestick initially -> CanChooseOption should return false
	FString Reason;
	if (Session->CanChooseOption(Choices[CandlestickChoiceIndex], Reason))
	{
		UE_LOG(LogCW, Error, TEXT("Suite 9 Fail: Candlestick choice was permitted without required item!"));
		return false;
	}
	UE_LOG(LogCW, Display, TEXT("  ✔ 9.3 Conditional Guard Verified (Rejected without item: '%s')."), *Reason);

	// 9.4 State Machine Advancement, Node Refresh & Event Triggering
	// Provide Candlestick to Player
	FCWItemStack Candlestick;
	Candlestick.ItemID = FName(TEXT("Item_Silver_Candlestick"));
	Candlestick.Count = 1;
	WorldSimulation->AddItemStack(FName(TEXT("Player_Inventory")), Candlestick);

	if (!Session->CanChooseOption(Choices[CandlestickChoiceIndex], Reason))
	{
		UE_LOG(LogCW, Error, TEXT("Suite 9 Fail: Candlestick choice rejected even with required item in inventory!"));
		return false;
	}

	// Choose Candlestick option
	bool bChosen = Session->ChooseOption(CandlestickChoiceIndex);
	if (!bChosen || Session->CurrentNodeID != FName(TEXT("PresentCandlestick")))
	{
		UE_LOG(LogCW, Error, TEXT("Suite 9 Fail: State machine failed to advance to 'PresentCandlestick'!"));
		return false;
	}

	// Check updated dialogue text reflects new node
	const FCWDialogueNode* CurrentNode = Session->GetCurrentNode();
	if (!CurrentNode || CurrentNode->Emotion != ECWEmotion::Panic || !CurrentNode->DialogueText.ToString().Contains(TEXT("领主府的贴身秘物")))
	{
		UE_LOG(LogCW, Error, TEXT("Suite 9 Fail: Dialogue did not refresh to panic surrender dialogue!"));
		return false;
	}
	UE_LOG(LogCW, Display, TEXT("  ✔ 9.4 State Machine Transition & Modal Refresh Verified (Node: PresentCandlestick, Emotion: Panic)."));

	// 9.5 Session Termination & NPC Memory State Persistence
	TArray<FCWDialogueChoice> PanicChoices = Session->GetAvailableChoices();
	if (PanicChoices.Num() != 1 || !PanicChoices[0].bIsExit)
	{
		UE_LOG(LogCW, Error, TEXT("Suite 9 Fail: Terminal exit option was not presented!"));
		return false;
	}

	bool bExited = Session->ChooseOption(0);
	if (!bExited || !Session->bIsEnded)
	{
		UE_LOG(LogCW, Error, TEXT("Suite 9 Fail: Dialogue session did not terminate cleanly on exit!"));
		return false;
	}

	if (TestNPC->CurrentDialogueNode != FName(TEXT("GateAlreadyOpen")))
	{
		UE_LOG(LogCW, Error, TEXT("Suite 9 Fail: NPC state memory was not updated to 'GateAlreadyOpen'!"));
		return false;
	}

	// Verify next interaction opens directly at GateAlreadyOpen
	Session->StartSession(Script, TestNPC->CurrentDialogueNode, TestNPC, TestPlayer);
	if (Session->CurrentNodeID != FName(TEXT("GateAlreadyOpen")) || !Session->GetCurrentDialogueFullText().Contains(TEXT("哨卡大门已为您打开")))
	{
		UE_LOG(LogCW, Error, TEXT("Suite 9 Fail: Subsequent interaction did not preserve open gate memory!"));
		return false;
	}
	UE_LOG(LogCW, Display, TEXT("  ✔ 9.5 Exit Termination & NPC Memory State Persistence 100%% Verified."));

	UE_LOG(LogCW, Display, TEXT("✔ Suite 9 PASSED: Declarative SUDS-Like Dialogue DSL, State Machine & A+B+C Segmented Fusion verified."));
	return true;
}



bool UCWBenchmarkNarrativeSuite::RunCoreFrameworkMechanics(UCWBenchmarkRunner* Runner)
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

	UE_LOG(LogCW, Display, TEXT(">>> [Suite 11] P1 Core Framework & Skateboard Playable Demo Validation"));

	UCWWorldState* TestState = NewObject<UCWWorldState>(Runner);
	UCWWorldSimulation* TestSim = NewObject<UCWWorldSimulation>(Runner);
	TestSim->Initialize(TestState);

	// ---------------------------------------------------------------------------
	// 11.1 Delta Save Disk File Serialization & Restoration (P1-7)
	// ---------------------------------------------------------------------------
	const FName ContainerID(TEXT("Chest_P1_Test"));
	const FName ItemID(TEXT("Item_Bronze_Dagger"));
	TestSim->AddItemStack(ContainerID, FCWItemStack(ItemID, 3, false, FName(TEXT("Town"))));
	TestSim->AddBounty(FName(TEXT("Player")), 50);

	FString DeltaJson;
	bool bExported = TestSim->ExportDeltaSave(DeltaJson);
	if (!bExported || DeltaJson.IsEmpty())
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: ExportDeltaSave failed!"));
		return false;
	}

	FString BenchSavePath = FPaths::ProjectSavedDir() / TEXT("SaveGames/Benchmark_P1_Save.json");
	IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir() / TEXT("SaveGames")), true);
	bool bFileWritten = FFileHelper::SaveStringToFile(DeltaJson, *BenchSavePath);
	if (!bFileWritten || !FPaths::FileExists(BenchSavePath))
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Writing DeltaSave to disk failed (%s)!"), *BenchSavePath);
		return false;
	}

	// Reset state and restore from disk file
	TestState->ResetState();
	if (TestState->GetItemCount(ContainerID, ItemID) != 0 || TestState->BountyLedger.FindRef(FName(TEXT("Player"))) != 0)
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: TestState ResetState failed!"));
		return false;
	}

	FString LoadedDiskJson;
	bool bLoadedFile = FFileHelper::LoadFileToString(LoadedDiskJson, *BenchSavePath);
	if (!bLoadedFile || !TestSim->ImportDeltaSave(LoadedDiskJson))
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: ImportDeltaSave from disk file failed!"));
		return false;
	}

	if (TestState->GetItemCount(ContainerID, ItemID) != 3 || TestState->BountyLedger.FindRef(FName(TEXT("Player"))) != 50)
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Restored disk data mismatch!"));
		return false;
	}
	UE_LOG(LogCW, Display, TEXT("  ✔ 11.1 Delta Save Disk File Persistence Verified (3 items, 50 bounty)."));

	// ---------------------------------------------------------------------------
	// 11.2 Declarative Quest Jump Default State Mutation (P1-6)
	// ---------------------------------------------------------------------------
	UCWDeclarativeQuestSubsystem* TestQuest = NewObject<UCWDeclarativeQuestSubsystem>(Runner);
	TestQuest->Initialize(TestSim);

	FCWQuestCandidateNode NodeStart;
	NodeStart.NodeID = TEXT("Node_P1_Start");
	TestQuest->RegisterNode(NodeStart);

	FCWQuestCandidateNode NodeRescue;
	NodeRescue.NodeID = TEXT("Node_P1_RescueHostage");
	NodeRescue.JumpablePolicy = ECWJumpablePolicy::Full;

	// Attach P1-6 default state mutation fact
	FCWSemanticEntry HostageFact;
	HostageFact.EntryID = FName(TEXT("Fact.Hostage.Escaped"));
	HostageFact.DisplayName = FText::FromString(TEXT("人质已自行脱险"));
	HostageFact.PayloadType = ECWPayloadType::WorldFact;
	HostageFact.PayloadForm = ECWPayloadForm::EventFact;
	HostageFact.LeveragePower = 25;
	NodeRescue.OnSkippedDefaultStateMutation.Add(HostageFact);

	TestQuest->RegisterNode(NodeRescue);

	FCWQuestCandidateNode NodeTarget;
	NodeTarget.NodeID = TEXT("Node_P1_ClaimReward");
	TestQuest->RegisterNode(NodeTarget);

	TestQuest->CurrentActiveNodeID = TEXT("Node_P1_Start");

	FCWRouterOutput DummyOutput;
	bool bJumped = TestQuest->ExecutePreemptiveJump(TEXT("Node_P1_ClaimReward"), DummyOutput);
	if (!bJumped || !TestQuest->IsNodeSkipped(TEXT("Node_P1_RescueHostage")))
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: ExecutePreemptiveJump failed!"));
		return false;
	}

	// Verify WorldState now contains the default injected fact Fact.Hostage.Escaped
	bool bFoundFact = TestState->HasGlobalFact(FName(TEXT("Fact.Hostage.Escaped")));
	if (!bFoundFact)
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: OnSkippedDefaultStateMutation was not injected into WorldFacts!"));
		return false;
	}
	UE_LOG(LogCW, Display, TEXT("  ✔ 11.2 Preemptive Jump with OnSkippedDefaultStateMutation Verified."));

	// ---------------------------------------------------------------------------
	// 11.3 A+B+C Dual-Track Dialogue & Tail Repetition Cooldown (P1-5)
	// ---------------------------------------------------------------------------
	// EventFact vs EntityItem grammar test
	FCWRouterOutput LethalOutput;
	LethalOutput.Emotion = ECWEmotion::Suspicious;
	LethalOutput.Feedback = ECWFeedback::FB_04;
	LethalOutput.GapReason = ECWGapReason::MissLethalState;

	FCWSemanticEntry FactPayload;
	FactPayload.DisplayName = FText::FromString(TEXT("山洞侦察情报"));
	FactPayload.PayloadType = ECWPayloadType::WorldFact;
	FactPayload.PayloadForm = ECWPayloadForm::EventFact;

	FString FactFeedback = UCWAgentMind::AssembleControlledFeedback(LethalOutput, FactPayload, NodeTarget, nullptr);
	if (!FactFeedback.Contains(TEXT("你提到的【山洞侦察情报】只能证明事件发生过")))
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: EventFact grammar mismatch! Text: %s"), *FactFeedback);
		return false;
	}

	FCWSemanticEntry ItemPayload;
	ItemPayload.DisplayName = FText::FromString(TEXT("完好短剑"));
	ItemPayload.PayloadType = ECWPayloadType::Item;
	ItemPayload.PayloadForm = ECWPayloadForm::EntityItem;

	FString ItemFeedback = UCWAgentMind::AssembleControlledFeedback(LethalOutput, ItemPayload, NodeTarget, nullptr);
	if (!ItemFeedback.Contains(TEXT("你出示的这件【完好短剑】只能证明物品是他的")))
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: EntityItem grammar mismatch! Text: %s"), *ItemFeedback);
		return false;
	}

	// Dialogue Session C-tail Cooldown test
	UCWDialogueScriptAsset* TestScript = NewObject<UCWDialogueScriptAsset>(Runner);
	const FString TestScriptDSL = TEXT(
		":StepA\n"
		"Speaker: 守卫\n"
		"Emotion: ALERT\n"
		"Text: 这是第一句。\n"
		"Tail: 别乱动！\n"
		"  * 前进\n"
		"    [goto StepB]\n"
		":StepB\n"
		"Speaker: 守卫\n"
		"Emotion: ALERT\n"
		"Text: 这是第二句。\n"
		"Tail: 别乱动！\n"
		"  * 结束\n"
		"    [goto end]\n"
	);
	TestScript->ParseScriptText(TestScriptDSL);

	UCWDialogueSession* TestSession = NewObject<UCWDialogueSession>(Runner);
	TestSession->StartSession(TestScript, FName(TEXT("StepA")), nullptr, nullptr);

	FString Turn1Text = TestSession->GetCurrentDialogueFullText();
	if (!Turn1Text.Contains(TEXT("别乱动！")))
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Turn 1 should include Segment C tail!"));
		return false;
	}

	// Advance to StepB (has same tail) -> should suppress duplicate tail under cooldown
	TestSession->ChooseOption(0);
	FString Turn2Text = TestSession->GetCurrentDialogueFullText();
	if (Turn2Text.Contains(TEXT("别乱动！")))
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Turn 2 should have suppressed repeated Segment C tail!"));
		return false;
	}
	UE_LOG(LogCW, Display, TEXT("  ✔ 11.3 Dual-Track Phrasing & C-Tail Cooldown Suppression Verified."));

	// ---------------------------------------------------------------------------
	// 11.4 NPC Action Package Dispatcher (P1-4)
	// ---------------------------------------------------------------------------
	ACWNPCCharacter* TestNPC = NewObject<ACWNPCCharacter>(Runner);
	if (TestNPC->CurrentBehaviorPackage != ECWNPCBehaviorPackage::Sentry_Idle)
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Default NPC package should be Sentry_Idle!"));
		return false;
	}

	TestNPC->DispatchBehaviorPackage(ECWNPCBehaviorPackage::Combat_Melee);
	if (TestNPC->CurrentBehaviorPackage != ECWNPCBehaviorPackage::Combat_Melee || !TestNPC->bIsCombatActive)
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Dispatch Combat_Melee failed!"));
		return false;
	}

	TestNPC->DispatchBehaviorPackage(ECWNPCBehaviorPackage::Yield_OpenGate);
	if (TestNPC->CurrentBehaviorPackage != ECWNPCBehaviorPackage::Yield_OpenGate || !TestNPC->bHasYielded)
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Dispatch Yield_OpenGate failed!"));
		return false;
	}
	UE_LOG(LogCW, Display, TEXT("  ✔ 11.4 NPC Action Package Dispatcher Verified (Sentry -> Combat -> Yield)."));

	// ---------------------------------------------------------------------------
	// 11.5 Industrialized Save Manager (Elder Scrolls Multi-Slot, Header & AutoSave)
	// ---------------------------------------------------------------------------
	UCWSaveManager* TestSaveMgr = NewObject<UCWSaveManager>(Runner);
	TestSaveMgr->Initialize(Runner->GetWorld());

	// Clean any previous test saves
	TestSaveMgr->DeleteSaveSlot(TEXT("Bench_Manual_01"));
	TestSaveMgr->DeleteSaveSlot(TEXT("AutoSave_01"));
	TestSaveMgr->DeleteSaveSlot(TEXT("AutoSave_02"));
	TestSaveMgr->DeleteSaveSlot(TEXT("AutoSave_03"));

	// 1. Test Manual Save Creation
	bool bSavedManual = TestSaveMgr->SaveGame(TEXT("Bench_Manual_01"), ECWSaveSlotType::Manual, TEXT("测试手动存档 1"));
	if (!bSavedManual || !FPaths::FileExists(TestSaveMgr->GetSaveFilePath(TEXT("Bench_Manual_01"))))
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Industrial SaveManager manual save creation failed!"));
		return false;
	}

	// 2. Test Fast Header Inspection (Elder Scrolls Spec)
	FCWSaveSlotMetadata HeaderMeta;
	bool bHeaderRead = TestSaveMgr->ReadSaveHeader(TestSaveMgr->GetSaveFilePath(TEXT("Bench_Manual_01")), HeaderMeta);
	if (!bHeaderRead || HeaderMeta.SlotName != TEXT("Bench_Manual_01") || HeaderMeta.SaveType != ECWSaveSlotType::Manual || HeaderMeta.DisplayName != TEXT("测试手动存档 1"))
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Fast save header inspection failed!"));
		return false;
	}

	// 3. Test Rolling 3-Slot FIFO AutoSave Rotation
	bool bAuto1 = TestSaveMgr->TriggerAutoSave(TEXT("进入北门"));
	bool bAuto2 = TestSaveMgr->TriggerAutoSave(TEXT("集市交涉"));
	bool bAuto3 = TestSaveMgr->TriggerAutoSave(TEXT("伐木场调查"));
	bool bAuto4_Roll = TestSaveMgr->TriggerAutoSave(TEXT("重返北门")); // Overwrites AutoSave_01

	if (!bAuto1 || !bAuto2 || !bAuto3 || !bAuto4_Roll)
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Rolling AutoSave execution failed!"));
		return false;
	}

	FCWSaveSlotMetadata AutoMeta1;
	TestSaveMgr->ReadSaveHeader(TestSaveMgr->GetSaveFilePath(TEXT("AutoSave_01")), AutoMeta1);
	if (!AutoMeta1.DisplayName.Contains(TEXT("重返北门")))
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Rolling AutoSave FIFO rotation failed to overwrite AutoSave_01 with latest milestone!"));
		return false;
	}

	// 4. Test Atomic Write & Corrupt Save Fallback to .bak
	// Overwrite save once to produce .bak of previous version
	TestSaveMgr->SaveGame(TEXT("Bench_Manual_01"), ECWSaveSlotType::Manual, TEXT("测试手动存档 1 - 进阶"));
	FString SavePath = TestSaveMgr->GetSaveFilePath(TEXT("Bench_Manual_01"));
	FString BakPath = SavePath + TEXT(".bak");
	if (!FPaths::FileExists(BakPath))
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Overwrite save failed to generate .bak backup!"));
		return false;
	}

	// Overwrite SavePath with corrupted junk
	FFileHelper::SaveStringToFile(TEXT("{ corrupt json data invalid..."), *SavePath);
	// LoadGame should detect corruption and recover from .bak
	bool bLoadedFromBak = TestSaveMgr->LoadGame(TEXT("Bench_Manual_01"));
	if (!bLoadedFromBak)
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Corrupt save fallback recovery from .bak failed!"));
		return false;
	}

	// Clean up benchmark files
	TestSaveMgr->DeleteSaveSlot(TEXT("Bench_Manual_01"));
	TestSaveMgr->DeleteSaveSlot(TEXT("AutoSave_01"));
	TestSaveMgr->DeleteSaveSlot(TEXT("AutoSave_02"));
	TestSaveMgr->DeleteSaveSlot(TEXT("AutoSave_03"));

	UE_LOG(LogCW, Display, TEXT("  ✔ 11.5 Industrialized Save Manager (Multi-Slot, Header Inspection, Rolling AutoSave FIFO, Atomic .bak Recovery) Verified."));

	// ---------------------------------------------------------------------------
	// 11.6 M1 Sandbox Entities (Chest, NoticeBoard, Gate & Candlestick Flow)
	// ---------------------------------------------------------------------------
	ACWInteractableActor* BenchChest = NewObject<ACWInteractableActor>(Runner);
	BenchChest->WorldSimulationOverride = TestSim;
	BenchChest->InteractableID = FName(TEXT("Container_AlleyChest"));
	BenchChest->DisplayName = FText::FromString(TEXT("暗巷宝箱"));
	BenchChest->InteractableType = ECWInteractableType::Chest;
	BenchChest->ContainedItemID = FName(TEXT("Item_Silver_Candlestick"));
	BenchChest->ContainedItemWeight = 3.5f;
	BenchChest->bContainedItemStolen = true;

	ACWCharacter* BenchChar = NewObject<ACWCharacter>(Runner);
	UCWSpecialStatsComponent* CharStats = NewObject<UCWSpecialStatsComponent>(BenchChar);
	BenchChar->SpecialStats = CharStats;

	// Initially, player has 0 candlestick
	if (TestState->GetItemCount(FName(TEXT("Player_Inventory")), FName(TEXT("Item_Silver_Candlestick"))) != 0)
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Player should initially have 0 candlestick!"));
		return false;
	}

	// Interacting with chest should transfer candlestick and mark opened
	bool bChestOpened = BenchChest->OnInteract(BenchChar);
	if (!bChestOpened || !BenchChest->bIsOpened)
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: BenchChest OnInteract failed!"));
		return false;
	}
	if (TestState->GetItemCount(FName(TEXT("Player_Inventory")), FName(TEXT("Item_Silver_Candlestick"))) != 1)
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Player should have 1 candlestick after opening chest!"));
		return false;
	}
	if (CharStats->CurrentCarryWeight < 3.5f)
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Player carry weight should increase to >= 3.5kg (got %f)!"), CharStats->CurrentCarryWeight);
		return false;
	}

	// Interacting with opened chest should be refused
	FString FailReason;
	if (BenchChest->CanInteract(BenchChar, FailReason))
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Opened chest should refuse re-interaction!"));
		return false;
	}

	// Test NoticeBoard
	ACWInteractableActor* BenchNotice = NewObject<ACWInteractableActor>(Runner);
	BenchNotice->WorldSimulationOverride = TestSim;
	BenchNotice->InteractableID = FName(TEXT("Interactable_NoticeBoard"));
	BenchNotice->InteractableType = ECWInteractableType::NoticeBoard;
	bool bNoticeRead = BenchNotice->OnInteract(BenchChar);
	if (!bNoticeRead)
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: BenchNotice OnInteract failed!"));
		return false;
	}
	// Check fact registration
	bool bFactFound = false;
	for (const auto& Kvp : TestState->GlobalFacts)
	{
		if (Kvp.Value.AtomicTuple.ObjectEntityID == FName(TEXT("Interactable_NoticeBoard")))
		{
			bFactFound = true;
			break;
		}
	}
	if (!bFactFound)
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: NoticeBoard fact not found in GlobalFacts!"));
		return false;
	}

	// Test Gate & Open Event
	ACWInteractableActor* BenchGate = NewObject<ACWInteractableActor>(Runner);
	BenchGate->WorldSimulationOverride = TestSim;
	BenchGate->InteractableID = FName(TEXT("Actor_NorthGate"));
	BenchGate->InteractableType = ECWInteractableType::Gate;
	BenchGate->bIsLocked = true;
	BenchGate->RequiredFactTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Fact.Guard.Yielded")), false);

	// Locked gate should refuse open
	if (BenchGate->CanInteract(BenchChar, FailReason))
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Locked gate should refuse interaction!"));
		return false;
	}

	// Emitting Act.Gate.Open event unlocks gate
	FCWWorldEvent GateOpenEvent;
	GateOpenEvent.EventTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Gate.Open")), false);
	BenchGate->OnWorldEventReceived(GateOpenEvent);
	if (!BenchGate->bIsOpened || BenchGate->bIsLocked)
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Gate should be unlocked and opened after Act.Gate.Open!"));
		return false;
	}

	// Test Gate RequiredKeyID unlock & key consumption
	ACWInteractableActor* BenchKeyGate = NewObject<ACWInteractableActor>(Runner);
	BenchKeyGate->WorldSimulationOverride = TestSim;
	BenchKeyGate->InteractableID = FName(TEXT("Actor_NorthGate"));
	BenchKeyGate->InteractableType = ECWInteractableType::Gate;
	BenchKeyGate->bIsLocked = true;
	BenchKeyGate->RequiredKeyID = FName(TEXT("Item_GateKey"));
	BenchKeyGate->RequiredFactTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Fact.Guard.Yielded")), false);

	if (BenchKeyGate->CanInteract(BenchChar, FailReason))
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Key-locked gate should refuse interaction without Item_GateKey!"));
		return false;
	}

	TestSim->AddItemStack(FName(TEXT("Player_Inventory")), FCWItemStack(FName(TEXT("Item_GateKey")), 1, false, FName(TEXT("Guard_Greg")), 0.2f, 100));
	if (!BenchKeyGate->CanInteract(BenchChar, FailReason))
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Key-locked gate should allow interaction when Player_Inventory has Item_GateKey! Reason: %s"), *FailReason);
		return false;
	}

	if (!BenchKeyGate->OnInteract(BenchChar) || !BenchKeyGate->bIsOpened || BenchKeyGate->bIsLocked)
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: OnInteract with Item_GateKey should unlock and open gate!"));
		return false;
	}

	int32 RemainingGateKey = 0;
	if (const FCWItemStackContainer* InvAfterKey = TestState->Containers.Find(FName(TEXT("Player_Inventory"))))
	{
		for (const FCWItemStack& Stk : InvAfterKey->Stacks)
		{
			if (Stk.ItemID == FName(TEXT("Item_GateKey")))
			{
				RemainingGateKey += Stk.Count;
			}
		}
	}
	if (RemainingGateKey != 0)
	{
		UE_LOG(LogCW, Error, TEXT("[Suite 11] Failed: Item_GateKey should be consumed after unlocking gate! Remaining: %d"), RemainingGateKey);
		return false;
	}

	UE_LOG(LogCW, Display, TEXT("  ✔ 11.6 M1 Sandbox Entities (Chest, NoticeBoard, Gate & Candlestick Flow) Verified."));

	UE_LOG(LogCW, Display, TEXT("✔ Suite 11 PASSED: All P1 Core Framework mechanics & Skateboard demo capabilities 100%% verified."));
	return true;
}


