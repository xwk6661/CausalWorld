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

	APlayerController* PC = GetOwningPlayerController();
	APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;

	if (CurrentDialogueNPC)
	{
		if (!CurrentDialogueNPC->DialogueSession)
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
	bIsDialogueActive = false;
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
		Choices = CurrentDialogueNPC->DialogueSession->GetAvailableChoices();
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
		const int32 ChoiceIdx = DialogueScrollOffset + (OptionIndex - 1);
		bool bOk = CurrentDialogueNPC->DialogueSession->ChooseOption(ChoiceIdx);
		if (bOk)
		{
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

	bHasNegotiationResult = true;
}

void ACWHUD::DrawDialogueNegotiationModal(float ScreenWidth, float ScreenHeight)
{
	if (!CurrentDialogueNPC)
	{
		return;
	}

	const FDialogueNode* ActiveNode = CurrentDialogueNPC->DialogueSession ? CurrentDialogueNPC->DialogueSession->GetCurrentNode() : nullptr;

	// Bottom-anchored dual-column console layout: leaves top 400px completely open for 3D characters & scene!
	const float ModalW = FMath::Min(1120.0f, ScreenWidth - 60.0f);
	const float ModalH = 340.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = ScreenHeight - ModalH - 16.0f;

	// 1. Layered Frosted Glass / Shadow
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.65f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	DrawRect(FLinearColor(0.035f, 0.055f, 0.095f, 0.96f), ModalX, ModalY, ModalW, ModalH);

	// Outer Glowing Border
	DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, FLinearColor(0.25f, 0.7f, 1.0f, 0.9f), 2.0f);
	DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, FLinearColor(0.25f, 0.7f, 1.0f, 0.9f), 2.0f);
	DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, FLinearColor(0.25f, 0.7f, 1.0f, 0.9f), 2.0f);
	DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, FLinearColor(0.25f, 0.7f, 1.0f, 0.9f), 2.0f);

	// 2. Compact Header Banner (Height: 34px)
	const float HeaderH = 34.0f;
	DrawRect(FLinearColor(0.06f, 0.10f, 0.18f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, FLinearColor(0.25f, 0.6f, 0.9f, 0.8f), 1.5f);

	// Avatar Badge & Dynamic Identity Parsing
	FString BadgeChar = TEXT("民");
	FString FactionName = TEXT("自由平民");
	FString SpeakerJob = TEXT("平民");

	const FString CharacterName = CurrentDialogueNPC ? CurrentDialogueNPC->DisplayName.ToString() : TEXT("未知角色");
	const FString CharacterIDStr = CurrentDialogueNPC ? CurrentDialogueNPC->NPCID.ToString() : TEXT("");

	if (CharacterName.Contains(TEXT("木工")) || CharacterName.Contains(TEXT("库尼什")) || CharacterIDStr.Contains(TEXT("Kunesh")))
	{
		BadgeChar = TEXT("工");
		FactionName = TEXT("工坊平民");
		SpeakerJob = TEXT("工坊木工");
	}
	else if (CharacterName.Contains(TEXT("守卫")) || CharacterName.Contains(TEXT("格雷格")) || CharacterName.Contains(TEXT("汉斯")) || CharacterIDStr.Contains(TEXT("Guard")))
	{
		BadgeChar = TEXT("卫");
		FactionName = TEXT("守卫军团");
		SpeakerJob = TEXT("当值哨卫");
	}
	else if (CharacterName.Contains(TEXT("治安官")) || CharacterName.Contains(TEXT("拉迪姆")) || CharacterIDStr.Contains(TEXT("Radim")))
	{
		BadgeChar = TEXT("官");
		FactionName = TEXT("城镇执政司");
		SpeakerJob = TEXT("当值治安官");
	}
	else if (CharacterName.Contains(TEXT("杂货")) || CharacterName.Contains(TEXT("阿廖娜")) || CharacterIDStr.Contains(TEXT("Alena")))
	{
		BadgeChar = TEXT("商");
		FactionName = TEXT("集市商会");
		SpeakerJob = TEXT("杂货掌柜");
	}
	else if (CharacterName.Contains(TEXT("黑市")) || CharacterName.Contains(TEXT("弗里茨")) || CharacterIDStr.Contains(TEXT("Fritz")))
	{
		BadgeChar = TEXT("市");
		FactionName = TEXT("暗巷黑市");
		SpeakerJob = TEXT("黑市掮客");
	}

	DrawRect(FLinearColor(0.12f, 0.35f, 0.75f, 0.9f), ModalX + 14.0f, ModalY + 6.0f, 22.0f, 22.0f);
	DrawText(BadgeChar, FLinearColor::White, ModalX + 19.0f, ModalY + 9.0f, nullptr, 0.85f);

	FString DisplayTitle = ActiveNode && !ActiveNode->SpeakerName.IsEmpty() ? ActiveNode->SpeakerName.ToString() : CurrentDialogueNPC->DisplayName.ToString();
	const FString TitleStr = FString::Printf(TEXT("【%s】"), *DisplayTitle);
	DrawText(TitleStr, FLinearColor(1.0f, 0.88f, 0.35f, 1.0f), ModalX + 44.0f, ModalY + 8.0f, nullptr, 1.05f);

	// Dynamic Posture & Attitude Subtitle
	FString EmotionStr = TEXT("从容平静");
	if (ActiveNode)
	{
		switch (ActiveNode->Emotion)
		{
		case EEmotion::Rage: EmotionStr = TEXT("暴怒戒备 (RAGE)"); break;
		case EEmotion::Alert: EmotionStr = TEXT("严加防卫 (ALERT)"); break;
		case EEmotion::Suspicious: EmotionStr = TEXT("起疑审视 (SUSPICIOUS)"); break;
		case EEmotion::Panic: EmotionStr = TEXT("惊恐动摇 (PANIC)"); break;
		case EEmotion::Greed: EmotionStr = TEXT("贪婪试探 (GREED)"); break;
		default: EmotionStr = TEXT("从容从理 (CALM)"); break;
		}
	}
	const FString SubtitleStr = FString::Printf(TEXT("阵营: %s  |  当值姿态: %s"), *FactionName, *EmotionStr);
	DrawText(SubtitleStr, FLinearColor(0.6f, 0.85f, 1.0f, 0.9f), ModalX + 260.0f, ModalY + 11.0f, nullptr, 0.75f);

	// Interactive Close Button [✕ 关闭]
	const float CloseW = 84.0f;
	const float CloseH = 24.0f;
	const float CloseX = ModalX + ModalW - CloseW - 14.0f;
	const float CloseY = ModalY + 5.0f;
	CloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FLinearColor CloseBgCol = bCloseButtonHovered ? FLinearColor(0.85f, 0.2f, 0.2f, 0.9f) : FLinearColor(0.15f, 0.22f, 0.32f, 0.8f);
	const FLinearColor CloseBorderCol = bCloseButtonHovered ? FLinearColor(1.0f, 0.4f, 0.4f, 1.0f) : FLinearColor(0.35f, 0.5f, 0.7f, 0.8f);

	DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	DrawLine(CloseX, CloseY, CloseX + CloseW, CloseY, CloseBorderCol, 1.0f);
	DrawLine(CloseX, CloseY + CloseH, CloseX + CloseW, CloseY + CloseH, CloseBorderCol, 1.0f);
	DrawLine(CloseX, CloseY, CloseX, CloseY + CloseH, CloseBorderCol, 1.0f);
	DrawLine(CloseX + CloseW, CloseY, CloseX + CloseW, CloseY + CloseH, CloseBorderCol, 1.0f);
	DrawText(TEXT("✕ 关闭 [Esc]"), FLinearColor::White, CloseX + 10.0f, CloseY + 5.0f, nullptr, 0.75f);

	// ==============================================================
	// 3. Left Column: Speech Bubble & Dynamic Strategy Cards (Width: 640px)
	// ==============================================================
	const float LeftColX = ModalX + 14.0f;
	const float LeftColW = 640.0f;

	// 3.1 Speech Bubble (Integrated A+B+C)
	const float SpeechBoxY = ModalY + 40.0f;
	const float SpeechBoxH = 62.0f;

	DrawRect(FLinearColor(0.02f, 0.035f, 0.065f, 0.95f), LeftColX, SpeechBoxY, LeftColW, SpeechBoxH);
	DrawLine(LeftColX, SpeechBoxY, LeftColX + LeftColW, SpeechBoxY, FLinearColor(0.2f, 0.4f, 0.65f, 0.6f), 1.0f);

	FLinearColor AccentBarCol = FLinearColor(0.25f, 0.7f, 1.0f);
	FLinearColor TextCol = FLinearColor(0.9f, 0.95f, 1.0f);
	FString BodyText;

	if (CurrentDialogueNPC->DialogueSession && !CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		BodyText = CurrentDialogueNPC->DialogueSession->GetCurrentDialogueFullText();
		if (ActiveNode)
		{
			if (ActiveNode->Emotion == EEmotion::Panic)
			{
				AccentBarCol = FLinearColor(1.0f, 0.85f, 0.25f);
				TextCol = FLinearColor(1.0f, 0.92f, 0.6f);
			}
			else if (ActiveNode->Emotion == EEmotion::Rage)
			{
				AccentBarCol = FLinearColor(1.0f, 0.35f, 0.35f);
				TextCol = FLinearColor(1.0f, 0.6f, 0.6f);
			}
			else if (ActiveNode->NodeID == FName(TEXT("GateAlreadyOpen")) || ActiveNode->NodeID == FName(TEXT("PresentCandlestick")))
			{
				AccentBarCol = FLinearColor(0.3f, 1.0f, 0.45f);
				TextCol = FLinearColor(0.6f, 1.0f, 0.7f);
			}
		}
	}
	else if (bHasNegotiationResult)
	{
		BodyText = LatestNegotiationResult.ControlledDialogue;
		if (LatestNegotiationResult.bPassed)
		{
			AccentBarCol = FLinearColor(0.3f, 1.0f, 0.45f);
			TextCol = FLinearColor(0.45f, 1.0f, 0.55f);
		}
	}
	else
	{
		BodyText = TEXT("此地通往北境荒原，目前全城戒严。请出示合规通行凭据或特别手谕，否则禁止擅自放行。");
	}

	const FString SpeakerHeader = FString::Printf(TEXT("%s (%s):"), *DisplayTitle, *SpeakerJob);
	DrawRect(AccentBarCol, LeftColX, SpeechBoxY, 4.0f, SpeechBoxH);
	DrawText(SpeakerHeader, FLinearColor(0.4f, 0.8f, 1.0f, 0.9f), LeftColX + 12.0f, SpeechBoxY + 6.0f, nullptr, 0.75f);
	DrawWrappedText(BodyText, TextCol, LeftColX + 12.0f, SpeechBoxY + 24.0f, LeftColW - 24.0f, 18.0f, 0.85f);

	// 3.2 Dynamic Strategy Option Cards (with Scroll Box)
	DynamicOptionRects.Empty();
	DynamicOptionEnabled.Empty();
	DynamicOptionDisabledReasons.Empty();
	DialogueScrollUpRect = FBox2D();
	DialogueScrollDownRect = FBox2D();

	TArray<FDialogueChoice> Choices;
	if (CurrentDialogueNPC->DialogueSession && !CurrentDialogueNPC->DialogueSession->bIsEnded)
	{
		Choices = CurrentDialogueNPC->DialogueSession->GetAvailableChoices();
	}

	// Exit node fallback choice if no options are specified
	if (Choices.Num() == 0)
	{
		FDialogueChoice ExitChoice;
		ExitChoice.ChoiceText = FText::FromString(TEXT("【告辞离开】结束交涉并收起兵刃"));
		ExitChoice.bIsExit = true;
		Choices.Add(ExitChoice);
	}

	const int32 TotalChoices = Choices.Num();
	const int32 MaxVisible = FMath::Clamp(MaxVisibleDialogueChoices, 1, 4);
	const int32 MaxScrollOffset = FMath::Max(0, TotalChoices - MaxVisible);
	DialogueScrollOffset = FMath::Clamp(DialogueScrollOffset, 0, MaxScrollOffset);

	const bool bNeedScrollBar = (TotalChoices > MaxVisible);
	const float ScrollBarW = 20.0f;
	const float CardW = bNeedScrollBar ? (LeftColW - ScrollBarW - 8.0f) : LeftColW;
	const float CardH = 38.0f;
	const float CardGap = 5.0f;
	const float CardsStartY = SpeechBoxY + SpeechBoxH + 8.0f;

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
		const float CardX = LeftColX;
		const float CardY = CardsStartY + (SlotIdx * (CardH + CardGap));

		FBox2D CardBox(FVector2D(CardX, CardY), FVector2D(CardX + CardW, CardY + CardH));
		DynamicOptionRects.Add(CardBox);
		if (SlotIdx < 3)
		{
			OptionRects[SlotIdx] = CardBox;
		}

		FString DisabledReason;
		bool bCanChoose = true;
		if (CurrentDialogueNPC->DialogueSession && !CurrentDialogueNPC->DialogueSession->bIsEnded)
		{
			bCanChoose = CurrentDialogueNPC->DialogueSession->CanChooseOption(Choice, DisabledReason);
		}
		DynamicOptionEnabled.Add(bCanChoose);
		DynamicOptionDisabledReasons.Add(DisabledReason);

		const bool bHovered = (HoveredOptionIndex == (SlotIdx + 1)) && bCanChoose;
		FLinearColor CardBg = bHovered ? FLinearColor(0.09f, 0.22f, 0.38f, 0.95f) : FLinearColor(0.045f, 0.075f, 0.125f, 0.85f);
		FLinearColor CardBorder = bHovered ? FLinearColor(0.35f, 0.85f, 1.0f, 1.0f) : FLinearColor(0.2f, 0.35f, 0.55f, 0.6f);

		if (!bCanChoose)
		{
			CardBg = FLinearColor(0.03f, 0.04f, 0.06f, 0.65f);
			CardBorder = FLinearColor(0.2f, 0.22f, 0.28f, 0.5f);
		}

		DrawRect(CardBg, CardX, CardY, CardW, CardH);
		DrawLine(CardX, CardY, CardX + CardW, CardY, CardBorder, bHovered ? 2.0f : 1.0f);
		DrawLine(CardX, CardY + CardH, CardX + CardW, CardY + CardH, CardBorder, bHovered ? 2.0f : 1.0f);
		DrawLine(CardX, CardY, CardX, CardY + CardH, CardBorder, bHovered ? 2.0f : 1.0f);
		DrawLine(CardX + CardW, CardY, CardX + CardW, CardY + CardH, CardBorder, bHovered ? 2.0f : 1.0f);

		if (bHovered)
		{
			DrawRect(FLinearColor(0.3f, 0.85f, 1.0f), CardX, CardY, 5.0f, CardH);
		}

		// Hotkey badge [ 1 / 2 / 3 / 4 ] (基于当前可见槽位，方便直接按数字键触发)
		const float BadgeW = 28.0f;
		const float BadgeH = 22.0f;
		const float BadgeX = CardX + 8.0f;
		const float BadgeY = CardY + (CardH - BadgeH) * 0.5f;
		DrawRect(bCanChoose ? (bHovered ? FLinearColor(0.2f, 0.6f, 0.95f) : FLinearColor(0.12f, 0.18f, 0.28f)) : FLinearColor(0.08f, 0.09f, 0.12f), BadgeX, BadgeY, BadgeW, BadgeH);
		DrawText(FString::Printf(TEXT("[%d]"), SlotIdx + 1), bCanChoose ? (bHovered ? FLinearColor::White : FLinearColor(0.85f, 0.9f, 1.0f)) : FLinearColor(0.4f, 0.45f, 0.5f), BadgeX + 6.0f, BadgeY + 3.0f, nullptr, 0.8f);

		// Title Text
		FLinearColor TitleCol = bCanChoose ? (bHovered ? FLinearColor(1.0f, 0.9f, 0.4f) : FLinearColor::White) : FLinearColor(0.5f, 0.55f, 0.6f);
		DrawText(Choice.ChoiceText.ToString(), TitleCol, CardX + 44.0f, CardY + (CardH - 18.0f) * 0.5f, nullptr, 0.82f);

		// Category Pill / Status Badge on Right
		const float PillW = bCanChoose ? 92.0f : 175.0f;
		const float PillH = 20.0f;
		const float PillX = CardX + CardW - PillW - 8.0f;
		const float PillY = CardY + (CardH - PillH) * 0.5f;

		if (!bCanChoose)
		{
			DrawRect(FLinearColor(0.25f, 0.08f, 0.08f, 0.9f), PillX, PillY, PillW, PillH);
			DrawLine(PillX, PillY, PillX + PillW, PillY, FLinearColor(0.85f, 0.25f, 0.25f), 1.0f);
			DrawLine(PillX, PillY + PillH, PillX + PillW, PillY + PillH, FLinearColor(0.85f, 0.25f, 0.25f), 1.0f);
			DrawText(DisabledReason, FLinearColor(1.0f, 0.45f, 0.45f), PillX + 6.0f, PillY + 3.0f, nullptr, 0.70f);
		}
		else
		{
			FString TagStr = TEXT("常规交涉");
			FLinearColor TagCol = FLinearColor(0.2f, 0.8f, 1.0f);
			if (Choice.bIsExit)
			{
				TagStr = TEXT("离开");
				TagCol = FLinearColor(0.6f, 0.7f, 0.8f);
			}
			else if (Choice.Channel == EInteractionChannel::Channel2_AttributeCheck)
			{
				TagStr = TEXT("属性数值检定");
				TagCol = FLinearColor(1.0f, 0.7f, 0.25f);
			}
			else if (Choice.Channel == EInteractionChannel::Channel3_EvidenceLeverage)
			{
				TagStr = TEXT("三区段临界博弈");
				TagCol = FLinearColor(1.0f, 0.85f, 0.25f);
			}

			DrawRect(FLinearColor(0.08f, 0.12f, 0.2f, 0.9f), PillX, PillY, PillW, PillH);
			DrawLine(PillX, PillY, PillX + PillW, PillY, TagCol, 1.0f);
			DrawLine(PillX, PillY + PillH, PillX + PillW, PillY + PillH, TagCol, 1.0f);
			DrawText(TagStr, TagCol, PillX + 6.0f, PillY + 3.0f, nullptr, 0.70f);
		}
	}

	// 3.3 Scrollbar & Navigation Arrows
	if (bNeedScrollBar)
	{
		const float TrackX = LeftColX + CardW + 6.0f;
		const float TrackY = CardsStartY;
		const float TrackW = ScrollBarW;
		const float TrackTotalH = MaxVisible * CardH + (MaxVisible - 1) * CardGap;

		// Up Arrow Button (▲)
		const float ArrowH = 18.0f;
		const float UpY = TrackY;
		DialogueScrollUpRect = FBox2D(FVector2D(TrackX, UpY), FVector2D(TrackX + TrackW, UpY + ArrowH));
		const bool bUpHovered = DialogueScrollUpRect.IsInside(FVector2D(MouseX, MouseY));
		const bool bCanScrollUp = (DialogueScrollOffset > 0);
		DrawRect(bUpHovered ? FLinearColor(0.18f, 0.35f, 0.6f, 0.95f) : FLinearColor(0.06f, 0.10f, 0.18f, 0.85f), TrackX, UpY, TrackW, ArrowH);
		DrawLine(TrackX, UpY, TrackX + TrackW, UpY, FLinearColor(0.25f, 0.5f, 0.8f, 0.6f), 1.0f);
		DrawLine(TrackX, UpY + ArrowH, TrackX + TrackW, UpY + ArrowH, FLinearColor(0.25f, 0.5f, 0.8f, 0.6f), 1.0f);
		DrawText(TEXT("▲"), bCanScrollUp ? FLinearColor(0.6f, 0.9f, 1.0f) : FLinearColor(0.3f, 0.35f, 0.4f), TrackX + 4.0f, UpY + 2.0f, nullptr, 0.72f);

		// Down Arrow Button (▼)
		const float DownY = TrackY + TrackTotalH - ArrowH;
		DialogueScrollDownRect = FBox2D(FVector2D(TrackX, DownY), FVector2D(TrackX + TrackW, DownY + ArrowH));
		const bool bDownHovered = DialogueScrollDownRect.IsInside(FVector2D(MouseX, MouseY));
		const bool bCanScrollDown = (DialogueScrollOffset < MaxScrollOffset);
		DrawRect(bDownHovered ? FLinearColor(0.18f, 0.35f, 0.6f, 0.95f) : FLinearColor(0.06f, 0.10f, 0.18f, 0.85f), TrackX, DownY, TrackW, ArrowH);
		DrawLine(TrackX, DownY, TrackX + TrackW, DownY, FLinearColor(0.25f, 0.5f, 0.8f, 0.6f), 1.0f);
		DrawLine(TrackX, DownY + ArrowH, TrackX + TrackW, DownY + ArrowH, FLinearColor(0.25f, 0.5f, 0.8f, 0.6f), 1.0f);
		DrawText(TEXT("▼"), bCanScrollDown ? FLinearColor(0.6f, 0.9f, 1.0f) : FLinearColor(0.3f, 0.35f, 0.4f), TrackX + 4.0f, DownY + 2.0f, nullptr, 0.72f);

		// Middle Track & Draggable Thumb Indicator
		const float MidTrackY = UpY + ArrowH + 2.0f;
		const float MidTrackH = DownY - MidTrackY - 2.0f;
		if (MidTrackH > 10.0f)
		{
			DrawRect(FLinearColor(0.03f, 0.05f, 0.08f, 0.7f), TrackX, MidTrackY, TrackW, MidTrackH);

			const float ThumbH = FMath::Max(18.0f, (float)MaxVisible / (float)TotalChoices * MidTrackH);
			const float ThumbTravel = MidTrackH - ThumbH;
			const float ThumbOffsetRatio = MaxScrollOffset > 0 ? ((float)DialogueScrollOffset / (float)MaxScrollOffset) : 0.0f;
			const float ThumbY = MidTrackY + (ThumbOffsetRatio * ThumbTravel);

			DrawRect(FLinearColor(0.25f, 0.65f, 0.95f, 0.85f), TrackX + 2.0f, ThumbY, TrackW - 4.0f, ThumbH);
			DrawLine(TrackX + 2.0f, ThumbY, TrackX + TrackW - 2.0f, ThumbY, FLinearColor(0.6f, 0.9f, 1.0f), 1.0f);
		}
	}

	// ==============================================================
	// 4. Right Column: Transparent Negotiation Dashboard & Inventory (Width: 436px)
	// ==============================================================
	const float RightColX = LeftColX + LeftColW + 16.0f;
	const float RightColW = ModalW - LeftColW - 44.0f;
	const float DashY = ModalY + 40.0f;
	const float DashH = 264.0f;

	DrawRect(FLinearColor(0.015f, 0.025f, 0.045f, 0.95f), RightColX, DashY, RightColW, DashH);
	DrawLine(RightColX, DashY, RightColX + RightColW, DashY, FLinearColor(0.25f, 0.55f, 0.85f, 0.7f), 1.5f);
	DrawLine(RightColX, DashY + DashH, RightColX + RightColW, DashY + DashH, FLinearColor(0.25f, 0.55f, 0.85f, 0.7f), 1.5f);
	DrawLine(RightColX, DashY, RightColX, DashY + DashH, FLinearColor(0.25f, 0.55f, 0.85f, 0.7f), 1.5f);
	DrawLine(RightColX + RightColW, DashY, RightColX + RightColW, DashY + DashH, FLinearColor(0.25f, 0.55f, 0.85f, 0.7f), 1.5f);

	bool bGateCleared = (ActiveNode && (ActiveNode->NodeID == FName(TEXT("GateAlreadyOpen")) || ActiveNode->NodeID == FName(TEXT("PresentCandlestick")) || ActiveNode->NodeID == FName(TEXT("ThreatenSuccess"))));

	if (bGateCleared)
	{
		DrawText(TEXT("【哨卡通行许可生效中】"), FLinearColor(0.35f, 1.0f, 0.5f, 0.95f), RightColX + 12.0f, DashY + 12.0f, nullptr, 0.92f);
		DrawText(TEXT("✔ 守卫已核准通行信物或被施压屈服。"), FLinearColor(0.85f, 0.95f, 1.0f), RightColX + 12.0f, DashY + 38.0f, nullptr, 0.8f);
		DrawText(TEXT("✔ 北门大门已降下防线，北境荒原无阻碍通行。"), FLinearColor(0.85f, 0.95f, 1.0f), RightColX + 12.0f, DashY + 58.0f, nullptr, 0.8f);
		DrawText(TEXT("• 提示：您可以随时按 [Esc] 或点击 [✕ 关闭] 继续冒险。"), FLinearColor(0.55f, 0.85f, 1.0f), RightColX + 12.0f, DashY + 84.0f, nullptr, 0.78f);
	}
	else
	{
		DrawText(TEXT("【三区段透明博弈看板】 (防S/L确定性掷骰)"), FLinearColor(0.4f, 0.8f, 1.0f, 0.95f), RightColX + 12.0f, DashY + 8.0f, nullptr, 0.85f);

		// Key Inventory Item Snapshot
		FString HeldStr = TEXT("• 关键信物: 空 (可拾取地面短剑或烛台)");
		FLinearColor HeldColor(0.65f, 0.7f, 0.75f);
		UWorld* World = GetWorld();
		if (ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr)
		{
			if (GM->WorldState)
			{
				if (FItemStackContainer* Inv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
				{
					bool bHasCandle = false;
					bool bHasDagger = false;
					for (const FItemStack& S : Inv->Stacks)
					{
						if (S.ItemID == FName(TEXT("Item_Silver_Candlestick"))) { bHasCandle = true; }
						if (S.ItemID == FName(TEXT("Item_Bronze_Dagger"))) { bHasDagger = true; }
					}

					if (bHasCandle)
					{
						HeldStr = TEXT("• 关键信物: 【领主银质烛台】(致命把柄 -30 门槛)");
						HeldColor = FLinearColor(1.0f, 0.85f, 0.25f);
					}
					else if (bHasDagger)
					{
						HeldStr = TEXT("• 关键信物: 【古铜短剑】(自卫兵刃 +10 威慑)");
						HeldColor = FLinearColor(0.35f, 0.9f, 1.0f);
					}
				}
			}
		}
		DrawText(HeldStr, HeldColor, RightColX + 12.0f, DashY + 28.0f, nullptr, 0.78f);

		if (bHasNegotiationResult && LatestNegotiationResult.Channel == EInteractionChannel::Channel3_EvidenceLeverage)
		{
			// Visual Probability Progress Bar
			const float BarX = RightColX + 12.0f;
			const float BarY = DashY + 52.0f;
			const float BarW = 280.0f;
			const float BarH = 14.0f;
			const float FilledW = BarW * FMath::Clamp(LatestNegotiationResult.SuccessProbability, 0.0f, 1.0f);

			DrawRect(FLinearColor(0.08f, 0.10f, 0.15f), BarX, BarY, BarW, BarH);

			FLinearColor FillCol = FLinearColor(0.3f, 1.0f, 0.45f);
			if (LatestNegotiationResult.SuccessProbability < 0.4f)
			{
				FillCol = FLinearColor(1.0f, 0.3f, 0.3f);
			}
			else if (LatestNegotiationResult.SuccessProbability < 0.75f)
			{
				FillCol = FLinearColor(1.0f, 0.8f, 0.25f);
			}

			if (FilledW > 0.f)
			{
				DrawRect(FillCol, BarX, BarY, FilledW, BarH);
			}
			DrawLine(BarX, BarY, BarX + BarW, BarY, FLinearColor(0.3f, 0.6f, 0.9f), 1.0f);
			DrawLine(BarX, BarY + BarH, BarX + BarW, BarY + BarH, FLinearColor(0.3f, 0.6f, 0.9f), 1.0f);

			const FString ProbStr = FString::Printf(TEXT("胜率: %.0f%%"), LatestNegotiationResult.SuccessProbability * 100.0f);
			DrawText(ProbStr, FillCol, BarX + BarW + 10.0f, BarY + 1.0f, nullptr, 0.88f);

			const FString MathStr1 = FString::Printf(TEXT("门槛公式: T = 基础(60) + 特质(-10) - 把柄 = %d"), LatestNegotiationResult.FinalThreshold);
			const FString MathStr2 = FString::Printf(TEXT("差值判定: Δ = 玩家技能 - 门槛 = %+d"), LatestNegotiationResult.DeltaNorm);
			DrawText(MathStr1, FLinearColor(0.82f, 0.88f, 0.96f), RightColX + 12.0f, DashY + 74.0f, nullptr, 0.78f);
			DrawText(MathStr2, FLinearColor(0.82f, 0.88f, 0.96f), RightColX + 12.0f, DashY + 92.0f, nullptr, 0.78f);
		}
		else
		{
			DrawText(TEXT("• 动态博弈机制：综合基础门槛、NPC特质修正与递交信物加权。"),
				FLinearColor(0.7f, 0.8f, 0.9f), RightColX + 12.0f, DashY + 54.0f, nullptr, 0.75f);
			DrawText(TEXT("• 探索提示：拾取地面【领主银质烛台】递交，可直接触发绝对稳过区！"),
				FLinearColor(1.0f, 0.85f, 0.35f), RightColX + 12.0f, DashY + 74.0f, nullptr, 0.78f);
			DrawText(TEXT("• 增量原则：常规询问秒级放行；凭证出示直接触发节点跃迁并刷新对白。"),
				FLinearColor(0.6f, 0.72f, 0.85f), RightColX + 12.0f, DashY + 94.0f, nullptr, 0.75f);
		}
	}

	// 5. Footer Navigation Hint (With Scroll Tip, safely below option cards)
	DrawText(TEXT("• 点击卡片或按键 [1/2/3/4] 执行 | 滚轮翻页 [滚轮/▲▼] | 选择离开或点击右上角 [✕ 关闭] 恢复自由移动"),
		FLinearColor(0.45f, 0.75f, 1.0f, 0.9f), ModalX + 20.0f, ModalY + ModalH - 20.0f, nullptr, 0.75f);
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
	if (!CurrentPickpocketNPC || CurrentPickpocketNPC->IsDead()) return;

	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	if (!GM || !GM->WorldSimulation || !GM->WorldState) return;

	APlayerController* PC = GetOwningPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	if (!PlayerChar) return;

	const FName PocketID = CurrentPickpocketNPC->GetPocketContainerID();
	FItemStackContainer* PocketCont = GM->WorldState->Containers.Find(PocketID);
	if (!PocketCont || !PocketCont->Stacks.IsValidIndex(ItemIndex)) return;

	const FItemStack TargetStack = PocketCont->Stacks[ItemIndex];
	if (TargetStack.Count <= 0) return;

	// SPECIAL stats evaluation
	const int32 PlayerAGI = PlayerChar->SpecialStats ? PlayerChar->SpecialStats->Agility : 5;
	const int32 PlayerSleight = PlayerChar->SpecialStats ? PlayerChar->SpecialStats->GetSleight() : 15;
	const int32 TargetPER = CurrentPickpocketNPC->SpecialStats ? CurrentPickpocketNPC->SpecialStats->Perception : 5;
	const int32 TargetOBS = CurrentPickpocketNPC->SpecialStats ? CurrentPickpocketNPC->SpecialStats->GetObservation() : 10;
	const float ItemWeight = TargetStack.UnitWeight * TargetStack.Count;
	const int32 ItemValue = TargetStack.UnitValue * TargetStack.Count;

	const float SuccessChance = USpecialStatsComponent::EvaluatePickpocketSuccessChance(
		PlayerSleight, PlayerAGI, TargetPER, TargetOBS, ItemWeight, ItemValue
	);

	const float Roll = FMath::FRandRange(0.0f, 100.0f);
	const bool bSuccess = (Roll <= SuccessChance);

	const FString ItemName = FCWItemUtils::GetItemDisplayName(TargetStack.ItemID).ToString();

	if (bSuccess)
	{
		// 1. Move item from pocket to player inventory atomically
		bool bOk = GM->WorldSimulation->MoveItem(
			PocketID,
			FName(TEXT("Player_Inventory")),
			TargetStack.ItemID,
			TargetStack.Count,
			false,
			FName(TEXT("Player"))
		);

		if (bOk)
		{
			// 2. Award stealth experience
			if (PlayerChar->SpecialStats)
			{
				PlayerChar->SpecialStats->AddXP(25);
				if (FItemStackContainer* PlayerInv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
				{
					PlayerChar->SpecialStats->RecalculateCarryWeight(PlayerInv->Stacks);
				}
				PlayerChar->UpdateMovementConstraints();
			}

			ShowNotification(
				FString::Printf(TEXT("【顺手牵羊成功】神不知鬼不觉窃取 %s x%d！(成功率: %.0f%% | +25 潜行经验)"),
					*ItemName, TargetStack.Count, SuccessChance),
				FLinearColor(0.25f, 1.0f, 0.45f)
			);

			// Check if target pocket is emptied
			int32 RemainingCount = 0;
			for (const FItemStack& Stk : PocketCont->Stacks)
			{
				if (Stk.Count > 0) RemainingCount++;
			}
			if (RemainingCount == 0)
			{
				ShowNotification(TEXT("【搜扒一空】目标衣兜与随身口袋已空！"), FLinearColor(0.35f, 0.95f, 1.0f));
				ClosePickpocketing();
			}
		}
	}
	else
	{
		// FAILURE: Caught red-handed!
		ACWNPCCharacter* CaughtNPC = CurrentPickpocketNPC;
		ClosePickpocketing();

		// Force exit stealth
		PlayerChar->SetStealthMode(false);

		// Show notification
		ShowNotification(
			FString::Printf(TEXT("【扒窃失败 · 当场抓获】%s 察觉了你的偷窃企图！(悬赏 +100)"), *CaughtNPC->DisplayName.ToString()),
			FLinearColor(1.0f, 0.2f, 0.2f)
		);

		// Turn NPC towards player
		FVector Dir = PlayerChar->GetActorLocation() - CaughtNPC->GetActorLocation();
		Dir.Z = 0.0f;
		if (!Dir.IsNearlyZero())
		{
			CaughtNPC->SetActorRotation(Dir.Rotation());
		}

		// Accrue crime bounty in simulation
		GM->WorldSimulation->AddBounty(FName(TEXT("Player")), 100);
		GM->WorldSimulation->EmitEvent(
			FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Pickpocket"), false),
			FName(TEXT("Player")),
			CaughtNPC->NPCID
		);

		// Transition NPC to melee combat & rage emotion
		CaughtNPC->DispatchBehaviorPackage(ENPCBehaviorPackage::Combat_Melee);
		CaughtNPC->CombatTarget = PlayerChar;
		if (CaughtNPC->SpecialStats)
		{
			CaughtNPC->SpecialStats->Traits.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Emotion.Rage"), false));
		}

		// Broadcast alert to nearby town guards
		CaughtNPC->NotifyNearbyAlliesOfAttack(PlayerChar);
	}
}

void ACWHUD::DrawPickpocketingModal(float ScreenWidth, float ScreenHeight)
{
	if (!CurrentPickpocketNPC || CurrentPickpocketNPC->IsDead()) return;

	const float ModalW = 580.0f;
	const float ModalH = 460.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	// Backdrop shadow & body
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.80f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	DrawRect(FLinearColor(0.02f, 0.035f, 0.065f, 0.98f), ModalX, ModalY, ModalW, ModalH);

	// Borders (Stealth Slate-Indigo)
	const FLinearColor IndigoBorder(0.35f, 0.65f, 1.0f, 0.92f);
	DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, IndigoBorder, 2.0f);
	DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, IndigoBorder, 2.0f);
	DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, IndigoBorder, 2.0f);
	DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, IndigoBorder, 2.0f);

	// Header Banner
	const float HeaderH = 42.0f;
	DrawRect(FLinearColor(0.06f, 0.09f, 0.16f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, IndigoBorder, 1.5f);

	DrawText(FString::Printf(TEXT("【顺手牵羊 · 窃取目标: %s】"), *CurrentPickpocketNPC->DisplayName.ToString()),
		FLinearColor(1.0f, 0.88f, 0.35f), ModalX + 18.0f, ModalY + 11.0f, nullptr, 1.05f);

	// Close Button [✕ 放弃 (Esc)]
	const float CloseW = 100.0f;
	const float CloseH = 26.0f;
	const float CloseX = ModalX + ModalW - CloseW - 14.0f;
	const float CloseY = ModalY + 8.0f;
	PickpocketCloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FLinearColor CloseBgCol = bPickpocketCloseHovered ? FLinearColor(0.85f, 0.2f, 0.2f, 0.95f) : FLinearColor(0.15f, 0.22f, 0.32f, 0.85f);
	DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	DrawText(TEXT("✕ 放弃 [E/Esc]"), FLinearColor::White, CloseX + 8.0f, CloseY + 5.0f, nullptr, 0.75f);

	// Stats Comparison Subheader
	APlayerController* PC = GetOwningPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	const int32 PlayerAGI = PlayerChar && PlayerChar->SpecialStats ? PlayerChar->SpecialStats->Agility : 5;
	const int32 PlayerSleight = PlayerChar && PlayerChar->SpecialStats ? PlayerChar->SpecialStats->GetSleight() : 15;
	const int32 TargetPER = CurrentPickpocketNPC->SpecialStats ? CurrentPickpocketNPC->SpecialStats->Perception : 5;
	const int32 TargetOBS = CurrentPickpocketNPC->SpecialStats ? CurrentPickpocketNPC->SpecialStats->GetObservation() : 10;

	const float SubheaderY = ModalY + HeaderH + 4.0f;
	const float SubheaderH = 28.0f;
	DrawRect(FLinearColor(0.04f, 0.06f, 0.10f, 0.90f), ModalX + 16.0f, SubheaderY, ModalW - 32.0f, SubheaderH);

	const FString StatsSummary = FString::Printf(
		TEXT("◆ 盗者身手: 敏捷 %d / 巧手 %d   VS   目标警觉: 感知 %d / 观察 %d"),
		PlayerAGI, PlayerSleight, TargetPER, TargetOBS
	);
	DrawText(StatsSummary, FLinearColor(0.45f, 0.85f, 1.0f, 0.95f), ModalX + 26.0f, SubheaderY + 6.0f, nullptr, 0.80f);

	// Fetch Target Pocket Items
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	const FName PocketID = CurrentPickpocketNPC->GetPocketContainerID();
	FItemStackContainer* PocketCont = (GM && GM->WorldState) ? GM->WorldState->Containers.Find(PocketID) : nullptr;

	PickpocketStealButtonRects.Empty();
	PickpocketSuccessChances.Empty();

	float ItemY = SubheaderY + SubheaderH + 8.0f;
	int32 ValidStackCount = 0;

	if (PocketCont && PocketCont->Stacks.Num() > 0)
	{
		for (int32 i = 0; i < PocketCont->Stacks.Num(); ++i)
		{
			const FItemStack& Stack = PocketCont->Stacks[i];
			if (Stack.Count <= 0) continue;
			ValidStackCount++;

			const float RowH = 44.0f;
			const float RowX = ModalX + 16.0f;
			const float RowW = ModalW - 32.0f;

			const bool bItemHovered = (HoveredStealItemIndex == i);
			const FLinearColor RowBgCol = bItemHovered ? FLinearColor(0.12f, 0.16f, 0.25f, 0.95f) : FLinearColor(0.04f, 0.06f, 0.10f, 0.85f);
			DrawRect(RowBgCol, RowX, ItemY, RowW, RowH);

			if (bItemHovered)
			{
				DrawLine(RowX, ItemY, RowX + RowW, ItemY, IndigoBorder, 1.2f);
				DrawLine(RowX, ItemY + RowH, RowX + RowW, ItemY + RowH, IndigoBorder, 1.2f);
			}

			const FString ItemNameStr = FCWItemUtils::GetItemDisplayName(Stack.ItemID).ToString();

			const FString NameLabel = FString::Printf(TEXT("• %s   x%d"), *ItemNameStr, Stack.Count);
			DrawText(NameLabel, bItemHovered ? FLinearColor(1.0f, 0.95f, 0.5f) : FLinearColor::White, RowX + 12.0f, ItemY + 12.0f, nullptr, 0.88f);

			const float StackWeight = Stack.UnitWeight * Stack.Count;
			const int32 StackValue = Stack.UnitValue * Stack.Count;
			const float Chance = USpecialStatsComponent::EvaluatePickpocketSuccessChance(
				PlayerSleight, PlayerAGI, TargetPER, TargetOBS, StackWeight, StackValue
			);
			PickpocketSuccessChances.Add(Chance);

			const FString DetailLabel = FString::Printf(TEXT("%.1f kg  |  %d 金币"), StackWeight, static_cast<int32>(StackValue));
			DrawText(DetailLabel, FLinearColor(0.75f, 0.8f, 0.9f), RowX + 270.0f, ItemY + 13.0f, nullptr, 0.78f);

			// Chance Color
			FLinearColor ChanceCol = FLinearColor(0.3f, 0.95f, 0.4f);
			if (Chance < 50.0f) { ChanceCol = FLinearColor(1.0f, 0.35f, 0.35f); }
			else if (Chance < 75.0f) { ChanceCol = FLinearColor(1.0f, 0.85f, 0.25f); }

			// Steal Button [ 窃取 XX% ]
			const float StealBtnW = 100.0f;
			const float StealBtnH = 28.0f;
			const float StealBtnX = RowX + RowW - StealBtnW - 8.0f;
			const float StealBtnY = ItemY + 8.0f;

			PickpocketStealButtonRects.Add(FBox2D(FVector2D(StealBtnX, StealBtnY), FVector2D(StealBtnX + StealBtnW, StealBtnY + StealBtnH)));

			const FLinearColor StealBtnBg = bItemHovered ? FLinearColor(0.2f, 0.45f, 0.75f, 0.95f) : FLinearColor(0.12f, 0.20f, 0.32f, 0.85f);
			DrawRect(StealBtnBg, StealBtnX, StealBtnY, StealBtnW, StealBtnH);
			DrawLine(StealBtnX, StealBtnY, StealBtnX + StealBtnW, StealBtnY, ChanceCol, 1.2f);
			DrawLine(StealBtnX, StealBtnY + StealBtnH, StealBtnX + StealBtnW, StealBtnY + StealBtnH, ChanceCol, 1.2f);
			DrawLine(StealBtnX, StealBtnY, StealBtnX, StealBtnY + StealBtnH, ChanceCol, 1.2f);
			DrawLine(StealBtnX + StealBtnW, StealBtnY, StealBtnX + StealBtnW, StealBtnY + StealBtnH, ChanceCol, 1.2f);

			DrawText(FString::Printf(TEXT("窃取 (%.0f%%)"), Chance), ChanceCol, StealBtnX + 12.0f, StealBtnY + 6.0f, nullptr, 0.80f);

			ItemY += RowH + 6.0f;
		}
	}

	if (ValidStackCount == 0)
	{
		DrawText(TEXT("(目标衣物口袋已空，未发现任何可扒窃财物)"),
			FLinearColor(0.65f, 0.65f, 0.7f), ModalX + 24.0f, ItemY + 30.0f, nullptr, 0.88f);
	}

	// Bottom Risk Warning Banner
	const float WarningH = 46.0f;
	const float WarningY = ModalY + ModalH - WarningH - 10.0f;
	DrawRect(FLinearColor(0.08f, 0.03f, 0.03f, 0.92f), ModalX + 16.0f, WarningY, ModalW - 32.0f, WarningH);
	DrawLine(ModalX + 16.0f, WarningY, ModalX + ModalW - 16.0f, WarningY, FLinearColor(0.85f, 0.3f, 0.2f, 0.7f), 1.0f);

	DrawText(TEXT("! 风险警示: 若顺手牵羊失败被目标当场抓获，将立即追加 +100 悬赏金并引发现场近战追捕！"),
		FLinearColor(1.0f, 0.45f, 0.4f, 0.95f), ModalX + 24.0f, WarningY + 6.0f, nullptr, 0.75f);
	DrawText(TEXT("• 点击右侧 [窃取] 开始行窃 · 按 [Esc / E] 放弃退出"),
		FLinearColor(0.5f, 0.75f, 0.95f, 0.9f), ModalX + 24.0f, WarningY + 24.0f, nullptr, 0.75f);
}
