// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "Core/CWGameplayTypes.h"
#include "CWCognitiveActionCatalogDataAsset.generated.h"

/**
 * @struct FCWCognitiveActionDef
 * @brief 数据驱动认知动作定义行（DT_CognitiveActions）
 *
 * 将认知决策层的 ActionID 与底层正交行为原语 ECWBehaviorPrimitive、权限约束、
 * 目标过滤、表现标签 PresentationTag 及 0-AI 兜底规则统一收口到单点数据配置。
 */
USTRUCT(BlueprintType)
struct THECOVERTWEB_API FCWCognitiveActionDef : public FTableRowBase
{
	GENERATED_BODY()

	/** 动作唯一标识（喂给管线 B LLM 的 goal/action 取值，如 NegotiateBackroom） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	FName ActionID = NAME_None;

	/** 自动拼入管线 B Prompt 的中文语义说明 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	FString PromptSummary;

	/** 绑定的底层正交行为执行原语（领域无关） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Execution")
	ECWBehaviorPrimitive BehaviorPrimitive = ECWBehaviorPrimitive::HoldRoutine;

	/** 目标类型约束（用于快照白名单过滤与 L1/L2 目标合法性校验） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Validation")
	ECWActionTargetType TargetType = ECWActionTargetType::None;

	/** 必须具备的任意能力标签（为空表示无特殊权限门槛） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Validation")
	TArray<FName> RequiredAnyCapabilities;

	/** 禁止具备的角色或能力标签（如 Authority 禁止 ReportToAuthority） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Validation")
	TArray<FName> ForbiddenTags;

	/** 行为承诺优先级（取代 C++ 硬编码 switch） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Execution")
	int32 Priority = 60;

	/** 是否允许附带结构化交易提案 FCWDealProposal */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Deal")
	bool bAllowsDealProposal = false;

	/** 敌对阈值硬门禁（仅当 EngageHostile 等需要关系 <= -50 或目击重罪时开启） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Validation")
	bool bRequiresHostileThreshold = false;

	/** 语义演出标签（查 DT_ActionPresentations，彻底隔离具体动画资产） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	FName PresentationTag = NAME_None;

	/** 0-AI 兜底或台词清洗失败时的规则键（查 DialogueRules） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fallback")
	FName FallbackBarkRuleKey = NAME_None;
};

/**
 * @class UCWCognitiveActionCatalogDataAsset
 * @brief L2 认知动作目录数据资产（DA_CognitiveActions -> DT_CognitiveActions）
 *
 * 未配置外部 DataTable 时自动回落至内置 10 项跨场景通用动作定义，确保无头回归与零配置开箱即用。
 */
UCLASS(BlueprintType)
class THECOVERTWEB_API UCWCognitiveActionCatalogDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CognitiveActions")
	TSoftObjectPtr<UDataTable> ActionTable;

	/** 获取当前生效的全部动作定义（DataTable 优先，缺失时回落内置 10 项通用目录） */
	TArray<FCWCognitiveActionDef> GetAllActions() const;

	/** 按 ActionID 查找动作定义 */
	bool FindAction(FName ActionID, FCWCognitiveActionDef& OutDef) const;

	/** 内置跨场景通用动作目录（兼容旧 7 项 + 新增 NegotiateBackroom / EvadeThreat / SpreadRumor） */
	static const TArray<FCWCognitiveActionDef>& GetBuiltInDefaultActions();

	/** 静态查找入口（自动通过 UCWProjectSettings 解析已配置目录或回落内置目录） */
	static bool ResolveAction(FName ActionID, FCWCognitiveActionDef& OutDef);

	/** 静态获取全量动作列表 */
	static TArray<FCWCognitiveActionDef> ResolveAllActions();

	/** 检查指定 NPC 能力/标签集合是否满足某动作的静态准入条件 */
	static bool DoesNPCSatisfyActionGates(
		const FCWCognitiveActionDef& Def,
		const TArray<FString>& Capabilities,
		const TArray<FString>& PersonalityTags);

private:
	const UDataTable* GetTable() const;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> CachedTable = nullptr;
};
