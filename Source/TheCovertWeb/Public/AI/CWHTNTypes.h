// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Core/CWGameplayTypes.h"
#include "Core/CWContentPackTypes.h"
#include "CWHTNTypes.generated.h"

/**
 * @enum ECWHTNCompoundTask
 * @brief WP-07 封闭 HTN 复合任务原语集 v1（方法表由内容包配置驱动）
 */
UENUM(BlueprintType)
enum class ECWHTNCompoundTask : uint8
{
	MaintainRoutine   UMETA(DisplayName = "MaintainRoutine"),
	GuardZone         UMETA(DisplayName = "GuardZone"),
	InvestigateZone   UMETA(DisplayName = "InvestigateZone"),
	ReportToAuthority UMETA(DisplayName = "ReportToAuthority"),
	SeizeCaravan      UMETA(DisplayName = "SeizeCaravan"),
	EscortEntity      UMETA(DisplayName = "EscortEntity"),
	TradeRun          UMETA(DisplayName = "TradeRun"),
	ArrestOrConfront  UMETA(DisplayName = "ArrestOrConfront")
};

/**
 * @enum ECWMotiveCategory
 * @brief 五类统一 NPC 自主决策动机分类
 */
UENUM(BlueprintType)
enum class ECWMotiveCategory : uint8
{
	SurvivalRoutine    UMETA(DisplayName = "SurvivalRoutine"),
	OccupationEconomy  UMETA(DisplayName = "OccupationEconomy"),
	TerritoryOrder     UMETA(DisplayName = "TerritoryOrder"),
	FactionLongTermGoal UMETA(DisplayName = "FactionLongTermGoal"),
	QuestStakes        UMETA(DisplayName = "QuestStakes")
};

/**
 * @enum ECWPackageCompletionStatus
 * @brief FCWAIPackage 叶子执行体完成/失败/中止回调状态
 */
UENUM(BlueprintType)
enum class ECWPackageCompletionStatus : uint8
{
	Succeeded UMETA(DisplayName = "Succeeded"),
	Failed    UMETA(DisplayName = "Failed"),
	Aborted   UMETA(DisplayName = "Aborted")
};

/**
 * @struct FCWMotiveScoreBreakdown
 * @brief 五维统一效用打分明细（由 EvaluateFiveMotives 计算，供确定性 HTN 选路与遥测输出）
 */
USTRUCT(BlueprintType)
struct THECOVERTWEB_API FCWMotiveScoreBreakdown
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN|Motive")
	int32 SurvivalRoutineScore = 10;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN|Motive")
	int32 OccupationEconomyScore = 10;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN|Motive")
	int32 TerritoryOrderScore = 10;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN|Motive")
	int32 FactionLongTermScore = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN|Motive")
	int32 QuestStakesScore = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN|Motive")
	ECWMotiveCategory DominantMotive = ECWMotiveCategory::SurvivalRoutine;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN|Motive")
	int32 TotalScore = 30;
};

/**
 * @struct FCWHTNPlanFrame
 * @brief 有界计划栈单帧 (PlanStack 最大深度 = 3，支持中断挂起与弹栈重验恢复)
 */
USTRUCT(BlueprintType)
struct THECOVERTWEB_API FCWHTNPlanFrame
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN")
	FName PlanID = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN")
	FName MethodID = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN")
	FName CompoundTaskID = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN")
	ECWHTNCompoundTask CompoundTask = ECWHTNCompoundTask::MaintainRoutine;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN")
	ECWMotiveCategory MotiveCategory = ECWMotiveCategory::SurvivalRoutine;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN")
	int32 UtilityScore = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN")
	TArray<FCWPredicateGroup> PreconditionGroups;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN")
	TArray<FName> SubTasks;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN")
	int32 CurrentStepIndex = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN")
	FName TargetEntityID = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN")
	FName TargetZoneID = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN")
	FName LinkedQuestID = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN")
	bool bSuspended = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN")
	FString SuspendReason;

	/** 数据驱动完成回写原子效果（从 FCWContentHTNMethodSpec::OnCompleteEffects 拷贝） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "HTN")
	TArray<FCWContentInteractionEffect> OnCompleteEffects;

	static ECWHTNCompoundTask ParseCompoundTask(FName TaskName)
	{
		const FString S = TaskName.ToString();
		if (S.Equals(TEXT("GuardZone"), ESearchCase::IgnoreCase) || S.Equals(TEXT("LockOrGuardZone"), ESearchCase::IgnoreCase))
		{
			return ECWHTNCompoundTask::GuardZone;
		}
		if (S.Equals(TEXT("InvestigateZone"), ESearchCase::IgnoreCase) || S.Equals(TEXT("Investigate"), ESearchCase::IgnoreCase))
		{
			return ECWHTNCompoundTask::InvestigateZone;
		}
		if (S.Equals(TEXT("ReportToAuthority"), ESearchCase::IgnoreCase) || S.Equals(TEXT("ReportEvent"), ESearchCase::IgnoreCase))
		{
			return ECWHTNCompoundTask::ReportToAuthority;
		}
		if (S.Equals(TEXT("SeizeCaravan"), ESearchCase::IgnoreCase))
		{
			return ECWHTNCompoundTask::SeizeCaravan;
		}
		if (S.Equals(TEXT("EscortEntity"), ESearchCase::IgnoreCase))
		{
			return ECWHTNCompoundTask::EscortEntity;
		}
		if (S.Equals(TEXT("TradeRun"), ESearchCase::IgnoreCase))
		{
			return ECWHTNCompoundTask::TradeRun;
		}
		if (S.Equals(TEXT("ArrestOrConfront"), ESearchCase::IgnoreCase) || S.Equals(TEXT("ConfrontNPC"), ESearchCase::IgnoreCase))
		{
			return ECWHTNCompoundTask::ArrestOrConfront;
		}
		return ECWHTNCompoundTask::MaintainRoutine;
	}
};
