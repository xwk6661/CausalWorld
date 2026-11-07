// Copyright CausalWorld Project. All Rights Reserved.

#include "AI/CWAIController.h"
#include "Character/CWNPCCharacter.h"
#include "Character/CWCharacter.h"
#include "AI/CWNPCAIDataAsset.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Framework/CWGameModeBase.h"
#include "Framework/CWHUD.h"
#include "Framework/CWLog.h"
#include "SpecialStatsComponent.h"
#include "NavigationSystem.h"
#include "EngineUtils.h"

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

	// 3. 若未配置任何行为包，生成保底行为包（北门守卫哨戒 / 默认漫步）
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
		// 优先查找配置中的交涉包，若无则自动合成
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
		const bool bIsCraven = NPC->SpecialStats && NPC->SpecialStats->Traits.HasTag(
			FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Craven")), false));

		if (bIsCraven)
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
			// 过滤掉当前未触发的情境包
			if (Pkg.PackageType == ECWAIPackageType::Combat ||
				Pkg.PackageType == ECWAIPackageType::Flee ||
				Pkg.PackageType == ECWAIPackageType::Investigate ||
				Pkg.PackageType == ECWAIPackageType::Dialogue)
			{
				continue;
			}

			// 检查生命值上限门槛
			if (CurrentHPPercent > Pkg.MaxHealthPercent)
			{
				continue;
			}

			// 检查特质/状态标签前置条件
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
		CurrentPackage = BestPackage;
		bHasActivePackage = true;

		if (bPackageChanged)
		{
			bIsDwelling = false;
			CurrentDwellTimer = 0.0f;

			// 若行为包配有激活台词，立刻播报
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
				if (ThreatActor.IsValid())
				{
					FVector AwayDir = (NPC->GetActorLocation() - ThreatActor->GetActorLocation()).GetSafeNormal2D();
					if (AwayDir.IsNearlyZero())
					{
						AwayDir = FVector(1.f, 0.f, 0.f);
					}
					CurrentDestination = NPC->GetActorLocation() + AwayDir * 750.0f;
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

			UE_LOG(LogCW, Log, TEXT("[AIPackage] %s 切换激活行为包: %s (类型: %d, 优先级: %d) -> 目标: %s"),
				*NPC->NPCID.ToString(), *CurrentPackage.PackageName.ToString(),
				static_cast<int32>(CurrentPackage.PackageType), CurrentPackage.Priority,
				*CurrentDestination.ToString());
		}
	}
}

void ACWAIController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || NPC->IsDead())
	{
		return;
	}

	// 1. 评估并执行感知反馈（玩家靠近注目、问候、听觉警觉）
	TickPerceptionFeedback(DeltaTime);

	// 2. 周期性检查行为包堆栈抢占条件
	EvaluateActivePackage();

	// 3. 步进当前行为包位移与逻辑
	if (bHasActivePackage)
	{
		ExecuteCurrentPackage(DeltaTime);
	}
}

void ACWAIController::ExecuteCurrentPackage(float DeltaTime)
{
	ACWNPCCharacter* NPC = GetControlledNPC();
	if (!NPC || NPC->IsDead())
	{
		return;
	}

	// ----------------------------------------------------
	// 驻留等待计时逻辑 (Dwelling at Destination)
	// ----------------------------------------------------
	if (bIsDwelling)
	{
		CurrentDwellTimer += DeltaTime;

		// 驻留期间保持微小的动态表现（如面向漫步中心或看向过路玩家）
		if (CurrentPackage.PackageType == ECWAIPackageType::Investigate)
		{
			// 探查中左右四顾：慢速扫视
			FRotator YawOffset(0.f, FMath::Sin(CurrentDwellTimer * 2.5f) * 45.0f * DeltaTime * 3.0f, 0.f);
			NPC->AddActorLocalRotation(YawOffset);
		}

		if (CurrentDwellTimer >= CurrentDwellDuration)
		{
			bIsDwelling = false;
			CurrentDwellTimer = 0.0f;

			switch (CurrentPackage.PackageType)
			{
			case ECWAIPackageType::Patrol:
				AdvancePatrolWaypoint();
				break;
			case ECWAIPackageType::Wander:
				PickNextWanderDestination();
				break;
			case ECWAIPackageType::Investigate:
				// 侦察完毕未发现威胁，警觉解除回归平静常态
				SetAlertLevel(ECWAlertLevel::Normal);
				SuspiciousInvestigationLocation = FVector::ZeroVector;
				EvaluateActivePackage();
				break;
			default:
				break;
			}
		}
		return;
	}

	// ----------------------------------------------------
	// 动态目标更新 (追踪型行为包)
	// ----------------------------------------------------
	if (CurrentPackage.PackageType == ECWAIPackageType::Combat && ThreatActor.IsValid())
	{
		CurrentDestination = ThreatActor->GetActorLocation();
	}
	else if (CurrentPackage.PackageType == ECWAIPackageType::Flee && ThreatActor.IsValid())
	{
		FVector AwayDir = (NPC->GetActorLocation() - ThreatActor->GetActorLocation()).GetSafeNormal2D();
		if (!AwayDir.IsNearlyZero())
		{
			CurrentDestination = NPC->GetActorLocation() + AwayDir * 600.0f;
		}
	}
	else if (CurrentPackage.PackageType == ECWAIPackageType::Dialogue && CurrentDialoguePartner.IsValid())
	{
		// 对话中原地驻足并面向玩家
		FVector ToPlayer = (CurrentDialoguePartner->GetActorLocation() - NPC->GetActorLocation()).GetSafeNormal2D();
		if (!ToPlayer.IsNearlyZero())
		{
			FRotator TargetRot = ToPlayer.Rotation();
			NPC->SetActorRotation(FMath::RInterpTo(NPC->GetActorRotation(), TargetRot, DeltaTime, 8.0f));
		}
		return;
	}

	// ----------------------------------------------------
	// 位移到达与导航驱动
	// ----------------------------------------------------
	const FVector PawnLoc = NPC->GetActorLocation();
	const float Dist2D = FVector::Dist2D(PawnLoc, CurrentDestination);

	if (Dist2D <= CurrentPackage.AcceptanceRadius)
	{
		// 顺利到达目标点，转入驻留状态
		bIsDwelling = true;
		CurrentDwellTimer = 0.0f;
		CurrentDwellDuration = CurrentPackage.GetRandomDwellTime();

		// 触发随机自言自语/吆喝台词
		if (CurrentPackage.IdleBarks.Num() > 0 && FMath::RandRange(0, 100) < 65)
		{
			int32 BarkIdx = FMath::RandRange(0, CurrentPackage.IdleBarks.Num() - 1);
			EmitBark(CurrentPackage.IdleBarks[BarkIdx]);
		}
	}
	else
	{
		// 导航位移推进
		FVector MoveDir = (CurrentDestination - PawnLoc).GetSafeNormal2D();
		if (!MoveDir.IsNearlyZero())
		{
			// 角色面朝行进方向插值
			FRotator TargetRot = MoveDir.Rotation();
			NPC->SetActorRotation(FMath::RInterpTo(NPC->GetActorRotation(), TargetRot, DeltaTime, 8.0f));

			// 双轨位移支持：AI MoveToLocation 与直接步进合成（保障 headless 测试全确定性）
			MoveToLocation(CurrentDestination, CurrentPackage.AcceptanceRadius, false, true, true, false);

			FHitResult SweepHit;
			NPC->AddActorWorldOffset(MoveDir * (CurrentPackage.MovementSpeed * DeltaTime), true, &SweepHit);
			NPC->AddMovementInput(MoveDir, 1.0f);
		}
	}
}

