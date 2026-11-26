// Copyright CausalWorld Project. All Rights Reserved.

#include "AI/CWAIController.h"
#include "Character/CWNPCCharacter.h"
#include "Character/CWCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AI/CWNPCAIDataAsset.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWHUD.h"
#include "Core/CWLog.h"
#include "SpecialStatsComponent.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "EngineUtils.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWWeaponDataAsset.h"
#include "Interaction/InteractionFlowDispatcher.h"
#include "Simulation/WorldSimulation.h"
#include "Kismet/GameplayStatics.h"

ACWAIController::ACWAIController()
{
	PrimaryActorTick.bCanEverTick = true;
	bWantsPlayerState = false;

	BehaviorTreeComponent = CreateDefaultSubobject<UBehaviorTreeComponent>(TEXT("BehaviorTreeComponent"));
	BlackboardComponent = CreateDefaultSubobject<UBlackboardComponent>(TEXT("BlackboardComponent"));
}

void ACWAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	ACWNPCCharacter* NPC = Cast<ACWNPCCharacter>(InPawn);
	if (!NPC)
	{
		return;
	}

	// 1. 若 NPC 指定了 DataAsset，载入行为包与感知参数
	if (NPC->AIDataAsset)
	{
		AIDataAsset = NPC->AIDataAsset;
		RegisteredPackages = AIDataAsset->AIPackages;
	}

	// 2. 若 NPC 具有实例级内联配置 (InlineAIPackages)，合并至可用行为包堆栈
	if (NPC->InlineAIPackages.Num() > 0)
	{
		RegisteredPackages.Append(NPC->InlineAIPackages);
	}

	// 3. 若未配置任何行为包，生成保底行为包（默认漫步）
	if (RegisteredPackages.Num() == 0)
	{
		FCWAIPackage DefaultPkg;
		DefaultPkg.PackageName = FName(TEXT("Default_Wander"));
		DefaultPkg.PackageType = ECWAIPackageType::Wander;
		DefaultPkg.Priority = 10;
		DefaultPkg.AnchorLocation = NPC->GetActorLocation();
		DefaultPkg.WanderRadius = 400.0f;
		DefaultPkg.MovementSpeed = 150.0f;
		DefaultPkg.DwellTimeMin = 2.0f;
		DefaultPkg.DwellTimeMax = 4.0f;
		RegisteredPackages.Add(DefaultPkg);
	}

	// 4. 初次评估并启动最高优先级行为包
	EvaluateActivePackage();
}

void ACWAIController::OnUnPossess()
{
	Super::OnUnPossess();
	bHasActivePackage = false;
	ThreatActor.Reset();
	CurrentDialoguePartner.Reset();
}

void ACWAIController::RegisterPackages(const TArray<FCWAIPackage>& InPackages)
{
	RegisteredPackages = InPackages;
	EvaluateActivePackage();
}

ACWNPCCharacter* ACWAIController::GetControlledNPC() const
{
	return Cast<ACWNPCCharacter>(GetPawn());
}

void ACWAIController::SetActionState(ECWAIActionState NewState)
{
	if (CurrentActionState != NewState)
	{
		ECWAIActionState OldState = CurrentActionState;
		CurrentActionState = NewState;
		OnActionStateChanged.Broadcast(OldState, NewState);
	}
}

