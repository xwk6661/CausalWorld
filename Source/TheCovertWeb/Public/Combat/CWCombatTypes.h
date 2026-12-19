// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "CWCombatTypes.generated.h"

class UAnimMontage;
class UAnimSequenceBase;
class UParticleSystem;
class USoundBase;

/**
 * 类魂战斗动作状态机枚举
 */
UENUM(BlueprintType)
enum class ECWCombatActionState : uint8
{
	Idle UMETA(DisplayName = "待命闲置"),
	Windup UMETA(DisplayName = "攻击前摇"),
	ActiveDamage UMETA(DisplayName = "判定活跃(刀刃扫掠)"),
	Recovery UMETA(DisplayName = "攻击后摇(可缓冲连招)"),
	Dodge UMETA(DisplayName = "翻滚闪避(带无敌帧)"),
	Blocking UMETA(DisplayName = "举盾防御(消耗精力防守)"),
	Parrying UMETA(DisplayName = "精准弹反(4-8帧窗口)"),
	Staggered UMETA(DisplayName = "受创硬直"),
	PoiseBroken UMETA(DisplayName = "架势破防(可被处决)"),
	Deflected UMETA(DisplayName = "攻击弹刀(砍到硬物/被弹反)"),
	Executing UMETA(DisplayName = "处决执行中(无敌帧双人位移)")
};

/**
 * 攻击动作类型
 */
UENUM(BlueprintType)
enum class ECWAttackType : uint8
{
	None,
	Light1 UMETA(DisplayName = "轻攻击一段"),
	Light2 UMETA(DisplayName = "轻攻击二段"),
	Light3 UMETA(DisplayName = "轻攻击三段"),
	Heavy1 UMETA(DisplayName = "重攻击"),
	HeavyCharged UMETA(DisplayName = "蓄力重击"),
	DodgeAttack UMETA(DisplayName = "翻滚突刺攻击"),
	RunningAttack UMETA(DisplayName = "冲刺追击"),
	WeaponArt UMETA(DisplayName = "武器战技/特技"),
	Riposte UMETA(DisplayName = "处决重击")
};

/**
 * 单项攻击配置数据包 (支持数据资产/配置表驱动)
 */
USTRUCT(BlueprintType)
struct THECOVERTWEB_API FCWAttackData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	FName AttackName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	ECWAttackType AttackType = ECWAttackType::Light1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	TObjectPtr<UAnimMontage> Montage = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category =  Combat)
	TObjectPtr<UAnimSequenceBase> AnimSequence = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Combat)
	FName MontageSectionName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float StaminaCost = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float BaseDamage = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float PoiseDamage = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	bool bCanBeParried = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	bool bHasHyperArmor = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float AttackSpeedMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float MotionWarpDistance = 180.0f;

	/**
	 * @brief 是否显式标记为腿法/踢击招式 (可在虚幻编辑器中直接勾选)
	 *
	 * 勾选后，物理判定与扫掠骨骼节点将自动切换为脚踝 (foot_r/l)、脚掌 (ball_r/l) 及小腿 (calf_r/l)，
	 * 彻底解决回旋踢或飞踢时判定节点仍停留在右拳的问题。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Trace")
	bool bIsKickAttack = false;

	/**
	 * @brief 该招式专属骨骼/插槽名称列表 (可选，最高优先级)
	 *
	 * 若在此处指定了特定骨骼/插槽 (如 foot_r, ball_r 或 weapon_tip)，
	 * 本招式将严格使用这些插槽进行碰撞扫掠，覆盖默认的人体解剖学自适应。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Trace")
	TArray<FName> CustomTraceSockets;

	/**
	 * @brief 原生判定窗口触发比例 (0.05~0.95，默认 0.35)
	 *
	 * 在未配置 AnimNotifyState_CWWeaponTrace 动画通知时，在动作播放至该时间百分比时触发武器扫掠判定。
	 * 例如直剑快速下劈可设为 0.28，重型战斧前摇蓄力较长可设为 0.50。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Trace", meta = (ClampMin = "0.05", ClampMax = "0.95"))
	float HitWindowStartRatio = 0.35f;

	/**
	 * @brief 原生判定窗口持续时长 (秒，默认 0.14s)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Trace", meta = (ClampMin = "0.02", ClampMax = "0.50"))
	float HitWindowDuration = 0.14f;

	FCWAttackData() {}
};

/**
 * 物理真实骨骼碰撞扫掠打击判定结果
 */
USTRUCT(BlueprintType)
struct THECOVERTWEB_API FCWPrecisionHitResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FVector HitLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FVector HitNormal = FVector::UpVector;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FVector HitDirection = FVector::ForwardVector;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	TWeakObjectPtr<AActor> Attacker = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	TWeakObjectPtr<AActor> VictimActor = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	TWeakObjectPtr<UPrimitiveComponent> HitComponent = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FName HitBoneName = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float DamageDealt = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	float PoiseDamageDealt = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bBlocked = false;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bParried = false;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bPoiseBroken = false;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bDeflected = false;

	FCWPrecisionHitResult() {}
};
