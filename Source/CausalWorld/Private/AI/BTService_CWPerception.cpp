// Copyright CausalWorld Project. All Rights Reserved.

#include "AI/BTService_CWPerception.h"
#include "AI/CWAIController.h"

UBTService_CWPerception::UBTService_CWPerception()
{
	NodeName = TEXT("CW 感知与警觉服务 (Perception Service)");
	Interval = 0.25f;
	RandomDeviation = 0.05f;
}

void UBTService_CWPerception::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

	ACWAIController* Controller = Cast<ACWAIController>(OwnerComp.GetAIOwner());
	if (Controller)
	{
		Controller->TickPerceptionFeedback(DeltaSeconds);
	}
}
