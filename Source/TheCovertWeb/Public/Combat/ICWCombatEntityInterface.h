// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "CWCombatTypes.h"
#include "ICWCombatEntityInterface.generated.h"

UINTERFACE(MinimalAPI, BlueprintType)
class UCWCombatEntityInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * 类魂战斗实体通用接口：定义角色/怪物的战斗交互契约
 */
class THECOVERTWEB_API ICWCombatEntityInterface
{
	GENERATED_BODY()

public:
	/** 获取战斗组件 */
	virtual class UCWCombatComponent* GetCombatComponent() const = 0;

	/** 是否允许被锁定镜头捕获 */
	virtual bool CanBeLockedOn() const { return true; }

	/** 获取锁定目标瞄准高度锚点 */
	virtual FVector GetLockOnTargetLocation() const { return FVector::ZeroVector; }

	/** 武器精准判定扫掠插槽点集合 (默认：base, mid, tip) */
	virtual TArray<FName> GetWeaponTraceSockets() const
	{
		return { FName(TEXT("weapon_base")), FName(TEXT("weapon_mid")), FName(TEXT("weapon_tip")) };
	}

	/** 获取用于物理扫掠轨迹判定的武器网格体组件 */
	virtual USceneComponent* GetWeaponMeshComponent() const { return nullptr; }

	/** 命中打击事件回调 */
	virtual void OnAttackHitLanded(const FCWPrecisionHitResult& HitInfo) {}

	/** 精准弹反成功回调 */
	virtual void OnParrySuccess(AActor* Attacker) {}

	/** 架势破防回调 (进入可处决状态) */
	virtual void OnPoiseBreak(AActor* Attacker) {}

	/** 武器弹刀回调 (砍到墙面或坚固盾牌) */
	virtual void OnDeflected(const FVector& HitPoint, const FVector& HitNormal) {}

	/** 是否处于无敌帧保护状态 (如翻滚中) */
	virtual bool IsInvulnerable() const { return false; }
};
