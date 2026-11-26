// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "CWTypes.generated.h"

// ==============================================================================
// 5-Slot 语义路由协议枚举体系 (TDD v2.5 / GDD v1.4)
// ==============================================================================

/**
 * 槽位 1：[T] 充分度与定性评估等级 (Four-tier sufficiency grade)
 * 用于评估玩家当前所呈递物证与话术对目标 NPC 诉求的论证充分度。
 */
UENUM(BlueprintType)
enum class ETier : uint8
{
	/** DECISIVE: 决定性完备证据（如领主亲笔手谕对守卫，直接放行） */
	Decisive    UMETA(DisplayName = "DECISIVE - 决定性完备"),

	/** LEVERAGE: 强效支撑证据或致命把柄（如盗窃银烛台把柄，引起恐慌妥协） */
	Leverage    UMETA(DisplayName = "LEVERAGE - 强效支撑/把柄"),

	/** PARTIAL: 局部关联线索，证据单薄需配合属性补检定 */
	Partial     UMETA(DisplayName = "PARTIAL - 局部关联/线索单薄"),

	/** REJECT: 无关证据驳回或存在严重逻辑矛盾 */
	Reject      UMETA(DisplayName = "REJECT - 无关驳回/逻辑矛盾"),

	/** CONTRADICTORY: 与局部认知矛盾或欺诈拆穿 (Step 2 通用 7-Slot) */
	Contradictory UMETA(DisplayName = "CONTRADICTORY - 认知矛盾/欺诈拆穿"),

	/** INVALID_AUTH: 越权越界或资源不足拦截 (Step 2 通用 7-Slot) */
	InvalidAuth   UMETA(DisplayName = "INVALID_AUTH - 越权拦截")
};

/**
 * 槽位 3：[E] NPC 显性外部情绪表征 (External emotion displays)
 * Step 1 保持 6 档，Step 2 通用 7-Slot 扩展为 8 档（兼容 Panic/Fearful、Rage/Hostile）。
 */
UENUM(BlueprintType)
enum class EEmotion : uint8
{
	/** CALM: 平静从容，无戒备心态 */
	Calm        UMETA(DisplayName = "CALM - 平静"),

	/** SUSPICIOUS: 起疑审视，半信半疑 */
	Suspicious  UMETA(DisplayName = "SUSPICIOUS - 起疑"),

	/** ALERT: 警戒戒备，按住兵刃 */
	Alert       UMETA(DisplayName = "ALERT - 警告"),

	/** PANIC: 惊恐慌乱，心虚失态 */
	Panic       UMETA(DisplayName = "PANIC - 惊恐"),

	/** GREED: 贪婪渴望，图谋利益 */
	Greed       UMETA(DisplayName = "GREED - 贪婪"),

	/** RAGE: 暴怒敌对，拔剑相向 */
	Rage        UMETA(DisplayName = "RAGE - 暴怒"),

	/** COOPERATIVE: 商贸/结盟合作意愿 (Step 2 通用 7-Slot) */
	Cooperative UMETA(DisplayName = "COOPERATIVE - 合作"),

	/** DEFENSIVE: 推诿自保戒备 (Step 2 通用 7-Slot) */
	Defensive   UMETA(DisplayName = "DEFENSIVE - 推诿自保"),

	/** FEARFUL: 畏惧退缩（与 Panic 同义映射，Step 2 通用 7-Slot） */
	Fearful     UMETA(DisplayName = "FEARFUL - 畏惧"),

	/** HOSTILE: 敌意对抗（与 Rage 同义映射，Step 2 通用 7-Slot） */
	Hostile     UMETA(DisplayName = "HOSTILE - 敌对")
};

/**
 * @enum EStealthState
 * @brief 玩家潜行感知警戒状态 (Skyrim-style Stealth Eye Awareness State)
 * 用于驱动 HUD 潜行准星指示器、NPC 空间察知几何与顺手牵羊交互分流。
 */
UENUM(BlueprintType)
enum class EStealthState : uint8
{
	/** 隐匿状态：未被任何活跃 NPC 目击，处于安全潜行中，偷窃不触发悬赏 */
	Hidden      UMETA(DisplayName = "HIDDEN - 隐匿"),

