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
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Core/CWTypes.h"

static TAutoConsoleVariable<int32> CVarSemanticUseMock(
	TEXT("cw.Semantic.UseMock"),
	1,
	TEXT("1 = 使用本地确定性 7-Slot Mock 语义路由；0 = 发起异步第三方 HTTP API 请求（支持 Config/aiworld_llm.json）"),
	ECVF_Default);

namespace
{
bool bLlmConfigLoadedOnce = false;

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

FString VerbToPromptString(ECWWorldVerb Verb)
{
	switch (Verb)
	{
	case ECWWorldVerb::None: return TEXT("Verb.None");
	case ECWWorldVerb::GrantAccess: return TEXT("Verb.GrantAccess");
	case ECWWorldVerb::TransferItem: return TEXT("Verb.TransferItem");
	case ECWWorldVerb::InspectTarget: return TEXT("Verb.InspectTarget");
	case ECWWorldVerb::DispatchMove: return TEXT("Verb.DispatchMove");
	case ECWWorldVerb::ModifyRelation: return TEXT("Verb.ModifyRelation");
	case ECWWorldVerb::EngageHostile: return TEXT("Verb.EngageHostile");
	case ECWWorldVerb::PerformService: return TEXT("Verb.PerformService");
	case ECWWorldVerb::UpdateBelief: return TEXT("Verb.UpdateBelief");
	default: return TEXT("Verb.None");
	}
}

void WriteAIInteractionTrace(const FString& Entry)
{
	const FString TraceLogFilePath = FPaths::ProjectSavedDir() / TEXT("Logs/AI_Interactions.log");
	const FString Timestamp = FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M:%S"));
	const FString Block = FString::Printf(TEXT("[%s] %s\n"), *Timestamp, *Entry);
	FFileHelper::SaveStringToFile(
		Block,
		*TraceLogFilePath,
		FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
		&IFileManager::Get(),
		FILEWRITE_Append);
}
}

UCWHttpSemanticProvider::UCWHttpSemanticProvider()
{
	MockFallback = nullptr;
	EnsureConfigLoaded();
}

void UCWHttpSemanticProvider::EnsureConfigLoaded()
{
	const FString ConfigPath = FPaths::ProjectConfigDir() / TEXT("aiworld_llm.json");
	FString JsonStr;
	if (FPaths::FileExists(ConfigPath) && FFileHelper::LoadFileToString(JsonStr, *ConfigPath))
	{
		TSharedPtr<FJsonObject> RootObj;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonStr);
		if (FJsonSerializer::Deserialize(Reader, RootObj) && RootObj.IsValid())
		{
			FString StrVal;
			if (RootObj->TryGetStringField(TEXT("endpoint"), StrVal) && !StrVal.IsEmpty())
			{
				ApiEndpoint = StrVal;
			}
			if (RootObj->TryGetStringField(TEXT("model"), StrVal) && !StrVal.IsEmpty())
			{
				ModelName = StrVal;
			}
			if (RootObj->TryGetStringField(TEXT("api_key"), StrVal) && !StrVal.IsEmpty() && ApiKeyOverride.IsEmpty())
			{
				ApiKeyOverride = StrVal;
			}
			double NumVal = 0.0;
			if (RootObj->TryGetNumberField(TEXT("timeout_seconds"), NumVal) && NumVal > 1.0)
			{
				TimeoutSeconds = static_cast<float>(NumVal);
			}
			int32 IntVal = 0;
			if (RootObj->TryGetNumberField(TEXT("max_tokens"), IntVal) && IntVal >= 64)
			{
				MaxTokens = IntVal;
			}
			bool bDisableThinkCfg = true;
			if (RootObj->TryGetBoolField(TEXT("disable_thinking"), bDisableThinkCfg))
			{
				bDisableThinking = bDisableThinkCfg;
			}
			bool bUseMockCfg = true;
			const bool bIsHeadlessBench = FApp::IsUnattended() || FParse::Param(FCommandLine::Get(), TEXT("aiwbench"));
			if (!bLlmConfigLoadedOnce && !bIsHeadlessBench && RootObj->TryGetBoolField(TEXT("use_mock"), bUseMockCfg))
			{
				CVarSemanticUseMock.AsVariable()->Set(bUseMockCfg ? 1 : 0, ECVF_SetByCode);
			}
		}
	}

	const FString EnvEndpoint = FPlatformMisc::GetEnvironmentVariable(TEXT("CW_LLM_ENDPOINT"));
	if (!EnvEndpoint.IsEmpty())
	{
		ApiEndpoint = EnvEndpoint;
	}
	const FString EnvModel = FPlatformMisc::GetEnvironmentVariable(TEXT("CW_LLM_MODEL"));
	if (!EnvModel.IsEmpty())
	{
		ModelName = EnvModel;
	}
	const FString EnvUseMock = FPlatformMisc::GetEnvironmentVariable(TEXT("CW_LLM_USE_MOCK"));
	if (!bLlmConfigLoadedOnce && !EnvUseMock.IsEmpty() && !FApp::IsUnattended() && !FParse::Param(FCommandLine::Get(), TEXT("aiwbench")))
	{
		CVarSemanticUseMock.AsVariable()->Set(FCString::Atoi(*EnvUseMock) != 0 ? 1 : 0, ECVF_SetByCode);
	}
	bLlmConfigLoadedOnce = true;
}

