// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/CWHUD.h"
#include "Character/CWCharacter.h"
#include "GameFramework/SpringArmComponent.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWTargetingComponent.h"
#include "Core/CWLog.h"
#include "Inventory/CWItemActor.h"
#include "Character/CWNPCCharacter.h"
#include "AI/CWAIController.h"
#include "Interaction/CWInteractionComponent.h"
#include "Core/CWGameModeBase.h"
#include "SpecialStatsComponent.h"
#include "InteractionFlowDispatcher.h"
#include "WorldSimulation.h"
#include "WorldState.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameplayTagContainer.h"

void ACWHUD::OpenDialogue(ACWNPCCharacter* InNPC)
{
	CloseAllModalStates();
	bIsDialogueActive = true;
	CurrentDialogueNPC = InNPC;
	if (CurrentDialogueNPC)
	{
		if (ACWAIController* CWAI = CurrentDialogueNPC->GetCWAIController())
		{
			CWAI->NotifyDialogueStarted(GetOwningPlayerController() ? GetOwningPlayerController()->GetPawn() : nullptr);
		}
	}
	bHasNegotiationResult = false;
	HoveredOptionIndex = -1;
	bCloseButtonHovered = false;
	DialogueScrollOffset = 0;

	// Step 2: 初始化筹码组合盘状态（修道院 NPC 默认优先展示通用筹码盘）
	OfferTrayIntent = ESocialIntent::PersuadeOrNegotiate;
	OfferTraySelectedChips.Empty();
	OfferTrayOptionalTarget = FName(TEXT("None"));
	bOfferTrayAwaitingResponse = false;
	LatestOfferTrayDialogue.Empty();
	const FString NPCIDStr = InNPC ? InNPC->NPCID.ToString() : FString();
	bOfferTrayTabActive = NPCIDStr.Contains(TEXT("Vael")) || NPCIDStr.Contains(TEXT("Corvus")) ||
		NPCIDStr.Contains(TEXT("Nera")) || NPCIDStr.Contains(TEXT("Dorn"));

	APlayerController* PC = GetOwningPlayerController();
	APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;

	if (CurrentDialogueNPC)
	{
		if (!CurrentDialogueNPC->DialogueSession && !CurrentDialogueNPC->DialogueScriptRelativePath.IsEmpty())
		{
			CurrentDialogueNPC->InitializeDialogue();
		}

		if (CurrentDialogueNPC->DialogueSession && CurrentDialogueNPC->DialogueScript)
		{
			CurrentDialogueNPC->DialogueSession->StartSession(
				CurrentDialogueNPC->DialogueScript,
				CurrentDialogueNPC->CurrentDialogueNode,
				CurrentDialogueNPC,
				PlayerPawn
			);
			CurrentDialogueNPC->PlayGesture(FName(TEXT("Talking")), 1.0f);
		}
	}

	// Seamless UI modal - world ticks smoothly without hard pause stutter

	// 过肩特写运镜：收拢弹簧臂至 165cm，微调越肩偏移，强制视口聚焦 NPC 头部/胸膛
	if (CurrentDialogueNPC && PlayerPawn)
	{
		CurrentDialogueNPC->SetupDialogueCameraForPlayer(PlayerPawn);

		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PlayerPawn))
		{
			if (PlayerChar->CameraBoom)
			{
				PlayerChar->CameraBoom->TargetArmLength = 165.0f;
				PlayerChar->CameraBoom->SocketOffset = FVector(0.f, 48.f, 32.f);
			}

			const FVector NPCFace = CurrentDialogueNPC->GetActorLocation() + FVector(0.f, 0.f, 145.f);
			const FVector CamStart = PlayerChar->GetActorLocation() + FVector(0.f, 0.f, 155.f);
			FRotator AimRot = (NPCFace - CamStart).Rotation();
			AimRot.Yaw += 12.0f;
			if (PC)
			{
				PC->SetControlRotation(AimRot);
			}
		}
	}

	// Show mouse cursor and enable UI inputs
	if (PC)
	{
		PC->bShowMouseCursor = true;
		PC->bEnableClickEvents = true;
		PC->bEnableMouseOverEvents = true;

		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(InputMode);
	}
}

void ACWHUD::CloseDialogue()
{
	if (bIsDialogueActive && CurrentDialogueNPC)
	{
		if (UWorld* World = GetWorld())
		{
			if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
			{
				if (GM->InteractionDispatcher)
				{
					GM->InteractionDispatcher->CancelPendingOfferTray(CurrentDialogueNPC);
				}
			}
		}
	}

	bIsDialogueActive = false;
	bOfferTrayAwaitingResponse = false;
	if (CurrentDialogueNPC)
	{
		if (ACWAIController* CWAI = CurrentDialogueNPC->GetCWAIController())
		{
			CWAI->NotifyDialogueEnded();
		}
	}
	CurrentDialogueNPC = nullptr;
	bHasNegotiationResult = false;
	HoveredOptionIndex = -1;
	bCloseButtonHovered = false;
	DialogueScrollOffset = 0;

	OfferTraySelectedChips.Empty();
	OfferTrayOptionalTarget = FName(TEXT("None"));
	bOfferTrayAwaitingResponse = false;
	LatestOfferTrayDialogue.Empty();
	bOfferTrayTabActive = false;
	DynamicOptionRects.Empty();
	DynamicOptionEnabled.Empty();
	DynamicOptionDisabledReasons.Empty();
	DialogueScrollUpRect = FBox2D();
	DialogueScrollDownRect = FBox2D();

	LastUIClosedTime = FPlatformTime::Seconds();
	if (APlayerController* MyPC = GetOwningPlayerController())
	{
		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(MyPC->GetPawn()))
		{
			PlayerChar->NotifyUIClosed();
			if (PlayerChar->CameraBoom)
			{
				PlayerChar->CameraBoom->TargetArmLength = 350.0f;
				PlayerChar->CameraBoom->SocketOffset = FVector(0.f, 45.f, 55.f);
			}
		}
	}

	// Restore mouse lock for over-the-shoulder gameplay
	if (APlayerController* PC = GetOwningPlayerController())
	{
		// 0.35s 平滑切回玩家第三人称跟随视口
		if (APawn* PlayerPawn = PC->GetPawn())
		{
			PC->SetViewTargetWithBlend(PlayerPawn, 0.35f, EViewTargetBlendFunction::VTBlend_Cubic);
		}

		PC->bShowMouseCursor = false;
		FInputModeGameOnly InputMode;
		PC->SetInputMode(InputMode);
	}
}

void ACWHUD::ScrollDialogueOptions(int32 Delta)
{
	if (!bIsDialogueActive || !CurrentDialogueNPC)
	{
		return;
	}

	TArray<FDialogueChoice> Choices;
	if (CurrentDialogueNPC->DialogueSession && !CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		TArray<FDialogueChoice> RawChoices = CurrentDialogueNPC->DialogueSession->GetAvailableChoices();
		FString UnusedReason;
		for (const FDialogueChoice& C : RawChoices)
		{
			if (CurrentDialogueNPC->DialogueSession->CanChooseOption(C, UnusedReason))
			{
				Choices.Add(C);
			}
		}
	}

	const int32 TotalChoices = Choices.Num();
	const int32 MaxVisible = FMath::Clamp(MaxVisibleDialogueChoices, 1, 4);
	if (TotalChoices <= MaxVisible)
	{
		DialogueScrollOffset = 0;
		return;
	}

	const int32 MaxScrollOffset = FMath::Max(0, TotalChoices - MaxVisible);
	DialogueScrollOffset = FMath::Clamp(DialogueScrollOffset + Delta, 0, MaxScrollOffset);
}

