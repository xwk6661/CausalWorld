// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "Core/CWTypes.h"
#include "CWWorldState.generated.h"

class UCWWorldSimulation;

/**
 * @enum ECWBeliefSource
 * @brief 局部认知条目来源（用于 Epistemic 溯源与抗幻觉验证）
 */
UENUM(BlueprintType)
enum class ECWBeliefSource : uint8
{
	InitialKnowledge   UMETA(DisplayName = "InitialKnowledge"),
	DirectWitness      UMETA(DisplayName = "DirectWitness"),
	HeardFromNPC       UMETA(DisplayName = "HeardFromNPC"),
	PlayerClaim        UMETA(DisplayName = "PlayerClaim"),
	PhysicalInspection UMETA(DisplayName = "PhysicalInspection")
};

/**
 * @struct FCWBeliefEntry
 * @brief 单条 NPC 局部认知条目（严格与客观 WorldTruth 隔离）
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWBeliefEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Belief")
	FName Key = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Belief")
	FString Value;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Belief")
	float Confidence = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Belief")
	ECWBeliefSource Source = ECWBeliefSource::InitialKnowledge;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Belief")
	FName SourceActorID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Belief")
	int64 LastUpdatedSeqID = 0;
};

/**
 * @struct FCWBeliefSlice
 * @brief 单个 NPC 独占的局部认知账本切片（Zero Omniscience）
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWBeliefSlice
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Belief")
	TMap<FName, FCWBeliefEntry> Entries;
};

/**
 * UCWWorldState
 * 开放世界单一真理源 (Single Source of Truth, SSOT) 状态实体。
 * 纯 C++ 运行时数据模型，与 Actor 表现层、UMG 视图层彻底解耦。
 *
 * 架构契约（Compile-Time Single-Writer）：
 * 1. 本类所有状态存储成员均为 private，仅通过 friend class UCWWorldSimulation 授权唯一写入出口；
 * 2. 外部系统仅可通过本类 const 查询接口只读访问状态快照，编译器层面杜绝绕过单写者的直写漏洞。
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UCWWorldState : public UObject
{
	GENERATED_BODY()

	friend class UCWWorldSimulation;

public:
	UCWWorldState();

	// -----------------------------------------------------------------------
	// 编译期只读查询接口 (Const Read-Only Accessors)
	// -----------------------------------------------------------------------

	int64 GetSaveGameSeed() const { return SaveGameSeed; }

	const TMap<FName, FCWItemStackContainer>& GetContainers() const { return Containers; }
	const FCWItemStackContainer* FindContainer(FName ContainerID) const { return Containers.Find(ContainerID); }
	bool HasContainer(FName ContainerID) const { return Containers.Contains(ContainerID); }

	const TMap<FName, FCWSemanticEntry>& GetGlobalFacts() const { return GlobalFacts; }
	const TMap<FName, FString>& GetWorldTruthMap() const { return WorldTruth; }
	const TMap<FName, FString>& GetNPCBeliefsMap() const { return NPCBeliefs; }

	const TMap<FName, FCWBeliefSlice>& GetIsolatedNPCBeliefsMap() const { return IsolatedNPCBeliefs; }
	const FCWBeliefSlice* FindNPCBeliefSlice(FName NPCID) const { return IsolatedNPCBeliefs.Find(NPCID); }
	bool HasIsolatedBelief(FName NPCID, FName BeliefKey) const;
	FString GetIsolatedBeliefValue(FName NPCID, FName BeliefKey, const FString& DefaultValue = TEXT("")) const;
	const FCWBeliefEntry* FindIsolatedBeliefEntry(FName NPCID, FName BeliefKey) const;

	const TMap<FName, int32>& GetRelationMatrix() const { return RelationMatrix; }
	const TMap<FName, FName>& GetEntityLocations() const { return EntityLocations; }
	const TMap<FName, float>& GetEntityHealthMap() const { return EntityHealth; }
	bool HasEntityHealth(FName EntityID) const { return EntityHealth.Contains(EntityID); }

	const TSet<FName>& GetDeadEntities() const { return DeadEntities; }
	const TMap<FName, int32>& GetBountyLedger() const { return BountyLedger; }
	int32 GetBounty(FName EntityID) const { return BountyLedger.FindRef(EntityID); }

	const TArray<FCWActorDeltaRecord>& GetActorDeltas() const { return ActorDeltas; }
	const TArray<FCWWorldEvent>& GetEventLog() const { return EventLog; }
	int64 GetNextEventSeqID() const { return NextEventSeqID; }
	int64 GetCurrentSeqID() const { return FMath::Max<int64>(0, NextEventSeqID - 1); }
	TArray<FCWWorldEvent> GetEventsSinceSeqID(int64 SinceSeqID) const;

	/** 判断指定实体是否已死亡 */
	bool IsEntityDead(FName EntityID) const { return DeadEntities.Contains(EntityID); }

	/** 获取指定实体当前生命值 (若未记录则返回默认满血值) */
	float GetEntityHealth(FName EntityID, float DefaultMaxHealth = 100.0f) const;

	/** 查询指定容器内是否持有指定数量的物品 */
	bool HasItem(FName ContainerID, FName ItemID, int32 RequiredCount = 1) const;

	/** 获取指定容器内某物品的累计持有总数 */
	int32 GetItemCount(FName ContainerID, FName ItemID) const;

	/** 查询全局世界事实库中是否包含指定事实条目 */
	bool HasGlobalFact(FName FactID) const;

	/** 构建关系矩阵键名 "SubjectID->TargetID" */
	static FName MakeRelationKey(FName SubjectID, FName TargetID);

	/** 查询客观真值层键值 */
	FString GetWorldTruth(FName TruthKey, const FString& DefaultValue = TEXT("")) const;
	bool IsWorldTruthTrue(FName TruthKey) const;

	/** 查询局部认知层键值（兼容旧键表与孤立切片） */
	FString GetNPCBelief(FName BeliefKey, const FString& DefaultValue = TEXT("false")) const;
	bool IsNPCBeliefTrue(FName BeliefKey) const;

	/** 查询实体间双向关系分值 [-100, +100] */
	int32 GetRelation(FName SubjectID, FName TargetID, int32 DefaultValue = 0) const;

