// Copyright CausalWorld Project. All Rights Reserved.

#include "Dialogue/CWTopicCardDataAsset.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Core/CWLog.h"

namespace
{
	// RFC-4180 风格单行 CSV 解析（支持双引号内包含逗号与转义引号 ""）
	void ParseCSVRowFields(const FString& Line, TArray<FString>& OutFields)
	{
		OutFields.Reset();
		FString Current;
		bool bInQuotes = false;

		for (int32 i = 0; i < Line.Len(); ++i)
		{
			const TCHAR Ch = Line[i];
			if (Ch == TEXT('"'))
			{
				if (bInQuotes && i + 1 < Line.Len() && Line[i + 1] == TEXT('"'))
				{
					Current.AppendChar(TEXT('"'));
					++i;
				}
				else
				{
					bInQuotes = !bInQuotes;
				}
			}
			else if (Ch == TEXT(',') && !bInQuotes)
			{
				OutFields.Add(Current);
				Current.Empty();
			}
			else
			{
				Current.AppendChar(Ch);
			}
		}
		OutFields.Add(Current);
	}

	ECWEmotion ParseEmotionName(const FString& Raw)
	{
		const FString Upper = Raw.TrimStartAndEnd().ToUpper();
		if (Upper == TEXT("ALERT")) return ECWEmotion::Alert;
		if (Upper == TEXT("SUSPICIOUS")) return ECWEmotion::Suspicious;
		if (Upper == TEXT("FEARFUL")) return ECWEmotion::Fearful;
		if (Upper == TEXT("PANIC")) return ECWEmotion::Panic;
		if (Upper == TEXT("GREED")) return ECWEmotion::Greed;
		if (Upper == TEXT("RAGE") || Upper == TEXT("HOSTILE")) return ECWEmotion::Hostile;
		if (Upper == TEXT("COOPERATIVE")) return ECWEmotion::Cooperative;
		if (Upper == TEXT("DEFENSIVE")) return ECWEmotion::Defensive;
		return ECWEmotion::Calm;
	}

	ECWTopicConsumeMode ParseConsumeModeName(const FString& Raw)
	{
		const FString Clean = Raw.TrimStartAndEnd();
		if (Clean.Equals(TEXT("RepeatableUntilFact"), ESearchCase::IgnoreCase))
		{
			return ECWTopicConsumeMode::RepeatableUntilFact;
		}
		if (Clean.Equals(TEXT("Repeatable"), ESearchCase::IgnoreCase))
		{
			return ECWTopicConsumeMode::Repeatable;
		}
		return ECWTopicConsumeMode::Once;
	}

