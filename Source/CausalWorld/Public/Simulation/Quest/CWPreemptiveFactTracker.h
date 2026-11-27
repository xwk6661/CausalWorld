// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "GameplayTagContainer.h"
#include "Core/CWTypes.h"
#include "CWPreemptiveFactTracker.generated.h"

class UCWSpecialStatsComponent;

/**
 * @class UCWPreemptiveFactTracker
 * @brief 前置既定事实追踪与生成器
 *
 * 落实《系统架构总纲》§3.4 探索中先验事实自动捕获：
 * 1. 5D 原子事实生成 (SynthesizeFact)：按 [类别, 主体, 动作, 客体, 状态] 规范生成 FCWSemanticEntry；
 * 2. 偷盗物证事实记录 (CaptureTheftFact)：捕捉非法行径，生成 Cat.Fact.Crime 盗窃事实；
 * 3. 击杀/消灭事实记录 (CaptureEliminationFact)：捕捉击败强敌，生成 Cat.Fact.Combat 击杀事实；
 * 4. 潜入开锁事实记录 (CaptureBreakInFact)：捕捉潜入开箱，生成 Cat.Fact.Stealth 破解事实。
 * 所有生成的事实均挂载于玩家的 SemanticEntries 列表中，直接转化为交涉施压的有效筹码。
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UCWPreemptiveFactTracker : public UObject
{
	GENERATED_BODY()

public:
	UCWPreemptiveFactTracker();

	/**
	 * @brief 按照五维原子元组规范构造一个口头/事件世界事实载荷
	 * @param FactID 事实唯一标识符
	 * @param DisplayName 本地化展示文本
	 * @param CategoryTag 分类标签（如 Cat.Fact.Crime）
	 * @param SubjectID 动作执行主体 ID（如 Player）
	 * @param ActionTag 动作谓词标签（如 Act.Crime.Theft）
	 * @param ObjectID 动作承受客体 ID（如 NPC_Fritz）
	 * @param StateOrAuthTag 状态或真实性修饰词（如 Mod.Illicit, Mod.Verified）
	 * @param LeveragePower 事实自带的交涉杠杆基础强度
	 * @return 构造完成的 FCWSemanticEntry
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|PreemptiveFacts")
	static FCWSemanticEntry SynthesizeFact(
		FName FactID,
		const FText& DisplayName,
		const FGameplayTag& CategoryTag,
		FName SubjectID,
		const FGameplayTag& ActionTag,
		FName ObjectID,
		const FGameplayTag& StateOrAuthTag,
		int32 LeveragePower = 25);

	/**
	 * @brief 捕获并记录一次盗窃事实
	 * @param PlayerStats 玩家 SPECIAL 属性组件指针
	 * @param ItemID 失窃物品标识
	 * @param OriginalOwnerID 原物主标识
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|PreemptiveFacts")
	static FCWSemanticEntry CaptureTheftFact(
		UCWSpecialStatsComponent* PlayerStats,
		FName ItemID,
		FName OriginalOwnerID);

	/**
	 * @brief 捕获并记录一次战斗击杀/消灭既定事实
	 * @param PlayerStats 玩家 SPECIAL 属性组件指针
	 * @param TargetEntityID 被消灭目标实体 ID
	 * @param TargetName 被消灭目标本地化名称
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|PreemptiveFacts")
	static FCWSemanticEntry CaptureEliminationFact(
		UCWSpecialStatsComponent* PlayerStats,
		FName TargetEntityID,
		const FText& TargetName);

	/**
	 * @brief 捕获并记录一次潜入开锁/容器破解事实
	 * @param PlayerStats 玩家 SPECIAL 属性组件指针
	 * @param ContainerID 被破解的容器 ID
	 * @param ContainerName 容器本地化名称
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|PreemptiveFacts")
	static FCWSemanticEntry CaptureBreakInFact(
		UCWSpecialStatsComponent* PlayerStats,
		FName ContainerID,
		const FText& ContainerName);
};
