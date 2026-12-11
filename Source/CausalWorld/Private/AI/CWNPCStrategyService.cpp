// Copyright CausalWorld Project. All Rights Reserved.

#include "AI/CWNPCStrategyService.h"
#include "AI/CWQuestArbiterService.h"
#include "AI/CWNPCPlannerComponent.h"
#include "AI/CWNPCCognitiveComponent.h"
#include "AI/CWNPCMemoryComponent.h"
#include "AI/CWAIController.h"
#include "AI/CWAIPackageTypes.h"
#include "Character/CWNPCCharacter.h"
#include "Character/CWNPCPerceptionComponent.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWLog.h"
#include "Dialogue/CWSemanticProvider.h"
#include "Interaction/CWActionValidator.h"
#include "Interaction/CWInteractableActor.h"
#include "Simulation/CWCausalOntologyLibrary.h"
#include "Simulation/CWContentRegistrySubsystem.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWSpatialRegistrySubsystem.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/Quest/CWQuestWebSubsystem.h"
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
	TEXT("0 = LiveLLM (管线A+B全链路); 1 = DeterministicUtility (纯本地效用规则); 2 = RecordedReplay (录制回放)"),
	ECVF_Default);

static TAutoConsoleVariable<float> CVarStrategyTimeoutSeconds(
	TEXT("cw.Strategy.TimeoutSeconds"),
	6.0f,
	TEXT("Pipeline B (CWNPCStrategyService) 异步策略超时秒数 (3.5~5.0s)"),
	ECVF_Default);

namespace CWNPCStrategyDetail
{
	constexpr float PerNPCCooldownSeconds = 8.0f;
	constexpr float SalienceTriggerThreshold = 0.7f;
	constexpr int32 HysteresisMargin = 10;
	constexpr int32 CircuitFailureThreshold = 3;
	constexpr double CircuitOpenCooldownSeconds = 60.0;
	constexpr int32 BaseSessionSoftBudgetCap = 24;
	constexpr int32 MaxInFlightConcurrent = 4;
	constexpr int32 MaxReplayCacheEntries = 64;
	constexpr int32 MaxCorrectionRetries = 1;

	static FString RumorStrategyToString(ECWRumorStrategy Strategy)
	{
		switch (Strategy)
		{
		case ECWRumorStrategy::Truthful: return TEXT("Truthful");
		case ECWRumorStrategy::Withhold: return TEXT("Withhold");
		case ECWRumorStrategy::Distort:  return TEXT("Distort");
		default:                         return TEXT("None");
		}
	}

	static FString ProposalToJsonString(const FCWCognitiveProposal& Proposal)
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
			if (!BU.AnchorMemoryID.IsEmpty())
			{
				BObj->SetStringField(TEXT("anchor_memory_id"), BU.AnchorMemoryID);
			}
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

		if (Proposal.RumorStrategy != ECWRumorStrategy::None)
		{
			Obj->SetStringField(TEXT("rumor_policy"), RumorStrategyToString(Proposal.RumorStrategy));
		}
		if (Proposal.MotiveBoosts.Num() > 0)
		{
			TSharedRef<FJsonObject> BoostObj = MakeShared<FJsonObject>();
			for (const TPair<FName, int32>& Pair : Proposal.MotiveBoosts)
			{
				BoostObj->SetNumberField(Pair.Key.ToString(), Pair.Value);
			}
			Obj->SetObjectField(TEXT("motive_boosts"), BoostObj);
		}
		if (!Proposal.DealProposalTerms.IsEmpty())
		{
			Obj->SetStringField(TEXT("deal_terms"), Proposal.DealProposalTerms);
		}

		Obj->SetStringField(TEXT("bark_line"), Proposal.BarkLine);
		Obj->SetStringField(TEXT("greeting_brief"), Proposal.GreetingBrief);

		FString Out;
		TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
			TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
		FJsonSerializer::Serialize(Obj, Writer);
		return Out;
	}
}

void UCWNPCStrategyService::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	CircuitState = ECWCircuitBreakerState::Closed;
	ConsecutiveFailures = 0;
	CircuitOpenedWorldTime = -1000.0;
	TotalLLMCallsThisSession = 0;
	InFlightRequestMeta.Reset();
	TelemetryHistory.Reset();
	RecordedReplayCache.Reset();
	RecordedReplayOrder.Reset();
	PerNPCCorrectionRejects.Reset();
	bSuppressEventReentrancy = false;
}

void UCWNPCStrategyService::Deinitialize()
{
	if (BoundSimulation.IsValid())
	{
		BoundSimulation->OnWorldEventEmitted.RemoveDynamic(this, &UCWNPCStrategyService::HandleWorldEventEmitted);
	}
	BoundSimulation.Reset();
	InFlightRequestMeta.Reset();
	Super::Deinitialize();
}

void UCWNPCStrategyService::OnWorldBeginPlay(UWorld& InWorld)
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

void UCWNPCStrategyService::BindToWorldSimulation(UCWWorldSimulation* Simulation)
{
	if (!Simulation)
	{
		return;
	}
	if (BoundSimulation.IsValid())
	{
		BoundSimulation->OnWorldEventEmitted.RemoveDynamic(this, &UCWNPCStrategyService::HandleWorldEventEmitted);
	}
	BoundSimulation = Simulation;
	Simulation->OnWorldEventEmitted.AddUniqueDynamic(this, &UCWNPCStrategyService::HandleWorldEventEmitted);
}

ECWCognitiveMode UCWNPCStrategyService::GetCognitiveMode()
{
	const int32 Raw = FMath::Clamp(CVarCognitiveMode.GetValueOnGameThread(), 0, 2);
	return static_cast<ECWCognitiveMode>(Raw);
}

ECWCircuitBreakerState UCWNPCStrategyService::GetCircuitBreakerState() const
{
	if (CircuitState == ECWCircuitBreakerState::Open)
	{
		const double NowTime = GetWorld() ? GetWorld()->GetTimeSeconds() : FPlatformTime::Seconds();
		if ((NowTime - CircuitOpenedWorldTime) >= CWNPCStrategyDetail::CircuitOpenCooldownSeconds)
		{
			return ECWCircuitBreakerState::HalfOpen;
		}
	}
	return CircuitState;
}

int32 UCWNPCStrategyService::GetCombinedSessionLLMCalls() const
{
	int32 Combined = TotalLLMCallsThisSession;
	if (const UWorld* World = GetWorld())
	{
		if (const UCWQuestArbiterService* Arbiter = World->GetSubsystem<UCWQuestArbiterService>())
		{
			Combined += Arbiter->GetTotalLLMCallsThisSession();
		}
	}
	return Combined;
}

