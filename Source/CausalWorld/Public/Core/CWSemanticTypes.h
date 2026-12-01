// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Core/CWGameplayTypes.h"
#include "CWSemanticTypes.generated.h"

// ==============================================================================
// 5-Slot 语义路由协议枚举体系 (TDD v2.5 / GDD v1.4)
// ==============================================================================

/**
 * 槽位 1：[T] 充分度与定性评估等级 (Four-tier sufficiency grade)
 * 用于评估玩家当前所呈递物证与话术对目标 NPC 诉求的论证充分度。
 */
UENUM(BlueprintType)
enum class ECWTier : uint8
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
enum class ECWEmotion : uint8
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
 * 槽位 4：[F] 反馈语义范畴 (Feedback semantic categories)
 * 定义 NPC 对当前交互结果所采取的行动意图与策略反馈。
 */
UENUM(BlueprintType)
enum class ECWFeedback : uint8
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
 * 槽位 5：[G] 解释断层或逻辑归因代码 (Gap or justification reason codes)
 * 解释为何产生特定反馈的底层因果逻辑理由。
 */
UENUM(BlueprintType)
enum class ECWGapReason : uint8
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
enum class ECWAuthenticityTag : uint8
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
enum class ECWPayloadType : uint8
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
enum class ECWPayloadForm : uint8
{
	/** EntityItem: 实物道具物理轨 */
	EntityItem   UMETA(DisplayName = "实物道具轨"),

	/** EventFact: 既定事实与口头情报事实轨 */
	EventFact    UMETA(DisplayName = "既定事实/情报轨")
};


/**
 * 5 维原子元组结构 (Atomic 5D tuple)
 * 替代旧版自然语言微观描述，实现精准符号化等价比照。
 */
USTRUCT(BlueprintType)
struct FCWPayloadAtomicTuple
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
struct FCWSemanticEntry
{
	GENERATED_BODY()

	/** 条目唯一全局标识符 (如 Item_Silver_Candlestick, Fact.Milestone.NorthGatePassed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FName EntryID;

	/** 载荷承载形式：道具 / 线索 / 世界事实 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	ECWPayloadType PayloadType = ECWPayloadType::Item;

	/** 用户界面友好显示名称 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FText DisplayName;

	/** 原生功能与分类标签容器 (GameplayTagContainer) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FGameplayTagContainer NativeFuncTags;

	/** 5 维原子语义元组 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FCWPayloadAtomicTuple AtomicTuple;

	/** 伪证瑕疵标签 (若是伪造证件则记录其漏洞) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FGameplayTag ForgeryFlawTag;

	/** 是否处于隐蔽状态 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	bool bConcealed = false;

	/** 真实性评定标签 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	ECWAuthenticityTag AuthenticityTag = ECWAuthenticityTag::Authentic;

	/** 堆叠数量 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	int32 StackCount = 1;

	/** 关联任务主线标签 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FGameplayTag QuestTag;

	/** 语法承载形式：实物道具轨 / 既定事实轨 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	ECWPayloadForm PayloadForm = ECWPayloadForm::EntityItem;

	/** 谈判博弈杠杆权重加成 (+15 / +25 / +35) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	int32 LeveragePower = 15;

	/** 便捷构造实物道具载荷 (EntityItem) */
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

	/** 便捷构造非实物情报线索载荷 (EventFact / Clue) */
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

	/** 便捷构造既定客观世界事实载荷 (WorldFact) */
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


/**
 * 5-Slot 语义路由输出结构 (5-Slot router output)
 * 封装 5-Slot 语义路由解析生成的结构化决策结果（Step 1 兼容路径）。
 */
USTRUCT(BlueprintType)
struct FCWRouterOutput
{
	GENERATED_BODY()

	/** 槽位 1：[T] 充分度等级 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	ECWTier Tier = ECWTier::Reject;

	/** 映射的目标行为节点别名 (如 STAY, Yield_OpenGate) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FName MappedNodeAlias = FName(TEXT("STAY"));

	/** 实际跃迁目标对话节点 ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FName TargetNodeID = NAME_None;

	/** 槽位 3：[E] NPC 显性情绪 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	ECWEmotion Emotion = ECWEmotion::Calm;

	/** 情绪标签 (GameplayTag) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FGameplayTag EmotionTag;

	/** 槽位 4：[F] 反馈语义范畴 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	ECWFeedback Feedback = ECWFeedback::FB_WRONG_NPC;

	/** 反馈语义标签 (GameplayTag) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FGameplayTag FeedbackTag;

	/** 槽位 5：[G] 解释断层原因代码 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	ECWGapReason GapReason = ECWGapReason::ReasonNoJurisdiction;

	/** 解释断层标签 (GameplayTag) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FGameplayTag GapReasonTag;

	/** 模型输出的 5-Slot 原始符号串 (如 [T:LEVERAGE][N:Yield_OpenGate]...) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FString Raw5SlotString;
};


/**
 * 单轮交涉/谈判判定结算结果 (Result of a single negotiation or interaction turn)
 */
USTRUCT(BlueprintType)
struct FCWNegotiationTurnResult
{
	GENERATED_BODY()

