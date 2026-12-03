// Copyright CausalWorld Project. All Rights Reserved.

#include "Dialogue/CWDialogueScriptAsset.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Core/CWLog.h"

bool UCWDialogueScriptAsset::LoadFromFile(const FString& FilePath)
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

bool UCWDialogueScriptAsset::ParseScriptText(const FString& ScriptContent)
{
	Nodes.Empty();

	TArray<FString> Lines;
	ScriptContent.ParseIntoArrayLines(Lines, false);

	FCWDialogueNode* CurrentNode = nullptr;
	FCWDialogueChoice* CurrentChoice = nullptr;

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

			FCWDialogueNode NewNode;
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

			FCWDialogueChoice NewChoice;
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
					if (ChNum == 2) CurrentChoice->Channel = ECWInteractionChannel::Channel2_AttributeCheck;
					else if (ChNum == 3) CurrentChoice->Channel = ECWInteractionChannel::Channel3_EvidenceLeverage;
					else CurrentChoice->Channel = ECWInteractionChannel::Channel1_NativeDirect;
				}
				else if (Directive.StartsWith(TEXT("require_truth ")))
				{
					CurrentChoice->RequiredTruthKey = FName(*Directive.Mid(14).TrimStartAndEnd());
				}
				else if (Directive.StartsWith(TEXT("require_not_truth ")))
				{
					CurrentChoice->ForbiddenTruthKey = FName(*Directive.Mid(18).TrimStartAndEnd());
				}
				else if (Directive.StartsWith(TEXT("require_belief ")))
				{
					CurrentChoice->RequiredBeliefKey = FName(*Directive.Mid(15).TrimStartAndEnd());
				}
				else if (Directive.StartsWith(TEXT("require_not_belief ")))
				{
					CurrentChoice->ForbiddenBeliefKey = FName(*Directive.Mid(19).TrimStartAndEnd());
				}
				else if (Directive.StartsWith(TEXT("require_coins ")))
				{
					CurrentChoice->RequiredMinCoins = FCString::Atoi(*Directive.Mid(14).TrimStartAndEnd());
				}
				else if (Directive.StartsWith(TEXT("require_fact ")))
				{
					CurrentChoice->RequiredFactID = FName(*Directive.Mid(13).TrimStartAndEnd());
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
			if (EmoStr == TEXT("RAGE")) CurrentNode->Emotion = ECWEmotion::Rage;
			else if (EmoStr == TEXT("ALERT")) CurrentNode->Emotion = ECWEmotion::Alert;
			else if (EmoStr == TEXT("SUSPICIOUS")) CurrentNode->Emotion = ECWEmotion::Suspicious;
			else if (EmoStr == TEXT("PANIC")) CurrentNode->Emotion = ECWEmotion::Panic;
			else if (EmoStr == TEXT("GREED")) CurrentNode->Emotion = ECWEmotion::Greed;
			else CurrentNode->Emotion = ECWEmotion::Calm;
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
		else if (Trimmed.StartsWith(TEXT("RevisitText:")))
		{
			CurrentNode->RevisitText = FText::FromString(Trimmed.Mid(12).TrimStartAndEnd());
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

const FCWDialogueNode* UCWDialogueScriptAsset::FindNode(FName NodeID) const
{
	return Nodes.Find(NodeID);
}

// ---------------------------------------------------------------------------
// UCWDialogueSession (对话运行时状态机)
