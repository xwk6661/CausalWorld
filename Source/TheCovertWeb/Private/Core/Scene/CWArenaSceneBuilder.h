// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CWArenaSceneBuilder.generated.h"

class ACWGameModeBase;

/** @brief L_CombatArena 战斗竞技场场景装配器 */
UCLASS()
class THECOVERTWEB_API UCWArenaSceneBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	static void BuildArenaScene(ACWGameModeBase* GM);
};