	/** 所采用的交互通道 (通道一/二/三) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	ECWInteractionChannel Channel = ECWInteractionChannel::Channel1_NativeDirect;

	/** 谈判难度区间归属 (稳过/临界带/稳败/把柄保底) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	ECWNegotiationBand Band = ECWNegotiationBand::GreenSuccess;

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
	FCWRouterOutput RouterOutput;
};

// ==============================================================================
// Step 2 通用开放世界 7-Slot 语义协议与筹码组合盘契约 [T][M][E][F][R][A][X]
// ==============================================================================

/**
 * 通用筹码组合盘：6 档泛用社交意图 (严禁自由打字)
 */
UENUM(BlueprintType)
enum class ECWSocialIntent : uint8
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
enum class ECWFeedbackStance : uint8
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
enum class ECWRationaleCode : uint8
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
enum class ECWWorldVerb : uint8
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
struct CAUSALWORLD_API FCWSevenSlotOutput
{
	GENERATED_BODY()

	/** [T] 充分度评估等级 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "7Slot")
	ECWTier Tier = ECWTier::Reject;

	/** [M] 目标任务节点或通用事务主题 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "7Slot")
	FName TopicOrNode = FName(TEXT("Node_None"));

	/** [E] 情绪状态 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "7Slot")
	ECWEmotion Emotion = ECWEmotion::Calm;

	/** [F] 反馈立场 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "7Slot")
	ECWFeedbackStance Feedback = ECWFeedbackStance::F_WrongNPC;

	/** [R] 理由码 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "7Slot")
	ECWRationaleCode Rationale = ECWRationaleCode::R_None;

	/** [A] 通用世界原语 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "7Slot")
	ECWWorldVerb Verb = ECWWorldVerb::None;

	/** [X] 目标实体白名单 ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "7Slot")
	FName TargetID = FName(TEXT("None"));

	/** 原始 7-Slot 紧凑字符串 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "7Slot")
	FString Raw7SlotString;

	/** 可选的实时 AI 情景化角色对白回复 ([D:...])，仅在门禁放行或立场未被改写时采信 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "7Slot")
	FString SuggestedDialogue;
};

/**
 * 筹码组合盘提交上下文 (供 ICWSemanticProvider 消费)
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWSemanticQueryContext
{
	GENERATED_BODY()

	/** 交互目标 NPC ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticQuery")
	FName TargetNPCID = NAME_None;

	/** 玩家选定的通用意图 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticQuery")
	ECWSocialIntent Intent = ECWSocialIntent::PersuadeOrNegotiate;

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
	TArray<ECWWorldVerb> AllowedVerbs;

	/** 当前活跃节点列表 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticQuery")
	TArray<FName> ActiveQuestNodes;

	/** 玩家随身持有的银币数量（只读快照） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticQuery")
	int32 PlayerCoins = 0;

	/** 玩家已探索/持有的实体与公开事实摘要（严格隔离未公开 WorldTruth） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticQuery")
	FString PlayerKnownSummary;

	/** 目标 NPC 身份、当前情绪、双层关系及在场位置情境摘要 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticQuery")
	FString NPCSituationSummary;

	/** 是否来自 Mock 开关或指定场景 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticQuery")
	FName ScenarioTag = FName(TEXT("MirehavenAbbey"));
};

/**
 * 门禁后置最终裁决 (ActionValidator 输出，供 TextAssembler 与执行器消费)
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWPostGateVerdict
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
	FCWSevenSlotOutput FinalSlots;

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

/**
 * 门禁后置二段式台词润色上下文 (Stage 2 Post-Gate Realization Input)
 * 严格仅包含 PostGate 已批准的裁决、合法显示名与受控草稿，严禁携带内部 ID 或未授权真相。
 */
USTRUCT(BlueprintType)
struct CAUSALWORLD_API FCWPostGatePolishContext
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGatePolish")
	FName TargetNPCID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGatePolish")
	FString SpeakerDisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGatePolish")
	FString NPCPersonaSummary;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGatePolish")
	ECWSocialIntent Intent = ECWSocialIntent::PersuadeOrNegotiate;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGatePolish")
	FCWPostGateVerdict AuthoritativeVerdict;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGatePolish")
	FString TargetDisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGatePolish")
	TArray<FString> AllowedChipDisplayNames;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGatePolish")
	FString DraftDialogue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostGatePolish")
	FName ScenarioTag = FName(TEXT("MirehavenAbbey"));
};
