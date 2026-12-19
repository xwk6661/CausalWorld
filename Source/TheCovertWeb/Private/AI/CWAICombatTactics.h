// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Core/CWTypes.h"
#include "Combat/CWCombatTypes.h"
#include "AI/CWAIPackageTypes.h"
#include "CWAICombatTactics.generated.h"

class ACWAIController;
class AActor;
class UAnimSequenceBase;

/** @brief NPC 类魂战术战斗走位、状态触发与两拍行动工具库 */
UCLASS()
class THECOVERTWEB_API UCWAICombatTactics : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	static void ExecuteCombatPackage(ACWAIController* AI, float DeltaTime);
	static void TriggerSuspiciousInvestigation(ACWAIController* AI, const FVector& SuspiciousLocation, const FText& OptionalBark);
	static void TriggerHostileCombat(ACWAIController* AI, AActor* InAttacker);
	static void TriggerFlee(ACWAIController* AI, AActor* InThreatActor);
	static void TriggerYield(ACWAIController* AI, AActor* InThreatActor);
	static void NotifyDialogueStarted(ACWAIController* AI, AActor* DialoguePartner);
	static void NotifyDialogueEnded(ACWAIController* AI);
	static void SetAlertLevel(ACWAIController* AI, ECWAlertLevel NewLevel);
	static void StartContemplation(ACWAIController* AI, float DurationSeconds);
	static void StopContemplation(ACWAIController* AI);
	static void StartTwoBeatAction(
		ACWAIController* AI,
		ECWTwoBeatActionType InVerb,
		FName InTargetID,
		const FVector& InDestination,
		float InHoldDurationSeconds,
		FName InPresentationTag = NAME_None,
		float InPreferredDistance = 0.0f,
		bool bInFaceTarget = true);
	static void ForceCompleteTwoBeatArrival(ACWAIController* AI);
	static void TickTwoBeatAction(ACWAIController* AI, float DeltaTime);
};
