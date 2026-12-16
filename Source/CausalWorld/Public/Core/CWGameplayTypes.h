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

	/** 作用目标主体 ID (如目标角色或容器实体 ID) */
	UPROPERTY(BlueprintReadOnly, Category = "WorldEvent")
	FName TargetID;

	/** 附加 JSON 结构化负载数据 */
	UPROPERTY(BlueprintReadOnly, Category = "WorldEvent")
	FString PayloadJSON;

	/**
	 * @brief [P2-5] 施害者身份是否未识别（目击者只见「一名穿制服的人」等遮蔽场景）
	 *
	 * 取代旧实现里把 InstigatorID 伪造成字符串 "Unknown" 的做法：
	 * 结构化标记可区分「真的不知道」与「恰好叫 Unknown 的实体」。
	 */
	UPROPERTY(BlueprintReadOnly, Category = "WorldEvent")
	bool bInstigatorUnidentified = false;

	/** @brief [P2-5] 派系级归因（bInstigatorUnidentified 时有效，如 Faction.Guard） */
	UPROPERTY(BlueprintReadOnly, Category = "WorldEvent")
	FName FactionInstigator = NAME_None;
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

// ==============================================================================
// 通用五维事实载荷 (从 CWSemanticTypes 收口至此，随核心世界状态长期保留)
// ==============================================================================

/** 物证真实性标签 */
UENUM(BlueprintType)
enum class ECWAuthenticityTag : uint8
{
	Authentic    UMETA(DisplayName = "真凭实据"),
	Forged_Low   UMETA(DisplayName = "劣质伪证/空口无凭"),
	Forged_High  UMETA(DisplayName = "高仿伪证")
};

/** 语义载荷承载形式类别 */
UENUM(BlueprintType)
enum class ECWPayloadType : uint8
{
	Item         UMETA(DisplayName = "实物道具"),
	Clue         UMETA(DisplayName = "情报线索"),
	WorldFact    UMETA(DisplayName = "既定世界事实")
};

/** 双轨载荷语法形式 */
UENUM(BlueprintType)
enum class ECWPayloadForm : uint8
{
	EntityItem   UMETA(DisplayName = "实物道具轨"),
	EventFact    UMETA(DisplayName = "既定事实/情报轨")
};

/** 5 维原子元组结构 */
USTRUCT(BlueprintType)
struct FCWPayloadAtomicTuple
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtomicTuple")
	FGameplayTag CategoryTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtomicTuple")
	FName SubjectEntityID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtomicTuple")
	FGameplayTag ActionOrEffectTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtomicTuple")
	FName ObjectEntityID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtomicTuple")
	FGameplayTag StateOrAuthTag;
};

