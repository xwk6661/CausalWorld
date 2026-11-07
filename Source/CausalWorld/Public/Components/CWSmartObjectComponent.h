// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Framework/CWTypes.h"
#include "CWSmartObjectComponent.generated.h"

/** 警戒状态转变多播委托签名 (新状态, 当前警戒积分) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAlertStateChanged, EAlertState, NewState, float, CurrentScore);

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
class CAUSALWORLD_API UCWSmartObjectComponent : public UActorComponent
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

	// ---------------------------------------------------------------------------
	// 原生四档警戒系统 (Four-Stage Alert System)
	// Hidden(0) -> Caution(1-99) -> Detected(100) -> Danger(Combat)
	// ---------------------------------------------------------------------------

	/** 当前累积警戒积分 (0.0 ~ 100.0) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Alert")
	float AlertScore = 0.0f;

	/** 当前所处的警戒离散阶梯状态 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Alert")
	EAlertState AlertState = EAlertState::Hidden;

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

// ==========================================
// 向后兼容类型别名 (Deprecated Aliases)
// ==========================================
using UAIWorldSmartObjectComponent = UCWSmartObjectComponent;