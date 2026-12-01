// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "Dialogue/CWDialogueTypes.h"
#include "CWDialogueSession.generated.h"

class ACWNPCCharacter;
class APawn;
class UCWDialogueScriptAsset;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDialogueNodeChanged, const FCWDialogueNode&, CurrentNode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDialogueSessionEnded);

/**
 * @class UCWDialogueSession
 * @brief 对话运行时会话状态机
 *
 * 管理单次会话的生命周期：
 * 1. 节点跳转与流转 (AdvanceToNode)；
 * 2. 选项可用性校验 (CanChooseOption: 背包物品、SPECIAL 属性门槛)；
 * 3. 语尾抑制机制 (TailCooldownTurns: 防止 NPC 每一句话都重复 C 段口头禅)；
 * 4. 因果写出口分发 (DispatchEvent: 向 UCWWorldSimulation 派发放行、销赃、手谕等事件)。
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UCWDialogueSession : public UObject
{
	GENERATED_BODY()

public:
	UCWDialogueSession();

	/** @brief 正在执行的对话脚本资源引用 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	TObjectPtr<UCWDialogueScriptAsset> ActiveScript;

	/** @brief 当前停驻的活跃节点 ID */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	FName CurrentNodeID;

	/** @brief 本次会话中已被选中的一次性选项集合 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	TSet<FName> ChoicesTaken;

	/** @brief 当前会话是否已结束 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	bool bIsEnded;

	/** @brief 当前会话中是否已播放过语尾 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	bool bPlayedTailInSession;

	/** @brief 上一次播放的 C 段语尾字符串 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	FString LastPlayedTailText;

	/** @brief C 段语尾冷却回合数计时器 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	int32 TailCooldownTurns = 0;

	/** @brief 节点流转切换广播委托 */
	UPROPERTY(BlueprintAssignable, Category = "Dialogue|Runtime")
	FOnDialogueNodeChanged OnNodeChanged;

	/** @brief 会话终止广播委托 */
	UPROPERTY(BlueprintAssignable, Category = "Dialogue|Runtime")
	FOnDialogueSessionEnded OnSessionEnded;

	/**
	 * @brief 启动并初始化对话会话
	 * @param InScript 对白脚本资源
	 * @param EntryNodeID 初始入口节点 ID
	 * @param InNPC 参与对话的 NPC
	 * @param InPlayer 参与对话的玩家 Pawn
	 */
	UFUNCTION(BlueprintCallable, Category = "Dialogue|Runtime")
	void StartSession(
		UCWDialogueScriptAsset* InScript,
		FName EntryNodeID,
		ACWNPCCharacter* InNPC,
		APawn* InPlayer);

	/**
	 * @brief 校验选项是否满足选择条件（背包装备、属性检定）
	 * @param Choice 待校验的选项
	 * @param OutDisabledReason 若不可选，输出置灰原因（如“【力量不足 (4/6)】”或“【缺少领主烛台】”）
	 */
	UFUNCTION(BlueprintPure, Category = "Dialogue|Runtime")
	bool CanChooseOption(const FCWDialogueChoice& Choice, FString& OutDisabledReason) const;

	/**
	 * @brief 玩家执行选项决策并推进状态机
	 * @param OptionIndex 选项索引号 (0 ~ N)
	 */
	UFUNCTION(BlueprintCallable, Category = "Dialogue|Runtime")
	bool ChooseOption(int32 OptionIndex);

	/** @brief 获取当前停驻的对白节点指针 */
	const FCWDialogueNode* GetCurrentNode() const;

	/** @brief 获取当前节点下的可用分支选项列表 */
	TArray<FCWDialogueChoice> GetAvailableChoices() const;

	/** @brief 获取组装完毕的当前节点口语台词（不含强行自动拼接的姿态括号前缀） */
	UFUNCTION(BlueprintPure, Category = "Dialogue|Runtime")
	FString GetCurrentDialogueFullText() const;

	/** @brief 获取当前节点显式编写的可选舞台/神态描述（未配置则返回空字符串） */
	UFUNCTION(BlueprintPure, Category = "Dialogue|Runtime")
	FString GetCurrentDialogueNarrativeCue() const;

	/** @brief 终止当前会话并恢复玩家输入 */
	UFUNCTION(BlueprintCallable, Category = "Dialogue|Runtime")
	void EndSession();

private:
	TWeakObjectPtr<ACWNPCCharacter> CachedNPC;
	TWeakObjectPtr<APawn> CachedPlayer;

	void AdvanceToNode(FName NextNodeID);
	void DispatchEvent(FName EventTag);
};
