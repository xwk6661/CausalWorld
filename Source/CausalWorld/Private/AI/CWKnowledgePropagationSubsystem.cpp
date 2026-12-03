// Copyright CausalWorld Project. All Rights Reserved.

#include "AI/CWKnowledgePropagationSubsystem.h"
#include "AI/CWAIController.h"
#include "AI/CWCognitiveScheduler.h"
#include "AI/CWNPCAIDataAsset.h"
#include "Character/CWNPCCharacter.h"
#include "Character/CWNPCPerceptionComponent.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWLog.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWWorldSimulation.h"

void UCWKnowledgePropagationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	WitnessMemories.Reset();
}

void UCWKnowledgePropagationSubsystem::Deinitialize()
{
	if (BoundSimulation.IsValid())
	{
		BoundSimulation->OnWorldEventEmitted.RemoveDynamic(this, &UCWKnowledgePropagationSubsystem::HandleWorldEventEmitted);
		BoundSimulation.Reset();
	}
	WitnessMemories.Reset();
	Super::Deinitialize();
}

void UCWKnowledgePropagationSubsystem::OnWorldBeginPlay(UWorld& InWorld)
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

void UCWKnowledgePropagationSubsystem::BindToWorldSimulation(UCWWorldSimulation* Simulation)
{
	if (!Simulation || BoundSimulation.Get() == Simulation)
	{
		return;
	}
	if (BoundSimulation.IsValid())
	{
		BoundSimulation->OnWorldEventEmitted.RemoveDynamic(this, &UCWKnowledgePropagationSubsystem::HandleWorldEventEmitted);
	}
	BoundSimulation = Simulation;
	Simulation->OnWorldEventEmitted.AddUniqueDynamic(this, &UCWKnowledgePropagationSubsystem::HandleWorldEventEmitted);
}

bool UCWKnowledgePropagationSubsystem::IsPropagatableEventTag(const FGameplayTag& EventTag) const
{
	if (!EventTag.IsValid())
	{
		return false;
	}
	const FString TagStr = EventTag.ToString();
	return TagStr.StartsWith(TEXT("Act.Crime")) ||
		TagStr.StartsWith(TEXT("Act.Combat.Eliminated")) ||
		TagStr.StartsWith(TEXT("Act.Item.Planted"));
}

void UCWKnowledgePropagationSubsystem::ResolveDefaultBeliefForEvent(const FCWWorldEvent& Event, FName& OutBeliefKey, FString& OutBeliefValue) const
{
	const FString InstigatorStr = Event.InstigatorID.IsNone() ? TEXT("Unknown") : Event.InstigatorID.ToString();
	const FString CleanEventName = Event.EventTag.ToString().Replace(TEXT("."), TEXT("_"));
	OutBeliefKey = FName(*FString::Printf(TEXT("Belief.Witnessed.%s.%s"), *CleanEventName, *InstigatorStr));
	OutBeliefValue = TEXT("true");
}

FVector UCWKnowledgePropagationSubsystem::ResolveEventWorldLocation(const FCWWorldEvent& Event) const
{
	if (const ACWNPCCharacter* TargetNPC = FindNPCByID(Event.TargetID))
	{
		return TargetNPC->GetActorLocation();
	}
	if (Event.InstigatorID == FName(TEXT("Player")))
	{
		if (const UWorld* World = GetWorld())
		{
			if (const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0))
			{
				return PlayerPawn->GetActorLocation();
			}
		}
	}
	return FVector::ZeroVector;
}

ACWNPCCharacter* UCWKnowledgePropagationSubsystem::FindNPCByID(FName TargetNPCID) const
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
			if (!NPC->IsDead() && NPC->NPCID == TargetNPCID)
			{
				return NPC;
			}
		}
	}
	return nullptr;
}

