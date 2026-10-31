// Copyright CausalWorld Project. All Rights Reserved.

#include "CausalWorld.h"
#include "AIWorldLog.h"
#include "GameplayTagsManager.h"

#define LOCTEXT_NAMESPACE "FCausalWorldModule"

static void RegisterNativeTags()
{
	UGameplayTagsManager& Manager = UGameplayTagsManager::Get();
	auto AddTag = [&](const char* TagName, const char* Comment) {
		Manager.AddNativeGameplayTag(FName(TagName), FString(UTF8_TO_TCHAR(Comment)));
	};

	// 1. Intents
	AddTag("Intent.Accuse", "指认真凶");
	AddTag("Intent.Confront", "当面对质");
	AddTag("Intent.Substitute", "交付平替");
	AddTag("Intent.Leverage", "把柄施压");
	AddTag("Intent.Endorse", "请求背书");

	// 2. Sufficiency
	AddTag("Sufficiency.Decisive", "决定性完备");
	AddTag("Sufficiency.Leverage", "强效支撑");
	AddTag("Sufficiency.Partial", "局部关联");
	AddTag("Sufficiency.Reject", "无关驳回");

	// 3. Relative Social Relations
	AddTag("Rel.Self_Culprit", "凭证主体即当前交互NPC本人");
	AddTag("Rel.Direct_Subordinate", "当前NPC为凭证主体的直属下级");
	AddTag("Rel.Superior_Or_Judge", "当前NPC为凭证主体的上级或监察者");
	AddTag("Rel.Hostile_Rival", "当前NPC与凭证主体处于敌对/竞争关系");
	AddTag("Rel.Victim_Kin", "当前NPC为凭证受害者的亲属/盟友");
	AddTag("Rel.Unrelated", "当前NPC与凭证主体无管辖或利害关系");

	// 4. Emotions
	AddTag("Emotion.Calm", "平静");
	AddTag("Emotion.Suspicious", "起疑");
	AddTag("Emotion.Alert", "警告");
	AddTag("Emotion.Panic", "惊恐");
	AddTag("Emotion.Greed", "贪婪");
	AddTag("Emotion.Rage", "暴怒");

	// 5. Feedback Tags
	AddTag("Feedback.DecisiveAccepted", "FB_01");
	AddTag("Feedback.LeverageRequireCheck", "FB_02");
	AddTag("Feedback.BlackmailCompromise", "FB_03");
	AddTag("Feedback.WeakNeedProof", "FB_04");
	AddTag("Feedback.ConfrontHostile", "FB_05");
	AddTag("Feedback.WrongJurisdiction", "FB_WRONG_NPC");

	// 6. Slot 5 Reasons
	AddTag("GapReason.None", "G:NONE");
	AddTag("GapReason.MissIdentityLink", "G:MISS_IDENTITY_LINK");
	AddTag("GapReason.MissLethalState", "G:MISS_LETHAL_STATE");
	AddTag("GapReason.MissAuthSeal", "G:MISS_AUTH_SEAL");
	AddTag("GapReason.RankFear", "G:REASON_RANK_FEAR");
	AddTag("GapReason.SelfGuilt", "G:REASON_SELF_GUILT");
	AddTag("GapReason.NoJurisdiction", "G:REASON_NO_JURISDICTION");

	// 7. Categories & Acts
	AddTag("Cat.Doc.Contract", "合同契约");
	AddTag("Cat.Doc.Ledger", "账目册页");
	AddTag("Cat.Doc.Diary", "日记手稿");
	AddTag("Cat.Gear.Personal_Unique", "独占贴身装备");
	AddTag("Cat.Record.Finance", "财务流水");
	AddTag("Cat.Clue.Testimony", "证人证言");
	AddTag("Cat.Fact.WorldAction", "世界事实行动");

	AddTag("Act.Crime.Trafficking", "人口贩运罪行");
	AddTag("Act.Crime.Embezzle", "侵吞私匿公款");
	AddTag("Act.Crime.Theft", "盗窃罪行");
	AddTag("Act.Combat.Eliminated", "武装击杀除名");
	AddTag("Act.Contact.HostileAgent", "私通敌对势力");
	AddTag("Act.Income.Abnormal", "异常大额收入");
	AddTag("Act.Plan.Record", "行动记录");
	AddTag("Act.Item.Transferred", "物品转移");

	// 8. Mods & Status
	AddTag("Mod.Signed_Original", "亲笔签署原件");
	AddTag("Mod.State_Bloodstained", "染有目标血迹");
	AddTag("Mod.State_Intact", "完好无损");
	AddTag("Mod.Unverified", "未经验证");
	AddTag("Mod.Verified_Fact", "已核实事实");
	AddTag("Mod.Forged", "伪造凭证");

	// 9. Native Interactions & Traits
	AddTag("Tool.Pry", "撬锁破障工具");
	AddTag("Consumable.Alcohol", "烈酒致醉物");
	AddTag("Env.Isolated_Night", "深夜独处密闭环境");
	AddTag("Trait.Craven", "怯懦畏怯特质");
	AddTag("Trait.Greedy", "贪婪图财特质");
	AddTag("Stance.Armed", "拔枪威慑姿态");
}

void FCausalWorldModule::StartupModule()
{
	RegisterNativeTags();
	UE_LOG(LogAIWorld, Log, TEXT("[CausalWorld] Module initialized with native GameplayTags registered."));
}

void FCausalWorldModule::ShutdownModule()
{
	UE_LOG(LogAIWorld, Log, TEXT("[CausalWorld] Module shutdown."));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_PRIMARY_GAME_MODULE(FCausalWorldModule, CausalWorld, "CausalWorld");
