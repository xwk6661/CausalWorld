// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "CWGameplayTypes.generated.h"

// ==============================================================================
// 潜行、阵营态度、任务跳步、物品堆叠与世界事件通用基础类型
// ==============================================================================

/**
 * @enum ECWStealthState
 * @brief 玩家潜行感知警戒状态 (Skyrim-style Stealth Eye Awareness State)
 * 用于驱动 HUD 潜行准星指示器、NPC 空间察知几何与顺手牵羊交互分流。
 */
UENUM(BlueprintType)
enum class ECWStealthState : uint8
{
	/** 隐匿状态：未被任何活跃 NPC 目击，处于安全潜行中，偷窃不触发悬赏 */
	Hidden      UMETA(DisplayName = "HIDDEN - 隐匿"),

	/** 警觉状态：附近有 NPC 处于搜索警戒或察觉到异常动静 */
	Caution     UMETA(DisplayName = "CAUTION - 警觉"),

	/** 暴露状态：已被至少一名存活 NPC 直视或暴露于视线内，偷窃必被当场捕获 */
	Detected    UMETA(DisplayName = "DETECTED - 暴露")
};


/**
 * @enum ECWDispositionLevel
 * @brief NPC 对玩家或交互对象的社会关系好恶与处境态度层级 (NPC Dynamic Disposition Level)
 * 支撑 RPG 阵营声望、恩怨记忆与 0.5B 语义路由器对 NPC 心理状态的先验建模。
 */
UENUM(BlueprintType)
enum class ECWDispositionLevel : uint8
{
	/** 友善盟友：高度信任，提供内幕线索、大幅交易优惠与直接通关支持 */
	Friendly     UMETA(DisplayName = "友善盟友"),

	/** 中立公办：秉公办事，遵循标准交涉难度与常规市价 */
	Neutral      UMETA(DisplayName = "中立公办"),

	/** 起疑戒备：心怀戒心，交涉难度增加，需要强效物证或更高属性 */
	Suspicious   UMETA(DisplayName = "起疑戒备"),

	/** 敌对反感：仇视反感，拒绝常规交涉，除非出示致命把柄封口 */
	Hostile      UMETA(DisplayName = "敌对反感"),

	/** 威慑屈服：受力量威压或把柄死穴逼迫，不得不妥协配合 */
	Intimidated  UMETA(DisplayName = "威慑屈服")
};


/**
 * 任务图谱抢占式跳步收束策略 (Preemptive jump policy for quest graph nodes)
 * 当玩家提前获得后续关键线索或道具时，定义前置节点的自动化收束行为。
 */
UENUM(BlueprintType)
enum class ECWJumpablePolicy : uint8
{
	/** Full: 常规跑腿节点，前置条件被跳过时整段收束完成 */
	Full        UMETA(DisplayName = "常规跑腿·整段跳过"),

	/** Partial: 关键叙事锚点，保留节点但在对白中重写原由 */
	Partial     UMETA(DisplayName = "叙事锚点·保留并重写原由"),

	/** Forbidden: 剧情硬性约束，严禁跳步，必须按部就班完成 */
	Forbidden   UMETA(DisplayName = "不可跳步·强制前置插入")
};

/**
 * 任务节点运行时生命周期状态 (Quest node runtime lifecycle state)
 */
UENUM(BlueprintType)
enum class ECWQuestNodeState : uint8
{
	/** 未激活 */
	Inactive                            UMETA(DisplayName = "未激活"),

	/** 当前进行中 */
	Active                              UMETA(DisplayName = "当前激活"),

	/** 已顺利达成 */
	Completed                           UMETA(DisplayName = "已达成"),

	/** 已失败 */
	Failed                              UMETA(DisplayName = "已失败"),

	/** 因提前完成后续步骤而跳步收束 */
	Skipped_Resolved                    UMETA(DisplayName = "跳步收束"),

	/** 待叙事逻辑补接 */
	Active_PendingNarrativeCatchup      UMETA(DisplayName = "待叙事补接")
};

/**
 * 三区段谈判临界博弈筹码分类 (Chip categories for three-tier negotiation game)
 */