int32 UCWNPCStrategyService::GetSessionSoftBudgetCap(const UWorld* World)
{
	if (World)
	{
		if (const UCWContentRegistrySubsystem* Registry = World->GetSubsystem<UCWContentRegistrySubsystem>())
		{
			const int32 NPCCount = Registry->GetNPCSpecMap().Num();
			if (NPCCount > 0)
			{
				return FMath::Max(CWNPCStrategyDetail::BaseSessionSoftBudgetCap, 3 * NPCCount);
			}
		}
	}
	return CWNPCStrategyDetail::BaseSessionSoftBudgetCap;
}

void UCWNPCStrategyService::ResetCircuitBreakerForTest()
{
	CircuitState = ECWCircuitBreakerState::Closed;
	ConsecutiveFailures = 0;
	CircuitOpenedWorldTime = -1000.0;
	PerNPCCorrectionRejects.Reset();
}

void UCWNPCStrategyService::ResetSessionCountersForTest()
{
	TotalLLMCallsThisSession = 0;
	PriorityDropFallbackCount = 0;
	InFlightRequestMeta.Reset();
	TelemetryHistory.Reset();
	PerNPCCorrectionRejects.Reset();
	CircuitState = ECWCircuitBreakerState::Closed;
	ConsecutiveFailures = 0;
	CircuitOpenedWorldTime = -1000.0;
}

void UCWNPCStrategyService::RecordSyntheticLLMCallsForBudgetTest(int32 DeltaCalls)
{
	TotalLLMCallsThisSession = FMath::Max(0, TotalLLMCallsThisSession + DeltaCalls);
}