	bool EvaluateAtomicPredicate(
		const FString& RawAtom,
		const UCWWorldState* WS,
		const UCWSpecialStatsComponent* Stats,
		const TSet<FName>& ConsumedTopics)
	{
		const FString Atom = RawAtom.TrimStartAndEnd();
		if (Atom.IsEmpty() || Atom.Equals(TEXT("true"), ESearchCase::IgnoreCase))
		{
			return true;
		}
		if (Atom.Equals(TEXT("false"), ESearchCase::IgnoreCase))
		{
			return false;
		}

		// HasItem(Item_X)
		if (Atom.StartsWith(TEXT("HasItem(")) && Atom.EndsWith(TEXT(")")))
		{
			const FName ItemID(*Atom.Mid(8, Atom.Len() - 9).TrimStartAndEnd());
			return WS && WS->HasItem(FName(TEXT("Player_Inventory")), ItemID, 1);
		}

		// Visited(TopicID)
		if (Atom.StartsWith(TEXT("Visited(")) && Atom.EndsWith(TEXT(")")))
		{
			const FName TopicID(*Atom.Mid(8, Atom.Len() - 9).TrimStartAndEnd());
			return ConsumedTopics.Contains(TopicID);
		}

		// Coins>=N
		if (Atom.StartsWith(TEXT("Coins>=")))
		{
			const int32 Required = FCString::Atoi(*Atom.Mid(7).TrimStartAndEnd());
			const int32 Owned = WS ? WS->GetItemCount(FName(TEXT("Player_Inventory")), FName(TEXT("Item_PlayerCoins"))) : 0;
			return Owned >= Required;
		}

		// Stat(Intelligence)>=7
		if (Atom.StartsWith(TEXT("Stat(")))
		{
			const int32 CloseParen = Atom.Find(TEXT(")>="));
			if (CloseParen != INDEX_NONE && Stats)
			{
				const FString StatName = Atom.Mid(5, CloseParen - 5).TrimStartAndEnd();
				const int32 MinVal = FCString::Atoi(*Atom.Mid(CloseParen + 3).TrimStartAndEnd());
				int32 CurVal = 0;
				if (StatName.Equals(TEXT("Strength"), ESearchCase::IgnoreCase)) CurVal = Stats->Strength;
				else if (StatName.Equals(TEXT("Perception"), ESearchCase::IgnoreCase)) CurVal = Stats->Perception;
				else if (StatName.Equals(TEXT("Endurance"), ESearchCase::IgnoreCase)) CurVal = Stats->Endurance;
				else if (StatName.Equals(TEXT("Charisma"), ESearchCase::IgnoreCase)) CurVal = Stats->Charisma;
				else if (StatName.Equals(TEXT("Intelligence"), ESearchCase::IgnoreCase)) CurVal = Stats->Intelligence;
				else if (StatName.Equals(TEXT("Agility"), ESearchCase::IgnoreCase)) CurVal = Stats->Agility;
				else if (StatName.Equals(TEXT("Luck"), ESearchCase::IgnoreCase)) CurVal = Stats->Luck;
				else CurVal = Stats->GetDerivedSkill(FName(*StatName));
				return CurVal >= MinVal;
			}
			return false;
		}

		if (!WS)
		{
			return false;
		}

		// Truth.* / Belief.* / Fact_* / GlobalFacts fallback
		if (Atom.StartsWith(TEXT("Truth.")))
		{
			return WS->IsWorldTruthTrue(FName(*Atom));
		}
		if (Atom.StartsWith(TEXT("Belief.")))
		{
			return WS->IsNPCBeliefTrue(FName(*Atom));
		}
		return WS->HasGlobalFact(FName(*Atom));
	}

	// 简单递归下降布尔求值器: || -> && -> ! / () / Atom
	class FTopicFormulaParser
	{
	public:
		FTopicFormulaParser(const FString& InExpr, const UCWWorldState* InWS, const UCWSpecialStatsComponent* InStats, const TSet<FName>& InConsumed)
			: Expr(InExpr), WS(InWS), Stats(InStats), Consumed(InConsumed), Pos(0)
		{}

		bool ParseOr()
		{
			bool Val = ParseAnd();
			while (true)
			{
				SkipWS();
				if (MatchToken(TEXT("||")))
				{
					const bool Right = ParseAnd();
					Val = Val || Right;
				}
				else
				{
					break;
				}
			}
			return Val;
		}

	private:
		const FString& Expr;
		const UCWWorldState* WS;
		const UCWSpecialStatsComponent* Stats;
		const TSet<FName>& Consumed;
		int32 Pos;

		void SkipWS()
		{
			while (Pos < Expr.Len() && FChar::IsWhitespace(Expr[Pos]))
			{
				++Pos;
			}
		}

		bool MatchToken(const TCHAR* Tok)
		{
			SkipWS();
			const int32 Len = FCString::Strlen(Tok);
			if (Pos + Len <= Expr.Len() && Expr.Mid(Pos, Len) == Tok)
			{
				Pos += Len;
				return true;
			}
			return false;
		}

		bool ParseAnd()
		{
			bool Val = ParseUnary();
			while (true)
			{
				SkipWS();
				if (MatchToken(TEXT("&&")))
				{
					const bool Right = ParseUnary();
					Val = Val && Right;
				}
				else
				{
					break;
				}
			}
			return Val;
		}

