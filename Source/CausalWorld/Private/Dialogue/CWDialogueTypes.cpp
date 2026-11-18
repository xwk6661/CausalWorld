// Copyright CausalWorld Project. All Rights Reserved.

#include "Dialogue/CWDialogueTypes.h"
#include "SpecialStatsComponent.h"
#include "WorldState.h"
#include "WorldSimulation.h"
#include "Character/CWNPCCharacter.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWHUD.h"
#include "EngineUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Core/CWLog.h"

// ---------------------------------------------------------------------------
// FDialogueNode (受控台词三段式 A+B+C 拼装实现)
// ---------------------------------------------------------------------------

FString FDialogueNode::GetAttitudePrefixA() const
{
	// 1. 若对白脚本或节点显式配置了自定义姿态前缀，直接优先采用
	if (!CustomAttitudePrefix.IsEmpty())
	{
		return CustomAttitudePrefix;
	}

	const FString SpeakerStr = SpeakerName.ToString();
	const uint32 Seed = GetTypeHash(NodeID) ^ GetTypeHash(SpeakerStr);

	// 2. 工匠/木工/平民体系 (Carpenter / Craftsman / Civilian)
	if (SpeakerStr.Contains(TEXT("木工")) || SpeakerStr.Contains(TEXT("库尼什")) || SpeakerStr.Contains(TEXT("工匠")) || SpeakerStr.Contains(TEXT("木匠")))
	{
		switch (Emotion)
		{
		case EEmotion::Alert:
		{
			static const TCHAR* Variants[] = {
				TEXT("（砰地将生锈的伐木锯顿在木桩上，满脸不耐烦）"),
				TEXT("（抹了一把脸上的木屑，粗声粗气地斜眼瞪着你）"),
				TEXT("（把满是老茧的双臂交叉在胸前，侧身挡住院门）")
			};
			return Variants[Seed % UE_ARRAY_COUNT(Variants)];
		}
		case EEmotion::Suspicious:
		{
			static const TCHAR* Variants[] = {
				TEXT("（警惕地按住围裙口袋，眼神心虚地飘忽不定）"),
				TEXT("（斜眼瞟着你的腰包，狐疑地往后缩了缩脖子）")
			};
			return Variants[Seed % UE_ARRAY_COUNT(Variants)];
		}
		case EEmotion::Rage:
		{
			static const TCHAR* Variants[] = {
				TEXT("（猛地抄起脚边的伐木大斧，脖颈青筋暴起）"),
				TEXT("（气急败坏地踢了一脚地上的烂木柴，吹胡子瞪眼）")
			};
			return Variants[Seed % UE_ARRAY_COUNT(Variants)];
		}
		case EEmotion::Panic:
		{
			static const TCHAR* Variants[] = {
				TEXT("（双腿发软一屁股跌坐在烂木堆上，两手抱头连声告饶）"),
				TEXT("（脸色煞白，手里的刨子当啷一声掉在地上）")
			};
			return Variants[Seed % UE_ARRAY_COUNT(Variants)];
		}
		case EEmotion::Greed:
			return TEXT("（贪婪地盯着你手里的铜板，搓了搓粗糙的大手）");
		default:
		{
			static const TCHAR* Variants[] = {
				TEXT("（低头用油布擦拭着锯条，漫不经心地应付着）"),
				TEXT("（拍了拍身上的木屑与尘土，慢吞吞地抬起头）")
			};
			return Variants[Seed % UE_ARRAY_COUNT(Variants)];
		}
		}
	}

	// 3. 城镇执政官/法官/行政官体系 (Bailiff / Official / Judge)
	if (SpeakerStr.Contains(TEXT("治安官")) || SpeakerStr.Contains(TEXT("拉迪姆")) || SpeakerStr.Contains(TEXT("执政官")) || SpeakerStr.Contains(TEXT("法官")))
	{
		switch (Emotion)
		{
		case EEmotion::Alert:
		{
			static const TCHAR* Variants[] = {
				TEXT("（端坐在公案后，神色威严地抚平公文封蜡）"),
				TEXT("（合上手中的行省卷宗，目光如炬地注视着你）")
			};
			return Variants[Seed % UE_ARRAY_COUNT(Variants)];
		}
		case EEmotion::Suspicious:
		{
			static const TCHAR* Variants[] = {
				TEXT("（慢条斯理地摘下单片眼镜擦拭，眼神锐利深邃）"),
				TEXT("（用羽毛笔杆轻叩着实木桌面，神情带着审视）")
			};
			return Variants[Seed % UE_ARRAY_COUNT(Variants)];
		}
		case EEmotion::Rage:
		{
			static const TCHAR* Variants[] = {
				TEXT("（猛地一拍公案，案上的墨水瓶险些震翻）"),
				TEXT("（脸色铁青，拂袖冷喝）")
			};
			return Variants[Seed % UE_ARRAY_COUNT(Variants)];
		}
		case EEmotion::Panic:
		{
			static const TCHAR* Variants[] = {
				TEXT("（仓惶遮掩桌上的秘密账册，额角冷汗直冒）"),
				TEXT("（手忙脚乱地整理领扣，神色慌乱失态）")
			};
			return Variants[Seed % UE_ARRAY_COUNT(Variants)];
		}
		case EEmotion::Greed:
			return TEXT("（指尖轻摩着袖口中的贵金属印鉴，微扬起下巴）");
		default:
		{
			static const TCHAR* Variants[] = {
				TEXT("（双手十指交叉置于案前，神态从容沉稳）"),
				TEXT("（端起桌上的热茶抿了一口，目光平静）")
			};
			return Variants[Seed % UE_ARRAY_COUNT(Variants)];
		}
		}
	}

	// 4. 集市商贾/杂货商体系 (Merchant / Vendor)
	if (SpeakerStr.Contains(TEXT("商")) || SpeakerStr.Contains(TEXT("阿廖娜")) || SpeakerStr.Contains(TEXT("掌柜")) || SpeakerStr.Contains(TEXT("杂货")))
	{
		switch (Emotion)
		{
		case EEmotion::Alert:
		{
			static const TCHAR* Variants[] = {
				TEXT("（警惕地护住摊位上的货匣，精明地上下打量着你）"),
				TEXT("（收起算盘，双手拢在围裙里警觉地看着你）")
			};
			return Variants[Seed % UE_ARRAY_COUNT(Variants)];
		}
		case EEmotion::Suspicious:
		{
			static const TCHAR* Variants[] = {
				TEXT("（狐疑地嗅了嗅空气，手指悄悄护住钱柜暗格）"),
				TEXT("（拨弄着腰间的黄铜钥匙串，半信半疑地看着你）")
			};
			return Variants[Seed % UE_ARRAY_COUNT(Variants)];
		}
		case EEmotion::Rage:
			return TEXT("（尖叫着抓起手边的秤砣，破口大骂）");
		case EEmotion::Panic:
			return TEXT("（紧紧捂住腰间的钱袋，吓得面如土色连连摆手）");
		case EEmotion::Greed:
			return TEXT("（两眼放光，飞快地拨弄着算盘珠子）");
		default:
		{
			static const TCHAR* Variants[] = {
				TEXT("（熟练地整理着货架上的瓶罐与香料，满面堆笑）"),
				TEXT("（拨弄着腰间的算盘珠子，笑脸相迎）")
			};
			return Variants[Seed % UE_ARRAY_COUNT(Variants)];
		}
		}
	}

	// 5. 黑市掮客/暗巷游民体系 (Outlaw / Fence)
	if (SpeakerStr.Contains(TEXT("黑市")) || SpeakerStr.Contains(TEXT("弗里茨")) || SpeakerStr.Contains(TEXT("掮客")) || SpeakerStr.Contains(TEXT("盗贼")))
	{
		switch (Emotion)
		{
		case EEmotion::Alert:
		{
			static const TCHAR* Variants[] = {
				TEXT("（隐匿在阴影檐角下，袖中的短刃微微偏转）"),
				TEXT("（机警地向巷子两端张望，压低了兜帽边缘）")
			};
			return Variants[Seed % UE_ARRAY_COUNT(Variants)];
		}
		case EEmotion::Suspicious:
			return TEXT("（嘴角泛起一抹冷笑，指尖飞快把玩着细铁丝开锁器）");
		case EEmotion::Rage:
			return TEXT("（眼神凶光毕露，反手倒握剔骨匕首）");
		case EEmotion::Panic:
			return TEXT("（像受惊的耗子般紧缩在阴影深处，眼神慌乱）");
		case EEmotion::Greed:
			return TEXT("（贪婪地掂了掂手里的银币，发出轻微的撞击声）");
		default:
			return TEXT("（倚靠在潮湿砖墙边，慢条斯理地抛起一枚银币）");
		}
	}

	// 6. 默认：哨卡守卫/军团正规军体系 (Guard / Sentry)
	switch (Emotion)
	{
	case EEmotion::Alert:
	{
		static const TCHAR* Variants[] = {
			TEXT("（手按在佩剑柄上，目光如鹰隼般警惕地扫视四周）"),
			TEXT("（单手扶了扶铁盔边缘，神情戒备地横枪阻拦）"),
			TEXT("（长靴重重顿在青石板上，右手按在剑柄冷冷注视着你）")
		};
		return Variants[Seed % UE_ARRAY_COUNT(Variants)];
	}
	case EEmotion::Suspicious:
	{
		static const TCHAR* Variants[] = {
			TEXT("（双眼微眯，目光在你的腰间与随身行囊间来回打量）"),
			TEXT("（冷哼一声，身体重心微沉，右手搭在剑鞘处）")
		};
		return Variants[Seed % UE_ARRAY_COUNT(Variants)];
	}
	case EEmotion::Rage:
	{
		static const TCHAR* Variants[] = {
			TEXT("（利刃出鞘半寸，寒光逼人，厉声发出最后警告）"),
			TEXT("（面色骤变，大踏步向前迫近，按剑怒喝）")
		};
		return Variants[Seed % UE_ARRAY_COUNT(Variants)];
	}
	case EEmotion::Panic:
	{
		static const TCHAR* Variants[] = {
			TEXT("（倒吸一口凉气，仓皇按住头盔连连后退半步）"),
			TEXT("（脸色铁青，握住剑柄的手指不由自主地剧烈颤抖）")
		};
		return Variants[Seed % UE_ARRAY_COUNT(Variants)];
	}
	case EEmotion::Greed:
		return TEXT("（眼神微移，看似漫不经心地暗示着空瘪的钱袋）");
	default:
	{
		static const TCHAR* Variants[] = {
			TEXT("（挺直脊梁驻守在哨位旁，右手自然垂于佩剑旁）"),
			TEXT("（微微颔首，公事公办地打量着前来的行人）")
		};
		return Variants[Seed % UE_ARRAY_COUNT(Variants)];
	}
	}
}

