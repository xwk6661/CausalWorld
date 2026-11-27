// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CWMirehavenSceneBuilder.generated.h"

class ACWGameModeBase;

/** @brief L_MirehavenAbbey 黑盐修道院沙盒场景 Find-Or-Spawn 装配器 */
UCLASS()
class CAUSALWORLD_API UCWMirehavenSceneBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	static void BuildMirehavenScene(ACWGameModeBase* GM);
};
