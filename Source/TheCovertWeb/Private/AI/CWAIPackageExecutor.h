// Copyright TheCovertWeb Project. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Core/CWTypes.h"
#include "Combat/CWCombatTypes.h"
#include "AI/CWAIPackageTypes.h"
#include "CWAIPackageExecutor.generated.h"

class ACWAIController;
class AActor;
class UAnimSequenceBase;

/** @brief NPC 行为包调度执行与空间感知反馈工具库 */
UCLASS()
class THECOVERTWEB_API UCWAIPackageExecutor : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	static void ExecuteCurrentPackage(ACWAIController* AI, float DeltaTime);
	static void ExecutePatrolPackage(ACWAIController* AI, float DeltaTime);
	static void ExecuteWanderPackage(ACWAIController* AI, float DeltaTime);
	static void ExecuteSentryPackage(ACWAIController* AI, float DeltaTime);
	static void ExecuteInvestigatePackage(ACWAIController* AI, float DeltaTime);
	static void ExecuteFleePackage(ACWAIController* AI, float DeltaTime);
	static void ExecuteDialoguePackage(ACWAIController* AI, float DeltaTime);
	static void ExecuteYieldPackage(ACWAIController* AI, float DeltaTime);
	static void ExecuteWorkStationPackage(ACWAIController* AI, float DeltaTime);
	static void ExecuteReportEventPackage(ACWAIController* AI, float DeltaTime);
	static void ExecuteTerritoryEscortPackage(ACWAIController* AI, float DeltaTime);
	static void ExecuteGuardZonePackage(ACWAIController* AI, float DeltaTime);
	static void TickPerceptionFeedback(ACWAIController* AI, float DeltaTime);
	static void AdvancePatrolWaypoint(ACWAIController* AI);
	static void PickNextWanderDestination(ACWAIController* AI);
	static void EmitBark(ACWAIController* AI, const FText& BarkText);
};