FString FDialogueNode::GetFullDialogueText(bool bIncludeTail) const
{
	// A 段：情绪姿态前缀
	const FString A_Prefix = GetAttitudePrefixA();
	// B 段：核心主旨剧情台词
	const FString B_Core = DialogueText.ToString();
	// C 段：个性口吻语尾（受调用方语尾冷却抑制控制）
	const FString C_Tail = (bIncludeTail && !TailText.IsEmpty()) ? TailText.ToString() : TEXT("");

	if (C_Tail.IsEmpty())
	{
		return FString::Printf(TEXT("%s %s"), *A_Prefix, *B_Core);
	}
	return FString::Printf(TEXT("%s %s %s"), *A_Prefix, *B_Core, *C_Tail);
}

// ---------------------------------------------------------------------------
// UDialogueScriptAsset (类 SUDS DSL 语法解析器)
// ---------------------------------------------------------------------------

bool UDialogueScriptAsset::LoadFromFile(const FString& FilePath)
{
	FString FullPath = FilePath;
	if (FPaths::IsRelative(FullPath))
	{
		FullPath = FPaths::ProjectContentDir() / FilePath;
	}

	// 路径自适应重定向兼容：支持旧路径 Dialogue/ 自动重定向至 Narrative/Dialogues/
	if (!FPaths::FileExists(FullPath))
	{
		if (FullPath.Contains(TEXT("/Dialogue/")))
		{
			FString RedirectedPath = FullPath.Replace(TEXT("/Dialogue/"), TEXT("/Narrative/Dialogues/"));
			if (FPaths::FileExists(RedirectedPath))
			{
				FullPath = RedirectedPath;
			}
		}
		else if (FullPath.Contains(TEXT("Dialogue/")))
		{
			FString RedirectedPath = FullPath.Replace(TEXT("Dialogue/"), TEXT("Narrative/Dialogues/"));
			if (FPaths::FileExists(RedirectedPath))
			{
				FullPath = RedirectedPath;
			}
		}
	}

	FString FileContent;
	if (!FFileHelper::LoadFileToString(FileContent, *FullPath))
	{
		UE_LOG(LogCW, Warning, TEXT("[Dialogue] 加载对白脚本失败，路径不存在: %s"), *FullPath);
		return false;
	}

	ScriptID = FName(*FPaths::GetBaseFilename(FilePath));
	return ParseScriptText(FileContent);
}