/** 通用语义条目 */
USTRUCT(BlueprintType)
struct FCWSemanticEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FName EntryID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	ECWPayloadType PayloadType = ECWPayloadType::Item;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FGameplayTagContainer NativeFuncTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FCWPayloadAtomicTuple AtomicTuple;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FGameplayTag ForgeryFlawTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	bool bConcealed = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	ECWAuthenticityTag AuthenticityTag = ECWAuthenticityTag::Authentic;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	int32 StackCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FGameplayTag QuestTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	ECWPayloadForm PayloadForm = ECWPayloadForm::EntityItem;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	int32 LeveragePower = 15;

	static FCWSemanticEntry MakeItem(
		FName InID,
		const FText& InName,
		FGameplayTag CategoryTag,
		FName Subj,
		FGameplayTag ActionTag,
		FName Obj,
		FGameplayTag StateTag,
		int32 InLeverage = 15)
	{
		FCWSemanticEntry E;
		E.EntryID = InID;
		E.DisplayName = InName;
		E.PayloadType = ECWPayloadType::Item;
		E.PayloadForm = ECWPayloadForm::EntityItem;
		E.AtomicTuple.CategoryTag = CategoryTag;
		E.AtomicTuple.SubjectEntityID = Subj;
		E.AtomicTuple.ActionOrEffectTag = ActionTag;
		E.AtomicTuple.ObjectEntityID = Obj;
		E.AtomicTuple.StateOrAuthTag = StateTag;
		E.LeveragePower = InLeverage;
		return E;
	}

	static FCWSemanticEntry MakeClue(
		FName InID,
		const FText& InName,
		FGameplayTag CategoryTag,
		FName Subj,
		FGameplayTag ActionTag,
		FName Obj,
		FGameplayTag StateTag,
		int32 InLeverage = 20)
	{
		FCWSemanticEntry E;
		E.EntryID = InID;
		E.DisplayName = InName;
		E.PayloadType = ECWPayloadType::Clue;
		E.PayloadForm = ECWPayloadForm::EventFact;
		E.AtomicTuple.CategoryTag = CategoryTag;
		E.AtomicTuple.SubjectEntityID = Subj;
		E.AtomicTuple.ActionOrEffectTag = ActionTag;
		E.AtomicTuple.ObjectEntityID = Obj;
		E.AtomicTuple.StateOrAuthTag = StateTag;
		E.LeveragePower = InLeverage;
		return E;
	}

	static FCWSemanticEntry MakeFact(
		FName InID,
		const FText& InName,
		FGameplayTag CategoryTag,
		FName Subj,
		FGameplayTag ActionTag,
		FName Obj,
		FGameplayTag StateTag)
	{
		FCWSemanticEntry E;
		E.EntryID = InID;
		E.DisplayName = InName;
		E.PayloadType = ECWPayloadType::WorldFact;
		E.PayloadForm = ECWPayloadForm::EventFact;
		E.AtomicTuple.CategoryTag = CategoryTag;
		E.AtomicTuple.SubjectEntityID = Subj;
		E.AtomicTuple.ActionOrEffectTag = ActionTag;
		E.AtomicTuple.ObjectEntityID = Obj;
		E.AtomicTuple.StateOrAuthTag = StateTag;
		return E;
	}
};

// ==============================================================================
// v4.1 R2 两拍通用动作原语、派系/区域账本、封闭谓词与动态任务网络账本类型
// ==============================================================================

/**
 * @enum ECWBehaviorPrimitive
 * @brief 底层正交行为执行原语（领域无关、零剧情词汇，供动作目录与两拍/行为包统一调度）
 */
UENUM(BlueprintType)
enum class ECWBehaviorPrimitive : uint8
{
	HoldRoutine             UMETA(DisplayName = "HoldRoutine - 维持日常/工位"),
	ApproachAndInspect      UMETA(DisplayName = "ApproachAndInspect - 走近并物理查验"),
	ApproachAndEngageSocial UMETA(DisplayName = "ApproachAndEngageSocial - 走近并发起社交交涉"),
	ApproachAndRelay        UMETA(DisplayName = "ApproachAndRelay - 走近第三方传递信念/报案"),
	GuardOrLockZone         UMETA(DisplayName = "GuardOrLockZone - 接管并封锁区域"),
	EvadeOrFlee             UMETA(DisplayName = "EvadeOrFlee - 回避或逃离威胁"),
	EngageHostile           UMETA(DisplayName = "EngageHostile - 敌对交战")
};

/**
 * @enum ECWActionTargetType
 * @brief 认知动作目标类型约束（供动作目录 L1 白名单过滤与目标合法性校验）
 */
UENUM(BlueprintType)
enum class ECWActionTargetType : uint8
{
	None          UMETA(DisplayName = "无目标"),
	LivingNonSelf UMETA(DisplayName = "在场存活角色（非自身）"),
	AuthorityNPC  UMETA(DisplayName = "在场权威角色（非自身）"),
	Interactable  UMETA(DisplayName = "可交互物件/容器/尸体"),
	Zone          UMETA(DisplayName = "场景区域"),
	PlayerOnly    UMETA(DisplayName = "仅玩家")
};

