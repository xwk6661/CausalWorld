// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "CWBTTaskExecutePackage.generated.h"

/**
 * @class UCWBTTaskExecutePackage
 * @brief 行为树任务节点：执行当前生效的 AI 行为包 (Execute AI Package)
 *
 * 在行为树图表中驱动当前优先级最高的 FCWAIPackage 移动、驻留与对白执行。
 */
UCLASS()
class THECOVERTWEB_API UCWBTTaskExecutePackage : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UCWBTTaskExecutePackage();

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
};
