// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dialogue/CWSemanticProvider.h"
#include "CWMockSemanticProvider.generated.h"

/**
 * @class UCWMockSemanticProvider
 * @brief 本地确定性 7-Slot Mock 提供器 (cw.Semantic.UseMock = 1)
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UCWMockSemanticProvider : public UObject, public ICWSemanticProvider
{
	GENERATED_BODY()

public:
	virtual FGuid RequestSemanticRouteAsync(const FCWSemanticQueryContext& Context, FOnSemanticRouteCompleted Callback) override;
	virtual FGuid RequestPostGatePolishAsync(const FCWPostGatePolishContext& Context, FOnPostGatePolishCompleted Callback) override;
	virtual void CancelRequest(const FGuid& RequestId) override;
	virtual void CancelAllRequests() override;

	/** @brief 同步评估单次 7-Slot 提案（供无头测试与 Mock 快速路由复用） */
	static FCWSevenSlotOutput EvaluateDeterministic7Slot(const FCWSemanticQueryContext& Context);

	/** @brief 仅记录当前活跃请求句柄（Mock 下支持 Cancel 验证） */
	TSet<FGuid> CancelledRequestIds;
};
