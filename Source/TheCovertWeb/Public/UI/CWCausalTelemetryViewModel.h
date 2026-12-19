#pragma once

#include "CoreMinimal.h"
#include "CWCausalTelemetryViewModel.generated.h"

USTRUCT(BlueprintType)
struct FCWCausalTelemetryLogRowViewModel
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Telemetry")
	bool bVisible = false;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Telemetry")
	FText Text;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Telemetry")
	FLinearColor TextColor = FLinearColor::White;
};

USTRUCT(BlueprintType)
struct FCWCausalTelemetryViewModel
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Telemetry")
	FString SyncMonitorSummary;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Telemetry")
	FString EpistemicDiffSummary;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Telemetry")
	FString ExecutionStateSummary;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Telemetry")
	FString QuestWebSummary;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Telemetry")
	TArray<FCWCausalTelemetryLogRowViewModel> LogRows;

	UPROPERTY(BlueprintReadOnly, Category = "CW|UI|Telemetry")
	int32 CachedProposalCount = 0;
};
