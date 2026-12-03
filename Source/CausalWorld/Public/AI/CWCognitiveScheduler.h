// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AI/CWCognitiveTypes.h"
#include "Core/CWTypes.h"
#include "CWCognitiveScheduler.generated.h"

class UCWWorldSimulation;
class UCWWorldState;
class ACWNPCCharacter;
class UCWNPCCognitiveComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCognitiveTelemetryUpdated, const FCWCognitiveTelemetryRecord&, LatestRecord);

/**
 * @class UCWCognitiveScheduler
 * @brief v3.0 事件驱动异步 NPC 认知规划调度中枢
 *
 * 职责：
 * 1. 订阅 UCWWorldSimulation::OnWorldEventEmitted 与感知传播/玩家动作事件；
 * 2. 计算 Salience 显著性并执行防行为震荡三道锁（8s 冷却、承诺期迟滞、单局预算）；
 * 3. 构建严格零上帝视角的 FCWCognitiveSnapshot（仅含目标 NPC 的 IsolatedNPCBeliefs）；
 * 4. 调度 Per-NPC Single-Flight 异步规划请求（3.5s 硬超时 + 全局熔断器 + 0ms 效用规则兜底）；
 * 5. 在 GameThread 执行三步时序仲裁（Epoch 检验 -> SeqID 增量漂移重验 -> L1/L2/L3 门禁提交）；
 * 6. 驱动两拍演出与动态行为包注入，并向 CWCausalTelemetryWidget 推送实时遥测记录。
 */
UCLASS()
class CAUSALWORLD_API UCWCognitiveScheduler : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** @brief 显式绑定单写者仿真总线（幂等安全） */
	UFUNCTION(BlueprintCallable, Category = "CW|Cognitive")
	void BindToWorldSimulation(UCWWorldSimulation* Simulation);

	/** @brief 评估世界事件的基础显著性分值 (0.0 ~ 1.0) */
	UFUNCTION(BlueprintPure, Category = "CW|Cognitive")
	static float EvaluateEventSalience(const FCWWorldEvent& Event);

	/** @brief 玩家主动出示物证或口头指证/告知线索 -> 写入局部信念并触发高显著性异步规划 */
	UFUNCTION(BlueprintCallable, Category = "CW|Cognitive")
	bool NotifyPlayerClaimOrEvidence(
		FName TargetNPCID,
		FName ClaimKey,
		const FString& ClaimValue,
		float Confidence = 0.75f,
		FName EvidenceItemID = NAME_None,
		const FString& EventDesc = TEXT(""));

	/** @brief 知识传播或目击触发器调用：为特定 NPC 请求事件驱动重规划 */
	UFUNCTION(BlueprintCallable, Category = "CW|Cognitive")
	bool RequestReplanForNPC(
		ACWNPCCharacter* NPC,
		float SalienceScore,
		const FString& EventDesc,
		bool bEmergencyInterrupt = false);

	/** @brief 两拍搜查落地时（Beat 2）：按 WorldTruth 核查目标并触发二次认知推演 */
	void NotifyTwoBeatInspectionSettled(ACWNPCCharacter* ActingNPC, FName TargetID, bool bAnomalyFound, const FString& DiscoverySummary);

	/** @brief 构建单个 NPC 严格隔离的认知快照（Zero Omniscience） */
	FCWCognitiveSnapshot BuildNPCSnapshot(const ACWNPCCharacter* NPC, const FString& TriggerReason) const;

	/** @brief 确定性 Utility/规则兜底规划器（0 AI 依赖 / 熔断降级 / 离线可玩） */
	static FCWCognitiveProposal EvaluateDeterministicUtilityPlan(const FCWCognitiveSnapshot& Snapshot);

	/** @brief Flat Rule DB 兜底短句（0ms 即时反应与 L3 清洗失败兜底） */
	static FString ResolveFallbackReactionLine(FName NPCID, ECWCognitiveGoal Goal, FName TargetID);

	/** @brief 供无头测试/故障注入使用的三步时序与门禁仲裁入口 */
	FCWCognitiveVerdict SimulateAsyncProposalResponseForTest(
		FName NPCID,
		const FGuid& RequestId,
		uint32 CapturedEpoch,
		int64 CapturedSeqID,
		const FCWCognitiveSnapshot& Snapshot,
		const FString& RawJson,
		bool bSimulateNetworkOrTimeoutFailure = false,
		int32 SimulatedElapsedMs = 450);

	/** @brief 读取当前运行时认知模式 (cw.Cognitive.Mode) */
	UFUNCTION(BlueprintPure, Category = "CW|Cognitive")
	static ECWCognitiveMode GetCognitiveMode();

	UFUNCTION(BlueprintPure, Category = "CW|Cognitive")
	ECWCircuitBreakerState GetCircuitBreakerState() const;

	UFUNCTION(BlueprintPure, Category = "CW|Cognitive")
	int32 GetConsecutiveFailures() const { return ConsecutiveFailures; }

	UFUNCTION(BlueprintPure, Category = "CW|Cognitive")
	int32 GetTotalLLMCallsThisSession() const { return TotalLLMCallsThisSession; }

	const TArray<FCWCognitiveTelemetryRecord>& GetTelemetryHistory() const { return TelemetryHistory; }

	void ResetCircuitBreakerForTest();

	/** @brief 遥测更新委托（供 CWCausalTelemetryWidget 事件驱动刷新，0-Tick 轮询） */
	UPROPERTY(BlueprintAssignable, Category = "CW|Cognitive|Telemetry")
	FOnCognitiveTelemetryUpdated OnTelemetryUpdated;