/** 通用两拍动作执行原语（由原 ECWWorldVerb 演进） */
UENUM(BlueprintType)
enum class ECWTwoBeatActionType : uint8
{
	None           UMETA(DisplayName = "Action.None"),
	GrantAccess    UMETA(DisplayName = "Action.GrantAccess"),
	TransferItem   UMETA(DisplayName = "Action.TransferItem"),
	InspectTarget  UMETA(DisplayName = "Action.InspectTarget"),
	DispatchMove   UMETA(DisplayName = "Action.DispatchMove"),
	ModifyRelation UMETA(DisplayName = "Action.ModifyRelation"),
	EngageHostile  UMETA(DisplayName = "Action.EngageHostile"),
	PerformService UMETA(DisplayName = "Action.PerformService"),
	UpdateBelief   UMETA(DisplayName = "Action.UpdateBelief"),
	EngageSocial   UMETA(DisplayName = "Action.EngageSocial"),
	EvadeFlee      UMETA(DisplayName = "Action.EvadeFlee")
};

/**
 * NPC 对话与反应情绪分类（供对话会话与文本组装器使用）
 */
UENUM(BlueprintType)
enum class ECWEmotion : uint8
{
	Calm        UMETA(DisplayName = "CALM - 平静"),
	Suspicious  UMETA(DisplayName = "SUSPICIOUS - 起疑"),
	Alert       UMETA(DisplayName = "ALERT - 警告"),
	Panic       UMETA(DisplayName = "PANIC - 惊恐"),
	Greed       UMETA(DisplayName = "GREED - 贪婪"),
	Rage        UMETA(DisplayName = "RAGE - 暴怒"),
	Cooperative UMETA(DisplayName = "COOPERATIVE - 合作"),
	Defensive   UMETA(DisplayName = "DEFENSIVE - 推诿自保"),
	Fearful     UMETA(DisplayName = "FEARFUL - 畏惧"),
	Hostile     UMETA(DisplayName = "HOSTILE - 敌对")
};

/** 派系账本 (FactionLedger) */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWFactionLedger
{
	GENERATED_BODY()

	/** FactionID -> [-100, +100] */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState|Faction")
	TMap<FName, int32> PlayerReputation;

	/** "FactionA->FactionB" -> [-100, +100] */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState|Faction")
	TMap<FName, int32> FactionMatrix;
};

/** 区域状态账本记录 (ZoneStateLedger) */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWZoneStateRecord
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState|Zone")
	FName ZoneID = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState|Zone")
	FName ControllingFactionID = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState|Zone")
	FName AlertStateTag = FName(TEXT("Zone.Normal"));

	/** 封闭白名单键集的区域状态标志 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WorldState|Zone")
	TMap<FName, FString> ZoneFlags;
};

/** 封闭结构化谓词算子 (Schema v1, 只增不改) */
UENUM(BlueprintType)
enum class ECWPredicateOp : uint8
{
	EntityDead          UMETA(DisplayName = "EntityDead"),
	ContainerHasItem    UMETA(DisplayName = "ContainerHasItem"),
	ContainerHasTag     UMETA(DisplayName = "ContainerHasTag"),
	FactionRelationGE   UMETA(DisplayName = "FactionRelationGE"),
	FactionRelationLE   UMETA(DisplayName = "FactionRelationLE"),
	EntityRelationGE    UMETA(DisplayName = "EntityRelationGE"),
	NPCBeliefMatches    UMETA(DisplayName = "NPCBeliefMatches"),
	ZoneControlledBy    UMETA(DisplayName = "ZoneControlledBy"),
	ZoneFlagEquals      UMETA(DisplayName = "ZoneFlagEquals"),
	EntityStateEquals   UMETA(DisplayName = "EntityStateEquals"),
	SkillCheckPassed    UMETA(DisplayName = "SkillCheckPassed"),
	DealCompleted       UMETA(DisplayName = "DealCompleted"),
	GlobalFactPresent   UMETA(DisplayName = "GlobalFactPresent")
};

