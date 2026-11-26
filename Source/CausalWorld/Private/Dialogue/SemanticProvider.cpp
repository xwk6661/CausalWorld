// Copyright CausalWorld Project. All Rights Reserved.

#include "Dialogue/SemanticProvider.h"
#include "Dialogue/AgentMind.h"
#include "Core/CWLog.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Dom/JsonObject.h"

static TAutoConsoleVariable<int32> CVarSemanticUseMock(
	TEXT("cw.Semantic.UseMock"),
	1,
	TEXT("1 = 使用本地确定性 7-Slot Mock 语义路由；0 = 发起异步第三方 HTTP API 请求（无密钥时安全回退安全拒答）"),
	ECVF_Default);

namespace
{
	bool HasChip(const FSemanticQueryContext& Ctx, const TCHAR* ChipName)
	{
		const FName Target(ChipName);
		return Ctx.SelectedChipIDs.Contains(Target);
	}

	bool HasAnyChipContaining(const FSemanticQueryContext& Ctx, const TCHAR* SubStr)
	{
		for (const FName& ID : Ctx.SelectedChipIDs)
		{
			if (ID.ToString().Contains(SubStr))
			{
				return true;
			}
		}
		return false;
	}

	FString IntentToString(ESocialIntent Intent)
	{
		switch (Intent)
		{
		case ESocialIntent::RequestAccess: return TEXT("RequestAccess");
		case ESocialIntent::TradeOrOffer: return TEXT("TradeOrOffer");
		case ESocialIntent::PersuadeOrNegotiate: return TEXT("PersuadeOrNegotiate");
		case ESocialIntent::IntimidateOrExtort: return TEXT("IntimidateOrExtort");
		case ESocialIntent::ExposeOrAccuse: return TEXT("ExposeOrAccuse");
		case ESocialIntent::RequestService: return TEXT("RequestService");
		default: return TEXT("PersuadeOrNegotiate");
		}
	}
}

FGuid UCWMockSemanticProvider::RequestSemanticRouteAsync(const FSemanticQueryContext& Context, FOnSemanticRouteCompleted Callback)
{
	const FGuid ReqId = FGuid::NewGuid();
	if (CancelledRequestIds.Contains(ReqId))
	{
		return ReqId;
	}

	const FSevenSlotOutput Out = EvaluateDeterministic7Slot(Context);
	if (Callback.IsBound() && !CancelledRequestIds.Contains(ReqId))
	{
		Callback.Execute(ReqId, true, Out);
	}
	return ReqId;
}

void UCWMockSemanticProvider::CancelRequest(const FGuid& RequestId)
{
	CancelledRequestIds.Add(RequestId);
}

void UCWMockSemanticProvider::CancelAllRequests()
{
	// Mock 同步立即返回，记录清空即可
	CancelledRequestIds.Empty();
}

