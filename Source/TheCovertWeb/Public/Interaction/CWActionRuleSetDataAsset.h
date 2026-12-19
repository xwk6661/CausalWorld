// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/CWTypes.h"
#include "CWActionRuleSetDataAsset.generated.h"

/**
 * @class UCWActionRuleSetDataAsset
 * @brief NPC 动作权限与语义门禁白名单数据资产
 *
 * 严格约束特定 NPC 允许被推演触发的世界原语 [A] 与目标白名单 [X]：
 * 例如胆怯药商类角色绝不可被诱导发出 Verb.EngageHostile 逮捕执法。
 */
UCLASS(BlueprintType)
class THECOVERTWEB_API UCWActionRuleSetDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	/** @brief 所属 NPC 唯一 ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuleSet")
	FName NPCID = NAME_None;

	/** @brief 允许该 NPC 执行的通用两拍动作类型白名单 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuleSet")
	TArray<ECWTwoBeatActionType> AllowedVerbs;

	/** @brief 该 NPC 可合法作用的目标实体白名单 (如 Gate_*, Zone_*, NPC_*, Item_*) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuleSet")
	TArray<FName> ValidTargets;

	/** @brief 允许的社交意图标签清单 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuleSet")
	TArray<FName> AllowedIntents;

	/** @brief 可受理的筹码/语义标签清单 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuleSet")
	TArray<FName> AcceptableChipTags;

	/** @brief 特定服务/交易对应的标准货币开销 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RuleSet")
	TMap<FName, int32> ItemOrServiceCoinCost;

	/** @brief 检查原语是否在授权白名单内 */
	UFUNCTION(BlueprintPure, Category = "RuleSet")
	bool IsVerbAllowed(ECWTwoBeatActionType Verb) const;

	/** @brief 从运行期内容注册表动态构造指定 NPC 的权限白名单资产 */
	static UCWActionRuleSetDataAsset* CreateFromContentRegistry(UObject* Outer, FName InNPCID, const UObject* WorldContext = nullptr);
};