		bool ParseUnary()
		{
			SkipWS();
			if (MatchToken(TEXT("!")))
			{
				return !ParseUnary();
			}
			if (MatchToken(TEXT("(")))
			{
				const bool Val = ParseOr();
				MatchToken(TEXT(")"));
				return Val;
			}
			const int32 Start = Pos;
			int32 ParenDepth = 0;
			while (Pos < Expr.Len())
			{
				const TCHAR Ch = Expr[Pos];
				if (Ch == TEXT('('))
				{
					++ParenDepth;
				}
				else if (Ch == TEXT(')'))
				{
					if (ParenDepth == 0)
					{
						break;
					}
					--ParenDepth;
				}
				else if (ParenDepth == 0 &&
					((Pos + 1 < Expr.Len() && Expr[Pos] == TEXT('&') && Expr[Pos + 1] == TEXT('&')) ||
					 (Pos + 1 < Expr.Len() && Expr[Pos] == TEXT('|') && Expr[Pos + 1] == TEXT('|'))))
				{
					break;
				}
				++Pos;
			}
			return EvaluateAtomicPredicate(Expr.Mid(Start, Pos - Start), WS, Stats, Consumed);
		}
	};
}

bool UCWTopicCardDataAsset::LoadFromCSVFile(const FString& RelativeOrFullPath, FName FilterNPCID)
{
	FString FullPath = RelativeOrFullPath;
	if (FPaths::IsRelative(FullPath))
	{
		FullPath = FPaths::ProjectContentDir() / RelativeOrFullPath;
	}
	if (!FPaths::FileExists(FullPath))
	{
		return false;
	}

	FString Content;
	if (!FFileHelper::LoadFileToString(Content, *FullPath))
	{
		return false;
	}

	Cards.Reset();
	TArray<FString> Lines;
	Content.ParseIntoArrayLines(Lines, true);
	if (Lines.Num() <= 1)
	{
		return false;
	}

	TArray<FString> Headers;
	ParseCSVRowFields(Lines[0], Headers);
	TMap<FString, int32> ColIdx;
	for (int32 i = 0; i < Headers.Num(); ++i)
	{
		ColIdx.Add(Headers[i].TrimStartAndEnd(), i);
	}

	auto GetField = [&](const TArray<FString>& Row, const TCHAR* Name) -> FString
	{
		if (const int32* Idx = ColIdx.Find(Name))
		{
			return Row.IsValidIndex(*Idx) ? Row[*Idx] : FString();
		}
		return FString();
	};

	for (int32 LineIdx = 1; LineIdx < Lines.Num(); ++LineIdx)
	{
		TArray<FString> Fields;
		ParseCSVRowFields(Lines[LineIdx], Fields);
		if (Fields.Num() < 4)
		{
			continue;
		}

		const FName NPCID(*GetField(Fields, TEXT("SpeakerNPCID")).TrimStartAndEnd());
		if (!FilterNPCID.IsNone() && NPCID != FilterNPCID)
		{
			continue;
		}

		FCWDialogueTopicCard Card;
		Card.TopicID = FName(*GetField(Fields, TEXT("TopicID")).TrimStartAndEnd());
		Card.SpeakerNPCID = NPCID;
		const FString ParentStr = GetField(Fields, TEXT("ParentTopicID")).TrimStartAndEnd();
		Card.ParentTopicID = ParentStr.IsEmpty() ? NAME_None : FName(*ParentStr);
		Card.PromptText = FText::FromString(GetField(Fields, TEXT("PromptText")));
		Card.ConditionFormula = GetField(Fields, TEXT("ConditionFormula"));
		if (Card.ParentTopicID.IsNone())
		{
			const FString CondTrim = Card.ConditionFormula.TrimStartAndEnd();
			if (CondTrim.StartsWith(TEXT("Visited(")) && CondTrim.EndsWith(TEXT(")")) &&
				!CondTrim.Contains(TEXT("&&")) && !CondTrim.Contains(TEXT("||")))
			{
				const FString InferredParent = CondTrim.Mid(8, CondTrim.Len() - 9).TrimStartAndEnd();
				if (!InferredParent.IsEmpty())
				{
					Card.ParentTopicID = FName(*InferredParent);
				}
			}
		}
		Card.ConsumeMode = ParseConsumeModeName(GetField(Fields, TEXT("ConsumeMode")));
		const FString UntilStr = GetField(Fields, TEXT("ConsumeUntilKey")).TrimStartAndEnd();
		Card.ConsumeUntilKey = UntilStr.IsEmpty() ? NAME_None : FName(*UntilStr);
		Card.Priority = FCString::Atoi(*GetField(Fields, TEXT("Priority")));
		const int32 ChNum = FCString::Atoi(*GetField(Fields, TEXT("Channel")));
		Card.Channel = (ChNum == 3) ? ECWInteractionChannel::Channel3_EvidenceLeverage
			: (ChNum == 2 ? ECWInteractionChannel::Channel2_AttributeCheck : ECWInteractionChannel::Channel1_NativeDirect);
		Card.ResponseEmotion = ParseEmotionName(GetField(Fields, TEXT("ResponseEmotion")));
		Card.ResponseText = FText::FromString(GetField(Fields, TEXT("ResponseText")));
		Card.RevisitText = FText::FromString(GetField(Fields, TEXT("RevisitText")));

		const FString ProdRaw = GetField(Fields, TEXT("ProducesFacts"));
		TArray<FString> ProdTokens;
		ProdRaw.ParseIntoArray(ProdTokens, TEXT("|"), true);
		for (const FString& Tok : ProdTokens)
		{
			const FString Clean = Tok.TrimStartAndEnd();
			if (!Clean.IsEmpty())
			{
				Card.ProducesFacts.Add(FName(*Clean));
			}
		}

		const FString EvtStr = GetField(Fields, TEXT("DispatchesEvent")).TrimStartAndEnd();
		Card.DispatchesEvent = EvtStr.IsEmpty() ? NAME_None : FName(*EvtStr);

		const FString AlertVar = GetField(Fields, TEXT("Variant_Alert")).TrimStartAndEnd();
		if (!AlertVar.IsEmpty()) Card.MoodVariants.Add(FName(TEXT("ALERT")), AlertVar);
		const FString HostileVar = GetField(Fields, TEXT("Variant_Hostile")).TrimStartAndEnd();
		if (!HostileVar.IsEmpty()) Card.MoodVariants.Add(FName(TEXT("HOSTILE")), HostileVar);
		const FString FriendlyVar = GetField(Fields, TEXT("Variant_Cooperative")).TrimStartAndEnd();
		if (!FriendlyVar.IsEmpty()) Card.MoodVariants.Add(FName(TEXT("COOPERATIVE")), FriendlyVar);

		if (!Card.TopicID.IsNone())
		{
			Cards.Add(MoveTemp(Card));
		}
	}

	UE_LOG(LogCW, Log, TEXT("[TopicCards] 已为 %s 加载 %d 张扁平事实黑板话题卡。"),
		*FilterNPCID.ToString(), Cards.Num());
	return Cards.Num() > 0;
}