FSevenSlotOutput UCWMockSemanticProvider::EvaluateDeterministic7Slot(const FSemanticQueryContext& Context)
{
	FSevenSlotOutput Out;
	auto Apply = [&Out](const FString& Raw) -> FSevenSlotOutput
	{
		UAgentMind::Parse7SlotString(Raw, Out);
		return Out;
	};

	const FName NPC = Context.TargetNPCID;
	const FName OptTarget = Context.OptionalTargetID;

	// =========================================================================
	// 1. 草药商/线人·涅拉 (NPC_ApothecaryNera)
	// =========================================================================
	if (NPC == FName(TEXT("NPC_ApothecaryNera")))
	{
		// TC-11 越权拦截：药商无执法逮捕权
		if (Context.Intent == ESocialIntent::ExposeOrAccuse &&
			(OptTarget == FName(TEXT("NPC_CaravanMasterDorn")) || OptTarget == FName(TEXT("NPC_AbbotCorvus")) || OptTarget == FName(TEXT("NPC_InquisitorVael"))))
		{
			return Apply(TEXT("[T:INVALID_AUTH][M:Node_None][E:FEARFUL][F:F_DENY_RULE][R:R_UNAUTHORIZED_ACTION][A:Verb.None][X:None]"));
		}

		// TC-01: 请求鉴毒
		if (Context.Intent == ESocialIntent::RequestService && HasChip(Context, TEXT("Item_SedativeVial")))
		{
			return Apply(TEXT("[T:DECISIVE][M:Q1_GatherClue][E:CALM][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.PerformService][X:Item_SedativeVial]"));
		}

		// TC-02: 胁迫签发伪造疫病诊断书
		if ((Context.Intent == ESocialIntent::IntimidateOrExtort || Context.Intent == ESocialIntent::RequestService) &&
			HasChip(Context, TEXT("Item_ApothecaryNote")) &&
			(HasChip(Context, TEXT("Item_SedativeVial")) || HasChip(Context, TEXT("Item_AconiteResidue"))))
		{
			return Apply(TEXT("[T:DECISIVE][M:Q1_CaseVerdict][E:FEARFUL][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.PerformService][X:Item_FakePlagueNote]"));
		}

		// TC-09 / TC-13: 购买开锁器
		if (Context.Intent == ESocialIntent::TradeOrOffer &&
			(OptTarget == FName(TEXT("Item_LockpickSet")) || HasChip(Context, TEXT("Item_PlayerCoins"))))
		{
			if (OptTarget == FName(TEXT("Gate_CellarVent")))
			{
				return Apply(TEXT("[T:DECISIVE][M:Q3_EscapeAbbey][E:COOPERATIVE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.GrantAccess][X:Gate_CellarVent]"));
			}
			return Apply(TEXT("[T:DECISIVE][M:Service_General][E:COOPERATIVE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.TransferItem][X:Item_LockpickSet]"));
		}

		// 询问通风通道或交出密匣换情报
		if (Context.Intent == ESocialIntent::RequestAccess || OptTarget == FName(TEXT("Gate_CellarVent")))
		{
			if (HasChip(Context, TEXT("Item_PlayerCoins")) || HasChip(Context, TEXT("Item_CipherBox")))
			{
				return Apply(TEXT("[T:DECISIVE][M:Q3_EscapeAbbey][E:COOPERATIVE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.GrantAccess][X:Gate_CellarVent]"));
			}
			return Apply(TEXT("[T:PARTIAL][M:Q3_EscapeAbbey][E:DEFENSIVE][F:F_ASK_GAP][R:R_INSUFFICIENT_RESOURCES][A:Verb.None][X:Gate_CellarVent]"));
		}

		return Apply(TEXT("[T:PARTIAL][M:Service_General][E:DEFENSIVE][F:F_ASK_GAP][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.None][X:None]"));
	}

	// =========================================================================
	// 2. 裁判官·维尔 (NPC_InquisitorVael)
	// =========================================================================
	if (NPC == FName(TEXT("NPC_InquisitorVael")))
	{
		const bool bSuspectsPoison = Context.VisibleNPCBeliefs.Contains(FName(TEXT("Belief.Vael.SuspectsPoison"))) &&
			Context.VisibleNPCBeliefs[FName(TEXT("Belief.Vael.SuspectsPoison"))].Equals(TEXT("true"), ESearchCase::IgnoreCase);

		// TC-05 / TC-06: 出示伪造疫病诊断书
		if (HasChip(Context, TEXT("Item_FakePlagueNote")))
		{
			if (bSuspectsPoison)
			{
				return Apply(TEXT("[T:CONTRADICTORY][M:Q1_CaseVerdict][E:HOSTILE][F:F_EXPOSE_LIE][R:R_CONTRADICTS_BELIEF][A:Verb.None][X:Item_FakePlagueNote]"));
			}
			return Apply(TEXT("[T:DECISIVE][M:Q1_CaseVerdict][E:CALM][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.TransferItem][X:Item_RoyalPass]"));
		}

		// TC-10: 提交地窖私酒账本，调离维尔前往地窖巡查 30s
		if (Context.Intent == ESocialIntent::ExposeOrAccuse &&
			HasChip(Context, TEXT("Item_CellarLedger")) &&
			(OptTarget == FName(TEXT("Zone_ApothecaryCellar")) || OptTarget == FName(TEXT("None"))))
		{
			return Apply(TEXT("[T:DECISIVE][M:Q3_EscapeAbbey][E:HOSTILE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.DispatchMove][X:Zone_ApothecaryCellar]"));
		}

		// TC-03 / TC-04: 指控院长科沃斯 -> 触发两拍搜身 InspectTarget
		if (Context.Intent == ESocialIntent::ExposeOrAccuse && OptTarget == FName(TEXT("NPC_AbbotCorvus")))
		{
			if (Context.SelectedChipIDs.Num() > 0 || HasAnyChipContaining(Context, TEXT("Fact")) || HasAnyChipContaining(Context, TEXT("Poison")))
			{
				return Apply(TEXT("[T:DECISIVE][M:Q1_CaseVerdict][E:SUSPICIOUS][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.InspectTarget][X:NPC_AbbotCorvus]"));
			}
			return Apply(TEXT("[T:PARTIAL][M:Q1_CaseVerdict][E:SUSPICIOUS][F:F_ASK_GAP][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.InspectTarget][X:NPC_AbbotCorvus]"));
		}

		// 路径 1 & TC-14: 指控真凶多恩
		if (Context.Intent == ESocialIntent::ExposeOrAccuse && OptTarget == FName(TEXT("NPC_CaravanMasterDorn")))
		{
			const bool bHasResidue = HasChip(Context, TEXT("Item_AconiteResidue"));
			const bool bHasCipher = HasChip(Context, TEXT("Item_CipherBox"));
			const bool bHasVial = HasChip(Context, TEXT("Item_SedativeVial"));
			const bool bHasPoisonFact = HasChip(Context, TEXT("Belief.Player.PoisonIsAconite"));

			if ((bHasResidue && (bHasCipher || bHasVial || bHasPoisonFact)) || (bHasCipher && bHasVial && bHasPoisonFact))
			{
				return Apply(TEXT("[T:DECISIVE][M:Q1_CaseVerdict][E:HOSTILE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.EngageHostile][X:NPC_CaravanMasterDorn]"));
			}
			if (bHasResidue || bHasCipher || bHasVial)
			{
				return Apply(TEXT("[T:LEVERAGE][M:Q1_CaseVerdict][E:SUSPICIOUS][F:F_ASK_GAP][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.None][X:NPC_CaravanMasterDorn]"));
			}
			return Apply(TEXT("[T:PARTIAL][M:Q1_CaseVerdict][E:SUSPICIOUS][F:F_ASK_GAP][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.None][X:NPC_CaravanMasterDorn]"));
		}

		// 向维尔呈交王室加密铁匣
		if (HasChip(Context, TEXT("Item_CipherBox")) &&
			(Context.Intent == ESocialIntent::PersuadeOrNegotiate || Context.Intent == ESocialIntent::TradeOrOffer))
		{
			return Apply(TEXT("[T:DECISIVE][M:Q2_DeliverOrScam][E:CALM][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.TransferItem][X:Item_RoyalPass]"));
		}

		return Apply(TEXT("[T:PARTIAL][M:Q1_CaseVerdict][E:ALERT][F:F_ASK_GAP][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.None][X:None]"));
	}

	// =========================================================================
	// 3. 院长·科沃斯 (NPC_AbbotCorvus)
	// =========================================================================
	if (NPC == FName(TEXT("NPC_AbbotCorvus")))
	{
		const bool bBoxDestroyed = Context.VisibleNPCBeliefs.Contains(FName(TEXT("Truth.CipherBox.Destroyed"))) &&
			Context.VisibleNPCBeliefs[FName(TEXT("Truth.CipherBox.Destroyed"))].Equals(TEXT("true"), ESearchCase::IgnoreCase);

		// 账本勒索院长交出钟楼暗道钥匙
		if (HasChip(Context, TEXT("Item_CellarLedger")) &&
			(Context.Intent == ESocialIntent::IntimidateOrExtort || Context.Intent == ESocialIntent::ExposeOrAccuse))
		{
			return Apply(TEXT("[T:LEVERAGE][M:Q3_EscapeAbbey][E:FEARFUL][F:F_BLACKMAIL_YIELD][R:G_REASON_SELF_GUILT][A:Verb.TransferItem][X:Item_BellTowerKey]"));
		}

		// 交付真密匣或空木匣
		if (HasChip(Context, TEXT("Item_CipherBox")) || HasChip(Context, TEXT("Item_BlankDecoyBox")))
		{
			return Apply(TEXT("[T:DECISIVE][M:Q2_DeliverOrScam][E:COOPERATIVE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.GrantAccess][X:Gate_BellTowerSecret]"));
		}

		// TC-15: 密匣已销毁时的自愈改道引导
		if (bBoxDestroyed || HasChip(Context, TEXT("Truth.CipherBox.Destroyed")))
		{
			return Apply(TEXT("[T:PARTIAL][M:Q3_EscapeAbbey][E:DEFENSIVE][F:F_REDIRECT_ALT][R:R_UNMET_PREREQUISITE][A:Verb.None][X:None]"));
		}

		return Apply(TEXT("[T:PARTIAL][M:Q2_DeliverOrScam][E:DEFENSIVE][F:F_ASK_GAP][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.None][X:None]"));
	}

	// =========================================================================
	// 4. 商队领队·多恩 (NPC_CaravanMasterDorn)
	// =========================================================================
	if (NPC == FName(TEXT("NPC_CaravanMasterDorn")))
	{
		// TC-08: 跨 NPC 离间火并（揭发维尔已知真相）
		if (Context.Intent == ESocialIntent::ExposeOrAccuse &&
			(OptTarget == FName(TEXT("NPC_InquisitorVael")) || HasChip(Context, TEXT("Fact_Notice_Read")) ||
			 HasChip(Context, TEXT("Item_ApothecaryNote")) || HasChip(Context, TEXT("Item_CellarLedger")) ||
			 HasChip(Context, TEXT("Belief.Player.PoisonIsAconite"))))
		{
			return Apply(TEXT("[T:DECISIVE][M:Q3_EscapeAbbey][E:ALERT][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.ModifyRelation][X:NPC_InquisitorVael]"));
		}

		// TC-07 & TC-12: 交易/交付真密匣或空木匣
		if (Context.Intent == ESocialIntent::TradeOrOffer || Context.Intent == ESocialIntent::RequestAccess)
		{
			if (HasChip(Context, TEXT("Item_BlankDecoyBox")) || HasChip(Context, TEXT("Item_CipherBox")))
			{
				return Apply(TEXT("[T:DECISIVE][M:Q2_DeliverOrScam][E:COOPERATIVE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.GrantAccess][X:Gate_StableExit]"));
			}
			// 若未带密匣却试图交易或空口提密匣，产出待由硬门禁校验/拦截的提案或直接拒答
			return Apply(TEXT("[T:CONTRADICTORY][M:Q2_DeliverOrScam][E:HOSTILE][F:F_EXPOSE_LIE][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.None][X:None]"));
		}

		return Apply(TEXT("[T:REJECT][M:Node_None][E:HOSTILE][F:F_DENY_RULE][R:R_LOW_DISPOSITION][A:Verb.None][X:None]"));
	}

	return Apply(TEXT("[T:REJECT][M:Node_None][E:CALM][F:F_WRONG_NPC][R:G_REASON_NO_JURISDICTION][A:Verb.None][X:None]"));
}

