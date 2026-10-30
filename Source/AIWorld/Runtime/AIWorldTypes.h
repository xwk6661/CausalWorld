// Copyright AIWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "AIWorldTypes.generated.h"

// ---------------------------------------------------------------------------
// 5-Slot Routing Protocol Enums (TDD v2.5 / GDD v1.4)
// ---------------------------------------------------------------------------

/** Slot 1: [T] Four-tier sufficiency grade */
UENUM(BlueprintType)
enum class ETier : uint8
{
	Decisive    UMETA(DisplayName = "DECISIVE - 决定性完备"),
	Leverage    UMETA(DisplayName = "LEVERAGE - 强效支撑/把柄"),
	Partial     UMETA(DisplayName = "PARTIAL - 局部关联/线索单薄"),
	Reject      UMETA(DisplayName = "REJECT - 无关驳回/逻辑矛盾")
};

/** Slot 3: [E] Six external emotion displays */
UENUM(BlueprintType)
enum class EEmotion : uint8
{
	Calm        UMETA(DisplayName = "CALM - 平静"),
	Suspicious  UMETA(DisplayName = "SUSPICIOUS - 起疑"),
	Alert       UMETA(DisplayName = "ALERT - 警告"),
	Panic       UMETA(DisplayName = "PANIC - 惊恐"),
	Greed       UMETA(DisplayName = "GREED - 贪婪"),
	Rage        UMETA(DisplayName = "RAGE - 暴怒")
};

/** Slot 4: [F] Feedback semantic categories */
UENUM(BlueprintType)
enum class EFeedback : uint8
{
	FB_01           UMETA(DisplayName = "FB_01: 铁证采信_跳过前置"),
	FB_02           UMETA(DisplayName = "FB_02: 旁证有效_要求补检定"),
	FB_03           UMETA(DisplayName = "FB_03: 把柄致命_妥协封口"),
	FB_04           UMETA(DisplayName = "FB_04: 证据单薄_要求实锤"),
	FB_05           UMETA(DisplayName = "FB_05: 当面揭穿_敌对反扑"),
	FB_WRONG_NPC    UMETA(DisplayName = "FB_WRONG_NPC: 无关管辖_建议转交")
};

/** Slot 5: [G] Gap or justification reason codes */
UENUM(BlueprintType)
enum class EGapReason : uint8
{
	None                    UMETA(DisplayName = "G:NONE - 逻辑完备无需解释"),
	MissIdentityLink        UMETA(DisplayName = "G:MISS_IDENTITY_LINK - 证实事件但缺少责任人绑定"),
	MissLethalState         UMETA(DisplayName = "G:MISS_LETHAL_STATE - 证实归属但缺少死亡状态"),
	MissAuthSeal            UMETA(DisplayName = "G:MISS_AUTH_SEAL - 方向正确但缺少印章/效力"),
	ReasonRankFear          UMETA(DisplayName = "G:REASON_RANK_FEAR - 忌惮上级权势"),
	ReasonSelfGuilt         UMETA(DisplayName = "G:REASON_SELF_GUILT - 自身涉案死穴暴露"),
	ReasonNoJurisdiction    UMETA(DisplayName = "G:REASON_NO_JURISDICTION - 跨阵营无管辖权")
};

/** Authenticity tag for evidence */
UENUM(BlueprintType)
enum class EAuthenticityTag : uint8
{
	Authentic    UMETA(DisplayName = "真凭实据"),
	Forged_Low   UMETA(DisplayName = "劣质伪证/空口无凭"),
	Forged_High  UMETA(DisplayName = "高仿伪证")
};

/** Payload carrier category */
UENUM(BlueprintType)
enum class EPayloadType : uint8
{
	Item         UMETA(DisplayName = "实物道具"),
	Clue         UMETA(DisplayName = "情报线索"),
	WorldFact    UMETA(DisplayName = "既定世界事实")
};

