// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CWNPCCombatLibrary.generated.h"

class ACWNPCCharacter;
class AActor;
class UCWWeaponDataAsset;

/**
 * @class UCWNPCCombatLibrary
 * @brief NPC 受击、近战触发、死亡/复活与随身口袋初始化工具库
 *
 * 从 CWNPCCharacter_Combat.cpp 拆出的无状态服务库，保留 ACWNPCCharacter 对外 UFUNCTION/接口契约，
 * 消除 CWNPCCharacter_Combat.cpp 文本切分文件。
 */
UCLASS()
class UCWNPCCombatLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	static void ReceiveDamage(ACWNPCCharacter* NPC, float DamageAmount, AActor* Attacker, float PoiseDamageOverride);
	static bool TriggerMeleeAttack(ACWNPCCharacter* NPC, AActor* TargetActor);
	static void Die(ACWNPCCharacter* NPC);
	static void InitializePocketContainer(ACWNPCCharacter* NPC);
	static void Revive(ACWNPCCharacter* NPC);
	static void EquipWeapon(ACWNPCCharacter* NPC, UCWWeaponDataAsset* WeaponData);
	static void HandleWeaponEquipped(ACWNPCCharacter* NPC, UCWWeaponDataAsset* WeaponData);
};
