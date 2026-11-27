// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/HUD/CWHUDDialogueOverlay.h"
#include "Core/CWHUD.h"
#include "Dialogue/CWDialogueSession.h"
#include "Dialogue/CWDialogueScriptAsset.h"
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
#include "Simulation/CWSpecialStatsComponent.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameplayTagContainer.h"

void UCWHUDDialogueOverlay::OpenDialogue(ACWHUD* HUD, ACWNPCCharacter* InNPC)
{
	if (!HUD) { return; }

	HUD->CloseAllModalStates();
	HUD->bIsDialogueActive = true;
	HUD->CurrentDialogueNPC = InNPC;
	if (HUD->CurrentDialogueNPC)
	{
		if (ACWAIController* CWAI = HUD->CurrentDialogueNPC->GetCWAIController())
		{
			CWAI->NotifyDialogueStarted(HUD->GetOwningPlayerController() ? HUD->GetOwningPlayerController()->GetPawn() : nullptr);
		}
	}
	HUD->bHasNegotiationResult = false;
	HUD->HoveredOptionIndex = -1;
	HUD->bCloseButtonHovered = false;
	HUD->DialogueScrollOffset = 0;

	// Plan A 单一对话流：默认优先进入传统 RPG 问询对白（0 AI 延迟），再由选项或顶部标签切入出示证物/指证盘
	HUD->OfferTrayIntent = ECWSocialIntent::PersuadeOrNegotiate;
	HUD->OfferTraySelectedChips.Empty();
	HUD->OfferTrayOptionalTarget = FName(TEXT("None"));
	HUD->bOfferTrayAwaitingResponse = false;
	HUD->LatestOfferTrayDialogue.Empty();
	HUD->bOfferTrayTabActive = false;

	APlayerController* PC = HUD->GetOwningPlayerController();
	APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;

	if (HUD->CurrentDialogueNPC)
	{
		if (!HUD->CurrentDialogueNPC->DialogueSession && !HUD->CurrentDialogueNPC->DialogueScriptRelativePath.IsEmpty())
		{
			HUD->CurrentDialogueNPC->InitializeDialogue();
		}

		if (HUD->CurrentDialogueNPC->DialogueSession && HUD->CurrentDialogueNPC->DialogueScript)
		{
			HUD->CurrentDialogueNPC->DialogueSession->StartSession(
				HUD->CurrentDialogueNPC->DialogueScript,
				HUD->CurrentDialogueNPC->CurrentDialogueNode,
				HUD->CurrentDialogueNPC,
				PlayerPawn
			);
			HUD->CurrentDialogueNPC->PlayGesture(FName(TEXT("Talking")), 1.0f);
		}
	}

	// Seamless UI modal - world ticks smoothly without hard pause stutter

	// 过肩特写运镜：收拢弹簧臂至 165cm，微调越肩偏移，强制视口聚焦 NPC 头部/胸膛
	if (HUD->CurrentDialogueNPC && PlayerPawn)
	{
		HUD->CurrentDialogueNPC->SetupDialogueCameraForPlayer(PlayerPawn);

		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PlayerPawn))
		{
			if (PlayerChar->CameraBoom)
			{
				PlayerChar->CameraBoom->TargetArmLength = 165.0f;
				PlayerChar->CameraBoom->SocketOffset = FVector(0.f, 48.f, 32.f);
			}

			const FVector NPCFace = HUD->CurrentDialogueNPC->GetActorLocation() + FVector(0.f, 0.f, 145.f);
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


void UCWHUDDialogueOverlay::CloseDialogue(ACWHUD* HUD)
{
	if (!HUD) { return; }

	if (HUD->bIsDialogueActive && HUD->CurrentDialogueNPC)
	{
		if (UWorld* World = HUD->GetWorld())
		{
			if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
			{
				if (GM->InteractionDispatcher)
				{
					GM->InteractionDispatcher->CancelPendingOfferTray(HUD->CurrentDialogueNPC);
				}
			}
		}
	}

	HUD->bIsDialogueActive = false;
	HUD->bOfferTrayAwaitingResponse = false;
	if (HUD->CurrentDialogueNPC)
	{
		if (ACWAIController* CWAI = HUD->CurrentDialogueNPC->GetCWAIController())
		{
			CWAI->NotifyDialogueEnded();
		}
	}
	HUD->CurrentDialogueNPC = nullptr;
	HUD->bHasNegotiationResult = false;
	HUD->HoveredOptionIndex = -1;
	HUD->bCloseButtonHovered = false;
	HUD->DialogueScrollOffset = 0;

	HUD->OfferTraySelectedChips.Empty();
	HUD->OfferTrayOptionalTarget = FName(TEXT("None"));
	HUD->bOfferTrayAwaitingResponse = false;
	HUD->LatestOfferTrayDialogue.Empty();
	HUD->bOfferTrayTabActive = false;
	HUD->DynamicOptionRects.Empty();
	HUD->DynamicOptionEnabled.Empty();
	HUD->DynamicOptionDisabledReasons.Empty();
	HUD->DialogueScrollUpRect = FBox2D();
	HUD->DialogueScrollDownRect = FBox2D();

	HUD->LastUIClosedTime = FPlatformTime::Seconds();
	if (APlayerController* MyPC = HUD->GetOwningPlayerController())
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
	if (APlayerController* PC = HUD->GetOwningPlayerController())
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


void UCWHUDDialogueOverlay::ScrollDialogueOptions(ACWHUD* HUD, int32 Delta)
{
	if (!HUD) { return; }

	if (!HUD->bIsDialogueActive || !HUD->CurrentDialogueNPC)
	{
		return;
	}

	TArray<FCWDialogueChoice> Choices;
	if (HUD->CurrentDialogueNPC->DialogueSession && !HUD->CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		TArray<FCWDialogueChoice> RawChoices = HUD->CurrentDialogueNPC->DialogueSession->GetAvailableChoices();
		FString UnusedReason;
		for (const FCWDialogueChoice& C : RawChoices)
		{
			if (HUD->CurrentDialogueNPC->DialogueSession->CanChooseOption(C, UnusedReason))
			{
				Choices.Add(C);
			}
		}
	}

	const int32 TotalChoices = Choices.Num();
	const int32 MaxVisible = FMath::Clamp(HUD->MaxVisibleDialogueChoices, 1, 4);
	if (TotalChoices <= MaxVisible)
	{
		HUD->DialogueScrollOffset = 0;
		return;
	}

	const int32 MaxScrollOffset = FMath::Max(0, TotalChoices - MaxVisible);
	HUD->DialogueScrollOffset = FMath::Clamp(HUD->DialogueScrollOffset + Delta, 0, MaxScrollOffset);
}


void UCWHUDDialogueOverlay::ExecuteChannelOption(ACWHUD* HUD, int32 OptionIndex)
{
	if (!HUD) { return; }

	if (!HUD->bIsDialogueActive || !HUD->CurrentDialogueNPC)
	{
		return;
	}

	// 1. Check if NPC has an active DialogueSession
	if (HUD->CurrentDialogueNPC->DialogueSession && !HUD->CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		TArray<FCWDialogueChoice> RawChoices = HUD->CurrentDialogueNPC->DialogueSession->GetAvailableChoices();
		TArray<int32> ExecutableIndices;
		FString UnusedReason;
		for (int32 i = 0; i < RawChoices.Num(); ++i)
		{
			if (HUD->CurrentDialogueNPC->DialogueSession->CanChooseOption(RawChoices[i], UnusedReason))
			{
				ExecutableIndices.Add(i);
			}
		}

		const int32 VisibleIdx = HUD->DialogueScrollOffset + (OptionIndex - 1);
		if (!ExecutableIndices.IsValidIndex(VisibleIdx))
		{
			return;
		}
		const int32 ChoiceIdx = ExecutableIndices[VisibleIdx];
		const FName RedirectTarget = RawChoices[ChoiceIdx].TargetNodeID;
		const FString RedirectStr = RedirectTarget.ToString();
		if (RedirectStr.StartsWith(TEXT("Open")) && RedirectStr.EndsWith(TEXT("Tray")))
		{
			if (RedirectTarget == FName(TEXT("OpenAccuseTray")))
			{
				HUD->OfferTrayIntent = ECWSocialIntent::ExposeOrAccuse;
			}
			else if (RedirectTarget == FName(TEXT("OpenTradeTray")))
			{
				HUD->OfferTrayIntent = ECWSocialIntent::TradeOrOffer;
			}
			else if (RedirectTarget == FName(TEXT("OpenServiceTray")))
			{
				HUD->OfferTrayIntent = ECWSocialIntent::RequestService;
			}
			else if (RedirectTarget == FName(TEXT("OpenExtortTray")))
			{
				HUD->OfferTrayIntent = ECWSocialIntent::IntimidateOrExtort;
			}
			else if (RedirectTarget == FName(TEXT("OpenAccessTray")))
			{
				HUD->OfferTrayIntent = ECWSocialIntent::RequestAccess;
			}
			else
			{
				HUD->OfferTrayIntent = ECWSocialIntent::PersuadeOrNegotiate;
			}
			HUD->LatestOfferTrayDialogue.Empty();
			HUD->bOfferTrayTabActive = true;
			HUD->HoveredOptionIndex = -1;
			return;
		}
		bool bOk = HUD->CurrentDialogueNPC->DialogueSession->ChooseOption(ChoiceIdx);
		if (bOk)
		{
			// 若玩家在声明式对白中选择 Channel 3（语义呈证/因果交涉），同步触发实机 AgentMind 路由与任务跳步评估
			if (RawChoices[ChoiceIdx].Channel == ECWInteractionChannel::Channel3_EvidenceLeverage)
			{
				FString SemanticFeedback;
				HUD->LatestNegotiationResult.Channel = ECWInteractionChannel::Channel3_EvidenceLeverage;
				HUD->LatestNegotiationResult.RouterOutput = UCWInteractionFlowDispatcher::EvaluateLiveSemanticRoute(
					HUD->GetWorld(),
					HUD->CurrentDialogueNPC,
					FGameplayTag::RequestGameplayTag(FName(TEXT("Intent.Persuade")), false),
					NAME_None,
					SemanticFeedback);
				if (!SemanticFeedback.IsEmpty())
				{
					HUD->LatestNegotiationResult.ControlledDialogue = SemanticFeedback;
					HUD->bHasNegotiationResult = true;
				}
			}

			HUD->DialogueScrollOffset = 0;
			const FCWDialogueNode* CurrentNode = HUD->CurrentDialogueNPC->DialogueSession->GetCurrentNode();
			if (CurrentNode)
			{
				const FString NodeIDStr = CurrentNode->NodeID.ToString().ToLower();
				if (NodeIDStr.Contains(TEXT("panic")) || NodeIDStr.Contains(TEXT("candlestick")) || NodeIDStr.Contains(TEXT("threaten")))
				{
					HUD->CurrentDialogueNPC->PlayGesture(FName(TEXT("Pain_Gesture")), 1.2f);
				}
				else if (NodeIDStr.Contains(TEXT("gate")) || NodeIDStr.Contains(TEXT("pass")) || NodeIDStr.Contains(TEXT("open")))
				{
					HUD->CurrentDialogueNPC->PlayGesture(FName(TEXT("Pointing_Gesture")), 1.1f);
				}
				else if (CurrentNode->Emotion == ECWEmotion::Rage || CurrentNode->Emotion == ECWEmotion::Suspicious)
				{
					HUD->CurrentDialogueNPC->PlayGesture(FName(TEXT("Dismissing_Gesture")), 1.0f);
				}
				else
				{
					HUD->CurrentDialogueNPC->PlayGesture(FName(TEXT("Head_Nod_Yes")), 1.1f);
				}
			}

			if (HUD->CurrentDialogueNPC->DialogueSession->bIsEnded)
			{
				HUD->CloseDialogue();
				return;
			}
			// Automatically refreshed in next DrawHUD!
			HUD->HoveredOptionIndex = -1;
			return;
		}
	}

	// 2. Legacy fallback if session is not active
	APlayerController* PC = HUD->GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	UCWSpecialStatsComponent* PlayerStats = Pawn ? Pawn->FindComponentByClass<UCWSpecialStatsComponent>() : nullptr;

	ECWInteractionChannel TargetChannel = ECWInteractionChannel::Channel1_NativeDirect;
	FName OfferedPayload = NAME_None;

	if (OptionIndex == 1)
	{
		TargetChannel = ECWInteractionChannel::Channel1_NativeDirect;
	}
	else if (OptionIndex == 2)
	{
		TargetChannel = ECWInteractionChannel::Channel2_AttributeCheck;
	}
	else if (OptionIndex == 3)
	{
		TargetChannel = ECWInteractionChannel::Channel3_EvidenceLeverage;

		UWorld* World = HUD->GetWorld();
		if (ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr)
		{
			if (GM->WorldState)
			{
				const FName PlayerInvID(TEXT("Player_Inventory"));
				if (FCWItemStackContainer* Inv = GM->WorldState->Containers.Find(PlayerInvID))
				{
					for (const FCWItemStack& Stack : Inv->Stacks)
					{
						if (Stack.ItemID == FName(TEXT("Item_Silver_Candlestick")))
						{
							OfferedPayload = Stack.ItemID;
							break;
						}
					}
					if (OfferedPayload.IsNone())
					{
						for (const FCWItemStack& Stack : Inv->Stacks)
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
	if (UWorld* World = HUD->GetWorld())
	{
		if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
		{
			if (GM->WorldState)
			{
				Seed = GM->WorldState->SaveGameSeed;
			}
		}
	}

	HUD->LatestNegotiationResult = UCWInteractionFlowDispatcher::DispatchInteraction(
		TargetChannel,
		PlayerStats,
		HUD->CurrentDialogueNPC->SpecialStats,
		HUD->CurrentDialogueNPC->SmartObject,
		OfferedPayload,
		FName(TEXT("Node_NorthGate_Check")),
		static_cast<uint64>(Seed),
		HUD->CurrentDialogueNPC->BaseNegotiationDifficulty
	);

	if (TargetChannel == ECWInteractionChannel::Channel3_EvidenceLeverage)
	{
		FString LiveFeedback;
		const FCWRouterOutput LiveRouter = UCWInteractionFlowDispatcher::EvaluateLiveSemanticRoute(
			HUD->GetWorld(),
			HUD->CurrentDialogueNPC,
			FGameplayTag::RequestGameplayTag(FName(TEXT("Intent.Persuade")), false),
			OfferedPayload,
			LiveFeedback);
		HUD->LatestNegotiationResult.RouterOutput = LiveRouter;
		if (!LiveFeedback.IsEmpty())
		{
			HUD->LatestNegotiationResult.ControlledDialogue = LiveFeedback;
		}
	}

	HUD->bHasNegotiationResult = true;
}


void UCWHUDDialogueOverlay::DrawDialogueNegotiationModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	if (!HUD->CurrentDialogueNPC)
	{
		return;
	}

	const FCWDialogueNode* ActiveNode = HUD->CurrentDialogueNPC->DialogueSession ? HUD->CurrentDialogueNPC->DialogueSession->GetCurrentNode() : nullptr;

	// Bottom-anchored unified cinematic console: leaves upper 3D scene & NPC face unobstructed
	const float ModalW = FMath::Min(960.0f, ScreenWidth - 80.0f);
	const float ModalH = HUD->bOfferTrayTabActive ? 410.0f : 344.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = ScreenHeight - ModalH - 18.0f;

	const FLinearColor GoldBorder(0.85f, 0.68f, 0.28f, 0.92f);
	const FLinearColor GoldTitle(1.0f, 0.88f, 0.42f, 1.0f);

	// 1. Layered Obsidian Backdrop & Warm Gold Border
	HUD->DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.95f), ModalX, ModalY, ModalW, ModalH);

	HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);

	// 2. Clean Header Banner (Height: 42px)
	const float HeaderH = 42.0f;
	HUD->DrawRect(FLinearColor(0.045f, 0.062f, 0.095f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	HUD->DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, GoldBorder, 1.5f);

	// Avatar Badge & Dynamic Identity Parsing
	FString BadgeChar = TEXT("民");
	FString FactionName = TEXT("城镇平民");

	const FString CharacterName = HUD->CurrentDialogueNPC ? HUD->CurrentDialogueNPC->DisplayName.ToString() : TEXT("未知角色");
	const FString CharacterIDStr = HUD->CurrentDialogueNPC ? HUD->CurrentDialogueNPC->NPCID.ToString() : TEXT("");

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

	HUD->DrawRect(FLinearColor(0.65f, 0.48f, 0.16f, 0.95f), ModalX + 16.0f, ModalY + 8.0f, 26.0f, 26.0f);
	HUD->DrawText(BadgeChar, FLinearColor::White, ModalX + 22.0f, ModalY + 11.0f, nullptr, 1.00f);

	FString DisplayTitle = (!HUD->bOfferTrayTabActive && ActiveNode && !ActiveNode->SpeakerName.IsEmpty())
		? ActiveNode->SpeakerName.ToString()
		: HUD->CurrentDialogueNPC->DisplayName.ToString();
	HUD->DrawText(DisplayTitle, GoldTitle, ModalX + 52.0f, ModalY + 9.0f, nullptr, 1.22f);

	// Clean Chinese Attitude Subtitle (no English debug enum tags)
	FString EmotionStr = TEXT("神色平静");
	if (ActiveNode)
	{
		switch (ActiveNode->Emotion)
		{
		case ECWEmotion::Rage: EmotionStr = TEXT("怒火中烧"); break;
		case ECWEmotion::Alert: EmotionStr = TEXT("严加戒备"); break;
		case ECWEmotion::Suspicious: EmotionStr = TEXT("心存疑虑"); break;
		case ECWEmotion::Panic: EmotionStr = TEXT("惊慌动摇"); break;
		case ECWEmotion::Greed: EmotionStr = TEXT("贪婪试探"); break;
		default: EmotionStr = TEXT("神色平静"); break;
		}
	}
	const FString SubtitleStr = FString::Printf(TEXT("%s  ·  %s"), *FactionName, *EmotionStr);
	HUD->DrawText(SubtitleStr, FLinearColor(0.72f, 0.78f, 0.86f, 0.95f), ModalX + 310.0f, ModalY + 12.0f, nullptr, 0.95f);

	// Interactive Tab Toggle Button [筹码组合盘 / 对白分支]
	const float TabW = 148.0f;
	const float TabH = 26.0f;
	const float TabX = ModalX + ModalW - 104.0f - TabW - 26.0f;
	const float TabY = ModalY + 8.0f;
	HUD->OfferTrayTabToggleRect = FBox2D(FVector2D(TabX, TabY), FVector2D(TabX + TabW, TabY + TabH));
	HUD->DrawRect(HUD->bOfferTrayTabActive ? FLinearColor(0.55f, 0.42f, 0.14f, 0.95f) : FLinearColor(0.10f, 0.15f, 0.24f, 0.92f), TabX, TabY, TabW, TabH);
	HUD->DrawLine(TabX, TabY, TabX + TabW, TabY, GoldBorder, 1.0f);
	HUD->DrawLine(TabX, TabY + TabH, TabX + TabW, TabY + TabH, GoldBorder, 1.0f);
	HUD->DrawText(HUD->bOfferTrayTabActive ? TEXT("← 返回常规对话") : TEXT("切换: 出示物证"), FLinearColor::White, TabX + 14.0f, TabY + 4.0f, nullptr, 0.88f);

	// Interactive Close Button [✕ 离开 (Esc)]
	const float CloseW = 104.0f;
	const float CloseH = 28.0f;
	const float CloseX = ModalX + ModalW - CloseW - 14.0f;
	const float CloseY = ModalY + 7.0f;
	HUD->CloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FLinearColor CloseBgCol = HUD->bCloseButtonHovered ? FLinearColor(0.75f, 0.18f, 0.18f, 0.95f) : FLinearColor(0.10f, 0.13f, 0.18f, 0.90f);
	const FLinearColor CloseBorderCol = HUD->bCloseButtonHovered ? FLinearColor(1.0f, 0.45f, 0.45f, 1.0f) : GoldBorder;

	HUD->DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	HUD->DrawLine(CloseX, CloseY, CloseX + CloseW, CloseY, CloseBorderCol, 1.0f);
	HUD->DrawLine(CloseX, CloseY + CloseH, CloseX + CloseW, CloseY + CloseH, CloseBorderCol, 1.0f);
	HUD->DrawLine(CloseX, CloseY, CloseX, CloseY + CloseH, CloseBorderCol, 1.0f);
	HUD->DrawLine(CloseX + CloseW, CloseY, CloseX + CloseW, CloseY + CloseH, CloseBorderCol, 1.0f);
	HUD->DrawText(TEXT("✕ 离开 [Esc]"), FLinearColor::White, CloseX + 12.0f, CloseY + 5.0f, nullptr, 0.90f);

	// ==============================================================
	// 3. Full-Width Speech Bubble (Large Readable Text, No Redundant Header)
	// ==============================================================
	const float ContentX = ModalX + 20.0f;
	const float ContentW = ModalW - 40.0f;

	const float SpeechBoxY = ModalY + 50.0f;
	const float SpeechBoxH = 82.0f;

	HUD->DrawRect(FLinearColor(0.015f, 0.020f, 0.032f, 0.92f), ContentX, SpeechBoxY, ContentW, SpeechBoxH);

	FLinearColor AccentBarCol = GoldBorder;
	FLinearColor TextCol = FLinearColor(0.95f, 0.96f, 0.98f);
	FString BodyText;

	if (HUD->bOfferTrayTabActive)
	{
		if (HUD->bOfferTrayAwaitingResponse || (HUD->CurrentDialogueNPC->GetCWAIController() && HUD->CurrentDialogueNPC->GetCWAIController()->bIsContemplating))
		{
			BodyText = TEXT("（对方皱眉沉吟片刻，正在权衡你的交涉条件…… 按 [Esc] 可随时中止交谈）");
			AccentBarCol = FLinearColor(0.95f, 0.78f, 0.28f);
			TextCol = FLinearColor(1.0f, 0.92f, 0.65f);
		}
		else if (!HUD->LatestOfferTrayDialogue.IsEmpty())
		{
			BodyText = HUD->LatestOfferTrayDialogue;
		}
		else
		{
			const FName TargetID = HUD->CurrentDialogueNPC->NPCID;
			if (TargetID == FName(TEXT("NPC_InquisitorVael")))
			{
				BodyText = TEXT("「本官已奉命封锁驿站。信使暴毙、王室密匣失踪——把真凶铁证（毒理实锤/密匣/搜出赃物）或合理诊断摆上台面，本官就签发【通行手谕】。」");
			}
			else if (TargetID == FName(TEXT("NPC_AbbotCorvus")))
			{
				BodyText = TEXT("「愿圣光庇佑……我掌管【钟楼暗道】与书房钥匙。若你能找回或妥善处置王室加密铁匣，暗道的去路好商量；切莫拿地窖账本生事……」");
			}
			else if (TargetID == FName(TEXT("NPC_ApothecaryNera")))
			{
				BodyText = TEXT("「别把凶案扯到我头上！要买【万能开锁器】（25银币），或是请我鉴别药水毒理，请用下方筹码盘按规矩提议。」");
			}
			else if (TargetID == FName(TEXT("NPC_CaravanMasterDorn")))
			{
				BodyText = TEXT("「我的商队急着出【马厩后院木门】。搞到那只铁匣卖给我，或者告诉我裁判官维尔掌握了多少内情，咱们立刻做笔交易！」");
			}
			else
			{
				BodyText = TEXT("（请从下方组合 [意图] + [0~2 枚实体/认知筹码] + [可选指向目标] 发起交涉，严禁自由输入。）");
			}
		}
	}
	else if (HUD->CurrentDialogueNPC->DialogueSession && !HUD->CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		BodyText = HUD->CurrentDialogueNPC->DialogueSession->GetCurrentDialogueFullText();
		if (ActiveNode)
		{
			if (ActiveNode->Emotion == ECWEmotion::Panic)
			{
				AccentBarCol = FLinearColor(1.0f, 0.82f, 0.25f);
				TextCol = FLinearColor(1.0f, 0.94f, 0.72f);
			}
			else if (ActiveNode->Emotion == ECWEmotion::Rage)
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
	else if (HUD->bHasNegotiationResult)
	{
		BodyText = HUD->LatestNegotiationResult.ControlledDialogue;
		if (HUD->LatestNegotiationResult.bPassed)
		{
			AccentBarCol = FLinearColor(0.35f, 0.92f, 0.52f);
			TextCol = FLinearColor(0.82f, 1.0f, 0.86f);
		}
	}
	else
	{
		BodyText = TEXT("（对方正打量着你，等待你开口。）");
	}

	HUD->DrawRect(AccentBarCol, ContentX, SpeechBoxY, 4.0f, SpeechBoxH);
	HUD->DrawWrappedText(BodyText, TextCol, ContentX + 16.0f, SpeechBoxY + 10.0f, ContentW - 32.0f, 24.0f, 1.06f);

	// ==============================================================
	// 4. Step 2 Universal Offer Tray OR Legacy Choice Cards
	// ==============================================================
	HUD->DynamicOptionRects.Empty();
	HUD->DynamicOptionEnabled.Empty();
	HUD->DynamicOptionDisabledReasons.Empty();
	HUD->DialogueScrollUpRect = FBox2D();
	HUD->DialogueScrollDownRect = FBox2D();
	HUD->OfferTrayIntentRects.Empty();
	HUD->OfferTrayChipRects.Empty();
	HUD->OfferTrayChipIDs.Empty();
	HUD->OfferTrayTargetRects.Empty();
	HUD->OfferTrayTargetIDs.Empty();
	HUD->OfferTraySubmitRect = FBox2D();

	if (HUD->bOfferTrayTabActive)
	{
		float RowY = SpeechBoxY + SpeechBoxH + 10.0f;

		// Row 1: 6 档泛用意图 [Intent]
		HUD->DrawText(TEXT("1. 选择意图:"), FLinearColor(0.85f, 0.75f, 0.45f), ContentX, RowY + 4.0f, nullptr, 0.90f);
		static const TCHAR* IntentLabels[6] = {
			TEXT("求通行"), TEXT("交易贿赂"), TEXT("说服谈判"), TEXT("威吓勒索"), TEXT("揭发举报"), TEXT("请求服务")
		};
		float PillX = ContentX + 96.0f;
		const float PillW = 128.0f;
		const float PillH = 26.0f;
		for (int32 i = 0; i < 6; ++i)
		{
			const FBox2D Box(FVector2D(PillX, RowY), FVector2D(PillX + PillW, RowY + PillH));
			HUD->OfferTrayIntentRects.Add(Box);
			const bool bSelected = (static_cast<int32>(HUD->OfferTrayIntent) == i);
			HUD->DrawRect(bSelected ? FLinearColor(0.68f, 0.50f, 0.14f, 0.95f) : FLinearColor(0.06f, 0.08f, 0.13f, 0.92f), PillX, RowY, PillW, PillH);
			HUD->DrawLine(PillX, RowY, PillX + PillW, RowY, bSelected ? GoldTitle : FLinearColor(0.28f, 0.34f, 0.44f), 1.0f);
			HUD->DrawText(IntentLabels[i], bSelected ? GoldTitle : FLinearColor::White, PillX + 12.0f, RowY + 4.0f, nullptr, 0.88f);
			PillX += PillW + 6.0f;
		}

		// Row 2: 0~2 枚筹码 [Chips]
		RowY += 34.0f;
		HUD->DrawText(FString::Printf(TEXT("2. 挂载筹码(%d/2):"), HUD->OfferTraySelectedChips.Num()), FLinearColor(0.85f, 0.75f, 0.45f), ContentX, RowY + 4.0f, nullptr, 0.90f);
		UWorld* World = HUD->GetWorld();
		ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
		TArray<FName> AvailChips;
		if (GM && GM->WorldState)
		{
			if (const FCWItemStackContainer* PlayerInv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
			{
				for (const FCWItemStack& Stk : PlayerInv->Stacks)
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
			HUD->OfferTrayChipIDs.Add(ChipID);
			HUD->OfferTrayChipRects.Add(FBox2D(FVector2D(ChipX, ChipY), FVector2D(ChipX + ChipW, ChipY + ChipH)));
			const bool bSel = HUD->OfferTraySelectedChips.Contains(ChipID);
			HUD->DrawRect(bSel ? FLinearColor(0.18f, 0.42f, 0.28f, 0.95f) : FLinearColor(0.05f, 0.07f, 0.11f, 0.92f), ChipX, ChipY, ChipW, ChipH);
			HUD->DrawLine(ChipX, ChipY, ChipX + ChipW, ChipY, bSel ? FLinearColor(0.4f, 0.95f, 0.6f) : FLinearColor(0.25f, 0.32f, 0.42f), 1.0f);
			const FString ChipTitle = FCWItemUtils::GetItemDisplayName(ChipID).ToString().Left(10);
			HUD->DrawText(ChipTitle, bSel ? FLinearColor(0.75f, 1.0f, 0.8f) : FLinearColor(0.85f, 0.88f, 0.94f), ChipX + 8.0f, ChipY + 4.0f, nullptr, 0.82f);
			ChipX += ChipW + 6.0f;
		}

		// Row 3: 可选指向目标 [Target]
		RowY = ChipY + 34.0f;
		HUD->DrawText(TEXT("3. 可选目标:"), FLinearColor(0.85f, 0.75f, 0.45f), ContentX, RowY + 4.0f, nullptr, 0.90f);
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
			HUD->OfferTrayTargetIDs.Add(CandidateTargets[i]);
			HUD->OfferTrayTargetRects.Add(FBox2D(FVector2D(TgtX, RowY), FVector2D(TgtX + TgtW, RowY + TgtH)));
			const bool bSel = (HUD->OfferTrayOptionalTarget == CandidateTargets[i]);
			HUD->DrawRect(bSel ? FLinearColor(0.22f, 0.36f, 0.56f, 0.95f) : FLinearColor(0.05f, 0.07f, 0.11f, 0.92f), TgtX, RowY, TgtW, TgtH);
			HUD->DrawText(TargetLabels[i], bSel ? GoldTitle : FLinearColor(0.82f, 0.86f, 0.92f), TgtX + 8.0f, RowY + 4.0f, nullptr, 0.82f);
			TgtX += TgtW + 6.0f;
		}

		// Submit / Cancel Bar
		const float SubW = 220.0f;
		const float SubH = 34.0f;
		const float SubX = ModalX + ModalW - SubW - 22.0f;
		const float SubY = ModalY + ModalH - SubH - 12.0f;
		HUD->OfferTraySubmitRect = FBox2D(FVector2D(SubX, SubY), FVector2D(SubX + SubW, SubY + SubH));
		HUD->DrawRect(HUD->bOfferTrayAwaitingResponse ? FLinearColor(0.55f, 0.20f, 0.20f, 0.95f) : FLinearColor(0.16f, 0.45f, 0.26f, 0.95f), SubX, SubY, SubW, SubH);
		HUD->DrawLine(SubX, SubY, SubX + SubW, SubY, GoldTitle, 1.4f);
		HUD->DrawText(HUD->bOfferTrayAwaitingResponse ? TEXT("中止异步等待 [取消]") : TEXT("呈递筹码提案 [发送]"), FLinearColor::White, SubX + 28.0f, SubY + 7.0f, nullptr, 0.98f);

		HUD->DrawText(TEXT("点选 [意图] + [0~2 筹码] + [目标] 进行结构化交涉  ·  严禁自由输入  ·  [Esc] 离开"),
			FLinearColor(0.68f, 0.74f, 0.82f, 0.95f), ContentX, ModalY + ModalH - 24.0f, nullptr, 0.88f);
		return;
	}

	TArray<FCWDialogueChoice> Choices;
	if (HUD->CurrentDialogueNPC->DialogueSession && !HUD->CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		TArray<FCWDialogueChoice> RawChoices = HUD->CurrentDialogueNPC->DialogueSession->GetAvailableChoices();
		FString UnusedReason;
		for (const FCWDialogueChoice& RawChoice : RawChoices)
		{
			if (HUD->CurrentDialogueNPC->DialogueSession->CanChooseOption(RawChoice, UnusedReason))
			{
				Choices.Add(RawChoice);
			}
		}
	}

	if (Choices.Num() == 0)
	{
		FCWDialogueChoice ExitChoice;
		ExitChoice.ChoiceText = FText::FromString(TEXT("转身离开"));
		ExitChoice.bIsExit = true;
		Choices.Add(ExitChoice);
	}

	const int32 TotalChoices = Choices.Num();
	const int32 MaxVisible = FMath::Clamp(HUD->MaxVisibleDialogueChoices, 1, 4);
	const int32 MaxScrollOffset = FMath::Max(0, TotalChoices - MaxVisible);
	HUD->DialogueScrollOffset = FMath::Clamp(HUD->DialogueScrollOffset, 0, MaxScrollOffset);

	const bool bNeedScrollBar = (TotalChoices > MaxVisible);
	const float ScrollBarW = 22.0f;
	const float CardW = bNeedScrollBar ? (ContentW - ScrollBarW - 8.0f) : ContentW;
	const float CardH = 42.0f;
	const float CardGap = 6.0f;
	const float CardsStartY = SpeechBoxY + SpeechBoxH + 10.0f;

	const int32 VisibleCount = FMath::Min(TotalChoices - HUD->DialogueScrollOffset, MaxVisible);

	float MouseX = 0.0f;
	float MouseY = 0.0f;
	if (APlayerController* PC = HUD->GetOwningPlayerController())
	{
		PC->GetMousePosition(MouseX, MouseY);
	}

	for (int32 SlotIdx = 0; SlotIdx < VisibleCount; ++SlotIdx)
	{
		const int32 ChoiceIdx = HUD->DialogueScrollOffset + SlotIdx;
		if (!Choices.IsValidIndex(ChoiceIdx))
		{
			break;
		}

		const FCWDialogueChoice& Choice = Choices[ChoiceIdx];
		const float CardX = ContentX;
		const float CardY = CardsStartY + (SlotIdx * (CardH + CardGap));

		FBox2D CardBox(FVector2D(CardX, CardY), FVector2D(CardX + CardW, CardY + CardH));
		HUD->DynamicOptionRects.Add(CardBox);
		if (SlotIdx < 3)
		{
			HUD->OptionRects[SlotIdx] = CardBox;
		}

		HUD->DynamicOptionEnabled.Add(true);
		HUD->DynamicOptionDisabledReasons.Add(TEXT(""));

		const bool bHovered = (HUD->HoveredOptionIndex == (SlotIdx + 1));
		const FLinearColor CardBg = bHovered ? FLinearColor(0.11f, 0.14f, 0.21f, 0.96f) : FLinearColor(0.045f, 0.060f, 0.090f, 0.88f);
		const FLinearColor CardBorder = bHovered ? GoldTitle : FLinearColor(0.45f, 0.40f, 0.24f, 0.55f);

		HUD->DrawRect(CardBg, CardX, CardY, CardW, CardH);
		HUD->DrawLine(CardX, CardY, CardX + CardW, CardY, CardBorder, bHovered ? 1.8f : 1.0f);
		HUD->DrawLine(CardX, CardY + CardH, CardX + CardW, CardY + CardH, CardBorder, bHovered ? 1.8f : 1.0f);
		HUD->DrawLine(CardX, CardY, CardX, CardY + CardH, CardBorder, bHovered ? 1.8f : 1.0f);
		HUD->DrawLine(CardX + CardW, CardY, CardX + CardW, CardY + CardH, CardBorder, bHovered ? 1.8f : 1.0f);

		if (bHovered)
		{
			HUD->DrawRect(GoldTitle, CardX, CardY, 5.0f, CardH);
		}

		// Hotkey badge [1/2/3/4]
		const float BadgeW = 32.0f;
		const float BadgeH = 26.0f;
		const float BadgeX = CardX + 10.0f;
		const float BadgeY = CardY + (CardH - BadgeH) * 0.5f;
		HUD->DrawRect(bHovered ? FLinearColor(0.75f, 0.58f, 0.20f) : FLinearColor(0.10f, 0.13f, 0.19f), BadgeX, BadgeY, BadgeW, BadgeH);
		HUD->DrawText(FString::Printf(TEXT("%d"), SlotIdx + 1), bHovered ? FLinearColor::Black : GoldTitle, BadgeX + 11.0f, BadgeY + 4.0f, nullptr, 1.02f);

		// Choice Text (large, crisp)
		const FLinearColor TitleCol = bHovered ? GoldTitle : FLinearColor(0.95f, 0.96f, 0.98f);
		HUD->DrawText(Choice.ChoiceText.ToString(), TitleCol, CardX + 54.0f, CardY + (CardH - 20.0f) * 0.5f, nullptr, 1.04f);

		// Subtle RPG Tag on Right (only for attribute/evidence options, never debug jargon)
		FString TagStr;
		FLinearColor TagCol = FLinearColor(0.65f, 0.72f, 0.80f);
		if (Choice.Channel == ECWInteractionChannel::Channel2_AttributeCheck)
		{
			TagStr = TEXT("交涉检定");
			TagCol = FLinearColor(0.95f, 0.72f, 0.28f);
		}
		else if (Choice.Channel == ECWInteractionChannel::Channel3_EvidenceLeverage)
		{
			const FString NextStr = Choice.TargetNodeID.ToString();
			if (Choice.TargetNodeID == FName(TEXT("OpenAccuseTray")) || Choice.TargetNodeID == FName(TEXT("OpenExtortTray")))
			{
				TagStr = TEXT("指证/施压");
				TagCol = FLinearColor(0.95f, 0.56f, 0.34f);
			}
			else if (NextStr.StartsWith(TEXT("Open")) && NextStr.EndsWith(TEXT("Tray")))
			{
				TagStr = TEXT("出示/交涉");
				TagCol = FLinearColor(0.42f, 0.88f, 0.62f);
			}
			else
			{
				TagStr = TEXT("出示信物");
				TagCol = FLinearColor(0.42f, 0.88f, 0.62f);
			}
		}

		if (!TagStr.IsEmpty())
		{
			const float PillW = 86.0f;
			const float PillH = 24.0f;
			const float PillX = CardX + CardW - PillW - 12.0f;
			const float PillY = CardY + (CardH - PillH) * 0.5f;
			HUD->DrawRect(FLinearColor(0.03f, 0.04f, 0.06f, 0.85f), PillX, PillY, PillW, PillH);
			HUD->DrawLine(PillX, PillY, PillX + PillW, PillY, TagCol, 1.0f);
			HUD->DrawLine(PillX, PillY + PillH, PillX + PillW, PillY + PillH, TagCol, 1.0f);
			HUD->DrawText(TagStr, TagCol, PillX + 10.0f, PillY + 4.0f, nullptr, 0.88f);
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
		HUD->DialogueScrollUpRect = FBox2D(FVector2D(TrackX, UpY), FVector2D(TrackX + TrackW, UpY + ArrowH));
		const bool bUpHovered = HUD->DialogueScrollUpRect.IsInside(FVector2D(MouseX, MouseY));
		const bool bCanScrollUp = (HUD->DialogueScrollOffset > 0);
		HUD->DrawRect(bUpHovered ? FLinearColor(0.18f, 0.22f, 0.30f, 0.95f) : FLinearColor(0.06f, 0.08f, 0.12f, 0.88f), TrackX, UpY, TrackW, ArrowH);
		HUD->DrawText(TEXT("▲"), bCanScrollUp ? GoldTitle : FLinearColor(0.35f, 0.38f, 0.42f), TrackX + 4.0f, UpY + 2.0f, nullptr, 0.85f);

		const float DownY = TrackY + TrackTotalH - ArrowH;
		HUD->DialogueScrollDownRect = FBox2D(FVector2D(TrackX, DownY), FVector2D(TrackX + TrackW, DownY + ArrowH));
		const bool bDownHovered = HUD->DialogueScrollDownRect.IsInside(FVector2D(MouseX, MouseY));
		const bool bCanScrollDown = (HUD->DialogueScrollOffset < MaxScrollOffset);
		HUD->DrawRect(bDownHovered ? FLinearColor(0.18f, 0.22f, 0.30f, 0.95f) : FLinearColor(0.06f, 0.08f, 0.12f, 0.88f), TrackX, DownY, TrackW, ArrowH);
		HUD->DrawText(TEXT("▼"), bCanScrollDown ? GoldTitle : FLinearColor(0.35f, 0.38f, 0.42f), TrackX + 4.0f, DownY + 2.0f, nullptr, 0.85f);

		const float MidTrackY = UpY + ArrowH + 2.0f;
		const float MidTrackH = DownY - MidTrackY - 2.0f;
		if (MidTrackH > 10.0f)
		{
			HUD->DrawRect(FLinearColor(0.03f, 0.04f, 0.06f, 0.75f), TrackX, MidTrackY, TrackW, MidTrackH);
			const float ThumbH = FMath::Max(18.0f, (float)MaxVisible / (float)TotalChoices * MidTrackH);
			const float ThumbTravel = MidTrackH - ThumbH;
			const float ThumbOffsetRatio = MaxScrollOffset > 0 ? ((float)HUD->DialogueScrollOffset / (float)MaxScrollOffset) : 0.0f;
			const float ThumbY = MidTrackY + (ThumbOffsetRatio * ThumbTravel);
			HUD->DrawRect(GoldBorder, TrackX + 3.0f, ThumbY, TrackW - 6.0f, ThumbH);
		}
	}
}

