// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CWInteractableVisualLibrary.generated.h"

class ACWInteractableActor;

/**
 * @class UCWInteractableVisualLibrary
 * @brief 场景交互实体视觉外观与材质构建工具库（无状态 BlueprintFunctionLibrary）
 */
UCLASS()
class THECOVERTWEB_API UCWInteractableVisualLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** @brief 为目标交互实体应用类别专属的网格几何与材质外观 */
	UFUNCTION(BlueprintCallable, Category = "CW|Interaction")
	static void ApplyVisualStyling(ACWInteractableActor* Target);
};