/** 封闭结构化谓词单元 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWStructuredPredicate
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	ECWPredicateOp Op = ECWPredicateOp::GlobalFactPresent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	FName SubjectID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	FName TargetID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	FName TagOrKey = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	FString ExpectedValue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	int32 Threshold = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	bool bNegate = false;
};

/** 谓词组（组内 AND，多个 Group 之间为 OR） */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWPredicateGroup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Predicate")
	TArray<FCWStructuredPredicate> Predicates;
};

/** 任务生命周期状态 */
UENUM(BlueprintType)
enum class ECWQuestLifecycle : uint8
{
	Latent   UMETA(DisplayName = "Latent"),
	Active   UMETA(DisplayName = "Active"),
	Resolved UMETA(DisplayName = "Resolved"),
	Failed   UMETA(DisplayName = "Failed")
};

/** 任务目标运行态 */
UENUM(BlueprintType)
enum class ECWQuestObjectiveState : uint8
{
	Inactive                        UMETA(DisplayName = "Inactive"),
	Active                          UMETA(DisplayName = "Active"),
	Completed                       UMETA(DisplayName = "Completed"),
	Invalidated                     UMETA(DisplayName = "Invalidated"),
	SkippedResolved                 UMETA(DisplayName = "SkippedResolved"),
	ActivePendingNarrativeCatchup   UMETA(DisplayName = "ActivePendingNarrativeCatchup")
};

/** 动态交互钩子（带失效条件） */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWDynamicInteractionHook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Hook")
	FName HookID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Hook")
	FName QuestID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Hook")
	FName TargetNPCOrPropID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Hook")
	FText PlayerOptionLabel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Hook")
	FName RequiredSkillName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Hook")
	int32 SkillCheckDC = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Hook")
	FName RequiredItemOrFactID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Hook")
	FCWStructuredPredicate OnSelectEffectPredicate;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Hook")
	TArray<FCWPredicateGroup> InvalidationPredicateGroups;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Hook")
	FText ImmediateNPCReaction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Hook")
	bool bOneShot = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Hook")
	bool bConsumed = false;
};

/** 任务目标记录（静态与动态统一表示） */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWQuestObjectiveRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Objective")
	FName ObjectiveID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Objective")
	FText LogSummary;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Objective")
	bool bIsDynamic = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Objective")
	ECWJumpablePolicy JumpablePolicy = ECWJumpablePolicy::Full;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Objective")
	ECWQuestObjectiveState State = ECWQuestObjectiveState::Active;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Objective")
	TArray<FCWPredicateGroup> CompletionPredicateGroups;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Objective")
	TArray<FCWPredicateGroup> InvalidationPredicateGroups;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Objective")
	TArray<FCWDynamicInteractionHook> InteractionHooks;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Objective")
	TArray<FCWSemanticEntry> OnSkippedDefaultFacts;
};

/** 任务实例运行时账本（存入 UCWWorldState::QuestWebLedger） */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWQuestRuntimeState
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest|Runtime")
	FName QuestID = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest|Runtime")
	ECWQuestLifecycle Lifecycle = ECWQuestLifecycle::Latent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest|Runtime")
	int32 QuestEpoch = 1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest|Runtime")
	FName ResolutionOutcomeTag = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest|Runtime")
	TArray<FCWQuestObjectiveRecord> Objectives;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest|Runtime")
	TArray<FString> DecisionHistory;
};

/** 任务图谱原子变更动作类型 */
UENUM(BlueprintType)
enum class ECWQuestMutationActionType : uint8
{
	ActivateQuest       UMETA(DisplayName = "ActivateQuest"),
	ResolveQuest        UMETA(DisplayName = "ResolveQuest"),
	FailQuest           UMETA(DisplayName = "FailQuest"),
	SatisfyObjective    UMETA(DisplayName = "SatisfyObjective"),
	InvalidateObjective UMETA(DisplayName = "InvalidateObjective"),
	SkipObjective       UMETA(DisplayName = "SkipObjective"),
	AddDynamicObjective UMETA(DisplayName = "AddDynamicObjective"),
	ConsumeHook         UMETA(DisplayName = "ConsumeHook")
};

