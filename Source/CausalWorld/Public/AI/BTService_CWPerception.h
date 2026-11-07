// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BTService_CWPerception.generated.h"

/**
 * @class UBTService_CWPerception
 * @brief 行为树服务节点：空间感知与玩家反馈周期轮询 (Perception & Alert Service)
 *
 * 周期性检测周围玩家视线、接近距离、潜行脚步与犯罪事件，动态更新黑板警觉数据。
 */
UCLASS()
class CAUSALWORLD_API UBTService_CWPerception : public UBTService
{
	GENERATED_BODY()

public:
	UBTService_CWPerception();

protected:
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
};
