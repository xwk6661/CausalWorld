// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWCausalTelemetryWidget.h"

#include "AI/CWNPCStrategyService.h"
#include "AI/CWNPCCognitiveComponent.h"
#include "AI/CWQuestArbiterService.h"
#include "Simulation/Quest/CWQuestWebSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Character/CWNPCCharacter.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/InvalidationBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/CWGameModeBase.h"
#include "EngineUtils.h"
#include "Simulation/CWSpatialRegistrySubsystem.h"
#include "Simulation/CWWorldClockSubsystem.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"

UCWCausalTelemetryWidget::UCWCausalTelemetryWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

TSharedRef<SWidget> UCWCausalTelemetryWidget::RebuildWidget()
{
	EnsureProgrammaticWidgetTree();
	return Super::RebuildWidget();
}

void UCWCausalTelemetryWidget::EnsureProgrammaticWidgetTree()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("TelemetryWidgetTree"));
	}

	if (WidgetTree->RootWidget != nullptr && bProgrammaticTreeBuilt)
	{
		return;
	}

	if (WidgetTree->RootWidget != nullptr)
	{
		bProgrammaticTreeBuilt = true;
		return;
	}

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("TelemetryRootCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = RootCanvas;

	RootInvalidationBox = WidgetTree->ConstructWidget<UInvalidationBox>(UInvalidationBox::StaticClass(), TEXT("RootInvalidationBox"));
	RootInvalidationBox->SetCanCache(true);
	RootInvalidationBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	UCanvasPanelSlot* InvalSlot = RootCanvas->AddChildToCanvas(RootInvalidationBox);
	if (InvalSlot)
	{
		InvalSlot->SetAnchors(FAnchors(1.0f, 0.0f, 1.0f, 1.0f));
		InvalSlot->SetAlignment(FVector2D(1.0f, 0.0f));
		InvalSlot->SetOffsets(FMargin(-16.0f, 76.0f, 560.0f, 28.0f));
	}

	UBorder* PanelBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TelemetryPanelBorder"));
	PanelBorder->SetBrushColor(FLinearColor(0.025f, 0.032f, 0.055f, 0.88f));
	PanelBorder->SetPadding(FMargin(14.0f, 12.0f));
	PanelBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	RootInvalidationBox->SetContent(PanelBorder);

	UVerticalBox* MainVBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TelemetryMainVBox"));
	MainVBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	PanelBorder->SetContent(MainVBox);

	auto MakeText = [this](const TCHAR* Name, int32 FontSize, const FLinearColor& Color) -> UTextBlock*
	{
		UTextBlock* Txt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		FSlateFontInfo FontInfo = Txt->GetFont();
		FontInfo.Size = FontSize;
		Txt->SetFont(FontInfo);
		Txt->SetColorAndOpacity(FSlateColor(Color));
		Txt->SetAutoWrapText(true);
		Txt->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		return Txt;
	};

	auto AddSectionHeader = [&](const TCHAR* WidgetName, const FString& Title)
	{
		UTextBlock* SecTitle = MakeText(WidgetName, 11, FLinearColor(0.92f, 0.76f, 0.32f, 1.0f));
		SecTitle->SetText(FText::FromString(Title));
		if (UVerticalBoxSlot* BoxSlot = MainVBox->AddChildToVerticalBox(SecTitle))
		{
			BoxSlot->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 2.0f));
		}
	};

	HeaderTextBlock = MakeText(TEXT("TelemetryHeader"), 12, FLinearColor(0.98f, 0.88f, 0.48f, 1.0f));
	HeaderTextBlock->SetText(FText::FromString(TEXT("CAUSAL WORLD v4.1 R2 TELEMETRY [F8 / cw.Telemetry.Toggle]  (0-Tick Retained)")));
	if (UVerticalBoxSlot* HSlot = MainVBox->AddChildToVerticalBox(HeaderTextBlock))
	{
		HSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
	}

	AddSectionHeader(TEXT("SecAsyncHeader"), TEXT("[1] ASYNC PIPELINES (A+B), 4D GATE & BUDGET MONITOR"));
	SyncMonitorTextBlock = MakeText(TEXT("SyncMonitorText"), 10, FLinearColor(0.84f, 0.90f, 0.98f, 1.0f));
	MainVBox->AddChildToVerticalBox(SyncMonitorTextBlock);

	AddSectionHeader(TEXT("SecEpistemicHeader"), TEXT("[2] EPISTEMIC DIFF (WorldTruth vs IsolatedNPCBeliefs)"));
	EpistemicDiffTextBlock = MakeText(TEXT("EpistemicDiffText"), 10, FLinearColor(0.76f, 0.92f, 0.86f, 1.0f));
	MainVBox->AddChildToVerticalBox(EpistemicDiffTextBlock);

	AddSectionHeader(TEXT("SecExecHeader"), TEXT("[3] QUESTWEB GRAPH, DYNAMIC BRANCHES & NPC EXECUTION"));
	ExecutionStateTextBlock = MakeText(TEXT("ExecutionStateText"), 10, FLinearColor(0.90f, 0.86f, 0.72f, 1.0f));
	MainVBox->AddChildToVerticalBox(ExecutionStateTextBlock);

	AddSectionHeader(TEXT("SecLogHeader"), TEXT("[4] PROPOSAL, 4D-GATE & TRIPLE-GATE VERDICT LOG"));
	UScrollBox* LogScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("ProposalLogScrollBox"));
	LogScroll->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UVerticalBoxSlot* ScrollSlot = MainVBox->AddChildToVerticalBox(LogScroll))
	{
		ScrollSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		ScrollSlot->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
	}

	LogRowsContainer = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("LogRowsContainer"));
	LogRowsContainer->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	LogScroll->AddChild(LogRowsContainer);

	PooledLogRowTexts.Reset();
	for (int32 i = 0; i < MaxVisibleLogRows; ++i)
	{
		const FString RowName = FString::Printf(TEXT("TelemetryLogRow_%d"), i);
		UTextBlock* RowTxt = MakeText(*RowName, 9, FLinearColor(0.75f, 0.80f, 0.86f, 1.0f));
		RowTxt->SetVisibility(ESlateVisibility::Collapsed);
		if (UVerticalBoxSlot* RowSlot = LogRowsContainer->AddChildToVerticalBox(RowTxt))
		{
			RowSlot->SetPadding(FMargin(0.0f, 1.5f, 0.0f, 1.5f));
		}
		PooledLogRowTexts.Add(RowTxt);
	}

	bProgrammaticTreeBuilt = true;
}

