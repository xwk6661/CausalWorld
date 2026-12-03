// Copyright CausalWorld Project. All Rights Reserved.

#include "AI/CWCognitiveScheduler.h"
#include "AI/CWNPCCognitiveComponent.h"
#include "AI/CWAIController.h"
#include "AI/CWAIPackageTypes.h"
#include "Character/CWNPCCharacter.h"
#include "Character/CWNPCPerceptionComponent.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWLog.h"
#include "Dialogue/CWHttpSemanticProvider.h"
#include "Interaction/CWActionValidator.h"
#include "Interaction/CWInteractableActor.h"
#include "Simulation/CWCausalOntologyLibrary.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Dom/JsonObject.h"

static TAutoConsoleVariable<int32> CVarCognitiveMode(
	TEXT("cw.Cognitive.Mode"),
	0,
	TEXT("0 = LiveLLM (3.5s超时+熔断+兜底); 1 = DeterministicUtility (纯本地效用规则); 2 = RecordedReplay (录制回放)"),
	ECVF_Default);

namespace
{
	constexpr float PerNPCCooldownSeconds = 8.0f;
	constexpr float SalienceTriggerThreshold = 0.7f;
	constexpr int32 HysteresisMargin = 10;
	constexpr int32 CircuitFailureThreshold = 3;
	constexpr double CircuitOpenCooldownSeconds = 60.0;
	constexpr int32 MatchLLMBudgetCap = 8;

	FString ProposalToJsonString(const FCWCognitiveProposal& Proposal)
	{
		TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
		Obj->SetStringField(TEXT("goal"), UCWNPCCognitiveComponent::GoalToString(Proposal.Goal));
		Obj->SetStringField(TEXT("target_id"), Proposal.TargetID.ToString());
		Obj->SetStringField(TEXT("evidence_tag"), Proposal.EvidenceTag.ToString());

		TArray<TSharedPtr<FJsonValue>> BArr;
		for (const FCWBeliefUpdateProposal& BU : Proposal.BeliefUpdates)
		{
			TSharedRef<FJsonObject> BObj = MakeShared<FJsonObject>();
			BObj->SetStringField(TEXT("key"), BU.Key.ToString());
			BObj->SetStringField(TEXT("value"), BU.Value);
			BObj->SetNumberField(TEXT("confidence"), BU.Confidence);
			BArr.Add(MakeShared<FJsonValueObject>(BObj));
		}
		Obj->SetArrayField(TEXT("belief_updates"), BArr);

		TArray<TSharedPtr<FJsonValue>> RArr;
		for (const FCWRelationDeltaProposal& RD : Proposal.RelationDeltas)
		{
			TSharedRef<FJsonObject> RObj = MakeShared<FJsonObject>();
			RObj->SetStringField(TEXT("target_id"), RD.TargetID.ToString());
			RObj->SetNumberField(TEXT("delta"), RD.Delta);
			RArr.Add(MakeShared<FJsonValueObject>(RObj));
		}
		Obj->SetArrayField(TEXT("relation_deltas"), RArr);
		Obj->SetStringField(TEXT("bark_line"), Proposal.BarkLine);
		Obj->SetStringField(TEXT("greeting_brief"), Proposal.GreetingBrief);

		FString Out;
		TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
			TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
		FJsonSerializer::Serialize(Obj, Writer);
		return Out;
	}
}

void UCWCognitiveScheduler::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	CircuitState = ECWCircuitBreakerState::Closed;
	ConsecutiveFailures = 0;
	CircuitOpenedWorldTime = -1000.0;
	TotalLLMCallsThisSession = 0;
	TelemetryHistory.Reset();
	RecordedReplayCache.Reset();
}

void UCWCognitiveScheduler::Deinitialize()
{
	if (BoundSimulation.IsValid())
	{
		BoundSimulation->OnWorldEventEmitted.RemoveDynamic(this, &UCWCognitiveScheduler::HandleWorldEventEmitted);
		BoundSimulation.Reset();
	}
	TelemetryHistory.Reset();
	Super::Deinitialize();
}

void UCWCognitiveScheduler::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (ACWGameModeBase* GM = InWorld.GetAuthGameMode<ACWGameModeBase>())
	{
		if (GM->WorldSimulation)
		{
			BindToWorldSimulation(GM->WorldSimulation);
		}
	}
}

void UCWCognitiveScheduler::BindToWorldSimulation(UCWWorldSimulation* Simulation)
{
	if (!Simulation || BoundSimulation.Get() == Simulation)
	{
		return;
	}
	if (BoundSimulation.IsValid())
	{
		BoundSimulation->OnWorldEventEmitted.RemoveDynamic(this, &UCWCognitiveScheduler::HandleWorldEventEmitted);
	}
	BoundSimulation = Simulation;
	Simulation->OnWorldEventEmitted.AddUniqueDynamic(this, &UCWCognitiveScheduler::HandleWorldEventEmitted);
}

ECWCognitiveMode UCWCognitiveScheduler::GetCognitiveMode()
{
	const int32 Val = CVarCognitiveMode.GetValueOnAnyThread();
	if (Val == 1) return ECWCognitiveMode::DeterministicUtility;
	if (Val == 2) return ECWCognitiveMode::RecordedReplay;
	return ECWCognitiveMode::LiveLLM;
}

ECWCircuitBreakerState UCWCognitiveScheduler::GetCircuitBreakerState() const
{
	if (CircuitState == ECWCircuitBreakerState::Open)
	{
		const double NowTime = GetWorld() ? GetWorld()->GetTimeSeconds() : FPlatformTime::Seconds();
		if ((NowTime - CircuitOpenedWorldTime) >= CircuitOpenCooldownSeconds)
		{
			return ECWCircuitBreakerState::HalfOpen;
		}
	}
	return CircuitState;
}

void UCWCognitiveScheduler::ResetCircuitBreakerForTest()
{
	CircuitState = ECWCircuitBreakerState::Closed;
	ConsecutiveFailures = 0;
	CircuitOpenedWorldTime = -1000.0;
}

