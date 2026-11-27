// Copyright CausalWorld Project. All Rights Reserved.

#include "Dialogue/CWHttpSemanticProvider.h"
#include "Dialogue/CWMockSemanticProvider.h"
#include "Dialogue/CWAgentMind.h"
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
FString IntentToString(ECWSocialIntent Intent)
{
	switch (Intent)
	{
	case ECWSocialIntent::RequestAccess: return TEXT("RequestAccess");
	case ECWSocialIntent::TradeOrOffer: return TEXT("TradeOrOffer");
	case ECWSocialIntent::PersuadeOrNegotiate: return TEXT("PersuadeOrNegotiate");
	case ECWSocialIntent::IntimidateOrExtort: return TEXT("IntimidateOrExtort");
	case ECWSocialIntent::ExposeOrAccuse: return TEXT("ExposeOrAccuse");
	case ECWSocialIntent::RequestService: return TEXT("RequestService");
	default: return TEXT("PersuadeOrNegotiate");
	}
}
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

FString UCWHttpSemanticProvider::BuildUserPrompt(const FCWSemanticQueryContext& Context)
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

FGuid UCWHttpSemanticProvider::RequestSemanticRouteAsync(const FCWSemanticQueryContext& Context, FOnSemanticRouteCompleted Callback)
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
		FCWSevenSlotOutput SafeReject;
		UCWAgentMind::Parse7SlotString(TEXT("[T:INVALID_AUTH][M:Node_None][E:DEFENSIVE][F:F_DENY_RULE][R:R_UNAUTHORIZED_ACTION][A:Verb.None][X:None]"), SafeReject);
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

			FCWSevenSlotOutput Parsed;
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
								bOk = UCWAgentMind::Parse7SlotString(ContentStr, Parsed);
							}
						}
					}
				}
			}

			if (!bOk)
			{
				UCWAgentMind::Parse7SlotString(TEXT("[T:REJECT][M:Node_None][E:DEFENSIVE][F:F_DENY_RULE][R:R_UNMET_PREREQUISITE][A:Verb.None][X:None]"), Parsed);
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
