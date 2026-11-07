// Copyright CausalWorld Project. All Rights Reserved.

#include "AI/BTTask_CWExecutePackage.h"
#include "AI/CWAIController.h"

UBTTask_CWExecutePackage::UBTTask_CWExecutePackage()
{
	NodeName = TEXT("CW 执行 AI 行为包 (Execute Package)");
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_CWExecutePackage::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	ACWAIController* Controller = Cast<ACWAIController>(OwnerComp.GetAIOwner());
	if (!Controller || !Controller->HasActivePackage())
	{
		return EBTNodeResult::Failed;
	}

	return EBTNodeResult::InProgress;
}

void UBTTask_CWExecutePackage::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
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
