// Copyright TheCovertWeb Project. All Rights Reserved.

#include "AI/CWBTDecoratorPackageCondition.h"
#include "AI/CWAIController.h"

UCWBTDecoratorPackageCondition::UCWBTDecoratorPackageCondition()
{
	NodeName = TEXT("CW 行为包类型门禁 (Package Condition)");
}

bool UCWBTDecoratorPackageCondition::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
	ACWAIController* Controller = Cast<ACWAIController>(OwnerComp.GetAIOwner());
	if (!Controller || !Controller->HasActivePackage())
	{
		return false;
	}

	const FCWAIPackage& CurrentPkg = Controller->GetCurrentPackage();

	// 匹配指定类型且优先级达标 (Type matches AND priority satisfied)
	const bool bTypeMatches = (CurrentPkg.PackageType == DesiredPackageType);
	const bool bPrioritySatisfied = (CurrentPkg.Priority >= MinimumPriority);

	return bTypeMatches && bPrioritySatisfied;
}
