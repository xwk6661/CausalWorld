// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWOfferTrayWidget.h"
#include "Character/CWNPCCharacter.h"
#include "Core/CWGameModeBase.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "Simulation/CWWorldState.h"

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

TArray<FName> UCWOfferTrayWidget::GetAvailableChipIDs() const
{
	TArray<FName> Chips;
	if (const UCWWorldState* WS = GetWorldState())
	{
		if (const FCWItemStackContainer* PlayerInv = WS->Containers.Find(FName(TEXT("Player_Inventory"))))
		{
			for (const FCWItemStack& Stack : PlayerInv->Stacks)
			{
				if (Stack.Count > 0)
				{
					Chips.AddUnique(Stack.ItemID);
				}
			}
		}

		for (const auto& FactPair : WS->GlobalFacts)
		{
			Chips.AddUnique(FactPair.Key);
		}

		if (WS->IsNPCBeliefTrue(FName(TEXT("Belief.Player.PoisonIsAconite"))))
		{
			Chips.AddUnique(FName(TEXT("Belief.Player.PoisonIsAconite")));
		}
		if (WS->IsWorldTruthTrue(FName(TEXT("Truth.CipherBox.Destroyed"))))
		{
			Chips.AddUnique(FName(TEXT("Truth.CipherBox.Destroyed")));
		}
	}
	return Chips;
}

TArray<FName> UCWOfferTrayWidget::GetAvailableTargetIDs() const
{
	TArray<FName> Targets;
	Targets.Add(FName(TEXT("None")));
	Targets.Add(FName(TEXT("NPC_InquisitorVael")));
	Targets.Add(FName(TEXT("NPC_AbbotCorvus")));
	Targets.Add(FName(TEXT("NPC_ApothecaryNera")));
	Targets.Add(FName(TEXT("NPC_CaravanMasterDorn")));
	Targets.Add(FName(TEXT("Zone_ApothecaryCellar")));
	Targets.Add(FName(TEXT("Gate_CellarVent")));
	Targets.Add(FName(TEXT("Gate_BellTowerSecret")));
	Targets.Add(FName(TEXT("Gate_StableExit")));
	Targets.Add(FName(TEXT("Item_LockpickSet")));

	if (TargetNPC.IsValid() && TargetNPC->ActionRuleSet)
	{
		for (const FName& ValidT : TargetNPC->ActionRuleSet->ValidTargets)
		{
			Targets.AddUnique(ValidT);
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