UENUM(BlueprintType)
enum class ECWChipType : uint8
{
	/** Situational: 时机、环境与既定事实等情境筹码 */
	Situational     UMETA(DisplayName = "情境筹码: 时机与环境事实"),

	/** TraitMatched: 针对目标 NPC 性格弱点的针对性特质筹码 */
	TraitMatched    UMETA(DisplayName = "特质筹码: 针对NPC特质弱点"),

	/** LeveragePayload: 通道三递交之强效旁证或致命把柄筹码 */
	LeveragePayload UMETA(DisplayName = "凭证筹码: 通道三递交之有效旁证/把柄")
};

/**
 * 交互通道分流分类 (Three-channel interaction routing classification)
 * 实现 0 模型开销保底与按需调用大模型。
 */
UENUM(BlueprintType)
enum class ECWInteractionChannel : uint8
{
	/** 通道一: 原生确定性常规交涉/寒暄/购买 (0 模型开销) */
	Channel1_NativeDirect     UMETA(DisplayName = "通道一: 原生确定性/常规交互 (0模型开销)"),

	/** 通道二: 基于力量/敏捷/魅力等 SPECIAL 属性检定 (0 模型开销) */
	Channel2_AttributeCheck   UMETA(DisplayName = "通道二: SPECIAL属性检定 (0模型开销)"),

	/** 通道三: 复合凭证呈递/把柄博弈 (三区段临界判定或 0.5B 语义路由) */
	Channel3_EvidenceLeverage UMETA(DisplayName = "通道三: 复合凭证/把柄博弈 (三区段临界博弈)")
};

/**
 * 原生四档警戒状态 (Four-stage native alert levels)
 */
UENUM(BlueprintType)
enum class ECWAlertState : uint8
{
	/** 隐蔽: 警戒度 0 */
	Hidden      UMETA(DisplayName = "隐蔽 (0)"),

	/** 警觉: 警戒度 1-99，怀疑有人但未实锤 */
	Caution     UMETA(DisplayName = "警觉 (1-99)"),

	/** 察觉: 警戒度 100，完全发现目标 */
	Detected    UMETA(DisplayName = "察觉 (100)"),

	/** 交战危险: 拔刀近战追击 */
	Danger      UMETA(DisplayName = "交战危险")
};

/**
 * 三区段谈判评估区域 (Three-section negotiation evaluation band)
 */
UENUM(BlueprintType)
enum class ECWNegotiationBand : uint8
{
	/** 绝对稳过区: 难度大幅低于玩家能力，100% 成功 */
	GreenSuccess            UMETA(DisplayName = "绝对稳过区 (100%成功)"),

	/** 临界博弈带: 势均力敌，基于存档种子执行防 S/L 伪随机判定 */
	StalemateBand           UMETA(DisplayName = "临界博弈带 (防S/L掷骰)"),

	/** 绝对稳败区: 条件相差过大，必定驳回 */
	RedFailure              UMETA(DisplayName = "绝对稳败区"),

	/** 把柄保底保护: 虽判定失败但把柄有效，NPC 妥协暗示而非翻脸 */
	FloorProtectionFallback UMETA(DisplayName = "把柄保底保护 (软性引导)")
};


/**
 * NPC 情境记忆条目 (Episodic memory entry)
 * 记录历史受创、被盗、受贿事件，动态驱动 NPC 态度转变。
 */
USTRUCT(BlueprintType)
struct FCWMemoryEntry
{
	GENERATED_BODY()

	/** 事件发生的现实时间戳 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	int64 Timestamp = 0;

	/** 事件关联主体 ID (如 Player) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	FName SubjectID;

	/** 事件因果标签 (如 Act.Crime.Theft, Act.Crime.Assault) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	FGameplayTag EventTag;

	/** 事件文本描述或本地化简述 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	FText Description;

	/** 严重度梯次：100(生死背叛), 80(重大盗窃), 60(把柄), 50(摩擦) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	int32 Severity = 50;

	/** 关联的任务唯一 ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	FName LinkedQuestID;

	/** 绑定的行为包修饰 ID 列表 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	TArray<FName> MemoryBehaviorModifiers;
};


/**
 * 单写者世界因果事件结构 (Immutable world event)
 * 由 UCWWorldSimulation 发射的全局不可变事实日志。
 */
USTRUCT(BlueprintType)
struct FCWWorldEvent
{
	GENERATED_BODY()

