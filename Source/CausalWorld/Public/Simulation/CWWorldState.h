// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "Core/CWTypes.h"
#include "CWWorldState.generated.h"

/**
 * UCWWorldState
 * 开放世界单一真理源 (Single Source of Truth, SSOT) 状态实体。
 * 纯 C++ 运行时数据模型，与 Actor 表现层、UMG 视图层彻底解耦。
 * 
 * 架构契约：
 * 1. 本类仅用于持久化与表达当前世界全量权威因果数据；
 * 2. 外部业务逻辑严禁直接向本类成员写入数据，所有状态变更必须经由 UCWWorldSimulation 单写者执行。
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UCWWorldState : public UObject
{
	GENERATED_BODY()

public:
	UCWWorldState();

	/** 全局存档/世界随机种子 (用于三区段谈判等确定性伪随机防 S/L 运算) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WorldState")
	int64 SaveGameSeed = 0x123456789ABCDEF0LL;

	/** 全图物理与逻辑容器账本：ContainerID (如 "Player_Inventory", "Ground") -> 物品堆叠列表 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	TMap<FName, FCWItemStackContainer> Containers;

	/** 世界全局已确立事实库 (如 "Fact.Milestone.NorthGatePassed", "Fact_Camp_Cleared") */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	TMap<FName, FCWSemanticEntry> GlobalFacts;

	/** Step 2 客观真值隔离层 (仅 ActionValidator 与两拍物理搜查可读，绝不暴露给未目击 NPC 上下文) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState|DualLayer")
	TMap<FName, FString> WorldTruth;

	/** Step 2 NPC 局部认知层 (允许合理欺骗与信息差博弈，如 Belief.Vael.SuspectsPoison) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState|DualLayer")
	TMap<FName, FString> NPCBeliefs;

	/** Step 2 双向关系矩阵 ("SubjectID->TargetID" -> [-100, +100]，<= -50 触发敌对火并) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState|DualLayer")
	TMap<FName, int32> RelationMatrix;

	/** 活动实体空间定位账本：EntityID -> LocationID / 区域标识 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	TMap<FName, FName> EntityLocations;

	/** 实体权威动态生命值账本：EntityID -> CurrentHealth */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	TMap<FName, float> EntityHealth;

	/** 权威死亡名单集合 (记录世界仿真层中确认阵亡且未复活的实体 ID) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	TSet<FName> DeadEntities;

	/** 判断指定实体是否已死亡 */
	bool IsEntityDead(FName EntityID) const { return DeadEntities.Contains(EntityID); }

	/** 获取指定实体当前生命值 (若未记录则返回默认满血值) */
	float GetEntityHealth(FName EntityID, float DefaultMaxHealth = 100.0f) const;

	/** 设置实体生命值；若降至 0 以下自动登记入死亡名单 */
	void SetEntityHealth(FName EntityID, float NewHealth);

	/** 将实体直接标记为阵亡并清零生命值 */
	void MarkEntityDead(FName EntityID);

	/** 全域犯罪悬赏账本：EntityID -> 累计通缉悬赏金币金额 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	TMap<FName, int32> BountyLedger;

	/** 开放世界 Actor 增量位姿变动与拾取标记记录 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	TArray<FCWActorDeltaRecord> ActorDeltas;

	/** 不可变因果世界事件历史审计流水日志 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	TArray<FCWWorldEvent> EventLog;

	/** 单调递增事件序列发生器 ID */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState")
	int64 NextEventSeqID = 1;

	// -----------------------------------------------------------------------
	// 基础查询辅助函数
	// -----------------------------------------------------------------------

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

	/** 查询局部认知层键值 */
	FString GetNPCBelief(FName BeliefKey, const FString& DefaultValue = TEXT("false")) const;
	bool IsNPCBeliefTrue(FName BeliefKey) const;

	/** 查询实体间双向关系分值 [-100, +100] */
	int32 GetRelation(FName SubjectID, FName TargetID, int32 DefaultValue = 0) const;

	/** 重置清空世界所有运行时状态 (用于加载新游戏或测试固件复位) */
	void ResetState();
};
