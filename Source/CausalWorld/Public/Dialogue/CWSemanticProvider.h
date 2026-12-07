// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Core/CWTypes.h"
#include "CWSemanticProvider.generated.h"

UINTERFACE(BlueprintType)
class CAUSALWORLD_API UCWSemanticProvider : public UInterface
{
	GENERATED_BODY()
};

/**
 * @class ICWSemanticProvider
 * @brief 异步大模型调用传输抽象接口（负责生命周期取消管理，由 UCWHttpSemanticProvider 实现）
 */
class CAUSALWORLD_API ICWSemanticProvider
{
	GENERATED_BODY()

public:
	/** @brief 取消指定异步请求（超时或中止撤回） */
	virtual void CancelRequest(const FGuid& RequestId) = 0;

	/** @brief 取消所有进行中的异步请求 */
	virtual void CancelAllRequests() = 0;
};
