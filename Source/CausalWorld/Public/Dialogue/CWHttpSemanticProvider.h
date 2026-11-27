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

	/** @brief 请求超时秒数（兼容推理模型思考耗时） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Semantic|HTTP")
	float TimeoutSeconds = 35.0f;

	/** @brief 单次请求最大输出 Token */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Semantic|HTTP")
	int32 MaxTokens = 256;

	/** @brief 是否通过 chat_template_kwargs.enable_thinking=false 关闭推理思维链，实现毫秒级非推理响应 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Semantic|HTTP")
	bool bDisableThinking = true;

	/** @brief 可选显式 API Key（为空时自动读取 Config/aiworld_llm.json 或环境变量 CW_LLM_API_KEY / OPENAI_API_KEY） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Semantic|HTTP")
	FString ApiKeyOverride;

	/** @brief 按需加载本地 Config/aiworld_llm.json 与环境变量覆盖 */
	void EnsureConfigLoaded();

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