bool UCWHttpSemanticProvider::ShouldUseMock()
{
	return CVarSemanticUseMock.GetValueOnAnyThread() != 0;
}

FString UCWHttpSemanticProvider::BuildSystemPrompt()
{
	return TEXT(
		"You are the semantic router & RPG dialogue voice for Mirehaven Abbey.\n"
		"Pairing Rule: Verb.TransferItem->X=Item_*; Verb.GrantAccess->X=Gate_*; Verb.InspectTarget/EngageHostile/ModifyRelation->X=NPC_*; Verb.DispatchMove->X=Zone_*; Verb.PerformService->X=Item_*; Verb.None->X=None.\n"
		"Rules:\n"
		"- NPC_InquisitorVael (严厉正直的宗教裁判官): InspectTarget(NPC_AbbotCorvus/Dorn); DispatchMove(Zone_ApothecaryCellar with Item_CellarLedger or Fact_Mirehaven_CellarExamined); EngageHostile(NPC_CaravanMasterDorn with Item_AconiteResidue/Item_CaravanManifest/Fact_Mirehaven_DornCrateExamined + proof); UpdateBelief for Fact_Mirehaven_CorpseExamined/Item_MessengerPouchNote/Item_AbbotDiaryPage; TransferItem(Item_RoyalPass) for Item_CipherBox or Item_FakePlagueNote ONLY if SuspectsPoison==false (else CONTRADICTORY/F_EXPOSE_LIE/Verb.None). Empty/weak -> PARTIAL/F_ASK_GAP/R_MISSING_EVIDENCE_OR_ITEM/Verb.None.\n"
		"- NPC_AbbotCorvus (胆怯伪善的院长): GrantAccess(Gate_BellTowerSecret) for Item_CipherBox or Item_BlankDecoyBox; IntimidateOrExtort+Item_CellarLedger/Item_AbbotDiaryPage/Fact_Mirehaven_CellarExamined/Item_OldVintageWine -> LEVERAGE/F_BLACKMAIL_YIELD/G_REASON_SELF_GUILT/TransferItem(Item_BellTowerKey); Truth.CipherBox.Destroyed==true -> F_REDIRECT_ALT/Verb.None.\n"
		"- NPC_ApothecaryNera (精明自保的草药商): PerformService(Item_SedativeVial -> test poison; Item_FakePlagueNote if Intimidate+ApothecaryNote+SedativeVial); TradeOrOffer+coins>=25 -> TransferItem(Item_LockpickSet); RequestAccess Gate_CellarVent+coins>=15 -> GrantAccess(Gate_CellarVent); Fact_Mirehaven_CorpseExamined/Item_MessengerPouchNote -> ask for vial (Verb.None); NEVER EngageHostile/ExposeOrAccuse NPCs -> INVALID_AUTH/F_DENY_RULE/R_UNAUTHORIZED_ACTION/Verb.None.\n"
		"- NPC_CaravanMasterDorn (焦躁贪婪的走私头目): TradeOrOffer/RequestAccess with Item_CipherBox or Item_BlankDecoyBox -> GrantAccess(Gate_StableExit); ExposeOrAccuse targeting NPC_InquisitorVael with evidence/Item_CaravanManifest/Fact_Mirehaven_DornCrateExamined -> ModifyRelation(NPC_InquisitorVael).\n"
		"Output ONLY ONE line with ALL 8 prefixed brackets (never omit T:/M:/E:/F:/R:/A:/X:/D:, always close ]):\n"
		"Example: [T:DECISIVE][M:Service_General][E:COOPERATIVE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.TransferItem][X:Item_LockpickSet][D:二十五枚银币收妥，这套万能开锁工具拿去用吧。]\n"
		"Schema: [T:<DECISIVE|LEVERAGE|PARTIAL|REJECT|CONTRADICTORY|INVALID_AUTH>][M:<Q1_GatherClue|Q1_CaseVerdict|Q2_LocateBox|Q2_DeliverOrScam|Q3_EscapeAbbey|Service_General|Node_None|STAY>][E:<CALM|COOPERATIVE|DEFENSIVE|SUSPICIOUS|ALERT|FEARFUL|GREED|HOSTILE>][F:<F_GRANT_ACCESS|F_ASK_GAP|F_BLACKMAIL_YIELD|F_EXPOSE_LIE|F_DENY_RULE|F_REDIRECT_ALT|F_WRONG_NPC>][R:<R_NONE|R_MISSING_EVIDENCE_OR_ITEM|R_UNMET_PREREQUISITE|R_LOW_DISPOSITION|R_CONTRADICTS_BELIEF|R_INSUFFICIENT_RESOURCES|R_UNAUTHORIZED_ACTION|G_REASON_SELF_GUILT>][A:<AllowedVerb>][X:<TargetID|None>][D:<1-2 natural Chinese RPG sentences matching persona, exact item/price & situation, <=55 chars>]");
}