float UCWCognitiveScheduler::EvaluateEventSalience(const FCWWorldEvent& Event)
{
	if (!Event.EventTag.IsValid())
	{
		return 0.1f;
	}
	const FString TagStr = Event.EventTag.ToString();
	if (TagStr.StartsWith(TEXT("Act.Crime")) || TagStr.StartsWith(TEXT("Act.Combat.Death")) || TagStr.StartsWith(TEXT("Act.Combat.Eliminated")))
	{
		return 1.0f;
	}
	if (TagStr.StartsWith(TEXT("Act.Player.PresentEvidence")) || TagStr.StartsWith(TEXT("Act.Player.Claim")) || TagStr.StartsWith(TEXT("Act.Inspection.AnomalyFound")))
	{
		return 0.9f;
	}
	if (TagStr.StartsWith(TEXT("Act.Knowledge.Reported")))
	{
		return 0.8f;
	}
	if (TagStr.StartsWith(TEXT("Act.Gate.Open")) || TagStr.StartsWith(TEXT("Act.Item.Planted")) || TagStr.StartsWith(TEXT("Act.Item.Destroyed")))
	{
		return 0.6f;
	}
	if (TagStr.StartsWith(TEXT("Act.Item.Transferred")) && Event.PayloadJSON.Contains(TEXT("\"Stolen\":true")))
	{
		return 0.6f;
	}
	if (TagStr.StartsWith(TEXT("Act.Belief.Updated")) || TagStr.StartsWith(TEXT("Act.Relation.Modified")))
	{
		return 0.35f;
	}
	return 0.2f;
}

ACWNPCCharacter* UCWCognitiveScheduler::FindNPCByID(FName TargetNPCID) const
{
	UWorld* World = GetWorld();
	if (!World || TargetNPCID.IsNone())
	{
		return nullptr;
	}
	for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
	{
		if (ACWNPCCharacter* NPC = *It)
		{
			if (NPC->NPCID == TargetNPCID)
			{
				return NPC;
			}
		}
	}
	return nullptr;
}

void UCWCognitiveScheduler::HandleWorldEventEmitted(const FCWWorldEvent& EmittedEvent)
{
	if (bSuppressEventReentrancy)
	{
		return;
	}

	const float Salience = EvaluateEventSalience(EmittedEvent);
	if (Salience < 0.55f)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// 将事件传播给附近存活且在场目击/受影响的 NPC（避免直接以未目击全图上帝视角唤醒所有人）
	const FString EventDesc = FString::Printf(TEXT("%s:%s->%s"),
		*EmittedEvent.EventTag.ToString(), *EmittedEvent.InstigatorID.ToString(), *EmittedEvent.TargetID.ToString());

	FVector EventLocation = FVector::ZeroVector;
	if (const ACWNPCCharacter* TargetNPC = FindNPCByID(EmittedEvent.TargetID))
	{
		EventLocation = TargetNPC->GetActorLocation();
	}
	else if (const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0))
	{
		EventLocation = PlayerPawn->GetActorLocation();
	}

	for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
	{
		ACWNPCCharacter* NPC = *It;
		if (!NPC || NPC->IsDead() || NPC->NPCID == EmittedEvent.InstigatorID)
		{
			continue;
		}
		// 只唤醒与该事件直接相关（目标、近距离目击者）的 NPC
		const bool bIsDirectTarget = (NPC->NPCID == EmittedEvent.TargetID);
		const bool bCanWitness = !EventLocation.IsNearlyZero() &&
			FVector::DistSquared2D(NPC->GetActorLocation(), EventLocation) <= FMath::Square(1000.0f) &&
			(!NPC->PerceptionComponent || NPC->PerceptionComponent->CanSeeLocation(EventLocation, 1000.0f, 150.0f));

		if (bIsDirectTarget || bCanWitness)
		{
			if (bCanWitness && BoundSimulation.IsValid())
			{
				const FName WitnessKey(*FString::Printf(TEXT("Belief.%s.Witnessed_%s"),
					*NPC->NPCID.ToString(), *EmittedEvent.EventTag.ToString().Replace(TEXT("."), TEXT("_"))));
				bSuppressEventReentrancy = true;
				BoundSimulation->SetIsolatedNPCBelief(
					NPC->NPCID, WitnessKey, TEXT("true"), 1.0f,
					ECWBeliefSource::DirectWitness, EmittedEvent.InstigatorID);
				bSuppressEventReentrancy = false;
			}
			const bool bEmergency = (Salience >= 1.0f);
			RequestReplanForNPC(NPC, Salience, EventDesc, bEmergency);
		}
	}
}

bool UCWCognitiveScheduler::NotifyPlayerClaimOrEvidence(
	FName TargetNPCID,
	FName ClaimKey,
	const FString& ClaimValue,
	float Confidence,
	FName EvidenceItemID,
	const FString& EventDesc)
{
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	ACWNPCCharacter* TargetNPC = FindNPCByID(TargetNPCID);
	if (!GM || !GM->WorldSimulation || !GM->WorldState || !TargetNPC || TargetNPC->IsDead())
	{
		return false;
	}

	// 根据关系矩阵调整玩家口头主张的可信度
	const int32 RelToPlayer = GM->WorldState->GetRelation(TargetNPCID, FName(TEXT("Player")), 0);
	const float AdjustedConfidence = FMath::Clamp(Confidence + (RelToPlayer * 0.002f), 0.15f, 1.0f);

	bSuppressEventReentrancy = true;
	GM->WorldSimulation->SetIsolatedNPCBelief(
		TargetNPCID, ClaimKey, ClaimValue, AdjustedConfidence,
		EvidenceItemID.IsNone() ? ECWBeliefSource::PlayerClaim : ECWBeliefSource::PhysicalInspection,
		FName(TEXT("Player")));
	bSuppressEventReentrancy = false;

	if (UCWNPCCognitiveComponent* Cog = TargetNPC->GetCognitiveComponent())
	{
		Cog->IncrementEpoch(TEXT("PlayerPresentedClaimOrEvidence"));
	}

	const FString Desc = EventDesc.IsEmpty()
		? FString::Printf(TEXT("Player presented %s to %s"), *ClaimKey.ToString(), *TargetNPCID.ToString())
		: EventDesc;

	return RequestReplanForNPC(TargetNPC, 0.9f, Desc, true);
}