bool UDialogueScriptAsset::ParseScriptText(const FString& ScriptContent)
{
	Nodes.Empty();

	TArray<FString> Lines;
	ScriptContent.ParseIntoArrayLines(Lines, false);

	FDialogueNode* CurrentNode = nullptr;
	FDialogueChoice* CurrentChoice = nullptr;

	for (int32 LineIdx = 0; LineIdx < Lines.Num(); ++LineIdx)
	{
		const FString RawLine = Lines[LineIdx];
		const FString Trimmed = RawLine.TrimStartAndEnd();

		// 忽略空行与注释行 (# 或 //)
		if (Trimmed.IsEmpty() || Trimmed.StartsWith(TEXT("#")) || Trimmed.StartsWith(TEXT("//")))
		{
			continue;
		}

		// 1. 节点标签声明语法：以冒号开头 ":NodeID"
		if (Trimmed.StartsWith(TEXT(":")))
		{
			FString NodeNameStr = Trimmed.Mid(1).TrimStartAndEnd();
			FName NodeName(*NodeNameStr);

			FDialogueNode NewNode;
			NewNode.NodeID = NodeName;
			Nodes.Add(NodeName, NewNode);
			CurrentNode = Nodes.Find(NodeName);
			CurrentChoice = nullptr;

			if (DefaultStartNodeID.IsNone())
			{
				DefaultStartNodeID = NodeName;
			}
			continue;
		}

		if (!CurrentNode)
		{
			continue;
		}

		// 2. 分支选项列表项：以星号开头 "* Choice Text"
		if (Trimmed.StartsWith(TEXT("*")))
		{
			FString ChoiceText = Trimmed.Mid(1).TrimStartAndEnd();

			FDialogueChoice NewChoice;
			NewChoice.ChoiceText = FText::FromString(ChoiceText);
			NewChoice.ChoiceID = FName(*FString::Printf(TEXT("%s_Choice_%d"), *CurrentNode->NodeID.ToString(), CurrentNode->Choices.Num()));

			int32 Index = CurrentNode->Choices.Add(NewChoice);
			CurrentChoice = &CurrentNode->Choices[Index];
			continue;
		}

		// 3. 语义指令修饰符：中括号语法 "[directive args...]"
		if (Trimmed.StartsWith(TEXT("[")) && Trimmed.EndsWith(TEXT("]")))
		{
			FString Directive = Trimmed.Mid(1, Trimmed.Len() - 2).TrimStartAndEnd();

			// 选项层级修饰指令
			if (CurrentChoice)
			{
				if (Directive.StartsWith(TEXT("goto ")) || Directive.StartsWith(TEXT("target ")))
				{
					int32 SpaceIdx = INDEX_NONE;
					Directive.FindChar(TEXT(' '), SpaceIdx);
					FString TargetStr = (SpaceIdx != INDEX_NONE) ? Directive.Mid(SpaceIdx + 1).TrimStartAndEnd() : TEXT("");
					if (TargetStr.Equals(TEXT("end"), ESearchCase::IgnoreCase))
					{
						CurrentChoice->bIsExit = true;
						CurrentChoice->TargetNodeID = FName(TEXT("end"));
					}
					else
					{
						CurrentChoice->TargetNodeID = FName(*TargetStr);
					}
				}
				else if (Directive.StartsWith(TEXT("channel ")))
				{
					int32 ChNum = FCString::Atoi(*Directive.Mid(8).TrimStartAndEnd());
					if (ChNum == 2) CurrentChoice->Channel = EInteractionChannel::Channel2_AttributeCheck;
					else if (ChNum == 3) CurrentChoice->Channel = EInteractionChannel::Channel3_EvidenceLeverage;
					else CurrentChoice->Channel = EInteractionChannel::Channel1_NativeDirect;
				}
				else if (Directive.StartsWith(TEXT("require ")) || Directive.StartsWith(TEXT("item ")))
				{
					int32 SpaceIdx = INDEX_NONE;
					Directive.FindChar(TEXT(' '), SpaceIdx);
					FString ItemStr = (SpaceIdx != INDEX_NONE) ? Directive.Mid(SpaceIdx + 1).TrimStartAndEnd() : TEXT("");
					CurrentChoice->RequiredItemID = FName(*ItemStr);
				}
				else if (Directive.StartsWith(TEXT("stat ")))
				{
					TArray<FString> Parts;
					Directive.ParseIntoArrayWS(Parts);
					if (Parts.Num() >= 3)
					{
						CurrentChoice->RequiredStatName = FName(*Parts[1]);
						CurrentChoice->RequiredMinStatValue = FCString::Atoi(*Parts[2]);
					}
				}
				else if (Directive.StartsWith(TEXT("event ")))
				{
					FString EvtStr = Directive.Mid(6).TrimStartAndEnd();
					CurrentChoice->EventOnSelect = FName(*EvtStr);
				}
				else if (Directive.Equals(TEXT("oneshot"), ESearchCase::IgnoreCase))
				{
					CurrentChoice->bOneShot = true;
				}
				else if (Directive.Equals(TEXT("exit"), ESearchCase::IgnoreCase))
				{
					CurrentChoice->bIsExit = true;
				}
			}
			else
			{
				// 节点全局修饰指令
				if (Directive.StartsWith(TEXT("event ")))
				{
					CurrentNode->EventOnEnter = FName(*Directive.Mid(6).TrimStartAndEnd());
				}
				else if (Directive.Equals(TEXT("exit"), ESearchCase::IgnoreCase))
				{
					CurrentNode->bIsExitNode = true;
				}
			}
			continue;
		}

		// 4. 节点属性键值对解析
		if (Trimmed.StartsWith(TEXT("Speaker:")))
		{
			CurrentNode->SpeakerName = FText::FromString(Trimmed.Mid(8).TrimStartAndEnd());
		}
		else if (Trimmed.StartsWith(TEXT("Emotion:")))
		{
			FString EmoStr = Trimmed.Mid(8).TrimStartAndEnd().ToUpper();
			if (EmoStr == TEXT("RAGE")) CurrentNode->Emotion = EEmotion::Rage;
			else if (EmoStr == TEXT("ALERT")) CurrentNode->Emotion = EEmotion::Alert;
			else if (EmoStr == TEXT("SUSPICIOUS")) CurrentNode->Emotion = EEmotion::Suspicious;
			else if (EmoStr == TEXT("PANIC")) CurrentNode->Emotion = EEmotion::Panic;
			else if (EmoStr == TEXT("GREED")) CurrentNode->Emotion = EEmotion::Greed;
			else CurrentNode->Emotion = EEmotion::Calm;
		}
		else if (Trimmed.StartsWith(TEXT("AttitudePrefix:")))
		{
			CurrentNode->CustomAttitudePrefix = Trimmed.Mid(15).TrimStartAndEnd();
		}
		else if (Trimmed.StartsWith(TEXT("Prefix:")))
		{
			CurrentNode->CustomAttitudePrefix = Trimmed.Mid(7).TrimStartAndEnd();
		}
		else if (Trimmed.StartsWith(TEXT("Pose:")))
		{
			CurrentNode->CustomAttitudePrefix = Trimmed.Mid(5).TrimStartAndEnd();
		}
		else if (Trimmed.StartsWith(TEXT("Text:")))
		{
			CurrentNode->DialogueText = FText::FromString(Trimmed.Mid(5).TrimStartAndEnd());
		}
		else if (Trimmed.StartsWith(TEXT("Tail:")))
		{
			CurrentNode->TailText = FText::FromString(Trimmed.Mid(5).TrimStartAndEnd());
		}
	}

	// 自动将没有后续选项的节点标记为退出节点
	for (auto& Pair : Nodes)
	{
		if (Pair.Value.Choices.Num() == 0)
		{
			Pair.Value.bIsExitNode = true;
		}
	}

	UE_LOG(LogCW, Log, TEXT("[Dialogue] 成功解析对白脚本 '%s'，共计 %d 个节点。"), *ScriptID.ToString(), Nodes.Num());
	return Nodes.Num() > 0;
}

