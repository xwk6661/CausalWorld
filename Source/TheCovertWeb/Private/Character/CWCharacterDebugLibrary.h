// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CWCharacterDebugLibrary.generated.h"

class ACWCharacter;
class AActor;

/**
 * @class UCWCharacterDebugLibrary
 * @brief 玩家角色调试辅助与重型逻辑静态工具库
 *
 * 承载从 ACWCharacter 拆出的调试热键切换、物理道具丢弃测试、
 * Tick 兜底输入/白盒挥砍扫掠，以及受击伤害结算逻辑，保持 ACWCharacter.cpp 精简清晰。
 */
UCLASS()
class UCWCharacterDebugLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	static void DropTestItem(ACWCharacter* Character);
	static void TickFallbackMovement(ACWCharacter* Character);
	static void TickZoneEntryMilestones(ACWCharacter* Character);
	static void TickWhiteboxMeleeSweep(ACWCharacter* Character, float DeltaTime);
	static void ApplyCharacterDamage(ACWCharacter* Character, float DamageAmount, AActor* Attacker, float PoiseDamageOverride);
	static void TogglePerceptionDebug(ACWCharacter* Character);
	static void ToggleCombatDebug(ACWCharacter* Character);
	static void ToggleSlomo(ACWCharacter* Character);
};