/** 任务图谱单步原子变更 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWQuestMutationAction
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Mutation")
	ECWQuestMutationActionType ActionType = ECWQuestMutationActionType::SatisfyObjective;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Mutation")
	FName QuestID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Mutation")
	FName ObjectiveID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Mutation")
	FName HookID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Mutation")
	FName ResolutionOutcomeTag = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Mutation")
	FString ReasonOrSummary;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Mutation")
	FCWQuestObjectiveRecord NewObjective;
};

/** 跨任务因果传导信号 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWCrossQuestSignal
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Signal")
	FName TargetQuestID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Signal")
	FName SignalTag = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Signal")
	FString Summary;
};

/** 管线 A 产出的事实级可见性钩子（严禁直接写 NPC 私有信念） */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWVisibilityHook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Visibility")
	FName FactTag = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Visibility")
	FName ZoneID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Visibility")
	FName WitnessCriteria = NAME_None;
};

/** 经门禁核准提交的任务网络变更批处理 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWQuestMutationBatch
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Batch")
	FName PrimaryQuestID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Batch")
	int32 ExpectedQuestEpoch = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Batch")
	TArray<FCWQuestMutationAction> Actions;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Batch")
	TArray<FCWCrossQuestSignal> CrossQuestSignals;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Batch")
	TArray<FCWVisibilityHook> VisibilityHooks;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quest|Batch")
	TArray<FCWSemanticEntry> FactsToCommit;
};

/**
 * @enum ECWBeliefSource
 * @brief 局部认知与三层记忆来源（用于 Epistemic 溯源与抗幻觉验证）
 */
UENUM(BlueprintType)
enum class ECWBeliefSource : uint8
{
	InitialKnowledge   UMETA(DisplayName = "InitialKnowledge"),
	DirectWitness      UMETA(DisplayName = "DirectWitness"),
	HeardFromNPC       UMETA(DisplayName = "HeardFromNPC"),
	PlayerClaim        UMETA(DisplayName = "PlayerClaim"),
	PhysicalInspection UMETA(DisplayName = "PhysicalInspection")
};

/** 三层记忆层级 (Working=工作记忆 / Episodic=情景记忆 / Semantic=语义记忆) */
UENUM(BlueprintType)
enum class ECWNPCMemoryTier : uint8
{
	Working  UMETA(DisplayName = "Working"),
	Episodic UMETA(DisplayName = "Episodic"),
	Semantic UMETA(DisplayName = "Semantic")
};

/**
 * @struct FCWNPCMemoryRecord
 * @brief WP-06 三层记忆统一封闭谓词记录条目
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWNPCMemoryRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	FName MemoryID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	ECWNPCMemoryTier Tier = ECWNPCMemoryTier::Episodic;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	FCWStructuredPredicate Predicate;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	FString Summary;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	TArray<FName> ContextTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	FName LinkedQuestID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	FName LinkedFactionID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	float InitialSalience = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	float DecayRatePerGameHour = 0.02f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	int32 Severity = 25;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	double CreatedGameHours = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	int64 CreatedSeqID = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	ECWBeliefSource Source = ECWBeliefSource::DirectWitness;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	FName SourceActorID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	float Confidence = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	float StandingScore = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	bool bSettled = false;
};

/**
 * @struct FCWNPCMemoryBankSnapshot
 * @brief 单个 NPC 的三层记忆持久化账本 (Working<=16, Episodic<=64, Semantic)
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWNPCMemoryBankSnapshot
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Memory")
	TArray<FCWNPCMemoryRecord> WorkingMemories;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Memory")
	TArray<FCWNPCMemoryRecord> EpisodicMemories;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Memory")
	TArray<FCWNPCMemoryRecord> SemanticMemories;
};