const FDialogueNode* UDialogueScriptAsset::FindNode(FName NodeID) const
{
	return Nodes.Find(NodeID);
}

// ---------------------------------------------------------------------------
// UDialogueSession (对话运行时状态机)
// ---------------------------------------------------------------------------

UDialogueSession::UDialogueSession()
{
	CurrentNodeID = NAME_None;
	bIsEnded = true;
	bPlayedTailInSession = false;
	LastPlayedTailText.Empty();
	TailCooldownTurns = 0;
}

void UDialogueSession::StartSession(
	UDialogueScriptAsset* InScript,
	FName EntryNodeID,
	ACWNPCCharacter* InNPC,
	APawn* InPlayer)
{
	ActiveScript = InScript;
	CachedNPC = InNPC;
	CachedPlayer = InPlayer;
	bIsEnded = false;
	bPlayedTailInSession = false;

	if (!ActiveScript || ActiveScript->Nodes.Num() == 0)
	{
		UE_LOG(LogCW, Warning, TEXT("[DialogueSession] 启动失败：对白脚本资源无效或为空。"));
		bIsEnded = true;
		return;
	}

	FName TargetStart = EntryNodeID.IsNone() ? ActiveScript->DefaultStartNodeID : EntryNodeID;
	if (!ActiveScript->FindNode(TargetStart))
	{
		TargetStart = ActiveScript->DefaultStartNodeID;
	}

	AdvanceToNode(TargetStart);
}