bool ACWAIController::ShouldFleeFromThreat(AActor* InThreatActor) const
{
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || !NPC->SpecialStats)
	{
		return false;
	}

	const FString RoleStr = NPC->SpecialStats->RoleName.ToString();
	const bool bIsGuard = RoleStr.Contains(TEXT("Guard"));
	const bool bHasBrave = NPC->SpecialStats->Traits.HasTag(
		FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Brave")), false));
	const bool bHasCraven = NPC->SpecialStats->Traits.HasTag(
		FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Craven")), false));

	// 1. 守卫阵营 (Faction.Guard)：具有兵刃与守御职能，默认拔刀迎战！
	//    仅当生命值极低 (< 20%) 且具有胆怯特质时才会慌乱逃跑
	if (bIsGuard)
	{
		const float HPPercent = (NPC->SpecialStats->CurrentHealth / FMath::Max(1.0f, NPC->SpecialStats->GetMaxHealth())) * 100.0f;
		if (bHasCraven && HPPercent < 20.0f)
		{
			return true;
		}
		return false;
	}

	// 2. 具有勇敢特质 (Trait.Brave)：不退缩战斗
	if (bHasBrave)
	{
		return false;
	}

	// 3. 胆怯平民 (Trait.Craven) 或非武装平民/商人：遇袭恐慌狂奔
	if (bHasCraven || RoleStr.Contains(TEXT("Civilian")) || RoleStr.Contains(TEXT("Merchant")))
	{
		return true;
	}

	return false;
}

bool ACWAIController::ShouldYieldFromThreat(AActor* InThreatActor) const
{
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || !NPC->SpecialStats)
	{
		return false;
	}

	const float HPPercent = (NPC->SpecialStats->CurrentHealth / FMath::Max(1.0f, NPC->SpecialStats->GetMaxHealth())) * 100.0f;
	const bool bHasCraven = NPC->SpecialStats->Traits.HasTag(
		FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Craven")), false));

	if (bHasCraven && HPPercent <= CurrentPackage.SurrenderHealthPercent)
	{
		return true;
	}
	return false;
}

void ACWAIController::EvaluateActivePackage()
{
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || NPC->IsDead())
	{
		bHasActivePackage = false;
		return;
	}

	FCWAIPackage BestPackage;
	bool bFoundValidPackage = false;
	int32 HighestPriority = -99999;

	// ----------------------------------------------------
	// 1. 动态情境分支抢占 (Priority Preemption)
	// ----------------------------------------------------

	// 分支 A: 正在与玩家交涉对话中 (Dialogue, 优先级 200)
	if (CurrentDialoguePartner.IsValid())
	{
		bool bConfiguredDialogueFound = false;
		for (const FCWAIPackage& Pkg : RegisteredPackages)
		{
			if (Pkg.PackageType == ECWAIPackageType::Dialogue)
			{
				BestPackage = Pkg;
				bConfiguredDialogueFound = true;
				break;
			}
		}

		if (!bConfiguredDialogueFound)
		{
			BestPackage.PackageName = FName(TEXT("Dynamic_Dialogue"));
			BestPackage.PackageType = ECWAIPackageType::Dialogue;
			BestPackage.Priority = 200;
			BestPackage.AnchorLocation = NPC->GetActorLocation();
			BestPackage.MovementSpeed = 0.0f;
			BestPackage.AcceptanceRadius = 150.0f;
		}
		bFoundValidPackage = true;
		HighestPriority = BestPackage.Priority;
	}
	// 分支 B: 处于敌对战斗状态 (Hostile, 优先级 80-100)
	else if (AlertLevel == ECWAlertLevel::Hostile)
	{
		const bool bWantsFlee = ShouldFleeFromThreat(ThreatActor.Get());

		if (bWantsFlee)
		{
			// 胆怯特质：转入恐慌逃跑 (Flee)
			bool bConfiguredFleeFound = false;
			for (const FCWAIPackage& Pkg : RegisteredPackages)
			{
				if (Pkg.PackageType == ECWAIPackageType::Flee)
				{
					BestPackage = Pkg;
					bConfiguredFleeFound = true;
					break;
				}
			}
			if (!bConfiguredFleeFound)
			{
				BestPackage.PackageName = FName(TEXT("Dynamic_Flee"));
				BestPackage.PackageType = ECWAIPackageType::Flee;
				BestPackage.Priority = 80;
				BestPackage.MovementSpeed = 380.0f; // 疾步狂奔
				BestPackage.AcceptanceRadius = 100.0f;
				BestPackage.ActivationBark = AIDataAsset ? AIDataAsset->GetRandomFleeBark() : FText::FromString(TEXT("别杀我！救命啊！"));
			}
			bFoundValidPackage = true;
			HighestPriority = BestPackage.Priority;
		}
		else
		{
			// 守卫或勇敢特质：近战迎击 (Combat)
			bool bConfiguredCombatFound = false;
			for (const FCWAIPackage& Pkg : RegisteredPackages)
			{
				if (Pkg.PackageType == ECWAIPackageType::Combat)
				{
					BestPackage = Pkg;
					bConfiguredCombatFound = true;
					break;
				}
			}
			if (!bConfiguredCombatFound)
			{
				BestPackage.PackageName = FName(TEXT("Dynamic_Combat"));
				BestPackage.PackageType = ECWAIPackageType::Combat;
				BestPackage.Priority = 100;
				BestPackage.MovementSpeed = 260.0f;
				BestPackage.AcceptanceRadius = 130.0f;
				BestPackage.CombatEngagementDistance = 140.0f;
				BestPackage.AttackDamage = 12.0f;
				BestPackage.AttackCooldownDuration = 1.35f;
				BestPackage.ActivationBark = AIDataAsset ? AIDataAsset->GetRandomCombatBark() : FText::FromString(TEXT("拔出兵刃！以法律之名！"));
			}
			bFoundValidPackage = true;
			HighestPriority = BestPackage.Priority;
		}
	}
	// 分支 C: 察觉可疑声响 (Suspicious Investigate, 优先级 50)
	else if (AlertLevel == ECWAlertLevel::Suspicious && !SuspiciousInvestigationLocation.IsNearlyZero())
	{
		bool bConfiguredInvestigateFound = false;
		for (const FCWAIPackage& Pkg : RegisteredPackages)
		{
			if (Pkg.PackageType == ECWAIPackageType::Investigate)
			{
				BestPackage = Pkg;
				bConfiguredInvestigateFound = true;
				break;
			}
		}
		if (!bConfiguredInvestigateFound)
		{
			BestPackage.PackageName = FName(TEXT("Dynamic_Investigate"));
			BestPackage.PackageType = ECWAIPackageType::Investigate;
			BestPackage.Priority = 50;
			BestPackage.AnchorLocation = SuspiciousInvestigationLocation;
			BestPackage.MovementSpeed = 180.0f;
			BestPackage.AcceptanceRadius = 90.0f;
			BestPackage.DwellTimeMin = 3.0f;
			BestPackage.DwellTimeMax = 5.0f;
			BestPackage.ActivationBark = AIDataAsset ? AIDataAsset->GetRandomSuspiciousBark() : FText::FromString(TEXT("什么声音……谁在那里？"));
		}
		bFoundValidPackage = true;
		HighestPriority = BestPackage.Priority;
	}
	// 分支 D: 常态日常作息 (Wander / Patrol / Sentry / Yield)
	else
	{
		const float CurrentHPPercent = NPC->SpecialStats ?
			(NPC->SpecialStats->CurrentHealth / FMath::Max(1.0f, NPC->SpecialStats->GetMaxHealth()) * 100.0f) : 100.0f;

		for (const FCWAIPackage& Pkg : RegisteredPackages)
		{
			if (Pkg.PackageType == ECWAIPackageType::Combat ||
				Pkg.PackageType == ECWAIPackageType::Flee ||
				Pkg.PackageType == ECWAIPackageType::Investigate ||
				Pkg.PackageType == ECWAIPackageType::Dialogue)
			{
				continue;
			}

			if (CurrentHPPercent > Pkg.MaxHealthPercent)
			{
				continue;
			}

			if (Pkg.RequiredStateTag.IsValid())
			{
				if (!NPC->SpecialStats || !NPC->SpecialStats->Traits.HasTag(Pkg.RequiredStateTag))
				{
					continue;
				}
			}

			if (Pkg.Priority > HighestPriority)
			{
				HighestPriority = Pkg.Priority;
				BestPackage = Pkg;
				bFoundValidPackage = true;
			}
		}
	}

	// ----------------------------------------------------
	// 2. 状态切换与目标更新
	// ----------------------------------------------------
	if (bFoundValidPackage)
	{
		const bool bPackageChanged = (!bHasActivePackage || CurrentPackage.PackageName != BestPackage.PackageName || CurrentPackage.PackageType != BestPackage.PackageType);
		FCWAIPackage OldPackage = CurrentPackage;
		CurrentPackage = BestPackage;
		bHasActivePackage = true;

		if (bPackageChanged)
		{
			bIsDwelling = false;
			CurrentDwellTimer = 0.0f;

			if (!CurrentPackage.ActivationBark.IsEmpty())
			{
				EmitBark(CurrentPackage.ActivationBark);
			}

			// 初始化该行为包的首个目标点
			switch (CurrentPackage.PackageType)
			{
			case ECWAIPackageType::Patrol:
			{
				if (CurrentPackage.PatrolWaypoints.Num() > 0)
				{
					if (!CurrentPackage.PatrolWaypoints.IsValidIndex(CurrentWaypointIndex))
					{
						CurrentWaypointIndex = 0;
					}
					CurrentDestination = CurrentPackage.PatrolWaypoints[CurrentWaypointIndex];
				}
				else
				{
					CurrentDestination = NPC->GetActorLocation();
				}
				break;
			}
			case ECWAIPackageType::Wander:
			{
				PickNextWanderDestination();
				break;
			}
			case ECWAIPackageType::Sentry:
			{
				CurrentDestination = CurrentPackage.AnchorLocation.IsNearlyZero() ?
					NPC->InitialSpawnLocation : CurrentPackage.AnchorLocation;
				break;
			}
			case ECWAIPackageType::Investigate:
			{
				CurrentDestination = SuspiciousInvestigationLocation;
				InvestigationTimer = CurrentPackage.GetRandomDwellTime();
				InvestigationScanTimer = 0.0f;
				break;
			}
			case ECWAIPackageType::Combat:
			{
				if (ThreatActor.IsValid())
				{
					CurrentDestination = ThreatActor->GetActorLocation();
				}
				break;
			}
			case ECWAIPackageType::Flee:
			{
				FleeTimer = 0.0f;
				FleeRepathCooldown = 1.0f;
				if (ThreatActor.IsValid())
				{
					FVector AwayDir = (NPC->GetActorLocation() - ThreatActor->GetActorLocation()).GetSafeNormal2D();
					if (AwayDir.IsNearlyZero())
					{
						AwayDir = -NPC->GetActorForwardVector();
					}
					CurrentDestination = NPC->GetActorLocation() + AwayDir * 900.0f;
				}
				else
				{
					CurrentDestination = NPC->GetActorLocation() + FVector(500.f, 0.f, 0.f);
				}
				break;
			}
			case ECWAIPackageType::Dialogue:
			{
				CurrentDestination = NPC->GetActorLocation();
				break;
			}
			case ECWAIPackageType::Yield:
			{
				CurrentDestination = NPC->InitialSpawnLocation + FVector(0.f, 220.f, 0.f);
				break;
			}
			default:
				CurrentDestination = NPC->GetActorLocation();
				break;
			}

			OnPackageChanged.Broadcast(OldPackage, CurrentPackage);

			UE_LOG(LogCW, Log, TEXT("[AIPackage] %s 切换激活行为包: %s (类型: %d, 优先级: %d) -> 目标: %s"),
				*NPC->NPCID.ToString(), *CurrentPackage.PackageName.ToString(),
				static_cast<int32>(CurrentPackage.PackageType), CurrentPackage.Priority,
				*CurrentDestination.ToString());
		}
	}
}

bool ACWAIController::IsDrivenByBehaviorTree() const
{
	return bDrivePackagesFromBehaviorTree || (BehaviorTreeComponent && BehaviorTreeComponent->IsRunning());
}

void ACWAIController::DriveMovementTowards(const FVector& TargetLocation, float AcceptanceRadius, float InputScale, bool bAllowNavMeshPathfinding)
{
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || NPC->IsDead())
	{
		return;
	}

	const FVector MoveDir = (TargetLocation - NPC->GetActorLocation()).GetSafeNormal2D();
	if (MoveDir.IsNearlyZero())
	{
		return;
	}

	if (bAllowNavMeshPathfinding)
	{
		const EPathFollowingRequestResult::Type MoveReq = MoveToLocation(TargetLocation, AcceptanceRadius, false, true, true, false);
		if (MoveReq == EPathFollowingRequestResult::RequestSuccessful)
		{
			return;
		}
	}

	NPC->AddMovementInput(MoveDir, FMath::Clamp(InputScale, 0.0f, 1.0f));
}

