// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Core/CWTypes.h"
#include "CWSemanticProvider.generated.h"

DECLARE_DELEGATE_ThreeParams(FOnSemanticRouteCompleted, const FGuid& /*RequestId*/, bool /*bSuccess*/, const FCWSevenSlotOutput& /*Output*/);
DECLARE_DELEGATE_ThreeParams(FOnPostGatePolishCompleted, const FGuid& /*RequestId*/, bool /*bSuccess*/, const FString& /*PolishedDialogue*/);

UINTERFACE(BlueprintType)
class CAUSALWORLD_API UCWSemanticProvider : public UInterface
{
	GENERATED_BODY()
};

/**
 * @class ICWSemanticProvider
 * @brief Step 2 通用 7-Slot 语义路由提供器抽象接口
 *
 * 支持双轨切换（cw.Semantic.UseMock 0/1）：
 * 1. UCWHttpSemanticProvider: 标准异步 HTTP 请求第三方 OpenAI 兼容 API + CancelRequest() 超时/Esc 撤回；
 * 2. UCWMockSemanticProvider: 本地确定性 7-Slot Mock 路由器，覆盖 TC-01~TC-15 全部语义场景。
 */
class CAUSALWORLD_API ICWSemanticProvider
{
	GENERATED_BODY()

public:
	/** @brief 异步发起通用 7-Slot 语义路由请求 (Stage 1) */
	virtual FGuid RequestSemanticRouteAsync(const FCWSemanticQueryContext& Context, FOnSemanticRouteCompleted Callback) = 0;

	/** @brief 异步发起门禁后置台词润色请求 (Stage 2 Post-Gate Realization) */
	virtual FGuid RequestPostGatePolishAsync(const FCWPostGatePolishContext& Context, FOnPostGatePolishCompleted Callback) = 0;

	/** @brief 取消指定异步请求（玩家按 Esc 或超时撤回） */
	virtual void CancelRequest(const FGuid& RequestId) = 0;

	/** @brief 取消所有进行中的异步请求 */
	virtual void CancelAllRequests() = 0;
};
