// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CWTownSceneBuilder.generated.h"

class ACWGameModeBase;

/** @brief L_Town 城镇沙盒场景 Find-Or-Spawn 装配器 */
UCLASS()
class THECOVERTWEB_API UCWTownSceneBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	static void BuildTownScene(ACWGameModeBase* GM);
};
