// Copyright CausalWorld Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "CWSemanticNegotiationService.generated.h"

class ACWNPCCharacter;
class APawn;
class UWorld;
class UCWWorldState;

/** @brief 通用筹码盘 7-Slot 异步语义路由、反向栽赃、Two-Beat 结算与诱饵验证服务 */
UCLASS()
class CAUSALWORLD_API UCWSemanticNegotiationService : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	static FCWPickpocketAttemptResult ExecutePlantItemAttempt(UWorld* World,
	ACWNPCCharacter* TargetNPC,
	int32 PlayerInvIndex);
	static FCWPostGateVerdict ApplyPostGateVerdict(UWorld* World,
	ACWNPCCharacter* TargetNPC,
	const FCWSemanticQueryContext& Context,
	const FCWPostGateVerdict& InVerdict,
	FString& OutControlledDialogue,
	const FString& InPolishedDialogueOverride = FString());
	static FCWPostGateVerdict ExecuteOfferTraySync(UWorld* World,
	ACWNPCCharacter* TargetNPC,
	const FCWSemanticQueryContext& RawContext,
	FString& OutControlledDialogue);
	static FGuid SubmitOfferTrayAsync(
		UCWInteractionFlowDispatcher* Dispatcher,
		UWorld* World,
		ACWNPCCharacter* TargetNPC,
		const FCWSemanticQueryContext& RawContext,
		TFunction<void(const FCWPostGateVerdict&, const FString&)> OnResolved);
	static void CancelPendingOfferTray(UCWInteractionFlowDispatcher* Dispatcher, ACWNPCCharacter* TargetNPC);
	static void SettleTwoBeatAction(UCWInteractionFlowDispatcher* Dispatcher, ACWNPCCharacter* ActingNPC, ECWWorldVerb Verb, FName TargetID);
	static void TriggerDecoyBoxInspection(UCWInteractionFlowDispatcher* Dispatcher, UWorld* World);
};