	/** 单调递增事件序列 ID */
	UPROPERTY(BlueprintReadOnly, Category = "WorldEvent")
	int64 EventSeqID = 0;

	/** 事件产生的高精度秒级时间戳 */
	UPROPERTY(BlueprintReadOnly, Category = "WorldEvent")
	double Timestamp = 0.0;

	/** 事件分类与因果标签 (如 Act.Item.Transferred, Act.Gate.Open) */
	UPROPERTY(BlueprintReadOnly, Category = "WorldEvent")
	FGameplayTag EventTag;

	/** 发起者主体 ID (如 Player, System) */
	UPROPERTY(BlueprintReadOnly, Category = "WorldEvent")
	FName InstigatorID;

	/** 作用目标主体 ID (如 Guard_Greg, Container_Fritz) */
	UPROPERTY(BlueprintReadOnly, Category = "WorldEvent")
	FName TargetID;

	/** 附加 JSON 结构化负载数据 */
	UPROPERTY(BlueprintReadOnly, Category = "WorldEvent")
	FString PayloadJSON;
};

/**
 * 上古卷轴风格容器物品堆叠 (Elder-Scrolls-style item stack)
 * 记录单件重量、单价、盗窃红标与原始所有者。
 */
USTRUCT(BlueprintType)
struct FCWItemStack
{
	GENERATED_BODY()

	/** 物品唯一静态 ID (如 Item_Silver_Candlestick, Item_Potion_Health) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemStack")
	FName ItemID = NAME_None;

	/** 堆叠数量 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemStack")
	int32 Count = 0;

	/** 是否属于红标赃物 (窃取自他人且未在黑市洗白) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemStack")
	bool bIsStolen = false;

	/** 物品的合法原始拥有者 ID (用于盗窃判定与守卫物归原主) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemStack")
	FName OriginalOwnerID = NAME_None;

	/** 单件物理重量 (千克)，用于 SPECIAL 负重系统计算 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemStack")
	float UnitWeight = 1.0f;

	/** 单件标准基准金币价值 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemStack")
	int32 UnitValue = 10;

	/** 是否为玩家反向塞入他人随身口袋的栽赃物 (Step 2 PlantItem) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemStack")
	bool bIsPlanted = false;

	/** 是否允许通过潜行背身交互塞入他人随身口袋 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemStack")
	bool bCanPlant = false;

	FCWItemStack() = default;

	FCWItemStack(FName InID, int32 InCount, bool bInStolen = false, FName InOwner = NAME_None, float InWeight = 1.0f, int32 InValue = 10, bool bInPlanted = false, bool bInCanPlant = false)
		: ItemID(InID), Count(InCount), bIsStolen(bInStolen), OriginalOwnerID(InOwner), UnitWeight(InWeight), UnitValue(InValue), bIsPlanted(bInPlanted), bCanPlant(bInCanPlant)
	{}

	bool operator==(const FCWItemStack& Other) const
	{
		return ItemID == Other.ItemID && Count == Other.Count && bIsStolen == Other.bIsStolen && OriginalOwnerID == Other.OriginalOwnerID;
	}
};

/**
 * @enum ECWItemCategory
 * @brief 物品大类枚举（用于商业化背包分类筛选与检视标签）
 */
UENUM(BlueprintType)
enum class ECWItemCategory : uint8
{
	Consumable UMETA(DisplayName = "药剂与补给"),
	Document   UMETA(DisplayName = "文书与密信"),
	Evidence   UMETA(DisplayName = "物证与钥匙"),
	Misc       UMETA(DisplayName = "财货与器具")
};

/**
 * @enum ECWItemRarity
 * @brief 物品稀有度 / 剧情关键度（驱动格子边框与检视标题色调）
 */
UENUM(BlueprintType)
enum class ECWItemRarity : uint8
{
	Common   UMETA(DisplayName = "寻常"),
	Uncommon UMETA(DisplayName = "精良"),
	Rare     UMETA(DisplayName = "珍稀"),
	KeyItem  UMETA(DisplayName = "关键要物")
};

/**
 * @struct FCWItemMetadata
 * @brief 物品展示与UI元数据（名称、详述、分类、稀有度、占位图标符号与配色）
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWItemMetadata
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemMeta")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemMeta")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemMeta")
	ECWItemCategory Category = ECWItemCategory::Misc;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemMeta")
	ECWItemRarity Rarity = ECWItemRarity::Common;

	/** @brief 占位图标印记字符（如 药/粮/币/钥/函/毒/匣/证 等） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemMeta")
	FString IconGlyph = TEXT("物");

	/** @brief 占位图标徽章底色 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemMeta")
	FLinearColor IconColor = FLinearColor(0.55f, 0.62f, 0.72f, 1.0f);

	/** @brief 是否可在背包内点击使用/消耗（包含直接阅读类文书） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemMeta")
	bool bUsable = false;

	/** @brief 是否为可打开阅读弹窗的文书/契约/线索纸页 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemMeta")
	bool bReadable = false;
};

/**
 * @struct FCWItemUtils
 * @brief 因果世界全局物品与文本工具库
 */
struct CAUSALWORLD_API FCWItemUtils
{
	/**
	 * @brief 获取物品完整 UI 元数据（名称、详述、分类、稀有度与占位图标配置）
	 */
	static FCWItemMetadata GetItemMetadata(FName ItemID);