void ACWAIController::DriveMovementAlongDirection(const FVector& WorldDirection, float InputScale)
{
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || NPC->IsDead())
	{
		return;
	}

	const FVector MoveDir = WorldDirection.GetSafeNormal2D();
	if (MoveDir.IsNearlyZero())
	{
		return;
	}

	if (GetMoveStatus() == EPathFollowingStatus::Moving)
	{
		StopMovement();
	}
	NPC->AddMovementInput(MoveDir, FMath::Clamp(InputScale, 0.0f, 1.0f));
}

void ACWAIController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || NPC->IsDead())
	{
		return;
	}

	// Beat 0 沉吟计时与 Two-Beat 物理抵达推进
	if (bIsContemplating)
	{
		ContemplationRemaining -= DeltaTime;
		StopMovement();
		if (ContemplationRemaining <= 0.0f)
		{
			bIsContemplating = false;
		}
	}

	if (bTwoBeatActive)
	{
		TickTwoBeatAction(DeltaTime);
	}

	const bool bBTDriven = IsDrivenByBehaviorTree();

	// 1. 仅在非 BehaviorTree 接管模式下由 Tick 评估感知，避免与 BTService_CWPerception 双重触发
	if (!bBTDriven)
	{
		TickPerceptionFeedback(DeltaTime);
	}

	// 2. 周期性检查行为包堆栈抢占条件
	EvaluateActivePackage();

	// 3. 仅在非 BehaviorTree 接管模式下由 Tick 步进行为包位移，避免与 BTTask_CWExecutePackage 冲突
	if (!bBTDriven && bHasActivePackage)
	{
		ExecuteCurrentPackage(DeltaTime);
	}
}

void ACWAIController::ExecuteCurrentPackage(float DeltaTime)
{
	if (LastPackageExecutedFrame == GFrameCounter)
	{
		return;
	}
	LastPackageExecutedFrame = GFrameCounter;

	switch (CurrentPackage.PackageType)
	{
	case ECWAIPackageType::Patrol:
		ExecutePatrolPackage(DeltaTime);
		break;
	case ECWAIPackageType::Wander:
		ExecuteWanderPackage(DeltaTime);
		break;
	case ECWAIPackageType::Sentry:
		ExecuteSentryPackage(DeltaTime);
		break;
	case ECWAIPackageType::Investigate:
		ExecuteInvestigatePackage(DeltaTime);
		break;
	case ECWAIPackageType::Combat:
		ExecuteCombatPackage(DeltaTime);
		break;
	case ECWAIPackageType::Flee:
		ExecuteFleePackage(DeltaTime);
		break;
	case ECWAIPackageType::Dialogue:
		ExecuteDialoguePackage(DeltaTime);
		break;
	case ECWAIPackageType::Yield:
		ExecuteYieldPackage(DeltaTime);
		break;
	default:
		break;
	}
}

void ACWAIController::ExecutePatrolPackage(float DeltaTime)
{
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || NPC->IsDead()) return;

	if (bIsDwelling)
	{
		SetActionState(ECWAIActionState::Dwelling);
		CurrentDwellTimer += DeltaTime;
		if (CurrentDwellTimer >= CurrentDwellDuration)
		{
			bIsDwelling = false;
			CurrentDwellTimer = 0.0f;
			AdvancePatrolWaypoint();
		}
		return;
	}

	const FVector PawnLoc = NPC->GetActorLocation();
	const float Dist2D = FVector::Dist2D(PawnLoc, CurrentDestination);

	if (Dist2D <= CurrentPackage.AcceptanceRadius)
	{
		bIsDwelling = true;
		CurrentDwellTimer = 0.0f;
		CurrentDwellDuration = CurrentPackage.GetRandomDwellTime();

		if (CurrentPackage.IdleBarks.Num() > 0 && FMath::RandRange(0, 100) < 60)
		{
			int32 BarkIdx = FMath::RandRange(0, CurrentPackage.IdleBarks.Num() - 1);
			EmitBark(CurrentPackage.IdleBarks[BarkIdx]);
		}
	}
	else
	{
		SetActionState(ECWAIActionState::Moving);
		FVector MoveDir = (CurrentDestination - PawnLoc).GetSafeNormal2D();
		if (!MoveDir.IsNearlyZero())
		{
			FRotator TargetRot = MoveDir.Rotation();
			NPC->SetActorRotation(FMath::RInterpTo(NPC->GetActorRotation(), TargetRot, DeltaTime, 8.0f));
			DriveMovementTowards(CurrentDestination, CurrentPackage.AcceptanceRadius, 1.0f, true);
		}
	}
}

void ACWAIController::ExecuteWanderPackage(float DeltaTime)
{
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || NPC->IsDead()) return;

	if (bIsDwelling)
	{
		SetActionState(ECWAIActionState::Dwelling);
		CurrentDwellTimer += DeltaTime;
		if (CurrentDwellTimer >= CurrentDwellDuration)
		{
			bIsDwelling = false;
			CurrentDwellTimer = 0.0f;
			PickNextWanderDestination();
		}
		return;
	}

	const FVector PawnLoc = NPC->GetActorLocation();
	const float Dist2D = FVector::Dist2D(PawnLoc, CurrentDestination);

	if (Dist2D <= CurrentPackage.AcceptanceRadius)
	{
		bIsDwelling = true;
		CurrentDwellTimer = 0.0f;
		CurrentDwellDuration = CurrentPackage.GetRandomDwellTime();

		if (CurrentPackage.IdleBarks.Num() > 0 && FMath::RandRange(0, 100) < 65)
		{
			int32 BarkIdx = FMath::RandRange(0, CurrentPackage.IdleBarks.Num() - 1);
			EmitBark(CurrentPackage.IdleBarks[BarkIdx]);
		}
	}
	else
	{
		SetActionState(ECWAIActionState::Moving);
		FVector MoveDir = (CurrentDestination - PawnLoc).GetSafeNormal2D();
		if (!MoveDir.IsNearlyZero())
		{
			FRotator TargetRot = MoveDir.Rotation();
			NPC->SetActorRotation(FMath::RInterpTo(NPC->GetActorRotation(), TargetRot, DeltaTime, 8.0f));
			DriveMovementTowards(CurrentDestination, CurrentPackage.AcceptanceRadius, 1.0f, true);
		}
	}
}

void ACWAIController::ExecuteSentryPackage(float DeltaTime)
{
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || NPC->IsDead()) return;

	SetActionState(ECWAIActionState::Idle);
	const FVector PawnLoc = NPC->GetActorLocation();
	const float Dist2D = FVector::Dist2D(PawnLoc, CurrentDestination);

	if (Dist2D > CurrentPackage.AcceptanceRadius && !CurrentDestination.IsNearlyZero())
	{
		// 偏离岗哨位置时平缓归位
		FVector MoveDir = (CurrentDestination - PawnLoc).GetSafeNormal2D();
		FRotator TargetRot = MoveDir.Rotation();
		NPC->SetActorRotation(FMath::RInterpTo(NPC->GetActorRotation(), TargetRot, DeltaTime, 6.0f));
		DriveMovementTowards(CurrentDestination, CurrentPackage.AcceptanceRadius, 0.6f, true);
	}
	else
	{
		// 站桩岗哨微调视口，周期性观察四周
		bIsDwelling = true;
		CurrentDwellTimer += DeltaTime;
		if (CurrentDwellTimer >= 4.0f)
		{
			CurrentDwellTimer = 0.0f;
			if (CurrentPackage.IdleBarks.Num() > 0 && FMath::RandRange(0, 100) < 50)
			{
				int32 BarkIdx = FMath::RandRange(0, CurrentPackage.IdleBarks.Num() - 1);
				EmitBark(CurrentPackage.IdleBarks[BarkIdx]);
			}
		}
	}
}