void UCWCognitiveScheduler::NotifyTwoBeatInspectionSettled(
	ACWNPCCharacter* ActingNPC,
	FName TargetID,
	bool bAnomalyFound,
	const FString& DiscoverySummary)
{
	if (!ActingNPC || ActingNPC->IsDead())
	{
		return;
	}
	if (UCWNPCCognitiveComponent* Cog = ActingNPC->GetCognitiveComponent())
	{
		Cog->SetTwoBeatStage(ECWTwoBeatStage::Beat2Resolving);
	}
	if (bAnomalyFound)
	{
		RequestReplanForNPC(ActingNPC, 0.95f, DiscoverySummary, true);
	}
	else if (UCWNPCCognitiveComponent* Cog = ActingNPC->GetCognitiveComponent())
	{
		Cog->SetTwoBeatStage(ECWTwoBeatStage::Idle);
	}
}

FCWCognitiveSnapshot UCWCognitiveScheduler::BuildNPCSnapshot(const ACWNPCCharacter* NPC, const FString& TriggerReason) const
{
	FCWCognitiveSnapshot Snapshot;
	if (!NPC)
	{
		return Snapshot;
	}

	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	const UCWWorldState* WS = GM ? GM->WorldState : nullptr;
	const UCWNPCCognitiveComponent* Cog = NPC->GetCognitiveComponent();

	Snapshot.NPCID = NPC->NPCID;
	Snapshot.DisplayName = NPC->DisplayName.IsEmpty() ? NPC->NPCID.ToString() : NPC->DisplayName.ToString();
	Snapshot.CoreObjective = (Cog && !Cog->CoreObjective.IsEmpty()) ? Cog->CoreObjective : TEXT("查明修道院异常并维护自身职责");
	Snapshot.CognitiveEpoch = Cog ? Cog->GetCognitiveEpoch() : 1;
	Snapshot.SnapshotSeqID = WS ? WS->GetCurrentSeqID() : 0;
	Snapshot.TriggerReason = TriggerReason;

	if (NPC->SpecialStats)
	{
		TArray<FGameplayTag> TraitTags;
		NPC->SpecialStats->Traits.GetGameplayTagArray(TraitTags);
		for (const FGameplayTag& Tag : TraitTags)
		{
			Snapshot.PersonalityTags.Add(Tag.ToString());
		}
	}

	// 从因果本体抽取通用职能权限（不写死任何场景分支）
	const TArray<ECWNPCCapability> Caps = UCWCausalOntologyLibrary::GetEffectiveNPCCapabilities(NPC->NPCID, NPC->ActionRuleSet);
	for (ECWNPCCapability Cap : Caps)
	{
		Snapshot.Capabilities.Add(UCWCausalOntologyLibrary::CapabilityToTagString(Cap));
	}
	const bool bIsAuthority = Caps.Contains(ECWNPCCapability::EnforceLaw);
	if (bIsAuthority)
	{
		Snapshot.Capabilities.AddUnique(TEXT("Authority"));
		Snapshot.Capabilities.AddUnique(TEXT("CanLock"));
	}

	// 严格隔离：只序列化当前 NPC 自己的 IsolatedNPCBeliefs（绝不接触 WorldTruth 或他人切片）
	if (WS)
	{
		if (const FCWBeliefSlice* Slice = WS->FindNPCBeliefSlice(NPC->NPCID))
		{
			TArray<FCWBeliefEntry> SortedBeliefs;
			Slice->Entries.GenerateValueArray(SortedBeliefs);
			SortedBeliefs.Sort([](const FCWBeliefEntry& A, const FCWBeliefEntry& B)
			{
				return A.LastUpdatedSeqID > B.LastUpdatedSeqID;
			});
			const int32 CapCount = FMath::Min(8, SortedBeliefs.Num());
			for (int32 i = 0; i < CapCount; ++i)
			{
				Snapshot.LocalBeliefs.Add(SortedBeliefs[i]);
			}
		}

		// 关系分仅取当前 NPC 视角出发的有向边
		Snapshot.Relations.Add(FName(TEXT("Player")), WS->GetRelation(NPC->NPCID, FName(TEXT("Player")), 0));
		if (World)
		{
			for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
			{
				ACWNPCCharacter* Other = *It;
				if (Other && Other != NPC && !Other->IsDead())
				{
					Snapshot.Relations.Add(Other->NPCID, WS->GetRelation(NPC->NPCID, Other->NPCID, 0));
					Snapshot.AllowedTargets.AddUnique(Other->NPCID);
				}
			}
			for (TActorIterator<ACWInteractableActor> It(World); It; ++It)
			{
				if (ACWInteractableActor* Prop = *It)
				{
					if (!Prop->InteractableID.IsNone())
					{
						Snapshot.AllowedTargets.AddUnique(Prop->InteractableID);
					}
				}
			}
		}
		Snapshot.AllowedTargets.AddUnique(FName(TEXT("Player")));
	}

	if (Cog)
	{
		Snapshot.RecentEvents = Cog->GetRecentPerceivedEvents();
	}

	// 组装该 NPC 当前职能允许的封闭原语白名单
	Snapshot.AllowedGoals.Add(ECWCognitiveGoal::MaintainRoutine);
	Snapshot.AllowedGoals.Add(ECWCognitiveGoal::InspectTarget);
	Snapshot.AllowedGoals.Add(ECWCognitiveGoal::ConfrontNPC);
	Snapshot.AllowedGoals.Add(ECWCognitiveGoal::RevokeTrustAndAlert);
	Snapshot.AllowedGoals.Add(ECWCognitiveGoal::EngageHostile);
	if (!bIsAuthority)
	{
		Snapshot.AllowedGoals.Add(ECWCognitiveGoal::ReportToAuthority);
	}
	else
	{
		Snapshot.AllowedGoals.Add(ECWCognitiveGoal::LockOrGuardZone);
	}

	return Snapshot;
}