bool UCWKnowledgePropagationSubsystem::IsAuthorityNPC(const ACWNPCCharacter* NPC)
{
	if (!NPC || NPC->IsDead())
	{
		return false;
	}
	static const FGameplayTag GuardFaction = FGameplayTag::RequestGameplayTag(FName(TEXT("Faction.Guard")), false);
	static const FGameplayTag AuthorityFaction = FGameplayTag::RequestGameplayTag(FName(TEXT("Faction.Authority")), false);
	static const FGameplayTag ClergyFaction = FGameplayTag::RequestGameplayTag(FName(TEXT("Faction.Clergy")), false);

	if (NPC->SpecialStats &&
		(NPC->SpecialStats->FactionTag == GuardFaction ||
		 NPC->SpecialStats->FactionTag == AuthorityFaction ||
		 NPC->SpecialStats->FactionTag == ClergyFaction))
	{
		return true;
	}
	const FString RoleStr = NPC->SpecialStats ? NPC->SpecialStats->RoleName.ToString() : FString();
	const FString IDStr = NPC->NPCID.ToString();
	return RoleStr.Contains(TEXT("Guard")) || RoleStr.Contains(TEXT("Inquisitor")) || RoleStr.Contains(TEXT("Authority")) ||
		IDStr.Contains(TEXT("Guard")) || IDStr.Contains(TEXT("Vael"));
}

ACWNPCCharacter* UCWKnowledgePropagationSubsystem::FindNearestAuthorityNPC(const FVector& NearLocation, FName ExcludeNPCID, FName PreferredID) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	if (!PreferredID.IsNone() && PreferredID != ExcludeNPCID)
	{
		if (ACWNPCCharacter* Preferred = FindNPCByID(PreferredID))
		{
			if (IsAuthorityNPC(Preferred))
			{
				return Preferred;
			}
		}
	}

	ACWNPCCharacter* Best = nullptr;
	float BestDistSq = FLT_MAX;
	for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
	{
		ACWNPCCharacter* Candidate = *It;
		if (!Candidate || Candidate->IsDead() || Candidate->NPCID == ExcludeNPCID)
		{
			continue;
		}
		if (!IsAuthorityNPC(Candidate))
		{
			continue;
		}
		const float DistSq = FVector::DistSquared2D(NearLocation, Candidate->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Candidate;
		}
	}
	return Best;
}

void UCWKnowledgePropagationSubsystem::HandleWorldEventEmitted(const FCWWorldEvent& EmittedEvent)
{
	if (!IsPropagatableEventTag(EmittedEvent.EventTag))
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector EventLoc = ResolveEventWorldLocation(EmittedEvent);
	if (EventLoc.IsNearlyZero())
	{
		return;
	}

	FName BeliefKey;
	FString BeliefVal;
	ResolveDefaultBeliefForEvent(EmittedEvent, BeliefKey, BeliefVal);

	// 扫描事件周边活体目击者（非事件主导人且处于视觉距离内的 NPC）
	for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
	{
		ACWNPCCharacter* Witness = *It;
		if (!Witness || Witness->IsDead() || Witness->NPCID == EmittedEvent.InstigatorID)
		{
			continue;
		}

		const float SightDist = Witness->AIDataAsset ? Witness->AIDataAsset->SightDistance : 950.0f;
		const float DistSq = FVector::DistSquared2D(Witness->GetActorLocation(), EventLoc);
		if (DistSq > SightDist * SightDist)
		{
			continue;
		}

		const bool bCanSee = !Witness->PerceptionComponent ||
			Witness->PerceptionComponent->CanSeeLocation(EventLoc, SightDist, 150.0f);
		if (!bCanSee)
		{
			continue;
		}

		if (IsAuthorityNPC(Witness))
		{
			// 权威人员直接目击：立即通过单写者更新局部认知并派发可疑侦察 + 唤醒认知调度器
			if (BoundSimulation.IsValid())
			{
				BoundSimulation->SetIsolatedNPCBelief(
					Witness->NPCID,
					BeliefKey,
					BeliefVal,
					1.0f,
					ECWBeliefSource::DirectWitness,
					EmittedEvent.InstigatorID);
			}
			if (UCWCognitiveScheduler* CogScheduler = World->GetSubsystem<UCWCognitiveScheduler>())
			{
				CogScheduler->RequestReplanForNPC(
					Witness,
					0.95f,
					FString::Printf(TEXT("DirectWitness:%s"), *EmittedEvent.EventTag.ToString()),
					false);
			}
			if (ACWAIController* AuthAI = Witness->GetCWAIController())
			{
				if (AuthAI->GetAlertLevel() == ECWAlertLevel::Normal)
				{
					AuthAI->TriggerSuspiciousInvestigation(EventLoc);
				}
			}
		}
		else
		{
			RecordWitnessedStimulus(
				Witness->NPCID,
				EmittedEvent.EventTag,
				EmittedEvent.InstigatorID,
				EmittedEvent.TargetID,
				EventLoc,
				BeliefKey,
				BeliefVal);
		}
	}
}

