// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dialogue/CWSemanticProvider.h"
#include "Interfaces/IHttpRequest.h"
#include "CWHttpSemanticProvider.generated.h"

class UCWMockSemanticProvider;

/**
 * @class UCWHttpSemanticProvider
 * @brief 标准异步 HTTP 第三方大模型 API + Mock 双轨调度提供器
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UCWHttpSemanticProvider : public UObject, public ICWSemanticProvider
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

	virtual FGuid RequestSemanticRouteAsync(const FCWSemanticQueryContext& Context, FOnSemanticRouteCompleted Callback) override;
	virtual void CancelRequest(const FGuid& RequestId) override;
	virtual void CancelAllRequests() override;

	/** @brief 解析控制台开关 cw.Semantic.UseMock 是否启用本地 Mock */
	static bool ShouldUseMock();

private:
	/** @brief 构造严格禁止自由台词的 Structured 7-Slot System & User Prompt */
	static FString BuildSystemPrompt();
	static FString BuildUserPrompt(const FCWSemanticQueryContext& Context);

	TMap<FGuid, TSharedPtr<IHttpRequest, ESPMode::ThreadSafe>> ActiveRequests;

	UPROPERTY()
	TObjectPtr<UCWMockSemanticProvider> MockFallback;
};