void ACWHUD::ExecuteChannelOption(int32 OptionIndex)
{
	if (!bIsDialogueActive || !CurrentDialogueNPC)
	{
		return;
	}

	// 1. Check if NPC has an active DialogueSession
	if (CurrentDialogueNPC->DialogueSession && !CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		TArray<FDialogueChoice> RawChoices = CurrentDialogueNPC->DialogueSession->GetAvailableChoices();
		TArray<int32> ExecutableIndices;
		FString UnusedReason;
		for (int32 i = 0; i < RawChoices.Num(); ++i)
		{
			if (CurrentDialogueNPC->DialogueSession->CanChooseOption(RawChoices[i], UnusedReason))
			{
				ExecutableIndices.Add(i);
			}
		}

		const int32 VisibleIdx = DialogueScrollOffset + (OptionIndex - 1);
		if (!ExecutableIndices.IsValidIndex(VisibleIdx))
		{
			return;
		}
		const int32 ChoiceIdx = ExecutableIndices[VisibleIdx];
		bool bOk = CurrentDialogueNPC->DialogueSession->ChooseOption(ChoiceIdx);
		if (bOk)
		{
			// 若玩家在声明式对白中选择 Channel 3（语义呈证/因果交涉），同步触发实机 AgentMind 路由与任务跳步评估
			if (RawChoices[ChoiceIdx].Channel == EInteractionChannel::Channel3_EvidenceLeverage)
			{
				FString SemanticFeedback;
				LatestNegotiationResult.Channel = EInteractionChannel::Channel3_EvidenceLeverage;
				LatestNegotiationResult.RouterOutput = UInteractionFlowDispatcher::EvaluateLiveSemanticRoute(
					GetWorld(),
					CurrentDialogueNPC,
					FGameplayTag::RequestGameplayTag(FName(TEXT("Intent.Persuade")), false),
					NAME_None,
					SemanticFeedback);
				if (!SemanticFeedback.IsEmpty())
				{
					LatestNegotiationResult.ControlledDialogue = SemanticFeedback;
					bHasNegotiationResult = true;
				}
			}

			DialogueScrollOffset = 0;
			const FDialogueNode* CurrentNode = CurrentDialogueNPC->DialogueSession->GetCurrentNode();
			if (CurrentNode)
			{
				const FString NodeIDStr = CurrentNode->NodeID.ToString().ToLower();
				if (NodeIDStr.Contains(TEXT("panic")) || NodeIDStr.Contains(TEXT("candlestick")) || NodeIDStr.Contains(TEXT("threaten")))
				{
					CurrentDialogueNPC->PlayGesture(FName(TEXT("Pain_Gesture")), 1.2f);
				}
				else if (NodeIDStr.Contains(TEXT("gate")) || NodeIDStr.Contains(TEXT("pass")) || NodeIDStr.Contains(TEXT("open")))
				{
					CurrentDialogueNPC->PlayGesture(FName(TEXT("Pointing_Gesture")), 1.1f);
				}
				else if (CurrentNode->Emotion == EEmotion::Rage || CurrentNode->Emotion == EEmotion::Suspicious)
				{
					CurrentDialogueNPC->PlayGesture(FName(TEXT("Dismissing_Gesture")), 1.0f);
				}
				else
				{
					CurrentDialogueNPC->PlayGesture(FName(TEXT("Head_Nod_Yes")), 1.1f);
				}
			}

			if (CurrentDialogueNPC->DialogueSession->bIsEnded)
			{
				CloseDialogue();
				return;
			}
			// Automatically refreshed in next DrawHUD!
			HoveredOptionIndex = -1;
			return;
		}
	}

	// 2. Legacy fallback if session is not active
	APlayerController* PC = GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	USpecialStatsComponent* PlayerStats = Pawn ? Pawn->FindComponentByClass<USpecialStatsComponent>() : nullptr;

	EInteractionChannel TargetChannel = EInteractionChannel::Channel1_NativeDirect;
	FName OfferedPayload = NAME_None;

	if (OptionIndex == 1)
	{
		TargetChannel = EInteractionChannel::Channel1_NativeDirect;
	}
	else if (OptionIndex == 2)
	{
		TargetChannel = EInteractionChannel::Channel2_AttributeCheck;
	}
	else if (OptionIndex == 3)
	{
		TargetChannel = EInteractionChannel::Channel3_EvidenceLeverage;

		UWorld* World = GetWorld();
		if (ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr)
		{
			if (GM->WorldState)
			{
				const FName PlayerInvID(TEXT("Player_Inventory"));
				if (FItemStackContainer* Inv = GM->WorldState->Containers.Find(PlayerInvID))
				{
					for (const FItemStack& Stack : Inv->Stacks)
					{
						if (Stack.ItemID == FName(TEXT("Item_Silver_Candlestick")))
						{
							OfferedPayload = Stack.ItemID;
							break;
						}
					}
					if (OfferedPayload.IsNone())
					{
						for (const FItemStack& Stack : Inv->Stacks)
						{
							if (Stack.ItemID == FName(TEXT("Item_Bronze_Dagger")) || Stack.ItemID == FName(TEXT("Item_Woodcutter_Axe")))
							{
								OfferedPayload = Stack.ItemID;
								break;
							}
						}
					}
				}
			}
		}
	}

	int64 Seed = 12345678LL;
	if (UWorld* World = GetWorld())
	{
		if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
		{
			if (GM->WorldState)
			{
				Seed = GM->WorldState->SaveGameSeed;
			}
		}
	}

	LatestNegotiationResult = UInteractionFlowDispatcher::DispatchInteraction(
		TargetChannel,
		PlayerStats,
		CurrentDialogueNPC->SpecialStats,
		CurrentDialogueNPC->SmartObject,
		OfferedPayload,
		FName(TEXT("Node_NorthGate_Check")),
		static_cast<uint64>(Seed),
		CurrentDialogueNPC->BaseNegotiationDifficulty
	);

	if (TargetChannel == EInteractionChannel::Channel3_EvidenceLeverage)
	{
		FString LiveFeedback;
		const FRouterOutput LiveRouter = UInteractionFlowDispatcher::EvaluateLiveSemanticRoute(
			GetWorld(),
			CurrentDialogueNPC,
			FGameplayTag::RequestGameplayTag(FName(TEXT("Intent.Persuade")), false),
			OfferedPayload,
			LiveFeedback);
		LatestNegotiationResult.RouterOutput = LiveRouter;
		if (!LiveFeedback.IsEmpty())
		{
			LatestNegotiationResult.ControlledDialogue = LiveFeedback;
		}
	}

	bHasNegotiationResult = true;
}