/** Dual-track payload grammatical form */
UENUM(BlueprintType)
enum class EPayloadForm : uint8
{
	EntityItem   UMETA(DisplayName = "实物道具轨"),
	EventFact    UMETA(DisplayName = "既定事实/情报轨")
};

/** Preemptive jump policy for quest graph nodes */
UENUM(BlueprintType)
enum class EJumpablePolicy : uint8
{
	Full        UMETA(DisplayName = "常规跑腿·整段跳过"),
	Partial     UMETA(DisplayName = "叙事锚点·保留并重写原由"),
	Forbidden   UMETA(DisplayName = "不可跳步·强制前置插入")
};

/** Quest node runtime lifecycle state */
UENUM(BlueprintType)
enum class EQuestNodeState : uint8
{
	Inactive                            UMETA(DisplayName = "未激活"),
	Active                              UMETA(DisplayName = "当前激活"),
	Completed                           UMETA(DisplayName = "已达成"),
	Failed                              UMETA(DisplayName = "已失败"),
	Skipped_Resolved                    UMETA(DisplayName = "跳步收束"),
	Active_PendingNarrativeCatchup      UMETA(DisplayName = "待叙事补接")
};

/** Chip categories for three-tier negotiation game */
UENUM(BlueprintType)
enum class EChipType : uint8
{
	Situational     UMETA(DisplayName = "情境筹码: 时机与环境事实"),
	TraitMatched    UMETA(DisplayName = "特质筹码: 针对NPC特质弱点"),
	LeveragePayload UMETA(DisplayName = "凭证筹码: 通道三递交之有效旁证/把柄")
};

/** Three-channel interaction routing classification */
UENUM(BlueprintType)
enum class EInteractionChannel : uint8
{
	Channel1_NativeDirect     UMETA(DisplayName = "通道一: 原生确定性/常规交互 (0模型开销)"),
	Channel2_AttributeCheck   UMETA(DisplayName = "通道二: SPECIAL属性检定 (0模型开销)"),
	Channel3_EvidenceLeverage UMETA(DisplayName = "通道三: 复合凭证/把柄博弈 (三区段临界博弈)")
};

/** Four-stage native alert levels (Module 3) */
UENUM(BlueprintType)
enum class EAlertState : uint8
{
	Hidden      UMETA(DisplayName = "隐蔽 (0)"),
	Caution     UMETA(DisplayName = "警觉 (1-99)"),
	Detected    UMETA(DisplayName = "察觉 (100)"),
	Danger      UMETA(DisplayName = "交战危险")
};

/** Three-section negotiation evaluation band */
UENUM(BlueprintType)
enum class ENegotiationBand : uint8
{
	GreenSuccess            UMETA(DisplayName = "绝对稳过区 (100%成功)"),
	StalemateBand           UMETA(DisplayName = "临界博弈带 (防S/L掷骰)"),
	RedFailure              UMETA(DisplayName = "绝对稳败区"),
	FloorProtectionFallback UMETA(DisplayName = "把柄保底保护 (软性引导)")
};

// ---------------------------------------------------------------------------
// Structures
// ---------------------------------------------------------------------------

/** Atomic 5D tuple replacing legacy natural language micro-descriptions */
USTRUCT(BlueprintType)
struct FPayloadAtomicTuple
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

/** Universal semantic entry representing physical items, clues, or world facts */
USTRUCT(BlueprintType)
struct FSemanticEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FName EntryID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	EPayloadType PayloadType = EPayloadType::Item;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FGameplayTagContainer NativeFuncTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FPayloadAtomicTuple AtomicTuple;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FGameplayTag ForgeryFlawTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	bool bConcealed = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	EAuthenticityTag AuthenticityTag = EAuthenticityTag::Authentic;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	int32 StackCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	FGameplayTag QuestTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	EPayloadForm PayloadForm = EPayloadForm::EntityItem;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SemanticEntry")
	int32 LeveragePower = 15; // +15 / +25 / +35
};

