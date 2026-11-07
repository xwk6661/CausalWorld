// Copyright CausalWorld Project. All Rights Reserved.

#include "DeclarativeQuestSubsystem.h"
#include "Simulation/WorldSimulation.h"
#include "Simulation/WorldState.h"
#include "Framework/CWLog.h"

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
		// 校验目标 NPC 匹配性（具体 ID、Any 或未指定）
		if (Node.TargetNPCID == NPCID || Node.TargetNPCID == FName(TEXT("Any")) || Node.TargetNPCID == NAME_None)
		{
			// 校验任务阶段跨度范围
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
	const int32 StartIdx = LinearNodeOrder.IndexOfByKey(StartNodeID);
	const int32 TargetIdx = LinearNodeOrder.IndexOfByKey(TargetNodeID);

	// 提取介于起点与目标点之间的所有中间节点
	if (StartIdx != INDEX_NONE && TargetIdx != INDEX_NONE && TargetIdx > StartIdx)
	{
		for (int32 i = StartIdx + 1; i < TargetIdx; ++i)
		{
			const FName IntermediateID = LinearNodeOrder[i];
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
		UE_LOG(LogCW, Error, TEXT("[QuestSubsystem] 抢占式跳步执行失败：目标节点 %s 未在图谱中注册！"), *TargetNodeID.ToString());
		return false;
	}

	// 1. 获取跃迁跨度中的所有中间节点
	TArray<FQuestCandidateNode> IntermediateNodes = GetIntermediateNodes(CurrentActiveNodeID, TargetNodeID);

	// 2. 叙事危机阻截扫描：若存在被标记为 Forbidden 的硬性剧情锚点，则严禁直接跳跃
	for (const FQuestCandidateNode& Node : IntermediateNodes)
	{
		if (Node.JumpablePolicy == EJumpablePolicy::Forbidden)
		{
			// 将当前活跃节点阻截并停驻在此不可跨越的危机节点
			CurrentActiveNodeID = Node.NodeID;
			NodeStates.Add(Node.NodeID, EQuestNodeState::Active);
			UE_LOG(LogCW, Warning, TEXT("[QuestSubsystem] 抢占式跳步被 Forbidden 剧情危机锚点拦截，强制收束至: %s"), *Node.NodeID.ToString());
			return false;
		}
	}

	// 3. 逐个仲裁跨越的中间节点
	for (const FQuestCandidateNode& Node : IntermediateNodes)
	{
		if (Node.JumpablePolicy == EJumpablePolicy::Full)
		{
			// 清洁全跳过：状态标记为 Skipped_Resolved
			NodeStates.Add(Node.NodeID, EQuestNodeState::Skipped_Resolved);
			UE_LOG(LogCW, Log, TEXT("[QuestSubsystem] 中间节点已被全量跳过: %s"), *Node.NodeID.ToString());

			// P1-6: 自动向单写者世界模拟器注入保底事实突变，防止因果悬空断链
			for (const FSemanticEntry& Fact : Node.OnSkippedDefaultStateMutation)
			{
				if (WorldSimulation.IsValid())
				{
					WorldSimulation->AddGlobalFact(Fact);
					UE_LOG(LogCW, Log, TEXT("[QuestSubsystem] 注入跳步保底世界事实: %s (%s)"),
						*Fact.EntryID.ToString(), *Fact.DisplayName.ToString());
				}
			}
		}
		else if (Node.JumpablePolicy == EJumpablePolicy::Partial)
		{
			// 部分跳过：保留叙事追赶补述锚点
			NodeStates.Add(Node.NodeID, EQuestNodeState::Active_PendingNarrativeCatchup);
			if (!Node.AnchorRewriteDialogueID.IsNone())
			{
				OverriddenDialogues.Add(Node.NodeID, Node.AnchorRewriteDialogueID);
			}
			UE_LOG(LogCW, Log, TEXT("[QuestSubsystem] 中间节点转化为叙事追赶状态: %s"), *Node.NodeID.ToString());
		}
	}

	// 4. 激活目标节点
	CurrentActiveNodeID = TargetNodeID;
	NodeStates.Add(TargetNodeID, EQuestNodeState::Active);
	UE_LOG(LogCW, Log, TEXT("[QuestSubsystem] 抢占式跳步执行成功，已直接跃迁激活目标节点: %s"), *TargetNodeID.ToString());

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
