// Copyright TheCovertWeb Project. All Rights Reserved.

/**
 * @file CWActionValidatorQuest.cpp
 * @brief 管线 A（UCWQuestArbiterService）封闭谓词解析与四维任务仲裁安全门禁
 *
 * 职责边界：
 * - 严格解析封闭谓词运算符白名单（ParsePredicateOpStrict）与区域标志键白名单（IsValidZoneFlagKey）；
 * - ParseQuestProposalJson：解析 SchemaVersion=2 动态任务提案并检测越权写 NPC 私有信念行为；
 * - ValidateQuestArbiterProposal：依次执行 D1 时序漂移校验、D2 物理真值校验、D3 不可违背公理与认识论隔离、
 *   D4 谓词与动态交互钩子可达性编译，确保 LLM 提案绝不破坏任务图谱一致性。
 */

#include "Interaction/CWActionValidator.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWContentRegistrySubsystem.h"
#include "Simulation/Quest/CWQuestWebSubsystem.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"

namespace CWActionValidatorDetail
{
	struct FPredicateOpMapEntry
	{
		const TCHAR* Name;
		ECWPredicateOp Op;
	};

	static const FPredicateOpMapEntry GClosedPredicateOps[] = {
		{ TEXT("EntityDead"),        ECWPredicateOp::EntityDead },
		{ TEXT("ContainerHasItem"),  ECWPredicateOp::ContainerHasItem },
		{ TEXT("ContainerHasTag"),   ECWPredicateOp::ContainerHasTag },
		{ TEXT("FactionRelationGE"), ECWPredicateOp::FactionRelationGE },
		{ TEXT("FactionRelationLE"), ECWPredicateOp::FactionRelationLE },
		{ TEXT("EntityRelationGE"),  ECWPredicateOp::EntityRelationGE },
		{ TEXT("NPCBeliefMatches"),  ECWPredicateOp::NPCBeliefMatches },
		{ TEXT("ZoneControlledBy"),  ECWPredicateOp::ZoneControlledBy },
		{ TEXT("ZoneFlagEquals"),    ECWPredicateOp::ZoneFlagEquals },
		{ TEXT("EntityStateEquals"), ECWPredicateOp::EntityStateEquals },
		{ TEXT("SkillCheckPassed"),  ECWPredicateOp::SkillCheckPassed },
		{ TEXT("DealCompleted"),     ECWPredicateOp::DealCompleted },
		{ TEXT("GlobalFactPresent"), ECWPredicateOp::GlobalFactPresent }
	};

	static const TCHAR* GValidZoneFlagKeys[] = {
		TEXT("SupplyStatus"),
		TEXT("PriceMultiplier"),
		TEXT("GateAccess"),
		TEXT("PatrolLevel"),
		TEXT("LockdownReason")
	};

	static FString StripJsonFence(const FString& Raw)
	{
		FString Cleaned = Raw.TrimStartAndEnd();
		if (Cleaned.StartsWith(TEXT("```")))
		{
			int32 FirstNewline = INDEX_NONE;
			if (Cleaned.FindChar(TEXT('\n'), FirstNewline))
			{
				Cleaned = Cleaned.Mid(FirstNewline + 1);
			}
			if (Cleaned.EndsWith(TEXT("```")))
			{
				Cleaned.LeftChopInline(3);
			}
			Cleaned = Cleaned.TrimStartAndEnd();
		}
		const int32 BraceStart = Cleaned.Find(TEXT("{"));
		const int32 BraceEnd = Cleaned.Find(TEXT("}"), ESearchCase::IgnoreCase, ESearchDir::FromEnd);
		if (BraceStart != INDEX_NONE && BraceEnd != INDEX_NONE && BraceEnd > BraceStart)
		{
			Cleaned = Cleaned.Mid(BraceStart, BraceEnd - BraceStart + 1);
		}
		return Cleaned;
	}

	static bool ParseQuestActionType(const FString& Raw, ECWQuestMutationActionType& OutType)
	{
		if (Raw.Equals(TEXT("ActivateQuest"), ESearchCase::IgnoreCase))       { OutType = ECWQuestMutationActionType::ActivateQuest; return true; }
		if (Raw.Equals(TEXT("ResolveQuest"), ESearchCase::IgnoreCase))        { OutType = ECWQuestMutationActionType::ResolveQuest; return true; }
		if (Raw.Equals(TEXT("FailQuest"), ESearchCase::IgnoreCase))           { OutType = ECWQuestMutationActionType::FailQuest; return true; }
		if (Raw.Equals(TEXT("SatisfyObjective"), ESearchCase::IgnoreCase))    { OutType = ECWQuestMutationActionType::SatisfyObjective; return true; }
		if (Raw.Equals(TEXT("InvalidateObjective"), ESearchCase::IgnoreCase)) { OutType = ECWQuestMutationActionType::InvalidateObjective; return true; }
		if (Raw.Equals(TEXT("SkipObjective"), ESearchCase::IgnoreCase))       { OutType = ECWQuestMutationActionType::SkipObjective; return true; }
		if (Raw.Equals(TEXT("AddDynamicObjective"), ESearchCase::IgnoreCase)) { OutType = ECWQuestMutationActionType::AddDynamicObjective; return true; }
		if (Raw.Equals(TEXT("ConsumeHook"), ESearchCase::IgnoreCase))         { OutType = ECWQuestMutationActionType::ConsumeHook; return true; }
		return false;
	}

	static bool ParseStructuredPredicateJson(const TSharedPtr<FJsonObject>& Obj, FCWStructuredPredicate& OutPred, FString& OutError)
	{
		if (!Obj.IsValid())
		{
			OutError = TEXT("谓词对象无效");
			return false;
		}
		FString OpStr;
		if (!Obj->TryGetStringField(TEXT("Op"), OpStr) || !UCWActionValidator::ParsePredicateOpStrict(OpStr, OutPred.Op))
		{
			OutError = FString::Printf(TEXT("非法封闭谓词 Op: %s"), *OpStr);
			return false;
		}
		FString S;
		if (Obj->TryGetStringField(TEXT("SubjectID"), S)) { OutPred.SubjectID = S.IsEmpty() ? NAME_None : FName(*S); }
		if (Obj->TryGetStringField(TEXT("TargetID"), S))  { OutPred.TargetID  = S.IsEmpty() ? NAME_None : FName(*S); }
		if (Obj->TryGetStringField(TEXT("TagOrKey"), S))  { OutPred.TagOrKey  = S.IsEmpty() ? NAME_None : FName(*S); }
		if (Obj->TryGetStringField(TEXT("ExpectedValue"), S)) { OutPred.ExpectedValue = S; }
		double ThresholdNum = 1.0;
		if (Obj->TryGetNumberField(TEXT("Threshold"), ThresholdNum))
		{
			OutPred.Threshold = FMath::RoundToInt(ThresholdNum);
		}
		bool bNegate = false;
		if (Obj->TryGetBoolField(TEXT("bNegate"), bNegate))
		{
			OutPred.bNegate = bNegate;
		}
		return true;
	}