void ACWHUD::DrawDialogueNegotiationModal(float ScreenWidth, float ScreenHeight)
{
	if (!CurrentDialogueNPC)
	{
		return;
	}

	const FDialogueNode* ActiveNode = CurrentDialogueNPC->DialogueSession ? CurrentDialogueNPC->DialogueSession->GetCurrentNode() : nullptr;

	// Bottom-anchored unified cinematic console: leaves upper 3D scene & NPC face unobstructed
	const float ModalW = FMath::Min(960.0f, ScreenWidth - 80.0f);
	const float ModalH = bOfferTrayTabActive ? 410.0f : 344.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = ScreenHeight - ModalH - 18.0f;

	const FLinearColor GoldBorder(0.85f, 0.68f, 0.28f, 0.92f);
	const FLinearColor GoldTitle(1.0f, 0.88f, 0.42f, 1.0f);

	// 1. Layered Obsidian Backdrop & Warm Gold Border
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.95f), ModalX, ModalY, ModalW, ModalH);

	DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
	DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
	DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);

	// 2. Clean Header Banner (Height: 42px)
	const float HeaderH = 42.0f;
	DrawRect(FLinearColor(0.045f, 0.062f, 0.095f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, GoldBorder, 1.5f);

	// Avatar Badge & Dynamic Identity Parsing
	FString BadgeChar = TEXT("民");
	FString FactionName = TEXT("城镇平民");

	const FString CharacterName = CurrentDialogueNPC ? CurrentDialogueNPC->DisplayName.ToString() : TEXT("未知角色");
	const FString CharacterIDStr = CurrentDialogueNPC ? CurrentDialogueNPC->NPCID.ToString() : TEXT("");

	if (CharacterName.Contains(TEXT("木工")) || CharacterName.Contains(TEXT("库尼什")) || CharacterIDStr.Contains(TEXT("Kunesh")))
	{
		BadgeChar = TEXT("工");
		FactionName = TEXT("工坊木匠");
	}
	else if (CharacterName.Contains(TEXT("守卫")) || CharacterName.Contains(TEXT("格雷格")) || CharacterName.Contains(TEXT("汉斯")) || CharacterIDStr.Contains(TEXT("Guard")))
	{
		BadgeChar = TEXT("卫");
		FactionName = TEXT("北门守军");
	}
	else if (CharacterName.Contains(TEXT("治安官")) || CharacterName.Contains(TEXT("拉迪姆")) || CharacterIDStr.Contains(TEXT("Radim")))
	{
		BadgeChar = TEXT("官");
		FactionName = TEXT("城镇执政司");
	}
	else if (CharacterName.Contains(TEXT("杂货")) || CharacterName.Contains(TEXT("阿廖娜")) || CharacterIDStr.Contains(TEXT("Alena")))
	{
		BadgeChar = TEXT("商");
		FactionName = TEXT("集市商铺");
	}
	else if (CharacterName.Contains(TEXT("黑市")) || CharacterName.Contains(TEXT("弗里茨")) || CharacterIDStr.Contains(TEXT("Fritz")))
	{
		BadgeChar = TEXT("市");
		FactionName = TEXT("暗巷黑市");
	}
	else if (CharacterIDStr.Contains(TEXT("Vael")))
	{
		BadgeChar = TEXT("审");
		FactionName = TEXT("圣座宗教裁判所");
	}
	else if (CharacterIDStr.Contains(TEXT("Corvus")))
	{
		BadgeChar = TEXT("院");
		FactionName = TEXT("黑盐修道院");
	}
	else if (CharacterIDStr.Contains(TEXT("Nera")))
	{
		BadgeChar = TEXT("药");
		FactionName = TEXT("修道院草药房");
	}
	else if (CharacterIDStr.Contains(TEXT("Dorn")))
	{
		BadgeChar = TEXT("商");
		FactionName = TEXT("过境商队");
	}

	DrawRect(FLinearColor(0.65f, 0.48f, 0.16f, 0.95f), ModalX + 16.0f, ModalY + 8.0f, 26.0f, 26.0f);
	DrawText(BadgeChar, FLinearColor::White, ModalX + 22.0f, ModalY + 11.0f, nullptr, 1.00f);

	FString DisplayTitle = (!bOfferTrayTabActive && ActiveNode && !ActiveNode->SpeakerName.IsEmpty())
		? ActiveNode->SpeakerName.ToString()
		: CurrentDialogueNPC->DisplayName.ToString();
	DrawText(DisplayTitle, GoldTitle, ModalX + 52.0f, ModalY + 9.0f, nullptr, 1.22f);

	// Clean Chinese Attitude Subtitle (no English debug enum tags)
	FString EmotionStr = TEXT("神色平静");
	if (ActiveNode)
	{
		switch (ActiveNode->Emotion)
		{
		case EEmotion::Rage: EmotionStr = TEXT("怒火中烧"); break;
		case EEmotion::Alert: EmotionStr = TEXT("严加戒备"); break;
		case EEmotion::Suspicious: EmotionStr = TEXT("心存疑虑"); break;
		case EEmotion::Panic: EmotionStr = TEXT("惊慌动摇"); break;
		case EEmotion::Greed: EmotionStr = TEXT("贪婪试探"); break;
		default: EmotionStr = TEXT("神色平静"); break;
		}
	}
	const FString SubtitleStr = FString::Printf(TEXT("%s  ·  %s"), *FactionName, *EmotionStr);
	DrawText(SubtitleStr, FLinearColor(0.72f, 0.78f, 0.86f, 0.95f), ModalX + 310.0f, ModalY + 12.0f, nullptr, 0.95f);

	// Interactive Tab Toggle Button [筹码组合盘 / 对白分支]
	const float TabW = 148.0f;
	const float TabH = 26.0f;
	const float TabX = ModalX + ModalW - 104.0f - TabW - 26.0f;
	const float TabY = ModalY + 8.0f;
	OfferTrayTabToggleRect = FBox2D(FVector2D(TabX, TabY), FVector2D(TabX + TabW, TabY + TabH));
	DrawRect(bOfferTrayTabActive ? FLinearColor(0.55f, 0.42f, 0.14f, 0.95f) : FLinearColor(0.10f, 0.15f, 0.24f, 0.92f), TabX, TabY, TabW, TabH);
	DrawLine(TabX, TabY, TabX + TabW, TabY, GoldBorder, 1.0f);
	DrawLine(TabX, TabY + TabH, TabX + TabW, TabY + TabH, GoldBorder, 1.0f);
	DrawText(bOfferTrayTabActive ? TEXT("模式: 通用筹码盘") : TEXT("切换: 通用筹码盘"), FLinearColor::White, TabX + 14.0f, TabY + 4.0f, nullptr, 0.88f);

	// Interactive Close Button [✕ 离开 (Esc)]
	const float CloseW = 104.0f;
	const float CloseH = 28.0f;
	const float CloseX = ModalX + ModalW - CloseW - 14.0f;
	const float CloseY = ModalY + 7.0f;
	CloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FLinearColor CloseBgCol = bCloseButtonHovered ? FLinearColor(0.75f, 0.18f, 0.18f, 0.95f) : FLinearColor(0.10f, 0.13f, 0.18f, 0.90f);
	const FLinearColor CloseBorderCol = bCloseButtonHovered ? FLinearColor(1.0f, 0.45f, 0.45f, 1.0f) : GoldBorder;

	DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	DrawLine(CloseX, CloseY, CloseX + CloseW, CloseY, CloseBorderCol, 1.0f);
	DrawLine(CloseX, CloseY + CloseH, CloseX + CloseW, CloseY + CloseH, CloseBorderCol, 1.0f);
	DrawLine(CloseX, CloseY, CloseX, CloseY + CloseH, CloseBorderCol, 1.0f);
	DrawLine(CloseX + CloseW, CloseY, CloseX + CloseW, CloseY + CloseH, CloseBorderCol, 1.0f);
	DrawText(TEXT("✕ 离开 [Esc]"), FLinearColor::White, CloseX + 12.0f, CloseY + 5.0f, nullptr, 0.90f);

	// ==============================================================
	// 3. Full-Width Speech Bubble (Large Readable Text, No Redundant Header)
	// ==============================================================
	const float ContentX = ModalX + 20.0f;
	const float ContentW = ModalW - 40.0f;

	const float SpeechBoxY = ModalY + 50.0f;
	const float SpeechBoxH = 82.0f;

	DrawRect(FLinearColor(0.015f, 0.020f, 0.032f, 0.92f), ContentX, SpeechBoxY, ContentW, SpeechBoxH);

	FLinearColor AccentBarCol = GoldBorder;
	FLinearColor TextCol = FLinearColor(0.95f, 0.96f, 0.98f);
	FString BodyText;

	if (bOfferTrayTabActive)
	{
		if (bOfferTrayAwaitingResponse || (CurrentDialogueNPC->GetCWAIController() && CurrentDialogueNPC->GetCWAIController()->bIsContemplating))
		{
			BodyText = TEXT("（对方皱眉沉吟片刻，正在权衡你的交涉条件…… 按 [Esc] 可随时中止交谈）");
			AccentBarCol = FLinearColor(0.95f, 0.78f, 0.28f);
			TextCol = FLinearColor(1.0f, 0.92f, 0.65f);
		}
		else if (!LatestOfferTrayDialogue.IsEmpty())
		{
			BodyText = LatestOfferTrayDialogue;
		}
		else
		{
			BodyText = TEXT("（请从下方组合 [意图] + [0~2 枚实体/认知筹码] + [可选指向目标] 发起交涉，严禁自由输入。）");
		}
	}
	else if (CurrentDialogueNPC->DialogueSession && !CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		BodyText = CurrentDialogueNPC->DialogueSession->GetCurrentDialogueFullText();
		if (ActiveNode)
		{
			if (ActiveNode->Emotion == EEmotion::Panic)
			{
				AccentBarCol = FLinearColor(1.0f, 0.82f, 0.25f);
				TextCol = FLinearColor(1.0f, 0.94f, 0.72f);
			}
			else if (ActiveNode->Emotion == EEmotion::Rage)
			{
				AccentBarCol = FLinearColor(0.95f, 0.30f, 0.30f);
				TextCol = FLinearColor(1.0f, 0.72f, 0.72f);
			}
			else if (ActiveNode->NodeID == FName(TEXT("GateAlreadyOpen")) || ActiveNode->NodeID == FName(TEXT("PresentCandlestick")) || ActiveNode->NodeID == FName(TEXT("PresentPermit")))
			{
				AccentBarCol = FLinearColor(0.35f, 0.92f, 0.52f);
				TextCol = FLinearColor(0.82f, 1.0f, 0.86f);
			}
		}
	}
	else if (bHasNegotiationResult)
	{
		BodyText = LatestNegotiationResult.ControlledDialogue;
		if (LatestNegotiationResult.bPassed)
		{
			AccentBarCol = FLinearColor(0.35f, 0.92f, 0.52f);
			TextCol = FLinearColor(0.82f, 1.0f, 0.86f);
		}
	}
	else
	{
		BodyText = TEXT("（对方正打量着你，等待你开口。）");
	}

	DrawRect(AccentBarCol, ContentX, SpeechBoxY, 4.0f, SpeechBoxH);
	DrawWrappedText(BodyText, TextCol, ContentX + 16.0f, SpeechBoxY + 10.0f, ContentW - 32.0f, 24.0f, 1.06f);

	// ==============================================================
	// 4. Step 2 Universal Offer Tray OR Legacy Choice Cards
	// ==============================================================
	DynamicOptionRects.Empty();
	DynamicOptionEnabled.Empty();
	DynamicOptionDisabledReasons.Empty();
	DialogueScrollUpRect = FBox2D();
	DialogueScrollDownRect = FBox2D();
	OfferTrayIntentRects.Empty();
	OfferTrayChipRects.Empty();
	OfferTrayChipIDs.Empty();
	OfferTrayTargetRects.Empty();
	OfferTrayTargetIDs.Empty();
	OfferTraySubmitRect = FBox2D();

	if (bOfferTrayTabActive)
	{
		float RowY = SpeechBoxY + SpeechBoxH + 10.0f;

		// Row 1: 6 档泛用意图 [Intent]
		DrawText(TEXT("1. 选择意图:"), FLinearColor(0.85f, 0.75f, 0.45f), ContentX, RowY + 4.0f, nullptr, 0.90f);
		static const TCHAR* IntentLabels[6] = {
			TEXT("求通行"), TEXT("交易贿赂"), TEXT("说服谈判"), TEXT("威吓勒索"), TEXT("揭发举报"), TEXT("请求服务")
		};
		float PillX = ContentX + 96.0f;
		const float PillW = 128.0f;
		const float PillH = 26.0f;
		for (int32 i = 0; i < 6; ++i)
		{
			const FBox2D Box(FVector2D(PillX, RowY), FVector2D(PillX + PillW, RowY + PillH));
			OfferTrayIntentRects.Add(Box);
			const bool bSelected = (static_cast<int32>(OfferTrayIntent) == i);
			DrawRect(bSelected ? FLinearColor(0.68f, 0.50f, 0.14f, 0.95f) : FLinearColor(0.06f, 0.08f, 0.13f, 0.92f), PillX, RowY, PillW, PillH);
			DrawLine(PillX, RowY, PillX + PillW, RowY, bSelected ? GoldTitle : FLinearColor(0.28f, 0.34f, 0.44f), 1.0f);
			DrawText(IntentLabels[i], bSelected ? GoldTitle : FLinearColor::White, PillX + 12.0f, RowY + 4.0f, nullptr, 0.88f);
			PillX += PillW + 6.0f;
		}

		// Row 2: 0~2 枚筹码 [Chips]
		RowY += 34.0f;
		DrawText(FString::Printf(TEXT("2. 挂载筹码(%d/2):"), OfferTraySelectedChips.Num()), FLinearColor(0.85f, 0.75f, 0.45f), ContentX, RowY + 4.0f, nullptr, 0.90f);
		UWorld* World = GetWorld();
		ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
		TArray<FName> AvailChips;
		if (GM && GM->WorldState)
		{
			if (const FItemStackContainer* PlayerInv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
			{
				for (const FItemStack& Stk : PlayerInv->Stacks)
				{
					if (Stk.Count > 0)
					{
						AvailChips.AddUnique(Stk.ItemID);
					}
				}
			}
			for (const auto& FP : GM->WorldState->GlobalFacts)
			{
				AvailChips.AddUnique(FP.Key);
			}
			if (GM->WorldState->IsNPCBeliefTrue(FName(TEXT("Belief.Player.PoisonIsAconite"))))
			{
				AvailChips.AddUnique(FName(TEXT("Belief.Player.PoisonIsAconite")));
			}
			if (GM->WorldState->IsWorldTruthTrue(FName(TEXT("Truth.CipherBox.Destroyed"))))
			{
				AvailChips.AddUnique(FName(TEXT("Truth.CipherBox.Destroyed")));
			}
		}

		float ChipX = ContentX + 126.0f;
		float ChipY = RowY;
		for (int32 i = 0; i < AvailChips.Num() && i < 10; ++i)
		{
			if (i == 5)
			{
				ChipX = ContentX + 126.0f;
				ChipY += 30.0f;
			}
			const FName ChipID = AvailChips[i];
			const float ChipW = 148.0f;
			const float ChipH = 25.0f;
			OfferTrayChipIDs.Add(ChipID);
			OfferTrayChipRects.Add(FBox2D(FVector2D(ChipX, ChipY), FVector2D(ChipX + ChipW, ChipY + ChipH)));
			const bool bSel = OfferTraySelectedChips.Contains(ChipID);
			DrawRect(bSel ? FLinearColor(0.18f, 0.42f, 0.28f, 0.95f) : FLinearColor(0.05f, 0.07f, 0.11f, 0.92f), ChipX, ChipY, ChipW, ChipH);
			DrawLine(ChipX, ChipY, ChipX + ChipW, ChipY, bSel ? FLinearColor(0.4f, 0.95f, 0.6f) : FLinearColor(0.25f, 0.32f, 0.42f), 1.0f);
			const FString ChipTitle = FCWItemUtils::GetItemDisplayName(ChipID).ToString().Left(10);
			DrawText(ChipTitle, bSel ? FLinearColor(0.75f, 1.0f, 0.8f) : FLinearColor(0.85f, 0.88f, 0.94f), ChipX + 8.0f, ChipY + 4.0f, nullptr, 0.82f);
			ChipX += ChipW + 6.0f;
		}

		// Row 3: 可选指向目标 [Target]
		RowY = ChipY + 34.0f;
		DrawText(TEXT("3. 可选目标:"), FLinearColor(0.85f, 0.75f, 0.45f), ContentX, RowY + 4.0f, nullptr, 0.90f);
		static const FName CandidateTargets[6] = {
			FName(TEXT("None")),
			FName(TEXT("NPC_AbbotCorvus")),
			FName(TEXT("NPC_CaravanMasterDorn")),
			FName(TEXT("NPC_InquisitorVael")),
			FName(TEXT("Zone_ApothecaryCellar")),
			FName(TEXT("Gate_CellarVent"))
		};
		static const TCHAR* TargetLabels[6] = {
			TEXT("无指定"), TEXT("院长科沃斯"), TEXT("商队多恩"), TEXT("裁判官维尔"), TEXT("草药地窖"), TEXT("地窖通风口")
		};
		float TgtX = ContentX + 96.0f;
		const float TgtW = 110.0f;
		const float TgtH = 25.0f;
		for (int32 i = 0; i < 6; ++i)
		{
			OfferTrayTargetIDs.Add(CandidateTargets[i]);
			OfferTrayTargetRects.Add(FBox2D(FVector2D(TgtX, RowY), FVector2D(TgtX + TgtW, RowY + TgtH)));
			const bool bSel = (OfferTrayOptionalTarget == CandidateTargets[i]);
			DrawRect(bSel ? FLinearColor(0.22f, 0.36f, 0.56f, 0.95f) : FLinearColor(0.05f, 0.07f, 0.11f, 0.92f), TgtX, RowY, TgtW, TgtH);
			DrawText(TargetLabels[i], bSel ? GoldTitle : FLinearColor(0.82f, 0.86f, 0.92f), TgtX + 8.0f, RowY + 4.0f, nullptr, 0.82f);
			TgtX += TgtW + 6.0f;
		}

		// Submit / Cancel Bar
		const float SubW = 220.0f;
		const float SubH = 34.0f;
		const float SubX = ModalX + ModalW - SubW - 22.0f;
		const float SubY = ModalY + ModalH - SubH - 12.0f;
		OfferTraySubmitRect = FBox2D(FVector2D(SubX, SubY), FVector2D(SubX + SubW, SubY + SubH));
		DrawRect(bOfferTrayAwaitingResponse ? FLinearColor(0.55f, 0.20f, 0.20f, 0.95f) : FLinearColor(0.16f, 0.45f, 0.26f, 0.95f), SubX, SubY, SubW, SubH);
		DrawLine(SubX, SubY, SubX + SubW, SubY, GoldTitle, 1.4f);
		DrawText(bOfferTrayAwaitingResponse ? TEXT("中止异步等待 [取消]") : TEXT("呈递筹码提案 [发送]"), FLinearColor::White, SubX + 28.0f, SubY + 7.0f, nullptr, 0.98f);

		DrawText(TEXT("点选 [意图] + [0~2 筹码] + [目标] 进行结构化交涉  ·  严禁自由输入  ·  [Esc] 离开"),
			FLinearColor(0.68f, 0.74f, 0.82f, 0.95f), ContentX, ModalY + ModalH - 24.0f, nullptr, 0.88f);
		return;
	}

	TArray<FDialogueChoice> Choices;
	if (CurrentDialogueNPC->DialogueSession && !CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		TArray<FDialogueChoice> RawChoices = CurrentDialogueNPC->DialogueSession->GetAvailableChoices();
		FString UnusedReason;
		for (const FDialogueChoice& RawChoice : RawChoices)
		{
			if (CurrentDialogueNPC->DialogueSession->CanChooseOption(RawChoice, UnusedReason))
			{
				Choices.Add(RawChoice);
			}
		}
	}

	if (Choices.Num() == 0)
	{
		FDialogueChoice ExitChoice;
		ExitChoice.ChoiceText = FText::FromString(TEXT("转身离开"));
		ExitChoice.bIsExit = true;
		Choices.Add(ExitChoice);
	}

	const int32 TotalChoices = Choices.Num();
	const int32 MaxVisible = FMath::Clamp(MaxVisibleDialogueChoices, 1, 4);
	const int32 MaxScrollOffset = FMath::Max(0, TotalChoices - MaxVisible);
	DialogueScrollOffset = FMath::Clamp(DialogueScrollOffset, 0, MaxScrollOffset);

	const bool bNeedScrollBar = (TotalChoices > MaxVisible);
	const float ScrollBarW = 22.0f;
	const float CardW = bNeedScrollBar ? (ContentW - ScrollBarW - 8.0f) : ContentW;
	const float CardH = 42.0f;
	const float CardGap = 6.0f;
	const float CardsStartY = SpeechBoxY + SpeechBoxH + 10.0f;

	const int32 VisibleCount = FMath::Min(TotalChoices - DialogueScrollOffset, MaxVisible);

	float MouseX = 0.0f;
	float MouseY = 0.0f;
	if (APlayerController* PC = GetOwningPlayerController())
	{
		PC->GetMousePosition(MouseX, MouseY);
	}

	for (int32 SlotIdx = 0; SlotIdx < VisibleCount; ++SlotIdx)
	{
		const int32 ChoiceIdx = DialogueScrollOffset + SlotIdx;
		if (!Choices.IsValidIndex(ChoiceIdx))
		{
			break;
		}

		const FDialogueChoice& Choice = Choices[ChoiceIdx];
		const float CardX = ContentX;
		const float CardY = CardsStartY + (SlotIdx * (CardH + CardGap));

		FBox2D CardBox(FVector2D(CardX, CardY), FVector2D(CardX + CardW, CardY + CardH));
		DynamicOptionRects.Add(CardBox);
		if (SlotIdx < 3)
		{
			OptionRects[SlotIdx] = CardBox;
		}

		DynamicOptionEnabled.Add(true);
		DynamicOptionDisabledReasons.Add(TEXT(""));

		const bool bHovered = (HoveredOptionIndex == (SlotIdx + 1));
		const FLinearColor CardBg = bHovered ? FLinearColor(0.11f, 0.14f, 0.21f, 0.96f) : FLinearColor(0.045f, 0.060f, 0.090f, 0.88f);
		const FLinearColor CardBorder = bHovered ? GoldTitle : FLinearColor(0.45f, 0.40f, 0.24f, 0.55f);

		DrawRect(CardBg, CardX, CardY, CardW, CardH);
		DrawLine(CardX, CardY, CardX + CardW, CardY, CardBorder, bHovered ? 1.8f : 1.0f);
		DrawLine(CardX, CardY + CardH, CardX + CardW, CardY + CardH, CardBorder, bHovered ? 1.8f : 1.0f);
		DrawLine(CardX, CardY, CardX, CardY + CardH, CardBorder, bHovered ? 1.8f : 1.0f);
		DrawLine(CardX + CardW, CardY, CardX + CardW, CardY + CardH, CardBorder, bHovered ? 1.8f : 1.0f);

		if (bHovered)
		{
			DrawRect(GoldTitle, CardX, CardY, 5.0f, CardH);
		}

		// Hotkey badge [1/2/3/4]
		const float BadgeW = 32.0f;
		const float BadgeH = 26.0f;
		const float BadgeX = CardX + 10.0f;
		const float BadgeY = CardY + (CardH - BadgeH) * 0.5f;
		DrawRect(bHovered ? FLinearColor(0.75f, 0.58f, 0.20f) : FLinearColor(0.10f, 0.13f, 0.19f), BadgeX, BadgeY, BadgeW, BadgeH);
		DrawText(FString::Printf(TEXT("%d"), SlotIdx + 1), bHovered ? FLinearColor::Black : GoldTitle, BadgeX + 11.0f, BadgeY + 4.0f, nullptr, 1.02f);

		// Choice Text (large, crisp)
		const FLinearColor TitleCol = bHovered ? GoldTitle : FLinearColor(0.95f, 0.96f, 0.98f);
		DrawText(Choice.ChoiceText.ToString(), TitleCol, CardX + 54.0f, CardY + (CardH - 20.0f) * 0.5f, nullptr, 1.04f);

		// Subtle RPG Tag on Right (only for attribute/evidence options, never debug jargon)
		FString TagStr;
		FLinearColor TagCol = FLinearColor(0.65f, 0.72f, 0.80f);
		if (Choice.Channel == EInteractionChannel::Channel2_AttributeCheck)
		{
			TagStr = TEXT("交涉检定");
			TagCol = FLinearColor(0.95f, 0.72f, 0.28f);
		}
		else if (Choice.Channel == EInteractionChannel::Channel3_EvidenceLeverage)
		{
			TagStr = TEXT("出示信物");
			TagCol = FLinearColor(0.42f, 0.88f, 0.62f);
		}

		if (!TagStr.IsEmpty())
		{
			const float PillW = 86.0f;
			const float PillH = 24.0f;
			const float PillX = CardX + CardW - PillW - 12.0f;
			const float PillY = CardY + (CardH - PillH) * 0.5f;
			DrawRect(FLinearColor(0.03f, 0.04f, 0.06f, 0.85f), PillX, PillY, PillW, PillH);
			DrawLine(PillX, PillY, PillX + PillW, PillY, TagCol, 1.0f);
			DrawLine(PillX, PillY + PillH, PillX + PillW, PillY + PillH, TagCol, 1.0f);
			DrawText(TagStr, TagCol, PillX + 10.0f, PillY + 4.0f, nullptr, 0.88f);
		}
	}

	// 4.1 Scrollbar & Navigation Arrows (if > 4 executable choices)
	if (bNeedScrollBar)
	{
		const float TrackX = ContentX + CardW + 8.0f;
		const float TrackY = CardsStartY;
		const float TrackW = ScrollBarW;
		const float TrackTotalH = MaxVisible * CardH + (MaxVisible - 1) * CardGap;

		const float ArrowH = 20.0f;
		const float UpY = TrackY;
		DialogueScrollUpRect = FBox2D(FVector2D(TrackX, UpY), FVector2D(TrackX + TrackW, UpY + ArrowH));
		const bool bUpHovered = DialogueScrollUpRect.IsInside(FVector2D(MouseX, MouseY));
		const bool bCanScrollUp = (DialogueScrollOffset > 0);
		DrawRect(bUpHovered ? FLinearColor(0.18f, 0.22f, 0.30f, 0.95f) : FLinearColor(0.06f, 0.08f, 0.12f, 0.88f), TrackX, UpY, TrackW, ArrowH);
		DrawText(TEXT("▲"), bCanScrollUp ? GoldTitle : FLinearColor(0.35f, 0.38f, 0.42f), TrackX + 4.0f, UpY + 2.0f, nullptr, 0.85f);

		const float DownY = TrackY + TrackTotalH - ArrowH;
		DialogueScrollDownRect = FBox2D(FVector2D(TrackX, DownY), FVector2D(TrackX + TrackW, DownY + ArrowH));
		const bool bDownHovered = DialogueScrollDownRect.IsInside(FVector2D(MouseX, MouseY));
		const bool bCanScrollDown = (DialogueScrollOffset < MaxScrollOffset);
		DrawRect(bDownHovered ? FLinearColor(0.18f, 0.22f, 0.30f, 0.95f) : FLinearColor(0.06f, 0.08f, 0.12f, 0.88f), TrackX, DownY, TrackW, ArrowH);
		DrawText(TEXT("▼"), bCanScrollDown ? GoldTitle : FLinearColor(0.35f, 0.38f, 0.42f), TrackX + 4.0f, DownY + 2.0f, nullptr, 0.85f);

		const float MidTrackY = UpY + ArrowH + 2.0f;
		const float MidTrackH = DownY - MidTrackY - 2.0f;
		if (MidTrackH > 10.0f)
		{
			DrawRect(FLinearColor(0.03f, 0.04f, 0.06f, 0.75f), TrackX, MidTrackY, TrackW, MidTrackH);
			const float ThumbH = FMath::Max(18.0f, (float)MaxVisible / (float)TotalChoices * MidTrackH);
			const float ThumbTravel = MidTrackH - ThumbH;
			const float ThumbOffsetRatio = MaxScrollOffset > 0 ? ((float)DialogueScrollOffset / (float)MaxScrollOffset) : 0.0f;
			const float ThumbY = MidTrackY + (ThumbOffsetRatio * ThumbTravel);
			DrawRect(GoldBorder, TrackX + 3.0f, ThumbY, TrackW - 6.0f, ThumbH);
		}
	}

	// 5. Clean Footer Hint
	DrawText(TEXT("按数字键 [1-4] 或点击选项对话  ·  [Esc] 结束交谈"),
		FLinearColor(0.68f, 0.74f, 0.82f, 0.95f), ContentX, ModalY + ModalH - 24.0f, nullptr, 0.90f);
}

void ACWHUD::OpenPickpocketing(ACWNPCCharacter* InNPC)
{
	if (!InNPC || InNPC->IsDead()) return;
	CloseAllModalStates();
	bIsPickpocketActive = true;
	CurrentPickpocketNPC = InNPC;
	HoveredStealItemIndex = -1;
	bPickpocketCloseHovered = false;

	if (APlayerController* PC = GetOwningPlayerController())
	{
		PC->bShowMouseCursor = true;
		PC->bEnableClickEvents = true;
		PC->bEnableMouseOverEvents = true;

		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(InputMode);
	}
}

void ACWHUD::ClosePickpocketing()
{
	bIsPickpocketActive = false;
	CurrentPickpocketNPC = nullptr;
	HoveredStealItemIndex = -1;
	bPickpocketCloseHovered = false;
	PickpocketStealButtonRects.Empty();
	PickpocketSuccessChances.Empty();

	LastUIClosedTime = FPlatformTime::Seconds();
	if (APlayerController* MyPC = GetOwningPlayerController())
	{
		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(MyPC->GetPawn()))
		{
			PlayerChar->NotifyUIClosed();
		}
		MyPC->bShowMouseCursor = false;
		FInputModeGameOnly InputMode;
		MyPC->SetInputMode(InputMode);
	}
}