void ACWAIController::ExecuteInvestigatePackage(float DeltaTime)
{
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || NPC->IsDead()) return;

	const FVector PawnLoc = NPC->GetActorLocation();
	const float Dist2D = FVector::Dist2D(PawnLoc, CurrentDestination);

	if (Dist2D > CurrentPackage.AcceptanceRadius)
	{
		// 前往可疑声源
		SetActionState(ECWAIActionState::Moving);
		FVector MoveDir = (CurrentDestination - PawnLoc).GetSafeNormal2D();
		if (!MoveDir.IsNearlyZero())
		{
			FRotator TargetRot = MoveDir.Rotation();
			NPC->SetActorRotation(FMath::RInterpTo(NPC->GetActorRotation(), TargetRot, DeltaTime, 8.0f));
			DriveMovementTowards(CurrentDestination, CurrentPackage.AcceptanceRadius, 1.0f, true);
		}
	}
	else
	{
		// 到达声源点：驻留并左右四顾勘验
		SetActionState(ECWAIActionState::Investigating);
		InvestigationTimer -= DeltaTime;
		InvestigationScanTimer += DeltaTime;

		// 平缓扫视
		FRotator YawOffset(0.f, FMath::Sin(InvestigationScanTimer * 2.2f) * 40.0f * DeltaTime * 2.0f, 0.f);
		NPC->AddActorLocalRotation(YawOffset);

		if (InvestigationTimer <= 0.0f)
		{
			// 勘验完毕未发现异常，解除警觉，回归平静常态
			EmitBark(FText::FromString(TEXT("看来是我多心了……什么都没有。")));
			SetAlertLevel(ECWAlertLevel::Normal);
			SuspiciousInvestigationLocation = FVector::ZeroVector;
			EvaluateActivePackage();
		}
	}
}

