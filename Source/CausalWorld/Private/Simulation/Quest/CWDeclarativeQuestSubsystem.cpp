// Copyright CausalWorld Project. All Rights Reserved.

#include "Simulation/Quest/CWDeclarativeQuestSubsystem.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
#include "Core/CWLog.h"

UCWDeclarativeQuestSubsystem::UCWDeclarativeQuestSubsystem()
{
	CurrentStage = 0;
}

void UCWDeclarativeQuestSubsystem::Initialize(UCWWorldSimulation* InWorldSimulation)
{
	WorldSimulation = InWorldSimulation;
}

void UCWDeclarativeQuestSubsystem::RegisterNode(const FCWQuestCandidateNode& Node)
{
	RegisteredNodes.Add(Node.NodeID, Node);
	NodeStates.Add(Node.NodeID, ECWQuestNodeState::Inactive);
	LinearNodeOrder.AddUnique(Node.NodeID);
}

TArray<FCWQuestCandidateNode> UCWDeclarativeQuestSubsystem::GetNodesForNPC(FName NPCID) const
{
	TArray<FCWQuestCandidateNode> OutNodes;
	for (const auto& Pair : RegisteredNodes)
	{
		const FCWQuestCandidateNode& Node = Pair.Value;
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

TArray<FCWQuestCandidateNode> UCWDeclarativeQuestSubsystem::GetIntermediateNodes(FName StartNodeID, FName TargetNodeID) const
{
	TArray<FCWQuestCandidateNode> Intermediate;
	const int32 StartIdx = LinearNodeOrder.IndexOfByKey(StartNodeID);
	const int32 TargetIdx = LinearNodeOrder.IndexOfByKey(TargetNodeID);

	// 提取介于起点与目标点之间的所有中间节点
	if (StartIdx != INDEX_NONE && TargetIdx != INDEX_NONE && TargetIdx > StartIdx)
	{
		for (int32 i = StartIdx + 1; i < TargetIdx; ++i)
		{
			const FName IntermediateID = LinearNodeOrder[i];
			if (const FCWQuestCandidateNode* NodePtr = RegisteredNodes.Find(IntermediateID))
			{
				Intermediate.Add(*NodePtr);
			}
		}
	}
	return Intermediate;
}

bool UCWDeclarativeQuestSubsystem::ExecutePreemptiveJump(FName TargetNodeID, const FCWRouterOutput& AIOut)
{
	const FCWQuestCandidateNode* TargetNode = RegisteredNodes.Find(TargetNodeID);
	if (!TargetNode)
	{
		UE_LOG(LogCW, Error, TEXT("[QuestSubsystem] 抢占式跳步执行失败：目标节点 %s 未在图谱中注册！"), *TargetNodeID.ToString());
		return false;
	}

	// 1. 获取跃迁跨度中的所有中间节点
	TArray<FCWQuestCandidateNode> IntermediateNodes = GetIntermediateNodes(CurrentActiveNodeID, TargetNodeID);

	// 2. 叙事危机阻截扫描：若存在被标记为 Forbidden 的硬性剧情锚点，则严禁直接跳跃
	for (const FCWQuestCandidateNode& Node : IntermediateNodes)
	{
		if (Node.JumpablePolicy == ECWJumpablePolicy::Forbidden)
		{
			// 将当前活跃节点阻截并停驻在此不可跨越的危机节点
			CurrentActiveNodeID = Node.NodeID;
			NodeStates.Add(Node.NodeID, ECWQuestNodeState::Active);
			UE_LOG(LogCW, Warning, TEXT("[QuestSubsystem] 抢占式跳步被 Forbidden 剧情危机锚点拦截，强制收束至: %s"), *Node.NodeID.ToString());
			return false;
		}
	}

	// 3. 逐个仲裁跨越的中间节点
	for (const FCWQuestCandidateNode& Node : IntermediateNodes)
	{
		if (Node.JumpablePolicy == ECWJumpablePolicy::Full)
		{
			// 清洁全跳过：状态标记为 Skipped_Resolved
			NodeStates.Add(Node.NodeID, ECWQuestNodeState::Skipped_Resolved);
			UE_LOG(LogCW, Log, TEXT("[QuestSubsystem] 中间节点已被全量跳过: %s"), *Node.NodeID.ToString());

			// P1-6: 自动向单写者世界模拟器注入保底事实突变，防止因果悬空断链
			for (const FCWSemanticEntry& Fact : Node.OnSkippedDefaultStateMutation)
			{
				if (WorldSimulation.IsValid())
				{
					WorldSimulation->AddGlobalFact(Fact);
					UE_LOG(LogCW, Log, TEXT("[QuestSubsystem] 注入跳步保底世界事实: %s (%s)"),
						*Fact.EntryID.ToString(), *Fact.DisplayName.ToString());
				}
			}
		}
		else if (Node.JumpablePolicy == ECWJumpablePolicy::Partial)
		{
			// 部分跳过：保留叙事追赶补述锚点
			NodeStates.Add(Node.NodeID, ECWQuestNodeState::Active_PendingNarrativeCatchup);
			if (!Node.AnchorRewriteDialogueID.IsNone())
			{
				OverriddenDialogues.Add(Node.NodeID, Node.AnchorRewriteDialogueID);
			}
			UE_LOG(LogCW, Log, TEXT("[QuestSubsystem] 中间节点转化为叙事追赶状态: %s"), *Node.NodeID.ToString());
		}
	}

	// 4. 激活目标节点
	CurrentActiveNodeID = TargetNodeID;
	NodeStates.Add(TargetNodeID, ECWQuestNodeState::Active);
	UE_LOG(LogCW, Log, TEXT("[QuestSubsystem] 抢占式跳步执行成功，已直接跃迁激活目标节点: %s"), *TargetNodeID.ToString());

	return true;
}

bool UCWDeclarativeQuestSubsystem::IsNodeSkipped(FName NodeID) const
{
	const ECWQuestNodeState* StatePtr = NodeStates.Find(NodeID);
	return StatePtr && *StatePtr == ECWQuestNodeState::Skipped_Resolved;
}

bool UCWDeclarativeQuestSubsystem::IsNodeActive(FName NodeID) const
{
	const ECWQuestNodeState* StatePtr = NodeStates.Find(NodeID);
	return StatePtr && (*StatePtr == ECWQuestNodeState::Active || *StatePtr == ECWQuestNodeState::Active_PendingNarrativeCatchup);
}
