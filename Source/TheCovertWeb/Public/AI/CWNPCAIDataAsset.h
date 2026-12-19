// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AI/CWAIPackageTypes.h"
#include "CWNPCAIDataAsset.generated.h"

/**
 * @class UCWNPCAIDataAsset
 * @brief NPC AI 行为配置数据资产 (Elder Scrolls Style AI Configuration DataAsset)
 *
 * 参照《上古卷轴5：天际》AI Package 架构设计：
 * 彻底将 NPC 的自主游走、哨戒路点、警觉感知阈值与多情境对白台词与 C++ 源码解耦。
 * 策划与关卡设计师可在编辑器中为不同职业或性格创建独立的 DataAsset 资产，无需修改任何代码。
 */
UCLASS(BlueprintType)
class THECOVERTWEB_API UCWNPCAIDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UCWNPCAIDataAsset();

	// ==========================================
	// 基础档案与标识
	// ==========================================

	/** @brief AI 预设配置显示名称 (如 "城镇守卫日常巡逻配置", "胆小工匠游走配置") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|AI Profile")
	FText ProfileDisplayName;

	/** @brief 默认基础角色身份标签 (如 Faction.Guard, Faction.Civilian, Faction.Merchant) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|AI Profile")
	FName DefaultRoleName = FName(TEXT("Faction.Civilian"));

	// ==========================================
	// 行为包优先级堆栈 (AIPackages)
	// ==========================================

	/**
	 * @brief 行为包集合列表
	 * 运行时 AI Controller 将按 Priority 降序筛选并执行首个满足条件的可用行为包。
	 * 高优先级包（如战斗、惊逃、交涉）可无缝抢占常态低优先级包（巡逻、漫步、哨戒）。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|AI Packages")
	TArray<FCWAIPackage> AIPackages;

	// ==========================================
	// 空间感知与玩家反馈阈值
	// ==========================================

	/** @brief 视锥极限距离 (厘米，默认 850cm = 8.5m) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Perception")
	float SightDistance = 850.0f;

	/** @brief 视锥水平夹角 (度，默认 135 度) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Perception")
	float SightFieldOfViewDegrees = 135.0f;

	/** @brief 常态听觉察知半径 (厘米，默认 350cm = 3.5m) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Perception")
	float HearingRadius = 350.0f;

	/** @brief 玩家潜行状态下的听觉暴露极限半径 (厘米，默认 75cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Perception")
	float StealthHearingRadius = 75.0f;

	/** @brief 玩家接近注视/转头跟踪半径 (厘米，默认 450cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Perception")
	float PlayerLookAtRadius = 450.0f;

	/** @brief 主动寒暄问候触发半径 (厘米，默认 250cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Perception")
	float GreetingRadius = 250.0f;

	/** @brief 两次主动寒暄问候之间的最小冷却间隔 (秒，默认 15s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Perception")
	float GreetingCooldown = 15.0f;

	/** @brief 可疑声响感知触发探查的最大半径 (厘米，默认 650cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Perception")
	float SuspiciousInvestigateRadius = 650.0f;

	// ==========================================
	// 动态台词 / 氛围语库 (Bark Pools)
	// ==========================================

	/** @brief 玩家靠近时的友善/常态问候语库 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Barks")
	TArray<FText> GreetingBarks;

	/** @brief 察觉异常声响或潜行时的起疑探法语库 (如 "谁在那儿？", "我听到了什么动静...") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Barks")
	TArray<FText> SuspiciousBarks;

	/** @brief 遭遇攻击或拔刀迎战时的战吼语库 (如 "站住！束手就擒！", "以领主之名斩杀暴徒！") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Barks")
	TArray<FText> HostileCombatBarks;

	/** @brief 胆怯懦弱 NPC 遭遇威胁时的呼救逃跑语库 (如 "救命啊！有杀人犯！", "别杀我！守卫快来！") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Barks")
	TArray<FText> FleeBarks;

	/** @brief 目击偷窃/扒窃现行时的喝止语库 (如 "小偷！抓住那个扒手！") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CW|Barks")
	TArray<FText> TheftWitnessBarks;

	/**
	 * @brief 获取随机问候台词
	 */
	UFUNCTION(BlueprintPure, Category = "CW|Barks")
	FText GetRandomGreetingBark() const;

	/**
	 * @brief 获取随机起疑台词
	 */
	UFUNCTION(BlueprintPure, Category = "CW|Barks")
	FText GetRandomSuspiciousBark() const;

	/**
	 * @brief 获取随机战斗台词
	 */
	UFUNCTION(BlueprintPure, Category = "CW|Barks")
	FText GetRandomCombatBark() const;

	/**
	 * @brief 获取随机逃跑呼救台词
	 */
	UFUNCTION(BlueprintPure, Category = "CW|Barks")
	FText GetRandomFleeBark() const;

	/**
	 * @brief 获取随机目击偷窃台词
	 */
	UFUNCTION(BlueprintPure, Category = "CW|Barks")
	FText GetRandomTheftWitnessBark() const;
};