void UCWCausalTelemetryWidget::InvalidateUIRetainedCache()
{
	if (RootInvalidationBox)
	{
		RootInvalidationBox->InvalidateLayoutAndVolatility();
	}
	InvalidateLayoutAndVolatility();
	++InvalidatedCacheCount;
}

void UCWCausalTelemetryWidget::NativeConstruct()
{
	Super::NativeConstruct();
	EnsureProgrammaticWidgetTree();
	BindToEvents();
	RefreshAllData();
}

void UCWCausalTelemetryWidget::NativeDestruct()
{
	UnbindFromEvents();
	Super::NativeDestruct();
}

void UCWCausalTelemetryWidget::OnModalOpened()
{
	Super::OnModalOpened();
	ActivateTelemetryOverlay();
}

void UCWCausalTelemetryWidget::OnModalClosed()
{
	Super::OnModalClosed();
	DeactivateTelemetryOverlay();
}

void UCWCausalTelemetryWidget::ActivateTelemetryOverlay()
{
	EnsureProgrammaticWidgetTree();
	BindToEvents();
	RefreshAllData();
}

void UCWCausalTelemetryWidget::DeactivateTelemetryOverlay()
{
	UnbindFromEvents();
}

void UCWCausalTelemetryWidget::BindToEvents()
{
	if (bIsEventsBound)
	{
		return;
	}

	if (UCWWorldSimulation* Sim = GetWorldSimulation())
	{
		Sim->OnWorldEventEmitted.AddDynamic(this, &UCWCausalTelemetryWidget::HandleWorldEventEmitted);
	}

	UWorld* World = GetWorld();
	if (World)
	{
		if (UCWNPCStrategyService* StrategySvc = World->GetSubsystem<UCWNPCStrategyService>())
		{
			StrategySvc->OnTelemetryUpdated.AddDynamic(this, &UCWCausalTelemetryWidget::HandleCognitiveTelemetryUpdated);
		}
		if (UCWQuestArbiterService* Arbiter = World->GetSubsystem<UCWQuestArbiterService>())
		{
			Arbiter->OnArbiterTelemetryUpdated.AddDynamic(this, &UCWCausalTelemetryWidget::HandleArbiterTelemetryUpdated);
		}
		if (UCWQuestWebSubsystem* QuestWeb = World->GetSubsystem<UCWQuestWebSubsystem>())
		{
			QuestWeb->OnQuestWebUpdated.RemoveAll(this);
			QuestWeb->OnQuestWebUpdated.AddUObject(this, &UCWCausalTelemetryWidget::HandleQuestWebUpdated);
		}
		if (UCWWorldClockSubsystem* Clock = World->GetSubsystem<UCWWorldClockSubsystem>())
		{
			Clock->OnHourChanged.AddDynamic(this, &UCWCausalTelemetryWidget::HandleHourChanged);
			Clock->OnCrisisExpired.AddDynamic(this, &UCWCausalTelemetryWidget::HandleClockOrCrisisChanged);
		}
	}

	bIsEventsBound = true;
}

