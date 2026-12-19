// Copyright TheCovertWeb Project. All Rights Reserved.
//
// 本文件承载从 TheCovertWeb Runtime 模块迁出的全部"编辑器期资产改造"逻辑。
// 迁移原则：逐行保持原有行为与日志前缀，仅更换宿主类名，确保既有美术资产与
// 历史修复结果（SK_Mannequin 插槽组、ABP_Unarmed 分层蹲伏、三个 BlendSpace 采样）零回归。

#include "CWEditorAnimationTools.h"

#include "CWEditorLog.h"
#include "Character/CWCharacterAnimInstance.h"

#include "Animation/AnimBlueprint.h"
#include "Animation/AnimBlueprintGeneratedClass.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace.h"
#include "Animation/Skeleton.h"
#include "AnimationGraph.h"
#include "AnimationGraphSchema.h"
#include "AnimGraphNode_Base.h"
#include "AnimGraphNode_BlendListByBool.h"
#include "AnimGraphNode_BlendSpacePlayer.h"
#include "AnimGraphNode_LayeredBoneBlend.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_SaveCachedPose.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "AnimGraphNode_Slot.h"
#include "AnimGraphNode_UseCachedPose.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Logging/TokenizedMessage.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"

namespace CWLayeredCrouchEditorHelper
{
	static UEdGraphPin* FindPosePin(UEdGraphNode* Node, EEdGraphPinDirection Dir, FName PreferredName = NAME_None)
	{
		if (!Node)
		{
			return nullptr;
		}
		if (!PreferredName.IsNone())
		{
			if (UEdGraphPin* Exact = Node->FindPin(PreferredName, Dir))
			{
				return Exact;
			}
		}
		for (UEdGraphPin* Pin : Node->Pins)
		{
			if (Pin && Pin->Direction == Dir && Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Struct)
			{
				return Pin;
			}
		}
		return nullptr;
	}

	static UK2Node_VariableGet* AddSelfVarGetter(UEdGraph* Graph, FName VarName, int32 PosX, int32 PosY)
	{
		UK2Node_VariableGet* Getter = NewObject<UK2Node_VariableGet>(Graph);
		Getter->VariableReference.SetSelfMember(VarName);
		Getter->NodePosX = PosX;
		Getter->NodePosY = PosY;
		Getter->NodeComment = TEXT("[CWLayeredCrouch]");
		Getter->CreateNewGuid();
		Graph->AddNode(Getter, false, false);
		Getter->PostPlacedNewNode();
		Getter->AllocateDefaultPins();
		return Getter;
	}

	static bool SavePackageToDisk(UObject* Asset)
	{
		if (!Asset)
		{
			return false;
		}
		Asset->MarkPackageDirty();
		UPackage* Pkg = Asset->GetOutermost();
		FString Filename;
		if (FPackageName::DoesPackageExist(Pkg->GetName(), &Filename))
		{
			FSavePackageArgs SaveArgs;
			SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
			const FSavePackageResultStruct Res = UPackage::Save(Pkg, Asset, *Filename, SaveArgs);
			return Res.IsSuccessful();
		}
		return false;
	}

	static void ConnectPinsChecked(const UEdGraphSchema* Schema, UEdGraphPin* OutputPin, UEdGraphPin* InputPin, const TCHAR* Label)
	{
		if (!OutputPin || !InputPin)
		{
			UE_LOG(LogCWEditor, Error, TEXT("[LayeredCrouchUpgrade] Missing pin for '%s' (Out=%p, In=%p)"), Label, OutputPin, InputPin);
			return;
		}
		InputPin->BreakAllPinLinks();
		if (Schema)
		{
			const bool bOk = Schema->TryCreateConnection(OutputPin, InputPin);
			UE_LOG(LogCWEditor, Display, TEXT("[LayeredCrouchUpgrade] Connect '%s' (%s -> %s): %s"),
				Label, *OutputPin->PinName.ToString(), *InputPin->PinName.ToString(), bOk ? TEXT("OK") : TEXT("FAIL"));
		}
		else
		{
			OutputPin->MakeLinkTo(InputPin);
		}
	}
}

