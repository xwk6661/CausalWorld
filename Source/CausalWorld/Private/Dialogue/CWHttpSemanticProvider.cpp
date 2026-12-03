// Copyright CausalWorld Project. All Rights Reserved.

#include "Dialogue/CWHttpSemanticProvider.h"
#include "Dialogue/CWMockSemanticProvider.h"
#include "Dialogue/CWAgentMind.h"
#include "Dialogue/CWTextAssembler.h"
#include "Simulation/CWCausalOntologyLibrary.h"
#include "AI/CWNPCCognitiveComponent.h"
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

static TAutoConsoleVariable<int32> CVarSemanticPostGatePolish(
	TEXT("cw.Semantic.PostGatePolish"),
	1,
	TEXT("1 = 启用二段式门禁后置台词润色（方向二）；0 = 退回方向一，仅由本地 TextAssembler 生成确定性台词"),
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
			bool bPolishCfg = true;
			if (!bLlmConfigLoadedOnce && !bIsHeadlessBench && RootObj->TryGetBoolField(TEXT("post_gate_polish"), bPolishCfg))
			{
				CVarSemanticPostGatePolish.AsVariable()->Set(bPolishCfg ? 1 : 0, ECVF_SetByCode);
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

bool UCWHttpSemanticProvider::ShouldUsePostGatePolish()
{
	const bool bIsHeadlessBench = FApp::IsUnattended() || FParse::Param(FCommandLine::Get(), TEXT("aiwbench"));
	return !bIsHeadlessBench && !ShouldUseMock() && CVarSemanticPostGatePolish.GetValueOnAnyThread() != 0;
}

FString UCWHttpSemanticProvider::BuildSystemPrompt()
{
	return TEXT(
		"You are the Neuro-Symbolic 7-Slot Causal Action Arbiter for an emergent RPG world.\n"
		"Reason over NPC Capabilities (Caps), Item/Fact Causal Ontologies (Prop.*), and Player Intent rather than refusing novel combinations:\n"
		"1. EnforceLaw (e.g. Vael): ExposeOrAccuse targeting any suspect NPC_* (Corvus/Dorn/Nera) -> ALWAYS trigger Verb.InspectTarget(X=OptionalTarget) to physically frisk pockets for hidden/planted contraband (even if Chips=[None]!) UNLESS strong corroborated Toxic/HighValue evidence justifies immediate Verb.EngageHostile. ExposeOrAccuse + SmugglingRecord + Zone_ApothecaryCellar -> Verb.DispatchMove(Zone_ApothecaryCellar). FakePlagueNote ONLY passes if SuspectsPoison==false (else CONTRADICTORY/F_EXPOSE_LIE/Verb.None).\n"
		"2. AnalyzeSubstance (e.g. Nera): RequestService + ANY Prop.Toxic or Prop.UnknownSubstance in Chips -> ALWAYS DECISIVE + F_GRANT_ACCESS + R_NONE + Verb.PerformService(X=that item), NEVER F_ASK_GAP. Intimidate+MedicalRecord+Toxic -> PerformService(Item_FakePlagueNote). TradeOrOffer+Currency(coins>=25) -> TransferItem(Item_LockpickSet). RequestAccess(Gate_CellarVent)+Currency(coins>=15) -> GrantAccess(Gate_CellarVent). NEVER EngageHostile/ExposeOrAccuse NPCs -> INVALID_AUTH/F_DENY_RULE/R_UNAUTHORIZED_ACTION/Verb.None.\n"
		"3. BlackmailTarget / Gatekeepers (e.g. Corvus, Dorn): Corvus grants Gate_BellTowerSecret for HighValue/Fake box (unless Truth.CipherBox.Destroyed==true -> F_REDIRECT_ALT/Verb.None), or yields Item_BellTowerKey under BlackmailLeverage. Dorn opens Gate_StableExit for HighValue/Decoy box, or turns against Vael (ModifyRelation X=NPC_InquisitorVael) under ExposeOrAccuse + warning evidence.\n"
		"4. Pairing Rule: TransferItem->Item_*; GrantAccess->Gate_*; InspectTarget/EngageHostile/ModifyRelation->NPC_*; DispatchMove->Zone_*; PerformService->Item_*; Verb.None->None.\n"
		"Output ONLY ONE line strictly matching:\n"
		"Example: [T:DECISIVE][M:Q1_CaseVerdict][E:SUSPICIOUS][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.InspectTarget][X:NPC_CaravanMasterDorn]\n"
		"Schema: [T:<DECISIVE|LEVERAGE|PARTIAL|REJECT|CONTRADICTORY|INVALID_AUTH>][M:<Q1_GatherClue|Q1_CaseVerdict|Q2_LocateBox|Q2_DeliverOrScam|Q3_EscapeAbbey|Service_General|Node_None|STAY>][E:<CALM|COOPERATIVE|DEFENSIVE|SUSPICIOUS|ALERT|FEARFUL|GREED|HOSTILE>][F:<F_GRANT_ACCESS|F_ASK_GAP|F_BLACKMAIL_YIELD|F_EXPOSE_LIE|F_DENY_RULE|F_REDIRECT_ALT|F_WRONG_NPC>][R:<R_NONE|R_MISSING_EVIDENCE_OR_ITEM|R_UNMET_PREREQUISITE|R_LOW_DISPOSITION|R_CONTRADICTS_BELIEF|R_INSUFFICIENT_RESOURCES|R_UNAUTHORIZED_ACTION|G_REASON_SELF_GUILT>][A:<AllowedVerb>][X:<TargetID|None>]");
}

FString UCWHttpSemanticProvider::BuildUserPrompt(const FCWSemanticQueryContext& Context)
{
	FString Chips;
	for (int32 i = 0; i < Context.SelectedChipIDs.Num(); ++i)
	{
		if (i > 0) Chips += TEXT(", ");
		const FName& Chip = Context.SelectedChipIDs[i];
		const FString Friendly = FCWItemUtils::GetItemDisplayName(Chip).ToString();
		const FString Onto = UCWCausalOntologyLibrary::DescribeEntityOntology(Chip);
		Chips += FString::Printf(TEXT("%s(%s)[%s]"), *Chip.ToString(), *Friendly, *Onto);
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

FString UCWHttpSemanticProvider::BuildPolishSystemPrompt()
{
	return TEXT(
		"You are an RPG narrative dialogue voice renderer.\n"
		"Strict Grounding Rules:\n"
		"1. Express ONLY the verdict stance, emotion, permitted target/outcome, and draft meaning already authorized below.\n"
		"2. NEVER invent unapproved rewards, secret hints, items, quests, or internal identifiers.\n"
		"3. Write 1-2 natural, immersive in-character Chinese spoken sentences (<= 70 Chinese characters).\n"
		"4. NO stage-direction parentheses () or [] at the start, NO bracket tags like [T:], NO quotes or explanation.\n"
		"5. STRICTLY FORBIDDEN meta UI words: NEVER say 面板, 盘子, 交涉盘, 指证盘, 服务盘, 筹码, or 选项.");
}

FString UCWHttpSemanticProvider::BuildPolishUserPrompt(const FCWPostGatePolishContext& Context)
{
	FString AllowedChipsStr = FString::Join(Context.AllowedChipDisplayNames, TEXT("、"));
	if (AllowedChipsStr.IsEmpty())
	{
		AllowedChipsStr = TEXT("无");
	}

	const FCWSevenSlotOutput& S = Context.AuthoritativeVerdict.FinalSlots;
	return FString::Printf(
		TEXT("Speaker=%s\nPersona=%s\nIntent=%s\nVerdictAllowed=%s | GateIntercepted=%s\nEmotion=%s | Feedback=%s | Rationale=%s | Verb=%s\nTarget=%s\nPresentedItemsOrClues=%s\nAuthorizedDraft=%s"),
		Context.SpeakerDisplayName.IsEmpty() ? TEXT("对话角色") : *Context.SpeakerDisplayName,
		Context.NPCPersonaSummary.IsEmpty() ? TEXT("写实中世纪奇幻角色") : *Context.NPCPersonaSummary,
		*IntentToString(Context.Intent),
		Context.AuthoritativeVerdict.bAllowed ? TEXT("true") : TEXT("false"),
		Context.AuthoritativeVerdict.bInterceptedByGate ? TEXT("true") : TEXT("false"),
		*UCWTextAssembler::EmotionToName(S.Emotion).ToString(),
		*UCWTextAssembler::FeedbackToName(S.Feedback).ToString(),
		*UCWTextAssembler::RationaleToName(S.Rationale).ToString(),
		*UCWTextAssembler::VerbToName(S.Verb).ToString(),
		Context.TargetDisplayName.IsEmpty() ? TEXT("无特定对象") : *Context.TargetDisplayName,
		*AllowedChipsStr,
		*Context.DraftDialogue);
}

bool UCWHttpSemanticProvider::SanitizePolishedDialogue(const FString& RawReply, FString& OutCleanLine)
{
	FString Cleaned = RawReply;
	Cleaned.TrimStartAndEndInline();
	Cleaned.ReplaceInline(TEXT("\r"), TEXT(" "));
	Cleaned.ReplaceInline(TEXT("\n"), TEXT(" "));
	Cleaned.TrimStartAndEndInline();

	// 剥除常见成对引号或前缀括号
	while ((Cleaned.StartsWith(TEXT("\"")) && Cleaned.EndsWith(TEXT("\""))) ||
		(Cleaned.StartsWith(TEXT("「")) && Cleaned.EndsWith(TEXT("」"))))
	{
		Cleaned = Cleaned.Mid(1, Cleaned.Len() - 2).TrimStartAndEnd();
	}
	if (Cleaned.StartsWith(TEXT("[D:")) && Cleaned.EndsWith(TEXT("]")))
	{
		Cleaned = Cleaned.Mid(3, Cleaned.Len() - 4).TrimStartAndEnd();
	}

	if (Cleaned.Len() < 4 || Cleaned.Len() > 180)
	{
		return false;
	}

	// 严格禁止任何内部协议符号、Truth/Belief 键、脚本 ID 或出戏 UI 词汇泄露至台词表现层
	static const TCHAR* ForbiddenSubstrings[] = {
		TEXT("[T:"), TEXT("[M:"), TEXT("[E:"), TEXT("[F:"), TEXT("[R:"), TEXT("[A:"), TEXT("[X:"),
		TEXT("Item_"), TEXT("NPC_"), TEXT("Gate_"), TEXT("Zone_"), TEXT("Fact_"), TEXT("Truth."), TEXT("Belief."),
		TEXT("Verb."), TEXT("面板"), TEXT("交涉盘"), TEXT("指证盘"), TEXT("服务盘"), TEXT("盘子"), TEXT("筹码")
	};
	for (const TCHAR* Forbidden : ForbiddenSubstrings)
	{
		if (Cleaned.Contains(Forbidden, ESearchCase::CaseSensitive))
		{
			return false;
		}
	}

	// 禁止开头出现（）舞台情绪括号描述
	if (Cleaned.StartsWith(TEXT("（")) || Cleaned.StartsWith(TEXT("(")))
	{
		int32 CloseIdx = Cleaned.Find(TEXT("）"));
		if (CloseIdx == INDEX_NONE)
		{
			CloseIdx = Cleaned.Find(TEXT(")"));
		}
		if (CloseIdx != INDEX_NONE && CloseIdx < Cleaned.Len() - 4)
		{
			Cleaned = Cleaned.Mid(CloseIdx + 1).TrimStartAndEnd();
		}
	}

	if (Cleaned.Len() < 4)
	{
		return false;
	}

	OutCleanLine = Cleaned;
	return true;
}

FGuid UCWHttpSemanticProvider::RequestPostGatePolishAsync(const FCWPostGatePolishContext& Context, FOnPostGatePolishCompleted Callback)
{
	EnsureConfigLoaded();

	if (ShouldUseMock() || !ShouldUsePostGatePolish())
	{
		if (!MockFallback)
		{
			MockFallback = NewObject<UCWMockSemanticProvider>(this);
		}
		return MockFallback->RequestPostGatePolishAsync(Context, Callback);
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
		if (!MockFallback)
		{
			MockFallback = NewObject<UCWMockSemanticProvider>(this);
		}
		return MockFallback->RequestPostGatePolishAsync(Context, Callback);
	}

	const FString SysPrompt = BuildPolishSystemPrompt();
	const FString UserPrompt = BuildPolishUserPrompt(Context);

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(ApiEndpoint);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *ApiKey));
	Request->SetTimeout(TimeoutSeconds);

	TSharedRef<FJsonObject> BodyObj = MakeShared<FJsonObject>();
	BodyObj->SetStringField(TEXT("model"), ModelName);
	BodyObj->SetNumberField(TEXT("max_tokens"), FMath::Min(MaxTokens, 160));
	BodyObj->SetNumberField(TEXT("temperature"), 0.55);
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
		SysMsg->SetStringField(TEXT("content"), SysPrompt);
		Messages.Add(MakeShared<FJsonValueObject>(SysMsg));

		TSharedRef<FJsonObject> UserMsg = MakeShared<FJsonObject>();
		UserMsg->SetStringField(TEXT("role"), TEXT("user"));
		UserMsg->SetStringField(TEXT("content"), UserPrompt);
		Messages.Add(MakeShared<FJsonValueObject>(UserMsg));
	}
	BodyObj->SetArrayField(TEXT("messages"), Messages);

	FString BodyStr;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&BodyStr);
	FJsonSerializer::Serialize(BodyObj, Writer);
	Request->SetContentAsString(BodyStr);

	const FString ReqLog = FString::Printf(
		TEXT("[AI-POLISH-REQ] ReqId=%s | Speaker=%s\n--- UserPrompt ---\n%s"),
		*ReqId.ToString(EGuidFormats::Short),
		*Context.SpeakerDisplayName,
		*UserPrompt);
	UE_LOG(LogCW, Display, TEXT("%s"), *ReqLog);
	WriteAIInteractionTrace(ReqLog);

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
			if (!bWasActive)
			{
				return;
			}

			const int32 ElapsedMs = FMath::RoundToInt((FPlatformTime::Seconds() - StartSec) * 1000.0);
			const int32 HttpCode = Resp.IsValid() ? Resp->GetResponseCode() : -1;
			FString RawContent;
			FString FinalLine = Context.DraftDialogue;
			bool bPolishedAccepted = false;

			if (bConnectedSuccessfully && Resp.IsValid() && EHttpResponseCodes::IsOk(HttpCode))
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
							if ((*MsgObj)->TryGetStringField(TEXT("content"), RawContent))
							{
								bPolishedAccepted = SanitizePolishedDialogue(RawContent, FinalLine);
							}
						}
					}
				}
			}

			const FString RespLog = FString::Printf(
				TEXT("[AI-POLISH-RESP] ReqId=%s | HTTP=%d | Elapsed=%dms | Status=%s | Raw=%s | Final=%s"),
				*ReqId.ToString(EGuidFormats::Short),
				HttpCode,
				ElapsedMs,
				bPolishedAccepted ? TEXT("POLISHED") : TEXT("FALLBACK_DRAFT"),
				*RawContent,
				*FinalLine);
			UE_LOG(LogCW, Display, TEXT("%s"), *RespLog);
			WriteAIInteractionTrace(RespLog);

			if (Callback.IsBound())
			{
				Callback.Execute(ReqId, true, FinalLine);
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

bool UCWHttpSemanticProvider::HasConfiguredApiKey() const
{
	if (!ApiKeyOverride.IsEmpty())
	{
		return true;
	}
	if (!FPlatformMisc::GetEnvironmentVariable(TEXT("CW_LLM_API_KEY")).IsEmpty())
	{
		return true;
	}
	return !FPlatformMisc::GetEnvironmentVariable(TEXT("OPENAI_API_KEY")).IsEmpty();
}

FString UCWHttpSemanticProvider::BuildCognitiveSystemPrompt()
{
	return TEXT(
		"You are an NPC cognitive planner inside a medieval abbey mystery RPG.\n"
		"Reason strictly from LocalBeliefs, RecentEvents, and Relations.\n"
		"Output ONLY valid JSON matching:\n"
		"{\"goal\":\"<AllowedGoal>\",\"target_id\":\"<AllowedTarget|None>\",\"evidence_tag\":\"<LocalBeliefKey|None>\","
		"\"belief_updates\":[{\"key\":\"Belief.<Key>\",\"value\":\"<Val>\",\"confidence\":0.8}],"
		"\"relation_deltas\":[{\"target_id\":\"<Target>\",\"delta\":-25}],"
		"\"bark_line\":\"<=32 chars in-character Chinese\",\"greeting_brief\":\"<=50 chars in-character Chinese\"}\n"
		"Rules:\n"
		"1. Select goal ONLY from AllowedGoals and target_id ONLY from AllowedTargets (or None for MaintainRoutine).\n"
		"2. evidence_tag MUST come from LocalBeliefs; NEVER invent unknown facts.\n"
		"3. bark_line<=32 chars, greeting_brief<=50 chars, zero internal IDs or meta words.");
}

FString UCWHttpSemanticProvider::BuildCognitiveUserPrompt(const FCWCognitiveSnapshot& Snapshot)
{
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();

	TSharedRef<FJsonObject> ProfObj = MakeShared<FJsonObject>();
	ProfObj->SetStringField(TEXT("ID"), Snapshot.NPCID.ToString());
	ProfObj->SetStringField(TEXT("Name"), Snapshot.DisplayName);
	ProfObj->SetStringField(TEXT("Objective"), Snapshot.CoreObjective);

	TArray<TSharedPtr<FJsonValue>> TraitArr;
	for (const FString& T : Snapshot.PersonalityTags)
	{
		TraitArr.Add(MakeShared<FJsonValueString>(T));
	}
	ProfObj->SetArrayField(TEXT("Traits"), TraitArr);

	TArray<TSharedPtr<FJsonValue>> CapArr;
	for (const FString& C : Snapshot.Capabilities)
	{
		CapArr.Add(MakeShared<FJsonValueString>(C));
	}
	ProfObj->SetArrayField(TEXT("Capabilities"), CapArr);
	Root->SetObjectField(TEXT("NPCProfile"), ProfObj);

	TArray<TSharedPtr<FJsonValue>> BeliefArr;
	const int32 MaxBeliefs = FMath::Min(8, Snapshot.LocalBeliefs.Num());
	for (int32 i = 0; i < MaxBeliefs; ++i)
	{
		const FCWBeliefEntry& B = Snapshot.LocalBeliefs[i];
		TSharedRef<FJsonObject> BObj = MakeShared<FJsonObject>();
		BObj->SetStringField(TEXT("key"), B.Key.ToString());
		BObj->SetStringField(TEXT("value"), B.Value);
		BObj->SetNumberField(TEXT("confidence"), B.Confidence);
		BeliefArr.Add(MakeShared<FJsonValueObject>(BObj));
	}
	Root->SetArrayField(TEXT("LocalBeliefs"), BeliefArr);

	TArray<TSharedPtr<FJsonValue>> EvArr;
	const int32 MaxEvents = FMath::Min(3, Snapshot.RecentEvents.Num());
	for (int32 i = 0; i < MaxEvents; ++i)
	{
		EvArr.Add(MakeShared<FJsonValueString>(Snapshot.RecentEvents[i]));
	}
	Root->SetArrayField(TEXT("RecentEvents"), EvArr);

	TSharedRef<FJsonObject> RelObj = MakeShared<FJsonObject>();
	for (const auto& Pair : Snapshot.Relations)
	{
		RelObj->SetNumberField(Pair.Key.ToString(), Pair.Value);
	}
	Root->SetObjectField(TEXT("Relations"), RelObj);

	TArray<TSharedPtr<FJsonValue>> GoalArr;
	for (ECWCognitiveGoal G : Snapshot.AllowedGoals)
	{
		GoalArr.Add(MakeShared<FJsonValueString>(UCWNPCCognitiveComponent::GoalToString(G)));
	}
	Root->SetArrayField(TEXT("AllowedGoals"), GoalArr);

	TArray<TSharedPtr<FJsonValue>> TargetArr;
	for (const FName& T : Snapshot.AllowedTargets)
	{
		TargetArr.Add(MakeShared<FJsonValueString>(T.ToString()));
	}
	Root->SetArrayField(TEXT("AllowedTargets"), TargetArr);

	FString OutStr;
	TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
		TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&OutStr);
	FJsonSerializer::Serialize(Root, Writer);
	return OutStr;
}

