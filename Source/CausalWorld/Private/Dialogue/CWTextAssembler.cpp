// Copyright CausalWorld Project. All Rights Reserved.

#include "Dialogue/CWTextAssembler.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

UCWTextAssembler::UCWTextAssembler()
{
	EnsureBuiltinTablesInitialized();
	LoadRuleDBFromCSV();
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
	AddEntity(TEXT("Gate_StudyDoor"), TEXT("偏殿书房门"), TEXT("偏殿书房门"), TEXT("那里"));
	AddEntity(TEXT("Gate_MainGate"), TEXT("修道院正门"), TEXT("修道院正门"), TEXT("那里"));
	AddEntity(TEXT("Zone_GreatHall"), TEXT("修道院大堂"), TEXT("大堂"), TEXT("那里"));
	AddEntity(TEXT("Zone_Courtyard"), TEXT("修道院中庭"), TEXT("中庭"), TEXT("那里"));
	AddEntity(TEXT("Zone_BellTower"), TEXT("钟楼礼拜堂"), TEXT("钟楼"), TEXT("那里"));
	AddEntity(TEXT("Zone_StableYard"), TEXT("北院马厩"), TEXT("马厩"), TEXT("那里"));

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

	// L1 高光精准命中池 (每句 <= 65 字，情景化覆盖全部核心 NPC 路由)
	AddL1(TEXT("L1_Nera_PoisonTest"), 120, TEXT("NPC_ApothecaryNera"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("Item_SedativeVial"),
		TEXT("这气味错不了，是致命乌头碱！信使绝非病死，你快拿着实锤去禀报维尔吧！||瓶底残液确是乌头碱剧毒！真凶用安神药瓶作掩护下了死手，千万别供出我。"));
	AddL1(TEXT("L1_Nera_ForgeNote"), 120, TEXT("NPC_ApothecaryNera"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("Item_FakePlagueNote"),
		TEXT("别声张！伪造疫病诊断书给你开好了，拿去糊弄维尔切勿供出我！||出库单和毒瓶的事算你抓住了把柄……这份诊断书拿去，出事别提我。"));
	AddL1(TEXT("L1_Nera_BuyLockpick"), 120, TEXT("NPC_ApothecaryNera"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("Item_LockpickSet"),
		TEXT("二十五枚银币点清了，这套【万能开锁工具】归你！记住正门大锁撬不开，去试试书房门或地窖铁栅吧。||银币收妥，【万能开锁工具】给你备好了。潜行避开耳目再动手撬锁，别惹裁判官盯上。"));
	AddL1(TEXT("L1_Nera_UnlockVent"), 120, TEXT("NPC_ApothecaryNera"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("Gate_CellarVent"),
		TEXT("十五枚银币收下了！地窖东角【潜行铁栅】的暗栓我已经松开，蹲下身钻出去就是山谷外！||按规矩办事——地窖通风铁栅的卡扣已经帮你挑开，潜行过去就能摸出修道院。"));
	AddL1(TEXT("L1_Nera_NoCoinsLockpick"), 115, TEXT("NPC_ApothecaryNera"), TEXT("F_ASK_GAP"), TEXT("R_INSUFFICIENT_RESOURCES"), TEXT("Item_LockpickSet"),
		TEXT("这套精工开锁工具实价二十五枚银币，少一个子儿都不卖，凑齐了再来找我。||你手头银币不够二十五枚，先去别处凑凑盘缠再来购置吧。"));
	AddL1(TEXT("L1_Nera_NoCoinsVent"), 115, TEXT("NPC_ApothecaryNera"), TEXT("F_ASK_GAP"), TEXT("R_INSUFFICIENT_RESOURCES"), TEXT("Gate_CellarVent"),
		TEXT("通风铁栅的门路费要十五枚银币，手头拮据就先去搜搜箱子吧，恕不赊欠。||十五枚银币才能打点开通地窖通风口，凑齐再来开口。"));
	AddL1(TEXT("L1_Nera_NoAuth"), 125, TEXT("NPC_ApothecaryNera"), TEXT("F_DENY_RULE"), TEXT("R_UNAUTHORIZED_ACTION"), TEXT("*"),
		TEXT("我只是个配药商贩，哪来的权力拿人办案？要指证或抓凶，找大堂里佩剑的裁判官维尔去！||别把裁判所的拿人差事推给我！我无权抓捕任何人，找维尔裁判官禀报才对。"));
	AddL1(TEXT("L1_Nera_AskGap"), 105, TEXT("NPC_ApothecaryNera"), TEXT("F_ASK_GAP"), TEXT("R_MISSING_EVIDENCE_OR_ITEM"), TEXT("*"),
		TEXT("想要我验毒，把从尸体旁找到的【残余毒药瓶】拿出来让我当面检视；要买开锁器或问通风口，凑齐银币再开口。||我这儿不接空口白话——验毒得见药瓶，买工具或借道拿银币来换。"));

	AddL1(TEXT("L1_Vael_FakePass"), 115, TEXT("NPC_InquisitorVael"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("Item_RoyalPass"),
		TEXT("原是急症瘟疫……既已出具药理诊断，本官便签发【王室特许路条】，速从马厩或正门离开吧！||既然确系突发疫病而非谋杀，手续齐全，拿着【王室特许路条】尽快离院。"));
	AddL1(TEXT("L1_Vael_ExposeLie"), 130, TEXT("NPC_InquisitorVael"), TEXT("F_EXPOSE_LIE"), TEXT("R_CONTRADICTS_BELIEF"), TEXT("Item_FakePlagueNote"),
		TEXT("先前已证实是乌头碱剧毒，现在竟拿伪造疫病诊断书糊弄本官？！当场没收，加计悬赏！||谎话连篇！信使明明中了乌头碱毒，你竟敢呈递伪造诊断书，即刻缉拿记罪！"));
	AddL1(TEXT("L1_Vael_InspectAbbot"), 120, TEXT("NPC_InquisitorVael"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("NPC_AbbotCorvus"),
		TEXT("站着别动！既有物证线索指向，本官这便亲自过去搜查{RefPhrase}！||敢在本官眼皮下私藏东西？待着别走，我去搜一搜{RefPhrase}的随身口袋！"));
	AddL1(TEXT("L1_Vael_InspectAbbotGap"), 115, TEXT("NPC_InquisitorVael"), TEXT("F_ASK_GAP"), TEXT("R_MISSING_EVIDENCE_OR_ITEM"), TEXT("NPC_AbbotCorvus"),
		TEXT("你想让我当众搜查{RefPhrase}？虽说疑点重重，至少拿出一条实在线索或物证再来指认！||空口无凭难服众——先去取些实质证据，本官再去查验{RefPhrase}。"));
	AddL1(TEXT("L1_Vael_DispatchCellar"), 120, TEXT("NPC_InquisitorVael"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("Zone_ApothecaryCellar"),
		TEXT("私酒账本竟牵扯南侧地窖？好大的胆子！我这就亲赴【草药地窖】彻查一遍！||竟敢在修道院地窖私酿牟利？且等本官下去清点账目，大堂暂且你自己小心！"));
	AddL1(TEXT("L1_Vael_ArrestDorn"), 125, TEXT("NPC_InquisitorVael"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("NPC_CaravanMasterDorn"),
		TEXT("毒粉铁匣人赃并获！真凶正是{RefPhrase}，随我即刻前去拿下这名贼首！||证据确凿！{RefPhrase}毒杀信使、图谋密匣，容不得他再逃，跟我去缉拿！"));
	AddL1(TEXT("L1_Vael_DornGap"), 115, TEXT("NPC_InquisitorVael"), TEXT("F_ASK_GAP"), TEXT("R_MISSING_EVIDENCE_OR_ITEM"), TEXT("NPC_CaravanMasterDorn"),
		TEXT("仅靠零星物证还不足以当堂定{RefPhrase}的死罪！须有【乌头碱残粉】再配密匣或毒理实锤，才好拿人！||证据链尚缺关键一环，再深入搜一搜马厩商队药箱或礼拜堂线索，再来定罪！"));
	AddL1(TEXT("L1_Vael_AskGap"), 105, TEXT("NPC_InquisitorVael"), TEXT("F_ASK_GAP"), TEXT("R_MISSING_EVIDENCE_OR_ITEM"), TEXT("*"),
		TEXT("空口讨要通行路条绝无可能。要么归还【王室加密铁匣】或诊断文书，要么呈上指证真凶的铁证再来。||本官奉命封锁修道院，不收虚言——拿得出实打实的证物或定罪证据再开口。"));

	AddL1(TEXT("L1_Dorn_ProvokeVael"), 125, TEXT("NPC_CaravanMasterDorn"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("NPC_InquisitorVael"),
		TEXT("维尔那条老狗已经查到我头上了？！既然撕破脸皮，老子先下手宰了{RefPhrase}！||风声已经漏给{RefPhrase}了？别废话，趁还没被围住，老子先冲去解决那条鹰犬！"));
	AddL1(TEXT("L1_Dorn_OpenStable"), 120, TEXT("NPC_CaravanMasterDorn"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("Gate_StableExit"),
		TEXT("哈哈，爽快！东西我收下了，【马厩后院木门】现在为你大开，沿着后巷赶紧出山吧！||够意思！马厩撤离木门已经抽栓放行——动作快点，趁维尔还在前厅赶紧溜！"));
	AddL1(TEXT("L1_Dorn_ExposeLie"), 115, TEXT("NPC_CaravanMasterDorn"), TEXT("F_EXPOSE_LIE"), TEXT("R_MISSING_EVIDENCE_OR_ITEM"), TEXT("*"),
		TEXT("连匣子的影子都没见着，拿什么跟我换【马厩后院木门】？把铁匣或维尔的风声掏出来再谈！||别想空手套白狼！没拿着铁匣或者能掀翻维尔的实情，休想从老子这门走！"));

	AddL1(TEXT("L1_Abbot_LedgerYield"), 120, TEXT("NPC_AbbotCorvus"), TEXT("F_BLACKMAIL_YIELD"), TEXT("G_REASON_SELF_GUILT"), TEXT("Item_BellTowerKey"),
		TEXT("住口！私酒账本千万收紧了，【钟楼暗道铜匙】这就交给你——从礼拜堂东门偷偷走吧！||别、别让维尔瞧见那本账！铜匙拿好，自己去开钟楼暗道木门，千万替我遮掩！"));
	AddL1(TEXT("L1_Abbot_OpenBellGate"), 120, TEXT("NPC_AbbotCorvus"), TEXT("F_GRANT_ACCESS"), TEXT("R_NONE"), TEXT("Gate_BellTowerSecret"),
		TEXT("阿弥陀佛……既有你把那匣中之患妥善了结，【钟楼暗道木门】已为你开启，施主请自东侧离开！||老衲这就为你解开钟楼暗道门闩！动作轻些，别惊动了大堂那位裁判官。"));
	AddL1(TEXT("L1_Abbot_Redirect"), 120, TEXT("NPC_AbbotCorvus"), TEXT("F_REDIRECT_ALT"), TEXT("*"), TEXT("*"),
		TEXT("加密铁匣既已在壁炉化为灰烬，我再开钟楼暗道恐惹维尔疑心……施主去南侧地窖另寻通风门路，或找多恩周旋吧！||既已焚毁密匣，钟楼这条路便走不通了——听说药商涅拉熟知地窖出口，不妨去问问她。"));
	AddL1(TEXT("L1_Abbot_AskGap"), 105, TEXT("NPC_AbbotCorvus"), TEXT("F_ASK_GAP"), TEXT("R_MISSING_EVIDENCE_OR_ITEM"), TEXT("*"),
		TEXT("施主空着手让老衲开启钟楼暗道，教我如何向圣座交代？若寻到了密匣或足够分量之物，咱们再细谈。||钟楼暗道干系重大，没有实凭实据，老衲实在不敢擅动门锁。"));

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

	// L2 Segment A: 情绪跳变触发 (作为独立轻柔神态起手行，避免生硬（）前缀)
	AddL2(TEXT("L2_A_Calm"), TEXT("*"), TEXT("Seg_A_Emotion"), TEXT("CALM"), TEXT("*"), TEXT(""),
		{ TEXT("对方神色平静地注视着你。"), TEXT("对方微微颔首，语调平稳。") });
	AddL2(TEXT("L2_A_Coop"), TEXT("*"), TEXT("Seg_A_Emotion"), TEXT("COOPERATIVE"), TEXT("*"), TEXT(""),
		{ TEXT("对方眉梢一挑，神情松动了几分。"), TEXT("对方压低声音，示意靠前说话。") });
	AddL2(TEXT("L2_A_Def"), TEXT("*"), TEXT("Seg_A_Emotion"), TEXT("DEFENSIVE"), TEXT("*"), TEXT(""),
		{ TEXT("对方退后半步，神情明显多了一分戒备。"), TEXT("对方抱紧双臂，语气透出推诿。") });
	AddL2(TEXT("L2_A_Susp"), TEXT("*"), TEXT("Seg_A_Emotion"), TEXT("SUSPICIOUS"), TEXT("*"), TEXT(""),
		{ TEXT("对方眯起双眼，反复打量眼前动静。"), TEXT("对方皱紧眉头，目光里满是怀疑。") });
	AddL2(TEXT("L2_A_Alert"), TEXT("*"), TEXT("Seg_A_Emotion"), TEXT("ALERT"), TEXT("*"), TEXT(""),
		{ TEXT("对方手按腰间，目光如刃扫视四周。"), TEXT("对方脸色骤沉，绷紧身躯戒备。") });
	AddL2(TEXT("L2_A_Fear"), TEXT("*"), TEXT("Seg_A_Emotion"), TEXT("FEARFUL"), TEXT("*"), TEXT(""),
		{ TEXT("对方脸色发白，额角渗出细汗。"), TEXT("对方声音微颤，仓皇朝四周瞥了一眼。") });
	AddL2(TEXT("L2_A_Hostile"), TEXT("*"), TEXT("Seg_A_Emotion"), TEXT("HOSTILE"), TEXT("*"), TEXT(""),
		{ TEXT("对方双目圆睁，脸色瞬间阴沉下来。"), TEXT("对方冷笑一声，厉声喝斥。") });

	// L2 Segment B: 裁决立场与理由码 (自然中文表达，杜绝代词词法叠加)
	AddL2(TEXT("L2_B_Grant"), TEXT("*"), TEXT("Seg_B_Verdict"), TEXT("F_GRANT_ACCESS"), TEXT("*"), TEXT(""),
		{ TEXT("条件妥当，这事我这就替你办妥。"), TEXT("既已核实无误，便依你所请放行。") });
	AddL2(TEXT("L2_B_AskGap"), TEXT("*"), TEXT("Seg_B_Verdict"), TEXT("F_ASK_GAP"), TEXT("R_MISSING_EVIDENCE_OR_ITEM"), TEXT(""),
		{ TEXT("空口无凭，拿来实在的物证再说。"), TEXT("单凭这点线索远远不够定案，再去查清楚。") });
	AddL2(TEXT("L2_B_AskCoins"), TEXT("*"), TEXT("Seg_B_Verdict"), TEXT("F_ASK_GAP"), TEXT("R_INSUFFICIENT_RESOURCES"), TEXT(""),
		{ TEXT("你口袋里的银币还不够数，先凑齐了再来开口。"), TEXT("筹码分量太轻，银币凑够数了再谈这桩交易。") });
	AddL2(TEXT("L2_B_DenyMissingItem"), TEXT("*"), TEXT("Seg_B_Verdict"), TEXT("F_DENY_RULE"), TEXT("R_MISSING_EVIDENCE_OR_ITEM"), TEXT(""),
		{ TEXT("你随身根本没带着这件东西，别拿虚话消遣我！"), TEXT("摊开手给我瞧清楚——你手里根本没有那样物件！") });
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

FString UCWTextAssembler::ResolveEntityDisplayName(FName EntityID) const
{
	const_cast<UCWTextAssembler*>(this)->EnsureBuiltinTablesInitialized();
	if (EntityID == NAME_None || EntityID == FName(TEXT("None")))
	{
		return FString();
	}
	if (const FCWEntityDisplayNameRow* Row = FindEntityRow(EntityID))
	{
		if (!Row->DisplayName.IsEmpty())
		{
			return Row->DisplayName;
		}
	}
	return FString();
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
		// 细粒度情景覆盖：若裁判官因归还真密匣签发王室路条，区分真密匣功劳与伪造疫病诊断书
		if (BestL1RowID == FName(TEXT("L1_Vael_FakePass")) && PrimaryChipID == FName(TEXT("Item_CipherBox")))
		{
			const FString CipherPassText = TEXT("王室火漆竟然完好无损！你为圣座立了大功——【王室特许路条】归你了，马厩与正门即刻放行！");
			return SegAText.IsEmpty() ? CipherPassText : FString::Printf(TEXT("%s\n%s"), *SegAText, *CipherPassText);
		}
		if (BestL1RowID == FName(TEXT("L1_Dorn_OpenStable")) && PrimaryChipID == FName(TEXT("Item_BlankDecoyBox")))
		{
			const FString DecoyText = TEXT("嘿，看这铜扣手艺十有八九没错了！我先收下，【马厩后院木门】给你敞开——等老子过会儿验货可别出岔子！");
			return SegAText.IsEmpty() ? DecoyText : FString::Printf(TEXT("%s\n%s"), *SegAText, *DecoyText);
		}
		if (BestL1RowID == FName(TEXT("L1_Nera_AskGap")) && PrimaryChipID == FName(TEXT("Item_SedativeVial")))
		{
			const FString VialAlreadyPresented = TEXT("药瓶我已经看到在你手上了——你是想托我当面验毒，还是另有别的打算？直说便是。");
			return SegAText.IsEmpty() ? VialAlreadyPresented : FString::Printf(TEXT("%s\n%s"), *SegAText, *VialAlreadyPresented);
		}
		if (BestL1RowID == FName(TEXT("L1_Vael_ArrestDorn")) && S.Verb == ECWWorldVerb::InspectTarget)
		{
			const FString InspectDornLine = FormatTemplate(
				TEXT("站着别动！既然你怀疑{RefPhrase}随身藏着禁物或毒药，本官这便过去当面搜查他口袋——若有虚言诬告，按圣座律法同罪！"),
				S.TargetID, PrimaryChipID);
			return SegAText.IsEmpty() ? InspectDornLine : FString::Printf(TEXT("%s\n%s"), *SegAText, *InspectDornLine);
		}

		TArray<FString> Pool;
		BestL1->Text_Pool.ParseIntoArray(Pool, TEXT("||"), true);
		if (Pool.Num() > 0)
		{
			const int32 VarIdx = PickNonRepeatingVariant(BestL1RowID, Pool.Num(), InOutState);
			const FString CoreText = FormatTemplate(Pool[VarIdx], S.TargetID, PrimaryChipID);
			return SegAText.IsEmpty() ? CoreText : FString::Printf(TEXT("%s\n%s"), *SegAText, *CoreText);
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

	FString FinalOut = SegAText.IsEmpty() ? SegBText : FString::Printf(TEXT("%s\n%s"), *SegAText, *SegBText);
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

void UCWTextAssembler::LoadRuleDBFromCSV()
{
	if (bRuleDBLoaded)
	{
		return;
	}
	bRuleDBLoaded = true;
	RuleDBRows.Reset();

	const FString CsvPath = FPaths::ProjectContentDir() / TEXT("Narrative/DataTables/CWDialogueRuleDB.csv");
	FString CsvContent;
	if (FPaths::FileExists(CsvPath) && FFileHelper::LoadFileToString(CsvContent, *CsvPath))
	{
		TArray<FString> Lines;
		CsvContent.ParseIntoArrayLines(Lines, true);
		for (int32 i = 1; i < Lines.Num(); ++i)
		{
			const FString& RawLine = Lines[i];
			if (RawLine.TrimStartAndEnd().IsEmpty())
			{
				continue;
			}
			// 简易 CSV 拆行（处理第 6 列带双引号的文本池）
			TArray<FString> Fields;
			FString Current;
			bool bInQuotes = false;
			for (int32 c = 0; c < RawLine.Len(); ++c)
			{
				const TCHAR Ch = RawLine[c];
				if (Ch == TEXT('"'))
				{
					bInQuotes = !bInQuotes;
				}
				else if (Ch == TEXT(',') && !bInQuotes)
				{
					Fields.Add(Current);
					Current.Empty();
				}
				else
				{
					Current.AppendChar(Ch);
				}
			}
			Fields.Add(Current);

			if (Fields.Num() >= 6)
			{
				FCWDialogueRuleRow Row;
				Row.RuleID = FName(*Fields[1].TrimStartAndEnd());
				Row.Speaker = FName(*Fields[2].TrimStartAndEnd());
				Row.ConditionExpr = Fields[3].TrimStartAndEnd();
				Row.SpecificityWeight = FCString::Atoi(*Fields[4].TrimStartAndEnd());
				Row.LineVariants = Fields[5].TrimStartAndEnd();
				RuleDBRows.Add(MoveTemp(Row));
			}
		}
	}

	// 若磁盘文件缺失（如极简测试环境），注入最小兜底规则集
	if (RuleDBRows.Num() == 0)
	{
		auto AddMemRule = [this](const TCHAR* ID, const TCHAR* Speaker, const TCHAR* Cond, int32 Weight, const TCHAR* Pool)
		{
			FCWDialogueRuleRow Row;
			Row.RuleID = FName(ID);
			Row.Speaker = FName(Speaker);
			Row.ConditionExpr = Cond;
			Row.SpecificityWeight = Weight;
			Row.LineVariants = Pool;
			RuleDBRows.Add(MoveTemp(Row));
		};
		AddMemRule(TEXT("R07"), TEXT("NPC_InquisitorVael"), TEXT("Claim_DornContraband"), 90, TEXT("多恩？你最好别是在消遣我，我亲自去搜查个清楚！||走私商队身上藏了禁物？待我当面核查。"));
		AddMemRule(TEXT("R38"), TEXT("*"), TEXT("Action_ClaimReceived"), 50, TEXT("嗯……这说法倒也有几分道理，容我细细核实一番。||空口无凭，不过我会留心查证你提到的事。"));
		AddMemRule(TEXT("R39"), TEXT("*"), TEXT("Action_EvidenceReceived"), 55, TEXT("把东西拿来我仔细瞧瞧，别想蒙混过关。||哦？这物证倒有点分量，容我验过再做决断。"));
		AddMemRule(TEXT("R40"), TEXT("*"), TEXT("Fallback_Default"), 10, TEXT("此间事态未明，你先退到一旁去。||现在不是闲聊的时候，各人自便吧。"));
	}
}

FString UCWTextAssembler::QueryContextualRuleLine(
	FName NPCID,
	const FString& ContextTag,
	int32 RelationScore,
	FCWNPCDialogueState& InOutState)
{
	LoadRuleDBFromCSV();

	const FString EffectiveTag = !ContextTag.IsEmpty()
		? ContextTag
		: (RelationScore <= -50 ? TEXT("Greeting_Hostile")
		: (RelationScore <= -10 ? TEXT("Greeting_Suspicious") : TEXT("Greeting_Default")));

	const FCWDialogueRuleRow* BestRow = nullptr;
	int32 BestScore = -1;

	for (const FCWDialogueRuleRow& Row : RuleDBRows)
	{
		const bool bSpeakerMatch = (Row.Speaker == NPCID) || (Row.Speaker == FName(TEXT("*")));
		if (!bSpeakerMatch)
		{
			continue;
		}
		const bool bCondMatch = (Row.ConditionExpr == EffectiveTag) ||
			(Row.ConditionExpr == TEXT("Fallback_Default")) ||
			(ContextTag.StartsWith(TEXT("Present_")) && Row.ConditionExpr == TEXT("Action_EvidenceReceived")) ||
			(ContextTag.StartsWith(TEXT("Claim_")) && Row.ConditionExpr == TEXT("Action_ClaimReceived")) ||
			(ContextTag.StartsWith(TEXT("Greeting_")) && Row.ConditionExpr == TEXT("Greeting_Default"));
		if (!bCondMatch)
		{
			continue;
		}

		int32 Score = Row.SpecificityWeight;
		if (Row.Speaker == NPCID)
		{
			Score += 100;
		}
		if (Row.ConditionExpr == EffectiveTag)
		{
			Score += 200;
		}

		if (Score > BestScore)
		{
			BestScore = Score;
			BestRow = &Row;
		}
	}

	if (BestRow && !BestRow->LineVariants.IsEmpty())
	{
		TArray<FString> Pool;
		BestRow->LineVariants.ParseIntoArray(Pool, TEXT("||"), true);
		if (Pool.Num() > 0)
		{
			const int32 Idx = PickNonRepeatingVariant(BestRow->RuleID, Pool.Num(), InOutState);
			return Pool[Idx];
		}
	}
	return TEXT("此刻局势微妙，容我再仔细考量。");
}