bool UCWEditorAnimationTools::UpgradeLayeredCrouchAnimBPs()
{
	using namespace CWLayeredCrouchEditorHelper;

	// 1. Register UpperBody slot inside a separate UpperBodyGroup on SK_Mannequin
	USkeleton* Skeleton = LoadObject<USkeleton>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SK_Mannequin.SK_Mannequin"));
	if (!Skeleton)
	{
		UE_LOG(LogCWEditor, Error, TEXT("[LayeredCrouchUpgrade] SK_Mannequin not found!"));
		return false;
	}
	Skeleton->Modify();
	Skeleton->AddSlotGroupName(FName(TEXT("UpperBodyGroup")));
	Skeleton->SetSlotGroupName(FName(TEXT("UpperBody")), FName(TEXT("UpperBodyGroup")));
	SavePackageToDisk(Skeleton);
	UE_LOG(LogCWEditor, Display, TEXT("[LayeredCrouchUpgrade] Registered SK_Mannequin slot 'UpperBody' in group 'UpperBodyGroup'."));

	// 2. Load ABP_Unarmed and BS_Crouch_Locomotion
	UAnimBlueprint* AnimBP = LoadObject<UAnimBlueprint>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed"));
	UBlendSpace* CrouchBS = LoadObject<UBlendSpace>(nullptr, TEXT("/Game/Combat/Animations/Crouch/BS_Crouch_Locomotion.BS_Crouch_Locomotion"));
	if (!AnimBP || !CrouchBS)
	{
		UE_LOG(LogCWEditor, Error, TEXT("[LayeredCrouchUpgrade] Failed to load ABP_Unarmed or BS_Crouch_Locomotion!"));
		return false;
	}

	// Reparent ABP_Unarmed to UCWCharacterAnimInstance so bCWIsCrouching / CWCrouchSpeed / CWCrouchDirection are native members
	AnimBP->Modify();
	if (AnimBP->ParentClass != UCWCharacterAnimInstance::StaticClass())
	{
		AnimBP->ParentClass = UCWCharacterAnimInstance::StaticClass();
		FBlueprintEditorUtils::RefreshAllNodes(AnimBP);
	}

	UEdGraph* AnimGraph = nullptr;
	for (UEdGraph* Graph : AnimBP->FunctionGraphs)
	{
		if (Graph && Graph->GetFName() == TEXT("AnimGraph"))
		{
			AnimGraph = Graph;
			break;
		}
	}
	if (!AnimGraph)
	{
		UE_LOG(LogCWEditor, Error, TEXT("[LayeredCrouchUpgrade] AnimGraph not found in ABP_Unarmed!"));
		return false;
	}

	// Idempotency guard: if previously upgraded, do not double-insert nodes
	for (UEdGraphNode* ExistingNode : AnimGraph->Nodes)
	{
		if (ExistingNode && ExistingNode->NodeComment == TEXT("[CWLayeredCrouch]"))
		{
			FKismetEditorUtilities::CompileBlueprint(AnimBP);
			SavePackageToDisk(AnimBP);
			UE_LOG(LogCWEditor, Display, TEXT("[LayeredCrouchUpgrade] ABP_Unarmed already upgraded; recompiled and saved."));
			return true;
		}
	}

	const UEdGraphSchema* Schema = AnimGraph->GetSchema();

	// Locate anchor nodes inside AnimGraph
	UAnimGraphNode_Root* RootNode = nullptr;
	UAnimGraphNode_SaveCachedPose* LocomotionCacheNode = nullptr;
	UAnimGraphNode_Slot* DefaultSlotNode = nullptr;
	UAnimGraphNode_Base* ControlRigNode = nullptr;

	for (UEdGraphNode* Node : AnimGraph->Nodes)
	{
		if (!Node)
		{
			continue;
		}
		if (!RootNode) { RootNode = Cast<UAnimGraphNode_Root>(Node); }
		if (UAnimGraphNode_SaveCachedPose* SaveNode = Cast<UAnimGraphNode_SaveCachedPose>(Node))
		{
			if (SaveNode->CacheName == TEXT("Locomotion"))
			{
				LocomotionCacheNode = SaveNode;
			}
		}
		if (UAnimGraphNode_Slot* SlotNode = Cast<UAnimGraphNode_Slot>(Node))
		{
			if (SlotNode->Node.SlotName == TEXT("DefaultSlot"))
			{
				DefaultSlotNode = SlotNode;
			}
		}
		if (Node->GetClass()->GetName().Contains(TEXT("ControlRig")))
		{
			ControlRigNode = Cast<UAnimGraphNode_Base>(Node);
		}
	}

	if (!RootNode || !LocomotionCacheNode || !DefaultSlotNode)
	{
		UE_LOG(LogCWEditor, Error, TEXT("[LayeredCrouchUpgrade] Missing required anchor nodes (Root=%p LocomotionCache=%p DefaultSlot=%p)"),
			RootNode, LocomotionCacheNode, DefaultSlotNode);
		return false;
	}

	// =========================================================
	// Stage A: Locomotion Standing <-> Crouching BlendListByBool
	// =========================================================
	UEdGraphPin* LocomotionCacheInput = FindPosePin(LocomotionCacheNode, EGPD_Input, TEXT("Pose"));
	UEdGraphPin* StandingLocomotionOutPin = (LocomotionCacheInput && LocomotionCacheInput->LinkedTo.Num() > 0)
		? LocomotionCacheInput->LinkedTo[0]
		: nullptr;
	if (!StandingLocomotionOutPin)
	{
		UE_LOG(LogCWEditor, Error, TEXT("[LayeredCrouchUpgrade] LocomotionCacheNode has no input source!"));
		return false;
	}

	UAnimGraphNode_BlendSpacePlayer* CrouchBSNode = NewObject<UAnimGraphNode_BlendSpacePlayer>(AnimGraph);
	CrouchBSNode->NodePosX = LocomotionCacheNode->NodePosX - 650;
	CrouchBSNode->NodePosY = LocomotionCacheNode->NodePosY + 260;
	CrouchBSNode->NodeComment = TEXT("[CWLayeredCrouch]");
	CrouchBSNode->CreateNewGuid();
	AnimGraph->AddNode(CrouchBSNode, false, false);
	CrouchBSNode->PostPlacedNewNode();
	CrouchBSNode->SetAnimationAsset(CrouchBS);
	CrouchBSNode->AllocateDefaultPins();

	UK2Node_VariableGet* DirVarNode = AddSelfVarGetter(AnimGraph, FName(TEXT("CWCrouchDirection")), CrouchBSNode->NodePosX - 240, CrouchBSNode->NodePosY + 20);
	UK2Node_VariableGet* SpeedVarNode = AddSelfVarGetter(AnimGraph, FName(TEXT("CWCrouchSpeed")), CrouchBSNode->NodePosX - 240, CrouchBSNode->NodePosY + 90);
	ConnectPinsChecked(Schema, DirVarNode->FindPin(FName(TEXT("CWCrouchDirection")), EGPD_Output), CrouchBSNode->FindPin(FName(TEXT("X")), EGPD_Input), TEXT("CWCrouchDirection -> CrouchBS.X"));
	ConnectPinsChecked(Schema, SpeedVarNode->FindPin(FName(TEXT("CWCrouchSpeed")), EGPD_Output), CrouchBSNode->FindPin(FName(TEXT("Y")), EGPD_Input), TEXT("CWCrouchSpeed -> CrouchBS.Y"));

	UAnimGraphNode_BlendListByBool* CrouchBlendNode = NewObject<UAnimGraphNode_BlendListByBool>(AnimGraph);
	CrouchBlendNode->NodePosX = LocomotionCacheNode->NodePosX - 300;
	CrouchBlendNode->NodePosY = LocomotionCacheNode->NodePosY + 60;
	CrouchBlendNode->NodeComment = TEXT("[CWLayeredCrouch]");
	CrouchBlendNode->CreateNewGuid();
	AnimGraph->AddNode(CrouchBlendNode, false, false);
	CrouchBlendNode->PostPlacedNewNode();
	CrouchBlendNode->AllocateDefaultPins();

	// Configure smooth 0.22s S-curve blend between Standing SM and BS_Crouch_Locomotion
	if (UEdGraphPin* BT0 = CrouchBlendNode->FindPin(TEXT("BlendTime_0"), EGPD_Input)) { BT0->DefaultValue = TEXT("0.22"); }
	if (UEdGraphPin* BT1 = CrouchBlendNode->FindPin(TEXT("BlendTime_1"), EGPD_Input)) { BT1->DefaultValue = TEXT("0.22"); }

	UK2Node_VariableGet* IsCrouchVarNode = AddSelfVarGetter(AnimGraph, FName(TEXT("bCWIsCrouching")), CrouchBlendNode->NodePosX - 220, CrouchBlendNode->NodePosY + 180);
	ConnectPinsChecked(Schema, IsCrouchVarNode->FindPin(FName(TEXT("bCWIsCrouching")), EGPD_Output), CrouchBlendNode->FindPin(TEXT("bActiveValue"), EGPD_Input), TEXT("bCWIsCrouching -> CrouchBlend.bActiveValue"));
	// Index 0 = True (Crouching), Index 1 = False (Standing)
	ConnectPinsChecked(Schema, FindPosePin(CrouchBSNode, EGPD_Output), CrouchBlendNode->FindPin(TEXT("BlendPose_0"), EGPD_Input), TEXT("CrouchBS -> CrouchBlend.TruePose"));
	ConnectPinsChecked(Schema, StandingLocomotionOutPin, CrouchBlendNode->FindPin(TEXT("BlendPose_1"), EGPD_Input), TEXT("StandingSM -> CrouchBlend.FalsePose"));
	ConnectPinsChecked(Schema, FindPosePin(CrouchBlendNode, EGPD_Output), LocomotionCacheInput, TEXT("CrouchBlend -> SaveCachedPose(Locomotion)"));

	// =========================================================
	// Stage B: MainStateMachine -> SaveCachedPose(MainSM) -> RigGate(ControlRig_0) -> DefaultSlot
	// =========================================================
	UEdGraphPin* MainSMOutPin = nullptr;
	if (ControlRigNode)
	{
		if (UEdGraphPin* CRSrcPin = FindPosePin(ControlRigNode, EGPD_Input, TEXT("Source")))
		{
			if (CRSrcPin->LinkedTo.Num() > 0)
			{
				MainSMOutPin = CRSrcPin->LinkedTo[0];
			}
		}
	}
	if (!MainSMOutPin)
	{
		if (UEdGraphPin* DSSrcPin = FindPosePin(DefaultSlotNode, EGPD_Input, TEXT("Source")))
		{
			if (DSSrcPin->LinkedTo.Num() > 0)
			{
				MainSMOutPin = DSSrcPin->LinkedTo[0];
			}
		}
	}

	if (ControlRigNode && MainSMOutPin)
	{
		UAnimGraphNode_SaveCachedPose* MainSMCache = NewObject<UAnimGraphNode_SaveCachedPose>(AnimGraph);
		MainSMCache->CacheName = TEXT("MainLocomotionSM");
		MainSMCache->NodePosX = ControlRigNode->NodePosX - 420;
		MainSMCache->NodePosY = ControlRigNode->NodePosY - 120;
		MainSMCache->NodeComment = TEXT("[CWLayeredCrouch]");
		MainSMCache->CreateNewGuid();
		AnimGraph->AddNode(MainSMCache, false, false);
		MainSMCache->PostPlacedNewNode();
		MainSMCache->AllocateDefaultPins();

		ConnectPinsChecked(Schema, MainSMOutPin, FindPosePin(MainSMCache, EGPD_Input, TEXT("Pose")), TEXT("MainSM -> SaveCachedPose(MainLocomotionSM)"));

		UAnimGraphNode_UseCachedPose* UseMainForCR = NewObject<UAnimGraphNode_UseCachedPose>(AnimGraph);
		UseMainForCR->SaveCachedPoseNode = MainSMCache;
		UseMainForCR->NodePosX = ControlRigNode->NodePosX - 240;
		UseMainForCR->NodePosY = ControlRigNode->NodePosY - 40;
		UseMainForCR->NodeComment = TEXT("[CWLayeredCrouch]");
		UseMainForCR->CreateNewGuid();
		AnimGraph->AddNode(UseMainForCR, false, false);
		UseMainForCR->PostPlacedNewNode();
		UseMainForCR->AllocateDefaultPins();
		UseMainForCR->GetNodeTitle(ENodeTitleType::ListView);

		UAnimGraphNode_UseCachedPose* UseMainBypass = NewObject<UAnimGraphNode_UseCachedPose>(AnimGraph);
		UseMainBypass->SaveCachedPoseNode = MainSMCache;
		UseMainBypass->NodePosX = ControlRigNode->NodePosX - 60;
		UseMainBypass->NodePosY = ControlRigNode->NodePosY - 220;
		UseMainBypass->NodeComment = TEXT("[CWLayeredCrouch]");
		UseMainBypass->CreateNewGuid();
		AnimGraph->AddNode(UseMainBypass, false, false);
		UseMainBypass->PostPlacedNewNode();
		UseMainBypass->AllocateDefaultPins();
		UseMainBypass->GetNodeTitle(ENodeTitleType::ListView);

		ConnectPinsChecked(Schema, FindPosePin(UseMainForCR, EGPD_Output), FindPosePin(ControlRigNode, EGPD_Input, TEXT("Source")), TEXT("UseMainForCR -> ControlRig"));

		UAnimGraphNode_BlendListByBool* RigGateNode = NewObject<UAnimGraphNode_BlendListByBool>(AnimGraph);
		RigGateNode->NodePosX = ControlRigNode->NodePosX + 260;
		RigGateNode->NodePosY = ControlRigNode->NodePosY - 120;
		RigGateNode->NodeComment = TEXT("[CWLayeredCrouch]");
		RigGateNode->CreateNewGuid();
		AnimGraph->AddNode(RigGateNode, false, false);
		RigGateNode->PostPlacedNewNode();
		RigGateNode->AllocateDefaultPins();

		if (UEdGraphPin* BT0 = RigGateNode->FindPin(TEXT("BlendTime_0"), EGPD_Input)) { BT0->DefaultValue = TEXT("0.15"); }
		if (UEdGraphPin* BT1 = RigGateNode->FindPin(TEXT("BlendTime_1"), EGPD_Input)) { BT1->DefaultValue = TEXT("0.15"); }

		UK2Node_VariableGet* IsCrouchRigVar = AddSelfVarGetter(AnimGraph, FName(TEXT("bCWIsCrouching")), RigGateNode->NodePosX - 200, RigGateNode->NodePosY + 120);
		ConnectPinsChecked(Schema, IsCrouchRigVar->FindPin(FName(TEXT("bCWIsCrouching")), EGPD_Output), RigGateNode->FindPin(TEXT("bActiveValue"), EGPD_Input), TEXT("bCWIsCrouching -> RigGate.bActiveValue"));
		// True (Crouching) bypasses standing FootIK ControlRig; False (Standing) uses ControlRig
		ConnectPinsChecked(Schema, FindPosePin(UseMainBypass, EGPD_Output), RigGateNode->FindPin(TEXT("BlendPose_0"), EGPD_Input), TEXT("MainSMBypass -> RigGate.TruePose(BypassCR)"));
		ConnectPinsChecked(Schema, FindPosePin(ControlRigNode, EGPD_Output), RigGateNode->FindPin(TEXT("BlendPose_1"), EGPD_Input), TEXT("ControlRig -> RigGate.FalsePose(StandIK)"));
		ConnectPinsChecked(Schema, FindPosePin(RigGateNode, EGPD_Output), FindPosePin(DefaultSlotNode, EGPD_Input, TEXT("Source")), TEXT("RigGate -> DefaultSlot"));
	}

	// =========================================================
	// Stage C: DefaultSlot -> SaveCachedPose(PreUpperBody) -> UpperBody LayeredBoneBlend -> Root
	// =========================================================
	UAnimGraphNode_SaveCachedPose* PreUpperBodyCache = NewObject<UAnimGraphNode_SaveCachedPose>(AnimGraph);
	PreUpperBodyCache->CacheName = TEXT("PreUpperBody");
	PreUpperBodyCache->NodePosX = DefaultSlotNode->NodePosX + 260;
	PreUpperBodyCache->NodePosY = DefaultSlotNode->NodePosY - 40;
	PreUpperBodyCache->NodeComment = TEXT("[CWLayeredCrouch]");
	PreUpperBodyCache->CreateNewGuid();
	AnimGraph->AddNode(PreUpperBodyCache, false, false);
	PreUpperBodyCache->PostPlacedNewNode();
	PreUpperBodyCache->AllocateDefaultPins();

	ConnectPinsChecked(Schema, FindPosePin(DefaultSlotNode, EGPD_Output), FindPosePin(PreUpperBodyCache, EGPD_Input, TEXT("Pose")), TEXT("DefaultSlot -> SaveCachedPose(PreUpperBody)"));

	UAnimGraphNode_UseCachedPose* UsePreBase = NewObject<UAnimGraphNode_UseCachedPose>(AnimGraph);
	UsePreBase->SaveCachedPoseNode = PreUpperBodyCache;
	UsePreBase->NodePosX = DefaultSlotNode->NodePosX + 520;
	UsePreBase->NodePosY = DefaultSlotNode->NodePosY - 80;
	UsePreBase->NodeComment = TEXT("[CWLayeredCrouch]");
	UsePreBase->CreateNewGuid();
	AnimGraph->AddNode(UsePreBase, false, false);
	UsePreBase->PostPlacedNewNode();
	UsePreBase->AllocateDefaultPins();
	UsePreBase->GetNodeTitle(ENodeTitleType::ListView);

	UAnimGraphNode_UseCachedPose* UsePreUpper = NewObject<UAnimGraphNode_UseCachedPose>(AnimGraph);
	UsePreUpper->SaveCachedPoseNode = PreUpperBodyCache;
	UsePreUpper->NodePosX = DefaultSlotNode->NodePosX + 280;
	UsePreUpper->NodePosY = DefaultSlotNode->NodePosY + 180;
	UsePreUpper->NodeComment = TEXT("[CWLayeredCrouch]");
	UsePreUpper->CreateNewGuid();
	AnimGraph->AddNode(UsePreUpper, false, false);
	UsePreUpper->PostPlacedNewNode();
	UsePreUpper->AllocateDefaultPins();
	UsePreUpper->GetNodeTitle(ENodeTitleType::ListView);

	UAnimGraphNode_Slot* UpperBodySlotNode = NewObject<UAnimGraphNode_Slot>(AnimGraph);
	UpperBodySlotNode->Node.SlotName = FName(TEXT("UpperBody"));
	UpperBodySlotNode->NodePosX = DefaultSlotNode->NodePosX + 520;
	UpperBodySlotNode->NodePosY = DefaultSlotNode->NodePosY + 180;
	UpperBodySlotNode->NodeComment = TEXT("[CWLayeredCrouch]");
	UpperBodySlotNode->CreateNewGuid();
	AnimGraph->AddNode(UpperBodySlotNode, false, false);
	UpperBodySlotNode->PostPlacedNewNode();
	UpperBodySlotNode->AllocateDefaultPins();

	ConnectPinsChecked(Schema, FindPosePin(UsePreUpper, EGPD_Output), FindPosePin(UpperBodySlotNode, EGPD_Input, TEXT("Source")), TEXT("UsePreUpper -> UpperBodySlot"));

	UAnimGraphNode_LayeredBoneBlend* LayeredNode = NewObject<UAnimGraphNode_LayeredBoneBlend>(AnimGraph);
	LayeredNode->NodePosX = DefaultSlotNode->NodePosX + 820;
	LayeredNode->NodePosY = DefaultSlotNode->NodePosY;
	LayeredNode->NodeComment = TEXT("[CWLayeredCrouch]");
	LayeredNode->CreateNewGuid();
	AnimGraph->AddNode(LayeredNode, false, false);
	LayeredNode->PostPlacedNewNode();
	LayeredNode->AllocateDefaultPins();

	LayeredNode->Node.BlendMode = ELayeredBoneBlendMode::BranchFilter;
	LayeredNode->Node.bMeshSpaceRotationBlend = true;
	LayeredNode->Node.bMeshSpaceScaleBlend = false;
	LayeredNode->Node.LODThreshold = INDEX_NONE;
	// Constructor AddFirstPose() already creates BlendPoses_0 / LayerSetup[0]
	if (LayeredNode->Node.LayerSetup.Num() == 0)
	{
		LayeredNode->AddPinToBlendByFilter();
	}

	if (LayeredNode->Node.LayerSetup.IsValidIndex(0))
	{
		FBranchFilter SpineFilter;
		SpineFilter.BoneName = FName(TEXT("spine_01"));
		SpineFilter.BlendDepth = 1;
		LayeredNode->Node.LayerSetup[0].BranchFilters.Reset();
		LayeredNode->Node.LayerSetup[0].BranchFilters.Add(SpineFilter);
	}
	if (LayeredNode->Node.BlendWeights.IsValidIndex(0))
	{
		LayeredNode->Node.BlendWeights[0] = 1.0f;
	}
	if (UEdGraphPin* WeightPin = LayeredNode->FindPin(TEXT("BlendWeights_0"), EGPD_Input))
	{
		WeightPin->DefaultValue = TEXT("1.0");
	}

	ConnectPinsChecked(Schema, FindPosePin(UsePreBase, EGPD_Output), LayeredNode->FindPin(TEXT("BasePose"), EGPD_Input), TEXT("UsePreBase -> Layered.BasePose"));
	ConnectPinsChecked(Schema, FindPosePin(UpperBodySlotNode, EGPD_Output), LayeredNode->FindPin(TEXT("BlendPoses_0"), EGPD_Input), TEXT("UpperBodySlot -> Layered.BlendPoses_0"));

	UEdGraphPin* RootInputPin = FindPosePin(RootNode, EGPD_Input, TEXT("Result"));
	ConnectPinsChecked(Schema, FindPosePin(LayeredNode, EGPD_Output), RootInputPin, TEXT("Layered -> Root"));

	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(AnimBP);
	FKismetEditorUtilities::CompileBlueprint(AnimBP);
	const bool bCompiledOk = (AnimBP->Status != BS_Error);
	const bool bSaved = SavePackageToDisk(AnimBP);
	UE_LOG(LogCWEditor, Display, TEXT("[LayeredCrouchUpgrade] ABP_Unarmed CompiledOk=%s Saved=%s Status=%d"),
		bCompiledOk ? TEXT("TRUE") : TEXT("FALSE"),
		bSaved ? TEXT("TRUE") : TEXT("FALSE"),
		static_cast<int32>(AnimBP->Status.GetValue()));
	return bCompiledOk && bSaved;
}