void ACWHUD::StealItem(int32 ItemIndex)
{
	const FPickpocketAttemptResult Result = UInteractionFlowDispatcher::ExecutePickpocketAttempt(GetWorld(), CurrentPickpocketNPC, ItemIndex);
	if (!Result.bValidAttempt)
	{
		return;
	}

	if (Result.bShouldCloseModal)
	{
		ClosePickpocketing();
	}
	if (!Result.NotificationMsg.IsEmpty())
	{
		ShowNotification(Result.NotificationMsg, Result.NotificationColor);
	}
	if (!Result.SecondaryNotificationMsg.IsEmpty())
	{
		ShowNotification(Result.SecondaryNotificationMsg, Result.SecondaryNotificationColor);
	}
}

void ACWHUD::PlantItem(int32 PlayerInvIndex)
{
	const FPickpocketAttemptResult Result = UInteractionFlowDispatcher::ExecutePlantItemAttempt(GetWorld(), CurrentPickpocketNPC, PlayerInvIndex);
	if (!Result.bValidAttempt)
	{
		return;
	}
	if (Result.bShouldCloseModal)
	{
		ClosePickpocketing();
	}
	if (!Result.NotificationMsg.IsEmpty())
	{
		ShowNotification(Result.NotificationMsg, Result.NotificationColor);
	}
}