private:
	// -----------------------------------------------------------------------
	// 编译期单写者受控状态存储 (仅 UCWWorldSimulation 可写入)
	// -----------------------------------------------------------------------

	/** 全局存档/世界随机种子 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState", meta = (AllowPrivateAccess = "true"))
	int64 SaveGameSeed = 0x123456789ABCDEF0LL;

	/** 全图物理与逻辑容器账本 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState", meta = (AllowPrivateAccess = "true"))
	TMap<FName, FCWItemStackContainer> Containers;

	/** 世界全局已确立事实库 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState", meta = (AllowPrivateAccess = "true"))
	TMap<FName, FCWSemanticEntry> GlobalFacts;

	/** 客观真值隔离层 (仅 WorldSimulation、物理结算与硬门禁可读) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState|DualLayer", meta = (AllowPrivateAccess = "true"))
	TMap<FName, FString> WorldTruth;

	/** 扁平历史兼容认知表 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState|DualLayer", meta = (AllowPrivateAccess = "true"))
	TMap<FName, FString> NPCBeliefs;

	/** 按 NPC 严格隔离的局部认知切片账本 (NPCID -> FCWBeliefSlice) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState|DualLayer", meta = (AllowPrivateAccess = "true"))
	TMap<FName, FCWBeliefSlice> IsolatedNPCBeliefs;

	/** 双向关系矩阵 ("SubjectID->TargetID" -> [-100, +100]) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState|DualLayer", meta = (AllowPrivateAccess = "true"))
	TMap<FName, int32> RelationMatrix;

	/** 活动实体空间定位账本 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState", meta = (AllowPrivateAccess = "true"))
	TMap<FName, FName> EntityLocations;

	/** 实体权威动态生命值账本 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState", meta = (AllowPrivateAccess = "true"))
	TMap<FName, float> EntityHealth;

	/** 权威死亡名单集合 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState", meta = (AllowPrivateAccess = "true"))
	TSet<FName> DeadEntities;

	/** 全域犯罪悬赏账本 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState", meta = (AllowPrivateAccess = "true"))
	TMap<FName, int32> BountyLedger;

	/** 开放世界 Actor 增量位姿变动与拾取标记记录 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState", meta = (AllowPrivateAccess = "true"))
	TArray<FCWActorDeltaRecord> ActorDeltas;

	/** 不可变因果世界事件历史审计流水日志 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState", meta = (AllowPrivateAccess = "true"))
	TArray<FCWWorldEvent> EventLog;

	/** 单调递增事件序列发生器 ID */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState", meta = (AllowPrivateAccess = "true"))
	int64 NextEventSeqID = 1;

	/** 仅允许 UCWWorldSimulation 调用的内部状态修改辅助 */
	void SetEntityHealth(FName EntityID, float NewHealth);
	void MarkEntityDead(FName EntityID);
	void ResetState();
};
