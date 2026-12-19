// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CWNPCPerceptionComponent.generated.h"

class ACWNPCCharacter;
class AActor;

/**
 * @class UCWNPCPerceptionComponent
 * @brief NPC 空间视觉与听觉感知组件
 *
 * 从 ACWNPCCharacter 拆出的独立 UActorComponent，负责：
 * 1. 135° 视锥、8.5m 极限视距、3.5m 听觉圈及潜行静音压低判定；
 * 2. 双射线（胸口+头部）几何遮挡追踪；
 * 3. 受袭时向同阵营守卫广播联防增援；
 * 4. F3/N 全局感知扇区、听觉环与 3D 看板调试渲染。
 */
UCLASS(ClassGroup = (CW), meta = (BlueprintSpawnableComponent))
class THECOVERTWEB_API UCWNPCPerceptionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCWNPCPerceptionComponent();

	/** @brief 判定所属 NPC 能否感知指定世界坐标点 */
	UFUNCTION(BlueprintPure, Category = "CW|Perception")
	bool CanSeeLocation(const FVector& TargetLocation, float MaxSightDistance = 850.0f, float FieldOfViewDegrees = 135.0f, const AActor* ExtraIgnoreActor = nullptr) const;

	/** @brief 判定所属 NPC 能否感知指定 Actor */
	UFUNCTION(BlueprintPure, Category = "CW|Perception")
	bool CanSeeActor(const AActor* TargetActor, float MaxSightDistance = 850.0f, float FieldOfViewDegrees = 135.0f) const;

	/** @brief 向视野或听觉范围内的友方守卫广播受袭协同警报 */
	UFUNCTION(BlueprintCallable, Category = "CW|Combat")
	void NotifyNearbyAlliesOfAttack(AActor* Attacker);

	/** @brief 绘制视锥扇区、听觉环与联防连线调试视图 */
	void DrawPerceptionDebug(float DeltaTime);

private:
	const ACWNPCCharacter* GetOwnerNPC() const;
	ACWNPCCharacter* GetOwnerNPCMutable() const;
};