	/** 警觉状态：附近有 NPC 处于搜索警戒或察觉到异常动静 */
	Caution     UMETA(DisplayName = "CAUTION - 警觉"),

	/** 暴露状态：已被至少一名存活 NPC 直视或暴露于视线内，偷窃必被当场捕获 */
	Detected    UMETA(DisplayName = "DETECTED - 暴露")
};

/**
 * 槽位 4：[F] 反馈语义范畴 (Feedback semantic categories)
 * 定义 NPC 对当前交互结果所采取的行动意图与策略反馈。
 */
UENUM(BlueprintType)
enum class EFeedback : uint8
{
	/** FB_01: 铁证如山，直接采信并跳过前置任务步骤 */
	FB_01           UMETA(DisplayName = "FB_01: 铁证采信_跳过前置"),

	/** FB_02: 旁证有效但不够充分，要求玩家补充口才或魅力检定 */
	FB_02           UMETA(DisplayName = "FB_02: 旁证有效_要求补检定"),

	/** FB_03: 抓住致命死穴把柄，NPC 妥协让步并给予封口补偿 */
	FB_03           UMETA(DisplayName = "FB_03: 把柄致命_妥协封口"),

	/** FB_04: 证据单薄不足为凭，要求玩家出示实质物证 */
	FB_04           UMETA(DisplayName = "FB_04: 证据单薄_要求实锤"),

	/** FB_05: 当面戳穿伪证或冒犯底线，NPC 恼羞成怒转入敌对 */
	FB_05           UMETA(DisplayName = "FB_05: 当面揭穿_敌对反扑"),

	/** FB_WRONG_NPC: 找错对象，超出该 NPC 管辖权范围，建议转交他人 */
	FB_WRONG_NPC    UMETA(DisplayName = "FB_WRONG_NPC: 无关管辖_建议转交")
};

/**
 * @enum EDispositionLevel
 * @brief NPC 对玩家或交互对象的社会关系好恶与处境态度层级 (NPC Dynamic Disposition Level)
 * 支撑 RPG 阵营声望、恩怨记忆与 0.5B 语义路由器对 NPC 心理状态的先验建模。
 */
UENUM(BlueprintType)
enum class EDispositionLevel : uint8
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
 * 槽位 5：[G] 解释断层或逻辑归因代码 (Gap or justification reason codes)
 * 解释为何产生特定反馈的底层因果逻辑理由。
 */
UENUM(BlueprintType)
enum class EGapReason : uint8
{
	/** G:NONE: 逻辑闭环完备，无需额外解释 */
	None                    UMETA(DisplayName = "G:NONE - 逻辑完备无需解释"),

	/** G:MISS_IDENTITY_LINK: 事件虽属实但缺少关键当事人身份绑定 */
	MissIdentityLink        UMETA(DisplayName = "G:MISS_IDENTITY_LINK - 证实事件但缺少责任人绑定"),

	/** G:MISS_LETHAL_STATE: 证实物证归属但缺少致命状态佐证 */
	MissLethalState         UMETA(DisplayName = "G:MISS_LETHAL_STATE - 证实归属但缺少死亡状态"),

	/** G:MISS_AUTH_SEAL: 方向基本正确但缺少官方印章或有效背书 */
	MissAuthSeal            UMETA(DisplayName = "G:MISS_AUTH_SEAL - 方向正确但缺少印章/效力"),

	/** G:REASON_RANK_FEAR: 慑于上级官方权势威压而屈服 */
	ReasonRankFear          UMETA(DisplayName = "G:REASON_RANK_FEAR - 忌惮上级权势"),

	/** G:REASON_SELF_GUILT: 自身涉案死穴被当场点破而恐慌 */
	ReasonSelfGuilt         UMETA(DisplayName = "G:REASON_SELF_GUILT - 自身涉案死穴暴露"),

	/** G:REASON_NO_JURISDICTION: 跨阵营或跨地域，无权过问此事 */
	ReasonNoJurisdiction    UMETA(DisplayName = "G:REASON_NO_JURISDICTION - 跨阵营无管辖权")
};

/**
 * 物证真实性标签 (Authenticity tag for evidence)
 * 区分物证是官方正品、粗制劣质伪证还是真假难辨的高仿伪证。
 */
