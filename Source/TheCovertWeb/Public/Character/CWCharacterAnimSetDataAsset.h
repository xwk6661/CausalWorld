// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CWCharacterAnimSetDataAsset.generated.h"

class UAnimInstance;
class UAnimMontage;
class UAnimSequence;
class UAnimSequenceBase;
class UCWWeaponDataAsset;

/**
 * @class UCWCharacterAnimSetDataAsset
 * @brief 角色基础动作集（L2 数据层，对应方案 §5.1「建立 UCWCharacterAnimSetDataAsset」）
 *
 * 承载原先散落在 ACWCharacter / ACWNPCCharacter / UCWCombatComponent 三处构造函数里的
 * `ConstructorHelpers::FObjectFinder/FClassFinder` 硬编码动画资产路径，统一为可编辑器配置的软引用：
 *   - 玩家与 NPC 默认共用一份（`DA_CW_MannequinAnimSet`），需要差异化时各自覆写；
 *   - 全部字段为 `TSoftObjectPtr` / `TSoftClassPtr`，由消费者在 BeginPlay 一次性解析并落位，
 *     构造期不再同步加载任何动画资产；
 *   - 缺省回退链：Actor 蓝图显式指定 → UCWProjectSettings::CharacterAnimSet → 空（保持原状，不崩）。
 *
 * 约定：本资产只描述"动作",不含外观网格/材质（后者属 UCWNPCVisualProfileDataAsset，视觉专项）。
 */
UCLASS(BlueprintType)
class THECOVERTWEB_API UCWCharacterAnimSetDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// ------------------------------------------------------------------
	// 基础动作序列
	// ------------------------------------------------------------------

	/** @brief 闪避/冲刺（默认 MM_Dash） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Sequence")
	TSoftObjectPtr<UAnimSequence> DodgeAnim;

	/** @brief 格挡架势静止帧动画（默认 MM_Blocking_2） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Sequence")
	TSoftObjectPtr<UAnimSequence> BlockAnim;

	/** @brief 格挡架势定格时间点（秒），进入格挡时定位到该时刻并暂停保持 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Sequence")
	float BlockPoseTime = 0.2f;

	/** @brief 轻受击（默认 MM_HitReact_Front_Lgt_01） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Sequence")
	TSoftObjectPtr<UAnimSequence> HitReactLight;

	/** @brief 重受击（默认 MM_HitReact_Front_Hvy_01） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Sequence")
	TSoftObjectPtr<UAnimSequence> HitReactHeavy;

	/** @brief 默认死亡动作（默认 MM_Death_Front_01） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Sequence")
	TSoftObjectPtr<UAnimSequence> DeathAnim;

	/** @brief 站立→蹲伏上半身过渡（默认 MM_Standing_To_Crouch，UpperBody 插槽） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Sequence")
	TSoftObjectPtr<UAnimSequence> CrouchTransitionAnim;

	/** @brief 站岗哨兵和平待机覆写（默认 MM_Standing_Idle_3；平民留空走 ABP 原生 BS_Idle） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Sequence")
	TSoftObjectPtr<UAnimSequence> PeacefulIdleAnim;

	// ------------------------------------------------------------------
	// 蒙太奇
	// ------------------------------------------------------------------

	/** @brief 默认三段轻击连招蒙太奇（默认 AM_ComboAttack，含 Melee01~03 段） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Montage")
	TSoftObjectPtr<UAnimMontage> ComboMontage;

	/** @brief 默认重击蒙太奇（默认 AM_ChargedAttack） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|Montage")
	TSoftObjectPtr<UAnimMontage> ChargedMontage;

	// ------------------------------------------------------------------
	// 动画蓝图类
	// ------------------------------------------------------------------

	/** @brief 徒手基础移动动画蓝图（默认 ABP_Unarmed，内嵌站立/蹲伏分层状态机） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|AnimBP")
	TSoftClassPtr<UAnimInstance> UnarmedAnimBPClass;

	/** @brief 蹲伏专用动画蓝图（默认 ABP_Crouch；未配置时沿用 Unarmed 的分层混合） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation|AnimBP")
	TSoftClassPtr<UAnimInstance> CrouchAnimBPClass;

	// ------------------------------------------------------------------
	// 默认武器招式
	// ------------------------------------------------------------------

	/** @brief 缺省招式数据资产（默认 DA_MannyCombat），根除"战斗组件无武器 → 招式表空 → 攻击无反应" */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	TSoftObjectPtr<UCWWeaponDataAsset> DefaultMoveset;
};