bool UCWCognitiveScheduler::RequestReplanForNPC(
	ACWNPCCharacter* NPC,
	float SalienceScore,
	const FString& EventDesc,
	bool bEmergencyInterrupt)
{
	if (!NPC || NPC->IsDead())
	{
		return false;
	}
	UCWNPCCognitiveComponent* Cog = NPC->GetCognitiveComponent();
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	if (!Cog || !World || !GM || !GM->WorldState)
	{
		return false;
	}

	Cog->PushRecentPerceivedEvent(EventDesc);
	const double NowTime = World->GetTimeSeconds();

	// 1. 显著性累积阈值判定
	Cog->AccumulatedSalience += SalienceScore;
	if (Cog->AccumulatedSalience < SalienceTriggerThreshold && !bEmergencyInterrupt)
	{
		return false;
	}
	Cog->AccumulatedSalience = 0.0f;

	// 2. Per-NPC 8s 冷却检查
	if (!bEmergencyInterrupt && (NowTime - Cog->LastPlanCompletedWorldTime) < PerNPCCooldownSeconds)
	{
		Cog->bHasPendingDirtyBeliefs = true;
		return false;
	}

	// 3. Per-NPC Single-Flight 合并/打断处理
	//
	// 注意：熔断器 Open 意味着"本局不再等待模型"，因此它优先于 Single-Flight：
	// 即使该 NPC 尚有在途请求，也必须立即取消并转入 0ms 确定性兜底，
	// 否则一旦网络抖动留下悬挂请求，兜底路径会被永久挡住（C1 回归即覆盖此场景）。
	const bool bCircuitOpenForGate = IsCircuitOpenForNewRequests(NowTime);
	if (Cog->bHasInFlightRequest)
	{
		if (bEmergencyInterrupt || bCircuitOpenForGate)
		{
			Cog->IncrementEpoch(bCircuitOpenForGate
				? TEXT("CircuitOpenCancelInFlight")
				: TEXT("EmergencyInterruptDuringInFlight"));
			if (GM->SemanticProvider)
			{
				GM->SemanticProvider->CancelRequest(Cog->InFlightRequestId);
			}
			Cog->bHasInFlightRequest = false;
		}
		else
		{
			Cog->bHasPendingDirtyBeliefs = true;
			return false;
		}
	}

	// 4. 构建零上帝视角局部认知快照
	const FCWCognitiveSnapshot Snapshot = BuildNPCSnapshot(NPC, EventDesc);
	const uint32 CapturedEpoch = Cog->GetCognitiveEpochUnsigned();
	const int64 CapturedSeqID = Snapshot.SnapshotSeqID;

	// 5. Beat 1 确定性起势（0ms 掩盖异步延迟，绝不锁死玩家）
	Cog->SetTwoBeatStage(ECWTwoBeatStage::Beat1Staging);
	if (ACWAIController* AI = NPC->GetCWAIController())
	{
		AI->StartContemplation(1.5f);
	}

	// 6. 检查运行模式 / 熔断器 / 预算上限 / API Key
	const ECWCognitiveMode Mode = GetCognitiveMode();
	const bool bCircuitOpen = IsCircuitOpenForNewRequests(NowTime);
	const bool bHasApiKey = GM->SemanticProvider && GM->SemanticProvider->HasConfiguredApiKey();
	const bool bBudgetExhausted = (TotalLLMCallsThisSession >= MatchLLMBudgetCap);

	if (Mode == ECWCognitiveMode::RecordedReplay)
	{
		const FString CacheKey = FString::Printf(TEXT("%s:%s"), *NPC->NPCID.ToString(), *EventDesc);
		if (const FString* ReplayedJson = RecordedReplayCache.Find(CacheKey))
		{
			const FGuid ReplayId = FGuid::NewGuid();
			ProcessProposalResponse(NPC, ReplayId, CapturedEpoch, CapturedSeqID, Snapshot, true, 1, *ReplayedJson, true);
			return true;
		}
	}

	if (Mode == ECWCognitiveMode::DeterministicUtility || bCircuitOpen || !bHasApiKey || bBudgetExhausted || !GM->SemanticProvider)
	{
		const FCWCognitiveProposal FallbackProp = EvaluateDeterministicUtilityPlan(Snapshot);
		const FString FallbackJson = ProposalToJsonString(FallbackProp);
		const ECWCognitiveRejectReason FallbackCode = bCircuitOpen
			? ECWCognitiveRejectReason::CircuitBreakerFallback
			: ECWCognitiveRejectReason::Approved;

		FCWCognitiveVerdict Verdict = UCWActionValidator::ValidateCognitiveProposal(
			GM->WorldState, Snapshot, FallbackJson, &FallbackProp);
		if (Verdict.bApproved)
		{
			CommitApprovedVerdict(NPC, Verdict);
		}
		EmitTelemetryRecord(
			NPC->NPCID, CapturedEpoch, 0,
			Verdict.Proposal.Goal, Verdict.Proposal.TargetID,
			bCircuitOpen ? ECWCognitiveRejectReason::CircuitBreakerFallback : Verdict.RejectReason,
			FallbackJson,
			bCircuitOpen ? TEXT("Circuit Open -> Deterministic Fallback") : TEXT("Deterministic Utility Plan"));
		Cog->LastPlanCompletedWorldTime = NowTime;
		return true;
	}

	// 7. 发起异步 HTTP 认知规划请求（3.5s 硬超时）
	++TotalLLMCallsThisSession;
	Cog->bHasInFlightRequest = true;
	Cog->InFlightStartWorldTime = NowTime;
	Cog->InFlightSnapshotSeqID = CapturedSeqID;

	TWeakObjectPtr<UCWCognitiveScheduler> WeakThis(this);
	TWeakObjectPtr<ACWNPCCharacter> WeakNPC(NPC);
	TWeakObjectPtr<UCWNPCCognitiveComponent> WeakCog(Cog);

	const FGuid ReqId = GM->SemanticProvider->RequestCognitivePlanAsync(
		Snapshot,
		3.5f,
		[WeakThis, WeakNPC, WeakCog, CapturedEpoch, CapturedSeqID, Snapshot, EventDesc](
			const FGuid& CompletedReqId, bool bHttpOk, int32 ElapsedMs, const FString& RawJson)
		{
			if (!WeakThis.IsValid() || !WeakNPC.IsValid() || !WeakCog.IsValid())
			{
				return;
			}
			ACWNPCCharacter* ResolvedNPC = WeakNPC.Get();
			UCWNPCCognitiveComponent* ResolvedCog = WeakCog.Get();
			if (ResolvedCog->InFlightRequestId != CompletedReqId)
			{
				return;
			}
			ResolvedCog->bHasInFlightRequest = false;

			if (bHttpOk && !RawJson.IsEmpty())
			{
				const FString CacheKey = FString::Printf(TEXT("%s:%s"), *ResolvedNPC->NPCID.ToString(), *EventDesc);
				WeakThis->RecordedReplayCache.Add(CacheKey, RawJson);
			}

			WeakThis->ProcessProposalResponse(
				ResolvedNPC, CompletedReqId, CapturedEpoch, CapturedSeqID, Snapshot, bHttpOk, ElapsedMs, RawJson, true);
		});

	Cog->InFlightRequestId = ReqId;
	return true;
}