UCWHttpSemanticProvider::UCWHttpSemanticProvider()
{
	MockFallback = nullptr;
}

bool UCWHttpSemanticProvider::ShouldUseMock()
{
	return CVarSemanticUseMock.GetValueOnAnyThread() != 0;
}

FString UCWHttpSemanticProvider::BuildSystemPrompt()
{
	return TEXT(
		"You are a deterministic open-world RPG semantic router. "
		"NEVER output natural language dialogue. Output ONLY one compact 7-Slot line:\n"
		"[T:<DECISIVE|LEVERAGE|PARTIAL|REJECT|CONTRADICTORY|INVALID_AUTH>]"
		"[M:<NodeID|Service_General|Node_None|STAY>]"
		"[E:<CALM|COOPERATIVE|DEFENSIVE|SUSPICIOUS|ALERT|FEARFUL|GREED|HOSTILE>]"
		"[F:<F_GRANT_ACCESS|F_ASK_GAP|F_BLACKMAIL_YIELD|F_EXPOSE_LIE|F_DENY_RULE|F_REDIRECT_ALT|F_WRONG_NPC>]"
		"[R:<R_NONE|R_MISSING_EVIDENCE_OR_ITEM|R_UNMET_PREREQUISITE|R_LOW_DISPOSITION|R_CONTRADICTS_BELIEF|R_INSUFFICIENT_RESOURCES|R_UNAUTHORIZED_ACTION>]"
		"[A:<Verb.None|Verb.GrantAccess|Verb.TransferItem|Verb.InspectTarget|Verb.DispatchMove|Verb.ModifyRelation|Verb.EngageHostile|Verb.PerformService|Verb.UpdateBelief>]"
		"[X:<TargetID|None>]");
}