	static bool ParsePredicateGroupsJson(const TSharedPtr<FJsonObject>& ParentObj, const TCHAR* FieldName, TArray<FCWPredicateGroup>& OutGroups, FString& OutError)
	{
		OutGroups.Reset();
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!ParentObj.IsValid() || !ParentObj->TryGetArrayField(FieldName, Arr) || !Arr)
		{
			return true;
		}
		for (const TSharedPtr<FJsonValue>& GrpVal : *Arr)
		{
			const TSharedPtr<FJsonObject>* GrpObj = nullptr;
			if (!GrpVal.IsValid() || !GrpVal->TryGetObject(GrpObj) || !GrpObj || !(*GrpObj).IsValid())
			{
				OutError = FString::Printf(TEXT("%s 包含非对象组"), FieldName);
				return false;
			}
			const TArray<TSharedPtr<FJsonValue>>* PredArr = nullptr;
			if (!(*GrpObj)->TryGetArrayField(TEXT("Predicates"), PredArr) || !PredArr || PredArr->Num() == 0)
			{
				OutError = FString::Printf(TEXT("%s 中存在空 Predicates 组"), FieldName);
				return false;
			}
			FCWPredicateGroup Group;
			for (const TSharedPtr<FJsonValue>& PVal : *PredArr)
			{
				const TSharedPtr<FJsonObject>* PObj = nullptr;
				if (!PVal.IsValid() || !PVal->TryGetObject(PObj) || !PObj || !(*PObj).IsValid())
				{
					OutError = FString::Printf(TEXT("%s 谓词项非法"), FieldName);
					return false;
				}
				FCWStructuredPredicate Pred;
				if (!ParseStructuredPredicateJson(*PObj, Pred, OutError))
				{
					return false;
				}
				Group.Predicates.Add(Pred);
			}
			OutGroups.Add(MoveTemp(Group));
		}
		return true;
	}

	static bool ParseInteractionHooksJson(const TSharedPtr<FJsonObject>& ActionObj, FName DefaultQuestID, TArray<FCWDynamicInteractionHook>& OutHooks, FString& OutError)
	{
		OutHooks.Reset();
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!ActionObj.IsValid() || !ActionObj->TryGetArrayField(TEXT("InteractionHooks"), Arr) || !Arr)
		{
			return true;
		}
		for (const TSharedPtr<FJsonValue>& HVal : *Arr)
		{
			const TSharedPtr<FJsonObject>* HObjPtr = nullptr;
			if (!HVal.IsValid() || !HVal->TryGetObject(HObjPtr) || !HObjPtr || !(*HObjPtr).IsValid())
			{
				OutError = TEXT("InteractionHooks 包含非法对象");
				return false;
			}
			const TSharedPtr<FJsonObject>& HObj = *HObjPtr;
			FCWDynamicInteractionHook Hook;
			FString S;
			if (HObj->TryGetStringField(TEXT("HookID"), S)) { Hook.HookID = FName(*S); }
			if (HObj->TryGetStringField(TEXT("QuestID"), S) && !S.IsEmpty())
			{
				Hook.QuestID = FName(*S);
			}
			else
			{
				Hook.QuestID = DefaultQuestID;
			}
			if (HObj->TryGetStringField(TEXT("TargetNPCOrPropID"), S)) { Hook.TargetNPCOrPropID = FName(*S); }
			if (HObj->TryGetStringField(TEXT("PlayerOptionLabel"), S))
			{
				Hook.PlayerOptionLabel = FText::FromString(S);
			}
			if (HObj->TryGetStringField(TEXT("ImmediateNPCReaction"), S))
			{
				Hook.ImmediateNPCReaction = FText::FromString(S);
			}
			if (HObj->TryGetStringField(TEXT("RequiredItemOrFactID"), S)) { Hook.RequiredItemOrFactID = S.IsEmpty() ? NAME_None : FName(*S); }
			if (HObj->TryGetStringField(TEXT("RequiredSkillName"), S)) { Hook.RequiredSkillName = S.IsEmpty() ? NAME_None : FName(*S); }
			double DCNum = 0.0;
			if (HObj->TryGetNumberField(TEXT("SkillCheckDC"), DCNum))
			{
				Hook.SkillCheckDC = FMath::Max(0, FMath::RoundToInt(DCNum));
			}
			bool bOneShot = true;
			if (HObj->TryGetBoolField(TEXT("bOneShot"), bOneShot)) { Hook.bOneShot = bOneShot; }

			const TSharedPtr<FJsonObject>* EffectObj = nullptr;
			if (HObj->TryGetObjectField(TEXT("OnSelectEffectPredicate"), EffectObj) && EffectObj && (*EffectObj).IsValid())
			{
				if (!ParseStructuredPredicateJson(*EffectObj, Hook.OnSelectEffectPredicate, OutError))
				{
					return false;
				}
			}
			if (!ParsePredicateGroupsJson(HObj, TEXT("InvalidationPredicateGroups"), Hook.InvalidationPredicateGroups, OutError))
			{
				return false;
			}
			OutHooks.Add(MoveTemp(Hook));
		}
		return true;
	}

	static bool IsEntityKnownInContent(const UCWContentRegistrySubsystem* Registry, const UCWWorldState* State, FName EntityID)
	{
		if (EntityID.IsNone() || EntityID == FName(TEXT("None")))
		{
			return false;
		}
		if (EntityID == FName(TEXT("Player")) || EntityID == FName(TEXT("Player_Inventory")))
		{
			return true;
		}
		if (State && (State->HasEntityHealth(EntityID) || State->HasContainer(EntityID) || State->GetDeadEntities().Contains(EntityID)))
		{
			return true;
		}
		if (!Registry)
		{
			return false;
		}
		return Registry->FindNPCSpec(EntityID) != nullptr
			|| Registry->FindZoneSpec(EntityID) != nullptr
			|| Registry->FindFactionSpec(EntityID) != nullptr
			|| Registry->FindItemSpec(EntityID) != nullptr
			|| Registry->FindPropSpec(EntityID) != nullptr;
	}

	static void GatherQuestBatchEntities(const FCWQuestMutationBatch& Batch, const FCWContentQuestFrameSpec* Frame, TSet<FName>& OutEntities)
	{
		if (!Batch.PrimaryQuestID.IsNone()) { OutEntities.Add(Batch.PrimaryQuestID); }
		if (Frame)
		{
			for (FName ID : Frame->InvolvedNPCs) { OutEntities.Add(ID); }
			for (FName ID : Frame->InvolvedFactions) { OutEntities.Add(ID); }
			for (FName ID : Frame->KeyItemTags) { OutEntities.Add(ID); }
			for (FName ID : Frame->KeyZones) { OutEntities.Add(ID); }
		}
		for (const FCWQuestMutationAction& Act : Batch.Actions)
		{
			if (!Act.ObjectiveID.IsNone()) { OutEntities.Add(Act.ObjectiveID); }
			if (!Act.HookID.IsNone()) { OutEntities.Add(Act.HookID); }
			auto CollectGroups = [&OutEntities](const TArray<FCWPredicateGroup>& Groups)
			{
				for (const FCWPredicateGroup& G : Groups)
				{
					for (const FCWStructuredPredicate& P : G.Predicates)
					{
						if (!P.SubjectID.IsNone()) { OutEntities.Add(P.SubjectID); }
						if (!P.TargetID.IsNone())  { OutEntities.Add(P.TargetID); }
						if (!P.TagOrKey.IsNone())  { OutEntities.Add(P.TagOrKey); }
					}
				}
			};
			CollectGroups(Act.NewObjective.CompletionPredicateGroups);
			CollectGroups(Act.NewObjective.InvalidationPredicateGroups);
			for (const FCWDynamicInteractionHook& Hook : Act.NewObjective.InteractionHooks)
			{
				if (!Hook.TargetNPCOrPropID.IsNone()) { OutEntities.Add(Hook.TargetNPCOrPropID); }
				if (!Hook.RequiredItemOrFactID.IsNone()) { OutEntities.Add(Hook.RequiredItemOrFactID); }
				CollectGroups(Hook.InvalidationPredicateGroups);
			}
		}
	}

	static bool IsEventCausalForDrift(const FGameplayTag& EventTag)
	{
		const FString Tag = EventTag.GetTagName().ToString();
		return Tag.StartsWith(TEXT("Act.Combat.Eliminated"))
			|| Tag.StartsWith(TEXT("Act.Combat.Death"))
			|| Tag.StartsWith(TEXT("Act.Item.Destroyed"))
			|| Tag.StartsWith(TEXT("Act.Gate."))
			|| Tag.StartsWith(TEXT("Act.Quest."))
			|| Tag.StartsWith(TEXT("Act.Faction."))
			|| Tag.StartsWith(TEXT("Act.Crime."));
	}

	static bool ValidatePredicatesForD2D3D4(
		const TArray<FCWPredicateGroup>& Groups,
		bool bAllowDeadEntitySubject,
		const UCWWorldState* State,
		const UCWContentRegistrySubsystem* Registry,
		const TSet<FName>& DestroyedItems,
		FCWQuestArbiterVerdict& OutVerdict)
	{
		for (const FCWPredicateGroup& Group : Groups)
		{
			if (Group.Predicates.Num() == 0)
			{
				OutVerdict.RejectReason = ECWCognitiveRejectReason::HookUnreachable;
				OutVerdict.FailedGateDimension = 4;
				OutVerdict.RejectDetail = TEXT("REJECT_HOOK_UNREACHABLE: 空 PredicateGroup 不可编译");
				return false;
			}
			for (const FCWStructuredPredicate& Pred : Group.Predicates)
			{
				if (Pred.Op == ECWPredicateOp::NPCBeliefMatches && Pred.SubjectID.IsNone())
				{
					OutVerdict.RejectReason = ECWCognitiveRejectReason::EpistemicLeak;
					OutVerdict.FailedGateDimension = 3;
					OutVerdict.RejectDetail = TEXT("REJECT_EPISTEMIC_LEAK: NPCBeliefMatches 必须显式指定 SubjectID");
					return false;
				}
				if (Pred.Op == ECWPredicateOp::ZoneFlagEquals && !UCWActionValidator::IsValidZoneFlagKey(Pred.TagOrKey))
				{
					OutVerdict.RejectReason = ECWCognitiveRejectReason::SchemaInvalid;
					OutVerdict.FailedGateDimension = 4;
					OutVerdict.RejectDetail = FString::Printf(TEXT("REJECT_SCHEMA_INVALID: 非法 ZoneFlag 键 %s"), *Pred.TagOrKey.ToString());
					return false;
				}
				if ((Pred.Op == ECWPredicateOp::FactionRelationGE ||
					 Pred.Op == ECWPredicateOp::FactionRelationLE ||
					 Pred.Op == ECWPredicateOp::EntityRelationGE) &&
					(Pred.Threshold < -100 || Pred.Threshold > 100))
				{
					OutVerdict.RejectReason = ECWCognitiveRejectReason::HardGateTargetInvalid;
					OutVerdict.FailedGateDimension = 2;
					OutVerdict.RejectDetail = FString::Printf(TEXT("D2 关系阈值越界 [-100,100]: %d"), Pred.Threshold);
					return false;
				}
				if ((Pred.Op == ECWPredicateOp::ZoneControlledBy || Pred.Op == ECWPredicateOp::ZoneFlagEquals) &&
					!Pred.SubjectID.IsNone() && Registry && !Registry->FindZoneSpec(Pred.SubjectID))
				{
					OutVerdict.RejectReason = ECWCognitiveRejectReason::HardGateTargetInvalid;
					OutVerdict.FailedGateDimension = 2;
					OutVerdict.RejectDetail = FString::Printf(TEXT("D2 区域不存在: %s"), *Pred.SubjectID.ToString());
					return false;
				}
				if (!bAllowDeadEntitySubject && Pred.Op != ECWPredicateOp::EntityDead)
				{
					if (!Pred.SubjectID.IsNone() && State->IsEntityDead(Pred.SubjectID))
					{
						OutVerdict.RejectReason = ECWCognitiveRejectReason::HardGateTargetInvalid;
						OutVerdict.FailedGateDimension = 2;
						OutVerdict.RejectDetail = FString::Printf(TEXT("D2 物理真值违规: 目标 %s 已死亡"), *Pred.SubjectID.ToString());
						return false;
					}
					if (!Pred.TargetID.IsNone() && State->IsEntityDead(Pred.TargetID))
					{
						OutVerdict.RejectReason = ECWCognitiveRejectReason::HardGateTargetInvalid;
						OutVerdict.FailedGateDimension = 2;
						OutVerdict.RejectDetail = FString::Printf(TEXT("D2 物理真值违规: Target %s 已死亡"), *Pred.TargetID.ToString());
						return false;
					}
				}
				if (!bAllowDeadEntitySubject && Pred.Op == ECWPredicateOp::ContainerHasItem && !Pred.bNegate &&
					DestroyedItems.Contains(Pred.TagOrKey))
				{
					OutVerdict.RejectReason = ECWCognitiveRejectReason::HardInvariantViolation;
					OutVerdict.FailedGateDimension = 3;
					OutVerdict.RejectDetail = FString::Printf(TEXT("REJECT_HARD_INVARIANT_VIOLATION: 已销毁物品 %s 不可被复原或交付"), *Pred.TagOrKey.ToString());
					return false;
				}
			}
		}
		return true;
	}
}

