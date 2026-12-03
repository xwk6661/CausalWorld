// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWCausalTelemetryWidget.h"

#include "AI/CWCognitiveScheduler.h"
#include "AI/CWNPCCognitiveComponent.h"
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
	HeaderTextBlock->SetText(FText::FromString(TEXT("CAUSAL WORLD v3.0 TELEMETRY [F8 / cw.Telemetry.Toggle]  (0-Tick Retained)")));
	if (UVerticalBoxSlot* HSlot = MainVBox->AddChildToVerticalBox(HeaderTextBlock))
	{
		HSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
	}

	AddSectionHeader(TEXT("SecAsyncHeader"), TEXT("[1] ASYNC & SYNC MONITOR"));
	SyncMonitorTextBlock = MakeText(TEXT("SyncMonitorText"), 10, FLinearColor(0.84f, 0.90f, 0.98f, 1.0f));
	MainVBox->AddChildToVerticalBox(SyncMonitorTextBlock);

	AddSectionHeader(TEXT("SecEpistemicHeader"), TEXT("[2] EPISTEMIC DIFF (WorldTruth vs IsolatedNPCBeliefs)"));
	EpistemicDiffTextBlock = MakeText(TEXT("EpistemicDiffText"), 10, FLinearColor(0.76f, 0.92f, 0.86f, 1.0f));
	MainVBox->AddChildToVerticalBox(EpistemicDiffTextBlock);

	AddSectionHeader(TEXT("SecExecHeader"), TEXT("[3] BT / TWO-BEAT PACKAGE EXECUTION"));
	ExecutionStateTextBlock = MakeText(TEXT("ExecutionStateText"), 10, FLinearColor(0.90f, 0.86f, 0.72f, 1.0f));
	MainVBox->AddChildToVerticalBox(ExecutionStateTextBlock);

	AddSectionHeader(TEXT("SecLogHeader"), TEXT("[4] PROPOSAL & TRIPLE-GATE LOG"));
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
		if (UCWCognitiveScheduler* Scheduler = World->GetSubsystem<UCWCognitiveScheduler>())
		{
			Scheduler->OnTelemetryUpdated.AddDynamic(this, &UCWCausalTelemetryWidget::HandleCognitiveTelemetryUpdated);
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
		if (UCWCognitiveScheduler* Scheduler = World->GetSubsystem<UCWCognitiveScheduler>())
		{
			Scheduler->OnTelemetryUpdated.RemoveDynamic(this, &UCWCausalTelemetryWidget::HandleCognitiveTelemetryUpdated);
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
	UCWCognitiveScheduler* Scheduler = World ? World->GetSubsystem<UCWCognitiveScheduler>() : nullptr;
	UCWWorldClockSubsystem* Clock = World ? World->GetSubsystem<UCWWorldClockSubsystem>() : nullptr;

	// --- View B: Async & Sync Monitor ---
	const int64 SeqID = State ? State->GetCurrentSeqID() : 0;
	const ECWCognitiveMode CogMode = UCWCognitiveScheduler::GetCognitiveMode();
	const FString ModeStr = (CogMode == ECWCognitiveMode::LiveLLM)
		? TEXT("LiveLLM")
		: (CogMode == ECWCognitiveMode::RecordedReplay ? TEXT("RecordedReplay") : TEXT("DeterministicUtility"));

	const FString CircuitStr = Scheduler ? CircuitStateToString(Scheduler->GetCircuitBreakerState()) : TEXT("Unknown");
	const int32 Failures = Scheduler ? Scheduler->GetConsecutiveFailures() : 0;
	const int32 TotalCalls = Scheduler ? Scheduler->GetTotalLLMCallsThisSession() : 0;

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
		TEXT("WorldSeqID: %lld | Mode: %s | Breaker: %s (Fail:%d) | LLMCalls: %d | Crisis: %s"),
		SeqID, *ModeStr, *CircuitStr, Failures, TotalCalls, *CrisisStr));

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
	if (World)
	{
		for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
		{
			if (ACWNPCCharacter* NPC = *It)
			{
				FoundNPCs.Add(NPC);
			}
		}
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

	SyncMonitorSummary = FString::Join(SyncLines, TEXT("\n"));
	EpistemicDiffSummary = FString::Join(EpistemicLines, TEXT("\n"));
	ExecutionStateSummary = FString::Join(ExecLines, TEXT("\n"));

	// --- View C: Proposal & Gate Log ---
	CachedLogEntries.Reset();
	if (Scheduler)
	{
		const TArray<FCWCognitiveTelemetryRecord>& History = Scheduler->GetTelemetryHistory();
		const int32 StartIdx = FMath::Max(0, History.Num() - MaxVisibleLogRows);
		for (int32 i = History.Num() - 1; i >= StartIdx; --i)
		{
			CachedLogEntries.Add(History[i]);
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

	for (int32 i = 0; i < PooledLogRowTexts.Num(); ++i)
	{
		UTextBlock* RowTxt = PooledLogRowTexts[i];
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
				TEXT("[#%lld E%d %dms] %s -> %s(%s) [%s] %s"),
				Rec.SeqID,
				Rec.Epoch,
				Rec.ElapsedMs,
				*Rec.NPCID.ToString(),
				*GoalStr,
				*Rec.TargetID.ToString(),
				*CodeStr,
				*Rec.Summary.Left(72));

			RowTxt->SetText(FText::FromString(Line));
			RowTxt->SetColorAndOpacity(FSlateColor(GetVerdictColor(Rec.VerdictCode)));
			RowTxt->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
		else if (i == 0 && CachedLogEntries.Num() == 0)
		{
			RowTxt->SetText(FText::FromString(TEXT("  <no cognitive proposals recorded yet>")));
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