bool UCWKnowledgePropagationSubsystem::RecordWitnessedStimulus(
	FName WitnessNPCID,
	FGameplayTag EventTag,
	FName InstigatorID,
	FName TargetID,
	const FVector& EventLocation,
	FName BeliefKey,
	const FString& BeliefValue,
	FName ExplicitAuthorityNPCID)
{
	UWorld* World = GetWorld();
	ACWNPCCharacter* Witness = FindNPCByID(WitnessNPCID);
	if (!World || !Witness)
	{
		return false;
	}

	const float NowTime = World->GetTimeSeconds();

	// 去重：同证人对同类事件 15 秒内不重复生成举报包
	for (const FCWWitnessMemory& Existing : WitnessMemories)
	{
		if (Existing.WitnessNPCID == WitnessNPCID &&
			Existing.EventTag == EventTag &&
			(NowTime - Existing.WitnessedWorldTime) < 15.0f)
		{
			return false;
		}
	}

	FCWWitnessMemory& Mem = WitnessMemories.AddDefaulted_GetRef();
	Mem.WitnessNPCID = WitnessNPCID;
	Mem.EventTag = EventTag;
	Mem.InstigatorID = InstigatorID;
	Mem.TargetID = TargetID;
	Mem.EventLocation = EventLocation;
	Mem.WitnessedWorldTime = NowTime;
	Mem.SuggestedBeliefKey = BeliefKey;
	Mem.SuggestedBeliefValue = BeliefValue;

	ACWNPCCharacter* Authority = FindNearestAuthorityNPC(Witness->GetActorLocation(), WitnessNPCID, ExplicitAuthorityNPCID);
	if (!Authority)
	{
		return true;
	}

	if (ACWAIController* WitnessAI = Witness->GetCWAIController())
	{
		FCWAIPackage ReportPkg;
		ReportPkg.PackageName = FName(*FString::Printf(TEXT("Dynamic_Report_%s"), *EventTag.GetTagName().ToString()));
		ReportPkg.PackageType = ECWAIPackageType::ReportEvent;
		ReportPkg.Priority = 72;
		ReportPkg.MovementSpeed = 230.0f;
		ReportPkg.AcceptanceRadius = 175.0f;
		ReportPkg.AnchorLocation = EventLocation;
		ReportPkg.TargetEntityID = Authority->NPCID;
		ReportPkg.ReportBeliefKey = BeliefKey;
		ReportPkg.ReportBeliefValue = BeliefValue;
		ReportPkg.DirectiveExpiryWorldTime = NowTime + 25.0f;
		ReportPkg.InterruptPolicy = ECWPackageInterruptPolicy::LockUntilComplete;
		ReportPkg.ActivationBark = FText::Format(
			FText::FromString(TEXT("糟了！我得赶紧向{0}禀报刚才发生的异常……")),
			Authority->DisplayName);

		WitnessAI->EnqueueDynamicPackage(ReportPkg);
		Mem.bDispatchedReport = true;

		UE_LOG(LogCW, Display, TEXT("[KnowledgeBus] %s 目击事件 %s -> 正在步向 %s 通报 (Belief=%s)"),
			*WitnessNPCID.ToString(),
			*EventTag.ToString(),
			*Authority->NPCID.ToString(),
			*BeliefKey.ToString());
	}
	return true;
}

bool UCWKnowledgePropagationSubsystem::HasWitnessedEvent(FName WitnessNPCID, FGameplayTag EventTag) const
{
	for (const FCWWitnessMemory& Mem : WitnessMemories)
	{
		if (Mem.WitnessNPCID == WitnessNPCID && Mem.EventTag == EventTag)
		{
			return true;
		}
	}
	return false;
}
