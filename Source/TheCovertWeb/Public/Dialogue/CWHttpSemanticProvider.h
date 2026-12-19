// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dialogue/CWSemanticProvider.h"
#include "Dialogue/CWLLMTransportClient.h"
#include "AI/CWCognitiveTypes.h"
#include "CWHttpSemanticProvider.generated.h"

class UCWLLMTransportClient;

/**
 * @class UCWHttpSemanticProvider
 * @brief 语义与认知提示词适配器：复用独立 UCWLLMTransportClient 进行异步 HTTP 传输
 */
UCLASS(BlueprintType)
class THECOVERTWEB_API UCWHttpSemanticProvider : public UObject, public ICWSemanticProvider
{
	GENERATED_BODY()

public:
	UCWHttpSemanticProvider();

	/** @brief 单次认知请求最大输出 Token */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Semantic|HTTP")
	int32 MaxTokens = 1536;

	/** @brief 数据驱动认知规划器紧凑 JSON Prompt */
	static FString BuildCognitiveSystemPrompt();
	static FString BuildCognitiveUserPrompt(const FCWCognitiveSnapshot& Snapshot);

	/** @brief 获取底层通用传输客户端 */
	UFUNCTION(BlueprintPure, Category = "Semantic|HTTP")
	virtual UCWLLMTransportClient* GetOrCreateTransportClient() override;

	/** @brief 按需加载本地 Config/aiworld_llm.json 与环境变量覆盖 */
	void EnsureConfigLoaded();

	/** @brief 异步事件驱动 NPC 认知规划请求（仅输出 JSON 提案，绝不暴露 WorldTruth） */
	virtual FGuid RequestCognitivePlanAsync(
		const FCWCognitiveSnapshot& Snapshot,
		float TimeoutSecOverride,
		TFunction<void(const FGuid& /*ReqId*/, bool /*bHttpOk*/, int32 /*ElapsedMs*/, const FString& /*RawJson*/)> Callback) override;

	/** @brief 校验当前是否配置了可用的云端 API Key */
	virtual bool HasConfiguredApiKey() const override;

	virtual void CancelRequest(const FGuid& RequestId) override;
	virtual void CancelAllRequests() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UCWLLMTransportClient> TransportClient;
};
