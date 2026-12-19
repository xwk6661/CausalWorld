// Copyright TheCovertWeb Project. All Rights Reserved.

#include "AI/CWBTTaskExecutePackage.h"
#include "AI/CWAIController.h"

UCWBTTaskExecutePackage::UCWBTTaskExecutePackage()
{
	NodeName = TEXT("CW 执行 AI 行为包 (Execute Package)");
	bNotifyTick = true;
}

EBTNodeResult::Type UCWBTTaskExecutePackage::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	ACWAIController* Controller = Cast<ACWAIController>(OwnerComp.GetAIOwner());
	if (!Controller || !Controller->HasActivePackage())
	{
		return EBTNodeResult::Failed;
	}

	return EBTNodeResult::InProgress;
}

void UCWBTTaskExecutePackage::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickTask(OwnerComp, NodeMemory, DeltaSeconds);

	ACWAIController* Controller = Cast<ACWAIController>(OwnerComp.GetAIOwner());
	if (!Controller)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	// 持续推进位移与日常执行
	Controller->ExecuteCurrentPackage(DeltaSeconds);
}