namespace CWAnimationFixupEditorHelper
{
	static bool BypassControlRigInAnimBP(const TCHAR* Path, TArray<UPackage*>& OutPackagesToSave)
	{
		UAnimBlueprint* AnimBP = Cast<UAnimBlueprint>(StaticLoadObject(UAnimBlueprint::StaticClass(), nullptr, Path));
		if (!AnimBP)
		{
			UE_LOG(LogCWEditor, Error, TEXT("[Animation] Failed to load AnimBlueprint: %s"), Path);
			return false;
		}

		bool bModified = false;
		TArray<UEdGraph*> Graphs;
		AnimBP->GetAllGraphs(Graphs);

		for (UEdGraph* Graph : Graphs)
		{
			TArray<UEdGraphNode*> NodesToRemove;
			for (UEdGraphNode* Node : Graph->Nodes)
			{
				if (!Node) continue;

				// Detect ControlRig node
				if (Node->GetClass()->GetName().Contains(TEXT("ControlRig")))
				{
					UE_LOG(LogCWEditor, Warning, TEXT("[Animation] Found ControlRig Node '%s' in Graph '%s' of %s"),
						*Node->GetName(), *Graph->GetName(), Path);

					UEdGraphPin* PoseInputPin = nullptr;
					UEdGraphPin* PoseOutputPin = nullptr;

					for (UEdGraphPin* Pin : Node->Pins)
					{
						if (!Pin) continue;
						if (Pin->Direction == EGPD_Input && (Pin->PinName == FName(TEXT("SourcePose")) || Pin->PinName == FName(TEXT("ComponentPose")) || Pin->PinName == FName(TEXT("Pose"))))
						{
							PoseInputPin = Pin;
						}
						else if (Pin->Direction == EGPD_Output && (Pin->PinName == FName(TEXT("Pose")) || Pin->PinName == FName(TEXT("ComponentPose"))))
						{
							PoseOutputPin = Pin;
						}
					}

					if (!PoseInputPin || !PoseOutputPin)
					{
						for (UEdGraphPin* Pin : Node->Pins)
						{
							if (!Pin) continue;
							if (Pin->Direction == EGPD_Input && !PoseInputPin && Pin->PinType.PinCategory == TEXT("struct"))
							{
								PoseInputPin = Pin;
							}
							else if (Pin->Direction == EGPD_Output && !PoseOutputPin && Pin->PinType.PinCategory == TEXT("struct"))
							{
								PoseOutputPin = Pin;
							}
						}
					}

					if (PoseInputPin && PoseOutputPin)
					{
						UE_LOG(LogCWEditor, Warning, TEXT("[Animation] PoseInputPin: %s (Linked: %d), PoseOutputPin: %s (Linked: %d)"),
							*PoseInputPin->PinName.ToString(), PoseInputPin->LinkedTo.Num(),
							*PoseOutputPin->PinName.ToString(), PoseOutputPin->LinkedTo.Num());

						if (PoseInputPin->LinkedTo.Num() > 0 && PoseOutputPin->LinkedTo.Num() > 0)
						{
							UEdGraphPin* UpstreamPin = PoseInputPin->LinkedTo[0];
							TArray<UEdGraphPin*> DownstreamPins = PoseOutputPin->LinkedTo;

							UE_LOG(LogCWEditor, Warning, TEXT("[Animation] Bypassing ControlRig: Linking Upstream [%s:%s] directly to Downstream [%s:%s]"),
								*UpstreamPin->GetOwningNode()->GetName(), *UpstreamPin->PinName.ToString(),
								*DownstreamPins[0]->GetOwningNode()->GetName(), *DownstreamPins[0]->PinName.ToString());

							Node->BreakAllNodeLinks();

							for (UEdGraphPin* DownstreamPin : DownstreamPins)
							{
								UpstreamPin->MakeLinkTo(DownstreamPin);
							}

							NodesToRemove.Add(Node);
							bModified = true;
						}
					}
				}
			}

			for (UEdGraphNode* NodeToRemove : NodesToRemove)
			{
				Graph->RemoveNode(NodeToRemove);
			}
		}

		if (bModified)
		{
			FBlueprintEditorUtils::MarkBlueprintAsModified(AnimBP);
			FKismetEditorUtilities::CompileBlueprint(AnimBP);
			AnimBP->MarkPackageDirty();
			OutPackagesToSave.Add(AnimBP->GetPackage());
			UE_LOG(LogCWEditor, Warning, TEXT("[Animation] Successfully bypassed ControlRig and recompiled %s"), Path);
		}

		return bModified;
	}
}