void ACWHUD::SubmitOfferTray()
{
	if (!bIsDialogueActive || !CurrentDialogueNPC || bOfferTrayAwaitingResponse)
	{
		return;
	}

	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	if (!GM || !GM->InteractionDispatcher)
	{
		return;
	}

	FSemanticQueryContext Ctx;
	Ctx.TargetNPCID = CurrentDialogueNPC->NPCID;
	Ctx.Intent = OfferTrayIntent;
	Ctx.SelectedChipIDs = OfferTraySelectedChips;
	Ctx.OptionalTargetID = OfferTrayOptionalTarget;

	bOfferTrayAwaitingResponse = true;
	TWeakObjectPtr<ACWHUD> WeakHUD(this);
	GM->InteractionDispatcher->SubmitOfferTrayAsync(
		World,
		CurrentDialogueNPC,
		Ctx,
		[WeakHUD](const FPostGateVerdict& Verdict, const FString& DialogueLine)
		{
			if (WeakHUD.IsValid())
			{
				WeakHUD->bOfferTrayAwaitingResponse = false;
				WeakHUD->LatestOfferTrayDialogue = DialogueLine;
				if (!Verdict.bAllowed && !Verdict.InterceptReason.IsEmpty())
				{
					WeakHUD->ShowNotification(FString::Printf(TEXT("【门禁拦截】%s"), *Verdict.InterceptReason), FLinearColor(1.0f, 0.45f, 0.25f), 3.2f);
				}
			}
		});
}