protected:
	UFUNCTION()
	void HandleWorldEventEmitted(const FCWWorldEvent& EmittedEvent);

private:
	UPROPERTY()
	TWeakObjectPtr<UCWWorldSimulation> BoundSimulation;

	/** 全局熔断器状态 */
	ECWCircuitBreakerState CircuitState = ECWCircuitBreakerState::Closed;
	int32 ConsecutiveFailures = 0;
	double CircuitOpenedWorldTime = -1000.0;
	int32 TotalLLMCallsThisSession = 0;

	/** 录制回放缓存：NPCID:TriggerKey -> RawJSON */
	TMap<FString, FString> RecordedReplayCache;

	/** 遥测流水记录（保留最近 64 条） */
	TArray<FCWCognitiveTelemetryRecord> TelemetryHistory;

	/** 防止认知原子提交发射事件造成重入死循环 */
	bool bSuppressEventReentrancy = false;

	/** 三步时序仲裁 + 门禁校验 + 原子提交 */
	FCWCognitiveVerdict ProcessProposalResponse(
		ACWNPCCharacter* NPC,
		const FGuid& ReqId,
		uint32 CapturedEpoch,
		int64 CapturedSeqID,
		const FCWCognitiveSnapshot& Snapshot,
		bool bHttpOk,
		int32 ElapsedMs,
		const FString& RawJson,
		bool bAllowFallbackOnReject = true);

	/** 检查 (SnapshotSeqID, CurrentSeqID] 区间事件是否令提案失效 (STALE_WORLD_DRIFT) */
	bool CheckWorldDriftInvalidation(
		const UCWWorldState* State,
		const FCWCognitiveProposal& Proposal,
		int64 SnapshotSeqID,
		FString& OutDriftReason) const;

	/** 将通过校验的提案原子提交至 WorldSimulation / NPCCognitiveComponent / AIController */
	void CommitApprovedVerdict(ACWNPCCharacter* NPC, const FCWCognitiveVerdict& Verdict);

	/** 熔断器状态流转 */
	void RecordLLMSuccess();
	void RecordLLMFailure(double NowTime);
	bool IsCircuitOpenForNewRequests(double NowTime);

	/** 推送遥测并广播委托 */
	void EmitTelemetryRecord(
		FName NPCID,
		int32 Epoch,
		int32 ElapsedMs,
		ECWCognitiveGoal Goal,
		FName TargetID,
		ECWCognitiveRejectReason VerdictCode,
		const FString& RawJson,
		const FString& Summary);

	ACWNPCCharacter* FindNPCByID(FName TargetNPCID) const;
};
