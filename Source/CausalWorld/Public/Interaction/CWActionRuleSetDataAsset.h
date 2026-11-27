// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/CWTypes.h"
#include "CWActionRuleSetDataAsset.generated.h"

/**
 * @class UCWActionRuleSetDataAsset
 * @brief Step 2 NPC 动作权限与语义门禁白名单数据资产
 *
 * 严格约束特定 NPC 允许被 AI 语义路由触发的 9 档世界原语 [A] 与目标白名单 [X]：
 * 例如胆怯药商 NPC_ApothecaryNera 绝不可被诱导发出 Verb.EngageHostile 逮捕执法。
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UCWActionRuleSetDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	/** @brief 所属 NPC 唯一 ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuleSet")
	FName NPCID = NAME_None;

	/** @brief 允许该 NPC 执行的通用世界原语白名单 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuleSet")
	TArray<ECWWorldVerb> AllowedVerbs;

	/** @brief 该 NPC 可合法作用的目标实体白名单 (如 Gate_*, Zone_*, NPC_*, Item_*) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuleSet")
	TArray<FName> ValidTargets;

	/** @brief 特定服务/交易对应的标准货币开销 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuleSet")
	TMap<FName, int32> ItemOrServiceCoinCost;

	/** @brief 检查原语是否在授权白名单内 */
	UFUNCTION(BlueprintPure, Category = "RuleSet")
	bool IsVerbAllowed(ECWWorldVerb Verb) const;

	/** @brief 为《黑盐修道院》4 名高反差原型 NPC 构建内建默认权限白名单 */
	static UCWActionRuleSetDataAsset* CreateMirehavenDefaultRuleSet(UObject* Outer, FName InNPCID);
};
