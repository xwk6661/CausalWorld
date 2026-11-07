// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "Framework/CWTypes.h"
#include "CWDialogueTypes.generated.h"

class ACWNPCCharacter;
class APawn;
class USpecialStatsComponent;

/**
 * @struct FDialogueChoice
 * @brief 对话分支选项结构体
 *
 * 对应类 SUDS DSL 中以星号 `*` 引导的决策选项：
 * 1. 交互分流：挂钩 Channel 1（日常直觉问答）、Channel 2（属性技能检定）、Channel 3（物证出示施压）；
 * 2. 约束门槛：支持物品持有判定 (RequiredItemID) 与 SPECIAL 属性阈值 (RequiredStatName / RequiredMinStatValue)；
 * 3. 因果伴生：支持选择后向因果世界派发事件 (EventOnSelect) 及一次性消费标记 (bOneShot)。
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FDialogueChoice
{
	GENERATED_BODY()

	/** @brief 选项唯一标识符 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FName ChoiceID = NAME_None;

	/** @brief 按钮显示的本地化文本（如“【凭证出示】出示领主银质烛台”） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FText ChoiceText;

	/** @brief 选定后跳转的目标对白节点 ID（如 :ExplainMartialLaw 或 :end） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FName TargetNodeID = NAME_None;

	/** @brief 归属的交互通道（用于 HUD 数字键映射与着色） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	EInteractionChannel Channel = EInteractionChannel::Channel1_NativeDirect;

	/** @brief 可选的前置物品约束：玩家背包中必须持有的 ItemID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FName RequiredItemID = NAME_None;

	/** @brief 可选的前置属性阈值（如力量 Strength >= 6） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	int32 RequiredMinStatValue = 0;

	/** @brief 前置检定的属性/技能名称（"Strength", "Charisma", "Agility", "Speech"） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FName RequiredStatName = NAME_None;

	/** @brief 选定后向单写者世界模拟器发射的事件标签（如 "Act.Gate.Open", "Act.Item.Fenced"） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FName EventOnSelect = NAME_None;

	/** @brief 是否为一次性选项（选择后在本会话或生命周期内置灰/隐藏） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	bool bOneShot = false;

	/** @brief 是否为退出口径（选定后立即退出对话并恢复自由控制） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	bool bIsExit = false;
};

/**
 * @struct FDialogueNode
 * @brief 对话原子节点结构体
 *
 * 承载三段式受控台词拼装规范 (A+B+C Segmented Dialogue Model)：
 * - A 段 (Attitude Prefix): 情绪姿态前缀（如【轻蔑冷笑】、【警惕按刀】）；
 * - B 段 (Core Text): 核心因果剧情台词与契约事实；
 * - C 段 (Tail Remark): 性格短促语尾（如“别怪我没提醒你”、“哼，算你识相”）。
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FDialogueNode
{
	GENERATED_BODY()

	/** @brief 节点唯一命名标识（如 Greeting, ExplainMartialLaw, ThreatenSuccess） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FName NodeID = NAME_None;

	/** @brief 说话者在 UI 顶端显示的本地化名称 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FText SpeakerName;

	/** @brief A 段：NPC 当前心理情绪状态（用于动态派生姿态前缀） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	EEmotion Emotion = EEmotion::Calm;

	/** @brief 自定义姿态前缀覆盖（若为空，则根据 Emotion 枚举自动映射） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FString CustomAttitudePrefix;

	/** @brief B 段：核心剧情台词内容 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FText DialogueText;

	/** @brief C 段：个性口吻语尾 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FText TailText;

	/** @brief 当前节点下挂载的决策分支列表 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	TArray<FDialogueChoice> Choices;

	/** @brief 是否为终结节点（展示告辞离开或关闭按钮） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	bool bIsExitNode = false;

	/** @brief 进入该节点时自动向单写者世界模拟器触发的因果事件 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FName EventOnEnter = NAME_None;

	/**
	 * @brief 按照 A+B+C 受控范式装配完整台词字符串
	 * @param bIncludeTail 是否包含 C 段语尾（支持语尾冷却抑制复读）
	 */
	FString GetFullDialogueText(bool bIncludeTail = true) const;

	/** @brief 获取 A 段情绪姿态前缀文本 */
	FString GetAttitudePrefixA() const;
};

