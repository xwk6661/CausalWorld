// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "Framework/CWTypes.h"
#include "ActionValidator.generated.h"

class UWorldState;

/**
 * @class UActionValidator
 * @brief 交互动作与合法性谓词校验器
 *
 * 承担因果世界中物理与所有权前置规则校验：
 * 1. 容器转移合法性 (ValidateMoveItem): 源容器与目标容器不同、转移数量合法、源容器持有量充足；
 * 2. 盗窃与目击犯罪判定 (CheckTheft): 拿取非己所有的物品且现场存在目击者时，标记为盗窃罪行并生成原因。
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UActionValidator : public UObject
{
	GENERATED_BODY()

public:
	/**
	 * @brief 校验物品转移操作的合法性
	 * @param State 世界状态只读指针
	 * @param SourceContainerID 源容器 ID
	 * @param DestContainerID 目标容器 ID
	 * @param ItemID 物品 ID
	 * @param Quantity 欲转移的数量
	 * @param OutReason 若不合法，输出具体失败原因
	 * @return 若全部前置条件满足返回 true
	 */
	static bool ValidateMoveItem(
		const UWorldState* State,
		FName SourceContainerID,
		FName DestContainerID,
		FName ItemID,
		int32 Quantity,
		FString& OutReason);

	/**
	 * @brief 盗窃罪行与目击判定
	 * @param State 世界状态只读指针
	 * @param ActorID 拿取物品的角色 ID
	 * @param SourceContainerID 源容器/所属者 ID
	 * @param ItemID 物品 ID
	 * @param bWitnessPresent 现场是否存在有效目击者
	 * @param OutCrimeReason 若构成犯罪，输出罪行通报文本
	 * @return 若构成有目击者的盗窃罪行返回 true
	 */
	static bool CheckTheft(
		const UWorldState* State,
		FName ActorID,
		FName SourceContainerID,
		FName ItemID,
		bool bWitnessPresent,
		FString& OutCrimeReason);
};
