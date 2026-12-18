#include "UI/CWCausalTelemetryWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/InvalidationBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "UI/CWCausalTelemetryController.h"

namespace
{
	UTextBlock* MakeTelemetryText(
		UWidgetTree* WidgetTree,
		const TCHAR* Name,
		int32 FontSize,
		const FLinearColor& Color)
	{
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(
			UTextBlock::StaticClass(), Name);
		FSlateFontInfo FontInfo = Text->GetFont();
		FontInfo.Size = FontSize;
		Text->SetFont(FontInfo);
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetAutoWrapText(true);
		Text->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		return Text;
	}
}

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
		CollectPreplacedLogRows();
		return;
	}

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("TelemetryRootCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = RootCanvas;

	RootInvalidationBox = WidgetTree->ConstructWidget<UInvalidationBox>(
		UInvalidationBox::StaticClass(), TEXT("RootInvalidationBox"));
	RootInvalidationBox->SetCanCache(true);
	RootInvalidationBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	UCanvasPanelSlot* InvalSlot = RootCanvas->AddChildToCanvas(RootInvalidationBox);
	if (InvalSlot)
	{
		InvalSlot->SetAnchors(FAnchors(1.0f, 0.0f, 1.0f, 1.0f));
		InvalSlot->SetAlignment(FVector2D(1.0f, 0.0f));
		InvalSlot->SetOffsets(FMargin(-16.0f, 76.0f, 560.0f, 28.0f));
	}

	UBorder* PanelBorder = WidgetTree->ConstructWidget<UBorder>(
		UBorder::StaticClass(), TEXT("TelemetryPanelBorder"));
	PanelBorder->SetBrushColor(FLinearColor(0.025f, 0.032f, 0.055f, 0.88f));
	PanelBorder->SetPadding(FMargin(14.0f, 12.0f));
	PanelBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	RootInvalidationBox->SetContent(PanelBorder);

	UVerticalBox* MainVBox = WidgetTree->ConstructWidget<UVerticalBox>(
		UVerticalBox::StaticClass(), TEXT("TelemetryMainVBox"));
	MainVBox->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	PanelBorder->SetContent(MainVBox);

	auto AddSectionHeader = [&](const TCHAR* WidgetName, const FString& Title)
	{
		UTextBlock* SectionTitle = MakeTelemetryText(
			WidgetTree, WidgetName, 11, FLinearColor(0.92f, 0.76f, 0.32f, 1.0f));
		SectionTitle->SetText(FText::FromString(Title));
		if (UVerticalBoxSlot* BoxSlot = MainVBox->AddChildToVerticalBox(SectionTitle))
		{
			BoxSlot->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 2.0f));
		}
	};

	HeaderTextBlock = MakeTelemetryText(
		WidgetTree, TEXT("TelemetryHeader"), 12, FLinearColor(0.98f, 0.88f, 0.48f, 1.0f));
	HeaderTextBlock->SetText(FText::FromString(
		TEXT("CAUSAL WORLD v4.1 R2 TELEMETRY [F8 / cw.Telemetry.Toggle]  (0-Tick Retained)")));
	if (UVerticalBoxSlot* HeaderSlot = MainVBox->AddChildToVerticalBox(HeaderTextBlock))
	{
		HeaderSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
	}

	AddSectionHeader(TEXT("SecAsyncHeader"), TEXT("[1] ASYNC PIPELINES (A+B), 4D GATE & BUDGET MONITOR"));
	SyncMonitorTextBlock = MakeTelemetryText(
		WidgetTree, TEXT("SyncMonitorText"), 10, FLinearColor(0.84f, 0.90f, 0.98f, 1.0f));
	MainVBox->AddChildToVerticalBox(SyncMonitorTextBlock);

	AddSectionHeader(TEXT("SecEpistemicHeader"), TEXT("[2] EPISTEMIC DIFF (WorldTruth vs IsolatedNPCBeliefs)"));
	EpistemicDiffTextBlock = MakeTelemetryText(
		WidgetTree, TEXT("EpistemicDiffText"), 10, FLinearColor(0.76f, 0.92f, 0.86f, 1.0f));
	MainVBox->AddChildToVerticalBox(EpistemicDiffTextBlock);

	AddSectionHeader(TEXT("SecExecHeader"), TEXT("[3] QUESTWEB GRAPH, DYNAMIC BRANCHES & NPC EXECUTION"));
	ExecutionStateTextBlock = MakeTelemetryText(
		WidgetTree, TEXT("ExecutionStateText"), 10, FLinearColor(0.90f, 0.86f, 0.72f, 1.0f));
	MainVBox->AddChildToVerticalBox(ExecutionStateTextBlock);

	AddSectionHeader(TEXT("SecLogHeader"), TEXT("[4] PROPOSAL, 4D-GATE & TRIPLE-GATE VERDICT LOG"));
	UScrollBox* LogScroll = WidgetTree->ConstructWidget<UScrollBox>(
		UScrollBox::StaticClass(), TEXT("ProposalLogScrollBox"));
	LogScroll->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UVerticalBoxSlot* ScrollSlot = MainVBox->AddChildToVerticalBox(LogScroll))
	{
		ScrollSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		ScrollSlot->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));
	}

	LogRowsContainer = WidgetTree->ConstructWidget<UVerticalBox>(
		UVerticalBox::StaticClass(), TEXT("LogRowsContainer"));
	LogRowsContainer->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	LogScroll->AddChild(LogRowsContainer);

	PooledLogRowTexts.Reset();
	for (int32 i = 0; i < MaxVisibleLogRows; ++i)
	{
		const FString RowName = FString::Printf(TEXT("TelemetryLogRow_%d"), i);
		UTextBlock* RowText = MakeTelemetryText(
			WidgetTree, *RowName, 9, FLinearColor(0.75f, 0.80f, 0.86f, 1.0f));
		RowText->SetVisibility(ESlateVisibility::Collapsed);
		if (UVerticalBoxSlot* RowSlot = LogRowsContainer->AddChildToVerticalBox(RowText))
		{
			RowSlot->SetPadding(FMargin(0.0f, 1.5f, 0.0f, 1.5f));
		}
		PooledLogRowTexts.Add(RowText);
	}

	bProgrammaticTreeBuilt = true;
}

