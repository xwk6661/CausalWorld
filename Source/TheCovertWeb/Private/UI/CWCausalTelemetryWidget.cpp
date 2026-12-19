#include "UI/CWCausalTelemetryWidget.h"

#include "Components/InvalidationBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "UI/CWCausalTelemetryController.h"

UCWCausalTelemetryWidget::UCWCausalTelemetryWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UCWCausalTelemetryWidget::CollectDesignerLogRows()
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
			if (PooledLogRowTexts.Num() >= MaxVisibleLogRows)
			{
				break;
			}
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
	CollectDesignerLogRows();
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
