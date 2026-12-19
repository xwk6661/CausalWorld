// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Core/CWTypes.h"
#include "CWSmartObjectComponent.generated.h"

/**
 * @struct FCWSmartObjectSlot
 * @brief 智能对象多槽位交互站位描述符（支持 NPC 工位预约、站位对齐与动画播放）
 */
USTRUCT(BlueprintType)
struct THECOVERTWEB_API FCWSmartObjectSlot
{
	GENERATED_BODY()

	/** @brief 槽位唯一标识 (如 "Workbench_Left", "Altar_Front") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SmartObject|Slot")
	FName SlotID = FName(TEXT("Slot_Default"));

	/** @brief 该工位承载的行为动作标签 (如 SO.Work.Brew, SO.Work.Pray) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SmartObject|Slot")
	FGameplayTag ActionTag;

	/** @brief 相对于宿主 Actor 的局部站立偏移坐标 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SmartObject|Slot")
	FVector LocalOffset = FVector(110.0f, 0.0f, 0.0f);

	/** @brief 相对于宿主 Actor 的站立朝向（默认面向宿主物体本身） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SmartObject|Slot")
	FRotator LocalRotation = FRotator(0.0f, 180.0f, 0.0f);

	/** @brief 抵达该工位后播放的姿势/工作动画名 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SmartObject|Slot")
	FName GestureName = FName(TEXT("Working_On_Device"));

	/** @brief 是否仅覆盖 UpperBody 槽位（行走解说类为 true；蹲伏/跪拜/劳作全身姿为 false） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SmartObject|Slot")
	bool bUseUpperBodySlot = false;

	/** @brief 该工位相对偏好权重 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SmartObject|Slot")
	float UtilityWeight = 1.0f;

	/** @brief 是否允许预约使用 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SmartObject|Slot")
	bool bEnabled = true;

	/** @brief 运行时当前独占该槽位的 NPC ID (未占用时为 NAME_None) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "SmartObject|Runtime")
	FName ClaimedByNPCID = NAME_None;

	/** @brief 运行时租约过期世界时间（秒） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "SmartObject|Runtime")
	float ReservationExpiryWorldTime = 0.0f;
};

/** 警戒状态转变多播委托签名 (新状态, 当前警戒积分) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAlertStateChanged, ECWAlertState, NewState, float, CurrentScore);

/** 智能对象被交互多播委托签名 (交互者ID, 交互动作标签) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnSmartObjectInteracted, FName, InstigatorID, const FGameplayTag&, ActionTag);

/**
 * UCWSmartObjectComponent
 * 智能对象与四档原生警戒感知组件（纯 C++ 运行时，0 AI 开销）。
 * 
 * 核心职能：
 * 1. 赋予场景物件或 NPC 智能对象能力，挂载支持的原生交互标签（SupportedActionTags）；
 * 2. 追踪原生四档警戒状态梯次：Hidden(0) -> Caution(1-99) -> Detected(100) -> Danger(交战)；
 * 3. 管理警戒积分在受到刺激时的脉冲累加（AddAlertImpulse）与无刺激时的自然衰减（DecayAlert）。
 */
UCLASS(ClassGroup = (CW), meta = (BlueprintSpawnableComponent))
class THECOVERTWEB_API UCWSmartObjectComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCWSmartObjectComponent();

	/** 智能对象全局唯一标识符 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SmartObject")
	FName SmartObjectID = NAME_None;

	/** 支持的原生交互动作标签集合 (如 SmartObject.Talk, Tool.Pry, Consumable.Alcohol) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SmartObject")
	FGameplayTagContainer SupportedActionTags;

	/** 当前智能对象是否处于可用激活状态 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SmartObject")
	bool bIsSmartObjectEnabled = true;

	/** 该交互目标是否已彻底解开/达成办结 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SmartObject")
	bool bIsResolved = false;

	/** 多槽位工位列表（供 NPC 日常作息与并发排他预约使用） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SmartObject|Workstation")
	TArray<FCWSmartObjectSlot> WorkSlots;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** @brief 便捷向本组件追加一个标准交互工位槽位 */
	UFUNCTION(BlueprintCallable, Category = "SmartObject|Workstation")
	void AddWorkSlot(
		FName InSlotID,
		FGameplayTag InActionTag,
		const FVector& InLocalOffset,
		const FRotator& InLocalRotation,
		FName InGestureName,
		bool bInUseUpperBodySlot = false);

	/** @brief 查询指定槽位在世界空间中的站位点与朝向 */
	UFUNCTION(BlueprintPure, Category = "SmartObject|Workstation")
	bool GetSlotWorldTransform(int32 SlotIndex, FVector& OutLocation, FRotator& OutRotation) const;

	/** @brief 预约或续签指定索引的槽位 */
	bool TryReserveSlot(int32 SlotIndex, FName ClaimerNPCID, float LeaseSeconds, float CurrentWorldTime);

	/** @brief 释放指定索引槽位 */
	void ReleaseSlot(int32 SlotIndex, FName ClaimerNPCID);

	/** @brief 释放指定 NPC 在本组件上占用的全部槽位 */
	void ReleaseAllSlotsByClaimer(FName ClaimerNPCID);

	/** @brief 清理超时失效的孤儿租约 */
	void ExpireStaleSlotReservations(float CurrentWorldTime);

	// ---------------------------------------------------------------------------
	// 原生四档警戒系统 (Four-Stage Alert System)
	// Hidden(0) -> Caution(1-99) -> Detected(100) -> Danger(Combat)
	// ---------------------------------------------------------------------------

	/** 当前累积警戒积分 (0.0 ~ 100.0) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Alert")
	float AlertScore = 0.0f;

	/** 当前所处的警戒离散阶梯状态 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Alert")
	ECWAlertState AlertState = ECWAlertState::Hidden;

	/** 警戒阶梯发生变动时的广播事件 */
	UPROPERTY(BlueprintAssignable, Category = "Alert")
	FOnAlertStateChanged OnAlertStateChanged;

	/** 智能对象成功被交互时的广播事件 */
	UPROPERTY(BlueprintAssignable, Category = "SmartObject")
	FOnSmartObjectInteracted OnSmartObjectInteracted;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/**
	 * 尝试执行原生标签直接交互 (0 AI 开销保底通道)
	 * @param InstigatorID 发起交互的主体 ID
	 * @param ActionTag    尝试使用的动作标签 (如 SmartObject.Talk)
	 * @return 匹配支持返回 true
	 */
	UFUNCTION(BlueprintCallable, Category = "SmartObject")
	bool TryExecuteNativeTagInteraction(FName InstigatorID, const FGameplayTag& ActionTag);

	/** 为警戒状态注入外部感知/怀疑脉冲增量 */
	UFUNCTION(BlueprintCallable, Category = "Alert")
	void AddAlertImpulse(float Impulse);

	/** 目标脱离视线时随时间自然衰减警戒积分 */
	UFUNCTION(BlueprintCallable, Category = "Alert")
	void DecayAlert(float DeltaTime, float DecayRate = 15.0f);

	/** 强制直接跃迁进入危险交战状态 (Danger) */
	UFUNCTION(BlueprintCallable, Category = "Alert")
	void TriggerDanger();

	/** 重置警戒状态恢复为隐蔽 (Hidden, 积分归零) */
	UFUNCTION(BlueprintCallable, Category = "Alert")
	void ResetAlert();

protected:
	/** 根据当前 AlertScore 动态计算并更新 AlertState 阶梯 */
	void UpdateAlertStateFromScore();
};