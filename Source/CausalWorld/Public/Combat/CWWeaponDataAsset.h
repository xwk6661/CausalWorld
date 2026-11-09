// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat/CWCombatTypes.h"
#include "CWWeaponDataAsset.generated.h"

class UStaticMesh;
class USkeletalMesh;
class UAnimMontage;

/**
 * 类魂武器数据资产 (Dark Souls Style Weapon Data Asset)
 * 核心架构：武器与人物骨骼彻底解耦，武器定义专属 3D 模型、装配插槽与独立招式表 (Moveset)。
 * 支持：轻击 2~3 段平滑连招、重攻击劈砍、黑魂3式专属战技 (Weapon Art)、防御减伤率与物理判定扫掠插槽。
 */
UCLASS(BlueprintType)
class CAUSALWORLD_API UCWWeaponDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// -------------------------------------------------------------------------
	// 武器基础身份与视觉装配
	// -------------------------------------------------------------------------
	/** 武器唯一 ID 标识 (例如 "Weapon_StraightSword", "Weapon_Greatsword") */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Identity")
	FName WeaponID = FName(TEXT("Weapon_StraightSword"));

	/** 武器显示名称 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Identity")
	FText DisplayName;

	/** 武器描述信息 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Identity", meta = (MultiLine = true))
	FText Description;

	/** 武器独立静态网格体 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Visual")
	TObjectPtr<UStaticMesh> WeaponMesh;

	/** 武器在角色手部插槽的相对位置偏移 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Visual")
	FVector RelativeLocation = FVector::ZeroVector;

	/** 武器在手部插槽的旋转偏角 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Visual")
	FRotator RelativeRotation = FRotator::ZeroRotator;

	/** 武器缩放比例 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Visual")
	FVector RelativeScale = FVector(1.0f, 1.0f, 1.0f);

	/** 依附的角色骨骼插槽名称 (默认右手插槽 "hand_r_socket") */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Visual")
	FName AttachSocketName = FName(TEXT("hand_r_socket"));

	// -------------------------------------------------------------------------
	// 物理刀刃切削扫掠插槽 (Precision Trace Sockets)
	// -------------------------------------------------------------------------
	/** 武器刀刃物理扫掠插槽列表 (为空时回退至系统沿刃长自适应几何采样) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Trace")
	TArray<FName> WeaponTraceSockets;

	/** 扫掠检测球半径 (默认 7cm，贴合刃宽) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Trace")
	float TraceRadius = 7.0f;

	// -------------------------------------------------------------------------
	// 类魂武器动作招式表 (Moveset)
	// -------------------------------------------------------------------------
	/** 轻攻击连招配置 (支持 2~3 段平滑无缝连段) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Moveset")
	TArray<FCWAttackData> LightAttackCombo;

	/** 重攻击蓄力劈砍 (高伤害、高削韧) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Moveset")
	FCWAttackData HeavyAttack;

	/** 武器战技 (Weapon Art - 类似黑魂3特殊战技/蓄力突进/回旋斩/霸体战吼) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Moveset")
	FCWAttackData WeaponArt;

	/** 翻滚突刺攻击 (Dodge Attack) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Moveset")
	FCWAttackData DodgeAttack;

	/** 处决重击 (Riposte) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Moveset")
	FCWAttackData RiposteAttack;

	// -------------------------------------------------------------------------
	// 防御属性
	// -------------------------------------------------------------------------
	/** 防御物理伤害减免率 (0.0~1.0，默认 0.85 即减免 85% 伤害) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Defense", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BlockDamageReduction = 0.85f;

	/** 防御精力消耗倍率 (数值越小抗击打越稳固) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Defense", meta = (ClampMin = "0.1", ClampMax = "2.0"))
	float BlockStaminaCostMultiplier = 0.75f;
};
