// Copyright TheCovertWeb Project. All Rights Reserved.

#include "Simulation/Quest/CWPreemptiveFactTracker.h"
#include "Simulation/CWWorldSimulation.h"
#include "Core/CWLog.h"

UCWPreemptiveFactTracker::UCWPreemptiveFactTracker()
{
}

FCWSemanticEntry UCWPreemptiveFactTracker::SynthesizeFact(
	FName FactID,
	const FText& DisplayName,
	const FGameplayTag& CategoryTag,
	FName SubjectID,
	const FGameplayTag& ActionTag,
	FName ObjectID,
	const FGameplayTag& StateOrAuthTag,
	int32 LeveragePower)
{
	FCWSemanticEntry Fact;
	Fact.EntryID = FactID;
	Fact.DisplayName = DisplayName;
	Fact.PayloadType = ECWPayloadType::WorldFact;
	Fact.PayloadForm = ECWPayloadForm::EventFact;
	Fact.AuthenticityTag = ECWAuthenticityTag::Authentic;
	Fact.StackCount = 1;
	Fact.LeveragePower = LeveragePower;

	Fact.AtomicTuple.CategoryTag = CategoryTag;
	Fact.AtomicTuple.SubjectEntityID = SubjectID;
	Fact.AtomicTuple.ActionOrEffectTag = ActionTag;
	Fact.AtomicTuple.ObjectEntityID = ObjectID;
	Fact.AtomicTuple.StateOrAuthTag = StateOrAuthTag;

	return Fact;
}

FCWSemanticEntry UCWPreemptiveFactTracker::CaptureTheftFact(
	UCWWorldSimulation* WorldSimulation,
	FName ItemID,
	FName OriginalOwnerID)
{
	const FString FactNameStr = FString::Printf(TEXT("窃取了%s的财物"), *OriginalOwnerID.ToString());
	const FName FactID = FName(*FString::Printf(TEXT("Fact_Theft_%s_%s"), *OriginalOwnerID.ToString(), *ItemID.ToString()));

	FCWSemanticEntry TheftFact = SynthesizeFact(
		FactID,
		FText::FromString(FactNameStr),
		FGameplayTag::RequestGameplayTag(FName(TEXT("Cat.Fact.Crime")), false),
		FName(TEXT("Player")),
		FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Crime.Theft")), false),
		OriginalOwnerID,
		FGameplayTag::RequestGameplayTag(FName(TEXT("Mod.Illicit")), false),
		20
	);

	if (WorldSimulation)
	{
		WorldSimulation->AddGlobalFact(TheftFact);
		UE_LOG(LogCW, Log, TEXT("[PreemptiveFactTracker] 单写者已捕获并注册盗窃事实: %s (受害者: %s)"),
			*FactID.ToString(), *OriginalOwnerID.ToString());
	}

	return TheftFact;
}

FCWSemanticEntry UCWPreemptiveFactTracker::CaptureEliminationFact(
	UCWWorldSimulation* WorldSimulation,
	FName TargetEntityID,
	const FText& TargetName)
{
	const FString FactNameStr = FString::Printf(TEXT("消灭了目标: %s"), *TargetName.ToString());
	const FName FactID = FName(*FString::Printf(TEXT("Fact_Eliminated_%s"), *TargetEntityID.ToString()));

	FCWSemanticEntry ElimFact = SynthesizeFact(
		FactID,
		FText::FromString(FactNameStr),
		FGameplayTag::RequestGameplayTag(FName(TEXT("Cat.Fact.Combat")), false),
		FName(TEXT("Player")),
		FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Combat.Eliminated")), false),
		TargetEntityID,
		FGameplayTag::RequestGameplayTag(FName(TEXT("Mod.Verified")), false),
		35
	);

	if (WorldSimulation)
	{
		WorldSimulation->AddGlobalFact(ElimFact);
		UE_LOG(LogCW, Log, TEXT("[PreemptiveFactTracker] 单写者已捕获并注册击杀事实: %s"), *FactID.ToString());
	}

	return ElimFact;
}

FCWSemanticEntry UCWPreemptiveFactTracker::CaptureBreakInFact(
	UCWWorldSimulation* WorldSimulation,
	FName ContainerID,
	const FText& ContainerName)
{
	const FString FactNameStr = FString::Printf(TEXT("成功破解并开启了%s"), *ContainerName.ToString());
	const FName FactID = FName(*FString::Printf(TEXT("Fact_Unlocked_%s"), *ContainerID.ToString()));

	FCWSemanticEntry BreakInFact = SynthesizeFact(
		FactID,
		FText::FromString(FactNameStr),
		FGameplayTag::RequestGameplayTag(FName(TEXT("Cat.Fact.Stealth")), false),
		FName(TEXT("Player")),
		FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Stealth.Unlocked")), false),
		ContainerID,
		FGameplayTag::RequestGameplayTag(FName(TEXT("Mod.Verified")), false),
		25
	);

	if (WorldSimulation)
	{
		WorldSimulation->AddGlobalFact(BreakInFact);
		UE_LOG(LogCW, Log, TEXT("[PreemptiveFactTracker] 单写者已捕获并注册潜入破解事实: %s"), *FactID.ToString());
	}

	return BreakInFact;
}