UENUM(BlueprintType)
enum class EAuthenticityTag : uint8
{
	/** Authentic: 货真价实的官方实物或客观既定事实 */
	Authentic    UMETA(DisplayName = "真凭实据"),

	/** Forged_Low: 劣质伪证或口说无凭，极易被识破反噬 */
	Forged_Low   UMETA(DisplayName = "劣质伪证/空口无凭"),

	/** Forged_High: 高级精仿伪证，需高智力 NPC 才能辨析破绽 */
	Forged_High  UMETA(DisplayName = "高仿伪证")
};

/**
 * 语义载荷承载形式类别 (Payload carrier category)
 */
UENUM(BlueprintType)
enum class EPayloadType : uint8
{
	/** Item: 物理行囊中的实体道具 */
	Item         UMETA(DisplayName = "实物道具"),

	/** Clue: 探索或打听获得的非实物情报线索 */
	Clue         UMETA(DisplayName = "情报线索"),

	/** WorldFact: 世界仿真层已确立的客观因果事实 */
	WorldFact    UMETA(DisplayName = "既定世界事实")
};

/**
 * 双轨载荷语法形式 (Dual-track payload grammatical form)
 */
UENUM(BlueprintType)
enum class EPayloadForm : uint8
{
	/** EntityItem: 实物道具物理轨 */
	EntityItem   UMETA(DisplayName = "实物道具轨"),

	/** EventFact: 既定事实与口头情报事实轨 */
	EventFact    UMETA(DisplayName = "既定事实/情报轨")
};

/**
 * 任务图谱抢占式跳步收束策略 (Preemptive jump policy for quest graph nodes)
 * 当玩家提前获得后续关键线索或道具时，定义前置节点的自动化收束行为。
 */
UENUM(BlueprintType)
enum class EJumpablePolicy : uint8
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
enum class EQuestNodeState : uint8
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
enum class EChipType : uint8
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
enum class EInteractionChannel : uint8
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
enum class EAlertState : uint8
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
enum class ENegotiationBand : uint8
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

// ==============================================================================
// 核心数据结构体体系 (Structures)
// ==============================================================================

/**
 * 5 维原子元组结构 (Atomic 5D tuple)
 * 替代旧版自然语言微观描述，实现精准符号化等价比照。
 */
USTRUCT(BlueprintType)
struct FPayloadAtomicTuple
{
	GENERATED_BODY()

	/** 范畴标签 (如 Item.Valuable, Clue.Theft) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtomicTuple")
	FGameplayTag CategoryTag;

	/** 主体实体 ID (如 Player, Bailiff_Radim) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtomicTuple")
	FName SubjectEntityID;

	/** 行为或影响效应标签 (如 Act.Crime.Theft, Act.Gate.Open) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtomicTuple")
	FGameplayTag ActionOrEffectTag;

	/** 客体实体 ID (如 Guard_Greg, Item_Candlestick) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtomicTuple")
	FName ObjectEntityID;

	/** 状态或授权效力标签 (如 Auth.Official.Sealed, State.Stolen) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AtomicTuple")
	FGameplayTag StateOrAuthTag;
};

/**
 * 通用语义条目 (Universal semantic entry)
 * 统一承载开放世界中的物理道具、情报线索与既定因果事实。
 */
USTRUCT(BlueprintType)
struct FSemanticEntry
{
	GENERATED_BODY()

