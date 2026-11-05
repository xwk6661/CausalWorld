// Copyright AIWorld Project. All Rights Reserved.

#include "DeclarativeQuestSubsystem.h"
#include "Simulation/WorldSimulation.h"
#include "Simulation/WorldState.h"
#include "AIWorldLog.h"

UDeclarativeQuestSubsystem::UDeclarativeQuestSubsystem()
{
	CurrentStage = 0;
}

void UDeclarativeQuestSubsystem::Initialize(UWorldSimulation* InWorldSimulation)
{
	WorldSimulation = InWorldSimulation;
}

void UDeclarativeQuestSubsystem::RegisterNode(const FQuestCandidateNode& Node)
{
	RegisteredNodes.Add(Node.NodeID, Node);
	NodeStates.Add(Node.NodeID, EQuestNodeState::Inactive);
	LinearNodeOrder.AddUnique(Node.NodeID);
}

TArray<FQuestCandidateNode> UDeclarativeQuestSubsystem::GetNodesForNPC(FName NPCID) const
{
	TArray<FQuestCandidateNode> OutNodes;
	for (const auto& Pair : RegisteredNodes)
	{
		const FQuestCandidateNode& Node = Pair.Value;
		if (Node.TargetNPCID == NPCID || Node.TargetNPCID == FName(TEXT("Any")) || Node.TargetNPCID == NAME_None)
		{
			if (Node.ValidStageRange.Contains(CurrentStage))
			{
				OutNodes.Add(Node);
			}
		}
	}
	return OutNodes;
}

TArray<FQuestCandidateNode> UDeclarativeQuestSubsystem::GetIntermediateNodes(FName StartNodeID, FName TargetNodeID) const
{
	TArray<FQuestCandidateNode> Intermediate;
	int32 StartIdx = LinearNodeOrder.IndexOfByKey(StartNodeID);
	int32 TargetIdx = LinearNodeOrder.IndexOfByKey(TargetNodeID);

	if (StartIdx != INDEX_NONE && TargetIdx != INDEX_NONE && TargetIdx > StartIdx)
	{
		for (int32 i = StartIdx + 1; i < TargetIdx; ++i)
		{
			FName IntermediateID = LinearNodeOrder[i];
			if (const FQuestCandidateNode* NodePtr = RegisteredNodes.Find(IntermediateID))
			{
				Intermediate.Add(*NodePtr);
			}
		}
	}
	return Intermediate;
}

bool UDeclarativeQuestSubsystem::ExecutePreemptiveJump(FName TargetNodeID, const FRouterOutput& AIOut)
{
	const FQuestCandidateNode* TargetNode = RegisteredNodes.Find(TargetNodeID);
	if (!TargetNode)
	{
		UE_LOG(LogAIWorld, Error, TEXT("ExecutePreemptiveJump: TargetNode %s not registered!"), *TargetNodeID.ToString());
		return false;
	}

	TArray<FQuestCandidateNode> IntermediateNodes = GetIntermediateNodes(CurrentActiveNodeID, TargetNodeID);

	// 1. Scan for Forbidden nodes (narrative crisis cannot be skipped)
	for (const FQuestCandidateNode& Node : IntermediateNodes)
	{
		if (Node.JumpablePolicy == EJumpablePolicy::Forbidden)
		{
			CurrentActiveNodeID = Node.NodeID;
			NodeStates.Add(Node.NodeID, EQuestNodeState::Active);
			UE_LOG(LogAIWorld, Warning, TEXT("Preemptive jump halted by Forbidden Narrative Anchor: %s"), *Node.NodeID.ToString());
			return false;
		}
	}

	// 2. Arbitrate intermediate skipped nodes
	for (const FQuestCandidateNode& Node : IntermediateNodes)
	{
		if (Node.JumpablePolicy == EJumpablePolicy::Full)
		{
			// Clean skip
			NodeStates.Add(Node.NodeID, EQuestNodeState::Skipped_Resolved);
			UE_LOG(LogAIWorld, Log, TEXT("Intermediate node auto-skipped: %s"), *Node.NodeID.ToString());

			// P1-6: Automatically mutate world facts upon skipping to avoid dangling causal dependencies
			for (const FSemanticEntry& Fact : Node.OnSkippedDefaultStateMutation)
			{
				if (WorldSimulation.IsValid())
				{
					WorldSimulation->AddGlobalFact(Fact);
					UE_LOG(LogAIWorld, Log, TEXT("[QuestJump] Injected default state mutation fact: %s (%s)"),
						*Fact.EntryID.ToString(), *Fact.DisplayName.ToString());
				}
			}
		}
		else if (Node.JumpablePolicy == EJumpablePolicy::Partial)
		{
			// Preserve narrative anchor and catchup
			NodeStates.Add(Node.NodeID, EQuestNodeState::Active_PendingNarrativeCatchup);
			if (!Node.AnchorRewriteDialogueID.IsNone())
			{
				OverriddenDialogues.Add(Node.NodeID, Node.AnchorRewriteDialogueID);
			}
			UE_LOG(LogAIWorld, Log, TEXT("Intermediate node converted to narrative catchup: %s"), *Node.NodeID.ToString());
		}
	}

	// 3. Activate target node
	CurrentActiveNodeID = TargetNodeID;
	NodeStates.Add(TargetNodeID, EQuestNodeState::Active);
	UE_LOG(LogAIWorld, Log, TEXT("ExecutePreemptiveJump successfully transitioned to: %s"), *TargetNodeID.ToString());

	return true;
}

bool UDeclarativeQuestSubsystem::IsNodeSkipped(FName NodeID) const
{
	const EQuestNodeState* StatePtr = NodeStates.Find(NodeID);
	return StatePtr && *StatePtr == EQuestNodeState::Skipped_Resolved;
}

bool UDeclarativeQuestSubsystem::IsNodeActive(FName NodeID) const
{
	const EQuestNodeState* StatePtr = NodeStates.Find(NodeID);
	return StatePtr && (*StatePtr == EQuestNodeState::Active || *StatePtr == EQuestNodeState::Active_PendingNarrativeCatchup);
}
