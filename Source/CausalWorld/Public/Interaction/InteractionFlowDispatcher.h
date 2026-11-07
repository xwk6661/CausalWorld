// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "Framework/CWTypes.h"
#include "InteractionFlowDispatcher.generated.h"

class USpecialStatsComponent;
class UCWSmartObjectComponent;
class UTagMatcher;

/**
 * @class UInteractionFlowDispatcher
 * @brief 交互流分发器与三通道交涉仲裁器
 *
 * 落实《系统架构总纲》§2.3 三通道交互与博弈规约：
 * - Channel 1 (Native Direct): 原生直觉式交互（日常寒暄、告示阅读，0 AI 模型开销）；
 * - Channel 2 (Attribute Check): SPECIAL 核心属性确定性数值检定（威慑、口才，0 AI 模型开销）；
 * - Channel 3 (Evidence Leverage): 复合筹码施压与三区段临界博弈（绿色确信、黄色僵持掷骰、红色拒绝、保底兜底），并支持 HUD 概率透明化预览。
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UInteractionFlowDispatcher : public UObject
{
	GENERATED_BODY()

public:
	UInteractionFlowDispatcher();

	/**
	 * @brief 仲裁并分发一次指定通道的交互请求
	 * @param Channel 交互通道枚举
	 * @param PlayerStats 玩家 SPECIAL 属性组件
	 * @param NPCStats 目标 NPC SPECIAL 属性组件
	 * @param SmartComp 关联的智能对象组件
	 * @param OfferedPayloadID 出示的物品/物证 ID
	 * @param QuestNodeID 关联的任务节点 ID
	 * @param SaveGameSeed 存档随机种子（用于防 S/L 确定性随机）
	 * @param CustomBaseDifficulty 基础交涉难度阈值（DC，默认 60）
	 * @return 交涉回合仲裁结果结构体 FNegotiationTurnResult
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|Interaction")
	static FNegotiationTurnResult DispatchInteraction(
		EInteractionChannel Channel,
		USpecialStatsComponent* PlayerStats,
		USpecialStatsComponent* NPCStats,
		UCWSmartObjectComponent* SmartComp,
		FName OfferedPayloadID,
		FName QuestNodeID,
		int64 SaveGameSeed,
		int32 CustomBaseDifficulty = 60);

	/**
	 * @brief 预先测算 Channel 3 的透明化阈值、净差值与成功胜率，用于 HUD 选项悬浮预览
	 * @param PlayerStats 玩家属性组件
	 * @param NPCStats 目标 NPC 属性组件
	 * @param LeveragePower 出示筹码的杠杆强度
	 * @param BaseDifficulty 基础难度
	 * @param BreakthroughMod 突围修正
	 * @param OutFinalThreshold 输出最终难度阈值
	 * @param OutDeltaNorm 输出净差值
	 * @param OutSuccessProbability 输出胜率概率 (0.0 ~ 1.0)
	 * @param OutBand 输出归属区段 (Green, Stalemate, Red, Floor)
	 */
	UFUNCTION(BlueprintCallable, Category = "CW|Interaction")
	static void PreviewChannel3Odds(
		USpecialStatsComponent* PlayerStats,
		USpecialStatsComponent* NPCStats,
		int32 LeveragePower,
		int32 BaseDifficulty,
		int32 BreakthroughMod,
		int32& OutFinalThreshold,
		int32& OutDeltaNorm,
		float& OutSuccessProbability,
		ENegotiationBand& OutBand);
};