bool UCWEditorAnimationTools::FixupLocomotionBlendSpaces()
{
	using namespace CWAnimationFixupEditorHelper;

	UE_LOG(LogCWEditor, Warning, TEXT("=================================================="));
	UE_LOG(LogCWEditor, Warning, TEXT("[Animation] Starting FixupLocomotionBlendSpaces..."));
	UE_LOG(LogCWEditor, Warning, TEXT("=================================================="));

	TArray<UPackage*> PackagesToSave;

	auto LoadAnim = [](const TCHAR* Path) -> UAnimSequence*
	{
		UAnimSequence* Anim = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, Path));
		if (!Anim)
		{
			UE_LOG(LogCWEditor, Error, TEXT("[Animation] Failed to load AnimSequence: %s"), Path);
		}
		return Anim;
	};

	auto LoadBS = [](const TCHAR* Path) -> UBlendSpace*
	{
		UBlendSpace* BS = Cast<UBlendSpace>(StaticLoadObject(UBlendSpace::StaticClass(), nullptr, Path));
		if (!BS)
		{
			UE_LOG(LogCWEditor, Error, TEXT("[Animation] Failed to load BlendSpace: %s"), Path);
		}
		return BS;
	};

	// 1. Sword Locomotion
	UAnimSequence* SwordIdle = LoadAnim(TEXT("/Game/Combat/Animations/Sword/MM_Sword_And_Shield_Idle_4.MM_Sword_And_Shield_Idle_4"));
	UAnimSequence* SwordWalk = LoadAnim(TEXT("/Game/Combat/Animations/Sword/MM_Sword_And_Shield_Walk.MM_Sword_And_Shield_Walk"));
	UAnimSequence* SwordRun  = LoadAnim(TEXT("/Game/Combat/Animations/Sword/MM_Sword_And_Shield_Run.MM_Sword_And_Shield_Run"));
	UBlendSpace* BSSword     = LoadBS(TEXT("/Game/Combat/Animations/Sword/BS_Sword_Locomotion.BS_Sword_Locomotion"));

	if (BSSword && SwordIdle && SwordWalk && SwordRun)
	{
		const int32 NumSamples = BSSword->GetNumberOfBlendSamples();
		for (int32 i = 0; i < NumSamples; ++i)
		{
			const float Speed = BSSword->GetBlendSample(i).SampleValue.Y;
			if (FMath::IsNearlyZero(Speed, 10.0f))
			{
				BSSword->ReplaceSampleAnimation(i, SwordIdle);
			}
			else if (Speed < 450.0f)
			{
				BSSword->ReplaceSampleAnimation(i, SwordWalk);
			}
			else
			{
				BSSword->ReplaceSampleAnimation(i, SwordRun);
			}
		}
		BSSword->ValidateSampleData();
		BSSword->ResampleData();
		BSSword->MarkPackageDirty();
		PackagesToSave.Add(BSSword->GetPackage());
		UE_LOG(LogCWEditor, Warning, TEXT("[Animation] BS_Sword_Locomotion updated with %d samples."), NumSamples);
	}

	// 2. GreatSword Locomotion
	UAnimSequence* GSIdle = LoadAnim(TEXT("/Game/Combat/Animations/GreatSword/MM_Great_Sword_Idle.MM_Great_Sword_Idle"));
	UAnimSequence* GSWalk = LoadAnim(TEXT("/Game/Combat/Animations/GreatSword/MM_Great_Sword_Walk.MM_Great_Sword_Walk"));
	UAnimSequence* GSRun  = LoadAnim(TEXT("/Game/Combat/Animations/GreatSword/MM_Great_Sword_Run.MM_Great_Sword_Run"));
	UBlendSpace* BSGS     = LoadBS(TEXT("/Game/Combat/Animations/GreatSword/BS_GreatSword_Locomotion.BS_GreatSword_Locomotion"));

	if (BSGS && GSIdle && GSWalk && GSRun)
	{
		const int32 NumSamples = BSGS->GetNumberOfBlendSamples();
		for (int32 i = 0; i < NumSamples; ++i)
		{
			const float Speed = BSGS->GetBlendSample(i).SampleValue.Y;
			if (FMath::IsNearlyZero(Speed, 10.0f))
			{
				BSGS->ReplaceSampleAnimation(i, GSIdle);
			}
			else if (Speed < 450.0f)
			{
				BSGS->ReplaceSampleAnimation(i, GSWalk);
			}
			else
			{
				BSGS->ReplaceSampleAnimation(i, GSRun);
			}
		}
		BSGS->ValidateSampleData();
		BSGS->ResampleData();
		BSGS->MarkPackageDirty();
		PackagesToSave.Add(BSGS->GetPackage());
		UE_LOG(LogCWEditor, Warning, TEXT("[Animation] BS_GreatSword_Locomotion updated with %d samples."), NumSamples);
	}

	// 3. Crouch Locomotion (100% 纯正空手自然蹲伏待机与 Sneaking Forward 潜行步态，坚决根除持枪姿态与骨盆位移闪现)
	UAnimSequence* CrouchIdle     = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Idle.MM_Crouch_Idle"));
	UAnimSequence* CrouchSneak    = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Sneaking_Forward.MM_Sneaking_Forward"));
	if (!CrouchSneak)
	{
		CrouchSneak = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Walking.MM_Crouch_Walking"));
	}
	UAnimSequence* CrouchWalkFwd  = CrouchSneak;
	UAnimSequence* CrouchWalkBwd  = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Walking_Backwards.MM_Crouch_Walking_Backwards"));
	UAnimSequence* CrouchStrafeL  = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Walk_Strafe_Left.MM_Crouch_Walk_Strafe_Left"));
	UAnimSequence* CrouchStrafeR  = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Walk_Strafe_Right.MM_Crouch_Walk_Strafe_Right"));
	UBlendSpace* BSCrouch         = LoadBS(TEXT("/Game/Combat/Animations/Crouch/BS_Crouch_Locomotion.BS_Crouch_Locomotion"));

	auto EnsureInPlaceAnim = [&PackagesToSave](UAnimSequence* Anim)
	{
		if (Anim)
		{
			Anim->bForceRootLock = true;
			Anim->bEnableRootMotion = false;
			Anim->RootMotionRootLock = ERootMotionRootLock::RefPose;
			Anim->MarkPackageDirty();
			PackagesToSave.Add(Anim->GetPackage());
		}
	};
	EnsureInPlaceAnim(CrouchIdle);
	EnsureInPlaceAnim(CrouchSneak);
	EnsureInPlaceAnim(CrouchWalkFwd);
	EnsureInPlaceAnim(CrouchWalkBwd);
	EnsureInPlaceAnim(CrouchStrafeL);
	EnsureInPlaceAnim(CrouchStrafeR);

	if (BSCrouch && CrouchIdle && CrouchSneak && CrouchWalkFwd && CrouchWalkBwd && CrouchStrafeL && CrouchStrafeR)
	{
		const int32 NumSamples = BSCrouch->GetNumberOfBlendSamples();
		for (int32 i = 0; i < NumSamples; ++i)
		{
			float Speed = BSCrouch->GetBlendSample(i).SampleValue.Y;
			const float Direction = BSCrouch->GetBlendSample(i).SampleValue.X;

			if (FMath::IsNearlyEqual(Speed, 150.0f, 5.0f) || FMath::IsNearlyEqual(Speed, 218.0f, 5.0f))
			{
				Speed = 218.0f;
				BSCrouch->EditSampleValue(i, FVector(Direction, Speed, 0.0f));
			}
			else if (FMath::IsNearlyEqual(Speed, 300.0f, 5.0f) || FMath::IsNearlyEqual(Speed, 320.0f, 5.0f) || FMath::IsNearlyEqual(Speed, 600.0f, 5.0f))
			{
				Speed = 320.0f;
				BSCrouch->EditSampleValue(i, FVector(Direction, Speed, 0.0f));
			}

			if (FMath::IsNearlyZero(Speed, 10.0f))
			{
				BSCrouch->ReplaceSampleAnimation(i, CrouchIdle);
			}
			else
			{
				if (FMath::Abs(Direction) <= 22.5f)
				{
					BSCrouch->ReplaceSampleAnimation(i, (Speed < 450.0f) ? CrouchSneak : CrouchWalkFwd);
				}
				else if (FMath::Abs(Direction) >= 135.0f)
				{
					BSCrouch->ReplaceSampleAnimation(i, CrouchWalkBwd);
				}
				else if (Direction < 0.0f)
				{
					BSCrouch->ReplaceSampleAnimation(i, CrouchStrafeL);
				}
				else
				{
					BSCrouch->ReplaceSampleAnimation(i, CrouchStrafeR);
				}
			}
		}
		BSCrouch->ValidateSampleData();
		BSCrouch->ResampleData();
		BSCrouch->MarkPackageDirty();
		PackagesToSave.Add(BSCrouch->GetPackage());
		UE_LOG(LogCWEditor, Warning, TEXT("[Animation] BS_Crouch_Locomotion updated with %d samples."), NumSamples);
	}

	// 4. Bypass FootIK Control Rig on retargeted Mixamo AnimBPs (removes 45-degree lean, foot-pinning, and rubber-band stretching)
	BypassControlRigInAnimBP(TEXT("/Game/Combat/Animations/Sword/ABP_Sword.ABP_Sword"), PackagesToSave);
	BypassControlRigInAnimBP(TEXT("/Game/Combat/Animations/GreatSword/ABP_GreatSword.ABP_GreatSword"), PackagesToSave);
	BypassControlRigInAnimBP(TEXT("/Game/Combat/Animations/Crouch/ABP_Crouch.ABP_Crouch"), PackagesToSave);

	// 5. Replace any remaining standing MM_Idle in ABP_Crouch with MM_Crouch_Idle
	{
		const TCHAR* CrouchAnimBPPath = TEXT("/Game/Combat/Animations/Crouch/ABP_Crouch.ABP_Crouch");
		UAnimBlueprint* CrouchBP = Cast<UAnimBlueprint>(StaticLoadObject(UAnimBlueprint::StaticClass(), nullptr, CrouchAnimBPPath));
		UAnimSequence* TargetCrouchIdle = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Idle.MM_Crouch_Idle")));
		if (CrouchBP && TargetCrouchIdle)
		{
			bool bCrouchBPModified = false;
			TArray<UEdGraph*> AllGraphs;
			CrouchBP->GetAllGraphs(AllGraphs);
			for (UEdGraph* Graph : AllGraphs)
			{
				for (UEdGraphNode* Node : Graph->Nodes)
				{
					if (UAnimGraphNode_SequencePlayer* SeqPlayerNode = Cast<UAnimGraphNode_SequencePlayer>(Node))
					{
						if (SeqPlayerNode->Node.GetSequence() && SeqPlayerNode->Node.GetSequence()->GetName().Contains(TEXT("MM_Idle")))
						{
							UE_LOG(LogCWEditor, Warning, TEXT("[Animation] Replacing standing Idle in ABP_Crouch node '%s' with MM_Crouch_Idle"), *SeqPlayerNode->GetName());
							SeqPlayerNode->Node.SetSequence(TargetCrouchIdle);
							bCrouchBPModified = true;
						}
					}
				}
			}
			if (bCrouchBPModified)
			{
				FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(CrouchBP);
				FKismetEditorUtilities::CompileBlueprint(CrouchBP);
				PackagesToSave.Add(CrouchBP->GetPackage());
			}
		}
	}

	bool bSaved = false;
	FSavePackageArgs SaveArgs;
	for (UPackage* Pkg : PackagesToSave)
	{
		if (Pkg)
		{
			FString PkgFilename = FPackageName::LongPackageNameToFilename(Pkg->GetName(), FPackageName::GetAssetPackageExtension());
			UObject* MainAsset = Pkg->FindAssetInPackage();
			if (UPackage::SavePackage(Pkg, MainAsset, *PkgFilename, SaveArgs))
			{
				bSaved = true;
				UE_LOG(LogCWEditor, Display, TEXT("[Animation] UPackage::SavePackage saved: %s"), *PkgFilename);
			}
		}
	}
	UE_LOG(LogCWEditor, Warning, TEXT("[Animation] Direct Package Save result: %s (Processed %d packages)"),
		bSaved ? TEXT("SUCCESS") : TEXT("PARTIAL/NONE"), PackagesToSave.Num());

	return bSaved;
}

