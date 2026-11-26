// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Core/CWTypes.h"
#include "Interfaces/IHttpRequest.h"
#include "SemanticProvider.generated.h"

DECLARE_DELEGATE_ThreeParams(FOnSemanticRouteCompleted, const FGuid& /*RequestId*/, bool /*bSuccess*/, const FSevenSlotOutput& /*Output*/);

UINTERFACE(BlueprintType)
class CAUSALWORLD_API USemanticProvider : public UInterface
{
	GENERATED_BODY()
};

/**
 * @class ISemanticProvider
 * @brief Step 2 通用 7-Slot 语义路由提供器抽象接口
 *
 * 支持双轨切换（cw.Semantic.UseMock 0/1）：
 * 1. UCWHttpSemanticProvider: 标准异步 HTTP 请求第三方 OpenAI 兼容 API + CancelRequest() 超时/Esc 撤回；
 * 2. UCWMockSemanticProvider: 本地确定性 7-Slot Mock 路由器，覆盖 TC-01~TC-15 全部语义场景。
 * 架构红线：不引入 SSE 首行台词断流，AI 仅输出紧凑 7-Slot，绝不生成自由台词。
 */
class CAUSALWORLD_API ISemanticProvider
{
	GENERATED_BODY()

public:
	/** @brief 异步发起通用 7-Slot 语义路由请求 */
	virtual FGuid RequestSemanticRouteAsync(const FSemanticQueryContext& Context, FOnSemanticRouteCompleted Callback) = 0;

	/** @brief 取消指定异步请求（玩家按 Esc 或超时撤回） */
	virtual void CancelRequest(const FGuid& RequestId) = 0;

	/** @brief 取消所有进行中的异步请求 */
	virtual void CancelAllRequests() = 0;
};

/**
 * @class UCWMockSemanticProvider
 * @brief 本地确定性 7-Slot Mock 提供器 (cw.Semantic.UseMock = 1)
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UCWMockSemanticProvider : public UObject, public ISemanticProvider
{
	GENERATED_BODY()

public:
	virtual FGuid RequestSemanticRouteAsync(const FSemanticQueryContext& Context, FOnSemanticRouteCompleted Callback) override;
	virtual void CancelRequest(const FGuid& RequestId) override;
	virtual void CancelAllRequests() override;

	/** @brief 同步评估单次 7-Slot 提案（供无头测试与 Mock 快速路由复用） */
	static FSevenSlotOutput EvaluateDeterministic7Slot(const FSemanticQueryContext& Context);

	/** @brief 仅记录当前活跃请求句柄（Mock 下支持 Cancel 验证） */
	TSet<FGuid> CancelledRequestIds;
};

/**
 * @class UCWHttpSemanticProvider
 * @brief 标准异步 HTTP 第三方大模型 API + Mock 双轨调度提供器
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UCWHttpSemanticProvider : public UObject, public ISemanticProvider
{
	GENERATED_BODY()

public:
	UCWHttpSemanticProvider();

	/** @brief OpenAI 兼容 Chat Completions 端点 URL */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Semantic|HTTP")
	FString ApiEndpoint = TEXT("https://api.openai.com/v1/chat/completions");

	/** @brief 模型名 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Semantic|HTTP")
	FString ModelName = TEXT("gpt-4o-mini");

	/** @brief 请求超时秒数 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Semantic|HTTP")
	float TimeoutSeconds = 6.0f;

	/** @brief 可选显式 API Key（为空时自动读取环境变量 CW_LLM_API_KEY / OPENAI_API_KEY） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Semantic|HTTP")
	FString ApiKeyOverride;

	virtual FGuid RequestSemanticRouteAsync(const FSemanticQueryContext& Context, FOnSemanticRouteCompleted Callback) override;
	virtual void CancelRequest(const FGuid& RequestId) override;
	virtual void CancelAllRequests() override;

	/** @brief 解析控制台开关 cw.Semantic.UseMock 是否启用本地 Mock */
	static bool ShouldUseMock();

private:
	/** @brief 构造严格禁止自由台词的 Structured 7-Slot System & User Prompt */
	static FString BuildSystemPrompt();
	static FString BuildUserPrompt(const FSemanticQueryContext& Context);

	TMap<FGuid, TSharedPtr<IHttpRequest, ESPMode::ThreadSafe>> ActiveRequests;

	UPROPERTY()
	TObjectPtr<UCWMockSemanticProvider> MockFallback;
};
