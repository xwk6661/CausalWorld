// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dialogue/CWSemanticProvider.h"
#include "AI/CWCognitiveTypes.h"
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

	/** @brief 请求超时秒数（v3.0 认知规划硬超时收紧至 3.5s） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Semantic|HTTP")
	float TimeoutSeconds = 3.5f;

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

	/** @brief v3.0 异步事件驱动 NPC 认知规划请求（仅输出 JSON 提案，3.5s 硬超时，绝不暴露 WorldTruth） */
	FGuid RequestCognitivePlanAsync(
		const FCWCognitiveSnapshot& Snapshot,
		float TimeoutSecOverride,
		TFunction<void(const FGuid& /*ReqId*/, bool /*bHttpOk*/, int32 /*ElapsedMs*/, const FString& /*RawJson*/)> Callback);

	/** @brief 校验当前是否配置了可用的云端 API Key */
	bool HasConfiguredApiKey() const;

	virtual FGuid RequestSemanticRouteAsync(const FCWSemanticQueryContext& Context, FOnSemanticRouteCompleted Callback) override;
	virtual FGuid RequestPostGatePolishAsync(const FCWPostGatePolishContext& Context, FOnPostGatePolishCompleted Callback) override;
	virtual void CancelRequest(const FGuid& RequestId) override;
	virtual void CancelAllRequests() override;

	/** @brief 解析控制台开关 cw.Semantic.UseMock 是否启用本地 Mock */
	static bool ShouldUseMock();

	/** @brief 解析控制台开关 cw.Semantic.PostGatePolish 是否启用二段式门禁后置台词润色 */
	static bool ShouldUsePostGatePolish();

	/** @brief Stage 2 润色回复安全清洗与防泄露校验（内部协议标签/ID 检测） */
	static bool SanitizePolishedDialogue(const FString& RawReply, FString& OutCleanLine);

private:
	/** @brief Stage 1: 严格仅输出 7-Slot 结构化裁决标签的 System & User Prompt（严禁预生成台词） */
	static FString BuildSystemPrompt();
	static FString BuildUserPrompt(const FCWSemanticQueryContext& Context);

	/** @brief Stage 2: 仅消费门禁已批准确权结果与公开显示名的后置润色 Prompt */
	static FString BuildPolishSystemPrompt();
	static FString BuildPolishUserPrompt(const FCWPostGatePolishContext& Context);

	/** @brief v3.0 认知规划器紧凑 JSON Prompt (<= 700 tokens) */
	static FString BuildCognitiveSystemPrompt();
	static FString BuildCognitiveUserPrompt(const FCWCognitiveSnapshot& Snapshot);

	TMap<FGuid, TSharedPtr<IHttpRequest, ESPMode::ThreadSafe>> ActiveRequests;

	UPROPERTY()
	TObjectPtr<UCWMockSemanticProvider> MockFallback;
};