const FDialogueNode* UDialogueSession::GetCurrentNode() const
{
	if (!ActiveScript || CurrentNodeID.IsNone())
	{
		return nullptr;
	}
	return ActiveScript->FindNode(CurrentNodeID);
}

TArray<FDialogueChoice> UDialogueSession::GetAvailableChoices() const
{
	TArray<FDialogueChoice> Result;
	const FDialogueNode* Node = GetCurrentNode();
	if (!Node)
	{
		return Result;
	}

	for (const FDialogueChoice& Choice : Node->Choices)
	{
		// 过滤已被执行过的一次性选项 (OneShot)
		if (Choice.bOneShot && ChoicesTaken.Contains(Choice.ChoiceID))
		{
			continue;
		}
		Result.Add(Choice);
	}
	return Result;
}

bool UDialogueSession::CanChooseOption(const FDialogueChoice& Choice, FString& OutDisabledReason) const
{
	OutDisabledReason.Empty();

	// 1. 一次性选项校验
	if (Choice.bOneShot && ChoicesTaken.Contains(Choice.ChoiceID))
	{
		OutDisabledReason = TEXT("该事项已办结");
		return false;
	}

	// 2. 玩家背包关键道具持有校验 (Player_Inventory)
	if (!Choice.RequiredItemID.IsNone())
	{
		bool bHasItem = false;
		if (APawn* Player = CachedPlayer.Get())
		{
			if (UWorld* World = Player->GetWorld())
			{
				if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
				{
					if (GM->WorldState)
					{
						bHasItem = GM->WorldState->GetItemCount(FName(TEXT("Player_Inventory")), Choice.RequiredItemID) > 0;
					}
				}
			}
		}

		if (!bHasItem)
		{
			const FString FriendlyItemName = FCWItemUtils::GetItemDisplayName(Choice.RequiredItemID).ToString();
			OutDisabledReason = FString::Printf(TEXT("缺少必要信物: 【%s】"), *FriendlyItemName);
			return false;
		}
	}

	// 3. SPECIAL 核心属性与口才技能门槛检定
	if (Choice.RequiredMinStatValue > 0 && !Choice.RequiredStatName.IsNone())
	{
		int32 CurrentVal = 0;
		if (APawn* Player = CachedPlayer.Get())
		{
			if (USpecialStatsComponent* Stats = Player->FindComponentByClass<USpecialStatsComponent>())
			{
				if (Choice.RequiredStatName == FName(TEXT("Strength"))) CurrentVal = Stats->Strength;
				else if (Choice.RequiredStatName == FName(TEXT("Perception"))) CurrentVal = Stats->Perception;
				else if (Choice.RequiredStatName == FName(TEXT("Endurance"))) CurrentVal = Stats->Endurance;
				else if (Choice.RequiredStatName == FName(TEXT("Charisma"))) CurrentVal = Stats->Charisma;
				else if (Choice.RequiredStatName == FName(TEXT("Intelligence"))) CurrentVal = Stats->Intelligence;
				else if (Choice.RequiredStatName == FName(TEXT("Agility"))) CurrentVal = Stats->Agility;
				else if (Choice.RequiredStatName == FName(TEXT("Luck"))) CurrentVal = Stats->Luck;
				else if (Choice.RequiredStatName == FName(TEXT("Speech"))) CurrentVal = Stats->GetSpeech();
			}
		}

		if (CurrentVal < Choice.RequiredMinStatValue)
		{
			OutDisabledReason = FString::Printf(TEXT("%s不足 (需 %d, 当前 %d)"), *Choice.RequiredStatName.ToString(), Choice.RequiredMinStatValue, CurrentVal);
			return false;
		}
	}

	return true;
}