float UCWNPCStrategyService::EvaluateEventSalience(const FCWWorldEvent& Event)
{
	const FString TagStr = Event.EventTag.ToString();
	if (TagStr.StartsWith(TEXT("Act.Crime")) || TagStr.StartsWith(TEXT("Act.Combat.Eliminated")) || TagStr.StartsWith(TEXT("Act.Combat.Attack")))
	{
		return 1.0f;
	}
	if (TagStr.StartsWith(TEXT("Act.Inspection")) || TagStr.StartsWith(TEXT("Act.Dialogue.Claim")) || TagStr.StartsWith(TEXT("Act.Quest.Mutated")))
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

ACWNPCCharacter* UCWNPCStrategyService::FindNPCByID(FName TargetNPCID) const
{
	if (TargetNPCID.IsNone())
	{
		return nullptr;
	}
	if (const UCWSpatialRegistrySubsystem* Spatial = UCWSpatialRegistrySubsystem::Get(this))
	{
		return Spatial->FindNPCByID(TargetNPCID, false);
	}
	return nullptr;
}

void UCWNPCStrategyService::HandleWorldEventEmitted(const FCWWorldEvent& EmittedEvent)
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

	TArray<ACWNPCCharacter*> CandidateNPCs;
	if (const UCWSpatialRegistrySubsystem* Spatial = UCWSpatialRegistrySubsystem::Get(this))
	{
		if (!EventLocation.IsNearlyZero())
		{
			Spatial->QueryNPCsInRadius(EventLocation, 1100.0f, CandidateNPCs, true);
		}
		if (ACWNPCCharacter* DirectTarget = Spatial->FindNPCByID(EmittedEvent.TargetID, true))
		{
			CandidateNPCs.AddUnique(DirectTarget);
		}
	}
	for (ACWNPCCharacter* NPC : CandidateNPCs)
	{
		if (!NPC || NPC->IsDead() || NPC->NPCID == EmittedEvent.InstigatorID)
		{
			continue;
		}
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

bool UCWNPCStrategyService::NotifyPlayerClaimOrEvidence(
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

void UCWNPCStrategyService::NotifyTwoBeatInspectionSettled(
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

bool UCWNPCStrategyService::DispatchRumorWithPolicy(
	FName SpeakerNPCID,
	FName ListenerNPCID,
	FName BeliefKey,
	ECWRumorStrategy Policy,
	const FString& DistortedClaimValue)
{
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	if (!GM || !GM->WorldSimulation || !GM->WorldState || SpeakerNPCID.IsNone() || ListenerNPCID.IsNone() || BeliefKey.IsNone())
	{
		return false;
	}
	if (SpeakerNPCID == ListenerNPCID || GM->WorldState->IsEntityDead(SpeakerNPCID) || GM->WorldState->IsEntityDead(ListenerNPCID))
	{
		return false;
	}

	const FCWBeliefSlice* SpeakerSlice = GM->WorldState->FindNPCBeliefSlice(SpeakerNPCID);
	const FCWBeliefEntry* SourceBelief = SpeakerSlice ? SpeakerSlice->Entries.Find(BeliefKey) : nullptr;
	if (!SourceBelief)
	{
		return false;
	}

	if (Policy == ECWRumorStrategy::Withhold || Policy == ECWRumorStrategy::None)
	{
		// 主动隐瞒：绝不向听者写入该信念，仅在说话者记忆写入“已隐瞒”痕迹
		if (ACWNPCCharacter* Speaker = FindNPCByID(SpeakerNPCID))
		{
			if (UCWNPCMemoryComponent* SpeakerMem = Speaker->GetMemoryComponent())
			{
				FCWNPCMemoryRecord ConcealRec;
				ConcealRec.MemoryID = FName(*FString::Printf(TEXT("Mem_Withheld_%s_%s"),
					*ListenerNPCID.ToString(), *BeliefKey.ToString()));
				ConcealRec.Tier = ECWNPCMemoryTier::Episodic;
				ConcealRec.Predicate.Op = ECWPredicateOp::NPCBeliefMatches;
				ConcealRec.Predicate.SubjectID = SpeakerNPCID;
				ConcealRec.Predicate.TagOrKey = BeliefKey;
				ConcealRec.Predicate.ExpectedValue = TEXT("Withheld");
				ConcealRec.Summary = FString::Printf(TEXT("Withheld %s from %s"), *BeliefKey.ToString(), *ListenerNPCID.ToString());
				ConcealRec.InitialSalience = 0.65f;
				ConcealRec.Severity = 40;
				ConcealRec.Source = ECWBeliefSource::DirectWitness;
				ConcealRec.SourceActorID = SpeakerNPCID;
				ConcealRec.ContextTags.AddUnique(ListenerNPCID);
				SpeakerMem->RecordEpisodicMemory(ConcealRec, GM->WorldSimulation);
			}
		}
		return true;
	}

	const FString PropagatedValue = (Policy == ECWRumorStrategy::Distort && !DistortedClaimValue.IsEmpty())
		? DistortedClaimValue
		: (Policy == ECWRumorStrategy::Distort ? FString::Printf(TEXT("Distorted_%s"), *SourceBelief->Value) : SourceBelief->Value);
	const float PropagatedConf = (Policy == ECWRumorStrategy::Distort)
		? FMath::Max(0.25f, SourceBelief->Confidence * 0.65f)
		: FMath::Max(0.45f, SourceBelief->Confidence * 0.85f);

	bSuppressEventReentrancy = true;
	GM->WorldSimulation->SetIsolatedNPCBelief(
		ListenerNPCID, BeliefKey, PropagatedValue, PropagatedConf, ECWBeliefSource::HeardFromNPC, SpeakerNPCID);
	bSuppressEventReentrancy = false;

	if (ACWNPCCharacter* Listener = FindNPCByID(ListenerNPCID))
	{
		if (UCWNPCMemoryComponent* ListenerMem = Listener->GetMemoryComponent())
		{
			FCWNPCMemoryRecord RumorRec;
			RumorRec.MemoryID = FName(*FString::Printf(TEXT("Mem_Rumor_%s_%s"),
				*SpeakerNPCID.ToString(), *BeliefKey.ToString()));
			RumorRec.Tier = ECWNPCMemoryTier::Episodic;
			RumorRec.Predicate.Op = ECWPredicateOp::NPCBeliefMatches;
			RumorRec.Predicate.SubjectID = ListenerNPCID;
			RumorRec.Predicate.TagOrKey = BeliefKey;
			RumorRec.Predicate.ExpectedValue = PropagatedValue;
			RumorRec.Summary = PropagatedValue;
			RumorRec.InitialSalience = 0.72f;
			RumorRec.Severity = 55;
			RumorRec.Confidence = PropagatedConf;
			RumorRec.Source = ECWBeliefSource::HeardFromNPC;
			RumorRec.SourceActorID = SpeakerNPCID;
			RumorRec.ContextTags.AddUnique(SpeakerNPCID);
			ListenerMem->RecordEpisodicMemory(RumorRec, GM->WorldSimulation);
		}
	}
	return true;
}

FCWCognitiveSnapshot UCWNPCStrategyService::BuildNPCSnapshot(const ACWNPCCharacter* NPC, const FString& TriggerReason) const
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
	Snapshot.CoreObjective = (Cog && !Cog->CoreObjective.IsEmpty()) ? Cog->CoreObjective : TEXT("维护当前职责并应对局势变化");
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

	// 严格零上帝视角：绝不读取 WorldState::WorldTruth 或 GlobalFacts，仅读取 NPC 自身 IsolatedNPCBeliefs、三层相关性记忆与非涉密任务诉求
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

		Snapshot.Relations.Add(FName(TEXT("Player")), WS->GetRelation(NPC->NPCID, FName(TEXT("Player")), 0));
		if (const UCWSpatialRegistrySubsystem* Spatial = UCWSpatialRegistrySubsystem::Get(this))
		{
			TArray<ACWNPCCharacter*> RegisteredNPCs;
			Spatial->GetAllRegisteredNPCs(RegisteredNPCs, true);
			for (ACWNPCCharacter* Other : RegisteredNPCs)
			{
				if (Other && Other != NPC && !Other->IsDead())
				{
					Snapshot.Relations.Add(Other->NPCID, WS->GetRelation(NPC->NPCID, Other->NPCID, 0));
					Snapshot.AllowedTargets.AddUnique(Other->NPCID);
				}
			}
			TArray<ACWInteractableActor*> RegisteredProps;
			Spatial->GetAllRegisteredInteractables(RegisteredProps);
			for (ACWInteractableActor* Prop : RegisteredProps)
			{
				if (Prop && !Prop->InteractableID.IsNone())
				{
					Snapshot.AllowedTargets.AddUnique(Prop->InteractableID);
				}
			}
		}
		Snapshot.AllowedTargets.AddUnique(FName(TEXT("Player")));
	}

	const UCWContentRegistrySubsystem* Registry = UCWContentRegistrySubsystem::Get(World);
	if (Registry)
	{
		Snapshot.ExposedWorldTruthKeys = Registry->GetExposedWorldTruthKeys();
		for (const FCWContentZoneSpec& Z : Registry->GetAllZones())
		{
			if (!Z.ZoneID.IsNone())
			{
				Snapshot.AllowedTargets.AddUnique(Z.ZoneID);
			}
		}

		// 仅提取当前激活且显式涉及该 NPC 的非涉密活跃目标描述作为可见任务诉求
		if (WS)
		{
			for (const FCWContentQuestFrameSpec& QSpec : Registry->GetQuestFrames())
			{
				if (!QSpec.InvolvedNPCs.Contains(NPC->NPCID))
				{
					continue;
				}
				const FCWQuestRuntimeState* QState = WS->FindQuestState(QSpec.QuestID);
				if (!QState || QState->Lifecycle != ECWQuestLifecycle::Active)
				{
					continue;
				}
				for (const FCWQuestObjectiveRecord& Obj : QState->Objectives)
				{
					if (Obj.State == ECWQuestObjectiveState::Active && !Obj.LogSummary.IsEmpty())
					{
						Snapshot.VisibleQuestStakes.Add(FString::Printf(TEXT("%s: %s"),
							*QSpec.QuestID.ToString(), *Obj.LogSummary.ToString()));
						if (Snapshot.VisibleQuestStakes.Num() >= 4)
						{
							break;
						}
					}
				}
				if (Snapshot.VisibleQuestStakes.Num() >= 4)
				{
					break;
				}
			}
		}
	}

	if (const UCWNPCMemoryComponent* MemComp = NPC->GetMemoryComponent())
	{
		TArray<FName> FocusFactions;
		if (NPC->SpecialStats && NPC->SpecialStats->FactionTag.IsValid())
		{
			FocusFactions.Add(NPC->SpecialStats->FactionTag.GetTagName());
		}
		TArray<FName> FocusQuests;
		if (WS)
		{
			for (const TPair<FName, FCWQuestRuntimeState>& QPair : WS->GetQuestWebLedger())
			{
				if (QPair.Value.Lifecycle == ECWQuestLifecycle::Active)
				{
					FocusQuests.Add(QPair.Key);
				}
			}
		}

		const TArray<FCWNPCMemoryRecord> Relevant = MemComp->RetrieveRelevantMemories(
			Snapshot.AllowedTargets, FocusFactions, FocusQuests, -1.0, 8);
		for (const FCWNPCMemoryRecord& Mem : Relevant)
		{
			Snapshot.MemoryEntryIDs.AddUnique(Mem.MemoryID);
			const FName BeliefKey = !Mem.Predicate.TagOrKey.IsNone() ? Mem.Predicate.TagOrKey : Mem.MemoryID;
			const bool bAlreadyHasKey = Snapshot.LocalBeliefs.ContainsByPredicate([&](const FCWBeliefEntry& B)
			{
				return B.Key == BeliefKey;
			});
			if (!bAlreadyHasKey && Snapshot.LocalBeliefs.Num() < 8)
			{
				FCWBeliefEntry RelEntry;
				RelEntry.Key = BeliefKey;
				RelEntry.Value = Mem.Summary.IsEmpty() ? Mem.Predicate.ExpectedValue : Mem.Summary;
				RelEntry.Confidence = Mem.Confidence;
				RelEntry.Source = Mem.Source;
				RelEntry.SourceActorID = Mem.SourceActorID;
				RelEntry.LastUpdatedSeqID = Mem.CreatedSeqID;
				Snapshot.LocalBeliefs.Add(MoveTemp(RelEntry));
			}
		}
	}

	if (Cog)
	{
		Snapshot.RecentEvents = Cog->GetRecentPerceivedEvents();
	}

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

bool UCWNPCStrategyService::IsSnapshotZeroWorldTruthClean(
	const FCWCognitiveSnapshot& Snapshot,
	const UCWWorldState* State,
	FString& OutLeakDetail)
{
	OutLeakDetail.Empty();
	if (!State)
	{
		return true;
	}

	TSet<FString> UnexposedTruthKeysLower;
	for (const TPair<FName, FString>& TruthPair : State->GetWorldTruthMap())
	{
		if (!Snapshot.ExposedWorldTruthKeys.Contains(TruthPair.Key))
		{
			UnexposedTruthKeysLower.Add(TruthPair.Key.ToString().ToLower());
		}
	}
	if (UnexposedTruthKeysLower.Num() == 0)
	{
		return true;
	}

	auto ContainsLeakedTruth = [&](const FString& Text) -> FString
	{
		const FString Lower = Text.ToLower();
		for (const FString& SecretKey : UnexposedTruthKeysLower)
		{
			if (!SecretKey.IsEmpty() && Lower.Contains(SecretKey))
			{
				return SecretKey;
			}
		}
		return FString();
	};

	for (const FCWBeliefEntry& B : Snapshot.LocalBeliefs)
	{
		if (FString Hit = ContainsLeakedTruth(B.Key.ToString()); !Hit.IsEmpty())
		{
			OutLeakDetail = FString::Printf(TEXT("LocalBeliefs.Key leaked unexposed WorldTruth '%s'"), *Hit);
			return false;
		}
		if (FString Hit = ContainsLeakedTruth(B.Value); !Hit.IsEmpty())
		{
			OutLeakDetail = FString::Printf(TEXT("LocalBeliefs.Value leaked unexposed WorldTruth '%s'"), *Hit);
			return false;
		}
	}
	for (const FString& Ev : Snapshot.RecentEvents)
	{
		if (FString Hit = ContainsLeakedTruth(Ev); !Hit.IsEmpty())
		{
			OutLeakDetail = FString::Printf(TEXT("RecentEvents leaked unexposed WorldTruth '%s'"), *Hit);
			return false;
		}
	}
	for (const FString& Stake : Snapshot.VisibleQuestStakes)
	{
		if (FString Hit = ContainsLeakedTruth(Stake); !Hit.IsEmpty())
		{
			OutLeakDetail = FString::Printf(TEXT("VisibleQuestStakes leaked unexposed WorldTruth '%s'"), *Hit);
			return false;
		}
	}
	return true;
}

bool UCWNPCStrategyService::RequestReplanForNPC(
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
	if (!Cog || !World || !GM || !GM->WorldState || !GM->WorldSimulation)
	{
		return false;
	}

	Cog->PushRecentPerceivedEvent(EventDesc);
	Cog->AccumulatedSalience = FMath::Min(2.0f, Cog->AccumulatedSalience + SalienceScore);

	if (!bEmergencyInterrupt && Cog->AccumulatedSalience < CWNPCStrategyDetail::SalienceTriggerThreshold)
	{
		return false;
	}

	const double NowTime = World->GetTimeSeconds();
	// [C1] 熔断优先于 Single-Flight：熔断 Open 时必须取消在途请求并立即走确定性兜底，
	// 否则在途标记会把 0ms Utility 规划挡在门外，导致降级失效。
	const bool bCircuitOpen = IsCircuitOpenForNewRequests(NowTime);
	const bool bPreemptInFlight = bEmergencyInterrupt || bCircuitOpen;
	const int32 RejectCnt = GetCorrectionRejectCount(NPC->NPCID);
	const float Cooldown = (RejectCnt >= 3)
		? (CWNPCStrategyDetail::PerNPCCooldownSeconds * 2.0f)
		: CWNPCStrategyDetail::PerNPCCooldownSeconds;

	if (!bEmergencyInterrupt && !bCircuitOpen && (NowTime - Cog->LastPlanCompletedWorldTime) < Cooldown)
	{
		return false;
	}

	if (Cog->bHasInFlightRequest)
	{
		Cog->bHasPendingDirtyBeliefs = true;
		if (bPreemptInFlight)
		{
			Cog->IncrementEpoch(bCircuitOpen ? TEXT("CircuitOpenPreemptInFlight") : TEXT("EmergencyInterruptDuringInFlight"));
			if (GM->SemanticProvider)
			{
				GM->SemanticProvider->CancelRequest(Cog->InFlightRequestId);
			}
			InFlightRequestMeta.Remove(Cog->InFlightRequestId);
			Cog->bHasInFlightRequest = false;
		}
		else
		{
			return false;
		}
	}

	Cog->AccumulatedSalience = 0.0f;
	Cog->bHasPendingDirtyBeliefs = false;
	const uint32 CapturedEpoch = Cog->GetCognitiveEpochUnsigned();
	const int64 CapturedSeqID = GM->WorldState->GetCurrentSeqID();
	const FCWCognitiveSnapshot Snapshot = BuildNPCSnapshot(NPC, EventDesc);

	const ECWCognitiveMode Mode = GetCognitiveMode();
	const bool bHasApiKey = GM->SemanticProvider && GM->SemanticProvider->HasConfiguredApiKey();
	const int32 SoftBudgetCap = GetSessionSoftBudgetCap(World);
	const bool bBudgetTight = GetCombinedSessionLLMCalls() >= SoftBudgetCap;
	const bool bPriorityDropFallback = bBudgetTight && (SalienceScore < 0.90f);
	// [P0-1] 与 Arbiter 主闸门对称的硬上限：越过 2×cap 后一律停发真实请求
	const bool bHardBudgetExhausted = GetCombinedSessionLLMCalls() >= (SoftBudgetCap * 2);
	const bool bConcurrencyCapped = InFlightRequestMeta.Num() >= CWNPCStrategyDetail::MaxInFlightConcurrent;

	if (Mode == ECWCognitiveMode::RecordedReplay)
	{
		const FString CacheKey = FString::Printf(TEXT("%s:%s"), *NPC->NPCID.ToString(), *EventDesc);
		if (const FString* ReplayedJson = RecordedReplayCache.Find(CacheKey))
		{
			ProcessProposalResponse(NPC, FGuid::NewGuid(), CapturedEpoch, CapturedSeqID, Snapshot, true, 1, *ReplayedJson, 0, true);
			return true;
		}
	}

	if (Mode == ECWCognitiveMode::DeterministicUtility || bCircuitOpen || !bHasApiKey || bPriorityDropFallback || bHardBudgetExhausted || bConcurrencyCapped || !GM->SemanticProvider)
	{
		if (bPriorityDropFallback)
		{
			++PriorityDropFallbackCount;
		}
		const FCWCognitiveProposal FallbackProp = EvaluateDeterministicUtilityPlan(Snapshot);
		const FString FallbackJson = CWNPCStrategyDetail::ProposalToJsonString(FallbackProp);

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
			bCircuitOpen ? TEXT("Circuit Open -> Deterministic Fallback")
			: (bHardBudgetExhausted ? TEXT("Hard Budget Exhausted -> Deterministic HTN")
			: (bPriorityDropFallback ? TEXT("Soft Budget Priority Drop -> Deterministic HTN")
			: TEXT("Deterministic Strategy Plan"))));
		Cog->LastPlanCompletedWorldTime = NowTime;
		return true;
	}

	return LaunchAsyncStrategyRequest(NPC, Cog, Snapshot, EventDesc, 0, FString());
}

bool UCWNPCStrategyService::LaunchAsyncStrategyRequest(
	ACWNPCCharacter* NPC,
	UCWNPCCognitiveComponent* Cog,
	const FCWCognitiveSnapshot& Snapshot,
	const FString& EventDesc,
	int32 RetryCount,
	const FString& CorrectionHint)
{
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	if (!NPC || !Cog || !World || !GM || !GM->SemanticProvider)
	{
		return false;
	}

	FCWCognitiveSnapshot EffectiveSnapshot = Snapshot;
	if (!CorrectionHint.IsEmpty())
	{
		EffectiveSnapshot.TriggerReason = FString::Printf(TEXT("%s | CORRECTION: %s"),
			*Snapshot.TriggerReason, *CorrectionHint);
	}

	const double NowTime = World->GetTimeSeconds();
	const uint32 CapturedEpoch = Cog->GetCognitiveEpochUnsigned();
	const int64 CapturedSeqID = EffectiveSnapshot.SnapshotSeqID;

	++TotalLLMCallsThisSession;
	Cog->bHasInFlightRequest = true;
	Cog->InFlightStartWorldTime = NowTime;
	Cog->InFlightSnapshotSeqID = CapturedSeqID;

	const float TimeoutSec = FMath::Clamp(CVarStrategyTimeoutSeconds.GetValueOnGameThread(), 3.5f, 10.0f);

	TWeakObjectPtr<UCWNPCStrategyService> WeakThis(this);
	TWeakObjectPtr<ACWNPCCharacter> WeakNPC(NPC);
	TWeakObjectPtr<UCWNPCCognitiveComponent> WeakCog(Cog);

	const FGuid ReqId = GM->SemanticProvider->RequestCognitivePlanAsync(
		EffectiveSnapshot,
		TimeoutSec,
		[WeakThis, WeakNPC, WeakCog, CapturedEpoch, CapturedSeqID, Snapshot, EventDesc](
			const FGuid& CompletedReqId, bool bHttpOk, int32 ElapsedMs, const FString& RawJson)
		{
			if (!WeakThis.IsValid() || !WeakNPC.IsValid() || !WeakCog.IsValid())
			{
				return;
			}
			FInFlightStrategyRequestMeta Meta;
			WeakThis->InFlightRequestMeta.RemoveAndCopyValue(CompletedReqId, Meta);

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
				if (!WeakThis->RecordedReplayCache.Contains(CacheKey))
				{
					if (WeakThis->RecordedReplayOrder.Num() >= CWNPCStrategyDetail::MaxReplayCacheEntries)
					{
						const FString EvictKey = WeakThis->RecordedReplayOrder[0];
						WeakThis->RecordedReplayOrder.RemoveAt(0);
						WeakThis->RecordedReplayCache.Remove(EvictKey);
					}
					WeakThis->RecordedReplayOrder.Add(CacheKey);
				}
				WeakThis->RecordedReplayCache.Add(CacheKey, RawJson);
			}

			WeakThis->ProcessProposalResponse(
				ResolvedNPC, CompletedReqId, CapturedEpoch, CapturedSeqID,
				Snapshot, bHttpOk, ElapsedMs, RawJson, Meta.RetryCount, true);
		});

	FInFlightStrategyRequestMeta Meta;
	Meta.NPCID = NPC->NPCID;
	Meta.CapturedEpoch = CapturedEpoch;
	Meta.CapturedSeqID = CapturedSeqID;
	Meta.Snapshot = Snapshot;
	Meta.TriggerEventDesc = EventDesc;
	Meta.RetryCount = RetryCount;
	InFlightRequestMeta.Add(ReqId, MoveTemp(Meta));

	Cog->InFlightRequestId = ReqId;
	return true;
}

FCWCognitiveVerdict UCWNPCStrategyService::SimulateAsyncProposalResponseForTest(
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
	return ProcessProposalResponse(
		NPC,
		RequestId,
		CapturedEpoch,
		CapturedSeqID,
		Snapshot,
		!bSimulateNetworkOrTimeoutFailure,
		SimulatedElapsedMs,
		RawJson,
		0,
		false);
}

bool UCWNPCStrategyService::CheckWorldDriftInvalidation(
	const UCWWorldState* State,
	const FCWCognitiveProposal& Proposal,
	int64 SnapshotSeqID,
	FString& OutDriftReason) const
{
	if (!State)
	{
		return false;
	}

	bool bWindowEvicted = false;
	const TArray<FCWWorldEvent> DeltaEvents = State->GetEventsSinceSeqID(SnapshotSeqID, bWindowEvicted);
	if (bWindowEvicted)
	{
		OutDriftReason = FString::Printf(
			TEXT("EventLog 环形缓冲已驱逐 SeqID=%lld 之后的事件窗口，拒绝陈旧快照提交"),
			SnapshotSeqID);
		return true;
	}

	for (const FCWWorldEvent& Ev : DeltaEvents)
	{
		const FString TagStr = Ev.EventTag.ToString();
		if ((TagStr.StartsWith(TEXT("Act.Combat.Eliminated")) || TagStr.StartsWith(TEXT("Act.Entity.Died"))) &&
			!Proposal.TargetID.IsNone() && Ev.TargetID == Proposal.TargetID)
		{
			OutDriftReason = FString::Printf(TEXT("窗口期内目标 %s 已阵亡 (SeqID %lld)"), *Proposal.TargetID.ToString(), Ev.EventSeqID);
			return true;
		}
		if (TagStr.StartsWith(TEXT("Act.Inspection")) &&
			(Proposal.Goal == ECWCognitiveGoal::InspectTarget || Proposal.Goal == ECWCognitiveGoal::ConfrontNPC) &&
			Ev.TargetID == Proposal.TargetID)
		{
			OutDriftReason = FString::Printf(TEXT("窗口期内目标 %s 已完成搜查/结案 (SeqID %lld)"), *Proposal.TargetID.ToString(), Ev.EventSeqID);
			return true;
		}
	}
	return false;
}

FCWCognitiveVerdict UCWNPCStrategyService::ProcessProposalResponse(
	ACWNPCCharacter* NPC,
	const FGuid& ReqId,
	uint32 CapturedEpoch,
	int64 CapturedSeqID,
	const FCWCognitiveSnapshot& Snapshot,
	bool bHttpOk,
	int32 ElapsedMs,
	const FString& RawJson,
	int32 RetryCount,
	bool bAllowFallbackOrRetry)
{
	FCWCognitiveVerdict Verdict;
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	const double NowTime = World ? World->GetTimeSeconds() : FPlatformTime::Seconds();

	if (!NPC || !GM || !GM->WorldState || !GM->WorldSimulation)
	{
		Verdict.bApproved = false;
		Verdict.RejectReason = ECWCognitiveRejectReason::HardGateTargetInvalid;
		Verdict.RejectDetail = TEXT("NPC 或 WorldState 无效");
		return Verdict;
	}

	UCWNPCCognitiveComponent* Cog = NPC->GetCognitiveComponent();
	if (!Cog)
	{
		Verdict.bApproved = false;
		Verdict.RejectReason = ECWCognitiveRejectReason::HardGateTargetInvalid;
		Verdict.RejectDetail = TEXT("NPC 缺少 CognitiveComponent");
		return Verdict;
	}

	// 网络/超时仅计入熔断器，绝不与门禁拒绝混淆
	if (!bHttpOk || RawJson.IsEmpty())
	{
		RecordLLMFailure(NowTime);
		Verdict.bApproved = false;
		Verdict.RejectReason = ECWCognitiveRejectReason::TimeoutFallback;
		Verdict.RejectDetail = TEXT("HTTP 超时或网络失败 -> 降级确定性策略");
		EmitTelemetryRecord(NPC->NPCID, CapturedEpoch, ElapsedMs, ECWCognitiveGoal::MaintainRoutine, NAME_None,
			ECWCognitiveRejectReason::TimeoutFallback, RawJson, Verdict.RejectDetail);

		if (bAllowFallbackOrRetry)
		{
			const FCWCognitiveProposal FallbackProp = EvaluateDeterministicUtilityPlan(Snapshot);
			const FCWCognitiveVerdict FallbackVerdict = UCWActionValidator::ValidateCognitiveProposal(
				GM->WorldState, Snapshot, CWNPCStrategyDetail::ProposalToJsonString(FallbackProp), &FallbackProp);
			if (FallbackVerdict.bApproved)
			{
				CommitApprovedVerdict(NPC, FallbackVerdict);
			}
			Cog->LastPlanCompletedWorldTime = NowTime;
		}
		return Verdict;
	}

	// Step 1 (D1): Epoch 检验
	if (NPC->IsDead() || Cog->GetCognitiveEpochUnsigned() != CapturedEpoch)
	{
		Verdict.bApproved = false;
		Verdict.RejectReason = ECWCognitiveRejectReason::StaleEpochDropped;
		Verdict.RejectDetail = FString::Printf(TEXT("STALE_EPOCH_DROPPED: Captured=%u Current=%u Dead=%d"),
			CapturedEpoch, Cog->GetCognitiveEpochUnsigned(), NPC->IsDead() ? 1 : 0);
		EmitTelemetryRecord(NPC->NPCID, CapturedEpoch, ElapsedMs, ECWCognitiveGoal::MaintainRoutine, NAME_None,
			ECWCognitiveRejectReason::StaleEpochDropped, RawJson, Verdict.RejectDetail);
		return Verdict;
	}

	// Parse Schema
	FCWCognitiveProposal ParsedProposal;
	FString ParseErr;
	if (!UCWActionValidator::ParseCognitiveProposalJson(RawJson, ParsedProposal, ParseErr))
	{
		RecordLLMFailure(NowTime);
		Verdict.bApproved = false;
		Verdict.RejectReason = ECWCognitiveRejectReason::SchemaInvalid;
		Verdict.RejectDetail = ParseErr;
		EmitTelemetryRecord(NPC->NPCID, CapturedEpoch, ElapsedMs, ECWCognitiveGoal::MaintainRoutine, NAME_None,
			ECWCognitiveRejectReason::SchemaInvalid, RawJson, Verdict.RejectDetail);
		if (bAllowFallbackOrRetry)
		{
			const FCWCognitiveProposal FallbackProp = EvaluateDeterministicUtilityPlan(Snapshot);
			const FCWCognitiveVerdict FallbackVerdict = UCWActionValidator::ValidateCognitiveProposal(
				GM->WorldState, Snapshot, CWNPCStrategyDetail::ProposalToJsonString(FallbackProp), &FallbackProp);
			if (FallbackVerdict.bApproved)
			{
				CommitApprovedVerdict(NPC, FallbackVerdict);
			}
			Cog->LastPlanCompletedWorldTime = NowTime;
		}
		return Verdict;
	}

	// Step 2 (D1): SeqID 窗口增量漂移校验
	FString DriftReason;
	if (CheckWorldDriftInvalidation(GM->WorldState, ParsedProposal, CapturedSeqID, DriftReason))
	{
		Verdict.bApproved = false;
		Verdict.RejectReason = ECWCognitiveRejectReason::StaleWorldDrift;
		Verdict.RejectDetail = DriftReason;
		Verdict.Proposal = ParsedProposal;
		EmitTelemetryRecord(NPC->NPCID, CapturedEpoch, ElapsedMs, ParsedProposal.Goal, ParsedProposal.TargetID,
			ECWCognitiveRejectReason::StaleWorldDrift, RawJson, DriftReason);
		return Verdict;
	}

	// Step 3 (D2/D3/D4): 物理真值 + 值级认识论锚定 + HTN 可映射性 + 台词净化门禁
	RecordLLMSuccess();
	Verdict = UCWActionValidator::ValidateCognitiveProposal(GM->WorldState, Snapshot, RawJson, &ParsedProposal);
	if (!Verdict.bApproved)
	{
		// 门禁拒绝仅累加纠错计数（>=3 时惩罚 NPC 冷却，绝不触发网络熔断器）
		int32& RejectCount = PerNPCCorrectionRejects.FindOrAdd(NPC->NPCID);
		++RejectCount;

		EmitTelemetryRecord(NPC->NPCID, CapturedEpoch, ElapsedMs, Verdict.Proposal.Goal, Verdict.Proposal.TargetID,
			Verdict.RejectReason, RawJson, Verdict.RejectDetail);

		if (bAllowFallbackOrRetry)
		{
			const bool bCanRetryLive = (RetryCount < CWNPCStrategyDetail::MaxCorrectionRetries) &&
				GetCognitiveMode() == ECWCognitiveMode::LiveLLM &&
				!IsCircuitOpenForNewRequests(NowTime) &&
				GetCombinedSessionLLMCalls() < GetSessionSoftBudgetCap(World) &&
				InFlightRequestMeta.Num() < CWNPCStrategyDetail::MaxInFlightConcurrent &&
				GM->SemanticProvider && GM->SemanticProvider->HasConfiguredApiKey();

			if (bCanRetryLive)
			{
				const FString Hint = FString::Printf(TEXT("[%s] %s"),
					*UCWNPCCognitiveComponent::RejectReasonToCode(Verdict.RejectReason),
					*Verdict.RejectDetail);
				LaunchAsyncStrategyRequest(NPC, Cog, Snapshot, Snapshot.TriggerReason, RetryCount + 1, Hint);
				return Verdict;
			}

			const FCWCognitiveProposal FallbackProp = EvaluateDeterministicUtilityPlan(Snapshot);
			const FCWCognitiveVerdict FallbackVerdict = UCWActionValidator::ValidateCognitiveProposal(
				GM->WorldState, Snapshot, CWNPCStrategyDetail::ProposalToJsonString(FallbackProp), &FallbackProp);
			if (FallbackVerdict.bApproved)
			{
				CommitApprovedVerdict(NPC, FallbackVerdict);
			}
			Cog->LastPlanCompletedWorldTime = NowTime;
		}
		return Verdict;
	}

	// 校验完全通过 -> 原子提交
	PerNPCCorrectionRejects.Add(NPC->NPCID, 0);
	CommitApprovedVerdict(NPC, Verdict);
	Cog->LastPlanCompletedWorldTime = NowTime;

	EmitTelemetryRecord(
		NPC->NPCID, CapturedEpoch, ElapsedMs,
		Verdict.Proposal.Goal, Verdict.Proposal.TargetID,
		Verdict.bTextSanitizedFallback ? ECWCognitiveRejectReason::SanitizerFallback : ECWCognitiveRejectReason::Approved,
		RawJson,
		FString::Printf(TEXT("APPROVED: %s -> %s (Rumor=%s Boosts=%d)"),
			*UCWNPCCognitiveComponent::GoalToString(Verdict.Proposal.Goal),
			*Verdict.Proposal.TargetID.ToString(),
			*CWNPCStrategyDetail::RumorStrategyToString(Verdict.Proposal.RumorStrategy),
			Verdict.Proposal.MotiveBoosts.Num()));

	return Verdict;
}

void UCWNPCStrategyService::CommitApprovedVerdict(ACWNPCCharacter* NPC, const FCWCognitiveVerdict& Verdict)
{
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	UCWNPCCognitiveComponent* Cog = NPC ? NPC->GetCognitiveComponent() : nullptr;
	if (!NPC || !Cog || !GM || !GM->WorldSimulation || !GM->WorldState)
	{
		return;
	}

	const FCWCognitiveProposal& P = Verdict.Proposal;
	const double NowTime = World->GetTimeSeconds();
	const int32 NewPriority = UCWNPCCognitiveComponent::GetGoalPriority(P.Goal);
	const bool bCanSwitchPlan = (NowTime >= Cog->CommitmentUntilWorldTime) ||
		(NewPriority > Cog->ActiveGoalPriority + CWNPCStrategyDetail::HysteresisMargin);

	// 1. 原子写入局部认知与关系偏移
	bSuppressEventReentrancy = true;
	for (const FCWBeliefUpdateProposal& BU : P.BeliefUpdates)
	{
		GM->WorldSimulation->SetIsolatedNPCBelief(
			NPC->NPCID, BU.Key, BU.Value, BU.Confidence,
			ECWBeliefSource::PhysicalInspection, NPC->NPCID);
		if (UCWNPCMemoryComponent* MemComp = NPC->GetMemoryComponent())
		{
			FCWNPCMemoryRecord StratRec;
			StratRec.MemoryID = FName(*FString::Printf(TEXT("Mem_Strat_%s_%s"),
				*NPC->NPCID.ToString(), *BU.Key.ToString()));
			StratRec.Tier = ECWNPCMemoryTier::Episodic;
			StratRec.Predicate.Op = ECWPredicateOp::NPCBeliefMatches;
			StratRec.Predicate.SubjectID = NPC->NPCID;
			StratRec.Predicate.TagOrKey = BU.Key;
			StratRec.Predicate.ExpectedValue = BU.Value;
			StratRec.Summary = BU.Value;
			StratRec.Confidence = BU.Confidence;
			StratRec.InitialSalience = 0.7f;
			StratRec.Source = ECWBeliefSource::PhysicalInspection;
			StratRec.SourceActorID = NPC->NPCID;
			MemComp->RecordEpisodicMemory(StratRec, GM->WorldSimulation);
		}
	}
	for (const FCWRelationDeltaProposal& RD : P.RelationDeltas)
	{
		GM->WorldSimulation->ModifyRelation(NPC->NPCID, RD.TargetID, RD.Delta, false);
	}
	bSuppressEventReentrancy = false;

	// 2. Pipeline B 社会策略状态同步 (RumorPolicy / DealTerms / HTN MotiveBoosts)
	Cog->ActiveRumorStrategy = P.RumorStrategy;
	if (!P.DealProposalTerms.IsEmpty())
	{
		Cog->ActiveDealTerms = P.DealProposalTerms;
	}
	if (P.MotiveBoosts.Num() > 0)
	{
		if (UCWNPCPlannerComponent* Planner = NPC->GetPlannerComponent())
		{
			Planner->ApplyStrategyMotiveBoosts(P.MotiveBoosts, true);
		}
	}

	// 3. 缓存预烘焙台词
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

	if (!EffectiveBark.IsEmpty())
	{
		AI->EmitBark(FText::FromString(EffectiveBark));
	}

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
		else if (const UCWSpatialRegistrySubsystem* Spatial = UCWSpatialRegistrySubsystem::Get(this))
		{
			if (const ACWInteractableActor* Prop = Spatial->FindInteractableByID(P.TargetID))
			{
				DestLoc = Prop->GetActorLocation();
			}
		}
		Cog->SetTwoBeatStage(ECWTwoBeatStage::Beat1Staging);
		AI->StartTwoBeatAction(ECWTwoBeatActionType::InspectTarget, P.TargetID, DestLoc, 1.0f);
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
	else if (P.Goal == ECWCognitiveGoal::LockOrGuardZone)
	{
		AI->ReleaseActiveSmartObjectSlot();
		FCWAIPackage GuardPkg;
		GuardPkg.PackageName = FName(*FString::Printf(TEXT("Cog_GuardZone_%s"), *NPC->NPCID.ToString()));
		GuardPkg.PackageType = ECWAIPackageType::GuardZone;
		GuardPkg.Priority = 78;
		GuardPkg.TargetZoneID = P.TargetID;
		GuardPkg.TargetEntityID = P.TargetID;
		GuardPkg.AnchorLocation = NPC->GetActorLocation();
		if (const UCWContentRegistrySubsystem* Registry = UCWContentRegistrySubsystem::Get())
		{
			if (const FCWContentZoneSpec* ZoneSpec = Registry->FindZoneSpec(P.TargetID))
			{
				GuardPkg.AnchorLocation = ZoneSpec->Center;
			}
		}
		AI->EnqueueDynamicPackage(GuardPkg);
		Cog->SetTwoBeatStage(ECWTwoBeatStage::Beat2Resolving);
	}
	else if (P.Goal == ECWCognitiveGoal::MaintainRoutine)
	{
		Cog->SetTwoBeatStage(ECWTwoBeatStage::Idle);
	}
}

void UCWNPCStrategyService::RecordLLMSuccess()
{
	ConsecutiveFailures = 0;
	CircuitState = ECWCircuitBreakerState::Closed;
}

void UCWNPCStrategyService::RecordLLMFailure(double NowTime)
{
	++ConsecutiveFailures;
	if (CircuitState == ECWCircuitBreakerState::HalfOpen || ConsecutiveFailures >= CWNPCStrategyDetail::CircuitFailureThreshold)
	{
		CircuitState = ECWCircuitBreakerState::Open;
		CircuitOpenedWorldTime = NowTime;
		UE_LOG(LogCW, Warning, TEXT("[StrategyBreaker] 连续 %d 次网络/Schema 失败，熔断器开启 (Open 60s)，切换确定性策略兜底。"), ConsecutiveFailures);
	}
}

bool UCWNPCStrategyService::IsCircuitOpenForNewRequests(double NowTime)
{
	if (CircuitState == ECWCircuitBreakerState::Open)
	{
		if ((NowTime - CircuitOpenedWorldTime) >= CWNPCStrategyDetail::CircuitOpenCooldownSeconds)
		{
			CircuitState = ECWCircuitBreakerState::HalfOpen;
			return false;
		}
		return true;
	}
	return false;
}

void UCWNPCStrategyService::EmitTelemetryRecord(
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

FCWCognitiveProposal UCWNPCStrategyService::EvaluateDeterministicUtilityPlan(const FCWCognitiveSnapshot& Snapshot)
{
	FCWCognitiveProposal Out;
	Out.Goal = ECWCognitiveGoal::MaintainRoutine;
	Out.TargetID = FName(TEXT("None"));
	Out.EvidenceTag = Snapshot.LocalBeliefs.Num() > 0 ? Snapshot.LocalBeliefs[0].Key : FName(TEXT("None"));
	Out.RumorStrategy = ECWRumorStrategy::None;

	const bool bIsAuthority = Snapshot.Capabilities.Contains(TEXT("Authority")) || Snapshot.Capabilities.Contains(TEXT("EnforceLaw"));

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

	for (const FCWBeliefEntry& B : Snapshot.LocalBeliefs)
	{
		const FString KeyStr = B.Key.ToString();
		if (bIsAuthority && Snapshot.AllowedGoals.Contains(ECWCognitiveGoal::InspectTarget))
		{
			FName MatchedTarget = NAME_None;
			for (const FName& Cand : Snapshot.AllowedTargets)
			{
				const FString CandStr = Cand.ToString();
				if (!CandStr.StartsWith(TEXT("NPC_"))) { continue; }
				FString ShortName = CandStr;
				const int32 LastUnderscore = CandStr.Find(TEXT("_"), ESearchCase::IgnoreCase, ESearchDir::FromEnd);
				if (LastUnderscore != INDEX_NONE) { ShortName = CandStr.Mid(LastUnderscore + 1); }
				if ((!ShortName.IsEmpty() && KeyStr.Contains(ShortName)) ||
					((KeyStr.Contains(TEXT("Contraband")) || KeyStr.Contains(TEXT("Planted"))) &&
					 UCWCausalOntologyLibrary::HasNPCCapability(Cand, ECWNPCCapability::HostileRival)))
				{
					MatchedTarget = Cand;
					break;
				}
			}
			if (!MatchedTarget.IsNone())
			{
				Out.Goal = ECWCognitiveGoal::InspectTarget;
				Out.TargetID = MatchedTarget;
				Out.EvidenceTag = B.Key;
				Out.BarkLine = TEXT("且慢！让我亲自搜查嫌疑人的随身物品！");
				Out.GreetingBrief = TEXT("我正准备彻查此事，若有实证尽管呈上。");
				return Out;
			}
		}
		if (!bIsAuthority && B.Source == ECWBeliefSource::DirectWitness &&
			Snapshot.AllowedGoals.Contains(ECWCognitiveGoal::ReportToAuthority))
		{
			FName AuthorityTarget = NAME_None;
			for (const FName& Cand : Snapshot.AllowedTargets)
			{
				if (UCWCausalOntologyLibrary::HasNPCCapability(Cand, ECWNPCCapability::EnforceLaw))
				{
					AuthorityTarget = Cand;
					break;
				}
			}
			if (!AuthorityTarget.IsNone())
			{
				Out.Goal = ECWCognitiveGoal::ReportToAuthority;
				Out.TargetID = AuthorityTarget;
				Out.EvidenceTag = B.Key;
				Out.BarkLine = TEXT("不好！这事得立刻禀报执法官大人！");
				Out.GreetingBrief = TEXT("我亲眼撞见了异动，正要去向执法官禀报。");
				return Out;
			}
		}
	}

	Out.BarkLine = ResolveFallbackReactionLine(Snapshot.NPCID, Out.Goal, Out.TargetID);
	Out.GreetingBrief = TEXT("封锁期间各司其职，无事莫要阻拦查案。");
	return Out;
}

FString UCWNPCStrategyService::ResolveFallbackReactionLine(FName NPCID, ECWCognitiveGoal Goal, FName TargetID)
{
	if (Goal == ECWCognitiveGoal::InspectTarget) { return TEXT("先别急着下结论，我亲自过去查验清楚。"); }
	if (Goal == ECWCognitiveGoal::ConfrontNPC) { return TEXT("站住！把刚才查出的破绽当面说清楚！"); }
	if (Goal == ECWCognitiveGoal::ReportToAuthority) { return TEXT("事关重大，必须马上禀告执法官大人！"); }
	if (Goal == ECWCognitiveGoal::EngageHostile) { return TEXT("大胆狂徒！今日定要将你就地正法！"); }
	if (Goal == ECWCognitiveGoal::RevokeTrustAndAlert) { return TEXT("你的说辞破绽百出，别想再糊弄过去！"); }
	if (UCWCausalOntologyLibrary::HasNPCCapability(NPCID, ECWNPCCapability::EnforceLaw)) { return TEXT("封锁令尚未解除，任何人不得擅离。"); }
	if (UCWCausalOntologyLibrary::HasNPCCapability(NPCID, ECWNPCCapability::AnalyzeSubstance)) { return TEXT("若非急症或药理化验，莫要打扰我配药。"); }
	if (UCWCausalOntologyLibrary::HasNPCCapability(NPCID, ECWNPCCapability::BlackmailTarget)) { return TEXT("但愿风波早些平息，莫再牵连无辜……"); }
	return TEXT("天色阴沉，山道雾气还没散呢。");
}