void ACWAIController::TickPerceptionFeedback(float DeltaTime)
{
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
	// 1. 常态玩家接近注视 (Look-At Tracking)
	// ----------------------------------------------------
	const float LookAtRadius = AIDataAsset ? AIDataAsset->PlayerLookAtRadius : 450.0f;
	if (AlertLevel == ECWAlertLevel::Normal && !bIsDwelling && DistToPlayer <= LookAtRadius)
	{
		FVector Forward = NPC->GetActorForwardVector();
		FVector ToPlayer = (PlayerLoc - PawnLoc).GetSafeNormal2D();
		float Dot = FVector::DotProduct(Forward, ToPlayer);

		// 若玩家位于 NPC 前方 120° 扇区内，微调身体朝向注视过路玩家
		if (Dot > 0.5f)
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
			// 潜行状态脚步极轻，仅在贴身极限距离暴露
			if (DistToPlayer <= StealthHearingRadius)
			{
				bSoundHeard = true;
			}
		}
		else
		{
			// 正常站立奔跑，若在听觉圈内且无视线，直接通过脚步引起注意
			if (DistToPlayer <= NormalHearingRadius && Player->GetVelocity().SizeSquared2D() > 100.0f)
			{
				bSoundHeard = true;
			}
		}

		if (bSoundHeard)
		{
			// 触发起疑探查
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

	// 在漫步半径内随机挑选目标点 (保证在 AnchorLocation 为圆心的圆盘内)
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

	// 同步在玩家 HUD 弹出氛围台词提示
	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (ACWHUD* HUD = Cast<ACWHUD>(PC->GetHUD()))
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
					BarkColor
				);
			}
		}
	}
}

void ACWAIController::TriggerSuspiciousInvestigation(const FVector& SuspiciousLocation, const FText& OptionalBark)
{
	if (AlertLevel == ECWAlertLevel::Hostile)
	{
		return; // 已处于最高敌对战斗状态，不降级为起疑探查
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
	ThreatActor = InAttacker;
	SetAlertLevel(ECWAlertLevel::Hostile);

	ACWNPCCharacter* NPC = GetControlledNPC();
	const bool bIsCraven = NPC && NPC->SpecialStats && NPC->SpecialStats->Traits.HasTag(
		FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Craven")), false));

	if (bIsCraven)
	{
		TriggerFlee(InAttacker);
		return;
	}

	if (AIDataAsset)
	{
		EmitBark(AIDataAsset->GetRandomCombatBark());
	}

	if (NPC)
	{
		NPC->CombatTarget = InAttacker;
		NPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Combat_Melee);
	}

	EvaluateActivePackage();
}

void ACWAIController::TriggerFlee(AActor* InThreatActor)
{
	ThreatActor = InThreatActor;
	SetAlertLevel(ECWAlertLevel::Hostile);

	if (AIDataAsset)
	{
		EmitBark(AIDataAsset->GetRandomFleeBark());
	}

	EvaluateActivePackage();
}

void ACWAIController::NotifyDialogueStarted(AActor* DialoguePartner)
{
	CurrentDialoguePartner = DialoguePartner;
	bIsDwelling = false;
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

	ACWNPCCharacter* NPC = GetControlledNPC();
	UE_LOG(LogCW, Warning, TEXT("[AIAlert] %s 警觉层级变更: %d -> %d"),
		NPC ? *NPC->NPCID.ToString() : TEXT("NPC"),
		static_cast<int32>(PreviousAlertLevel), static_cast<int32>(AlertLevel));
}