FGuid UCWHttpSemanticProvider::RequestCognitivePlanAsync(
	const FCWCognitiveSnapshot& Snapshot,
	float TimeoutSecOverride,
	TFunction<void(const FGuid&, bool, int32, const FString&)> Callback)
{
	EnsureConfigLoaded();

	FString ApiKey = ApiKeyOverride;
	if (ApiKey.IsEmpty())
	{
		ApiKey = FPlatformMisc::GetEnvironmentVariable(TEXT("CW_LLM_API_KEY"));
	}
	if (ApiKey.IsEmpty())
	{
		ApiKey = FPlatformMisc::GetEnvironmentVariable(TEXT("OPENAI_API_KEY"));
	}

	const FGuid ReqId = FGuid::NewGuid();
	if (ApiKey.IsEmpty())
	{
		if (Callback)
		{
			Callback(ReqId, false, 0, TEXT("NO_API_KEY"));
		}
		return ReqId;
	}

	const FString SysPrompt = BuildCognitiveSystemPrompt();
	const FString UserPrompt = BuildCognitiveUserPrompt(Snapshot);

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(ApiEndpoint);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *ApiKey));
	Request->SetTimeout(TimeoutSecOverride > 0.1f ? TimeoutSecOverride : 3.5f);

	TSharedRef<FJsonObject> BodyObj = MakeShared<FJsonObject>();
	BodyObj->SetStringField(TEXT("model"), ModelName);
	BodyObj->SetNumberField(TEXT("max_tokens"), FMath::Min(MaxTokens, 256));
	BodyObj->SetNumberField(TEXT("temperature"), 0.25);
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
		SysMsg->SetStringField(TEXT("content"), SysPrompt);
		Messages.Add(MakeShared<FJsonValueObject>(SysMsg));

		TSharedRef<FJsonObject> UserMsg = MakeShared<FJsonObject>();
		UserMsg->SetStringField(TEXT("role"), TEXT("user"));
		UserMsg->SetStringField(TEXT("content"), UserPrompt);
		Messages.Add(MakeShared<FJsonValueObject>(UserMsg));
	}
	BodyObj->SetArrayField(TEXT("messages"), Messages);

	FString BodyStr;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&BodyStr);
	FJsonSerializer::Serialize(BodyObj, Writer);
	Request->SetContentAsString(BodyStr);

	WriteAIInteractionTrace(FString::Printf(
		TEXT("[COG-REQ] ReqId=%s | NPC=%s | Epoch=%d | Seq=%lld | UserPrompt=%s"),
		*ReqId.ToString(EGuidFormats::Short), *Snapshot.NPCID.ToString(),
		Snapshot.CognitiveEpoch, Snapshot.SnapshotSeqID, *UserPrompt));

	const double StartSec = FPlatformTime::Seconds();
	TWeakObjectPtr<UCWHttpSemanticProvider> WeakThis(this);
	Request->OnProcessRequestComplete().BindLambda(
		[WeakThis, ReqId, StartSec, Callback](FHttpRequestPtr /*Req*/, FHttpResponsePtr Resp, bool bConnectedSuccessfully)
		{
			bool bWasActive = true;
			if (WeakThis.IsValid())
			{
				bWasActive = (WeakThis->ActiveRequests.Remove(ReqId) > 0);
			}
			if (!bWasActive)
			{
				return;
			}

			const int32 ElapsedMs = FMath::RoundToInt((FPlatformTime::Seconds() - StartSec) * 1000.0);
			const int32 HttpCode = Resp.IsValid() ? Resp->GetResponseCode() : -1;
			FString RawContent;
			bool bOk = false;

			if (bConnectedSuccessfully && Resp.IsValid() && EHttpResponseCodes::IsOk(HttpCode))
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
							bOk = (*MsgObj)->TryGetStringField(TEXT("content"), RawContent);
						}
					}
				}
			}
			else
			{
				const FString ErrBody = Resp.IsValid() ? Resp->GetContentAsString() : TEXT("TimeoutOrNoResponse");
				RawContent = FString::Printf(TEXT("<HTTP_ERROR %d: %s>"), HttpCode, *ErrBody.Left(180));
			}

			WriteAIInteractionTrace(FString::Printf(
				TEXT("[COG-RESP] ReqId=%s | HTTP=%d | Elapsed=%dms | Ok=%s | Content=%s"),
				*ReqId.ToString(EGuidFormats::Short), HttpCode, ElapsedMs,
				bOk ? TEXT("true") : TEXT("false"), *RawContent));

			if (Callback)
			{
				Callback(ReqId, bOk, ElapsedMs, RawContent);
			}
		});

	ActiveRequests.Add(ReqId, Request);
	Request->ProcessRequest();
	return ReqId;
}
