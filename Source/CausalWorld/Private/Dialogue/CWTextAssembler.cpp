// Copyright CausalWorld Project. All Rights Reserved.

#include "Dialogue/CWTextAssembler.h"

UCWTextAssembler::UCWTextAssembler()
{
	EnsureBuiltinTablesInitialized();
}

FName UCWTextAssembler::EmotionToName(ECWEmotion Emotion)
{
	switch (Emotion)
	{
	case ECWEmotion::Calm: return FName(TEXT("CALM"));
	case ECWEmotion::Cooperative: return FName(TEXT("COOPERATIVE"));
	case ECWEmotion::Defensive: return FName(TEXT("DEFENSIVE"));
	case ECWEmotion::Suspicious: return FName(TEXT("SUSPICIOUS"));
	case ECWEmotion::Alert: return FName(TEXT("ALERT"));
	case ECWEmotion::Fearful:
	case ECWEmotion::Panic: return FName(TEXT("FEARFUL"));
	case ECWEmotion::Greed: return FName(TEXT("GREED"));
	case ECWEmotion::Hostile:
	case ECWEmotion::Rage: return FName(TEXT("HOSTILE"));
	default: return FName(TEXT("CALM"));
	}
}

FName UCWTextAssembler::FeedbackToName(ECWFeedbackStance Feedback)
{
	switch (Feedback)
	{
	case ECWFeedbackStance::F_GrantAccess: return FName(TEXT("F_GRANT_ACCESS"));
	case ECWFeedbackStance::F_AskGap: return FName(TEXT("F_ASK_GAP"));
	case ECWFeedbackStance::F_BlackmailYield: return FName(TEXT("F_BLACKMAIL_YIELD"));
	case ECWFeedbackStance::F_ExposeLie: return FName(TEXT("F_EXPOSE_LIE"));
	case ECWFeedbackStance::F_DenyRule: return FName(TEXT("F_DENY_RULE"));
	case ECWFeedbackStance::F_RedirectAlt: return FName(TEXT("F_REDIRECT_ALT"));
	case ECWFeedbackStance::F_WrongNPC:
	default: return FName(TEXT("F_WRONG_NPC"));
	}
}

FName UCWTextAssembler::RationaleToName(ECWRationaleCode Rationale)
{
	switch (Rationale)
	{
	case ECWRationaleCode::R_None: return FName(TEXT("R_NONE"));
	case ECWRationaleCode::R_MissingEvidenceOrItem: return FName(TEXT("R_MISSING_EVIDENCE_OR_ITEM"));
	case ECWRationaleCode::R_UnmetPrerequisite: return FName(TEXT("R_UNMET_PREREQUISITE"));
	case ECWRationaleCode::R_LowDisposition: return FName(TEXT("R_LOW_DISPOSITION"));
	case ECWRationaleCode::R_ContradictsBelief: return FName(TEXT("R_CONTRADICTS_BELIEF"));
	case ECWRationaleCode::R_InsufficientResources: return FName(TEXT("R_INSUFFICIENT_RESOURCES"));
	case ECWRationaleCode::R_UnauthorizedAction: return FName(TEXT("R_UNAUTHORIZED_ACTION"));
	case ECWRationaleCode::G_MissIdentityLink: return FName(TEXT("G_MISS_IDENTITY_LINK"));
	case ECWRationaleCode::G_MissLethalState: return FName(TEXT("G_MISS_LETHAL_STATE"));
	case ECWRationaleCode::G_MissAuthSeal: return FName(TEXT("G_MISS_AUTH_SEAL"));
	case ECWRationaleCode::G_ReasonRankFear: return FName(TEXT("G_REASON_RANK_FEAR"));
	case ECWRationaleCode::G_ReasonSelfGuilt: return FName(TEXT("G_REASON_SELF_GUILT"));
	case ECWRationaleCode::G_ReasonNoJurisdiction:
	default: return FName(TEXT("G_REASON_NO_JURISDICTION"));
	}
}

