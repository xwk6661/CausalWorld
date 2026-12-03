// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/CWTypes.h"
#include "CWTopicCardDataAsset.generated.h"

class UCWWorldState;
class UCWSpecialStatsComponent;

/**
 * @enum ECWTopicConsumeMode
 * @brief 扁平黑板话题卡的消费模式（替代手写嵌套跳转与重复返回）
 */
UENUM(BlueprintType)
enum class ECWTopicConsumeMode : uint8
{
	/** 询问一次并答完后自动隐藏（不再重复出现） */
	Once               UMETA(DisplayName = "Once"),
	/** 在指定 Fact/Truth/Belief 达成前可反复触发（常用于未敲定的行动/交易） */
	RepeatableUntilFact UMETA(DisplayName = "RepeatableUntilFact"),
	/** 始终保留（如自由交涉议事入口） */
	Repeatable         UMETA(DisplayName = "Repeatable")
};

/**
 * @struct FCWDialogueTopicCard
 * @brief 扁平事实黑板话题卡（Flat Fact-Blackboard Topic Card）
 *
 * 策划无需编织嵌套节点与“回到刚才的话题”，只需声明：
 * - TopicID + 归属 NPC
 * - 前置条件公式 (ConditionFormula)
 * - 消费模式 (Once / RepeatableUntilFact / Repeatable)
 * - 产出新事实 (ProducesFacts) 与可选世界事件 (DispatchesEvent)
 * - 正文回复 + 离线批量扩写的 Revisit/Mood 短变体（运行时 0 AI 延迟）
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWDialogueTopicCard
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TopicCard")
	FName TopicID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TopicCard")
	FName SpeakerNPCID = NAME_None;

	/** @brief 可选父话题 ID（用于 FNV/极乐迪斯科式分支钻取：选中父话题后仅展开该分支子追问与“返回总纲”） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TopicCard")
	FName ParentTopicID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TopicCard")
	FText PromptText;

	/** 支持 !, &&, ||, (), HasItem(X), Coins>=N, Stat(Name)>=N, Visited(ID), Truth.*, Belief.*, Fact_* */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TopicCard")
	FString ConditionFormula;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TopicCard")
	ECWTopicConsumeMode ConsumeMode = ECWTopicConsumeMode::Once;

	/** ConsumeMode==RepeatableUntilFact 时，此键变为 true 后自动收起该卡片 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TopicCard")
	FName ConsumeUntilKey = NAME_None;

	/** 排序权重（数值越大越靠前，未问过的新发现通常 >= 50） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TopicCard")
	int32 Priority = 50;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TopicCard")
	ECWInteractionChannel Channel = ECWInteractionChannel::Channel1_NativeDirect;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TopicCard")
	ECWEmotion ResponseEmotion = ECWEmotion::Calm;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TopicCard")
	FText ResponseText;

	/** 再次追问时的简短变体（可由离线大模型批处理脚本自动生成写盘） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TopicCard")
	FText RevisitText;

	/** 警觉/敌意/慌乱状态下的短语气变体（可由离线大模型批处理自动填充） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TopicCard")
	TMap<FName, FString> MoodVariants;

	/** 玩家听取该话题后自动沉淀进 GlobalFacts 的新线索/事实 ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TopicCard")
	TArray<FName> ProducesFacts;

	/** 选定后派发的因果世界事件（例如 Act.Mirehaven.TestVial 或 OpenAccessTray） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TopicCard")
	FName DispatchesEvent = NAME_None;
};

/**
 * @class UCWTopicCardDataAsset
 * @brief NPC 扁平事实黑板话题清单资产（支持运行时零编译加载 Content/Narrative/Topics/*.csv）
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UCWTopicCardDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TopicCards")
	TArray<FCWDialogueTopicCard> Cards;

	/** @brief 从 Content 相对路径解析扁平话题卡 CSV 表（筛选指定 NPCID） */
	bool LoadFromCSVFile(const FString& RelativeOrFullPath, FName FilterNPCID);

	/** @brief 解析单个话题卡条件表达式 */
	static bool EvaluateConditionFormula(
		const FString& Formula,
		const UCWWorldState* WS,
		const UCWSpecialStatsComponent* Stats,
		const TSet<FName>& ConsumedTopics);

	/** @brief 按当前 NPC 情绪与是否曾访问选择最佳本地确定性回复文本（0 AI 延迟） */
	static FString PickCardResponseText(
		const FCWDialogueTopicCard& Card,
		ECWEmotion CurrentMood,
		bool bIsRevisit);
};