void UCWCausalTelemetryWidget::UnbindFromEvents()
{
	if (!bIsEventsBound)
	{
		return;
	}

	if (UCWWorldSimulation* Sim = GetWorldSimulation())
	{
		Sim->OnWorldEventEmitted.RemoveDynamic(this, &UCWCausalTelemetryWidget::HandleWorldEventEmitted);
	}

	UWorld* World = GetWorld();
	if (World)
	{
		if (UCWNPCStrategyService* StrategySvc = World->GetSubsystem<UCWNPCStrategyService>())
		{
			StrategySvc->OnTelemetryUpdated.RemoveDynamic(this, &UCWCausalTelemetryWidget::HandleCognitiveTelemetryUpdated);
		}
		if (UCWQuestArbiterService* Arbiter = World->GetSubsystem<UCWQuestArbiterService>())
		{
			Arbiter->OnArbiterTelemetryUpdated.RemoveDynamic(this, &UCWCausalTelemetryWidget::HandleArbiterTelemetryUpdated);
		}
		if (UCWQuestWebSubsystem* QuestWeb = World->GetSubsystem<UCWQuestWebSubsystem>())
		{
			QuestWeb->OnQuestWebUpdated.RemoveAll(this);
		}
		if (UCWWorldClockSubsystem* Clock = World->GetSubsystem<UCWWorldClockSubsystem>())
		{
			Clock->OnHourChanged.RemoveDynamic(this, &UCWCausalTelemetryWidget::HandleHourChanged);
			Clock->OnCrisisExpired.RemoveDynamic(this, &UCWCausalTelemetryWidget::HandleClockOrCrisisChanged);
		}
	}

	bIsEventsBound = false;
}

void UCWCausalTelemetryWidget::HandleWorldEventEmitted(const FCWWorldEvent& EmittedEvent)
{
	RefreshAllData();
}

void UCWCausalTelemetryWidget::HandleCognitiveTelemetryUpdated(const FCWCognitiveTelemetryRecord& LatestRecord)
{
	RefreshAllData();
}

void UCWCausalTelemetryWidget::HandleArbiterTelemetryUpdated(const FCWQuestArbiterTelemetryRecord& LatestRecord)
{
	RefreshAllData();
}

void UCWCausalTelemetryWidget::HandleQuestWebUpdated()
{
	RefreshAllData();
}

void UCWCausalTelemetryWidget::HandleClockOrCrisisChanged()
{
	RefreshAllData();
}

void UCWCausalTelemetryWidget::HandleHourChanged(int32 NewHour, int32 DayIndex)
{
	RefreshAllData();
}