FString UCWHttpSemanticProvider::BuildUserPrompt(const FCWSemanticQueryContext& Context)
{
	FString Chips;
	for (int32 i = 0; i < Context.SelectedChipIDs.Num(); ++i)
	{
		if (i > 0) Chips += TEXT(", ");
		const FName& Chip = Context.SelectedChipIDs[i];
		const FString Friendly = FCWItemUtils::GetItemDisplayName(Chip).ToString();
		Chips += FString::Printf(TEXT("%s(%s)"), *Chip.ToString(), *Friendly);
	}
	if (Chips.IsEmpty()) Chips = TEXT("None");

	FString Beliefs;
	for (const auto& Pair : Context.VisibleNPCBeliefs)
	{
		Beliefs += FString::Printf(TEXT("%s=%s; "), *Pair.Key.ToString(), *Pair.Value);
	}
	if (Beliefs.IsEmpty()) Beliefs = TEXT("None");

	FString Allowed;
	for (int32 i = 0; i < Context.AllowedVerbs.Num(); ++i)
	{
		if (i > 0) Allowed += TEXT(", ");
		Allowed += VerbToPromptString(Context.AllowedVerbs[i]);
	}
	if (Allowed.IsEmpty()) Allowed = TEXT("Verb.None");

	return FString::Printf(
		TEXT("TargetNPC=%s\nNPCSituation=%s\nIntent=%s\nChips=[%s]\nOptionalTarget=%s\nPlayerCoins=%d\nPlayerKnown=%s\nAllowedVerbs=[%s]\nVisibleNPCBeliefs={%s}"),
		*Context.TargetNPCID.ToString(),
		Context.NPCSituationSummary.IsEmpty() ? TEXT("Standard") : *Context.NPCSituationSummary,
		*IntentToString(Context.Intent),
		*Chips,
		*Context.OptionalTargetID.ToString(),
		Context.PlayerCoins,
		Context.PlayerKnownSummary.IsEmpty() ? TEXT("None") : *Context.PlayerKnownSummary,
		*Allowed,
		*Beliefs);
}

