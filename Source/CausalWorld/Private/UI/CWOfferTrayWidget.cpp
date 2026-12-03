// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWOfferTrayWidget.h"
#include "Character/CWNPCCharacter.h"
#include "Core/CWGameModeBase.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWCausalOntologyLibrary.h"
#include "EngineUtils.h"

UCWOfferTrayWidget::UCWOfferTrayWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UCWOfferTrayWidget::InitializeForNPC(ACWNPCCharacter* InNPC)
{
	TargetNPC = InNPC;
	SelectedIntent = ECWSocialIntent::PersuadeOrNegotiate;
	SelectedChipIDs.Empty();
	OptionalTargetID = FName(TEXT("None"));
	bAwaitingSemanticResponse = false;
	LatestControlledFeedback.Empty();
}

void UCWOfferTrayWidget::SelectIntent(ECWSocialIntent NewIntent)
{
	SelectedIntent = NewIntent;
}

bool UCWOfferTrayWidget::ToggleChip(FName ChipID)
{
	if (ChipID.IsNone())
	{
		return false;
	}

	if (SelectedChipIDs.Contains(ChipID))
	{
		SelectedChipIDs.Remove(ChipID);
		return true;
	}

	if (SelectedChipIDs.Num() >= 2)
	{
		return false;
	}

	SelectedChipIDs.Add(ChipID);
	return true;
}

void UCWOfferTrayWidget::SelectOptionalTarget(FName NewTargetID)
{
	OptionalTargetID = NewTargetID.IsNone() ? FName(TEXT("None")) : NewTargetID;
}

int32 UCWOfferTrayWidget::GetChipRelevanceScore(FName TargetNPCID, FName ChipID)
{
	return UCWCausalOntologyLibrary::EvaluateChipRelevanceForCapabilities(TargetNPCID, ChipID);
}

void UCWOfferTrayWidget::CollectCategorizedChips(
	const UCWWorldState* WS,
	FName TargetNPCID,
	TArray<FName>& OutItemChips,
	TArray<FName>& OutClueChips)
{
	OutItemChips.Reset();
	OutClueChips.Reset();
	if (!WS)
	{
		return;
	}

	auto IsMundaneConsumable = [](FName ItemID) -> bool
	{
		return ItemID == FName(TEXT("Item_Ration")) || ItemID == FName(TEXT("Item_Potion_Health"));
	};

	if (const FCWItemStackContainer* PlayerInv = WS->FindContainer(FName(TEXT("Player_Inventory"))))
	{
		for (const FCWItemStack& Stack : PlayerInv->Stacks)
		{
			if (Stack.Count > 0 && !IsMundaneConsumable(Stack.ItemID))
			{
				OutItemChips.AddUnique(Stack.ItemID);
			}
		}
	}

	for (const auto& FactPair : WS->GetGlobalFacts())
	{
		const FString FactStr = FactPair.Key.ToString();
		if (FactStr.StartsWith(TEXT("Item_")) || FactStr.StartsWith(TEXT("TopicFact_")))
		{
			continue;
		}
		OutClueChips.AddUnique(FactPair.Key);
	}

	if (WS->IsNPCBeliefTrue(FName(TEXT("Belief.Player.PoisonIsAconite"))))
	{
		OutClueChips.AddUnique(FName(TEXT("Belief.Player.PoisonIsAconite")));
	}
	if (WS->IsWorldTruthTrue(FName(TEXT("Truth.CipherBox.Destroyed"))))
	{
		OutClueChips.AddUnique(FName(TEXT("Truth.CipherBox.Destroyed")));
	}

	auto SortByRelevance = [TargetNPCID](const FName& A, const FName& B) -> bool
	{
		const int32 SA = GetChipRelevanceScore(TargetNPCID, A);
		const int32 SB = GetChipRelevanceScore(TargetNPCID, B);
		if (SA != SB)
		{
			return SA > SB;
		}
		return A.LexicalLess(B);
	};

	OutItemChips.Sort(SortByRelevance);
	OutClueChips.Sort(SortByRelevance);
}

TArray<FName> UCWOfferTrayWidget::GetAvailableChipIDs() const
{
	TArray<FName> Items;
	TArray<FName> Clues;
	const FName NPCID = TargetNPC.IsValid() ? TargetNPC->NPCID : NAME_None;
	CollectCategorizedChips(GetWorldState(), NPCID, Items, Clues);
	Items.Append(Clues);
	return Items;
}

TArray<FName> UCWOfferTrayWidget::GetAvailableTargetIDs() const
{
	TArray<FName> Targets;
	Targets.Add(FName(TEXT("None")));

	const FName CurNPCID = TargetNPC.IsValid() ? TargetNPC->NPCID : NAME_None;
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
		{
			if (ACWNPCCharacter* OtherNPC = *It)
			{
				if (!OtherNPC->bIsDead && !OtherNPC->NPCID.IsNone() && OtherNPC->NPCID != CurNPCID)
				{
					Targets.AddUnique(OtherNPC->NPCID);
				}
			}
		}
	}

	if (TargetNPC.IsValid() && TargetNPC->ActionRuleSet)
	{
		for (const FName& ValidT : TargetNPC->ActionRuleSet->ValidTargets)
		{
			if (!ValidT.IsNone() && ValidT != CurNPCID)
			{
				Targets.AddUnique(ValidT);
			}
		}
	}
	return Targets;
}

bool UCWOfferTrayWidget::SubmitOffer()
{
	ACWGameModeBase* GM = GetCWGameMode();
	ACWNPCCharacter* NPC = TargetNPC.Get();
	if (!GM || !GM->InteractionDispatcher || !NPC)
	{
		return false;
	}

	FCWSemanticQueryContext Ctx;
	Ctx.TargetNPCID = NPC->NPCID;
	Ctx.Intent = SelectedIntent;
	Ctx.SelectedChipIDs = SelectedChipIDs;
	Ctx.OptionalTargetID = OptionalTargetID;

	bAwaitingSemanticResponse = true;
	TWeakObjectPtr<UCWOfferTrayWidget> WeakThis(this);
	const FGuid ReqId = GM->InteractionDispatcher->SubmitOfferTrayAsync(
		GetWorld(),
		NPC,
		Ctx,
		[WeakThis](const FCWPostGateVerdict& Verdict, const FString& DialogueLine)
		{
			if (WeakThis.IsValid())
			{
				WeakThis->bAwaitingSemanticResponse = false;
				WeakThis->LatestControlledFeedback = DialogueLine;
				WeakThis->OnFeedbackReceived.Broadcast(Verdict, DialogueLine);
			}
		});

	return ReqId.IsValid();
}

void UCWOfferTrayWidget::CancelOffer()
{
	bAwaitingSemanticResponse = false;
	if (ACWGameModeBase* GM = GetCWGameMode())
	{
		if (GM->InteractionDispatcher)
		{
			GM->InteractionDispatcher->CancelPendingOfferTray(TargetNPC.Get());
		}
	}
}
