// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "CWCharacterAnimInstance.generated.h"

/**
 * @class UCWCharacterAnimInstance
 * @brief 玩家与人形角色共享的底层动画实例基类
 *
 * 为 ABP_Unarmed / ABP_Crouch 提供无需硬切换动画蓝图实例即可平滑混合站立与潜行蹲伏步态、
 * 并支持上身骨骼分层融合 (UpperBody LayeredBlendPerBone) 的运行时原生数据。
 */
UCLASS()
class CAUSALWORLD_API UCWCharacterAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** @brief 是否处于潜行/蹲伏姿态（与 CMC::bIsCrouched 及 bIsStealthMode 同步） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Animation")
	bool bCWIsCrouching = false;

	/** @brief 当前水平地面移动速率 (cm/s)，驱动蹲伏/潜行 2D BlendSpace Y 轴 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Animation")
	float CWCrouchSpeed = 0.0f;

	/** @brief 当前速度相对角色朝向的夹角 [-180, 180]，驱动蹲伏/潜行 2D BlendSpace X 轴 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CW|Animation")
	float CWCrouchDirection = 0.0f;

	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

#if WITH_EDITOR
	/**
	 * @brief 将 SK_Mannequin（注册 UpperBodyGroup/UpperBody 插槽）与 ABP_Unarmed 升级为：
	 *   1) 站立 Locomotion <-> 蹲伏 BS_Crouch_Locomotion 同蓝图平滑过渡 (BlendListByBool)
	 *   2) DefaultSlot -> PreUpperBody -> UpperBody 上身骨骼分层 (spine_01 LayeredBoneBlend)
	 *   3) 蹲伏状态自动绕过站立腿部 ControlRig IK，保持脚底严密贴地
	 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "CW|Animation")
	static bool UpgradeAnimBPsForLayeredCrouch();
#endif
};