FCWCognitiveVerdict UCWCognitiveScheduler::SimulateAsyncProposalResponseForTest(
	FName NPCID,
	const FGuid& RequestId,
	uint32 CapturedEpoch,
	int64 CapturedSeqID,
	const FCWCognitiveSnapshot& Snapshot,
	const FString& RawJson,
	bool bSimulateNetworkOrTimeoutFailure,
	int32 SimulatedElapsedMs)
{
	ACWNPCCharacter* NPC = FindNPCByID(NPCID);
	if (!NPC)
	{
		FCWCognitiveVerdict EmptyVerdict;
		EmptyVerdict.RejectReason = ECWCognitiveRejectReason::HardGateTargetInvalid;
		EmptyVerdict.RejectDetail = TEXT("NPC 未找到");
		return EmptyVerdict;
	}
	return ProcessProposalResponse(
		NPC, RequestId, CapturedEpoch, CapturedSeqID, Snapshot,
		!bSimulateNetworkOrTimeoutFailure, SimulatedElapsedMs, RawJson, false);
}

bool UCWCognitiveScheduler::CheckWorldDriftInvalidation(
	const UCWWorldState* State,
	const FCWCognitiveProposal& Proposal,
	int64 SnapshotSeqID,
	FString& OutDriftReason) const
{
	if (!State)
	{
		return false;
	}
	if (Proposal.Goal != ECWCognitiveGoal::MaintainRoutine && State->IsEntityDead(Proposal.TargetID))
	{
		OutDriftReason = FString::Printf(TEXT("目标 %s 在异步窗口期内已死亡"), *Proposal.TargetID.ToString());
		return true;
	}

	const TArray<FCWWorldEvent> DeltaEvents = State->GetEventsSinceSeqID(SnapshotSeqID);
	for (const FCWWorldEvent& Evt : DeltaEvents)
	{
		const FString TagStr = Evt.EventTag.ToString();
		if (Evt.TargetID == Proposal.TargetID &&
			(TagStr.StartsWith(TEXT("Act.Combat.Death")) || TagStr.StartsWith(TEXT("Act.Item.Destroyed"))))
		{
			OutDriftReason = FString::Printf(TEXT("SeqID %lld 增量漂移: 目标 %s 已失效 (%s)"),
				Evt.EventSeqID, *Proposal.TargetID.ToString(), *TagStr);
			return true;
		}
		if (Proposal.Goal == ECWCognitiveGoal::InspectTarget &&
			Evt.TargetID == Proposal.TargetID &&
			(TagStr.StartsWith(TEXT("Act.Inspection.Completed")) || TagStr.StartsWith(TEXT("Act.Inspection.AnomalyFound"))))
		{
			OutDriftReason = FString::Printf(TEXT("SeqID %lld 增量漂移: 目标 %s 已被他人提前核查"),
				Evt.EventSeqID, *Proposal.TargetID.ToString());
			return true;
		}
	}
	return false;
}

