// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CWTargetingComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTargetLockChanged, AActor*, NewTarget);

/**
 * 类魂锁定镜头组件 (Souls-like Camera Lock-On Component)
 * 职责：视口朝向与夹角评分目标检索、锁定相机姿态解算平滑跟随、鼠标左右轻扫切锁、掩体视线阻断脱锁
 */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class THECOVERTWEB_API UCWTargetingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCWTargetingComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** 切换锁定开关 (通常绑定鼠标中键或 Q 键) */
	UFUNCTION(BlueprintCallable, Category = "Combat|Targeting")
	void ToggleLockOn();

	/** 左右切换锁定目标 (向左 < 0, 向右 > 0) */
	UFUNCTION(BlueprintCallable, Category = "Combat|Targeting")
	void SwitchTarget(float Direction);

	/** 强制解除锁定 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Targeting")
	void BreakLock();

	UFUNCTION(BlueprintPure, Category = "Combat|Targeting")
	bool IsLockedOn() const { return bIsLockedOn && LockedTargetActor.IsValid(); }

	UFUNCTION(BlueprintPure, Category = "Combat|Targeting")
	AActor* GetLockedTarget() const { return LockedTargetActor.Get(); }

	UPROPERTY(BlueprintAssignable, Category = "Combat|Targeting")
	FOnTargetLockChanged OnTargetLockChanged;

	// -------------------------------------------------------------------------
	// 锁定检索参数
	// -------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Targeting")
	float MaxLockOnDistance = 1800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Targeting")
	float BreakLockDistance = 2400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Targeting")
	float LockCameraInterpSpeed = 9.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Targeting")
	float TargetHeightOffset = 45.0f;

private:
	UPROPERTY()
	bool bIsLockedOn = false;

	TWeakObjectPtr<AActor> LockedTargetActor = nullptr;

	float LineOfSightLostTimer = 0.0f;
	const float MaxLostSightDuration = 1.2f;

	AActor* FindBestLockOnTarget(float SwitchDirection = 0.0f) const;
	bool HasLineOfSightTo(AActor* Target) const;
};