	/** 条目唯一全局标识符 (如 Item_Silver_Candlestick, Fact.Milestone.NorthGatePassed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FName EntryID;

	/** 载荷承载形式：道具 / 线索 / 世界事实 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	EPayloadType PayloadType = EPayloadType::Item;

	/** 用户界面友好显示名称 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FText DisplayName;

	/** 原生功能与分类标签容器 (GameplayTagContainer) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FGameplayTagContainer NativeFuncTags;

	/** 5 维原子语义元组 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FPayloadAtomicTuple AtomicTuple;

	/** 伪证瑕疵标签 (若是伪造证件则记录其漏洞) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FGameplayTag ForgeryFlawTag;

	/** 是否处于隐蔽状态 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	bool bConcealed = false;

	/** 真实性评定标签 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	EAuthenticityTag AuthenticityTag = EAuthenticityTag::Authentic;

	/** 堆叠数量 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	int32 StackCount = 1;

	/** 关联任务主线标签 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FGameplayTag QuestTag;

	/** 语法承载形式：实物道具轨 / 既定事实轨 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	EPayloadForm PayloadForm = EPayloadForm::EntityItem;

	/** 谈判博弈杠杆权重加成 (+15 / +25 / +35) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	int32 LeveragePower = 15;

	/** 便捷构造实物道具载荷 (EntityItem) */
	static FSemanticEntry MakeItem(
		FName InID,
		const FText& InName,
		FGameplayTag CategoryTag,
		FName Subj,
		FGameplayTag ActionTag,
		FName Obj,
		FGameplayTag StateTag,
		int32 InLeverage = 15)
	{
		FSemanticEntry E;
		E.EntryID = InID;
		E.DisplayName = InName;
		E.PayloadType = EPayloadType::Item;
		E.PayloadForm = EPayloadForm::EntityItem;
		E.AtomicTuple.CategoryTag = CategoryTag;
		E.AtomicTuple.SubjectEntityID = Subj;
		E.AtomicTuple.ActionOrEffectTag = ActionTag;
		E.AtomicTuple.ObjectEntityID = Obj;
		E.AtomicTuple.StateOrAuthTag = StateTag;
		E.LeveragePower = InLeverage;
		return E;
	}

	/** 便捷构造非实物情报线索载荷 (EventFact / Clue) */
	static FSemanticEntry MakeClue(
		FName InID,
		const FText& InName,
		FGameplayTag CategoryTag,
		FName Subj,
		FGameplayTag ActionTag,
		FName Obj,
		FGameplayTag StateTag,
		int32 InLeverage = 20)
	{
		FSemanticEntry E;
		E.EntryID = InID;
		E.DisplayName = InName;
		E.PayloadType = EPayloadType::Clue;
		E.PayloadForm = EPayloadForm::EventFact;
		E.AtomicTuple.CategoryTag = CategoryTag;
		E.AtomicTuple.SubjectEntityID = Subj;
		E.AtomicTuple.ActionOrEffectTag = ActionTag;
		E.AtomicTuple.ObjectEntityID = Obj;
		E.AtomicTuple.StateOrAuthTag = StateTag;
		E.LeveragePower = InLeverage;
		return E;
	}

	/** 便捷构造既定客观世界事实载荷 (WorldFact) */
	static FSemanticEntry MakeFact(
		FName InID,
		const FText& InName,
		FGameplayTag CategoryTag,
		FName Subj,
		FGameplayTag ActionTag,
		FName Obj,
		FGameplayTag StateTag)
	{
		FSemanticEntry E;
		E.EntryID = InID;
		E.DisplayName = InName;
		E.PayloadType = EPayloadType::WorldFact;
		E.PayloadForm = EPayloadForm::EventFact;
		E.AtomicTuple.CategoryTag = CategoryTag;
		E.AtomicTuple.SubjectEntityID = Subj;
		E.AtomicTuple.ActionOrEffectTag = ActionTag;
		E.AtomicTuple.ObjectEntityID = Obj;
		E.AtomicTuple.StateOrAuthTag = StateTag;
		return E;
	}
};

/**
 * NPC 情境记忆条目 (Episodic memory entry)
 * 记录历史受创、被盗、受贿事件，动态驱动 NPC 态度转变。
 */
USTRUCT(BlueprintType)
struct FMemoryEntry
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
 * 5-Slot 语义路由输出结构 (5-Slot router output)
 * 封装本地 0.5B 小模型解析生成的结构化决策结果。
 */
USTRUCT(BlueprintType)
struct FRouterOutput
{
	GENERATED_BODY()