FCWCognitiveVerdict UCWCognitiveScheduler::ProcessProposalResponse(
	ACWNPCCharacter* NPC,
	const FGuid& /*ReqId*/,
	uint32 CapturedEpoch,
	int64 CapturedSeqID,
	const FCWCognitiveSnapshot& Snapshot,
	bool bHttpOk,
	int32 ElapsedMs,
	const FString& RawJson,
	bool bAllowFallbackOnReject)
{
	FCWCognitiveVerdict Verdict;
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	UCWNPCCognitiveComponent* Cog = NPC ? NPC->GetCognitiveComponent() : nullptr;
	if (!NPC || !Cog || !GM || !GM->WorldState || !GM->WorldSimulation)
	{
		Verdict.RejectReason = ECWCognitiveRejectReason::HardGateTargetInvalid;
		return Verdict;
	}

	if (ACWAIController* AI = NPC->GetCWAIController())
	{
		AI->StopContemplation();
	}

	const double NowTime = World->GetTimeSeconds();

	// Step 1: CognitiveEpoch 一致性校验
	if (CapturedEpoch != Cog->GetCognitiveEpochUnsigned())
	{
		Verdict.bApproved = false;
		Verdict.RejectReason = ECWCognitiveRejectReason::StaleEpochDropped;
		Verdict.RejectDetail = FString::Printf(TEXT("STALE_EPOCH_DROPPED: ReqEpoch=%u != CurrentEpoch=%u"),
			CapturedEpoch, Cog->GetCognitiveEpochUnsigned());
		EmitTelemetryRecord(NPC->NPCID, CapturedEpoch, ElapsedMs, ECWCognitiveGoal::MaintainRoutine,
			NAME_None, ECWCognitiveRejectReason::StaleEpochDropped, RawJson, Verdict.RejectDetail);
		Cog->SetTwoBeatStage(ECWTwoBeatStage::Idle);
		return Verdict;
	}

	// HTTP / 超时失败处理 + 熔断计次
	if (!bHttpOk)
	{
		RecordLLMFailure(NowTime);
		Verdict.bApproved = false;
		Verdict.RejectReason = (CircuitState == ECWCircuitBreakerState::Open)
			? ECWCognitiveRejectReason::CircuitBreakerFallback
			: ECWCognitiveRejectReason::TimeoutFallback;
		Verdict.RejectDetail = TEXT("HTTP 超时或网络异常，切换确定性效用兜底");

		if (bAllowFallbackOnReject)
		{
			const FCWCognitiveProposal FallbackProp = EvaluateDeterministicUtilityPlan(Snapshot);
			FCWCognitiveVerdict FallbackVerdict = UCWActionValidator::ValidateCognitiveProposal(
				GM->WorldState, Snapshot, TEXT(""), &FallbackProp);
			if (FallbackVerdict.bApproved)
			{
				CommitApprovedVerdict(NPC, FallbackVerdict);
			}
		}

		EmitTelemetryRecord(NPC->NPCID, CapturedEpoch, ElapsedMs, ECWCognitiveGoal::MaintainRoutine,
			NAME_None, Verdict.RejectReason, RawJson, Verdict.RejectDetail);
		Cog->LastPlanCompletedWorldTime = NowTime;
		return Verdict;
	}

	// L1 + L2 + L3 三层门禁校验
	Verdict = UCWActionValidator::ValidateCognitiveProposal(GM->WorldState, Snapshot, RawJson, nullptr);
	if (!Verdict.bApproved)
	{
		if (Verdict.RejectReason == ECWCognitiveRejectReason::SchemaInvalid)
		{
			RecordLLMFailure(NowTime);
		}
		EmitTelemetryRecord(NPC->NPCID, CapturedEpoch, ElapsedMs, Verdict.Proposal.Goal,
			Verdict.Proposal.TargetID, Verdict.RejectReason, RawJson, Verdict.RejectDetail);

		if (bAllowFallbackOnReject)
		{
			const FCWCognitiveProposal FallbackProp = EvaluateDeterministicUtilityPlan(Snapshot);
			FCWCognitiveVerdict FallbackVerdict = UCWActionValidator::ValidateCognitiveProposal(
				GM->WorldState, Snapshot, TEXT(""), &FallbackProp);
			if (FallbackVerdict.bApproved)
			{
				CommitApprovedVerdict(NPC, FallbackVerdict);
			}
		}
		Cog->LastPlanCompletedWorldTime = NowTime;
		return Verdict;
	}

	// Step 2: WorldSeqID 增量漂移重验 (Delta Re-validation)
	FString DriftReason;
	if (GM->WorldState->GetCurrentSeqID() > CapturedSeqID &&
		CheckWorldDriftInvalidation(GM->WorldState, Verdict.Proposal, CapturedSeqID, DriftReason))
	{
		Verdict.bApproved = false;
		Verdict.RejectReason = ECWCognitiveRejectReason::StaleWorldDrift;
		Verdict.RejectDetail = DriftReason;
		EmitTelemetryRecord(NPC->NPCID, CapturedEpoch, ElapsedMs, Verdict.Proposal.Goal,
			Verdict.Proposal.TargetID, ECWCognitiveRejectReason::StaleWorldDrift, RawJson, DriftReason);
		Cog->SetTwoBeatStage(ECWTwoBeatStage::Idle);
		return Verdict;
	}

	// Step 3: 熔断器复位 + 原子提交
	RecordLLMSuccess();
	CommitApprovedVerdict(NPC, Verdict);
	EmitTelemetryRecord(NPC->NPCID, CapturedEpoch, ElapsedMs, Verdict.Proposal.Goal,
		Verdict.Proposal.TargetID,
		Verdict.bTextSanitizedFallback ? ECWCognitiveRejectReason::SanitizerFallback : ECWCognitiveRejectReason::Approved,
		RawJson,
		FString::Printf(TEXT("Approved %s -> %s"),
			*UCWNPCCognitiveComponent::GoalToString(Verdict.Proposal.Goal),
			*Verdict.Proposal.TargetID.ToString()));

	Cog->LastPlanCompletedWorldTime = NowTime;

	// 若在途期间收到新认知补充，自动唤醒下一轮重评估
	if (Cog->bHasPendingDirtyBeliefs)
	{
		Cog->bHasPendingDirtyBeliefs = false;
		Cog->AccumulatedSalience = SalienceTriggerThreshold;
	}
	return Verdict;
}

