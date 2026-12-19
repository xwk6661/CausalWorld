// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CWEditorAnimationTools.generated.h"

/**
 * @class UCWEditorAnimationTools
 * @brief 编辑器期动画资产修复工具（原寄生在 Runtime 类中的 WITH_EDITOR 逻辑）
 *
 * 迁移来源：
 *   - UCWCharacterAnimInstance::UpgradeAnimBPsForLayeredCrouch()（原 CWCharacterAnimInstance.cpp:143-477）
 *   - UCWCombatAnimationLibrary::FixupLocomotionBlendSpaces()（原 CWCombatAnimationLibrary.cpp:278-509）
 *   - 原 cw.DiagnoseABP 控制台命令
 *
 * 三种调用入口：
 *   1. 编辑器控制台：cw.UpgradeLayeredCrouchABP / cw.FixupBlendSpaces / cw.DiagnoseABP
 *   2. 编辑器 Python：unreal.CWEditorAnimationTools.fixup_locomotion_blend_spaces()
 *   3. 蓝图 CallInEditor 节点（细节面板按钮）
 *
 * 注意：本类属于 TheCovertWebEditor 模块，仅编辑器目标编译，不参与打包产物。
 */
UCLASS()
class THECOVERTWEBEDITOR_API UCWEditorAnimationTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * @brief 将 SK_Mannequin 与 ABP_Unarmed 升级为原生分层蹲伏 + UpperBody 插槽：
	 *   1) 站立 Locomotion <-> 蹲伏 BS_Crouch_Locomotion 同蓝图平滑过渡 (BlendListByBool)
	 *   2) DefaultSlot -> PreUpperBody -> UpperBody 上身骨骼分层 (spine_01 LayeredBoneBlend)
	 *   3) 蹲伏状态自动绕过站立腿部 ControlRig IK
	 * @return 编译并保存成功返回 true（幂等：已升级则仅重编译保存）
	 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "CW|Editor|Animation")
	static bool UpgradeLayeredCrouchAnimBPs();

	/**
	 * @brief 重建 Sword / GreatSword / Crouch 三个 Locomotion BlendSpace 的采样绑定，
	 *        并旁路 Mixamo 重定向动画蓝图中的 FootIK ControlRig。
	 * @return 成功保存至少一个包返回 true
	 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "CW|Editor|Animation")
	static bool FixupLocomotionBlendSpaces();

	/**
	 * @brief 转储指定动画蓝图的编译状态、错误/警告与 AnimGraph 全部节点连线（诊断用）
	 * @param AnimBlueprintPackagePath 形如 /Game/Combat/Animations/Crouch/ABP_Crouch
	 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "CW|Editor|Animation")
	static bool DiagnoseAnimBlueprint(const FString& AnimBlueprintPackagePath);

	/** @brief 一次性执行全部动画资产修复（命令行 -cwfixupanims 与编辑器菜单入口） */
	static bool RunAllAnimationFixups();
};