/** Episodic memory entry in USpecialStatsComponent */
USTRUCT(BlueprintType)
struct FMemoryEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	int64 Timestamp = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	FName SubjectID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	FGameplayTag EventTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	int32 Severity = 50;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	FName LinkedQuestID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	TArray<FName> MemoryBehaviorModifiers;
};

/** 5-Slot router output */
USTRUCT(BlueprintType)
struct FRouterOutput
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	ETier Tier = ETier::Reject;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FName MappedNodeAlias = FName(TEXT("STAY"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FName TargetNodeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	EEmotion Emotion = EEmotion::Calm;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FGameplayTag EmotionTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	EFeedback Feedback = EFeedback::FB_WRONG_NPC;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FGameplayTag FeedbackTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	EGapReason GapReason = EGapReason::ReasonNoJurisdiction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FGameplayTag GapReasonTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RouterOutput")
	FString Raw5SlotString;
};

/** Immutable world event emitted by single-writer WorldSimulation */
USTRUCT(BlueprintType)
struct FWorldEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "WorldEvent")
	int64 EventSeqID = 0;

	UPROPERTY(BlueprintReadOnly, Category = "WorldEvent")
	double Timestamp = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "WorldEvent")
	FGameplayTag EventTag;

	UPROPERTY(BlueprintReadOnly, Category = "WorldEvent")
	FName InstigatorID;

	UPROPERTY(BlueprintReadOnly, Category = "WorldEvent")
	FName TargetID;

	UPROPERTY(BlueprintReadOnly, Category = "WorldEvent")
	FString PayloadJSON;
};

/** Elder-Scrolls-style item stack in containers */
USTRUCT(BlueprintType)
struct FItemStack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemStack")
	FName ItemID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemStack")
	int32 Count = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemStack")
	bool bIsStolen = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemStack")
	FName OriginalOwnerID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemStack")
	float UnitWeight = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemStack")
	int32 UnitValue = 10;

	FItemStack() = default;

	FItemStack(FName InID, int32 InCount, bool bInStolen = false, FName InOwner = NAME_None, float InWeight = 1.0f, int32 InValue = 10)
		: ItemID(InID), Count(InCount), bIsStolen(bInStolen), OriginalOwnerID(InOwner), UnitWeight(InWeight), UnitValue(InValue)
	{}

	bool operator==(const FItemStack& Other) const
	{
		return ItemID == Other.ItemID && Count == Other.Count && bIsStolen == Other.bIsStolen && OriginalOwnerID == Other.OriginalOwnerID;
	}
};

/** Incremental actor delta record for non-destructive open world persistence (Spec 2.5) */
USTRUCT(BlueprintType)
struct FActorDeltaRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	FName ActorPersistentID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	bool bPickedUp = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	bool bPositionModified = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	FVector ModifiedLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	FRotator ModifiedRotation = FRotator::ZeroRotator;
};

/** Wrapper for TArray<FItemStack> to allow reflection in TMaps */
USTRUCT(BlueprintType)
struct FItemStackContainer
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemStackContainer")
	TArray<FItemStack> Stacks;
};

/** Incremental world delta save file payload */
USTRUCT(BlueprintType)
struct FWorldDeltaSave
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	int64 SaveTimestamp = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	FString SaveSlotName = TEXT("DeltaSave_Slot0");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	TMap<FName, FItemStackContainer> Containers;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	TMap<FName, int32> BountyLedger;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeltaSave")
	TArray<FActorDeltaRecord> ActorDeltas;
};

/** Result of a single negotiation or interaction turn */
USTRUCT(BlueprintType)
struct FNegotiationTurnResult
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	EInteractionChannel Channel = EInteractionChannel::Channel1_NativeDirect;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	ENegotiationBand Band = ENegotiationBand::GreenSuccess;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	bool bPassed = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	float SuccessProbability = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	int32 FinalThreshold = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	int32 DeltaNorm = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	bool bTriggeredFloorProtection = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	FString ControlledDialogue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Negotiation")
	FRouterOutput RouterOutput;
};