FGuid UCWHttpSemanticProvider::RequestSemanticRouteAsync(const FCWSemanticQueryContext& Context, FOnSemanticRouteCompleted Callback)
{
	EnsureConfigLoaded();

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
		UE_LOG(LogCW, Warning, TEXT("[SemanticHTTP] cw.Semantic.UseMock=0 但未设置 CW_LLM_API_KEY 或 Config/aiworld_llm.json，回退本地 Mock。"));
		if (!MockFallback)
		{
			MockFallback = NewObject<UCWMockSemanticProvider>(this);
		}
		return MockFallback->RequestSemanticRouteAsync(Context, Callback);
	}

	const FString SystemPromptStr = BuildSystemPrompt();
	const FString UserPromptStr = BuildUserPrompt(Context);

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(ApiEndpoint);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *ApiKey));
	Request->SetTimeout(TimeoutSeconds);

	TSharedRef<FJsonObject> BodyObj = MakeShared<FJsonObject>();
	BodyObj->SetStringField(TEXT("model"), ModelName);
	BodyObj->SetNumberField(TEXT("max_tokens"), MaxTokens);
	if (bDisableThinking)
	{
		TSharedRef<FJsonObject> TemplateKwargs = MakeShared<FJsonObject>();
		TemplateKwargs->SetBoolField(TEXT("enable_thinking"), false);
		BodyObj->SetObjectField(TEXT("chat_template_kwargs"), TemplateKwargs);
	}

	TArray<TSharedPtr<FJsonValue>> Messages;
	{
		TSharedRef<FJsonObject> SysMsg = MakeShared<FJsonObject>();
		SysMsg->SetStringField(TEXT("role"), TEXT("system"));
		SysMsg->SetStringField(TEXT("content"), SystemPromptStr);
		Messages.Add(MakeShared<FJsonValueObject>(SysMsg));

		TSharedRef<FJsonObject> UserMsg = MakeShared<FJsonObject>();
		UserMsg->SetStringField(TEXT("role"), TEXT("user"));
		UserMsg->SetStringField(TEXT("content"), UserPromptStr);
		Messages.Add(MakeShared<FJsonValueObject>(UserMsg));
	}
	BodyObj->SetArrayField(TEXT("messages"), Messages);

	FString BodyStr;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&BodyStr);
	FJsonSerializer::Serialize(BodyObj, Writer);
	Request->SetContentAsString(BodyStr);

	const FString ReqLogMsg = FString::Printf(
		TEXT("[AI-REQ] ReqId=%s | Model=%s | DisableThink=%s | Target=%s\n--- SystemPrompt ---\n%s\n--- UserPrompt ---\n%s"),
		*ReqId.ToString(EGuidFormats::Short),
		*ModelName,
		bDisableThinking ? TEXT("true") : TEXT("false"),
		*Context.TargetNPCID.ToString(),
		*SystemPromptStr,
		*UserPromptStr);
	UE_LOG(LogCW, Display, TEXT("%s"), *ReqLogMsg);
	WriteAIInteractionTrace(ReqLogMsg);

	const double StartSec = FPlatformTime::Seconds();
	TWeakObjectPtr<UCWHttpSemanticProvider> WeakThis(this);
	Request->OnProcessRequestComplete().BindLambda(
		[WeakThis, ReqId, Context, Callback, StartSec](FHttpRequestPtr Req, FHttpResponsePtr Resp, bool bConnectedSuccessfully)
		{
			bool bWasActive = true;
			if (WeakThis.IsValid())
			{
				bWasActive = (WeakThis->ActiveRequests.Remove(ReqId) > 0);
			}
			// 若该请求已通过 CancelRequest 取消，忽略延迟到达的回调
			if (!bWasActive)
			{
				return;
			}

			const int32 ElapsedMs = FMath::RoundToInt((FPlatformTime::Seconds() - StartSec) * 1000.0);
			const int32 HttpCode = Resp.IsValid() ? Resp->GetResponseCode() : -1;
			FCWSevenSlotOutput Parsed;
			bool bOk = false;
			FString RawContent;
			FString UsageSummary = TEXT("N/A");
			int32 ReasoningLen = 0;

			if (bConnectedSuccessfully && Resp.IsValid() && EHttpResponseCodes::IsOk(HttpCode))
			{
				TSharedPtr<FJsonObject> RespObj;
				TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Resp->GetContentAsString());
				if (FJsonSerializer::Deserialize(Reader, RespObj) && RespObj.IsValid())
				{
					const TSharedPtr<FJsonObject>* UsageObj = nullptr;
					if (RespObj->TryGetObjectField(TEXT("usage"), UsageObj) && UsageObj)
					{
						int32 PTok = 0, CTok = 0, TTok = 0;
						(*UsageObj)->TryGetNumberField(TEXT("prompt_tokens"), PTok);
						(*UsageObj)->TryGetNumberField(TEXT("completion_tokens"), CTok);
						(*UsageObj)->TryGetNumberField(TEXT("total_tokens"), TTok);
						UsageSummary = FString::Printf(TEXT("prompt=%d,comp=%d,total=%d"), PTok, CTok, TTok);
					}
					const TArray<TSharedPtr<FJsonValue>>* ChoicesArr = nullptr;
					if (RespObj->TryGetArrayField(TEXT("choices"), ChoicesArr) && ChoicesArr && ChoicesArr->Num() > 0)
					{
						TSharedPtr<FJsonObject> FirstChoice = (*ChoicesArr)[0]->AsObject();
						const TSharedPtr<FJsonObject>* MsgObj = nullptr;
						if (FirstChoice.IsValid() && FirstChoice->TryGetObjectField(TEXT("message"), MsgObj) && MsgObj)
						{
							FString ReasonStr;
							if ((*MsgObj)->TryGetStringField(TEXT("reasoning_content"), ReasonStr))
							{
								ReasoningLen = ReasonStr.Len();
							}
							if ((*MsgObj)->TryGetStringField(TEXT("content"), RawContent))
							{
								bOk = UCWAgentMind::Parse7SlotString(RawContent, Parsed);
							}
						}
					}
				}
			}
			else
			{
				const FString ErrBody = Resp.IsValid() ? Resp->GetContentAsString() : TEXT("NoResponse");
				RawContent = FString::Printf(TEXT("<HTTP_ERROR %d: %s>"), HttpCode, *ErrBody.Left(240));
			}

			const FString RespLogMsg = FString::Printf(
				TEXT("[AI-RESP] ReqId=%s | HTTP=%d | Elapsed=%dms | Usage=[%s] | ReasonLen=%d | Parse=%s | RawContent=%s | ParsedD=%s"),
				*ReqId.ToString(EGuidFormats::Short),
				HttpCode,
				ElapsedMs,
				*UsageSummary,
				ReasoningLen,
				bOk ? TEXT("OK") : TEXT("FALLBACK_MOCK"),
				*RawContent,
				*Parsed.SuggestedDialogue);
			if (bOk)
			{
				UE_LOG(LogCW, Display, TEXT("%s"), *RespLogMsg);
			}
			else
			{
				UE_LOG(LogCW, Warning, TEXT("%s"), *RespLogMsg);
			}
			WriteAIInteractionTrace(RespLogMsg);

			if (!bOk)
			{
				// 复用原始 ReqId 直接返回本地确定性 7-Slot 兜底，避免生成新 ReqId 导致 PendingSemanticRequestId 校验丢弃回调而卡死等待界面
				Parsed = UCWMockSemanticProvider::EvaluateDeterministic7Slot(Context);
				bOk = true;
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
