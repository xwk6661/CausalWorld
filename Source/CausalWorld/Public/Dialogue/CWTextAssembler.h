// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "Engine/DataTable.h"
#include "Core/CWTypes.h"
#include "CWTextAssembler.generated.h"

/**
 * @struct FCWEntityDisplayNameRow
 * @brief DT_EntityDisplayNames 表结构：实体/道具中文显示名、内聚量词称谓与代词
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWEntityDisplayNameRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FName EntityID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FString DisplayName;

	/** @brief 内聚量词称谓短语，如“这瓶残余毒药”、“他”、“这座地窖” */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FString RefPhrase;

	/** @brief 代词形式（防 C 段复读全名），如“他”、“她”、“它” */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FString Pronoun = TEXT("他");
};

/**
 * @struct FCWDialogueL1HeroRow
 * @brief DT_Dialogue_L1_Hero 表结构：高光转折与 Beat-2 结算精准命中台词
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWDialogueL1HeroRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	int32 Priority = 100;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FName NPC_ID = NAME_None;

	/** @brief 支持通配符 "*" */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FName Match_F = FName(TEXT("*"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FName Match_R = FName(TEXT("*"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FName Match_X = FName(TEXT("*"));

	/** @brief 用 "||" 分隔的多变体文本池，支持 {RefPhrase} / {TargetName} / {Pronoun} */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FString Text_Pool;
};

/**
 * @struct FCWDialogueL2MicroRow
 * @brief DT_Dialogue_L2_Micro 表结构：状态感知微模板（Seg_A_Emotion / Seg_B_Verdict / Seg_C_Beat1_Imperative）
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWDialogueL2MicroRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FName NPC_ID = FName(TEXT("*"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FName Segment = FName(TEXT("Seg_B_Verdict"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FName Key_Primary = FName(TEXT("*"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FName Key_Secondary = FName(TEXT("*"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FName Require_Slot = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	TArray<FString> Variants;
};

USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWDialogueRuleRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FName RuleID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FName Speaker = FName(TEXT("*"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FString ConditionExpr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	int32 SpecificityWeight = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DialogueData")
	FString LineVariants;
};

/**
 * @struct FCWNPCDialogueState
 * @brief NPC 对话反疲劳与两拍动词上下文状态（含深度 3 的 Ring Buffer 防复读）
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWNPCDialogueState
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DialogueState")
	FName LastEmotion = NAME_None;

	/** @brief Beat 1 待决的两拍动词上下文，抵达现场后消费并清空 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DialogueState")
	FName PendingVerb = NAME_None;

	/** @brief 按 RowID 维护近 3 次变体索引 Ring Buffer */
	TMap<FName, TArray<int32>> RecentVariantQueue;
};

/**
 * @class UCWTextAssembler
 * @brief Step 2 门禁后置受控台词组装器 (严格消费 FCWPostGateVerdict 与 Beat-2 回执)
 *
 * 落实《04_Step2_黑盐修道院与7Slot规约.md》第六章：
 * 1. L1 精准高光表 -> L2 三段微模板拼接 -> L3 绝对兜底；
 * 2. 4 条反疲劳裁剪规则：情绪跳变才拼 A 段、B 段内聚量词、C 段代词去重与 Beat1 压缩、RingBuffer 防复读。
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UCWTextAssembler : public UObject
{
	GENERATED_BODY()

public:
	UCWTextAssembler();

	/** @brief 可选外部 UDataTable 绑定（未绑定时自动使用内建内存表确保零资产阻塞） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Tables")
	TObjectPtr<UDataTable> EntityDisplayNamesTable;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Tables")
	TObjectPtr<UDataTable> DialogueL1HeroTable;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|Tables")
	TObjectPtr<UDataTable> DialogueL2MicroTable;

	/** @brief 初始化内建修道院三张回退表 */
	void EnsureBuiltinTablesInitialized();

	/** @brief 严格基于 FCWPostGateVerdict 组装 Beat-1 或即时台词 */
	UFUNCTION(BlueprintCallable, Category = "Dialogue|Assembler")
	FString AssembleFromVerdict(
		FName NPCID,
		const FCWPostGateVerdict& Verdict,
		FName PrimaryChipID,
		UPARAM(ref) FCWNPCDialogueState& InOutState);

	/** @brief 两拍物理抵达后（Beat-2）根据真相结算回执组装台词 */
	UFUNCTION(BlueprintCallable, Category = "Dialogue|Assembler")
	FString AssembleBeat2Receipt(
		FName NPCID,
		FName ReceiptKey,
		FName TargetID,
		UPARAM(ref) FCWNPCDialogueState& InOutState);

	/** @brief v3.0 Valve 式扁平加权规则库查询（0ms 即时反应 + 断网/熔断/Epoch 过期兜底 + LRU 去重） */
	UFUNCTION(BlueprintCallable, Category = "Dialogue|RuleDB")
	FString QueryContextualRuleLine(
		FName NPCID,
		const FString& ContextTag,
		int32 RelationScore,
		UPARAM(ref) FCWNPCDialogueState& InOutState);

	/** @brief 从 Content/Narrative/DataTables/CWDialogueRuleDB.csv 加载扁平规则库 */
	void LoadRuleDBFromCSV();

	/** @brief 将内部实体/地点/闸门/道具 ID 解析为面向角色对话的本地化安全称谓 */
	FString ResolveEntityDisplayName(FName EntityID) const;

	/** @brief 枚举转标准字符串辅助 */
	static FName EmotionToName(ECWEmotion Emotion);
	static FName FeedbackToName(ECWFeedbackStance Feedback);
	static FName RationaleToName(ECWRationaleCode Rationale);
	static FName VerbToName(ECWWorldVerb Verb);

private:
	bool bTablesInitialized = false;
	TMap<FName, FCWEntityDisplayNameRow> BuiltinEntities;
	TArray<TPair<FName, FCWDialogueL1HeroRow>> BuiltinL1Rows;
	TArray<TPair<FName, FCWDialogueL2MicroRow>> BuiltinL2Rows;
	TArray<FCWDialogueRuleRow> RuleDBRows;
	bool bRuleDBLoaded = false;

	const FCWEntityDisplayNameRow* FindEntityRow(FName EntityID) const;
	int32 PickNonRepeatingVariant(FName RowID, int32 NumVariants, FCWNPCDialogueState& InOutState) const;
	FString FormatTemplate(const FString& RawTemplate, FName TargetEntityID, FName ChipEntityID) const;
};