void UCWCausalTelemetryWidget::CollectPreplacedLogRows()
{
	if (!LogRowsContainer || PooledLogRowTexts.Num() > 0)
	{
		return;
	}
	for (UWidget* Child : LogRowsContainer->GetAllChildren())
	{
		if (UTextBlock* RowText = Cast<UTextBlock>(Child))
		{
			PooledLogRowTexts.Add(RowText);
		}
	}
}

void UCWCausalTelemetryWidget::EnsureController()
{
	if (!Controller)
	{
		Controller = NewObject<UCWCausalTelemetryController>(this);
		Controller->Initialize(this);
	}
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
	CollectPreplacedLogRows();
	EnsureController();
	Controller->Activate();
}

void UCWCausalTelemetryWidget::NativeDestruct()
{
	if (Controller)
	{
		Controller->Deactivate();
	}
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
	EnsureController();
	Controller->Activate();
}

void UCWCausalTelemetryWidget::DeactivateTelemetryOverlay()
{
	if (Controller)
	{
		Controller->Deactivate();
	}
}

void UCWCausalTelemetryWidget::RefreshAllData()
{
	EnsureController();
	Controller->Refresh();
}

bool UCWCausalTelemetryWidget::IsEventDrivenBound() const
{
	return Controller && Controller->IsEventDrivenBound();
}

void UCWCausalTelemetryWidget::ApplyViewModel(const FCWCausalTelemetryViewModel& ViewModel)
{
	++EventRefreshCount;
	CurrentViewModel = ViewModel;
	if (SyncMonitorTextBlock)
	{
		SyncMonitorTextBlock->SetText(FText::FromString(ViewModel.SyncMonitorSummary));
	}
	if (EpistemicDiffTextBlock)
	{
		EpistemicDiffTextBlock->SetText(FText::FromString(ViewModel.EpistemicDiffSummary));
	}
	if (ExecutionStateTextBlock)
	{
		ExecutionStateTextBlock->SetText(FText::FromString(ViewModel.ExecutionStateSummary));
	}

	for (int32 RowIndex = 0; RowIndex < PooledLogRowTexts.Num(); ++RowIndex)
	{
		UTextBlock* RowText = PooledLogRowTexts[RowIndex];
		if (!RowText)
		{
			continue;
		}
		const FCWCausalTelemetryLogRowViewModel* RowModel =
			ViewModel.LogRows.IsValidIndex(RowIndex) ? &ViewModel.LogRows[RowIndex] : nullptr;
		if (!RowModel || !RowModel->bVisible)
		{
			RowText->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		RowText->SetText(RowModel->Text);
		RowText->SetColorAndOpacity(FSlateColor(RowModel->TextColor));
		RowText->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	InvalidateUIRetainedCache();
}
