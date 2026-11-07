// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_CWExecutePackage.generated.h"

/**
 * @class UBTTask_CWExecutePackage
 * @brief 行为树任务节点：执行当前生效的 AI 行为包 (Execute AI Package)
 *
 * 在行为树图表中驱动当前优先级最高的 FCWAIPackage 移动、驻留与对白执行。
 */
UCLASS()
class CAUSALWORLD_API UBTTask_CWExecutePackage : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_CWExecutePackage();

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
};
