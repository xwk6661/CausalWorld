// Copyright CausalWorld Project. All Rights Reserved.

#include "AI/BTDecorator_CWPackageCondition.h"
#include "AI/CWAIController.h"

UBTDecorator_CWPackageCondition::UBTDecorator_CWPackageCondition()
{
	NodeName = TEXT("CW 行为包类型门禁 (Package Condition)");
}

bool UBTDecorator_CWPackageCondition::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
	ACWAIController* Controller = Cast<ACWAIController>(OwnerComp.GetAIOwner());
	if (!Controller || !Controller->HasActivePackage())
	{
		return false;
	}

	const FCWAIPackage& CurrentPkg = Controller->GetCurrentPackage();

	// 匹配指定类型或优先级达标
	const bool bTypeMatches = (CurrentPkg.PackageType == DesiredPackageType);
	const bool bPrioritySatisfied = (CurrentPkg.Priority >= MinimumPriority);

	return bTypeMatches && bPrioritySatisfied;
}