void UCWCausalTelemetryWidget::RefreshAllData()
{
	++EventRefreshCount;
	RebuildDiagnosticTexts();
	ApplyTextsToWidgets();
	InvalidateUIRetainedCache();
}

void UCWCausalTelemetryWidget::RebuildDiagnosticTexts()
{
	UWorld* World = GetWorld();
	const UCWWorldState* State = GetWorldState();
	UCWNPCStrategyService* StrategySvc = World ? World->GetSubsystem<UCWNPCStrategyService>() : nullptr;
	UCWQuestArbiterService* Arbiter = World ? World->GetSubsystem<UCWQuestArbiterService>() : nullptr;
	UCWWorldClockSubsystem* Clock = World ? World->GetSubsystem<UCWWorldClockSubsystem>() : nullptr;

	// --- View B: Async Pipelines (A+B), Breaker & Soft Budget Monitor ---
	const int64 SeqID = State ? State->GetCurrentSeqID() : 0;
	const ECWCognitiveMode CogMode = UCWNPCStrategyService::GetCognitiveMode();
	const FString ModeStr = (CogMode == ECWCognitiveMode::LiveLLM)
		? TEXT("LiveLLM")
		: (CogMode == ECWCognitiveMode::RecordedReplay ? TEXT("RecordedReplay") : TEXT("DeterministicUtility"));

	const FString CircuitStr = StrategySvc ? CircuitStateToString(StrategySvc->GetCircuitBreakerState()) : TEXT("Unknown");
	const int32 Failures = StrategySvc ? StrategySvc->GetConsecutiveFailures() : 0;
	const int32 CogCalls = StrategySvc ? StrategySvc->GetTotalLLMCallsThisSession() : 0;
	const FString ArbBreakerStr = Arbiter ? CircuitStateToString(Arbiter->GetCircuitBreakerState()) : TEXT("Unknown");
	const int32 ArbCalls = Arbiter ? Arbiter->GetTotalLLMCallsThisSession() : 0;
	const int32 ArbInFlight = Arbiter ? Arbiter->GetInFlightRequestCount() : 0;
	const int32 ArbFallback = Arbiter ? Arbiter->GetFallbackExecutionCount() : 0;
	const int32 CombinedBudget = CogCalls + ArbCalls;
	const int32 BudgetCap = UCWNPCStrategyService::GetSessionSoftBudgetCap(World);

	FString CrisisStr = TEXT("Inactive");
	if (Clock)
	{
		if (Clock->IsCrisisExpired())
		{
			CrisisStr = TEXT("EXPIRED (00:00)");
		}
		else if (Clock->IsCrisisActive())
		{
			const int32 RemSec = FMath::Max(0, FMath::CeilToInt(Clock->GetCrisisRemainingSeconds()));
			CrisisStr = FString::Printf(TEXT("%02d:%02d"), RemSec / 60, RemSec % 60);
		}
	}

	TArray<FString> SyncLines;
	SyncLines.Add(FString::Printf(
		TEXT("WorldSeqID:%lld | Mode:%s | Budget:%d/%d (A:%d B:%d) | CogBrk:%s(F:%d) | ArbBrk:%s(InF:%d FB:%d) | Crisis:%s"),
		SeqID, *ModeStr, CombinedBudget, BudgetCap, ArbCalls, CogCalls,
		*CircuitStr, Failures, *ArbBreakerStr, ArbInFlight, ArbFallback, *CrisisStr));

	// --- View A: Epistemic Diff & View D: BT / Package Execution ---
	TArray<FString> EpistemicLines;
	if (State)
	{
		TArray<FString> TruthPairs;
		for (const TPair<FName, FString>& Pair : State->GetWorldTruthMap())
		{
			TruthPairs.Add(FString::Printf(TEXT("%s=%s"), *Pair.Key.ToString(), *Pair.Value));
			if (TruthPairs.Num() >= 4)
			{
				break;
			}
		}
		EpistemicLines.Add(FString::Printf(TEXT("WorldTruth (Authoritative): %s"),
			TruthPairs.Num() > 0 ? *FString::Join(TruthPairs, TEXT("; ")) : TEXT("<none>")));
	}
	else
	{
		EpistemicLines.Add(TEXT("WorldTruth (Authoritative): <unavailable>"));
	}

	TArray<FString> ExecLines;
	TArray<ACWNPCCharacter*> FoundNPCs;
	if (const UCWSpatialRegistrySubsystem* Spatial = UCWSpatialRegistrySubsystem::Get(World))
	{
		Spatial->GetAllRegisteredNPCs(FoundNPCs, false);
		FoundNPCs.Sort([](const ACWNPCCharacter& A, const ACWNPCCharacter& B)
		{
			return A.NPCID.LexicalLess(B.NPCID);
		});
	}

	for (int32 i = 0; i < FoundNPCs.Num() && i < 6; ++i)
	{
		const ACWNPCCharacter* NPC = FoundNPCs[i];
		const FName NPCID = NPC->NPCID;
		const UCWNPCCognitiveComponent* Cog = NPC->GetCognitiveComponent();

		// Epistemic slice for this NPC
		FString BeliefSummary = TEXT("<empty>");
		if (State)
		{
			if (const FCWBeliefSlice* Slice = State->FindNPCBeliefSlice(NPCID))
			{
				TArray<FString> EntriesStr;
				for (const TPair<FName, FCWBeliefEntry>& KV : Slice->Entries)
				{
					EntriesStr.Add(FString::Printf(TEXT("%s=%s(%.2f)"), *KV.Key.ToString(), *KV.Value.Value, KV.Value.Confidence));
					if (EntriesStr.Num() >= 3)
					{
						break;
					}
				}
				if (EntriesStr.Num() > 0)
				{
					BeliefSummary = FString::Join(EntriesStr, TEXT(", "));
				}
			}
		}
		EpistemicLines.Add(FString::Printf(TEXT("  %s: %s"), *NPCID.ToString(), *BeliefSummary));

		if (Cog)
		{
			SyncLines.Add(FString::Printf(
				TEXT("  %s | Epoch=%d | InFlight=%s | Dirty=%s"),
				*NPCID.ToString(),
				Cog->GetCognitiveEpoch(),
				Cog->bHasInFlightRequest ? TEXT("YES") : TEXT("NO"),
				Cog->bHasPendingDirtyBeliefs ? TEXT("YES") : TEXT("NO")));

			const FString GoalName = UCWNPCCognitiveComponent::GoalToString(Cog->ActiveGoal);
			const FString BeatStr = TwoBeatStageToString(Cog->GetTwoBeatStage());
			const FString BriefPreview = Cog->GetValidGreetingBrief();
			ExecLines.Add(FString::Printf(
				TEXT("  %s -> %s (%s) [%s]%s"),
				*NPCID.ToString(),
				*GoalName,
				*Cog->ActiveGoalTargetID.ToString(),
				*BeatStr,
				BriefPreview.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" Brief:\"%s\""), *BriefPreview.Left(36))));
		}
	}

	if (ExecLines.Num() == 0)
	{
		ExecLines.Add(TEXT("  <no active NPCs with cognitive components>"));
	}

	// QuestWeb 动态分支与 Hook 关联摘要并入 View D
	TArray<FString> QuestLines;
	if (State)
	{
		TArray<FName> QuestIDs;
		State->GetQuestWebLedger().GetKeys(QuestIDs);
		QuestIDs.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
		for (int32 qi = 0; qi < QuestIDs.Num() && qi < 4; ++qi)
		{
			const FCWQuestRuntimeState& Q = State->GetQuestWebLedger().FindChecked(QuestIDs[qi]);
			int32 DynCount = 0;
			int32 CompCount = 0;
			int32 HookCount = 0;
			for (const FCWQuestObjectiveRecord& Obj : Q.Objectives)
			{
				if (Obj.bIsDynamic) { ++DynCount; }
				if (Obj.State == ECWQuestObjectiveState::Completed || Obj.State == ECWQuestObjectiveState::SkippedResolved) { ++CompCount; }
				HookCount += Obj.InteractionHooks.Num();
			}
			const FString LifeStr = (Q.Lifecycle == ECWQuestLifecycle::Resolved) ? TEXT("Resolved")
				: (Q.Lifecycle == ECWQuestLifecycle::Failed ? TEXT("Failed")
				: (Q.Lifecycle == ECWQuestLifecycle::Active ? TEXT("Active") : TEXT("Latent")));
			QuestLines.Add(FString::Printf(
				TEXT("  [Quest %s E%d %s] Obj:%d/%d | Dyn:%d | Hooks:%d"),
				*Q.QuestID.ToString(), Q.QuestEpoch, *LifeStr,
				CompCount, Q.Objectives.Num(), DynCount, HookCount));
		}
	}
	QuestWebSummary = QuestLines.Num() > 0 ? FString::Join(QuestLines, TEXT("\n")) : TEXT("  <no quests initialized>");

	TArray<FString> CombinedExecLines = QuestLines;
	CombinedExecLines.Append(ExecLines);

	SyncMonitorSummary = FString::Join(SyncLines, TEXT("\n"));
	EpistemicDiffSummary = FString::Join(EpistemicLines, TEXT("\n"));
	ExecutionStateSummary = FString::Join(CombinedExecLines, TEXT("\n"));

	// --- View C: Proposal, 4D-Gate & Triple-Gate Log ---
	CachedLogEntries.Reset();
	if (StrategySvc)
	{
		const TArray<FCWCognitiveTelemetryRecord>& History = StrategySvc->GetTelemetryHistory();
		const int32 StartIdx = FMath::Max(0, History.Num() - MaxVisibleLogRows);
		for (int32 i = History.Num() - 1; i >= StartIdx; --i)
		{
			CachedLogEntries.Add(History[i]);
		}
	}
	CachedArbiterEntries.Reset();
	if (Arbiter)
	{
		const TArray<FCWQuestArbiterTelemetryRecord>& ArbHistory = Arbiter->GetTelemetryHistory();
		const int32 StartIdx = FMath::Max(0, ArbHistory.Num() - MaxVisibleLogRows);
		for (int32 i = ArbHistory.Num() - 1; i >= StartIdx; --i)
		{
			CachedArbiterEntries.Add(ArbHistory[i]);
		}
	}
}