bool UDialogueSession::ChooseOption(int32 OptionIndex)
{
	TArray<FDialogueChoice> Available = GetAvailableChoices();
	if (!Available.IsValidIndex(OptionIndex))
	{
		return false;
	}

	const FDialogueChoice& Choice = Available[OptionIndex];
	FString Reason;
	if (!CanChooseOption(Choice, Reason))
	{
		UE_LOG(LogCW, Display, TEXT("[DialogueSession] 选项不可用，被拦截: %s"), *Reason);
		return false;
	}

	// 记录一次性选项
	if (Choice.bOneShot)
	{
		ChoicesTaken.Add(Choice.ChoiceID);
	}

	// 派发选项伴生因果事件
	if (!Choice.EventOnSelect.IsNone())
	{
		DispatchEvent(Choice.EventOnSelect);
	}

	// 退出判定
	if (Choice.bIsExit || Choice.TargetNodeID.IsNone() || Choice.TargetNodeID == FName(TEXT("end")))
	{
		EndSession();
		return true;
	}

	// 推进状态机至目标节点
	AdvanceToNode(Choice.TargetNodeID);
	return true;
}

FString UDialogueSession::GetCurrentDialogueFullText() const
{
	const FDialogueNode* Node = GetCurrentNode();
	if (!Node)
	{
		return TEXT("");
	}

	// C 段语尾抑制机制：若处于连续对话冷却中，不重复追加语尾口癖
	bool bIncludeTail = false;
	if (!Node->TailText.IsEmpty())
	{
		bIncludeTail = (TailCooldownTurns == 0);
	}
	return Node->GetFullDialogueText(bIncludeTail);
}

void UDialogueSession::AdvanceToNode(FName NextNodeID)
{
	if (!ActiveScript)
	{
		EndSession();
		return;
	}

	const FDialogueNode* Node = ActiveScript->FindNode(NextNodeID);
	if (!Node)
	{
		UE_LOG(LogCW, Warning, TEXT("[DialogueSession] 找不到节点 '%s'！会话提前终止。"), *NextNodeID.ToString());
		EndSession();
		return;
	}

	CurrentNodeID = NextNodeID;

	// C 段语尾防重复冷却管理
	const FString CurrentTail = Node->TailText.ToString();
	if (!CurrentTail.IsEmpty())
	{
		if (!LastPlayedTailText.IsEmpty() && CurrentTail == LastPlayedTailText)
		{
			TailCooldownTurns = 1;
		}
		else
		{
			TailCooldownTurns = 0;
		}
		LastPlayedTailText = CurrentTail;
		bPlayedTailInSession = true;
	}
	else if (TailCooldownTurns > 0)
	{
		TailCooldownTurns--;
	}

	// 进入节点时若配置了伴生事件则自动派发
	if (!Node->EventOnEnter.IsNone())
	{
		DispatchEvent(Node->EventOnEnter);
	}

	UE_LOG(LogCW, Log, TEXT("[DialogueSession] 状态机跳转至节点: %s"), *CurrentNodeID.ToString());
	OnNodeChanged.Broadcast(*Node);
}

