// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/CWCausalTelemetryViewModel.h"
#include "UI/CWUserWidget.h"
#include "CWCausalTelemetryWidget.generated.h"

class UCWCausalTelemetryController;
class UInvalidationBox;
class UTextBlock;
class UVerticalBox;

/**
 * @class UCWCausalTelemetryWidget
 * @brief v3.0 实时因果遥测诊断面板 (F8 / cw.Telemetry.Toggle)
 *
 * 性能与架构契约：
 * 1. 纯事件驱动（0-Tick，严禁覆写 NativeTick 轮询全量 WorldState）；
 * 2. 根节点包裹 UInvalidationBox 并开启缓存，仅在离散世界事件与遥测委托到达时局部失效重绘；
 * 3. 所有 UI 结构与 10 条诊断文本行均由设计器资产 WBP_CWCausalTelemetry 承载，
 *    C++ 只负责绑定 ViewModel、切换文本/可见性与失效缓存，不再在运行时拼控件：
 *    - View A: Epistemic Diff (WorldTruth vs Per-NPC IsolatedNPCBeliefs)
 *    - View B: Async & Sync Monitor (SeqID, Epoch, InFlight, CircuitBreaker, CrisisTimer)
 *    - View C: Proposal & Gate Log ([APPROVED], [STALE_EPOCH_DROPPED], [REJECT_EPISTEMIC_LEAK] 等颜色标签)
 *    - View D: BT & Two-Beat Package Execution (ActiveGoal, TargetID, TwoBeatStage, GreetingBrief)
 */
UCLASS(BlueprintType, Blueprintable)
class THECOVERTWEB_API UCWCausalTelemetryWidget : public UCWUserWidget
{
	GENERATED_BODY()

public:
	UCWCausalTelemetryWidget(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(BlueprintReadWrite, meta = (BindWidgetOptional), Category = "CW|Optimization")
	TObjectPtr<UInvalidationBox> RootInvalidationBox;

	UFUNCTION(BlueprintCallable, Category = "CW|Optimization")
	void InvalidateUIRetainedCache();

	UFUNCTION(BlueprintCallable, Category = "CW|Telemetry")
	void RefreshAllData();

	UFUNCTION(BlueprintPure, Category = "CW|Telemetry")
	bool HasRootInvalidationBox() const { return RootInvalidationBox != nullptr; }

	UFUNCTION(BlueprintPure, Category = "CW|Telemetry")
	bool IsEventDrivenBound() const;

	UFUNCTION(BlueprintPure, Category = "CW|Telemetry")
	int32 GetEventRefreshCount() const { return EventRefreshCount; }

	UFUNCTION(BlueprintPure, Category = "CW|Telemetry")
	int32 GetInvalidatedCacheCount() const { return InvalidatedCacheCount; }

	UFUNCTION(BlueprintPure, Category = "CW|Telemetry")
	const FString& GetSyncMonitorSummary() const { return CurrentViewModel.SyncMonitorSummary; }

	UFUNCTION(BlueprintPure, Category = "CW|Telemetry")
	const FString& GetEpistemicDiffSummary() const { return CurrentViewModel.EpistemicDiffSummary; }

	UFUNCTION(BlueprintPure, Category = "CW|Telemetry")
	const FString& GetExecutionStateSummary() const { return CurrentViewModel.ExecutionStateSummary; }

	UFUNCTION(BlueprintPure, Category = "CW|Telemetry")
	const FString& GetQuestWebSummary() const { return CurrentViewModel.QuestWebSummary; }

	UFUNCTION(BlueprintPure, Category = "CW|Telemetry")
	int32 GetCachedProposalCount() const { return CurrentViewModel.CachedProposalCount; }

	/** @brief 独立于 OnModalOpened/Closed，供非阻塞叠加层切换显示/绑定事件 */
	void ActivateTelemetryOverlay();
	void DeactivateTelemetryOverlay();
	void ApplyViewModel(const FCWCausalTelemetryViewModel& ViewModel);

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void OnModalOpened() override;
	virtual void OnModalClosed() override;

protected:
	UPROPERTY(Transient, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> HeaderTextBlock;

	UPROPERTY(Transient, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SyncMonitorTextBlock;

	UPROPERTY(Transient, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> EpistemicDiffTextBlock;

	UPROPERTY(Transient, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ExecutionStateTextBlock;

	UPROPERTY(Transient, meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> LogRowsContainer;

private:
	void EnsureController();
	void CollectDesignerLogRows();

	UPROPERTY(Transient)
	TObjectPtr<UCWCausalTelemetryController> Controller = nullptr;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> PooledLogRowTexts;

	static constexpr int32 MaxVisibleLogRows = 10;

	FCWCausalTelemetryViewModel CurrentViewModel;
	int32 EventRefreshCount = 0;
	int32 InvalidatedCacheCount = 0;
};
