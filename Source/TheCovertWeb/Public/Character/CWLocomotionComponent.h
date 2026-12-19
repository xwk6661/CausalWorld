// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CWLocomotionComponent.generated.h"

class ACWCharacter;

/**
 * @class UCWLocomotionComponent
 * @brief 玩家移动、潜行姿态、移速调校与动画蓝图同步组件
 *
 * 从 ACWCharacter 拆出的独立 UActorComponent，负责：
 * 1. 站立/潜行姿态切换、胶囊体缩放对齐与过渡锁帧；
 * 2. 周遭 NPC 感知态势汇聚，驱动潜行警戒状态刷新；
 * 3. 基于 SPECIAL 力量/负重的步行/慢跑/潜行速度派生与控制台微调；
 * 4. 蒙太奇 RootMotion 同步与移动动画蓝图 (ABP_Unarmed / ABP_Crouch) 热切换。
 */
UCLASS(ClassGroup = (CW), meta = (BlueprintSpawnableComponent))
class THECOVERTWEB_API UCWLocomotionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCWLocomotionComponent();

	/** @brief 切换潜行与站立姿态 */
	UFUNCTION(BlueprintCallable, Category = "CW|Stealth")
	void ToggleStealthMode();

	/** @brief 显式设置潜行模式 */
	UFUNCTION(BlueprintCallable, Category = "CW|Stealth")
	void SetStealthMode(bool bEnable);

	/** @brief 由 ACWCharacter::OnStartCrouch / OnEndCrouch 触发，保持潜行状态、网格位置与速度约束同步 */
	void HandleCrouchStateChanged(bool bCrouched);

	/** @brief 刷新潜行感知警戒状态 */
	void UpdateStealthState(float DeltaTime);

	/** @brief 是否已就"动画蓝图未配置"告警过一次（避免每帧刷日志） */
	bool bWarnedMissingAnimBP = false;

	/** @brief 根据背包负重与 SPECIAL 力量刷新最大移动速度与跳跃禁用状态 */
	UFUNCTION(BlueprintCallable, Category = "CW|Gameplay")
	void UpdateMovementConstraints();

	/** @brief 切换步行与慢跑模式 */
	UFUNCTION(BlueprintCallable, Category = "CW|Movement")
	void ToggleWalkRun();

	/** @brief 显式设置步行模式 */
	UFUNCTION(BlueprintCallable, Category = "CW|Movement")
	void SetWalking(bool bEnable);

	/** @brief 手动增减当前移动模式基础速度 */
	UFUNCTION(BlueprintCallable, Category = "CW|Movement")
	void AdjustCurrentMovementSpeed(float DeltaSpeed);

	/** @brief 快捷键降低移速 */
	void OnSpeedDecreaseKey();

	/** @brief 快捷键提高移速 */
	void OnSpeedIncreaseKey();

	/** @brief 设置步行基础速度 */
	void SetWalkSpeed(float NewSpeed);

	/** @brief 设置慢跑基础速度 */
	void SetJogSpeed(float NewSpeed);

	/** @brief 设置潜行基础速度 */
	void SetCrouchSpeed(float NewSpeed);

	/** @brief 设置全局移速乘数 */
	void SetSpeedMultiplier(float NewMultiplier);

	/** @brief 将 bAllowMontageRootMotion 同步至当前动画实例 */
	void ApplyRootMotionMode();

	/** @brief 刷新移动动画蓝图实例 */
	UFUNCTION(BlueprintCallable, Category = "CW|Animation")
	void UpdateLocomotionAnimInstance();

private:
	ACWCharacter* GetOwnerCharacter() const;
};