	/**
	 * @brief 获取物品的本地化友好显示名称（将底层 ItemID 转换为游戏内文本）
	 * @param ItemID 物品全局唯一标识符
	 * @return 玩家可见的本地化物品名称（如“领主银质烛台”）
	 */
	static FText GetItemDisplayName(FName ItemID);

	/**
	 * @brief 获取物品在背包检视区展示的详细文字描述
	 */
	static FText GetItemDescription(FName ItemID);
};

/**
 * 开放世界实体增量持久化记录 (Incremental actor delta record)
 * 记录大世界中道具是否被拾取、是否被移位，避免保存整个场景的冗余状态。
 */
USTRUCT(BlueprintType)
struct FCWActorDeltaRecord
{
	GENERATED_BODY()

	/** 实体的全局持久化 GUID / 唯一标识名称 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	FName ActorPersistentID = NAME_None;

	/** 是否已被拾取进背包 (被拾取后场景原生生成物将被隐藏销毁) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	bool bPickedUp = false;

	/** 物理位姿是否被玩家推动或抛掷移位 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	bool bPositionModified = false;

	/** 移位后的世界坐标 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	FVector ModifiedLocation = FVector::ZeroVector;

	/** 移位后的世界旋转角 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	FRotator ModifiedRotation = FRotator::ZeroRotator;
};

/**
 * 物品堆叠数组包装结构 (Wrapper for TArray<FCWItemStack>)
 * 允许在 UE 反射体系中作为 TMap 的 Value 进行反射与蓝图暴露。
 */
USTRUCT(BlueprintType)
struct FCWItemStackContainer
{
	GENERATED_BODY()

	/** 容器内物品堆叠清单 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemStackContainer")
	TArray<FCWItemStack> Stacks;
};

/**
 * 增量世界持久化存档负载数据 (Incremental world delta save file payload)
 */
USTRUCT(BlueprintType)
struct FCWWorldDeltaSave
{
	GENERATED_BODY()

	/** 存档现实时间戳 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	int64 SaveTimestamp = 0;

	/** 存档槽位名称 (如 DeltaSave_Slot0, AutoSave_01) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	FString SaveSlotName = TEXT("DeltaSave_Slot0");

	/** 全图容器物品账本 (ContainerID -> Stacks) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	TMap<FName, FCWItemStackContainer> Containers;

	/** 全域悬赏账本 (EntityID -> Bounty) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	TMap<FName, int32> BountyLedger;

	/** 实体位姿与拾取增量变动列表 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	TArray<FCWActorDeltaRecord> ActorDeltas;
};