void ACWAIController::ExecuteCombatPackage(float DeltaTime)
{
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || NPC->IsDead()) return;

	// 1. 目标有效性核验与自动索敌恢复兜底
	if (!ThreatActor.IsValid())
	{
		if (NPC->CombatTarget.IsValid())
		{
			ThreatActor = NPC->CombatTarget;
		}
		else
		{
			APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
			if (PlayerPawn)
			{
				ThreatActor = PlayerPawn;
				NPC->CombatTarget = PlayerPawn;
			}
		}
	}

	if (!ThreatActor.IsValid())
	{
		// 目标已失效或阵亡，退出战斗恢复常态
		SetAlertLevel(ECWAlertLevel::Normal);
		NPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Sentry_Idle);
		NPC->CombatTarget = nullptr;
		EvaluateActivePackage();
		return;
	}

	// 检查目标生命状态（若为已阵亡玩家或NPC，停手脱战）
	if (ACWCharacter* TargetChar = Cast<ACWCharacter>(ThreatActor.Get()))
	{
		if (TargetChar->SpecialStats && TargetChar->SpecialStats->IsDead())
		{
			ThreatActor = nullptr;
			SetAlertLevel(ECWAlertLevel::Normal);
			NPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Sentry_Idle);
			NPC->CombatTarget = nullptr;
			EvaluateActivePackage();
			return;
		}
	}
	else if (ACWNPCCharacter* TargetNPC = Cast<ACWNPCCharacter>(ThreatActor.Get()))
	{
		if (TargetNPC->IsDead())
		{
			ThreatActor = nullptr;
			SetAlertLevel(ECWAlertLevel::Normal);
			NPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Sentry_Idle);
			NPC->CombatTarget = nullptr;
			EvaluateActivePackage();
			return;
		}
	}

	// 濒死/胆怯判定：生命值低于临界阈值触发求饶投降 (Yield)
	if (ShouldYieldFromThreat(ThreatActor.Get()))
	{
		TriggerYield(ThreatActor.Get());
		return;
	}

	const FVector PawnLoc = NPC->GetActorLocation();
	const FVector TargetLoc = ThreatActor->GetActorLocation();
	const float Dist2D = FVector::Dist2D(PawnLoc, TargetLoc);
	const FVector ToTarget = (TargetLoc - PawnLoc).GetSafeNormal2D();

	// 始终平滑面向攻击目标 (保证视角绝对不偏转锁死)
	if (!ToTarget.IsNearlyZero())
	{
		FRotator TargetRot = ToTarget.Rotation();
		NPC->SetActorRotation(FMath::RInterpTo(NPC->GetActorRotation(), TargetRot, DeltaTime, 12.0f));
	}

	// 推进类魂战术通用冷却与计时器
	CombatActionCooldown = FMath::Max(0.0f, CombatActionCooldown - DeltaTime);
	DefenseReactionCooldown = FMath::Max(0.0f, DefenseReactionCooldown - DeltaTime);

	// 动态切换环绕方向（每隔 2.0~4.0 秒动态变向）
	StrafeDirectionTimer -= DeltaTime;
	if (StrafeDirectionTimer <= 0.0f)
	{
		StrafeDirection = (FMath::RandRange(0, 1) == 0) ? -1 : 1;
		StrafeDirectionTimer = FMath::RandRange(2.0f, 4.0f);
	}

	// 举盾维持时长递减
	if (BlockHoldTimer > 0.0f)
	{
		BlockHoldTimer -= DeltaTime;
		if (BlockHoldTimer <= 0.0f)
		{
			NPC->RequestCombatBlock(false);
		}
	}

	UCWCombatComponent* NPCCombat = NPC->GetCombatComponent();
	const bool bHasSoulsCombat = (NPCCombat && NPCCombat->GetCurrentWeapon() && (NPC->bUseSkeletalAnimation || (NPC->GetMesh() && NPC->GetMesh()->GetSkeletalMeshAsset())));

	// =========================================================================
	// 分支 A: 具有骨骼动画与武器资产的类魂高阶战斗 AI (Soulslike Tactical AI)
	// =========================================================================
	if (bHasSoulsCombat)
	{
		const ECWCombatActionState CombatState = NPCCombat->CurrentCombatState;

		// 1. 受创硬直 / 架势崩溃 / 弹刀后仰：完全丧失行动能力，立即打断并清空前摇蓄势
		if (CombatState == ECWCombatActionState::Staggered ||
			CombatState == ECWCombatActionState::PoiseBroken ||
			CombatState == ECWCombatActionState::Deflected)
		{
			AttackWindupTimer = 0.0f;
			PlannedAttackType = ECWAttackType::None;
			if (BlockHoldTimer > 0.0f)
			{
				BlockHoldTimer = 0.0f;
				NPC->RequestCombatBlock(false);
			}
			SetActionState(ECWAIActionState::Idle);
			return;
		}

		// 2. 出招蓄势起手阶段 (Telegraphed Windup / Attack Tell)
		// 怪物出招前停步蓄势 0.35~0.5s，给予玩家充分的视觉预判与反应窗口（翻滚/举盾/招架/抢先打断）
		if (AttackWindupTimer > 0.0f)
		{
			AttackWindupTimer -= DeltaTime;
			SetActionState(ECWAIActionState::Attacking);

			// 若蓄势期间被打断或死亡，则直接终止
			if (CombatState != ECWCombatActionState::Idle && CombatState != ECWCombatActionState::Recovery)
			{
				AttackWindupTimer = 0.0f;
				PlannedAttackType = ECWAttackType::None;
				return;
			}

			// 倒计时结束，正手释放攻击！
			if (AttackWindupTimer <= 0.0f)
			{
				if (PlannedAttackType == ECWAttackType::Heavy1)
				{
					NPC->RequestCombatHeavyAttack();
				}
				else if (PlannedAttackType == ECWAttackType::WeaponArt)
				{
					NPC->RequestCombatWeaponArt();
				}
				else
				{
					NPC->RequestCombatLightAttack();
				}
				PlannedAttackType = ECWAttackType::None;
			}
			return;
		}

		// 3. 战术翻滚无敌帧中：保持翻滚动作推进
		if (CombatState == ECWCombatActionState::Dodge)
		{
			SetActionState(ECWAIActionState::Moving);
			return;
		}

		// 4. 挥砍动作进行中 (Windup / ActiveDamage)：保持瞄准并检测连招步进
		if (CombatState == ECWCombatActionState::Windup || CombatState == ECWCombatActionState::ActiveDamage)
		{
			SetActionState(ECWAIActionState::Attacking);

			// 连招平滑步进：必须在招式后半段（Progress >= ComboCancelRatio 0.70f）后才允许衔接下一击
			const float Progress = NPCCombat->GetActiveAttackProgress();
			if (Progress >= NPCCombat->ComboCancelRatio && CurrentComboStep < PlannedComboHits && Dist2D <= 260.0f)
			{
				if (Progress < 0.95f)
				{
					NPC->RequestCombatLightAttack();
					CurrentComboStep++;
				}
			}
			return;
		}

		// 5. 招式收尾阶段 (Recovery)：触发战术拉扯调息，向玩家暴露 1.2~1.8s 的后摇大破绽！
		if (CombatState == ECWCombatActionState::Recovery)
		{
			if (!bIsCombatRetreating && CombatRetreatTimer <= 0.0f)
			{
				bIsCombatRetreating = true;
				CombatRetreatTimer = FMath::RandRange(1.2f, 1.8f);
				CurrentComboStep = 0;
				// 调息时放下盾牌，身位大开
				if (BlockHoldTimer > 0.0f)
				{
					BlockHoldTimer = 0.0f;
					NPC->RequestCombatBlock(false);
				}
			}
		}

		// 6. 招式收尾后的战术调息 (Combat Recovery Whiff Punish Window)
		// 黑魂经典核心机制：敌人出招后摇露大破绽，在原地喘息（极慢微调 30cm/s），绝不疾退逃跑！
		// 确保玩家能够轻松突进并惩罚后摇（Whiff Punish）。
		if (bIsCombatRetreating)
		{
			CombatRetreatTimer -= DeltaTime;
			SetActionState(ECWAIActionState::Moving);

			FVector TangentDir = FVector::CrossProduct(ToTarget, FVector::UpVector) * (float)StrafeDirection;
			FVector RecoveryDriftDir = (-ToTarget * 0.3f + TangentDir * 0.7f).GetSafeNormal2D();
			DriveMovementAlongDirection(RecoveryDriftDir, 0.2f);

			if (CombatRetreatTimer <= 0.0f || Dist2D >= 300.0f)
			{
				bIsCombatRetreating = false;
				CombatRetreatTimer = 0.0f;
			}
			return;
		}

		// 7. 即时防御反制机制 (Reactive Defense against Player Attacks)
		ACWCharacter* PlayerChar = Cast<ACWCharacter>(ThreatActor.Get());
		UCWCombatComponent* PlayerCombat = PlayerChar ? PlayerChar->GetCombatComponent() : nullptr;
		if (PlayerCombat && Dist2D <= 280.0f && DefenseReactionCooldown <= 0.0f && !bIsCombatRetreating)
		{
			const bool bPlayerAttacking = (PlayerCombat->CurrentCombatState == ECWCombatActionState::Windup ||
										   PlayerCombat->CurrentCombatState == ECWCombatActionState::ActiveDamage);
			if (bPlayerAttacking && CombatState == ECWCombatActionState::Idle && AttackWindupTimer <= 0.0f)
			{
				const int32 DefenseRoll = FMath::RandRange(0, 100);
				FVector TangentDir = FVector::CrossProduct(ToTarget, FVector::UpVector) * (float)StrafeDirection;

				if (DefenseRoll < 60)
				{
					// 60% 举盾防御 (Block)：硬派类魂沉稳站桩架盾，承受玩家劈砍打铁，让玩家通过削韧破防
					NPC->RequestCombatBlock(true);
					BlockHoldTimer = FMath::RandRange(1.0f, 1.5f);
					DefenseReactionCooldown = FMath::RandRange(2.0f, 3.2f);
				}
				else if (DefenseRoll < 90)
				{
					// 30% 反应迟缓/硬抗 (Hesitate/Take Hit)：直接承受伤害与受创硬直，让玩家的攻击能够实打实命中！
					DefenseReactionCooldown = FMath::RandRange(1.8f, 2.6f);
				}
				else if (DefenseRoll < 95)
				{
					// 5% 罕见招架弹反 (Parry)
					NPC->RequestCombatParry();
					DefenseReactionCooldown = FMath::RandRange(4.0f, 6.0f);
					return;
				}
				else
				{
					// 5% 罕见战术翻滚 (Dodge Roll with I-Frames)
					FVector DodgeDir = (-ToTarget * 0.5f + TangentDir * 0.85f).GetSafeNormal2D();
					NPC->RequestCombatDodge(DodgeDir);
					DefenseReactionCooldown = FMath::RandRange(4.0f, 6.0f);
					return;
				}
			}
		}

		// 8. 空间与距离管理：对峙戒备步态 (Tactical Standoff & Circling)
		FVector TangentDir = FVector::CrossProduct(ToTarget, FVector::UpVector) * (float)StrafeDirection;
		const float OptimalMeleeDist = 155.0f; // 缩短对峙距离至 155cm，确保处于真实近战肉搏射程
		const float BaseDuelSpeed = 60.0f; // 沉稳的类魂决斗移速降低 50% (原 120.0f -> 60.0f)
		const float DuelMoveSpeed = (NPC && NPC->SpecialStats) ? NPC->SpecialStats->CalculateDerivedMovementSpeed(BaseDuelSpeed, false) : BaseDuelSpeed;

		// 巡游中周期性主动架盾警戒
		GuardStanceTimer -= DeltaTime;
		if (GuardStanceTimer <= 0.0f && CombatState == ECWCombatActionState::Idle && !bIsCombatRetreating)
		{
			const bool bShouldGuard = (FMath::RandRange(0, 100) < 60);
			NPC->RequestCombatBlock(bShouldGuard);
			BlockHoldTimer = bShouldGuard ? FMath::RandRange(1.8f, 3.0f) : 0.0f;
			GuardStanceTimer = FMath::RandRange(2.5f, 4.0f);
		}

		if (Dist2D > 320.0f)
		{
			// 远距离：平缓踱步逼近
			SetActionState(ECWAIActionState::Moving);
			DriveMovementTowards(TargetLoc, OptimalMeleeDist, 1.0f, true);
		}
		else if (Dist2D > 130.0f)
		{
			// 中近距离 (130~320cm)：对峙环绕步态 (Circling) —— 围绕玩家侧移巡游，绝不主动后退拉开身位
			SetActionState(ECWAIActionState::Moving);

			FVector StrafeDir = TangentDir;
			if (Dist2D > 200.0f)
			{
				StrafeDir = (TangentDir * 0.70f + ToTarget * 0.45f).GetSafeNormal2D();
			}
			else
			{
				// 保持切向绕步，不向后退缩
				StrafeDir = TangentDir;
			}

			DriveMovementAlongDirection(StrafeDir, 0.75f);
		}
		else
		{
			// 极近距离 (<130cm)：纯侧向微调身位，坚决不向后滑步逃跑，方便玩家出拳命中
			SetActionState(ECWAIActionState::Moving);
			DriveMovementAlongDirection(TangentDir, 0.4f);
		}

		// 9. 战术进攻决策：开启前摇蓄势 (Telegraphed Attack Windup)
		if (CombatActionCooldown <= 0.0f && Dist2D <= 250.0f && CombatState == ECWCombatActionState::Idle && AttackWindupTimer <= 0.0f && !bIsCombatRetreating)
		{
			// 放下防御姿态，开始抬手蓄势
			if (BlockHoldTimer > 0.0f)
			{
				BlockHoldTimer = 0.0f;
				NPC->RequestCombatBlock(false);
			}

			SetActionState(ECWAIActionState::Attacking);
			const int32 AttackRoll = FMath::RandRange(0, 100);

			if (AttackRoll < 65)
			{
				// 65% 单发试探或两段连击（70% 单发试探，30% 两连招）
				PlannedAttackType = ECWAttackType::Light1;
				PlannedComboHits = (FMath::RandRange(0, 100) < 70) ? 1 : 2;
				CurrentComboStep = 1;
				AttackWindupTimer = FMath::RandRange(0.35f, 0.45f); // 0.4s 抬手预警
				CombatActionCooldown = FMath::RandRange(2.2f, 3.2f);
			}
			else if (AttackRoll < 90)
			{
				// 25% 蓄力霸体重斩 (Heavy Attack: 动作长、带霸体、高伤害高削韧)
				PlannedAttackType = ECWAttackType::Heavy1;
				PlannedComboHits = 1;
				CurrentComboStep = 1;
				AttackWindupTimer = FMath::RandRange(0.50f, 0.65f); // 0.55s 沉重大抬手
				CombatActionCooldown = FMath::RandRange(3.0f, 4.2f);
			}
			else
			{
				// 10% 专属武器战技 (Weapon Art: 升龙飞踢)
				PlannedAttackType = ECWAttackType::WeaponArt;
				PlannedComboHits = 1;
				CurrentComboStep = 1;
				AttackWindupTimer = 0.40f;
				CombatActionCooldown = FMath::RandRange(3.5f, 4.8f);
			}

			// 进攻前摇台词挑衅
			if (CurrentPackage.IdleBarks.Num() > 0 && FMath::RandRange(0, 100) < 40)
			{
				int32 BarkIdx = FMath::RandRange(0, CurrentPackage.IdleBarks.Num() - 1);
				EmitBark(CurrentPackage.IdleBarks[BarkIdx]);
			}
		}

		return;
	}

	// =========================================================================
	// 分支 B: 白盒 / 无武器 / 基础 NPC 回退逻辑 (保持原有逻辑与向后兼容)
	// =========================================================================
	if (NPC->IsAttacking())
	{
		SetActionState(ECWAIActionState::Attacking);
		return;
	}

	const ECWCombatMode Mode = CurrentPackage.CombatMode;
	float EngagementDist = CurrentPackage.CombatEngagementDistance;
	if (EngagementDist <= 0.0f)
	{
		switch (Mode)
		{
		case ECWCombatMode::Ranged:
			EngagementDist = 650.0f;
			break;
		case ECWCombatMode::Magic:
			EngagementDist = 550.0f;
			break;
		case ECWCombatMode::Defensive:
			EngagementDist = 180.0f;
			break;
		case ECWCombatMode::Melee:
		default:
			EngagementDist = 140.0f;
			break;
		}
	}

	// 远程/法术模式下拉开身位 (Kite Backwards)
	if ((Mode == ECWCombatMode::Ranged || Mode == ECWCombatMode::Magic) && Dist2D < 200.0f)
	{
		SetActionState(ECWAIActionState::Moving);
		DriveMovementAlongDirection(-ToTarget, 0.75f);
	}
	else if (Dist2D > EngagementDist)
	{
		// 处于攻击范围外：平滑跑步追击
		SetActionState(ECWAIActionState::Moving);
		DriveMovementTowards(TargetLoc, EngagementDist, 1.0f, true);
	}
	else
	{
		// 已进入攻击范围：触发战术攻击
		SetActionState(ECWAIActionState::Attacking);
		NPC->MeleeAttackCooldown -= DeltaTime;

		if (NPC->MeleeAttackCooldown <= 0.0f)
		{
			NPC->TriggerMeleeAttack(ThreatActor.Get());
			const float Cooldown = CurrentPackage.AttackCooldownDuration > 0.0f ?
				CurrentPackage.AttackCooldownDuration : (Mode == ECWCombatMode::Defensive ? 2.2f : 1.35f);
			NPC->MeleeAttackCooldown = Cooldown;

			if (CurrentPackage.IdleBarks.Num() > 0 && FMath::RandRange(0, 100) < 35)
			{
				int32 BarkIdx = FMath::RandRange(0, CurrentPackage.IdleBarks.Num() - 1);
				EmitBark(CurrentPackage.IdleBarks[BarkIdx]);
			}
		}
	}
}