bool UCWEditorAnimationTools::DiagnoseAnimBlueprint(const FString& AnimBlueprintPackagePath)
{
	FString Path = AnimBlueprintPackagePath;
	if (Path.IsEmpty())
	{
		Path = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed");
	}
	else if (!Path.Contains(TEXT(".")))
	{
		// 允许只传包路径（/Game/X/ABP_Y），自动补全为对象路径（/Game/X/ABP_Y.ABP_Y）
		Path = Path + TEXT(".") + FPackageName::GetShortName(Path);
	}

	UAnimBlueprint* AnimBP = Cast<UAnimBlueprint>(StaticLoadObject(UAnimBlueprint::StaticClass(), nullptr, *Path));
	if (!AnimBP)
	{
		UE_LOG(LogCWEditor, Error, TEXT("[DiagABP] 无法加载动画蓝图：%s"), *Path);
		return false;
	}

	FCompilerResultsLog Results;
	FKismetEditorUtilities::CompileBlueprint(AnimBP, EBlueprintCompileOptions::None, &Results);
	UE_LOG(LogCWEditor, Warning, TEXT("[DiagABP] Status=%d NumErrors=%d NumWarnings=%d ParentClass=%s GenClass=%s"),
		static_cast<int32>(AnimBP->Status.GetValue()),
		Results.NumErrors,
		Results.NumWarnings,
		*GetNameSafe(AnimBP->ParentClass),
		*GetNameSafe(AnimBP->GeneratedClass));

	for (const TSharedRef<FTokenizedMessage>& Msg : Results.Messages)
	{
		UE_LOG(LogCWEditor, Warning, TEXT("[DiagABP][Msg sev=%d] %s"), static_cast<int32>(Msg->GetSeverity()), *Msg->ToText().ToString());
	}

	TArray<UEdGraph*> AllGraphs;
	AnimBP->GetAllGraphs(AllGraphs);
	for (UEdGraph* Graph : AllGraphs)
	{
		if (!Graph)
		{
			continue;
		}
		UE_LOG(LogCWEditor, Display, TEXT("[DiagABP][Graph] %s (%d nodes)"), *Graph->GetName(), Graph->Nodes.Num());
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (!Node) continue;
			UE_LOG(LogCWEditor, Display, TEXT("[DiagABP][Node] %s (%s)"), *Node->GetName(), *Node->GetClass()->GetName());
			for (UEdGraphPin* Pin : Node->Pins)
			{
				if (!Pin) continue;
				FString Links;
				for (UEdGraphPin* LP : Pin->LinkedTo)
				{
					if (LP && LP->GetOwningNode())
					{
						Links += FString::Printf(TEXT("%s.%s "), *LP->GetOwningNode()->GetName(), *LP->PinName.ToString());
					}
				}
				UE_LOG(LogCWEditor, Display, TEXT("   Pin %s dir=%d cat=%s def='%s' links=[%s]"),
					*Pin->PinName.ToString(), static_cast<int32>(Pin->Direction), *Pin->PinType.PinCategory.ToString(), *Pin->DefaultValue, *Links);
			}
			if (UAnimGraphNode_LayeredBoneBlend* LB = Cast<UAnimGraphNode_LayeredBoneBlend>(Node))
			{
				UE_LOG(LogCWEditor, Warning, TEXT("   Layered Layers=%d Weights=%d"), LB->Node.LayerSetup.Num(), LB->Node.BlendWeights.Num());
				for (int32 i = 0; i < LB->Node.LayerSetup.Num(); ++i)
				{
					FString FStr;
					for (const FBranchFilter& F : LB->Node.LayerSetup[i].BranchFilters)
					{
						FStr += FString::Printf(TEXT("(%s:%d) "), *F.BoneName.ToString(), F.BlendDepth);
					}
					UE_LOG(LogCWEditor, Warning, TEXT("   Layer[%d] Filters=[%s]"), i, *FStr);
				}
			}
		}
	}
	return Results.NumErrors == 0;
}

bool UCWEditorAnimationTools::RunAllAnimationFixups()
{
	UE_LOG(LogCWEditor, Display, TEXT("[CWEditorAnimationTools] 开始执行全量动画资产修复…"));
	const bool bUpgrade = UpgradeLayeredCrouchAnimBPs();
	const bool bBlendSpaces = FixupLocomotionBlendSpaces();
	UE_LOG(LogCWEditor, Display, TEXT("[CWEditorAnimationTools] 全量修复结束：LayeredCrouch=%s BlendSpaces=%s"),
		bUpgrade ? TEXT("OK") : TEXT("FAIL"),
		bBlendSpaces ? TEXT("OK") : TEXT("FAIL"));
	return bUpgrade && bBlendSpaces;
}