/**
 * @class UDialogueScriptAsset
 * @brief 对白脚本资源容器
 *
 * 负责从 Content 目录下的 `.dialogue` 文本文件中解析类 SUDS DSL 语法树，
 * 构造内存节点哈希映射表 (Nodes Map)。
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UDialogueScriptAsset : public UObject
{
	GENERATED_BODY()

public:
	/** @brief 脚本资源唯一标识 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName ScriptID;

	/** @brief 默认起始对话节点 ID（缺省为 Greeting） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue")
	FName DefaultStartNodeID = FName(TEXT("Greeting"));

	/** @brief 解析完成的节点映射字典 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue")
	TMap<FName, FDialogueNode> Nodes;

	/**
	 * @brief 从项目磁盘相对路径加载并解析 DSL 文件
	 * @param FilePath 脚本相对路径（如 "Dialogue/NorthGateGuard.dialogue"）
	 */
	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool LoadFromFile(const FString& FilePath);

	/**
	 * @brief 解析原始 DSL 字符串并构建对话语法树
	 * @param ScriptContent 类 SUDS 纯文本 DSL 内容
	 */
	UFUNCTION(BlueprintCallable, Category = "Dialogue")
	bool ParseScriptText(const FString& ScriptContent);

	/** @brief 根据节点 ID 查找对应节点结构体指针 */
	const FDialogueNode* FindNode(FName NodeID) const;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDialogueNodeChanged, const FDialogueNode&, CurrentNode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDialogueSessionEnded);

/**
 * @class UDialogueSession
 * @brief 对话运行时会话状态机
 *
 * 管理单次会话的生命周期：
 * 1. 节点跳转与流转 (AdvanceToNode)；
 * 2. 选项可用性校验 (CanChooseOption: 背包物品、SPECIAL 属性门槛)；
 * 3. 语尾抑制机制 (TailCooldownTurns: 防止 NPC 每一句话都重复 C 段口头禅)；
 * 4. 因果写出口分发 (DispatchEvent: 向 UWorldSimulation 派发放行、销赃、手谕等事件)。
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UDialogueSession : public UObject
{
	GENERATED_BODY()

public:
	UDialogueSession();

	/** @brief 正在执行的对话脚本资源引用 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dialogue|Runtime")
	TObjectPtr<UDialogueScriptAsset> ActiveScript;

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
		UDialogueScriptAsset* InScript,
		FName EntryNodeID,
		ACWNPCCharacter* InNPC,
		APawn* InPlayer);

	/**
	 * @brief 校验选项是否满足选择条件（背包装备、属性检定）
	 * @param Choice 待校验的选项
	 * @param OutDisabledReason 若不可选，输出置灰原因（如“【力量不足 (4/6)】”或“【缺少领主烛台】”）
	 */
	UFUNCTION(BlueprintPure, Category = "Dialogue|Runtime")
	bool CanChooseOption(const FDialogueChoice& Choice, FString& OutDisabledReason) const;

	/**
	 * @brief 玩家执行选项决策并推进状态机
	 * @param OptionIndex 选项索引号 (0 ~ N)
	 */
	UFUNCTION(BlueprintCallable, Category = "Dialogue|Runtime")
	bool ChooseOption(int32 OptionIndex);

	/** @brief 获取当前停驻的对白节点指针 */
	const FDialogueNode* GetCurrentNode() const;

	/** @brief 获取当前节点下的可用分支选项列表 */
	TArray<FDialogueChoice> GetAvailableChoices() const;

	/** @brief 获取组装完毕的当前节点 A+B+C 完整台词 */
	UFUNCTION(BlueprintPure, Category = "Dialogue|Runtime")
	FString GetCurrentDialogueFullText() const;

	/** @brief 终止当前会话并恢复玩家输入 */
	UFUNCTION(BlueprintCallable, Category = "Dialogue|Runtime")
	void EndSession();

private:
	TWeakObjectPtr<ACWNPCCharacter> CachedNPC;
	TWeakObjectPtr<APawn> CachedPlayer;

	void AdvanceToNode(FName NextNodeID);
	void DispatchEvent(FName EventTag);
};