void ACWAIController::ExecuteFleePackage(float DeltaTime)
{
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || NPC->IsDead()) return;

	SetActionState(ECWAIActionState::Fleeing);
	FleeTimer += DeltaTime;
	FleeRepathCooldown -= DeltaTime;

	const FVector PawnLoc = NPC->GetActorLocation();

	if (ThreatActor.IsValid())
	{
		const float DistToThreat = FVector::Dist2D(PawnLoc, ThreatActor->GetActorLocation());
		const float SafeDist = CurrentPackage.FleeSafeDistance > 0.0f ? CurrentPackage.FleeSafeDistance : 850.0f;

		// 判定脱战成功条件：距离危险源超过安全距离且持续奔逃 4 秒以上
		if (DistToThreat >= SafeDist && FleeTimer >= 4.0f)
		{
			EmitBark(FText::FromString(TEXT("呼……终于甩掉了！吓死我了……")));
			SetAlertLevel(ECWAlertLevel::Normal);
			ThreatActor.Reset();
			NPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Sentry_Idle);
			NPC->CombatTarget = nullptr;
			EvaluateActivePackage();
			return;
		}

		// 周期性重新计算背离危险源的逃跑目标 (防频闪抖动)
		if (FleeRepathCooldown <= 0.0f)
		{
			FVector AwayDir = (PawnLoc - ThreatActor->GetActorLocation()).GetSafeNormal2D();
			if (AwayDir.IsNearlyZero())
			{
				AwayDir = -NPC->GetActorForwardVector();
			}
			CurrentDestination = PawnLoc + AwayDir * 900.0f;
			FleeRepathCooldown = 1.2f;
		}
	}

	// 向远离危险方向狂奔
	FVector MoveDir = (CurrentDestination - PawnLoc).GetSafeNormal2D();
	if (!MoveDir.IsNearlyZero())
	{
		// 严密面向行进逃跑方向，绝对不再与玩家朝向对抗
		FRotator TargetRot = MoveDir.Rotation();
		NPC->SetActorRotation(FMath::RInterpTo(NPC->GetActorRotation(), TargetRot, DeltaTime, 10.0f));
		DriveMovementTowards(CurrentDestination, CurrentPackage.AcceptanceRadius, 1.0f, true);
	}
}

void ACWAIController::ExecuteDialoguePackage(float DeltaTime)
{
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || NPC->IsDead()) return;

	SetActionState(ECWAIActionState::Interacting);
	StopMovement();
	if (NPC->GetCharacterMovement())
	{
		NPC->GetCharacterMovement()->StopMovementImmediately();
	}

	// 原地驻留，视口平滑面向对话交互对象
	if (CurrentDialoguePartner.IsValid())
	{
		FVector ToPlayer = (CurrentDialoguePartner->GetActorLocation() - NPC->GetActorLocation()).GetSafeNormal2D();
		if (!ToPlayer.IsNearlyZero())
		{
			FRotator TargetRot = ToPlayer.Rotation();
			NPC->SetActorRotation(FMath::RInterpTo(NPC->GetActorRotation(), TargetRot, DeltaTime, 8.0f));
		}
	}
}

void ACWAIController::ExecuteYieldPackage(float DeltaTime)
{
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || NPC->IsDead()) return;

	SetActionState(ECWAIActionState::Yielding);
	// 妥协求饶或侧向退避
	FVector YieldTarget = NPC->InitialSpawnLocation + FVector(0.f, 220.f, 0.f);
	const FVector PawnLoc = NPC->GetActorLocation();

	if (FVector::Dist2D(PawnLoc, YieldTarget) > 20.0f)
	{
		FVector Dir = (YieldTarget - PawnLoc).GetSafeNormal2D();
		FRotator TargetRot = Dir.Rotation();
		NPC->SetActorRotation(FMath::RInterpTo(NPC->GetActorRotation(), TargetRot, DeltaTime, 8.0f));
		DriveMovementTowards(YieldTarget, 20.0f, 0.5f, true);
	}
}