void UCWCognitiveScheduler::CommitApprovedVerdict(ACWNPCCharacter* NPC, const FCWCognitiveVerdict& Verdict)
{
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	UCWNPCCognitiveComponent* Cog = NPC ? NPC->GetCognitiveComponent() : nullptr;
	if (!NPC || !Cog || !GM || !GM->WorldSimulation || !GM->WorldState)
	{
		return;
	}

	const FCWCognitiveProposal& P = Verdict.Proposal;

	// 1. 承诺期迟滞判定：若当前仍在高优先级承诺期内且新目标优先级不足以越 Margin，则仅更新信念与开场白，不打断动作
	const double NowTime = World->GetTimeSeconds();
	const int32 NewPriority = UCWNPCCognitiveComponent::GetGoalPriority(P.Goal);
	const bool bCanSwitchPlan = (NowTime >= Cog->CommitmentUntilWorldTime) ||
		(NewPriority > Cog->ActiveGoalPriority + HysteresisMargin);

	// 2. 原子写入局部认知更新与关系偏移 (抑制回调重入)
	bSuppressEventReentrancy = true;
	for (const FCWBeliefUpdateProposal& BU : P.BeliefUpdates)
	{
		GM->WorldSimulation->SetIsolatedNPCBelief(
			NPC->NPCID, BU.Key, BU.Value, BU.Confidence,
			ECWBeliefSource::PhysicalInspection, NPC->NPCID);
	}
	for (const FCWRelationDeltaProposal& RD : P.RelationDeltas)
	{
		GM->WorldSimulation->ModifyRelation(NPC->NPCID, RD.TargetID, RD.Delta, false);
	}
	bSuppressEventReentrancy = false;

	// 3. 缓存预烘焙台词 (若 L3 置空则无缝使用规则库兜底)
	const FString EffectiveBark = P.BarkLine.IsEmpty()
		? ResolveFallbackReactionLine(NPC->NPCID, P.Goal, P.TargetID)
		: P.BarkLine;
	const FString EffectiveBrief = P.GreetingBrief.IsEmpty()
		? ResolveFallbackReactionLine(NPC->NPCID, P.Goal, P.TargetID)
		: P.GreetingBrief;

	Cog->CacheCognitiveLines(EffectiveBark, EffectiveBrief, Cog->GetCognitiveEpochUnsigned());

	if (!bCanSwitchPlan)
	{
		return;
	}

	Cog->ActiveGoal = P.Goal;
	Cog->ActiveGoalTargetID = P.TargetID;
	Cog->ActiveGoalPriority = NewPriority;
	Cog->CommitmentUntilWorldTime = NowTime + 8.0;

	ACWAIController* AI = NPC->GetCWAIController();
	if (!AI)
	{
		return;
	}

	// 同步写入 UE Blackboard 供监控/BT 消费
	if (UBlackboardComponent* BB = AI->BlackboardComponent)
	{
		BB->SetValueAsString(FName(TEXT("CognitiveGoal")), UCWNPCCognitiveComponent::GoalToString(P.Goal));
		BB->SetValueAsName(FName(TEXT("CognitiveTarget")), P.TargetID);
	}

	if (!EffectiveBark.IsEmpty())
	{
		AI->EmitBark(FText::FromString(EffectiveBark));
	}

	// 将抽象认知原语落地为具体物理行为包 / Two-Beat 演出
	AActor* TargetActor = nullptr;
	if (P.TargetID == FName(TEXT("Player")))
	{
		TargetActor = UGameplayStatics::GetPlayerPawn(World, 0);
	}
	else
	{
		TargetActor = FindNPCByID(P.TargetID);
	}

	if (P.Goal == ECWCognitiveGoal::EngageHostile && TargetActor)
	{
		Cog->SetTwoBeatStage(ECWTwoBeatStage::Beat2Resolving);
		AI->TriggerHostileCombat(TargetActor);
	}
	else if (P.Goal == ECWCognitiveGoal::InspectTarget || P.Goal == ECWCognitiveGoal::ConfrontNPC)
	{
		FVector DestLoc = NPC->GetActorLocation();
		if (TargetActor)
		{
			DestLoc = TargetActor->GetActorLocation();
		}
		else
		{
			for (TActorIterator<ACWInteractableActor> It(World); It; ++It)
			{
				if ((*It)->InteractableID == P.TargetID)
				{
					DestLoc = (*It)->GetActorLocation();
					break;
				}
			}
		}
		Cog->SetTwoBeatStage(ECWTwoBeatStage::Beat1Staging);
		AI->StartTwoBeatAction(ECWWorldVerb::InspectTarget, P.TargetID, DestLoc, 1.0f);
	}
	else if (P.Goal == ECWCognitiveGoal::ReportToAuthority)
	{
		if (ACWNPCCharacter* AuthNPC = FindNPCByID(P.TargetID))
		{
			AI->ReleaseActiveSmartObjectSlot();
			FCWAIPackage ReportPkg;
			ReportPkg.PackageName = FName(*FString::Printf(TEXT("Cog_Report_%s"), *NPC->NPCID.ToString()));
			ReportPkg.PackageType = ECWAIPackageType::ReportEvent;
			ReportPkg.Priority = 75;
			ReportPkg.MovementSpeed = 230.0f;
			ReportPkg.TargetEntityID = AuthNPC->NPCID;
			ReportPkg.AnchorLocation = AuthNPC->GetActorLocation();
			ReportPkg.ReportBeliefKey = P.EvidenceTag;
			ReportPkg.ReportBeliefValue = TEXT("true");
			AI->EnqueueDynamicPackage(ReportPkg);
		}
	}
	else if (P.Goal == ECWCognitiveGoal::RevokeTrustAndAlert)
	{
		AI->SetAlertLevel(ECWAlertLevel::Suspicious);
		Cog->SetTwoBeatStage(ECWTwoBeatStage::Idle);
	}
	else if (P.Goal == ECWCognitiveGoal::MaintainRoutine)
	{
		Cog->SetTwoBeatStage(ECWTwoBeatStage::Idle);
	}
}

void UCWCognitiveScheduler::RecordLLMSuccess()
{
	ConsecutiveFailures = 0;
	CircuitState = ECWCircuitBreakerState::Closed;
}

void UCWCognitiveScheduler::RecordLLMFailure(double NowTime)
{
	++ConsecutiveFailures;
	if (CircuitState == ECWCircuitBreakerState::HalfOpen || ConsecutiveFailures >= CircuitFailureThreshold)
	{
		CircuitState = ECWCircuitBreakerState::Open;
		CircuitOpenedWorldTime = NowTime;
		UE_LOG(LogCW, Warning, TEXT("[CircuitBreaker] 连续 %d 次失败，熔断器开启 (Open 60s)，切换确定性效用规则兜底。"), ConsecutiveFailures);
	}
}

bool UCWCognitiveScheduler::IsCircuitOpenForNewRequests(double NowTime)
{
	if (CircuitState == ECWCircuitBreakerState::Open)
	{
		if ((NowTime - CircuitOpenedWorldTime) >= CircuitOpenCooldownSeconds)
		{
			CircuitState = ECWCircuitBreakerState::HalfOpen;
			return false;
		}
		return true;
	}
	return false;
}

void UCWCognitiveScheduler::EmitTelemetryRecord(
	FName NPCID,
	int32 Epoch,
	int32 ElapsedMs,
	ECWCognitiveGoal Goal,
	FName TargetID,
	ECWCognitiveRejectReason VerdictCode,
	const FString& RawJson,
	const FString& Summary)
{
	FCWCognitiveTelemetryRecord Rec;
	if (BoundSimulation.IsValid() && BoundSimulation->AuthoritativeState)
	{
		Rec.SeqID = BoundSimulation->AuthoritativeState->GetCurrentSeqID();
	}
	Rec.WorldTimeSeconds = GetWorld() ? GetWorld()->GetTimeSeconds() : FPlatformTime::Seconds();
	Rec.NPCID = NPCID;
	Rec.Epoch = Epoch;
	Rec.ElapsedMs = ElapsedMs;
	Rec.Goal = Goal;
	Rec.TargetID = TargetID;
	Rec.VerdictCode = VerdictCode;
	Rec.RawProposalJson = RawJson;
	Rec.Summary = Summary;

	if (TelemetryHistory.Num() >= 64)
	{
		TelemetryHistory.RemoveAt(0);
	}
	TelemetryHistory.Add(Rec);

	if (OnTelemetryUpdated.IsBound())
	{
		OnTelemetryUpdated.Broadcast(Rec);
	}
}