bool UCWActionValidator::ParsePredicateOpStrict(const FString& RawOp, ECWPredicateOp& OutOp)
{
	for (const CWActionValidatorDetail::FPredicateOpMapEntry& Entry : CWActionValidatorDetail::GClosedPredicateOps)
	{
		if (RawOp.Equals(Entry.Name, ESearchCase::IgnoreCase))
		{
			OutOp = Entry.Op;
			return true;
		}
	}
	return false;
}

bool UCWActionValidator::IsValidZoneFlagKey(FName FlagKey)
{
	const FString KeyStr = FlagKey.ToString();
	for (const TCHAR* Valid : CWActionValidatorDetail::GValidZoneFlagKeys)
	{
		if (KeyStr.Equals(Valid, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

bool UCWActionValidator::ParseQuestProposalJson(
	const FString& RawJson,
	FCWQuestMutationBatch& OutBatch,
	int64& OutSnapshotSeqID,
	bool& bOutAttemptedIsolatedBeliefWrite,
	FString& OutError)
{
	OutBatch = FCWQuestMutationBatch();
	OutSnapshotSeqID = 0;
	bOutAttemptedIsolatedBeliefWrite = false;
	OutError.Empty();

	const FString Cleaned = CWActionValidatorDetail::StripJsonFence(RawJson);
	TSharedPtr<FJsonObject> RootObj;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Cleaned);
	if (!FJsonSerializer::Deserialize(Reader, RootObj) || !RootObj.IsValid())
	{
		OutError = TEXT("QuestProposal JSON 反序列化失败");
		return false;
	}

	if (RootObj->HasField(TEXT("BeliefUpdates")) ||
		RootObj->HasField(TEXT("belief_updates")) ||
		RootObj->HasField(TEXT("NPCBeliefUpdates")) ||
		RootObj->HasField(TEXT("IsolatedNPCBeliefs")))
	{
		bOutAttemptedIsolatedBeliefWrite = true;
		OutError = TEXT("Pipeline A 严禁包含 IsolatedNPCBeliefs / BeliefUpdates 直接写入字段");
		return false;
	}

	FString QuestIDStr;
	if (!RootObj->TryGetStringField(TEXT("QuestID"), QuestIDStr) || QuestIDStr.IsEmpty())
	{
		OutError = TEXT("QuestProposal 缺失 QuestID");
		return false;
	}
	OutBatch.PrimaryQuestID = FName(*QuestIDStr);

	double EpochNum = 1.0;
	if (RootObj->TryGetNumberField(TEXT("QuestEpoch"), EpochNum))
	{
		OutBatch.ExpectedQuestEpoch = FMath::Max(1, FMath::RoundToInt(EpochNum));
	}

	double SeqNum = 0.0;
	if (RootObj->TryGetNumberField(TEXT("SnapshotSeqID"), SeqNum))
	{
		OutSnapshotSeqID = static_cast<int64>(FMath::RoundToDouble(SeqNum));
	}

	const TArray<TSharedPtr<FJsonValue>>* ActionsArr = nullptr;
	if (!RootObj->TryGetArrayField(TEXT("Actions"), ActionsArr) || !ActionsArr)
	{
		OutError = TEXT("QuestProposal 缺失 Actions 数组");
		return false;
	}

	for (const TSharedPtr<FJsonValue>& ActVal : *ActionsArr)
	{
		const TSharedPtr<FJsonObject>* ActObjPtr = nullptr;
		if (!ActVal.IsValid() || !ActVal->TryGetObject(ActObjPtr) || !ActObjPtr || !(*ActObjPtr).IsValid())
		{
			OutError = TEXT("Actions 数组包含非对象元素");
			return false;
		}
		const TSharedPtr<FJsonObject>& ActObj = *ActObjPtr;

		FString ActionTypeStr;
		if (!ActObj->TryGetStringField(TEXT("ActionType"), ActionTypeStr) || ActionTypeStr.IsEmpty())
		{
			OutError = TEXT("Action 缺失 ActionType");
			return false;
		}
		if (ActionTypeStr.Equals(TEXT("SetIsolatedNPCBelief"), ESearchCase::IgnoreCase) ||
			ActionTypeStr.Equals(TEXT("UpdateNPCBelief"), ESearchCase::IgnoreCase) ||
			ActionTypeStr.Equals(TEXT("MutateNPCBelief"), ESearchCase::IgnoreCase))
		{
			bOutAttemptedIsolatedBeliefWrite = true;
			OutError = FString::Printf(TEXT("Pipeline A 严禁执行 %s"), *ActionTypeStr);
			return false;
		}

		FCWQuestMutationAction Act;
		if (!CWActionValidatorDetail::ParseQuestActionType(ActionTypeStr, Act.ActionType))
		{
			OutError = FString::Printf(TEXT("未知 ActionType: %s"), *ActionTypeStr);
			return false;
		}

		FString S;
		Act.QuestID = ActObj->TryGetStringField(TEXT("QuestID"), S) && !S.IsEmpty() ? FName(*S) : OutBatch.PrimaryQuestID;
		if (ActObj->TryGetStringField(TEXT("ObjectiveID"), S) && !S.IsEmpty())
		{
			Act.ObjectiveID = FName(*S);
			Act.NewObjective.ObjectiveID = FName(*S);
		}
		else if (ActObj->TryGetStringField(TEXT("TargetID"), S) && !S.IsEmpty())
		{
			Act.ObjectiveID = FName(*S);
		}
		if (ActObj->TryGetStringField(TEXT("HookID"), S) && !S.IsEmpty())
		{
			Act.HookID = FName(*S);
		}
		if (ActObj->TryGetStringField(TEXT("ResolutionOutcomeTag"), S) && !S.IsEmpty())
		{
			Act.ResolutionOutcomeTag = FName(*S);
		}
		ActObj->TryGetStringField(TEXT("ReasonOrSummary"), Act.ReasonOrSummary);
		if (ActObj->TryGetStringField(TEXT("LogSummary"), S))
		{
			Act.NewObjective.LogSummary = FText::FromString(S);
			if (Act.ReasonOrSummary.IsEmpty())
			{
				Act.ReasonOrSummary = S;
			}
		}

		if (ActObj->TryGetStringField(TEXT("JumpablePolicy"), S))
		{
			Act.NewObjective.JumpablePolicy = UCWQuestWebSubsystem::ParseJumpablePolicy(FName(*S));
		}
		Act.NewObjective.bIsDynamic = (Act.ActionType == ECWQuestMutationActionType::AddDynamicObjective);
		Act.NewObjective.State = ECWQuestObjectiveState::Active;

		if (!CWActionValidatorDetail::ParsePredicateGroupsJson(ActObj, TEXT("CompletionPredicateGroups"), Act.NewObjective.CompletionPredicateGroups, OutError))
		{
			return false;
		}
		if (!CWActionValidatorDetail::ParsePredicateGroupsJson(ActObj, TEXT("InvalidationPredicateGroups"), Act.NewObjective.InvalidationPredicateGroups, OutError))
		{
			return false;
		}
		if (!CWActionValidatorDetail::ParseInteractionHooksJson(ActObj, OutBatch.PrimaryQuestID, Act.NewObjective.InteractionHooks, OutError))
		{
			return false;
		}

		OutBatch.Actions.Add(MoveTemp(Act));
	}

	const TArray<TSharedPtr<FJsonValue>>* SignalsArr = nullptr;
	if (RootObj->TryGetArrayField(TEXT("CrossQuestSignals"), SignalsArr) && SignalsArr)
	{
		for (const TSharedPtr<FJsonValue>& SigVal : *SignalsArr)
		{
			const TSharedPtr<FJsonObject>* SigObjPtr = nullptr;
			if (SigVal.IsValid() && SigVal->TryGetObject(SigObjPtr) && SigObjPtr && (*SigObjPtr).IsValid())
			{
				FCWCrossQuestSignal Sig;
				FString S;
				if ((*SigObjPtr)->TryGetStringField(TEXT("TargetQuestID"), S)) { Sig.TargetQuestID = FName(*S); }
				if ((*SigObjPtr)->TryGetStringField(TEXT("SignalTag"), S))     { Sig.SignalTag = FName(*S); }
				if (!(*SigObjPtr)->TryGetStringField(TEXT("Summary"), Sig.Summary))
				{
					(*SigObjPtr)->TryGetStringField(TEXT("PayloadSummary"), Sig.Summary);
				}
				OutBatch.CrossQuestSignals.Add(MoveTemp(Sig));
			}
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* VisArr = nullptr;
	if (RootObj->TryGetArrayField(TEXT("VisibilityHooks"), VisArr) && VisArr)
	{
		for (const TSharedPtr<FJsonValue>& VVal : *VisArr)
		{
			const TSharedPtr<FJsonObject>* VObjPtr = nullptr;
			if (VVal.IsValid() && VVal->TryGetObject(VObjPtr) && VObjPtr && (*VObjPtr).IsValid())
			{
				FCWVisibilityHook VH;
				FString S;
				if ((*VObjPtr)->TryGetStringField(TEXT("FactTag"), S))         { VH.FactTag = FName(*S); }
				if ((*VObjPtr)->TryGetStringField(TEXT("ZoneID"), S))          { VH.ZoneID = FName(*S); }
				if ((*VObjPtr)->TryGetStringField(TEXT("WitnessCriteria"), S)) { VH.WitnessCriteria = FName(*S); }
				OutBatch.VisibilityHooks.Add(MoveTemp(VH));
			}
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* FactsArr = nullptr;
	if (RootObj->TryGetArrayField(TEXT("FactsToCommit"), FactsArr) && FactsArr)
	{
		for (const TSharedPtr<FJsonValue>& FVal : *FactsArr)
		{
			const TSharedPtr<FJsonObject>* FObjPtr = nullptr;
			if (FVal.IsValid() && FVal->TryGetObject(FObjPtr) && FObjPtr && (*FObjPtr).IsValid())
			{
				FCWSemanticEntry Entry;
				FString S;
				if ((*FObjPtr)->TryGetStringField(TEXT("Key"), S) && !S.IsEmpty())
				{
					if (S.StartsWith(TEXT("Belief.")) || S.StartsWith(TEXT("Suspect.")))
					{
						bOutAttemptedIsolatedBeliefWrite = true;
						OutError = FString::Printf(TEXT("Pipeline A FactsToCommit 严禁直接写入 NPC 信念键 %s"), *S);
						return false;
					}
					Entry.EntryID = FName(*S);
					FString ValStr;
					if ((*FObjPtr)->TryGetStringField(TEXT("Value"), ValStr))
					{
						Entry.DisplayName = FText::FromString(ValStr);
					}
					OutBatch.FactsToCommit.Add(MoveTemp(Entry));
				}
			}
		}
	}

	return true;
}

FCWQuestArbiterVerdict UCWActionValidator::ValidateQuestArbiterProposal(
	const UCWWorldState* State,
	const UCWQuestWebSubsystem* QuestWeb,
	int64 ExpectedSnapshotSeqID,
	const FString& RawJsonOrEmpty,
	const FCWQuestMutationBatch* PreParsedBatch,
	int32 ExpectedQuestEpoch)
{
	FCWQuestArbiterVerdict Verdict;
	Verdict.bApproved = false;
	Verdict.SnapshotSeqID = ExpectedSnapshotSeqID;

	if (!State || !QuestWeb)
	{
		Verdict.RejectReason = ECWCognitiveRejectReason::HardGateTargetInvalid;
		Verdict.FailedGateDimension = 2;
		Verdict.RejectDetail = TEXT("WorldState 或 QuestWebSubsystem 为空");
		return Verdict;
	}

	FCWQuestMutationBatch Batch;
	int64 ProposalSeqID = ExpectedSnapshotSeqID;
	if (PreParsedBatch)
	{
		Batch = *PreParsedBatch;
	}
	else
	{
		bool bTriedIsolatedWrite = false;
		FString ParseErr;
		if (!ParseQuestProposalJson(RawJsonOrEmpty, Batch, ProposalSeqID, bTriedIsolatedWrite, ParseErr))
		{
			Verdict.RejectReason = bTriedIsolatedWrite
				? ECWCognitiveRejectReason::EpistemicLeak
				: ECWCognitiveRejectReason::SchemaInvalid;
			Verdict.FailedGateDimension = bTriedIsolatedWrite ? 3 : 4;
			Verdict.RejectDetail = ParseErr;
			return Verdict;
		}
	}

	if (ExpectedQuestEpoch > 0)
	{
		Batch.ExpectedQuestEpoch = ExpectedQuestEpoch;
	}

	Verdict.ParsedBatch = Batch;
	Verdict.SnapshotSeqID = (ProposalSeqID > 0) ? ProposalSeqID : ExpectedSnapshotSeqID;

	const FCWQuestRuntimeState* Runtime = State->FindQuestState(Batch.PrimaryQuestID);
	const FCWContentQuestFrameSpec* Frame = QuestWeb->FindQuestFrameSpec(Batch.PrimaryQuestID);
	if (!Runtime && !Frame)
	{
		Verdict.RejectReason = ECWCognitiveRejectReason::HardGateTargetInvalid;
		Verdict.FailedGateDimension = 2;
		Verdict.RejectDetail = FString::Printf(TEXT("未知任务 ID: %s"), *Batch.PrimaryQuestID.ToString());
		return Verdict;
	}

	// =========================================================================
	// D1: Temporal Consistency (QuestEpoch + SeqID 环形事件窗漂移检测)
	// =========================================================================
	if (Runtime && Batch.ExpectedQuestEpoch > 0 && Runtime->QuestEpoch != Batch.ExpectedQuestEpoch)
	{
		Verdict.RejectReason = ECWCognitiveRejectReason::StaleEpochDropped;
		Verdict.FailedGateDimension = 1;
		Verdict.RejectDetail = FString::Printf(
			TEXT("STALE_EPOCH_DROPPED: Quest %s ProposalEpoch=%d != RuntimeEpoch=%d"),
			*Batch.PrimaryQuestID.ToString(), Batch.ExpectedQuestEpoch, Runtime->QuestEpoch);
		return Verdict;
	}

	const int64 CheckSeqID = (ExpectedSnapshotSeqID > 0) ? ExpectedSnapshotSeqID : ProposalSeqID;
	if (CheckSeqID > 0 && State->GetCurrentSeqID() > CheckSeqID)
	{
		bool bWindowEvicted = false;
		const TArray<FCWWorldEvent> DeltaEvents = State->GetEventsSinceSeqID(CheckSeqID, bWindowEvicted);
		if (bWindowEvicted)
		{
			Verdict.RejectReason = ECWCognitiveRejectReason::StaleWorldDrift;
			Verdict.FailedGateDimension = 1;
			Verdict.RejectDetail = FString::Printf(
				TEXT("STALE_WORLD_DRIFT: 环形事件窗已覆盖 SnapshotSeqID=%lld (CurrentSeq=%lld)"),
				CheckSeqID, State->GetCurrentSeqID());
			return Verdict;
		}

		TSet<FName> BatchEntities;
		CWActionValidatorDetail::GatherQuestBatchEntities(Batch, Frame, BatchEntities);
		for (const FCWWorldEvent& Ev : DeltaEvents)
		{
			if (!CWActionValidatorDetail::IsEventCausalForDrift(Ev.EventTag))
			{
				continue;
			}
			bool bTouchesBatch =
				BatchEntities.Contains(Ev.InstigatorID) ||
				BatchEntities.Contains(Ev.TargetID);
			if (!bTouchesBatch && !Ev.PayloadJSON.IsEmpty())
			{
				for (const FName& Entity : BatchEntities)
				{
					if (!Entity.IsNone() && Ev.PayloadJSON.Contains(Entity.ToString()))
					{
						bTouchesBatch = true;
						break;
					}
				}
			}
			if (bTouchesBatch)
			{
				Verdict.RejectReason = ECWCognitiveRejectReason::StaleWorldDrift;
				Verdict.FailedGateDimension = 1;
				Verdict.RejectDetail = FString::Printf(
					TEXT("STALE_WORLD_DRIFT: SeqID %lld->%lld 期间发生影响 %s 的世界变化 (%s -> %s)"),
					CheckSeqID, Ev.EventSeqID, *Batch.PrimaryQuestID.ToString(),
					*Ev.EventTag.GetTagName().ToString(), *Ev.TargetID.ToString());
				return Verdict;
			}
		}
	}

	const UCWContentRegistrySubsystem* Registry = UCWContentRegistrySubsystem::Get();

	// 收集已触发销毁公理的物品（Truth.<X>.Destroyed == true）
	TSet<FName> DestroyedItems;
	if (Registry)
	{
		for (const TPair<FName, FCWContentItemSpec>& KV : Registry->GetItemSpecMap())
		{
			const FCWContentItemSpec& Spec = KV.Value;
			if (!Spec.OnDestroyTruthKey.IsNone() &&
				State->GetWorldTruth(Spec.OnDestroyTruthKey).Equals(TEXT("true"), ESearchCase::IgnoreCase))
			{
				DestroyedItems.Add(Spec.ItemID);
			}
		}
	}

	// Build ObjectivePolicy lookup for Forbidden check
	auto IsObjectiveForbidden = [Runtime, Frame](FName ObjID) -> bool
	{
		if (ObjID.IsNone())
		{
			return false;
		}
		if (Runtime)
		{
			for (const FCWQuestObjectiveRecord& Rec : Runtime->Objectives)
			{
				if (Rec.ObjectiveID == ObjID)
				{
					return Rec.JumpablePolicy == ECWJumpablePolicy::Forbidden;
				}
			}
		}
		if (Frame)
		{
			for (const FCWContentQuestObjectiveSpec& Spec : Frame->Objectives)
			{
				if (Spec.ObjectiveID == ObjID)
				{
					return UCWQuestWebSubsystem::ParseJumpablePolicy(Spec.JumpablePolicy) == ECWJumpablePolicy::Forbidden;
				}
			}
		}
		return false;
	};

	// D3: Pipeline A 绝不可写入 Belief.* / Truth.* 越界键
	for (const FCWSemanticEntry& Fact : Batch.FactsToCommit)
	{
		const FString K = Fact.EntryID.ToString();
		const FString Val = Fact.DisplayName.ToString();
		if (K.StartsWith(TEXT("Belief.")) || K.StartsWith(TEXT("Suspect.")))
		{
			Verdict.RejectReason = ECWCognitiveRejectReason::EpistemicLeak;
			Verdict.FailedGateDimension = 3;
			Verdict.RejectDetail = FString::Printf(TEXT("REJECT_EPISTEMIC_LEAK: FactsToCommit 禁止直接写入 NPC 信念 %s"), *K);
			return Verdict;
		}
		if (K.StartsWith(TEXT("Truth.")) && K.EndsWith(TEXT(".Destroyed")) &&
			Val.Equals(TEXT("false"), ESearchCase::IgnoreCase) &&
			State->GetWorldTruth(Fact.EntryID).Equals(TEXT("true"), ESearchCase::IgnoreCase))
		{
			Verdict.RejectReason = ECWCognitiveRejectReason::HardInvariantViolation;
			Verdict.FailedGateDimension = 3;
			Verdict.RejectDetail = FString::Printf(TEXT("REJECT_HARD_INVARIANT_VIOLATION: 不可篡改已销毁真值 %s"), *K);
			return Verdict;
		}
	}

	for (const FCWVisibilityHook& VH : Batch.VisibilityHooks)
	{
		const FString FactStr = VH.FactTag.ToString();
		if (VH.FactTag.IsNone() || FactStr.StartsWith(TEXT("Belief.")) || FactStr.StartsWith(TEXT("Suspect.")))
		{
			Verdict.RejectReason = ECWCognitiveRejectReason::EpistemicLeak;
			Verdict.FailedGateDimension = 3;
			Verdict.RejectDetail = FString::Printf(TEXT("REJECT_EPISTEMIC_LEAK: VisibilityHook 非法标签 %s"), *FactStr);
			return Verdict;
		}
		if (!VH.ZoneID.IsNone() && Registry && !Registry->FindZoneSpec(VH.ZoneID))
		{
			Verdict.RejectReason = ECWCognitiveRejectReason::HardGateTargetInvalid;
			Verdict.FailedGateDimension = 2;
			Verdict.RejectDetail = FString::Printf(TEXT("D2 VisibilityHook 区域不存在: %s"), *VH.ZoneID.ToString());
			return Verdict;
		}
	}

	// D2 + D3 + D4 Per-Action 门禁校验
	for (const FCWQuestMutationAction& Act : Batch.Actions)
	{
		if (Act.ActionType == ECWQuestMutationActionType::SkipObjective ||
			Act.ActionType == ECWQuestMutationActionType::InvalidateObjective)
		{
			if (IsObjectiveForbidden(Act.ObjectiveID))
			{
				Verdict.RejectReason = ECWCognitiveRejectReason::ForbiddenNodeViolation;
				Verdict.FailedGateDimension = 3;
				Verdict.RejectDetail = FString::Printf(
					TEXT("REJECT_FORBIDDEN_NODE_VIOLATION: Forbidden 节点 %s 严禁被跳步或绕过"),
					*Act.ObjectiveID.ToString());
				return Verdict;
			}
		}

		if (Act.ActionType == ECWQuestMutationActionType::ResolveQuest && Runtime)
		{
			for (const FCWQuestObjectiveRecord& Obj : Runtime->Objectives)
			{
				if (Obj.JumpablePolicy == ECWJumpablePolicy::Forbidden &&
					Obj.State != ECWQuestObjectiveState::Completed)
				{
					Verdict.RejectReason = ECWCognitiveRejectReason::ForbiddenNodeViolation;
					Verdict.FailedGateDimension = 3;
					Verdict.RejectDetail = FString::Printf(
						TEXT("REJECT_FORBIDDEN_NODE_VIOLATION: 存在未完成的 Forbidden 节点 %s，禁止直接 ResolveQuest"),
						*Obj.ObjectiveID.ToString());
					return Verdict;
				}
			}
		}

		if (Act.ActionType == ECWQuestMutationActionType::AddDynamicObjective)
		{
			const FName DynObjID = !Act.NewObjective.ObjectiveID.IsNone() ? Act.NewObjective.ObjectiveID : Act.ObjectiveID;
			if (DynObjID.IsNone())
			{
				Verdict.RejectReason = ECWCognitiveRejectReason::HookUnreachable;
				Verdict.FailedGateDimension = 4;
				Verdict.RejectDetail = TEXT("REJECT_HOOK_UNREACHABLE: AddDynamicObjective 缺失 ObjectiveID");
				return Verdict;
			}
			if (Act.NewObjective.CompletionPredicateGroups.Num() == 0)
			{
				Verdict.RejectReason = ECWCognitiveRejectReason::HookUnreachable;
				Verdict.FailedGateDimension = 4;
				Verdict.RejectDetail = FString::Printf(
					TEXT("REJECT_HOOK_UNREACHABLE: 动态目标 %s 缺少 CompletionPredicateGroups"),
					*DynObjID.ToString());
				return Verdict;
			}
			if (!CWActionValidatorDetail::ValidatePredicatesForD2D3D4(
					Act.NewObjective.CompletionPredicateGroups, false, State, Registry, DestroyedItems, Verdict))
			{
				return Verdict;
			}
			if (!CWActionValidatorDetail::ValidatePredicatesForD2D3D4(
					Act.NewObjective.InvalidationPredicateGroups, true, State, Registry, DestroyedItems, Verdict))
			{
				return Verdict;
			}

			// D3 HardInvariants: 若任务框架声明阵营不可和解/不可结盟硬不变量且玩家与该阵营已彻底敌对 (Rep<=-50)，拦截强行正声望结盟动作
			if (Frame && Frame->HardInvariants.Num() > 0)
			{
				for (const FCWPredicateGroup& G : Act.NewObjective.CompletionPredicateGroups)
				{
					for (const FCWStructuredPredicate& P : G.Predicates)
					{
						if (P.Op == ECWPredicateOp::FactionRelationGE && P.Threshold > 0 &&
							State->GetFactionReputation(P.SubjectID) <= -50)
						{
							Verdict.RejectReason = ECWCognitiveRejectReason::HardInvariantViolation;
							Verdict.FailedGateDimension = 3;
							Verdict.RejectDetail = FString::Printf(
								TEXT("REJECT_HARD_INVARIANT_VIOLATION: 与阵营 %s 声望已跌破 -50 且存在 HardInvariants 约束，禁止正向结盟目标"),
								*P.SubjectID.ToString());
							return Verdict;
						}
					}
				}
			}

			for (const FCWDynamicInteractionHook& Hook : Act.NewObjective.InteractionHooks)
			{
				if (Hook.HookID.IsNone() || Hook.PlayerOptionLabel.IsEmpty() || Hook.TargetNPCOrPropID.IsNone())
				{
					Verdict.RejectReason = ECWCognitiveRejectReason::HookUnreachable;
					Verdict.FailedGateDimension = 4;
					Verdict.RejectDetail = TEXT("REJECT_HOOK_UNREACHABLE: InteractionHook 缺少 HookID / PlayerOptionLabel / TargetNPCOrPropID");
					return Verdict;
				}
				if (Hook.InvalidationPredicateGroups.Num() == 0)
				{
					Verdict.RejectReason = ECWCognitiveRejectReason::HookUnreachable;
					Verdict.FailedGateDimension = 4;
					Verdict.RejectDetail = FString::Printf(
						TEXT("REJECT_HOOK_UNREACHABLE: InteractionHook %s 缺少 InvalidationPredicateGroups (R2 强约束)"),
						*Hook.HookID.ToString());
					return Verdict;
				}
				if (State->IsEntityDead(Hook.TargetNPCOrPropID))
				{
					Verdict.RejectReason = ECWCognitiveRejectReason::HardGateTargetInvalid;
					Verdict.FailedGateDimension = 2;
					Verdict.RejectDetail = FString::Printf(
						TEXT("D2 物理真值违规: Hook %s 挂接了已死亡实体 %s"),
						*Hook.HookID.ToString(), *Hook.TargetNPCOrPropID.ToString());
					return Verdict;
				}
				if (!CWActionValidatorDetail::IsEntityKnownInContent(Registry, State, Hook.TargetNPCOrPropID))
				{
					Verdict.RejectReason = ECWCognitiveRejectReason::HardGateTargetInvalid;
					Verdict.FailedGateDimension = 2;
					Verdict.RejectDetail = FString::Printf(
						TEXT("D2 物理真值违规: Hook %s 目标实体 %s 不存在于当前场景或内容注册表"),
						*Hook.HookID.ToString(), *Hook.TargetNPCOrPropID.ToString());
					return Verdict;
				}
				if (!Hook.RequiredItemOrFactID.IsNone())
				{
					const FString ReqStr = Hook.RequiredItemOrFactID.ToString();
					if (ReqStr.StartsWith(TEXT("Item_")))
					{
						if (DestroyedItems.Contains(Hook.RequiredItemOrFactID))
						{
							Verdict.RejectReason = ECWCognitiveRejectReason::HardInvariantViolation;
							Verdict.FailedGateDimension = 3;
							Verdict.RejectDetail = FString::Printf(
								TEXT("REJECT_HARD_INVARIANT_VIOLATION: Hook %s 要求已销毁物品 %s"),
								*Hook.HookID.ToString(), *ReqStr);
							return Verdict;
						}
						if (Registry && Registry->FindItemSpec(Hook.RequiredItemOrFactID) == nullptr)
						{
							Verdict.RejectReason = ECWCognitiveRejectReason::HookUnreachable;
							Verdict.FailedGateDimension = 4;
							Verdict.RejectDetail = FString::Printf(
								TEXT("REJECT_HOOK_UNREACHABLE: Hook %s 引用未注册物品 %s"),
								*Hook.HookID.ToString(), *ReqStr);
							return Verdict;
						}
					}
				}

				if (Hook.OnSelectEffectPredicate.Op == ECWPredicateOp::NPCBeliefMatches &&
					Hook.OnSelectEffectPredicate.SubjectID.IsNone())
				{
					Verdict.RejectReason = ECWCognitiveRejectReason::EpistemicLeak;
					Verdict.FailedGateDimension = 3;
					Verdict.RejectDetail = FString::Printf(
						TEXT("REJECT_EPISTEMIC_LEAK: Hook %s OnSelectEffectPredicate(NPCBeliefMatches) 缺少 SubjectID"),
						*Hook.HookID.ToString());
					return Verdict;
				}

				if (!CWActionValidatorDetail::ValidatePredicatesForD2D3D4(
						Hook.InvalidationPredicateGroups, true, State, Registry, DestroyedItems, Verdict))
				{
					return Verdict;
				}
			}
		}
	}

	Verdict.bApproved = true;
	Verdict.RejectReason = ECWCognitiveRejectReason::Approved;
	Verdict.FailedGateDimension = 0;
	Verdict.RejectDetail = TEXT("APPROVED_4D_GATE");
	return Verdict;
}
