// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "Dialogue/CWDialogueTypes.h"
#include "CWDialogueSession.generated.h"

class ACWNPCCharacter;
class APawn;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDialogueSessionEnded);

/**
 * @struct FCWDialogueHistoryEntry
 * @brief 单条对话历史记录
 */
USTRUCT(BlueprintType)
struct THECOVERTWEB_API FCWDialogueHistoryEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|History")
	FString SpeakerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|History")
	FString LineText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|History")
	ECWEmotion Emotion = ECWEmotion::Calm;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue|History")
	bool bIsPlayerLine = false;
};

/**
 * @class UCWDialogueSession
 * @brief 统一语境对话运行时会话（融合关键叙事锚点 + 动态任务交互钩子 + 物证/情报/职能动作 + SPECIAL 检定）
 *
 * 严格单一通道（WP-04 收口）：
 * 1. 已彻底移除传统节点树状态机与话题卡 CSV；
 * 2. 每次生成选项均实时校验 QuestWeb Hook 失效谓词组与实体存活态；
 * 3. 所有状态写入经 UCWWorldSimulation / UCWQuestWebSubsystem 单写者落盘。
 */
UCLASS(BlueprintType)
class THECOVERTWEB_API UCWDialogueSession : public UObject
{
	GENERATED_BODY()

public:
	UCWDialogueSession();

	/** @brief 本次及历史会话中已被选中的一次性选项集合 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	TSet<FName> ChoicesTaken;

	/** @brief 当前答复正文与情绪 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	FString ActiveTopicResponseText;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	ECWEmotion ActiveTopicEmotion = ECWEmotion::Calm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	bool bHasActiveTopicResponse = false;

	/** @brief 本次会话按时间顺序记录的完整对话日志 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	TArray<FCWDialogueHistoryEntry> ConversationHistory;

	/** @brief 当前会话是否已结束 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	bool bIsEnded = true;

	/** @brief 会话终止广播委托 */
	UPROPERTY(BlueprintAssignable, Category = "Dialogue|Runtime")
	FOnDialogueSessionEnded OnSessionEnded;

	/** @brief 启动统一语境对话会话 */
	UFUNCTION(BlueprintCallable, Category = "Dialogue|Runtime")
	void StartSession(ACWNPCCharacter* InNPC, APawn* InPlayer);

	/** @brief 向对话记录追加一条发言 */
	UFUNCTION(BlueprintCallable, Category = "Dialogue|History")
	void AppendHistoryEntry(const FString& SpeakerName, const FString& LineText, ECWEmotion Emotion = ECWEmotion::Calm, bool bIsPlayerLine = false);

	/** @brief 获取开场白或近况（优先读取预烘焙 GreetingBrief，其次读内容包规则库） */
	FString ResolveDynamicOpeningText() const;

	/** @brief 校验选项是否满足选择条件（背包装备、银币、SPECIAL 属性检定） */
	UFUNCTION(BlueprintPure, Category = "Dialogue|Runtime")
	bool CanChooseOption(const FCWDialogueChoice& Choice, FString& OutDisabledReason) const;

	/** @brief 玩家执行选项决策 */
	UFUNCTION(BlueprintCallable, Category = "Dialogue|Runtime")
	bool ChooseOption(int32 OptionIndex);

	/** @brief 获取当前动态可用分支选项列表（Anchors + QuestHooks + Items + Claims + Capabilities + Leave） */
	TArray<FCWDialogueChoice> GetAvailableChoices() const;

	/** @brief 获取当前展示的口语台词正文 */
	UFUNCTION(BlueprintPure, Category = "Dialogue|Runtime")
	FString GetCurrentDialogueFullText() const;

	/** @brief 终止当前会话 */
	UFUNCTION(BlueprintCallable, Category = "Dialogue|Runtime")
	void EndSession();

private:
	TWeakObjectPtr<ACWNPCCharacter> CachedNPC;
	TWeakObjectPtr<APawn> CachedPlayer;
};
