// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "AI/CWAIPackageTypes.h"
#include "BTDecorator_CWPackageCondition.generated.h"

/**
 * @class UBTDecorator_CWPackageCondition
 * @brief 行为树装饰器节点：行为包类型与优先级前置门禁 (Package Condition Decorator)
 *
 * 检验当前 AI Controller 活跃的行为包是否与指定的包类型相匹配，或是否满足最低优先级门槛。
 */
UCLASS()
class CAUSALWORLD_API UBTDecorator_CWPackageCondition : public UBTDecorator
{
	GENERATED_BODY()

public:
	UBTDecorator_CWPackageCondition();

	/** @brief 期望匹配的目标行为包类型 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition")
	ECWAIPackageType DesiredPackageType = ECWAIPackageType::Wander;

	/** @brief 激活该分支所需的最低优先级门槛 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition")
	int32 MinimumPriority = 0;

protected:
	virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
};