bool UCWTopicCardDataAsset::EvaluateConditionFormula(
	const FString& Formula,
	const UCWWorldState* WS,
	const UCWSpecialStatsComponent* Stats,
	const TSet<FName>& ConsumedTopics)
{
	const FString Clean = Formula.TrimStartAndEnd();
	if (Clean.IsEmpty())
	{
		return true;
	}
	FTopicFormulaParser Parser(Clean, WS, Stats, ConsumedTopics);
	return Parser.ParseOr();
}

FString UCWTopicCardDataAsset::PickCardResponseText(
	const FCWDialogueTopicCard& Card,
	ECWEmotion CurrentMood,
	bool bIsRevisit)
{
	if (bIsRevisit && !Card.RevisitText.IsEmpty())
	{
		return Card.RevisitText.ToString();
	}

	FName MoodKey = NAME_None;
	if (CurrentMood == ECWEmotion::Alert || CurrentMood == ECWEmotion::Suspicious) MoodKey = FName(TEXT("ALERT"));
	else if (CurrentMood == ECWEmotion::Hostile || CurrentMood == ECWEmotion::Rage || CurrentMood == ECWEmotion::Fearful) MoodKey = FName(TEXT("HOSTILE"));
	else if (CurrentMood == ECWEmotion::Cooperative) MoodKey = FName(TEXT("COOPERATIVE"));

	if (!MoodKey.IsNone())
	{
		if (const FString* Var = Card.MoodVariants.Find(MoodKey))
		{
			if (!Var->IsEmpty())
			{
				return *Var;
			}
		}
	}

	return Card.ResponseText.ToString();
}