	/** 槽位 1：[T] 充分度等级 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	ETier Tier = ETier::Reject;

	/** 映射的目标行为节点别名 (如 STAY, Yield_OpenGate) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FName MappedNodeAlias = FName(TEXT("STAY"));

	/** 实际跃迁目标对话节点 ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FName TargetNodeID = NAME_None;

	/** 槽位 3：[E] NPC 显性情绪 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	EEmotion Emotion = EEmotion::Calm;

	/** 情绪标签 (GameplayTag) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FGameplayTag EmotionTag;

	/** 槽位 4：[F] 反馈语义范畴 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	EFeedback Feedback = EFeedback::FB_WRONG_NPC;

	/** 反馈语义标签 (GameplayTag) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FGameplayTag FeedbackTag;

	/** 槽位 5：[G] 解释断层原因代码 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	EGapReason GapReason = EGapReason::ReasonNoJurisdiction;

	/** 解释断层标签 (GameplayTag) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FGameplayTag GapReasonTag;

	/** 模型输出的 5-Slot 原始符号串 (如 [T:LEVERAGE][N:Yield_OpenGate]...) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FString Raw5SlotString;
};

/**
 * 单写者世界因果事件结构 (Immutable world event)
 * 由 UWorldSimulation 发射的全局不可变事实日志。
 */
USTRUCT(BlueprintType)
struct FWorldEvent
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
struct FItemStack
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

	FItemStack() = default;

	FItemStack(FName InID, int32 InCount, bool bInStolen = false, FName InOwner = NAME_None, float InWeight = 1.0f, int32 InValue = 10, bool bInPlanted = false, bool bInCanPlant = false)
		: ItemID(InID), Count(InCount), bIsStolen(bInStolen), OriginalOwnerID(InOwner), UnitWeight(InWeight), UnitValue(InValue), bIsPlanted(bInPlanted), bCanPlant(bInCanPlant)
	{}

	bool operator==(const FItemStack& Other) const
	{
		return ItemID == Other.ItemID && Count == Other.Count && bIsStolen == Other.bIsStolen && OriginalOwnerID == Other.OriginalOwnerID;
	}
};

/**
 * @struct FCWItemUtils
 * @brief 因果世界全局物品与文本工具库
 */
struct CAUSALWORLD_API FCWItemUtils
{
	/**
	 * @brief 获取物品的本地化友好显示名称（将底层 ItemID 转换为游戏内文本）
	 * @param ItemID 物品全局唯一标识符
	 * @return 玩家可见的本地化物品名称（如“领主银质烛台”）
	 */
	static FText GetItemDisplayName(FName ItemID);
};

/**
 * 开放世界实体增量持久化记录 (Incremental actor delta record)
 * 记录大世界中道具是否被拾取、是否被移位，避免保存整个场景的冗余状态。
 */
USTRUCT(BlueprintType)
struct FActorDeltaRecord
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
 * 物品堆叠数组包装结构 (Wrapper for TArray<FItemStack>)
 * 允许在 UE 反射体系中作为 TMap 的 Value 进行反射与蓝图暴露。
 */
USTRUCT(BlueprintType)
struct FItemStackContainer
{
	GENERATED_BODY()

	/** 容器内物品堆叠清单 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemStackContainer")
	TArray<FItemStack> Stacks;
};

/**
 * 增量世界持久化存档负载数据 (Incremental world delta save file payload)
 */
USTRUCT(BlueprintType)
struct FWorldDeltaSave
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
	TMap<FName, FItemStackContainer> Containers;

	/** 全域悬赏账本 (EntityID -> Bounty) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	TMap<FName, int32> BountyLedger;

	/** 实体位姿与拾取增量变动列表 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	TArray<FActorDeltaRecord> ActorDeltas;
};

/**
 * 单轮交涉/谈判判定结算结果 (Result of a single negotiation or interaction turn)
 */
USTRUCT(BlueprintType)
struct FNegotiationTurnResult
{
	GENERATED_BODY()