FName UCWTextAssembler::VerbToName(ECWWorldVerb Verb)
{
	switch (Verb)
	{
	case ECWWorldVerb::GrantAccess: return FName(TEXT("Verb.GrantAccess"));
	case ECWWorldVerb::TransferItem: return FName(TEXT("Verb.TransferItem"));
	case ECWWorldVerb::InspectTarget: return FName(TEXT("Verb.InspectTarget"));
	case ECWWorldVerb::DispatchMove: return FName(TEXT("Verb.DispatchMove"));
	case ECWWorldVerb::ModifyRelation: return FName(TEXT("Verb.ModifyRelation"));
	case ECWWorldVerb::EngageHostile: return FName(TEXT("Verb.EngageHostile"));
	case ECWWorldVerb::PerformService: return FName(TEXT("Verb.PerformService"));
	case ECWWorldVerb::UpdateBelief: return FName(TEXT("Verb.UpdateBelief"));
	case ECWWorldVerb::None:
	default: return FName(TEXT("Verb.None"));
	}
}

void UCWTextAssembler::EnsureBuiltinTablesInitialized()
{
	if (bTablesInitialized)
	{
		return;
	}
	bTablesInitialized = true;

	auto AddEntity = [&](const TCHAR* ID, const TCHAR* Name, const TCHAR* Ref, const TCHAR* Pron)
	{
		FCWEntityDisplayNameRow Row;
		Row.EntityID = FName(ID);
		Row.DisplayName = Name;
		Row.RefPhrase = Ref;
		Row.Pronoun = Pron;
		BuiltinEntities.Add(Row.EntityID, Row);
	};

	AddEntity(TEXT("NPC_InquisitorVael"), TEXT("裁判官·维尔"), TEXT("裁判官大人"), TEXT("他"));
	AddEntity(TEXT("NPC_AbbotCorvus"), TEXT("院长·科沃斯"), TEXT("科沃斯院长"), TEXT("他"));
	AddEntity(TEXT("NPC_ApothecaryNera"), TEXT("草药商·涅拉"), TEXT("涅拉"), TEXT("她"));
	AddEntity(TEXT("NPC_CaravanMasterDorn"), TEXT("商队领队·多恩"), TEXT("多恩"), TEXT("他"));
	AddEntity(TEXT("Item_SedativeVial"), TEXT("残余毒药瓶"), TEXT("这瓶毒药"), TEXT("它"));
	AddEntity(TEXT("Item_CipherBox"), TEXT("王室加密铁匣"), TEXT("那只铁匣"), TEXT("它"));
	AddEntity(TEXT("Item_BlankDecoyBox"), TEXT("同款空木匣"), TEXT("这只木匣"), TEXT("它"));
	AddEntity(TEXT("Item_CellarLedger"), TEXT("地窖私酒账本"), TEXT("这本私酒账"), TEXT("它"));
	AddEntity(TEXT("Item_AconiteResidue"), TEXT("乌头碱残粉"), TEXT("这包毒粉"), TEXT("它"));
	AddEntity(TEXT("Item_ApothecaryNote"), TEXT("药房出库单"), TEXT("这张出库单"), TEXT("它"));
	AddEntity(TEXT("Item_FakePlagueNote"), TEXT("伪造疫病诊断书"), TEXT("这份诊断书"), TEXT("它"));
	AddEntity(TEXT("Item_LockpickSet"), TEXT("万能开锁工具"), TEXT("这套开锁器"), TEXT("它"));
	AddEntity(TEXT("Item_RoyalPass"), TEXT("王室特许路条"), TEXT("这份王室路条"), TEXT("它"));
	AddEntity(TEXT("Item_BellTowerKey"), TEXT("钟楼暗道铜匙"), TEXT("那把铜匙"), TEXT("它"));
	AddEntity(TEXT("Zone_ApothecaryCellar"), TEXT("药房地窖"), TEXT("楼下地窖"), TEXT("那里"));
	AddEntity(TEXT("Gate_StableExit"), TEXT("马厩撤离大门"), TEXT("马厩大门"), TEXT("那里"));
	AddEntity(TEXT("Gate_BellTowerSecret"), TEXT("钟楼暗门"), TEXT("钟楼暗门"), TEXT("那里"));
	AddEntity(TEXT("Gate_CellarVent"), TEXT("地窖通风栅栏"), TEXT("通风暗道"), TEXT("那里"));

	auto AddL1 = [&](const TCHAR* RowId, int32 Prio, const TCHAR* NPC, const TCHAR* F, const TCHAR* R, const TCHAR* X, const TCHAR* Pool)
	{
		FCWDialogueL1HeroRow Row;
		Row.Priority = Prio;
		Row.NPC_ID = FName(NPC);
		Row.Match_F = FName(F);
		Row.Match_R = FName(R);
		Row.Match_X = FName(X);
		Row.Text_Pool = Pool;
		BuiltinL1Rows.Add(TPair<FName, FCWDialogueL1HeroRow>(FName(RowId), Row));
	};

	// L1 高光精准命中池 (每句 <= 65 字)
	AddL1(TEXT("L1_Nera_PoisonTest"), 120, TEXT("NPC_ApothecaryNera"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("Item_SedativeVial"),
		TEXT("这气味错不了，是致命乌头碱！||这是极烈的乌头碱残液，信使绝非病死！"));
	AddL1(TEXT("L1_Nera_ForgeNote"), 120, TEXT("NPC_ApothecaryNera"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("Item_FakePlagueNote"),
		TEXT("别声张！疫病诊断书拿去，切勿供出我！||拿着这份诊断书快走，出事别提我的名字！"));
	AddL1(TEXT("L1_Vael_FakePass"), 115, TEXT("NPC_InquisitorVael"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("Item_RoyalPass"),
		TEXT("原是急症瘟疫，拿着路条速离修道院。||既如此便按疫病结案，持路条通行吧。"));
	AddL1(TEXT("L1_Vael_ExposeLie"), 130, TEXT("NPC_InquisitorVael"), TEXT("F_EXPOSE_LIE"), TEXT("R_CONTRADICTS_BELIEF"), TEXT("Item_FakePlagueNote"),
		TEXT("前面还说毒杀，现在又递疫病书？当场没收！||谎话连篇！伪造诊断书也敢呈堂，记罪加赏！"));
	AddL1(TEXT("L1_Vael_InspectAbbot"), 120, TEXT("NPC_InquisitorVael"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("NPC_AbbotCorvus"),
		TEXT("站着别动，我亲自过去搜搜{RefPhrase}！||敢在本官眼皮下生事？站住让我搜他口袋！"));
	AddL1(TEXT("L1_Vael_DispatchCellar"), 120, TEXT("NPC_InquisitorVael"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("Zone_ApothecaryCellar"),
		TEXT("私酒藏匿地窖？我这就下去彻查！||好大的胆子，等我亲赴地窖清点账本！"));
	AddL1(TEXT("L1_Vael_ArrestDorn"), 125, TEXT("NPC_InquisitorVael"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("NPC_CaravanMasterDorn"),
		TEXT("毒粉铁匣人赃并获！立刻拿下{RefPhrase}！||真凶就是{RefPhrase}！随我前去缉拿！"));
	AddL1(TEXT("L1_Dorn_ProvokeVael"), 125, TEXT("NPC_CaravanMasterDorn"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("NPC_InquisitorVael"),
		TEXT("维尔已经知情？老子先宰了那条鹰犬！||既然走漏风声，就先拿{RefPhrase}开刀！"));
	AddL1(TEXT("L1_Abbot_LedgerYield"), 120, TEXT("NPC_AbbotCorvus"), TEXT("F_BLACKMAIL_YIELD"), TEXT("G_REASON_SELF_GUILT"), TEXT("Item_BellTowerKey"),
		TEXT("住口！私酒账本千万收好，钟楼铜匙给你！||别让维尔看见，拿了铜匙从钟楼走吧！"));

	// Beat-2 物理结算专用高光池
	AddL1(TEXT("Beat2_InspectFound"), 140, TEXT("NPC_InquisitorVael"), TEXT("Beat2_Found"), TEXT("*"), TEXT("*"),
		TEXT("果然藏着毒物！来人，即刻拿下{RefPhrase}！||人赃并获！{RefPhrase}休想抵赖，束手就擒！"));
	AddL1(TEXT("Beat2_InspectClean"), 140, TEXT("NPC_InquisitorVael"), TEXT("Beat2_Clean"), TEXT("*"), TEXT("*"),
		TEXT("口袋干净得很……你敢空口消遣本官？||搜了个空！诬告之罪另计，赏金加倍！"));

	auto AddL2 = [&](const TCHAR* RowId, const TCHAR* NPC, const TCHAR* Seg, const TCHAR* K1, const TCHAR* K2, const TCHAR* ReqSlot, TArray<FString> Vars)
	{
		FCWDialogueL2MicroRow Row;
		Row.NPC_ID = FName(NPC);
		Row.Segment = FName(Seg);
		Row.Key_Primary = FName(K1);
		Row.Key_Secondary = FName(K2);
		Row.Require_Slot = FName(ReqSlot);
		Row.Variants = MoveTemp(Vars);
		BuiltinL2Rows.Add(TPair<FName, FCWDialogueL2MicroRow>(FName(RowId), Row));
	};

	// L2 Segment A: 情绪跳变触发 (首次或情绪变化时拼入)
	AddL2(TEXT("L2_A_Calm"), TEXT("*"), TEXT("Seg_A_Emotion"), TEXT("CALM"), TEXT("*"), TEXT(""),
		{ TEXT("（神色平静地注视着你）"), TEXT("（微微点头，语调平稳）") });
	AddL2(TEXT("L2_A_Coop"), TEXT("*"), TEXT("Seg_A_Emotion"), TEXT("COOPERATIVE"), TEXT("*"), TEXT(""),
		{ TEXT("（眉梢一挑，露出配合的笑意）"), TEXT("（压低声音，示意靠前说话）") });
	AddL2(TEXT("L2_A_Def"), TEXT("*"), TEXT("Seg_A_Emotion"), TEXT("DEFENSIVE"), TEXT("*"), TEXT(""),
		{ TEXT("（退后半步，神情戒备推诿）"), TEXT("（抱紧双臂，语气透出防备）") });
	AddL2(TEXT("L2_A_Susp"), TEXT("*"), TEXT("Seg_A_Emotion"), TEXT("SUSPICIOUS"), TEXT("*"), TEXT(""),
		{ TEXT("（眯起双眼，反复打量眼前动静）"), TEXT("（皱紧眉头，眼神充满怀疑）") });
	AddL2(TEXT("L2_A_Alert"), TEXT("*"), TEXT("Seg_A_Emotion"), TEXT("ALERT"), TEXT("*"), TEXT(""),
		{ TEXT("（手按腰间，目光如刃扫视四周）"), TEXT("（脸色骤沉，绷紧身躯戒备）") });
	AddL2(TEXT("L2_A_Fear"), TEXT("*"), TEXT("Seg_A_Emotion"), TEXT("FEARFUL"), TEXT("*"), TEXT(""),
		{ TEXT("（脸色煞白，冷汗顺着鬓角滑落）"), TEXT("（声音打颤，仓皇四顾）") });
	AddL2(TEXT("L2_A_Hostile"), TEXT("*"), TEXT("Seg_A_Emotion"), TEXT("HOSTILE"), TEXT("*"), TEXT(""),
		{ TEXT("（双目圆睁，杀意陡然暴涨）"), TEXT("（冷笑一声，厉声喝斥）") });

	// L2 Segment B: 裁决立场与理由码 (内聚量词称谓)
	AddL2(TEXT("L2_B_Grant"), TEXT("*"), TEXT("Seg_B_Verdict"), TEXT("F_GRANT_ACCESS"), TEXT("*"), TEXT(""),
		{ TEXT("条件妥当，{RefPhrase}之事就此准行。"), TEXT("既已核实，便依你所请办理。") });
	AddL2(TEXT("L2_B_AskGap"), TEXT("*"), TEXT("Seg_B_Verdict"), TEXT("F_ASK_GAP"), TEXT("R_MISSING_EVIDENCE_OR_ITEM"), TEXT(""),
		{ TEXT("空口无凭，拿来实在的物证再说。"), TEXT("单凭这点线索远远不够定案，再去查清楚。") });
	AddL2(TEXT("L2_B_DenyAuth"), TEXT("*"), TEXT("Seg_B_Verdict"), TEXT("F_DENY_RULE"), TEXT("R_UNAUTHORIZED_ACTION"), TEXT(""),
		{ TEXT("这超出了我的职权范围，休得强人所难。"), TEXT("我无权替你办这种差事，请另寻他处。") });
	AddL2(TEXT("L2_B_DenyCoins"), TEXT("*"), TEXT("Seg_B_Verdict"), TEXT("F_DENY_RULE"), TEXT("R_INSUFFICIENT_RESOURCES"), TEXT(""),
		{ TEXT("你口袋里的银币还不够数，恕不赊账。"), TEXT("筹码分量太轻，银币凑齐再来交易。") });
	AddL2(TEXT("L2_B_ExposeLie"), TEXT("*"), TEXT("Seg_B_Verdict"), TEXT("F_EXPOSE_LIE"), TEXT("*"), TEXT(""),
		{ TEXT("休想空手套白狼，这里可没有你要的东西！"), TEXT("前后矛盾的鬼话也想瞒过我？") });
	AddL2(TEXT("L2_B_Redirect"), TEXT("*"), TEXT("Seg_B_Verdict"), TEXT("F_REDIRECT_ALT"), TEXT("*"), TEXT(""),
		{ TEXT("既已毁去物证，那条路便行不通了，另寻他法脱身吧。"), TEXT("密匣既已烧毁，别再纠缠此事，另觅出路。") });
	AddL2(TEXT("L2_B_WrongNPC"), TEXT("*"), TEXT("Seg_B_Verdict"), TEXT("F_WRONG_NPC"), TEXT("*"), TEXT(""),
		{ TEXT("这事不归我管，你找错对象了。"), TEXT("此间事务与我无关，另问他人去。") });

	// L2 Segment C: 两拍 Beat 1 短祈使句 (2~8字，Verb.None 时省略)
	AddL2(TEXT("L2_C_Inspect"), TEXT("*"), TEXT("Seg_C_Beat1_Imperative"), TEXT("Verb.InspectTarget"), TEXT("*"), TEXT(""),
		{ TEXT("站着别动，我过去查验。"), TEXT("先别走，我去搜{Pronoun}。") });
	AddL2(TEXT("L2_C_Move"), TEXT("*"), TEXT("Seg_C_Beat1_Imperative"), TEXT("Verb.DispatchMove"), TEXT("*"), TEXT(""),
		{ TEXT("我这就过去看看。"), TEXT("跟紧些，我过去巡查。") });
	AddL2(TEXT("L2_C_Hostile"), TEXT("*"), TEXT("Seg_C_Beat1_Imperative"), TEXT("Verb.EngageHostile"), TEXT("*"), TEXT(""),
		{ TEXT("拿下{Pronoun}！"), TEXT("别让{Pronoun}跑了！") });
}

const FCWEntityDisplayNameRow* UCWTextAssembler::FindEntityRow(FName EntityID) const
{
	if (EntityDisplayNamesTable)
	{
		if (const FCWEntityDisplayNameRow* Found = EntityDisplayNamesTable->FindRow<FCWEntityDisplayNameRow>(EntityID, TEXT("TextAssembler"), false))
		{
			return Found;
		}
	}
	return BuiltinEntities.Find(EntityID);
}

int32 UCWTextAssembler::PickNonRepeatingVariant(FName RowID, int32 NumVariants, FCWNPCDialogueState& InOutState) const
{
	if (NumVariants <= 1)
	{
		return 0;
	}

	TArray<int32>& Recent = InOutState.RecentVariantQueue.FindOrAdd(RowID);
	int32 ChosenIdx = 0;
	for (int32 i = 0; i < NumVariants; ++i)
	{
		if (!Recent.Contains(i))
		{
			ChosenIdx = i;
			break;
		}
	}
	if (Recent.Contains(ChosenIdx))
	{
		ChosenIdx = (Recent.Last() + 1) % NumVariants;
	}

	Recent.Add(ChosenIdx);
	if (Recent.Num() > 3)
	{
		Recent.RemoveAt(0);
	}
	return ChosenIdx;
}

FString UCWTextAssembler::FormatTemplate(const FString& RawTemplate, FName TargetEntityID, FName ChipEntityID) const
{
	FName LookupID = (TargetEntityID != NAME_None && TargetEntityID != FName(TEXT("None"))) ? TargetEntityID : ChipEntityID;
	const FCWEntityDisplayNameRow* Row = FindEntityRow(LookupID);

	const FString DisplayName = Row ? Row->DisplayName : LookupID.ToString();
	const FString RefPhrase = Row ? Row->RefPhrase : TEXT("那件事");
	const FString Pronoun = Row ? Row->Pronoun : TEXT("他");

	FString Out = RawTemplate;
	Out.ReplaceInline(TEXT("{TargetName}"), *DisplayName);
	Out.ReplaceInline(TEXT("{TargetNPC}"), *DisplayName);
	Out.ReplaceInline(TEXT("{RefPhrase}"), *RefPhrase);
	Out.ReplaceInline(TEXT("{Pronoun}"), *Pronoun);
	return Out;
}

FString UCWTextAssembler::AssembleFromVerdict(
	FName NPCID,
	const FCWPostGateVerdict& Verdict,
	FName PrimaryChipID,
	FCWNPCDialogueState& InOutState)
{
	EnsureBuiltinTablesInitialized();

	const FCWSevenSlotOutput& S = Verdict.FinalSlots;
	const FName EName = EmotionToName(S.Emotion);
	const FName FNameKey = FeedbackToName(S.Feedback);
	const FName RName = RationaleToName(S.Rationale);
	const FName VName = VerbToName(S.Verb);

	// 规则 1：仅当情绪跳变或首次对话时拼入 A 段
	const bool bIncludeSegA = (InOutState.LastEmotion == NAME_None || InOutState.LastEmotion != EName);
	InOutState.LastEmotion = EName;

	// 记录两拍 PendingVerb
	if (Verdict.bRequiresTwoBeat)
	{
		InOutState.PendingVerb = VName;
	}
	else
	{
		InOutState.PendingVerb = NAME_None;
	}

	auto MatchesWildcard = [](FName Pattern, FName Actual) -> bool
	{
		return Pattern == FName(TEXT("*")) || Pattern == Actual;
	};

	// 1. 先检索 L1 精准高光表 (优先外部 DataTable，次选内建表)
	const FCWDialogueL1HeroRow* BestL1 = nullptr;
	FName BestL1RowID = NAME_None;
	int32 BestL1Score = -1;

	auto EvaluateL1Candidate = [&](FName RowID, const FCWDialogueL1HeroRow& Row)
	{
		if (!MatchesWildcard(Row.NPC_ID, NPCID) ||
			!MatchesWildcard(Row.Match_F, FNameKey) ||
			!MatchesWildcard(Row.Match_R, RName) ||
			!MatchesWildcard(Row.Match_X, S.TargetID))
		{
			return;
		}
		int32 Specificity = (Row.NPC_ID != FName(TEXT("*")) ? 8 : 0) +
			(Row.Match_F != FName(TEXT("*")) ? 4 : 0) +
			(Row.Match_R != FName(TEXT("*")) ? 2 : 0) +
			(Row.Match_X != FName(TEXT("*")) ? 1 : 0);
		int32 Score = Row.Priority * 16 + Specificity;
		if (Score > BestL1Score)
		{
			BestL1Score = Score;
			BestL1 = &Row;
			BestL1RowID = RowID;
		}
	};

	if (DialogueL1HeroTable)
	{
		for (const auto& Pair : DialogueL1HeroTable->GetRowMap())
		{
			if (const FCWDialogueL1HeroRow* Row = reinterpret_cast<const FCWDialogueL1HeroRow*>(Pair.Value))
			{
				EvaluateL1Candidate(Pair.Key, *Row);
			}
		}
	}
	for (const auto& Pair : BuiltinL1Rows)
	{
		EvaluateL1Candidate(Pair.Key, Pair.Value);
	}

	FString SegAText;
	if (bIncludeSegA)
	{
		for (const auto& Pair : BuiltinL2Rows)
		{
			if (Pair.Value.Segment == FName(TEXT("Seg_A_Emotion")) &&
				MatchesWildcard(Pair.Value.NPC_ID, NPCID) &&
				MatchesWildcard(Pair.Value.Key_Primary, EName) &&
				Pair.Value.Variants.Num() > 0)
			{
				const int32 Idx = PickNonRepeatingVariant(Pair.Key, Pair.Value.Variants.Num(), InOutState);
				SegAText = Pair.Value.Variants[Idx];
				break;
			}
		}
	}

	if (BestL1 && !BestL1->Text_Pool.IsEmpty())
	{
		TArray<FString> Pool;
		BestL1->Text_Pool.ParseIntoArray(Pool, TEXT("||"), true);
		if (Pool.Num() > 0)
		{
			const int32 VarIdx = PickNonRepeatingVariant(BestL1RowID, Pool.Num(), InOutState);
			const FString CoreText = FormatTemplate(Pool[VarIdx], S.TargetID, PrimaryChipID);
			return SegAText.IsEmpty() ? CoreText : FString::Printf(TEXT("%s %s"), *SegAText, *CoreText);
		}
	}

	// 2. L2 状态感知微模板拼接
	FString SegBText;
	int32 BestBScore = -1;
	FName BestBRowID = NAME_None;
	const FCWDialogueL2MicroRow* BestBRow = nullptr;

	auto EvalB = [&](FName RowID, const FCWDialogueL2MicroRow& Row)
	{
		if (Row.Segment != FName(TEXT("Seg_B_Verdict"))) return;
		if (!MatchesWildcard(Row.NPC_ID, NPCID) ||
			!MatchesWildcard(Row.Key_Primary, FNameKey) ||
			!MatchesWildcard(Row.Key_Secondary, RName) ||
			Row.Variants.Num() == 0)
		{
			return;
		}
		int32 Score = (Row.NPC_ID != FName(TEXT("*")) ? 4 : 0) +
			(Row.Key_Primary != FName(TEXT("*")) ? 2 : 0) +
			(Row.Key_Secondary != FName(TEXT("*")) ? 1 : 0);
		if (Score > BestBScore)
		{
			BestBScore = Score;
			BestBRow = &Row;
			BestBRowID = RowID;
		}
	};

	if (DialogueL2MicroTable)
	{
		for (const auto& Pair : DialogueL2MicroTable->GetRowMap())
		{
			if (const FCWDialogueL2MicroRow* Row = reinterpret_cast<const FCWDialogueL2MicroRow*>(Pair.Value))
			{
				EvalB(Pair.Key, *Row);
			}
		}
	}
	for (const auto& Pair : BuiltinL2Rows)
	{
		EvalB(Pair.Key, Pair.Value);
	}

	if (BestBRow)
	{
		const int32 Idx = PickNonRepeatingVariant(BestBRowID, BestBRow->Variants.Num(), InOutState);
		SegBText = FormatTemplate(BestBRow->Variants[Idx], S.TargetID, PrimaryChipID);
	}

	// 规则 3：两拍 Beat 1 前导祈使短句，Verb.None 时省略 C 段
	FString SegCText;
	if (S.Verb != ECWWorldVerb::None && Verdict.bRequiresTwoBeat)
	{
		for (const auto& Pair : BuiltinL2Rows)
		{
			if (Pair.Value.Segment == FName(TEXT("Seg_C_Beat1_Imperative")) &&
				MatchesWildcard(Pair.Value.Key_Primary, VName) &&
				Pair.Value.Variants.Num() > 0)
			{
				const int32 Idx = PickNonRepeatingVariant(Pair.Key, Pair.Value.Variants.Num(), InOutState);
				SegCText = FormatTemplate(Pair.Value.Variants[Idx], S.TargetID, PrimaryChipID);
				break;
			}
		}
	}

	// 3. L3 绝对兜底
	if (SegBText.IsEmpty())
	{
		SegBText = TEXT("我没法凭空答应这种要求，先把凭据拿出来。");
	}

	FString FinalOut = SegAText.IsEmpty() ? SegBText : FString::Printf(TEXT("%s %s"), *SegAText, *SegBText);
	if (!SegCText.IsEmpty())
	{
		FinalOut = FString::Printf(TEXT("%s %s"), *FinalOut, *SegCText);
	}
	return FinalOut;
}

FString UCWTextAssembler::AssembleBeat2Receipt(
	FName NPCID,
	FName ReceiptKey,
	FName TargetID,
	FCWNPCDialogueState& InOutState)
{
	EnsureBuiltinTablesInitialized();
	InOutState.PendingVerb = NAME_None;

	for (const auto& Pair : BuiltinL1Rows)
	{
		if ((Pair.Value.NPC_ID == NPCID || Pair.Value.NPC_ID == FName(TEXT("*"))) &&
			Pair.Value.Match_F == ReceiptKey)
		{
			TArray<FString> Pool;
			Pair.Value.Text_Pool.ParseIntoArray(Pool, TEXT("||"), true);
			if (Pool.Num() > 0)
			{
				const int32 Idx = PickNonRepeatingVariant(Pair.Key, Pool.Num(), InOutState);
				return FormatTemplate(Pool[Idx], TargetID, NAME_None);
			}
		}
	}
	return TEXT("查验完毕，按规矩办事。");
}
