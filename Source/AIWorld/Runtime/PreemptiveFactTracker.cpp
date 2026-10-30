// Copyright AIWorld Project. All Rights Reserved.

#include "PreemptiveFactTracker.h"
#include "SpecialStatsComponent.h"
#include "AIWorldLog.h"

UPreemptiveFactTracker::UPreemptiveFactTracker()
{
}

FSemanticEntry UPreemptiveFactTracker::SynthesizeFact(
	FName FactID,
	const FText& DisplayName,
	const FGameplayTag& CategoryTag,
	FName SubjectID,
	const FGameplayTag& ActionTag,
	FName ObjectID,
	const FGameplayTag& StateOrAuthTag,
	int32 LeveragePower)
{
	FSemanticEntry Fact;
	Fact.EntryID = FactID;
	Fact.DisplayName = DisplayName;
	Fact.PayloadType = EPayloadType::WorldFact;
	Fact.PayloadForm = EPayloadForm::EventFact;
	Fact.AuthenticityTag = EAuthenticityTag::Authentic;
	Fact.StackCount = 1;
	Fact.LeveragePower = LeveragePower;

	Fact.AtomicTuple.CategoryTag = CategoryTag;
	Fact.AtomicTuple.SubjectEntityID = SubjectID;
	Fact.AtomicTuple.ActionOrEffectTag = ActionTag;
	Fact.AtomicTuple.ObjectEntityID = ObjectID;
	Fact.AtomicTuple.StateOrAuthTag = StateOrAuthTag;

	return Fact;
}

FSemanticEntry UPreemptiveFactTracker::CaptureTheftFact(
	USpecialStatsComponent* PlayerStats,
	FName ItemID,
	FName OriginalOwnerID)
{
	const FString FactNameStr = FString::Printf(TEXT("窃取了%s的财物"), *OriginalOwnerID.ToString());
	const FName FactID = FName(*FString::Printf(TEXT("Fact_Theft_%s_%s"), *OriginalOwnerID.ToString(), *ItemID.ToString()));

	FSemanticEntry TheftFact = SynthesizeFact(
		FactID,
		FText::FromString(FactNameStr),
		FGameplayTag::RequestGameplayTag(FName(TEXT("Cat.Fact.Crime")), false),
		FName(TEXT("Player")),
		FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Crime.Theft")), false),
		OriginalOwnerID,
		FGameplayTag::RequestGameplayTag(FName(TEXT("Mod.Illicit")), false),
		20
	);

	if (PlayerStats)
	{
		PlayerStats->AddSemanticPayload(TheftFact);
		UE_LOG(LogAIWorld, Log, TEXT("[PreemptiveFactTracker] Captured theft fact: %s against %s"),
			*FactID.ToString(), *OriginalOwnerID.ToString());
	}

	return TheftFact;
}

FSemanticEntry UPreemptiveFactTracker::CaptureEliminationFact(
	USpecialStatsComponent* PlayerStats,
	FName TargetEntityID,
	const FText& TargetName)
{
	const FString FactNameStr = FString::Printf(TEXT("消灭了目标: %s"), *TargetName.ToString());
	const FName FactID = FName(*FString::Printf(TEXT("Fact_Eliminated_%s"), *TargetEntityID.ToString()));

	FSemanticEntry ElimFact = SynthesizeFact(
		FactID,
		FText::FromString(FactNameStr),
		FGameplayTag::RequestGameplayTag(FName(TEXT("Cat.Fact.Combat")), false),
		FName(TEXT("Player")),
		FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Combat.Eliminated")), false),
		TargetEntityID,
		FGameplayTag::RequestGameplayTag(FName(TEXT("Mod.Verified")), false),
		35
	);

	if (PlayerStats)
	{
		PlayerStats->AddSemanticPayload(ElimFact);
		UE_LOG(LogAIWorld, Log, TEXT("[PreemptiveFactTracker] Captured elimination fact: %s"), *FactID.ToString());
	}

	return ElimFact;
}

FSemanticEntry UPreemptiveFactTracker::CaptureBreakInFact(
	USpecialStatsComponent* PlayerStats,
	FName ContainerID,
	const FText& ContainerName)
{
	const FString FactNameStr = FString::Printf(TEXT("成功破解并开启了%s"), *ContainerName.ToString());
	const FName FactID = FName(*FString::Printf(TEXT("Fact_Unlocked_%s"), *ContainerID.ToString()));

	FSemanticEntry BreakInFact = SynthesizeFact(
		FactID,
		FText::FromString(FactNameStr),
		FGameplayTag::RequestGameplayTag(FName(TEXT("Cat.Fact.Stealth")), false),
		FName(TEXT("Player")),
		FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Stealth.Unlocked")), false),
		ContainerID,
		FGameplayTag::RequestGameplayTag(FName(TEXT("Mod.Verified")), false),
		25
	);

	if (PlayerStats)
	{
		PlayerStats->AddSemanticPayload(BreakInFact);
		UE_LOG(LogAIWorld, Log, TEXT("[PreemptiveFactTracker] Captured break-in fact: %s"), *FactID.ToString());
	}

	return BreakInFact;
}
