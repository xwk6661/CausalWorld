// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Simulation/CWWorldState.h"
#include "CWCognitiveTypes.generated.h"

/**
 * @enum ECWCognitiveGoal
 * @brief v3.0 封闭动作原语集 (Closed Action Primitive Vocabulary)
 * LLM 绝不输出自由动作，只能从此枚举中选择 1 个主目标。
 */
UENUM(BlueprintType)
enum class ECWCognitiveGoal : uint8
{
	MaintainRoutine      UMETA(DisplayName = "MaintainRoutine"),
	InspectTarget        UMETA(DisplayName = "InspectTarget"),
	ConfrontNPC          UMETA(DisplayName = "ConfrontNPC"),
	ReportToAuthority    UMETA(DisplayName = "ReportToAuthority"),
	LockOrGuardZone      UMETA(DisplayName = "LockOrGuardZone"),
	RevokeTrustAndAlert  UMETA(DisplayName = "RevokeTrustAndAlert"),
	EngageHostile        UMETA(DisplayName = "EngageHostile")
};

/**
 * @enum ECWCognitiveMode
 * @brief cw.Cognitive.Mode 运行模式 (0=LiveLLM, 1=DeterministicUtility, 2=RecordedReplay)
 */
UENUM(BlueprintType)
enum class ECWCognitiveMode : uint8
{
	LiveLLM              UMETA(DisplayName = "LiveLLM"),
	DeterministicUtility UMETA(DisplayName = "DeterministicUtility"),
	RecordedReplay       UMETA(DisplayName = "RecordedReplay")
};

/**
 * @enum ECWCircuitBreakerState
 * @brief 全局异步 LLM 熔断器状态
 */
UENUM(BlueprintType)
enum class ECWCircuitBreakerState : uint8
{
	Closed   UMETA(DisplayName = "Closed"),
	Open     UMETA(DisplayName = "Open"),
	HalfOpen UMETA(DisplayName = "HalfOpen")
};

/**
 * @enum ECWTwoBeatStage
 * @brief 两拍演出阶段
 */
UENUM(BlueprintType)
enum class ECWTwoBeatStage : uint8
{
	Idle           UMETA(DisplayName = "Idle"),
	Beat1Staging   UMETA(DisplayName = "Beat1Staging"),
	Beat2Resolving UMETA(DisplayName = "Beat2Resolving")
};

/**
 * @enum ECWCognitiveRejectReason
 * @brief 三层门禁与时序一致性仲裁结果码（供 Telemetry 看板高亮显示）
 */
UENUM(BlueprintType)
enum class ECWCognitiveRejectReason : uint8
{
	Approved               UMETA(DisplayName = "APPROVED"),
	StaleEpochDropped      UMETA(DisplayName = "STALE_EPOCH_DROPPED"),
	StaleWorldDrift        UMETA(DisplayName = "STALE_WORLD_DRIFT"),
	SchemaInvalid          UMETA(DisplayName = "REJECT_SCHEMA_INVALID"),
	WhitelistViolation     UMETA(DisplayName = "REJECT_WHITELIST_VIOLATION"),
	HardGateUnauthorized   UMETA(DisplayName = "REJECT_HARD_GATE_UNAUTHORIZED"),
	HardGateTargetInvalid  UMETA(DisplayName = "REJECT_HARD_GATE_TARGET_INVALID"),
	EpistemicLeak          UMETA(DisplayName = "REJECT_EPISTEMIC_LEAK"),
	SanitizerFallback      UMETA(DisplayName = "SANITIZER_FALLBACK"),
	TimeoutFallback        UMETA(DisplayName = "TIMEOUT_FALLBACK"),
	CircuitBreakerFallback UMETA(DisplayName = "CIRCUIT_BREAKER_FALLBACK")
};

/**
 * @struct FCWBeliefUpdateProposal
 * @brief 认知提案附带的局部信念更新条目
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWBeliefUpdateProposal
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	FName Key = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	FString Value;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	float Confidence = 0.8f;
};

/**
 * @struct FCWRelationDeltaProposal
 * @brief 认知提案附带的关系矩阵变更条目（门禁强制钳位至 [-40, +40]）
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWRelationDeltaProposal
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	FName TargetID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	int32 Delta = 0;
};

/**
 * @struct FCWCognitiveProposal
 * @brief LLM 认知规划器输出的结构化不可信提案 (Proposal != Execution)
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWCognitiveProposal
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	ECWCognitiveGoal Goal = ECWCognitiveGoal::MaintainRoutine;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	FName TargetID = FName(TEXT("None"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	FName EvidenceTag = FName(TEXT("None"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	TArray<FCWBeliefUpdateProposal> BeliefUpdates;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	TArray<FCWRelationDeltaProposal> RelationDeltas;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	FString BarkLine;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	FString GreetingBrief;
};

/**
 * @struct FCWCognitiveSnapshot
 * @brief 严格去场景硬编码、零上帝视角的单个 NPC 局部认知输入快照
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWCognitiveSnapshot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	FName NPCID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	TArray<FString> PersonalityTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	TArray<FString> Capabilities;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	FString CoreObjective;

	/** 仅包含该 NPC 自身已知的局部认知切片 (<= 8 条)，绝不含 WorldTruth */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	TArray<FCWBeliefEntry> LocalBeliefs;

	/** 最近经历的 <= 3 条高显著性事件 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	TArray<FString> RecentEvents;

	/** 该 NPC 对在场角色的关系值 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	TMap<FName, int32> Relations;

	/** 当前合法动作原语白名单 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	TArray<ECWCognitiveGoal> AllowedGoals;

	/** 当前在场合法目标实体白名单 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	TArray<FName> AllowedTargets;

	/** 发起请求时锁定的 NPC 认知纪元 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	int32 CognitiveEpoch = 1;

	/** 发起请求时锁定的世界事件序列号 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	int64 SnapshotSeqID = 0;

	/** 触发此次重规划的原因事件描述 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	FString TriggerReason;
};

/**
 * @struct FCWCognitiveVerdict
 * @brief 三层门禁与时序一致性仲裁输出
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWCognitiveVerdict
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	bool bApproved = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	ECWCognitiveRejectReason RejectReason = ECWCognitiveRejectReason::Approved;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	FString RejectDetail;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	bool bTextSanitizedFallback = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cognitive")
	FCWCognitiveProposal Proposal;
};

/**
 * @struct FCWCognitiveTelemetryRecord
 * @brief 因果遥测看板实时记录条目
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWCognitiveTelemetryRecord
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	int64 SeqID = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	double WorldTimeSeconds = 0.0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	FName NPCID = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	int32 Epoch = 1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	int32 ElapsedMs = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	ECWCognitiveGoal Goal = ECWCognitiveGoal::MaintainRoutine;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	FName TargetID = FName(TEXT("None"));

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	ECWCognitiveRejectReason VerdictCode = ECWCognitiveRejectReason::Approved;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	FString RawProposalJson;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Telemetry")
	FString Summary;
};