void ACWAIController::TickPerceptionFeedback(float DeltaTime)
{
	if (LastPerceptionTickFrame == GFrameCounter)
	{
		return;
	}
	LastPerceptionTickFrame = GFrameCounter;
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || NPC->IsDead())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	ACWCharacter* Player = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	if (!Player)
	{
		return;
	}

	const FVector PawnLoc = NPC->GetActorLocation();
	const FVector PlayerLoc = Player->GetActorLocation();
	const float DistToPlayer = FVector::Dist2D(PawnLoc, PlayerLoc);

	if (GreetingCooldownTimer > 0.0f)
	{
		GreetingCooldownTimer -= DeltaTime;
	}

	// ----------------------------------------------------
	// 1. 常态玩家接近注视 (Look-At Tracking) - 仅在常态和平且未忙碌时执行
	// ----------------------------------------------------
	const float LookAtRadius = AIDataAsset ? AIDataAsset->PlayerLookAtRadius : 450.0f;
	if (AlertLevel == ECWAlertLevel::Normal && CurrentActionState != ECWAIActionState::Attacking &&
		CurrentActionState != ECWAIActionState::Fleeing && DistToPlayer <= LookAtRadius)
	{
		FVector Forward = NPC->GetActorForwardVector();
		FVector ToPlayer = (PlayerLoc - PawnLoc).GetSafeNormal2D();
		float Dot = FVector::DotProduct(Forward, ToPlayer);

		if (Dot > 0.45f)
		{
			FRotator DesiredRot = ToPlayer.Rotation();
			NPC->SetActorRotation(FMath::RInterpTo(NPC->GetActorRotation(), DesiredRot, DeltaTime, 3.5f));
		}
	}

	// ----------------------------------------------------
	// 2. 主动寒暄问候 (Greeting)
	// ----------------------------------------------------
	const float GreetingRadius = AIDataAsset ? AIDataAsset->GreetingRadius : 250.0f;
	if (AlertLevel == ECWAlertLevel::Normal && DistToPlayer <= GreetingRadius && GreetingCooldownTimer <= 0.0f)
	{
		FVector Forward = NPC->GetActorForwardVector();
		FVector ToPlayer = (PlayerLoc - PawnLoc).GetSafeNormal2D();
		if (FVector::DotProduct(Forward, ToPlayer) > 0.4f)
		{
			GreetingCooldownTimer = AIDataAsset ? AIDataAsset->GreetingCooldown : 15.0f;
			FText GreetBark = AIDataAsset ? AIDataAsset->GetRandomGreetingBark() : FText::FromString(TEXT("你好，旅人。"));
			EmitBark(GreetBark);
		}
	}

	// ----------------------------------------------------
	// 3. 听觉潜行与声响起疑感知 (Hearing & Suspicious Sound)
	// ----------------------------------------------------
	if (AlertLevel == ECWAlertLevel::Normal)
	{
		const float NormalHearingRadius = AIDataAsset ? AIDataAsset->HearingRadius : 350.0f;
		const float StealthHearingRadius = AIDataAsset ? AIDataAsset->StealthHearingRadius : 75.0f;

		bool bSoundHeard = false;
		if (Player->IsInStealthMode())
		{
			if (DistToPlayer <= StealthHearingRadius)
			{
				bSoundHeard = true;
			}
		}
		else
		{
			if (DistToPlayer <= NormalHearingRadius && Player->GetVelocity().SizeSquared2D() > 100.0f)
			{
				bSoundHeard = true;
			}
		}

		if (bSoundHeard)
		{
			TriggerSuspiciousInvestigation(PlayerLoc);
		}
	}
}

void ACWAIController::AdvancePatrolWaypoint()
{
	if (CurrentPackage.PatrolWaypoints.Num() <= 1)
	{
		return;
	}

	switch (CurrentPackage.PatrolMode)
	{
	case ECWPatrolMode::Loop:
	{
		CurrentWaypointIndex = (CurrentWaypointIndex + 1) % CurrentPackage.PatrolWaypoints.Num();
		break;
	}
	case ECWPatrolMode::PingPong:
	{
		CurrentWaypointIndex += PatrolDirection;
		if (CurrentWaypointIndex >= CurrentPackage.PatrolWaypoints.Num() - 1)
		{
			CurrentWaypointIndex = CurrentPackage.PatrolWaypoints.Num() - 1;
			PatrolDirection = -1;
		}
		else if (CurrentWaypointIndex <= 0)
		{
			CurrentWaypointIndex = 0;
			PatrolDirection = 1;
		}
		break;
	}
	case ECWPatrolMode::Random:
	{
		int32 NextIdx = FMath::RandRange(0, CurrentPackage.PatrolWaypoints.Num() - 1);
		if (NextIdx == CurrentWaypointIndex && CurrentPackage.PatrolWaypoints.Num() > 1)
		{
			NextIdx = (NextIdx + 1) % CurrentPackage.PatrolWaypoints.Num();
		}
		CurrentWaypointIndex = NextIdx;
		break;
	}
	default:
		break;
	}

	CurrentDestination = CurrentPackage.PatrolWaypoints[CurrentWaypointIndex];
	UE_LOG(LogCW, Log, TEXT("[AIPatrol] 巡逻进阶至路点 [%d]: %s"), CurrentWaypointIndex, *CurrentDestination.ToString());
}

void ACWAIController::PickNextWanderDestination()
{
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC)
	{
		return;
	}

	FVector Center = CurrentPackage.AnchorLocation.IsNearlyZero() ? NPC->InitialSpawnLocation : CurrentPackage.AnchorLocation;
	if (Center.IsNearlyZero())
	{
		Center = NPC->GetActorLocation();
	}

	float RandomAngle = FMath::FRandRange(0.0f, 2.0f * PI);
	float RandomRadius = FMath::FRandRange(60.0f, FMath::Max(70.0f, CurrentPackage.WanderRadius));

	FVector Offset(FMath::Cos(RandomAngle) * RandomRadius, FMath::Sin(RandomAngle) * RandomRadius, 0.0f);
	CurrentDestination = Center + Offset;

	UE_LOG(LogCW, Log, TEXT("[AIWander] %s 漫步新锚点目标: %s (距中心: %.1fcm)"),
		*NPC->NPCID.ToString(), *CurrentDestination.ToString(), RandomRadius);
}

void ACWAIController::EmitBark(const FText& BarkText)
{
	if (BarkText.IsEmpty())
	{
		return;
	}

	LastEmittedBark = BarkText;
	ACWNPCCharacter* NPC = GetControlledNPC();
	const FString NPCName = NPC ? NPC->DisplayName.ToString() : TEXT("NPC");

	UE_LOG(LogCW, Display, TEXT("[NPC 对白台词] 【%s】: \"%s\""), *NPCName, *BarkText.ToString());

	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (ACWHUD* HUD = Cast<ACWHUD>(PC->GetHUD()))
			{
				APawn* PlayerPawn = PC->GetPawn();
				const float DistToPlayer = (PlayerPawn && NPC) ? FVector::Dist(PlayerPawn->GetActorLocation(), NPC->GetActorLocation()) : 99999.0f;
				const float WorldTime = World->GetTimeSeconds();

				// 仅当玩家处于可听近距范围 (750cm) 且非初始启动瞬间 (t > 2.0s) 时，在 HUD 弹出台词通知，避免开局多重横幅遮挡
				if (DistToPlayer <= 750.0f && WorldTime > 2.0f)
				{
					FLinearColor BarkColor = FLinearColor(0.9f, 0.9f, 0.9f);
					if (AlertLevel == ECWAlertLevel::Hostile)
					{
						BarkColor = FLinearColor(1.0f, 0.3f, 0.2f);
					}
					else if (AlertLevel == ECWAlertLevel::Suspicious)
					{
						BarkColor = FLinearColor(1.0f, 0.85f, 0.25f);
					}

					HUD->ShowNotification(
						FString::Printf(TEXT("【%s】%s"), *NPCName, *BarkText.ToString()),
						BarkColor,
						2.8f
					);
				}
			}
		}
	}
}

void ACWAIController::TriggerSuspiciousInvestigation(const FVector& SuspiciousLocation, const FText& OptionalBark)
{
	if (AlertLevel == ECWAlertLevel::Hostile)
	{
		return;
	}

	SetAlertLevel(ECWAlertLevel::Suspicious);
	SuspiciousInvestigationLocation = SuspiciousLocation;

	if (!OptionalBark.IsEmpty())
	{
		EmitBark(OptionalBark);
	}
	else if (AIDataAsset)
	{
		EmitBark(AIDataAsset->GetRandomSuspiciousBark());
	}

	EvaluateActivePackage();
}