void UDialogueSession::DispatchEvent(FName EventTag)
{
	if (EventTag.IsNone())
	{
		return;
	}

	UWorld* World = nullptr;
	if (ACWNPCCharacter* NPC = CachedNPC.Get())
	{
		World = NPC->GetWorld();
	}
	else if (APawn* Player = CachedPlayer.Get())
	{
		World = Player->GetWorld();
	}

	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	ACWHUD* AIHUD = nullptr;
	if (World)
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			AIHUD = Cast<ACWHUD>(PC->GetHUD());
		}
	}

	// 向唯一写出口 UWorldSimulation 发送事务事件
	if (GM && GM->WorldSimulation)
	{
		FName InstigatorID = CachedPlayer.IsValid() ? FName(TEXT("Player")) : FName(TEXT("System"));
		FName TargetID = CachedNPC.IsValid() ? CachedNPC->NPCID : FName(TEXT("Target"));

		GM->WorldSimulation->EmitEvent(
			FGameplayTag::RequestGameplayTag(EventTag, false),
			InstigatorID,
			TargetID,
			FString::Printf(TEXT("{\"TriggeredByDialogueNode\":\"%s\"}"), *CurrentNodeID.ToString())
		);
	}

	const FName PlayerInvID(TEXT("Player_Inventory"));

	// ==========================================
	// 核心剧情因果分支专有事件响应
	// ==========================================

	// 1. 关卡路障放行：北门守卫妥协或通关
	if (EventTag == FName(TEXT("Act.Gate.Open")) || EventTag == FName(TEXT("Act.Door.Unlock")))
	{
		if (ACWNPCCharacter* NPC = CachedNPC.Get())
		{
			NPC->BaseNegotiationDifficulty = 0;
			NPC->SetCurrentDialogueNode(FName(TEXT("GateAlreadyOpen")));
			NPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Yield_OpenGate);
			UE_LOG(LogCW, Log, TEXT("[DialogueSession] Act.Gate.Open 已派发，守卫妥协放行！"));
		}

		if (World)
		{
			for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
			{
				ACWNPCCharacter* GuardNPC = *It;
				if (GuardNPC && (GuardNPC->NPCID == FName(TEXT("Guard_Greg")) || GuardNPC->NPCID == FName(TEXT("Guard_Hans"))))
				{
					GuardNPC->BaseNegotiationDifficulty = 0;
					GuardNPC->SetCurrentDialogueNode(FName(TEXT("GateAlreadyOpen")));
					if (GuardNPC->CurrentBehaviorPackage != ENPCBehaviorPackage::Yield_OpenGate)
					{
						GuardNPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Yield_OpenGate);
					}
				}
			}
		}
	}
	// 2. 黑市销赃事务 (弗里茨): 扣除领主银烛台 -> 增加 120 金币 + 清除玩家通缉悬赏
	else if (EventTag == FName(TEXT("Act.Item.Fenced")))
	{
		if (GM && GM->WorldSimulation && GM->WorldState)
		{
			GM->WorldSimulation->RemoveItemStack(PlayerInvID, FName(TEXT("Item_Silver_Candlestick")), 1);

			FItemStack GoldReward(FName(TEXT("Item_GoldCoin")), 120, false, NAME_None, 0.01f, 1);
			GM->WorldSimulation->AddItemStack(PlayerInvID, GoldReward);

			FName FritzContainerID = CachedNPC.IsValid() ? CachedNPC->NPCID : FName(TEXT("NPC_Fritz"));
			FItemStack FencedStack(FName(TEXT("Item_Silver_Candlestick")), 1, false, FritzContainerID, 2.5f, 120);
			GM->WorldSimulation->AddItemStack(FritzContainerID, FencedStack);

			GM->WorldSimulation->ClearBounty(FName(TEXT("Player")));

			// 刷新载重
			if (APawn* PlayerPawn = CachedPlayer.Get())
			{
				if (USpecialStatsComponent* Stats = PlayerPawn->FindComponentByClass<USpecialStatsComponent>())
				{
					if (FItemStackContainer* UpdatedInv = GM->WorldState->Containers.Find(PlayerInvID))
					{
						Stats->RecalculateCarryWeight(UpdatedInv->Stacks);
					}
				}
			}

			if (AIHUD)
			{
				AIHUD->ShowNotification(TEXT("【黑市销赃成功】领主银烛台已兑换为 120 金币，通缉悬赏已撤销！"), FLinearColor(1.0f, 0.85f, 0.2f), 5.0f);
			}
			UE_LOG(LogCW, Log, TEXT("[DialogueSession] Act.Item.Fenced 销赃事务完成。"));
		}
	}
	// 3. 催债办结事务 (库尼什): 获得 35 金币 + 木箱钥匙
	else if (EventTag == FName(TEXT("Act.Debt.Settled")))
	{
		if (GM && GM->WorldSimulation && GM->WorldState)
		{
			FItemStack DebtGold(FName(TEXT("Item_GoldCoin")), 35, false, NAME_None, 0.01f, 1);
			GM->WorldSimulation->AddItemStack(PlayerInvID, DebtGold);

			FItemStack ChestKey(FName(TEXT("item_chest_key")), 1, false, NAME_None, 0.2f, 15);
			GM->WorldSimulation->AddItemStack(PlayerInvID, ChestKey);

			if (APawn* PlayerPawn = CachedPlayer.Get())
			{
				if (USpecialStatsComponent* Stats = PlayerPawn->FindComponentByClass<USpecialStatsComponent>())
				{
					if (FItemStackContainer* UpdatedInv = GM->WorldState->Containers.Find(PlayerInvID))
					{
						Stats->RecalculateCarryWeight(UpdatedInv->Stacks);
					}
				}
			}

			if (AIHUD)
			{
				AIHUD->ShowNotification(TEXT("【催债办结】获得木箱钥匙与 35 枚流通金币！"), FLinearColor(0.2f, 1.0f, 0.45f), 5.0f);
			}
			UE_LOG(LogCW, Log, TEXT("[DialogueSession] Act.Debt.Settled 催债事务完成。"));
		}
	}
	// 4. 杂货商购买金创药水事务 (阿莱娜): 消耗 30 金币购得金创药水 x1
	else if (EventTag == FName(TEXT("Act.Item.BuyPotion")))
	{
		if (GM && GM->WorldSimulation && GM->WorldState)
		{
			const int32 CurrentGold = GM->WorldState->GetItemCount(PlayerInvID, FName(TEXT("Item_GoldCoin")));
			if (CurrentGold >= 30)
			{
				GM->WorldSimulation->RemoveItemStack(PlayerInvID, FName(TEXT("Item_GoldCoin")), 30);

				FItemStack PotionStack(FName(TEXT("Item_Potion_Health")), 1, false, NAME_None, 0.5f, 30);
				GM->WorldSimulation->AddItemStack(PlayerInvID, PotionStack);

				if (APawn* PlayerPawn = CachedPlayer.Get())
				{
					if (USpecialStatsComponent* Stats = PlayerPawn->FindComponentByClass<USpecialStatsComponent>())
					{
						if (FItemStackContainer* UpdatedInv = GM->WorldState->Containers.Find(PlayerInvID))
						{
							Stats->RecalculateCarryWeight(UpdatedInv->Stacks);
						}
					}
				}

				if (AIHUD)
				{
					AIHUD->ShowNotification(TEXT("【交易达成】花费 30 金币购得金创药水 x1，已放入背包！"), FLinearColor(0.25f, 1.0f, 0.45f), 5.0f);
				}
			}
			else
			{
				if (AIHUD)
				{
					AIHUD->ShowNotification(FString::Printf(TEXT("【交易失败】金币不足！购买金创药水需要 30 金币 (当前持有: %d)"), CurrentGold), FLinearColor(1.0f, 0.3f, 0.3f), 4.0f);
				}
			}
		}
	}
	// 5. 治安官签发特别通行手谕事务 (拉迪姆): 获得手谕道具 + 北门所有守卫放行
	else if (EventTag == FName(TEXT("Act.Permit.Issued")))
	{
		if (GM && GM->WorldSimulation && GM->WorldState)
		{
			FItemStack PermitStack(FName(TEXT("Item_PassagePermit")), 1, false, NAME_None, 0.1f, 100);
			GM->WorldSimulation->AddItemStack(PlayerInvID, PermitStack);

			if (World)
			{
				for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
				{
					ACWNPCCharacter* GuardNPC = *It;
					if (GuardNPC && (GuardNPC->NPCID == FName(TEXT("Guard_Greg")) || GuardNPC->NPCID == FName(TEXT("Guard_Hans"))))
					{
						GuardNPC->BaseNegotiationDifficulty = 0;
						GuardNPC->SetCurrentDialogueNode(FName(TEXT("GateAlreadyOpen")));
						if (GuardNPC->CurrentBehaviorPackage != ENPCBehaviorPackage::Yield_OpenGate)
						{
							GuardNPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Yield_OpenGate);
						}
					}
				}
			}

			if (AIHUD)
			{
				AIHUD->ShowNotification(TEXT("【手谕签发】获得治安官亲笔签署的【北门通行手谕】，哨卡已准予放行！"), FLinearColor(0.3f, 0.9f, 1.0f), 5.0f);
			}
			UE_LOG(LogCW, Log, TEXT("[DialogueSession] Act.Permit.Issued 治安官手谕签发完毕。"));
		}
	}
}

void UDialogueSession::EndSession()
{
	bIsEnded = true;
	UE_LOG(LogCW, Log, TEXT("[DialogueSession] 对话会话结束，停留节点: %s"), *CurrentNodeID.ToString());
	OnSessionEnded.Broadcast();
}