	/** 所采用的交互通道 (通道一/二/三) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	EInteractionChannel Channel = EInteractionChannel::Channel1_NativeDirect;

	/** 谈判难度区间归属 (稳过/临界带/稳败/把柄保底) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	ENegotiationBand Band = ENegotiationBand::GreenSuccess;

	/** 是否通过判定 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	bool bPassed = false;

	/** 成功概率 (0.0 ~ 1.0) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	float SuccessProbability = 1.0f;

	/** 经过筹码抵扣后的最终判定难度阈值 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	int32 FinalThreshold = 0;

	/** 归一化综合增益量 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	int32 DeltaNorm = 0;

	/** 是否触发了把柄保底机制 (避免翻脸，软性提示) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	bool bTriggeredFloorProtection = false;

	/** 装配生成的受控台词文本 (A姿态+B台词+C性格) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	FString ControlledDialogue;

	/** 5-Slot 路由器输出明细 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	FRouterOutput RouterOutput;
};

// ==============================================================================
// Step 2 通用开放世界 7-Slot 语义协议与筹码组合盘契约 [T][M][E][F][R][A][X]
// ==============================================================================

/**
 * 通用筹码组合盘：6 档泛用社交意图 (严禁自由打字)
 */
UENUM(BlueprintType)
enum class ESocialIntent : uint8
{
	RequestAccess       UMETA(DisplayName = "求通行/开锁 (RequestAccess)"),
	TradeOrOffer        UMETA(DisplayName = "交易/贿赂 (TradeOrOffer)"),
	PersuadeOrNegotiate UMETA(DisplayName = "说服/谈判 (PersuadeOrNegotiate)"),
	IntimidateOrExtort  UMETA(DisplayName = "威吓/勒索 (IntimidateOrExtort)"),
	ExposeOrAccuse      UMETA(DisplayName = "揭发/指控/举报 (ExposeOrAccuse)"),
	RequestService      UMETA(DisplayName = "请求专业服务 (RequestService)")
};

/**
 * 槽位 4：[F] Step 2 通用反馈立场 (7 档)
 */
UENUM(BlueprintType)
enum class EFeedbackStance : uint8
{
	F_GrantAccess     UMETA(DisplayName = "F_GRANT_ACCESS - 采信放行/执行"),
	F_AskGap          UMETA(DisplayName = "F_ASK_GAP - 指出缺失条件"),
	F_BlackmailYield  UMETA(DisplayName = "F_BLACKMAIL_YIELD - 把柄受迫妥协"),
	F_ExposeLie       UMETA(DisplayName = "F_EXPOSE_LIE - 拆穿伪证/谎言"),
	F_DenyRule        UMETA(DisplayName = "F_DENY_RULE - 权限或资源拒绝"),
	F_RedirectAlt     UMETA(DisplayName = "F_REDIRECT_ALT - 失效路径改道引导"),
	F_WrongNPC        UMETA(DisplayName = "F_WRONG_NPC - 非管辖目标")
};

/**
 * 槽位 5：[R] Step 2 通用理由码 (13 档：7 通用 + 6 M1 兼容)
 */
UENUM(BlueprintType)
enum class ERationaleCode : uint8
{
	R_None                    UMETA(DisplayName = "R_NONE"),
	R_MissingEvidenceOrItem   UMETA(DisplayName = "R_MISSING_EVIDENCE_OR_ITEM"),
	R_UnmetPrerequisite       UMETA(DisplayName = "R_UNMET_PREREQUISITE"),
	R_LowDisposition          UMETA(DisplayName = "R_LOW_DISPOSITION"),
	R_ContradictsBelief       UMETA(DisplayName = "R_CONTRADICTS_BELIEF"),
	R_InsufficientResources   UMETA(DisplayName = "R_INSUFFICIENT_RESOURCES"),
	R_UnauthorizedAction      UMETA(DisplayName = "R_UNAUTHORIZED_ACTION"),
	// M1 兼容码
	G_MissIdentityLink        UMETA(DisplayName = "G_MISS_IDENTITY_LINK"),
	G_MissLethalState         UMETA(DisplayName = "G_MISS_LETHAL_STATE"),
	G_MissAuthSeal            UMETA(DisplayName = "G_MISS_AUTH_SEAL"),
	G_ReasonRankFear          UMETA(DisplayName = "G_REASON_RANK_FEAR"),
	G_ReasonSelfGuilt         UMETA(DisplayName = "G_REASON_SELF_GUILT"),
	G_ReasonNoJurisdiction    UMETA(DisplayName = "G_REASON_NO_JURISDICTION")
};

/**
 * 槽位 6：[A] Step 2 9 档通用开放世界原语 (World Verbs)
 */
UENUM(BlueprintType)
enum class EWorldVerb : uint8
{
	None           UMETA(DisplayName = "Verb.None"),
	GrantAccess    UMETA(DisplayName = "Verb.GrantAccess"),
	TransferItem   UMETA(DisplayName = "Verb.TransferItem"),
	InspectTarget  UMETA(DisplayName = "Verb.InspectTarget"),
	DispatchMove   UMETA(DisplayName = "Verb.DispatchMove"),
	ModifyRelation UMETA(DisplayName = "Verb.ModifyRelation"),
	EngageHostile  UMETA(DisplayName = "Verb.EngageHostile"),
	PerformService UMETA(DisplayName = "Verb.PerformService"),
	UpdateBelief   UMETA(DisplayName = "Verb.UpdateBelief")
};

/**
 * 通用 7-Slot 语义路由结构 [T][M][E][F][R][A][X]
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FSevenSlotOutput
{
	GENERATED_BODY()

	/** [T] 充分度评估等级 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "7Slot")
	ETier Tier = ETier::Reject;

	/** [M] 目标任务节点或通用事务主题 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "7Slot")
	FName TopicOrNode = FName(TEXT("Node_None"));

	/** [E] 情绪状态 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "7Slot")
	EEmotion Emotion = EEmotion::Calm;

	/** [F] 反馈立场 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "7Slot")
	EFeedbackStance Feedback = EFeedbackStance::F_WrongNPC;

	/** [R] 理由码 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "7Slot")
	ERationaleCode Rationale = ERationaleCode::R_None;

	/** [A] 通用世界原语 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "7Slot")
	EWorldVerb Verb = EWorldVerb::None;

	/** [X] 目标实体白名单 ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "7Slot")
	FName TargetID = FName(TEXT("None"));

	/** 原始 7-Slot 紧凑字符串 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "7Slot")
	FString Raw7SlotString;
};

/**
 * 筹码组合盘提交上下文 (供 ISemanticProvider 消费)
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FSemanticQueryContext
{
	GENERATED_BODY()

	/** 交互目标 NPC ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticQuery")
	FName TargetNPCID = NAME_None;

	/** 玩家选定的通用意图 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticQuery")
	ESocialIntent Intent = ESocialIntent::PersuadeOrNegotiate;

	/** 玩家从背包/已知事实点选的 0~2 个筹码 ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticQuery")
	TArray<FName> SelectedChipIDs;

	/** 可选目标实体 ID (NPC / Gate / Zone / Item) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticQuery")
	FName OptionalTargetID = FName(TEXT("None"));

	/** 目标 NPC 当前可公开认知摘要（严格隔离 WorldTruth） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticQuery")
	TMap<FName, FString> VisibleNPCBeliefs;

	/** 目标 NPC 授权的动作原语白名单 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticQuery")
	TArray<EWorldVerb> AllowedVerbs;

	/** 当前活跃节点列表 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticQuery")
	TArray<FName> ActiveQuestNodes;

	/** 玩家随身持有的银币数量（只读快照） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticQuery")
	int32 PlayerCoins = 0;

	/** 是否来自 Mock 开关或指定场景 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticQuery")
	FName ScenarioTag = FName(TEXT("MirehavenAbbey"));
};

/**
 * 门禁后置最终裁决 (ActionValidator 输出，供 TextAssembler 与执行器消费)
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FPostGateVerdict
{
	GENERATED_BODY()

	/** 是否通过门禁校验 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGate")
	bool bAllowed = false;

	/** 是否触发了硬/软门禁越权拦截或覆写 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGate")
	bool bInterceptedByGate = false;

	/** 拦截原因描述（供 Telemetry 与调试日志使用） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGate")
	FString InterceptReason;

	/** 经门禁修正后的最终 7-Slot 协议结果 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGate")
	FSevenSlotOutput FinalSlots;

	/** 是否需要两拍物理延迟演出 (InspectTarget / DispatchMove / EngageHostile) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGate")
	bool bRequiresTwoBeat = false;

	/** 软门禁拆穿伪证时是否没收伪证 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGate")
	bool bConfiscateForgedItem = false;

	/** 需扣除的玩家货币或交易成本 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGate")
	int32 CoinCost = 0;

	/** 门禁裁决触发的额外悬赏增量 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGate")
	int32 BountyDelta = 0;

	/** 若裁决需要写回的局部认知键 (如 Belief.Vael.SuspectsPoison) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGate")
	TMap<FName, FString> BeliefUpdates;
};