void UCWCausalTelemetryWidget::ApplyTextsToWidgets()
{
	if (SyncMonitorTextBlock)
	{
		SyncMonitorTextBlock->SetText(FText::FromString(SyncMonitorSummary));
	}
	if (EpistemicDiffTextBlock)
	{
		EpistemicDiffTextBlock->SetText(FText::FromString(EpistemicDiffSummary));
	}
	if (ExecutionStateTextBlock)
	{
		ExecutionStateTextBlock->SetText(FText::FromString(ExecutionStateSummary));
	}

	const int32 ArbRowsBudget = FMath::Min(CachedArbiterEntries.Num(), MaxVisibleLogRows / 2);
	int32 RowCursor = 0;
	for (int32 ai = 0; ai < ArbRowsBudget && RowCursor < PooledLogRowTexts.Num(); ++ai, ++RowCursor)
	{
		UTextBlock* RowTxt = PooledLogRowTexts[RowCursor];
		if (!RowTxt)
		{
			continue;
		}
		const FCWQuestArbiterTelemetryRecord& ARec = CachedArbiterEntries[ai];
		const FString CodeStr = UCWNPCCognitiveComponent::RejectReasonToCode(ARec.VerdictCode);
		const FString Line = FString::Printf(
			TEXT("[PipelineA #%lld E%d %dms] %s Dyn:%d Hook:%d %s[%s] %s"),
			ARec.SeqID,
			ARec.QuestEpoch,
			ARec.ElapsedMs,
			*ARec.QuestID.ToString(),
			ARec.DynamicObjectiveCount,
			ARec.HookCount,
			ARec.bUsedFallback ? TEXT("(Fallback) ") : TEXT(""),
			*CodeStr,
			*ARec.Summary.Left(64));
		RowTxt->SetText(FText::FromString(Line));
		RowTxt->SetColorAndOpacity(FSlateColor(GetVerdictColor(ARec.VerdictCode)));
		RowTxt->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}

	for (int32 i = 0; RowCursor < PooledLogRowTexts.Num(); ++i, ++RowCursor)
	{
		UTextBlock* RowTxt = PooledLogRowTexts[RowCursor];
		if (!RowTxt)
		{
			continue;
		}

		if (CachedLogEntries.IsValidIndex(i))
		{
			const FCWCognitiveTelemetryRecord& Rec = CachedLogEntries[i];
			const FString CodeStr = UCWNPCCognitiveComponent::RejectReasonToCode(Rec.VerdictCode);
			const FString GoalStr = UCWNPCCognitiveComponent::GoalToString(Rec.Goal);
			const FString Line = FString::Printf(
				TEXT("[PipelineB #%lld E%d %dms] %s -> %s(%s) [%s] %s"),
				Rec.SeqID,
				Rec.Epoch,
				Rec.ElapsedMs,
				*Rec.NPCID.ToString(),
				*GoalStr,
				*Rec.TargetID.ToString(),
				*CodeStr,
				*Rec.Summary.Left(68));

			RowTxt->SetText(FText::FromString(Line));
			RowTxt->SetColorAndOpacity(FSlateColor(GetVerdictColor(Rec.VerdictCode)));
			RowTxt->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
		else if (RowCursor == 0 && CachedLogEntries.Num() == 0 && CachedArbiterEntries.Num() == 0)
		{
			RowTxt->SetText(FText::FromString(TEXT("  <no Pipeline A / B proposals recorded yet>")));
			RowTxt->SetColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.60f, 0.68f, 1.0f)));
			RowTxt->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
		else
		{
			RowTxt->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

FLinearColor UCWCausalTelemetryWidget::GetVerdictColor(ECWCognitiveRejectReason VerdictCode)
{
	switch (VerdictCode)
	{
	case ECWCognitiveRejectReason::Approved:
		return FLinearColor(0.32f, 0.92f, 0.46f, 1.0f);
	case ECWCognitiveRejectReason::StaleEpochDropped:
	case ECWCognitiveRejectReason::StaleWorldDrift:
		return FLinearColor(0.96f, 0.72f, 0.24f, 1.0f);
	case ECWCognitiveRejectReason::EpistemicLeak:
	case ECWCognitiveRejectReason::EpistemicUnanchored:
	case ECWCognitiveRejectReason::HardInvariantViolation:
	case ECWCognitiveRejectReason::ForbiddenNodeViolation:
	case ECWCognitiveRejectReason::HookUnreachable:
	case ECWCognitiveRejectReason::HardGateUnauthorized:
	case ECWCognitiveRejectReason::HardGateTargetInvalid:
	case ECWCognitiveRejectReason::WhitelistViolation:
	case ECWCognitiveRejectReason::SchemaInvalid:
		return FLinearColor(0.98f, 0.34f, 0.34f, 1.0f);
	case ECWCognitiveRejectReason::SanitizerFallback:
	case ECWCognitiveRejectReason::TimeoutFallback:
	case ECWCognitiveRejectReason::CircuitBreakerFallback:
		return FLinearColor(0.38f, 0.84f, 0.96f, 1.0f);
	default:
		return FLinearColor(0.82f, 0.84f, 0.88f, 1.0f);
	}
}

FString UCWCausalTelemetryWidget::CircuitStateToString(ECWCircuitBreakerState State)
{
	switch (State)
	{
	case ECWCircuitBreakerState::Closed:   return TEXT("Closed");
	case ECWCircuitBreakerState::Open:     return TEXT("Open");
	case ECWCircuitBreakerState::HalfOpen: return TEXT("HalfOpen");
	default:                               return TEXT("Unknown");
	}
}

FString UCWCausalTelemetryWidget::TwoBeatStageToString(ECWTwoBeatStage Stage)
{
	switch (Stage)
	{
	case ECWTwoBeatStage::Idle:           return TEXT("Idle");
	case ECWTwoBeatStage::Beat1Staging:   return TEXT("Beat1");
	case ECWTwoBeatStage::Beat2Resolving: return TEXT("Beat2");
	default:                              return TEXT("Idle");
	}
}
