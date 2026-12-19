// Copyright TheCovertWeb Project. All Rights Reserved.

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
class THECOVERTWEB_API UCWCharacterAnimInstance : public UAnimInstance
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

	// 注：原 `#if WITH_EDITOR` 的 UpgradeAnimBPsForLayeredCrouch()（AnimGraph 程序化连线工具）
	// 已迁入独立编辑器模块 TheCovertWebEditor，见 UCWEditorAnimationTools::UpgradeLayeredCrouchAnimBPs()。
	// Runtime 模块不再依赖 UnrealEd / AnimGraph / BlueprintGraph。
};