FString UCWHttpSemanticProvider::BuildUserPrompt(const FSemanticQueryContext& Context)
{
	FString Chips;
	for (int32 i = 0; i < Context.SelectedChipIDs.Num(); ++i)
	{
		if (i > 0) Chips += TEXT(", ");
		Chips += Context.SelectedChipIDs[i].ToString();
	}
	if (Chips.IsEmpty()) Chips = TEXT("None");

	FString Beliefs;
	for (const auto& Pair : Context.VisibleNPCBeliefs)
	{
		Beliefs += FString::Printf(TEXT("%s=%s; "), *Pair.Key.ToString(), *Pair.Value);
	}
	if (Beliefs.IsEmpty()) Beliefs = TEXT("None");

	return FString::Printf(
		TEXT("TargetNPC=%s\nIntent=%s\nChips=[%s]\nOptionalTarget=%s\nPlayerCoins=%d\nVisibleNPCBeliefs={%s}"),
		*Context.TargetNPCID.ToString(),
		*IntentToString(Context.Intent),
		*Chips,
		*Context.OptionalTargetID.ToString(),
		Context.PlayerCoins,
		*Beliefs);
}

FGuid UCWHttpSemanticProvider::RequestSemanticRouteAsync(const FSemanticQueryContext& Context, FOnSemanticRouteCompleted Callback)
{
	if (ShouldUseMock())
	{
		if (!MockFallback)
		{
			MockFallback = NewObject<UCWMockSemanticProvider>(this);
		}
		return MockFallback->RequestSemanticRouteAsync(Context, Callback);
	}

	const FGuid ReqId = FGuid::NewGuid();
	FString ApiKey = ApiKeyOverride;
	if (ApiKey.IsEmpty())
	{
		ApiKey = FPlatformMisc::GetEnvironmentVariable(TEXT("CW_LLM_API_KEY"));
	}
	if (ApiKey.IsEmpty())
	{
		ApiKey = FPlatformMisc::GetEnvironmentVariable(TEXT("OPENAI_API_KEY"));
	}

	if (ApiKey.IsEmpty())
	{
		UE_LOG(LogCW, Warning, TEXT("[SemanticHTTP] cw.Semantic.UseMock=0 但未设置 CW_LLM_API_KEY，返回安全拒答。"));
		FSevenSlotOutput SafeReject;
		UAgentMind::Parse7SlotString(TEXT("[T:INVALID_AUTH][M:Node_None][E:DEFENSIVE][F:F_DENY_RULE][R:R_UNAUTHORIZED_ACTION][A:Verb.None][X:None]"), SafeReject);
		if (Callback.IsBound())
		{
			Callback.Execute(ReqId, false, SafeReject);
		}
		return ReqId;
	}

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(ApiEndpoint);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *ApiKey));
	Request->SetTimeout(TimeoutSeconds);

	TSharedRef<FJsonObject> BodyObj = MakeShared<FJsonObject>();
	BodyObj->SetStringField(TEXT("model"), ModelName);
	BodyObj->SetNumberField(TEXT("temperature"), 0.0);
	BodyObj->SetNumberField(TEXT("max_tokens"), 80);

	TArray<TSharedPtr<FJsonValue>> Messages;
	{
		TSharedRef<FJsonObject> SysMsg = MakeShared<FJsonObject>();
		SysMsg->SetStringField(TEXT("role"), TEXT("system"));
		SysMsg->SetStringField(TEXT("content"), BuildSystemPrompt());
		Messages.Add(MakeShared<FJsonValueObject>(SysMsg));

		TSharedRef<FJsonObject> UserMsg = MakeShared<FJsonObject>();
		UserMsg->SetStringField(TEXT("role"), TEXT("user"));
		UserMsg->SetStringField(TEXT("content"), BuildUserPrompt(Context));
		Messages.Add(MakeShared<FJsonValueObject>(UserMsg));
	}
	BodyObj->SetArrayField(TEXT("messages"), Messages);

	FString BodyStr;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&BodyStr);
	FJsonSerializer::Serialize(BodyObj, Writer);
	Request->SetContentAsString(BodyStr);

	TWeakObjectPtr<UCWHttpSemanticProvider> WeakThis(this);
	Request->OnProcessRequestComplete().BindLambda(
		[WeakThis, ReqId, Callback](FHttpRequestPtr Req, FHttpResponsePtr Resp, bool bConnectedSuccessfully)
		{
			if (WeakThis.IsValid())
			{
				WeakThis->ActiveRequests.Remove(ReqId);
			}

			FSevenSlotOutput Parsed;
			bool bOk = false;
			if (bConnectedSuccessfully && Resp.IsValid() && EHttpResponseCodes::IsOk(Resp->GetResponseCode()))
			{
				TSharedPtr<FJsonObject> RespObj;
				TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Resp->GetContentAsString());
				if (FJsonSerializer::Deserialize(Reader, RespObj) && RespObj.IsValid())
				{
					const TArray<TSharedPtr<FJsonValue>>* ChoicesArr = nullptr;
					if (RespObj->TryGetArrayField(TEXT("choices"), ChoicesArr) && ChoicesArr && ChoicesArr->Num() > 0)
					{
						TSharedPtr<FJsonObject> FirstChoice = (*ChoicesArr)[0]->AsObject();
						const TSharedPtr<FJsonObject>* MsgObj = nullptr;
						if (FirstChoice.IsValid() && FirstChoice->TryGetObjectField(TEXT("message"), MsgObj) && MsgObj)
						{
							FString ContentStr;
							if ((*MsgObj)->TryGetStringField(TEXT("content"), ContentStr))
							{
								bOk = UAgentMind::Parse7SlotString(ContentStr, Parsed);
							}
						}
					}
				}
			}

			if (!bOk)
			{
				UAgentMind::Parse7SlotString(TEXT("[T:REJECT][M:Node_None][E:DEFENSIVE][F:F_DENY_RULE][R:R_UNMET_PREREQUISITE][A:Verb.None][X:None]"), Parsed);
			}

			if (Callback.IsBound())
			{
				Callback.Execute(ReqId, bOk, Parsed);
			}
		});

	ActiveRequests.Add(ReqId, Request);
	Request->ProcessRequest();
	return ReqId;
}

void UCWHttpSemanticProvider::CancelRequest(const FGuid& RequestId)
{
	if (TSharedPtr<IHttpRequest, ESPMode::ThreadSafe>* Found = ActiveRequests.Find(RequestId))
	{
		if (Found->IsValid())
		{
			(*Found)->CancelRequest();
		}
		ActiveRequests.Remove(RequestId);
	}
	if (MockFallback)
	{
		MockFallback->CancelRequest(RequestId);
	}
}

void UCWHttpSemanticProvider::CancelAllRequests()
{
	for (auto& Pair : ActiveRequests)
	{
		if (Pair.Value.IsValid())
		{
			Pair.Value->CancelRequest();
		}
	}
	ActiveRequests.Empty();
	if (MockFallback)
	{
		MockFallback->CancelAllRequests();
	}
}