void ACWHUD::DrawPickpocketingModal(float ScreenWidth, float ScreenHeight)
{
	if (!CurrentPickpocketNPC || CurrentPickpocketNPC->IsDead()) return;

	const float ModalW = 640.0f;
	const float ModalH = 490.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	const FLinearColor GoldBorder(0.85f, 0.68f, 0.28f, 0.92f);
	const FLinearColor GoldTitle(1.0f, 0.88f, 0.42f, 1.0f);

	// Unified Obsidian Backdrop & Warm Gold Border
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.78f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.96f), ModalX, ModalY, ModalW, ModalH);

	DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
	DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
	DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);

	// Header Banner
	const float HeaderH = 46.0f;
	DrawRect(FLinearColor(0.045f, 0.062f, 0.095f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, GoldBorder, 1.5f);

	DrawText(FString::Printf(TEXT("顺手牵羊 · %s"), *CurrentPickpocketNPC->DisplayName.ToString()),
		GoldTitle, ModalX + 20.0f, ModalY + 11.0f, nullptr, 1.18f);

	// Close Button [✕ 放弃 (Esc)]
	const float CloseW = 112.0f;
	const float CloseH = 28.0f;
	const float CloseX = ModalX + ModalW - CloseW - 14.0f;
	const float CloseY = ModalY + 9.0f;
	PickpocketCloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FLinearColor CloseBgCol = bPickpocketCloseHovered ? FLinearColor(0.75f, 0.18f, 0.18f, 0.95f) : FLinearColor(0.10f, 0.13f, 0.18f, 0.90f);
	DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	DrawText(TEXT("✕ 收手 [Esc]"), FLinearColor::White, CloseX + 12.0f, CloseY + 5.0f, nullptr, 0.90f);

	// Stats Comparison Subheader
	APlayerController* PC = GetOwningPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	const int32 PlayerAGI = PlayerChar && PlayerChar->SpecialStats ? PlayerChar->SpecialStats->Agility : 5;
	const int32 PlayerSleight = PlayerChar && PlayerChar->SpecialStats ? PlayerChar->SpecialStats->GetSleight() : 15;
	const int32 TargetPER = CurrentPickpocketNPC->SpecialStats ? CurrentPickpocketNPC->SpecialStats->Perception : 5;
	const int32 TargetOBS = CurrentPickpocketNPC->SpecialStats ? CurrentPickpocketNPC->SpecialStats->GetObservation() : 10;

	const float SubheaderY = ModalY + HeaderH + 8.0f;
	const float SubheaderH = 32.0f;
	DrawRect(FLinearColor(0.035f, 0.048f, 0.075f, 0.90f), ModalX + 18.0f, SubheaderY, ModalW - 36.0f, SubheaderH);

	const FString StatsSummary = FString::Printf(
		TEXT("敏捷 %d · 巧手 %d   对阵   感知 %d · 警觉 %d"),
		PlayerAGI, PlayerSleight, TargetPER, TargetOBS
	);
	DrawText(StatsSummary, FLinearColor(0.78f, 0.84f, 0.92f, 0.95f), ModalX + 28.0f, SubheaderY + 6.0f, nullptr, 0.94f);

	// Fetch Target Pocket Items
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	const FName PocketID = CurrentPickpocketNPC->GetPocketContainerID();
	FItemStackContainer* PocketCont = (GM && GM->WorldState) ? GM->WorldState->Containers.Find(PocketID) : nullptr;

	PickpocketStealButtonRects.Empty();
	PickpocketSuccessChances.Empty();
	PickpocketPlantButtonRects.Empty();
	PickpocketPlantPlayerIndices.Empty();

	// 双向扒窃模式切换标签页：[顺手窃取] | [潜行栽赃]
	const float ModeTabY = SubheaderY + SubheaderH + 6.0f;
	const float ModeTabH = 26.0f;
	const float ModeTabW = (ModalW - 44.0f) * 0.5f;
	PickpocketStealTabRect = FBox2D(FVector2D(ModalX + 18.0f, ModeTabY), FVector2D(ModalX + 18.0f + ModeTabW, ModeTabY + ModeTabH));
	PickpocketPlantTabRect = FBox2D(FVector2D(ModalX + 26.0f + ModeTabW, ModeTabY), FVector2D(ModalX + 26.0f + ModeTabW * 2.0f, ModeTabY + ModeTabH));

	DrawRect(!bPickpocketPlantTab ? FLinearColor(0.58f, 0.42f, 0.14f, 0.95f) : FLinearColor(0.06f, 0.08f, 0.12f, 0.90f),
		ModalX + 18.0f, ModeTabY, ModeTabW, ModeTabH);
	DrawText(TEXT("口袋窃取 (Steal)"), !bPickpocketPlantTab ? GoldTitle : FLinearColor::White, ModalX + 95.0f, ModeTabY + 4.0f, nullptr, 0.90f);

	DrawRect(bPickpocketPlantTab ? FLinearColor(0.22f, 0.48f, 0.30f, 0.95f) : FLinearColor(0.06f, 0.08f, 0.12f, 0.90f),
		ModalX + 26.0f + ModeTabW, ModeTabY, ModeTabW, ModeTabH);
	DrawText(TEXT("潜行塞入/栽赃 (Plant)"), bPickpocketPlantTab ? FLinearColor(0.75f, 1.0f, 0.80f) : FLinearColor::White, ModalX + 82.0f + ModeTabW, ModeTabY + 4.0f, nullptr, 0.90f);

	float ItemY = ModeTabY + ModeTabH + 10.0f;
	int32 ValidStackCount = 0;

	if (bPickpocketPlantTab)
	{
		FItemStackContainer* PlayerInv = (GM && GM->WorldState) ? GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))) : nullptr;
		if (PlayerInv)
		{
			for (int32 i = 0; i < PlayerInv->Stacks.Num(); ++i)
			{
				const FItemStack& Stack = PlayerInv->Stacks[i];
				if (Stack.Count <= 0 || !Stack.bCanPlant) continue;
				ValidStackCount++;

				const float RowH = 44.0f;
				const float RowX = ModalX + 18.0f;
				const float RowW = ModalW - 36.0f;
				DrawRect(FLinearColor(0.045f, 0.075f, 0.065f, 0.90f), RowX, ItemY, RowW, RowH);
				DrawText(FString::Printf(TEXT("%s  x%d"), *FCWItemUtils::GetItemDisplayName(Stack.ItemID).ToString(), Stack.Count),
					FLinearColor(0.85f, 1.0f, 0.88f), RowX + 14.0f, ItemY + 11.0f, nullptr, 1.00f);

				const float BtnW = 114.0f;
				const float BtnH = 28.0f;
				const float BtnX = RowX + RowW - BtnW - 10.0f;
				const float BtnY = ItemY + 8.0f;
				PickpocketPlantButtonRects.Add(FBox2D(FVector2D(BtnX, BtnY), FVector2D(BtnX + BtnW, BtnY + BtnH)));
				PickpocketPlantPlayerIndices.Add(i);
				DrawRect(FLinearColor(0.14f, 0.34f, 0.22f, 0.95f), BtnX, BtnY, BtnW, BtnH);
				DrawText(TEXT("暗中塞入"), FLinearColor(0.65f, 1.0f, 0.75f), BtnX + 22.0f, BtnY + 5.0f, nullptr, 0.90f);

				ItemY += RowH + 6.0f;
				if (ValidStackCount >= 5) break;
			}
		}
		if (ValidStackCount == 0)
		{
			DrawText(TEXT("背包内暂无可塞入他人兜里的密匣、文书等栽赃物品。"),
				FLinearColor(0.68f, 0.72f, 0.78f), ModalX + 24.0f, ItemY + 24.0f, nullptr, 0.96f);
		}
		ValidStackCount = 1; // 避免触发下方“空空如也”提示
	}
	else if (PocketCont && PocketCont->Stacks.Num() > 0)
	{
		for (int32 i = 0; i < PocketCont->Stacks.Num(); ++i)
		{
			const FItemStack& Stack = PocketCont->Stacks[i];
			if (Stack.Count <= 0) continue;
			ValidStackCount++;

			const float RowH = 48.0f;
			const float RowX = ModalX + 18.0f;
			const float RowW = ModalW - 36.0f;

			const bool bItemHovered = (HoveredStealItemIndex == i);
			const FLinearColor RowBgCol = bItemHovered ? FLinearColor(0.11f, 0.14f, 0.21f, 0.96f) : FLinearColor(0.045f, 0.060f, 0.090f, 0.88f);
			DrawRect(RowBgCol, RowX, ItemY, RowW, RowH);

			if (bItemHovered)
			{
				DrawLine(RowX, ItemY, RowX + RowW, ItemY, GoldTitle, 1.4f);
				DrawLine(RowX, ItemY + RowH, RowX + RowW, ItemY + RowH, GoldTitle, 1.4f);
			}

			const FString ItemNameStr = FCWItemUtils::GetItemDisplayName(Stack.ItemID).ToString();

			const FString NameLabel = FString::Printf(TEXT("%s  x%d"), *ItemNameStr, Stack.Count);
			DrawText(NameLabel, bItemHovered ? GoldTitle : FLinearColor::White, RowX + 14.0f, ItemY + 13.0f, nullptr, 1.02f);

			const float StackWeight = Stack.UnitWeight * Stack.Count;
			const int32 StackValue = Stack.UnitValue * Stack.Count;
			const float Chance = USpecialStatsComponent::EvaluatePickpocketSuccessChance(
				PlayerSleight, PlayerAGI, TargetPER, TargetOBS, StackWeight, StackValue
			);
			PickpocketSuccessChances.Add(Chance);

			const FString DetailLabel = FString::Printf(TEXT("%.1f kg  ·  %d 金币"), StackWeight, static_cast<int32>(StackValue));
			DrawText(DetailLabel, FLinearColor(0.72f, 0.78f, 0.86f), RowX + 285.0f, ItemY + 14.0f, nullptr, 0.92f);

			FLinearColor ChanceCol = FLinearColor(0.35f, 0.92f, 0.52f);
			if (Chance < 50.0f) { ChanceCol = FLinearColor(0.95f, 0.35f, 0.35f); }
			else if (Chance < 75.0f) { ChanceCol = FLinearColor(1.0f, 0.82f, 0.25f); }

			const float StealBtnW = 114.0f;
			const float StealBtnH = 30.0f;
			const float StealBtnX = RowX + RowW - StealBtnW - 10.0f;
			const float StealBtnY = ItemY + 9.0f;

			PickpocketStealButtonRects.Add(FBox2D(FVector2D(StealBtnX, StealBtnY), FVector2D(StealBtnX + StealBtnW, StealBtnY + StealBtnH)));

			const FLinearColor StealBtnBg = bItemHovered ? FLinearColor(0.14f, 0.18f, 0.28f, 0.95f) : FLinearColor(0.08f, 0.10f, 0.16f, 0.90f);
			DrawRect(StealBtnBg, StealBtnX, StealBtnY, StealBtnW, StealBtnH);
			DrawLine(StealBtnX, StealBtnY, StealBtnX + StealBtnW, StealBtnY, ChanceCol, 1.2f);
			DrawLine(StealBtnX, StealBtnY + StealBtnH, StealBtnX + StealBtnW, StealBtnY + StealBtnH, ChanceCol, 1.2f);
			DrawLine(StealBtnX, StealBtnY, StealBtnX, StealBtnY + StealBtnH, ChanceCol, 1.2f);
			DrawLine(StealBtnX + StealBtnW, StealBtnY, StealBtnX + StealBtnW, StealBtnY + StealBtnH, ChanceCol, 1.2f);

			DrawText(FString::Printf(TEXT("窃取 %.0f%%"), Chance), ChanceCol, StealBtnX + 14.0f, StealBtnY + 6.0f, nullptr, 0.92f);

			ItemY += RowH + 6.0f;
		}
	}

	if (ValidStackCount == 0)
	{
		DrawText(TEXT("目标随身口袋空空如也。"),
			FLinearColor(0.68f, 0.72f, 0.78f), ModalX + 24.0f, ItemY + 30.0f, nullptr, 1.00f);
	}

	// Bottom Risk Warning Banner
	const float WarningH = 52.0f;
	const float WarningY = ModalY + ModalH - WarningH - 12.0f;
	DrawRect(FLinearColor(0.08f, 0.03f, 0.03f, 0.92f), ModalX + 18.0f, WarningY, ModalW - 36.0f, WarningH);
	DrawLine(ModalX + 18.0f, WarningY, ModalX + ModalW - 18.0f, WarningY, FLinearColor(0.85f, 0.30f, 0.25f, 0.75f), 1.0f);

	DrawText(TEXT("失手被抓获将立即触发守卫追捕并追加悬赏"),
		FLinearColor(1.0f, 0.50f, 0.45f, 0.95f), ModalX + 28.0f, WarningY + 7.0f, nullptr, 0.90f);
	const TCHAR* PickpocketFooter = bPickpocketPlantTab
		? TEXT("点击右侧 [暗中塞入] 将物证栽赃入目标口袋  ·  [Esc] 收手退出")
		: TEXT("点击右侧 [窃取] 下手  ·  [Esc] 收手退出");
	DrawText(PickpocketFooter,
		FLinearColor(0.68f, 0.74f, 0.82f, 0.95f), ModalX + 28.0f, WarningY + 28.0f, nullptr, 0.88f);
}
