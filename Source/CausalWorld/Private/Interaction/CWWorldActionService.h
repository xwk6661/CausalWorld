// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "CWWorldActionService.generated.h"

class ACWNPCCharacter;
class APawn;
class UWorld;
class UCWWorldState;

/** @brief 背包使用、单向扒窃、DSL 世界因果事件、拒马收起与 5-Slot 规则路由服务 */
UCLASS()
class CAUSALWORLD_API UCWWorldActionService : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	static void RefreshPlayerInventoryStats(UCWWorldState* WorldState, APawn* PlayerPawn);
	static FCWInventoryUseResult ExecuteUseInventoryItem(UWorld* World, int32 ItemIndex);
	static FCWPickpocketAttemptResult ExecutePickpocketAttempt(UWorld* World, ACWNPCCharacter* TargetNPC, int32 ItemIndex);
	static bool HandleDialogueWorldEvent(UWorld* World,
	FName EventTag,
	ACWNPCCharacter* SourceNPC,
	APawn* PlayerPawn,
	FName CurrentDialogueNode,
	FString& OutNotificationMsg,
	FLinearColor& OutNotificationColor,
	float& OutNotificationDuration);
	static void RetractNorthGateBarriers(UWorld* World);
	static FCWRouterOutput EvaluateLiveSemanticRoute(UWorld* World,
	ACWNPCCharacter* TargetNPC,
	const FGameplayTag& PlayerIntent,
	FName OfferedItemID,
	FString& OutControlledFeedback);
};