FCWCognitiveProposal UCWCognitiveScheduler::EvaluateDeterministicUtilityPlan(const FCWCognitiveSnapshot& Snapshot)
{
	FCWCognitiveProposal Out;
	Out.Goal = ECWCognitiveGoal::MaintainRoutine;
	Out.TargetID = FName(TEXT("None"));
	Out.EvidenceTag = Snapshot.LocalBeliefs.Num() > 0 ? Snapshot.LocalBeliefs[0].Key : FName(TEXT("None"));

	const bool bIsAuthority = Snapshot.Capabilities.Contains(TEXT("Authority")) || Snapshot.Capabilities.Contains(TEXT("EnforceLaw"));

	// 1. 优先响应高敌意关系或直接目击犯罪
	for (const auto& RelPair : Snapshot.Relations)
	{
		if (RelPair.Value <= -50 && Snapshot.AllowedTargets.Contains(RelPair.Key) && Snapshot.AllowedGoals.Contains(ECWCognitiveGoal::EngageHostile))
		{
			Out.Goal = ECWCognitiveGoal::EngageHostile;
			Out.TargetID = RelPair.Key;
			Out.BarkLine = TEXT("事已至此，休想再逃！拿下！");
			Out.GreetingBrief = TEXT("我们已经撕破脸了，束手就擒吧。");
			return Out;
		}
	}

	// 2. 检查局部认知中是否包含特定嫌疑/举报线索
	for (const FCWBeliefEntry& B : Snapshot.LocalBeliefs)
	{
		const FString KeyStr = B.Key.ToString();
		if (bIsAuthority && (KeyStr.Contains(TEXT("Dorn")) || KeyStr.Contains(TEXT("Contraband")) || KeyStr.Contains(TEXT("Planted"))))
		{
			if (Snapshot.AllowedTargets.Contains(FName(TEXT("NPC_CaravanMasterDorn"))) && Snapshot.AllowedGoals.Contains(ECWCognitiveGoal::InspectTarget))
			{
				Out.Goal = ECWCognitiveGoal::InspectTarget;
				Out.TargetID = FName(TEXT("NPC_CaravanMasterDorn"));
				Out.EvidenceTag = B.Key;
				Out.BarkLine = TEXT("且慢！让我亲自搜查商队领队的行囊！");
				Out.GreetingBrief = TEXT("我正要彻查多恩，若有实证尽管呈上。");
				return Out;
			}
		}
		if (bIsAuthority && KeyStr.Contains(TEXT("Corvus")))
		{
			if (Snapshot.AllowedTargets.Contains(FName(TEXT("NPC_AbbotCorvus"))) && Snapshot.AllowedGoals.Contains(ECWCognitiveGoal::InspectTarget))
			{
				Out.Goal = ECWCognitiveGoal::InspectTarget;
				Out.TargetID = FName(TEXT("NPC_AbbotCorvus"));
				Out.EvidenceTag = B.Key;
				Out.BarkLine = TEXT("科沃斯院长，还请配合搜检一番！");
				Out.GreetingBrief = TEXT("修道院长的行迹大有可疑，我正准备查验。");
				return Out;
			}
		}
		if (!bIsAuthority && B.Source == ECWBeliefSource::DirectWitness &&
			Snapshot.AllowedGoals.Contains(ECWCognitiveGoal::ReportToAuthority) &&
			Snapshot.AllowedTargets.Contains(FName(TEXT("NPC_InquisitorVael"))))
		{
			Out.Goal = ECWCognitiveGoal::ReportToAuthority;
			Out.TargetID = FName(TEXT("NPC_InquisitorVael"));
			Out.EvidenceTag = B.Key;
			Out.BarkLine = TEXT("不好！这事得立刻禀报维尔大人！");
			Out.GreetingBrief = TEXT("我亲眼撞见了异动，正要去向裁判官禀报。");
			return Out;
		}
	}

	Out.BarkLine = ResolveFallbackReactionLine(Snapshot.NPCID, Out.Goal, Out.TargetID);
	Out.GreetingBrief = TEXT("修道院封锁期间各司其职，无事莫要阻拦查案。");
	return Out;
}

FString UCWCognitiveScheduler::ResolveFallbackReactionLine(FName NPCID, ECWCognitiveGoal Goal, FName TargetID)
{
	if (Goal == ECWCognitiveGoal::InspectTarget)
	{
		return TEXT("先别急着下结论，我亲自过去查验清楚。");
	}
	if (Goal == ECWCognitiveGoal::ConfrontNPC)
	{
		return TEXT("站住！把刚才查出的破绽当面说清楚！");
	}
	if (Goal == ECWCognitiveGoal::ReportToAuthority)
	{
		return TEXT("事关重大，必须马上禀告裁判官大人！");
	}
	if (Goal == ECWCognitiveGoal::EngageHostile)
	{
		return TEXT("大胆狂徒！今日定要将你就地正法！");
	}
	if (Goal == ECWCognitiveGoal::RevokeTrustAndAlert)
	{
		return TEXT("你的说辞破绽百出，别想再糊弄过去！");
	}
	if (NPCID == FName(TEXT("NPC_InquisitorVael")))
	{
		return TEXT("圣座封锁令尚未解除，任何人不得擅离山门。");
	}
	if (NPCID == FName(TEXT("NPC_ApothecaryNera")))
	{
		return TEXT("若非急症或草药化验，莫要打扰我配药。");
	}
	if (NPCID == FName(TEXT("NPC_AbbotCorvus")))
	{
		return TEXT("但愿风波早些平息，莫再牵连修道院……");
	}
	return TEXT("天色阴沉，山道雾气还没散呢。");
}
