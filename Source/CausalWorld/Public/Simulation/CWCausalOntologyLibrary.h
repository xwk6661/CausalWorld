// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Core/CWSemanticTypes.h"
#include "CWCausalOntologyLibrary.generated.h"

class UCWWorldState;
class UCWActionRuleSetDataAsset;
class UCWTextAssembler;

/**
 * @enum ECWCausalProperty
 * @brief 领域无关的实体/物品通用因果本体属性
 *
 * 将“策划写死的某件具体物品”解耦为可泛化的因果物理与社会属性，
 * 供 ActionValidator、Two-Beat 执行器及 Stage-1 神经符号推理通用消费。
 */
UENUM(BlueprintType)
enum class ECWCausalProperty : uint8
{
	Toxic                 UMETA(DisplayName = "Toxic"),
	UnknownSubstance      UMETA(DisplayName = "UnknownSubstance"),
	Contraband            UMETA(DisplayName = "Contraband"),
	OfficialSeal          UMETA(DisplayName = "OfficialSeal"),
	Fake                  UMETA(DisplayName = "Fake"),
	Decoy                 UMETA(DisplayName = "Decoy"),
	BlackmailLeverage     UMETA(DisplayName = "BlackmailLeverage"),
	Currency              UMETA(DisplayName = "Currency"),
	LockpickTool          UMETA(DisplayName = "LockpickTool"),
	Key                   UMETA(DisplayName = "Key"),
	IncriminatingEvidence UMETA(DisplayName = "IncriminatingEvidence"),
	HighValue             UMETA(DisplayName = "HighValue"),
	Confession            UMETA(DisplayName = "Confession"),
	SmugglingRecord       UMETA(DisplayName = "SmugglingRecord"),
	MedicalRecord         UMETA(DisplayName = "MedicalRecord"),
	CorpseLink            UMETA(DisplayName = "CorpseLink")
};

/**
 * @enum ECWNPCCapability
 * @brief NPC 通用社会与职能能力（替代硬编码某角色专属台词/剧情特判）
 */
UENUM(BlueprintType)
enum class ECWNPCCapability : uint8
{
	EnforceLaw        UMETA(DisplayName = "EnforceLaw"),
	AnalyzeSubstance  UMETA(DisplayName = "AnalyzeSubstance"),
	ForgeDocument     UMETA(DisplayName = "ForgeDocument"),
	TradeTools        UMETA(DisplayName = "TradeTools"),
	UnlockAccess      UMETA(DisplayName = "UnlockAccess"),
	BlackmailTarget   UMETA(DisplayName = "BlackmailTarget"),
	HostileRival      UMETA(DisplayName = "HostileRival")
};

/**
 * @struct FCWCausalOfferProposal
 * @brief 由因果本体与当前世界状态动态推导出的“快捷因果主张”条目
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWCausalOfferProposal
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CausalProposal")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CausalProposal")
	ECWSocialIntent Intent = ECWSocialIntent::PersuadeOrNegotiate;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CausalProposal")
	TArray<FName> ChipIDs;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CausalProposal")
	FName OptionalTargetID = FName(TEXT("None"));
};

/**
 * @class UCWCausalOntologyLibrary
 * @brief CausalWorld 通用因果本体与神经符号推理辅助库
 */
UCLASS()
class CAUSALWORLD_API UCWCausalOntologyLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** @brief 查询任意实体的领域无关因果本体属性集合 */
	static TArray<ECWCausalProperty> GetEntityProperties(FName EntityID);

	/** @brief 判断实体是否拥有特定因果本体属性 */
	static bool HasCausalProperty(FName EntityID, ECWCausalProperty Property);

	/** @brief 判断口袋物品在搜身 (InspectTarget) 时是否属于违禁/可定罪赃物 */
	static bool IsContrabandOrIncriminating(FName ItemID, bool bIsPlanted = false);

	/** @brief 获取实体属性的自然语义标签文本（用于 Prompt 注入供 LLM 因果推理） */
	static FString DescribeEntityOntology(FName EntityID);

	/** @brief 查询 NPC 通用职能能力 */
	static TArray<ECWNPCCapability> GetNPCCapabilities(FName NPCID);

	/** @brief 判断 NPC 是否拥有特定能力 */
	static bool HasNPCCapability(FName NPCID, ECWNPCCapability Capability);

	/** @brief 结合 NPCID 与动作权限资产推导有效职能能力 */
	static TArray<ECWNPCCapability> GetEffectiveNPCCapabilities(
		FName NPCID,
		const UCWActionRuleSetDataAsset* RuleSet = nullptr);

	/** @brief 按因果本体能力与实体属性计算筹码关联度（领域无关，3=核心契合，2=高度相关，1=通用，0=无关） */
	static int32 EvaluateChipRelevanceForCapabilities(
		FName TargetNPCID,
		FName ChipID,
		const UCWActionRuleSetDataAsset* RuleSet = nullptr);

	/** @brief 计算跨“本次呈递筹码 + 玩家已有知识图谱”的综合因果举证权重 */
	static int32 EvaluateCausalEvidenceWeight(
		const UCWWorldState* WS,
		const TArray<FName>& SelectedChips,
		FName SuspectNPCID);

	/** @brief 基于当前世界认知、持有物、NPC 权限资产与场景候选目标，动态推荐快捷因果主张 */
	static void BuildDynamicOfferProposals(
		const UCWWorldState* WS,
		FName TargetNPCID,
		TArray<FCWCausalOfferProposal>& OutProposals,
		const UCWActionRuleSetDataAsset* RuleSet = nullptr,
		const TArray<FName>& CandidateTargets = TArray<FName>(),
		const UCWTextAssembler* TextAssembler = nullptr);

	/** @brief 将因果本体枚举转为紧凑字符串标签 */
	static FString PropertyToTagString(ECWCausalProperty Property);

	/** @brief 将 NPC 职能枚举转为紧凑字符串标签 */
	static FString CapabilityToTagString(ECWNPCCapability Capability);
};