void ACWAIController::TriggerHostileCombat(AActor* InAttacker)
{
	if (ShouldFleeFromThreat(InAttacker))
	{
		TriggerFlee(InAttacker);
		return;
	}

	ThreatActor = InAttacker;
	SetAlertLevel(ECWAlertLevel::Hostile);
	OnCombatTargetChanged.Broadcast(InAttacker);

	ACWNPCCharacter* NPC = GetControlledNPC();
	if (NPC)
	{
		NPC->CombatTarget = InAttacker;
		NPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Combat_Melee);
	}

	if (AIDataAsset)
	{
		EmitBark(AIDataAsset->GetRandomCombatBark());
	}

	EvaluateActivePackage();
}

void ACWAIController::TriggerFlee(AActor* InThreatActor)
{
	ThreatActor = InThreatActor;
	SetAlertLevel(ECWAlertLevel::Hostile);
	FleeTimer = 0.0f;
	FleeRepathCooldown = 1.0f;

	ACWNPCCharacter* NPC = GetControlledNPC();
	if (NPC)
	{
		// 逃跑时放下武器，切入非战斗姿态
		NPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Sentry_Idle);
		NPC->CombatTarget = nullptr;

		// 立即朝反方向设定逃脱目标
		FVector AwayDir = -NPC->GetActorForwardVector();
		if (InThreatActor)
		{
			AwayDir = (NPC->GetActorLocation() - InThreatActor->GetActorLocation()).GetSafeNormal2D();
			if (AwayDir.IsNearlyZero())
			{
				AwayDir = -NPC->GetActorForwardVector();
			}
		}
		CurrentDestination = NPC->GetActorLocation() + AwayDir * 900.0f;
	}

	if (AIDataAsset)
	{
		EmitBark(AIDataAsset->GetRandomFleeBark());
	}

	EvaluateActivePackage();
}

void ACWAIController::TriggerYield(AActor* InThreatActor)
{
	ThreatActor = InThreatActor;
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (NPC)
	{
		NPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Yield_OpenGate);
		NPC->CombatTarget = nullptr;
		NPC->bHasYielded = true;
	}

	EmitBark(FText::FromString(TEXT("我投降！别打了，有话好好说！")));
	EvaluateActivePackage();
}

void ACWAIController::NotifyDialogueStarted(AActor* DialoguePartner)
{
	CurrentDialoguePartner = DialoguePartner;
	bIsDwelling = false;
	StopMovement();
	if (ACWNPCCharacter* NPC = GetControlledNPC())
	{
		if (NPC->GetCharacterMovement())
		{
			NPC->GetCharacterMovement()->StopMovementImmediately();
		}
	}
	EvaluateActivePackage();
}

void ACWAIController::NotifyDialogueEnded()
{
	CurrentDialoguePartner.Reset();
	EvaluateActivePackage();
}

void ACWAIController::SetAlertLevel(ECWAlertLevel NewLevel)
{
	if (AlertLevel == NewLevel)
	{
		return;
	}

	PreviousAlertLevel = AlertLevel;
	AlertLevel = NewLevel;

	OnAlertLevelChanged.Broadcast(PreviousAlertLevel, AlertLevel);

	ACWNPCCharacter* NPC = GetControlledNPC();
	UE_LOG(LogCW, Warning, TEXT("[AIAlert] %s 警觉层级变更: %d -> %d"),
		NPC ? *NPC->NPCID.ToString() : TEXT("NPC"),
		static_cast<int32>(PreviousAlertLevel), static_cast<int32>(AlertLevel));
}

void ACWAIController::StartContemplation(float DurationSeconds)
{
	bIsContemplating = true;
	ContemplationRemaining = FMath::Clamp(DurationSeconds, 0.2f, 3.0f);
	StopMovement();
	if (ACWNPCCharacter* NPC = GetControlledNPC())
	{
		if (NPC->GetCharacterMovement())
		{
			NPC->GetCharacterMovement()->StopMovementImmediately();
		}
	}
}

void ACWAIController::StopContemplation()
{
	bIsContemplating = false;
	ContemplationRemaining = 0.0f;
}

void ACWAIController::StartTwoBeatAction(EWorldVerb InVerb, FName InTargetID, const FVector& InDestination, float InHoldDurationSeconds)
{
	bTwoBeatActive = true;
	bTwoBeatArrived = false;
	TwoBeatVerb = InVerb;
	TwoBeatTargetID = InTargetID;
	TwoBeatDestination = InDestination;
	TwoBeatHoldRemaining = InHoldDurationSeconds;
	TwoBeatElapsed = 0.0f;

	// Beat-1 结束交涉锁，让 NPC 真正迈步前往现场
	CurrentDialoguePartner.Reset();
	EvaluateActivePackage();

	UE_LOG(LogCW, Log, TEXT("[TwoBeat] 启动 Beat-1 物理行动: Verb=%d Target=%s Dest=%s"),
		static_cast<int32>(TwoBeatVerb), *TwoBeatTargetID.ToString(), *TwoBeatDestination.ToString());
}

void ACWAIController::ForceCompleteTwoBeatArrival()
{
	if (!bTwoBeatActive || bTwoBeatArrived)
	{
		return;
	}

	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || NPC->IsDead())
	{
		bTwoBeatActive = false;
		return;
	}

	bTwoBeatArrived = true;
	StopMovement();

	if (UWorld* World = GetWorld())
	{
		if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
		{
			if (GM->InteractionDispatcher)
			{
				GM->InteractionDispatcher->SettleTwoBeatAction(NPC, TwoBeatVerb, TwoBeatTargetID);
			}
		}
	}

	// InspectTarget 与 EngageHostile 在抵达触发 Beat 2 后即完成两拍生命周期；
	// DispatchMove 进入现场驻留计时，待计时归零后返回原位。
	if (TwoBeatVerb != EWorldVerb::DispatchMove)
	{
		bTwoBeatActive = false;
		TwoBeatVerb = EWorldVerb::None;
		TwoBeatTargetID = NAME_None;
	}
}

void ACWAIController::TickTwoBeatAction(float DeltaTime)
{
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || NPC->IsDead())
	{
		bTwoBeatActive = false;
		return;
	}

	TwoBeatElapsed += DeltaTime;

	// 若目标是动态 NPC，实时追踪其最新位置
	if (TwoBeatVerb == EWorldVerb::InspectTarget || TwoBeatVerb == EWorldVerb::EngageHostile)
	{
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
			{
				if (ACWNPCCharacter* OtherNPC = *It)
				{
					if (OtherNPC->NPCID == TwoBeatTargetID && !OtherNPC->IsDead())
					{
						TwoBeatDestination = OtherNPC->GetActorLocation();
						break;
					}
				}
			}
		}
	}

	if (!bTwoBeatArrived)
	{
		const float Dist2D = FVector::Dist2D(NPC->GetActorLocation(), TwoBeatDestination);
		if (Dist2D <= 200.0f)
		{
			ForceCompleteTwoBeatArrival();
			return;
		}

		// 若尚未停步，驱动走向目标现场
		if (AlertLevel != ECWAlertLevel::Hostile)
		{
			const FVector ToDest = (TwoBeatDestination - NPC->GetActorLocation()).GetSafeNormal2D();
			if (!ToDest.IsNearlyZero())
			{
				NPC->SetActorRotation(FMath::RInterpTo(NPC->GetActorRotation(), ToDest.Rotation(), DeltaTime, 8.0f));
			}
			DriveMovementTowards(TwoBeatDestination, 160.0f, 1.0f, true);
		}
		return;
	}

	// DispatchMove 抵达后在目标区域驻留（如地窖巡查 30s），结束后解除真相标志并走回原岗哨
	if (TwoBeatVerb == EWorldVerb::DispatchMove)
	{
		TwoBeatHoldRemaining -= DeltaTime;
		if (TwoBeatHoldRemaining <= 0.0f)
		{
			if (UWorld* World = GetWorld())
			{
				if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
				{
					if (GM->WorldSimulation && TwoBeatTargetID == FName(TEXT("Zone_ApothecaryCellar")))
					{
						GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.Vael.InCellar")), TEXT("false"));
					}
				}
			}
			bTwoBeatActive = false;
			TwoBeatVerb = EWorldVerb::None;
			TwoBeatTargetID = NAME_None;
			EmitBark(FText::FromString(TEXT("地窖的私酒账我已经记下，现在回大堂继续审案。")));
			EvaluateActivePackage();
		}
	}
}
