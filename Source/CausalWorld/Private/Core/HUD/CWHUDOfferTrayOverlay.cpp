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
#include "TimerManager.h"


// Step 2 筹码组合盘提交与活体双向扒窃/栽赃 (Steal / Plant) 模态绘制

#include "Core/HUD/CWHUDOfferTrayOverlay.h"

void UCWHUDOfferTrayOverlay::OpenPickpocketing(ACWHUD* HUD, ACWNPCCharacter* InNPC)
{
	if (!HUD) { return; }

	if (!InNPC || InNPC->IsDead()) return;
	HUD->CloseAllModalStates();
	HUD->bIsPickpocketActive = true;
	HUD->CurrentPickpocketNPC = InNPC;
	HUD->HoveredStealItemIndex = -1;
	HUD->bPickpocketCloseHovered = false;

	if (APlayerController* PC = HUD->GetOwningPlayerController())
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


void UCWHUDOfferTrayOverlay::ClosePickpocketing(ACWHUD* HUD)
{
	if (!HUD) { return; }

	HUD->bIsPickpocketActive = false;
	HUD->CurrentPickpocketNPC = nullptr;
	HUD->HoveredStealItemIndex = -1;
	HUD->bPickpocketCloseHovered = false;
	HUD->PickpocketStealButtonRects.Empty();
	HUD->PickpocketSuccessChances.Empty();

	HUD->LastUIClosedTime = FPlatformTime::Seconds();
	if (APlayerController* MyPC = HUD->GetOwningPlayerController())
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


void UCWHUDOfferTrayOverlay::StealItem(ACWHUD* HUD, int32 ItemIndex)
{
	if (!HUD) { return; }

	const FCWPickpocketAttemptResult Result = UCWInteractionFlowDispatcher::ExecutePickpocketAttempt(HUD->GetWorld(), HUD->CurrentPickpocketNPC, ItemIndex);
	if (!Result.bValidAttempt)
	{
		return;
	}

	if (Result.bShouldCloseModal)
	{
		HUD->ClosePickpocketing();
	}
	if (!Result.NotificationMsg.IsEmpty())
	{
		HUD->ShowNotification(Result.NotificationMsg, Result.NotificationColor);
	}
	if (!Result.SecondaryNotificationMsg.IsEmpty())
	{
		HUD->ShowNotification(Result.SecondaryNotificationMsg, Result.SecondaryNotificationColor);
	}
}


void UCWHUDOfferTrayOverlay::PlantItem(ACWHUD* HUD, int32 PlayerInvIndex)
{
	if (!HUD) { return; }

	const FCWPickpocketAttemptResult Result = UCWInteractionFlowDispatcher::ExecutePlantItemAttempt(HUD->GetWorld(), HUD->CurrentPickpocketNPC, PlayerInvIndex);
	if (!Result.bValidAttempt)
	{
		return;
	}
	if (Result.bShouldCloseModal)
	{
		HUD->ClosePickpocketing();
	}
	if (!Result.NotificationMsg.IsEmpty())
	{
		HUD->ShowNotification(Result.NotificationMsg, Result.NotificationColor);
	}
}


void UCWHUDOfferTrayOverlay::SubmitOfferTray(ACWHUD* HUD)
{
	if (!HUD) { return; }

	if (!HUD->bIsDialogueActive || !HUD->CurrentDialogueNPC || HUD->bOfferTrayAwaitingResponse)
	{
		return;
	}

	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	if (!GM || !GM->InteractionDispatcher)
	{
		return;
	}

	FCWSemanticQueryContext Ctx;
	Ctx.TargetNPCID = HUD->CurrentDialogueNPC->NPCID;
	Ctx.Intent = HUD->OfferTrayIntent;
	Ctx.SelectedChipIDs = HUD->OfferTraySelectedChips;
	Ctx.OptionalTargetID = HUD->OfferTrayOptionalTarget;

	HUD->bOfferTrayAwaitingResponse = true;
	if (HUD->CurrentDialogueNPC && HUD->CurrentDialogueNPC->DialogueSession)
	{
		static const TCHAR* IntentNames[6] = {
			TEXT("请求通行"), TEXT("交易妥协"), TEXT("劝说周旋"), TEXT("施压要挟"), TEXT("揭发指证"), TEXT("委托事务")
		};
		const int32 IntentIdx = FMath::Clamp(static_cast<int32>(Ctx.Intent), 0, 5);
		TArray<FString> ChipLabels;
		for (const FName& Chip : Ctx.SelectedChipIDs)
		{
			ChipLabels.Add(FCWItemUtils::GetItemDisplayName(Chip).ToString());
		}
		const FString PlayerClaim = ChipLabels.Num() > 0
			? FString::Printf(TEXT("【%s】出示了 %s"), IntentNames[IntentIdx], *FString::Join(ChipLabels, TEXT("、")))
			: FString::Printf(TEXT("【%s】直接提出交涉"), IntentNames[IntentIdx]);
		HUD->CurrentDialogueNPC->DialogueSession->AppendHistoryEntry(TEXT("你"), PlayerClaim, ECWEmotion::Calm, true);
	}
	TWeakObjectPtr<ACWHUD> WeakHUD(HUD);
	TWeakObjectPtr<ACWNPCCharacter> WeakTargetNPC(HUD->CurrentDialogueNPC);
	TWeakObjectPtr<UWorld> WeakWorld(World);
	GM->InteractionDispatcher->SubmitOfferTrayAsync(
		World,
		HUD->CurrentDialogueNPC,
		Ctx,
		[WeakHUD, WeakTargetNPC, WeakWorld](const FCWPostGateVerdict& Verdict, const FString& DialogueLine)
		{
			if (!WeakHUD.IsValid())
			{
				return;
			}
			WeakHUD->bOfferTrayAwaitingResponse = false;
			WeakHUD->LatestOfferTrayDialogue = DialogueLine;

			if (ACWNPCCharacter* TargetNPC = WeakTargetNPC.Get())
			{
				if (TargetNPC->DialogueSession)
				{
					TargetNPC->DialogueSession->AppendHistoryEntry(
						TargetNPC->DisplayName.IsEmpty() ? TEXT("对方") : TargetNPC->DisplayName.ToString(),
						DialogueLine,
						Verdict.FinalSlots.Emotion,
						false);
				}
				// 让 OfferTray 回执与 NPC 当场肢体语言联动
				if (Verdict.FinalSlots.Feedback == ECWFeedbackStance::F_ExposeLie ||
					Verdict.FinalSlots.Feedback == ECWFeedbackStance::F_DenyRule ||
					Verdict.FinalSlots.Emotion == ECWEmotion::Hostile)
				{
					TargetNPC->PlayGesture(FName(TEXT("Dismissing_Gesture")), 1.15f);
				}
				else if (Verdict.FinalSlots.Emotion == ECWEmotion::Fearful || Verdict.FinalSlots.Emotion == ECWEmotion::Panic)
				{
					TargetNPC->PlayGesture(FName(TEXT("Pain_Gesture")), 1.15f);
				}
				else if (Verdict.bAllowed && Verdict.bRequiresTwoBeat)
				{
					TargetNPC->PlayGesture(FName(TEXT("Pointing_Gesture")), 1.20f, true);
				}
				else if (Verdict.bAllowed)
				{
					TargetNPC->PlayGesture(FName(TEXT("Head_Nod_Yes")), 1.10f);
				}
				else
				{
					TargetNPC->PlayGesture(FName(TEXT("Talking")), 1.0f);
				}

				// Two-Beat 现场行动触发后：显示 Beat-1 飘字并在 1.1s 后自动退场全屏面板，让玩家直观看现场搜身/调离/交火演出
				if (Verdict.bAllowed && Verdict.bRequiresTwoBeat && WeakWorld.IsValid())
				{
					WeakHUD->ShowNotification(
						FString::Printf(TEXT("【%s】%s"), *TargetNPC->DisplayName.ToString(), *DialogueLine),
						FLinearColor(1.0f, 0.85f, 0.35f), 4.2f);
					FTimerHandle AutoCloseHandle;
					WeakWorld->GetTimerManager().SetTimer(
						AutoCloseHandle,
						[WeakHUD, WeakTargetNPC]()
						{
							if (WeakHUD.IsValid() && WeakHUD->bIsDialogueActive &&
								WeakTargetNPC.IsValid() && WeakHUD->CurrentDialogueNPC == WeakTargetNPC.Get())
							{
								WeakHUD->CloseDialogue();
							}
						},
						1.10f,
						false);
				}
			}

			if (!Verdict.bAllowed && !Verdict.InterceptReason.IsEmpty())
			{
				WeakHUD->ShowNotification(FString::Printf(TEXT("【交涉受阻】%s"), *Verdict.InterceptReason), FLinearColor(1.0f, 0.45f, 0.25f), 3.2f);
			}
		});
}


void UCWHUDOfferTrayOverlay::DrawPickpocketingModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	if (!HUD->CurrentPickpocketNPC || HUD->CurrentPickpocketNPC->IsDead()) return;

	const float ModalW = 640.0f;
	const float ModalH = 490.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	const FLinearColor GoldBorder(0.85f, 0.68f, 0.28f, 0.92f);
	const FLinearColor GoldTitle(1.0f, 0.88f, 0.42f, 1.0f);

	// Unified Obsidian Backdrop & Warm Gold Border
	HUD->DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.78f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.96f), ModalX, ModalY, ModalW, ModalH);

	HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);

	// Header Banner
	const float HeaderH = 46.0f;
	HUD->DrawRect(FLinearColor(0.045f, 0.062f, 0.095f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	HUD->DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, GoldBorder, 1.5f);

	HUD->DrawText(FString::Printf(TEXT("顺手牵羊 · %s"), *HUD->CurrentPickpocketNPC->DisplayName.ToString()),
		GoldTitle, ModalX + 20.0f, ModalY + 11.0f, nullptr, 1.18f);

	// Close Button [✕ 放弃 (Esc)]
	const float CloseW = 112.0f;
	const float CloseH = 28.0f;
	const float CloseX = ModalX + ModalW - CloseW - 14.0f;
	const float CloseY = ModalY + 9.0f;
	HUD->PickpocketCloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FLinearColor CloseBgCol = HUD->bPickpocketCloseHovered ? FLinearColor(0.75f, 0.18f, 0.18f, 0.95f) : FLinearColor(0.10f, 0.13f, 0.18f, 0.90f);
	HUD->DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	HUD->DrawText(TEXT("✕ 收手 [Esc]"), FLinearColor::White, CloseX + 12.0f, CloseY + 5.0f, nullptr, 0.90f);

	// Stats Comparison Subheader
	APlayerController* PC = HUD->GetOwningPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	const int32 PlayerAGI = PlayerChar && PlayerChar->SpecialStats ? PlayerChar->SpecialStats->Agility : 5;
	const int32 PlayerSleight = PlayerChar && PlayerChar->SpecialStats ? PlayerChar->SpecialStats->GetSleight() : 15;
	const int32 TargetPER = HUD->CurrentPickpocketNPC->SpecialStats ? HUD->CurrentPickpocketNPC->SpecialStats->Perception : 5;
	const int32 TargetOBS = HUD->CurrentPickpocketNPC->SpecialStats ? HUD->CurrentPickpocketNPC->SpecialStats->GetObservation() : 10;

	const float SubheaderY = ModalY + HeaderH + 8.0f;
	const float SubheaderH = 32.0f;
	HUD->DrawRect(FLinearColor(0.035f, 0.048f, 0.075f, 0.90f), ModalX + 18.0f, SubheaderY, ModalW - 36.0f, SubheaderH);

	const FString StatsSummary = FString::Printf(
		TEXT("敏捷 %d · 巧手 %d   对阵   感知 %d · 警觉 %d"),
		PlayerAGI, PlayerSleight, TargetPER, TargetOBS
	);
	HUD->DrawText(StatsSummary, FLinearColor(0.78f, 0.84f, 0.92f, 0.95f), ModalX + 28.0f, SubheaderY + 6.0f, nullptr, 0.94f);

	// Fetch Target Pocket Items
	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	const FName PocketID = HUD->CurrentPickpocketNPC->GetPocketContainerID();
	const FCWItemStackContainer* PocketCont = (GM && GM->WorldState) ? GM->WorldState->FindContainer(PocketID) : nullptr;

	HUD->PickpocketStealButtonRects.Empty();
	HUD->PickpocketSuccessChances.Empty();
	HUD->PickpocketPlantButtonRects.Empty();
	HUD->PickpocketPlantPlayerIndices.Empty();

	// 双向扒窃模式切换标签页：[顺手窃取] | [潜行栽赃]
	const float ModeTabY = SubheaderY + SubheaderH + 6.0f;
	const float ModeTabH = 26.0f;
	const float ModeTabW = (ModalW - 44.0f) * 0.5f;
	HUD->PickpocketStealTabRect = FBox2D(FVector2D(ModalX + 18.0f, ModeTabY), FVector2D(ModalX + 18.0f + ModeTabW, ModeTabY + ModeTabH));
	HUD->PickpocketPlantTabRect = FBox2D(FVector2D(ModalX + 26.0f + ModeTabW, ModeTabY), FVector2D(ModalX + 26.0f + ModeTabW * 2.0f, ModeTabY + ModeTabH));

	HUD->DrawRect(!HUD->bPickpocketPlantTab ? FLinearColor(0.58f, 0.42f, 0.14f, 0.95f) : FLinearColor(0.06f, 0.08f, 0.12f, 0.90f),
		ModalX + 18.0f, ModeTabY, ModeTabW, ModeTabH);
	HUD->DrawText(TEXT("口袋窃取 (Steal)"), !HUD->bPickpocketPlantTab ? GoldTitle : FLinearColor::White, ModalX + 95.0f, ModeTabY + 4.0f, nullptr, 0.90f);

	HUD->DrawRect(HUD->bPickpocketPlantTab ? FLinearColor(0.22f, 0.48f, 0.30f, 0.95f) : FLinearColor(0.06f, 0.08f, 0.12f, 0.90f),
		ModalX + 26.0f + ModeTabW, ModeTabY, ModeTabW, ModeTabH);
	HUD->DrawText(TEXT("潜行塞入/栽赃 (Plant)"), HUD->bPickpocketPlantTab ? FLinearColor(0.75f, 1.0f, 0.80f) : FLinearColor::White, ModalX + 82.0f + ModeTabW, ModeTabY + 4.0f, nullptr, 0.90f);

	float ItemY = ModeTabY + ModeTabH + 10.0f;
	int32 ValidStackCount = 0;

	if (HUD->bPickpocketPlantTab)
	{
		const FCWItemStackContainer* PlayerInv = (GM && GM->WorldState) ? GM->WorldState->FindContainer(FName(TEXT("Player_Inventory"))) : nullptr;
		if (PlayerInv)
		{
			for (int32 i = 0; i < PlayerInv->Stacks.Num(); ++i)
			{
				const FCWItemStack& Stack = PlayerInv->Stacks[i];
				if (Stack.Count <= 0 || !Stack.bCanPlant) continue;
				ValidStackCount++;

				const float RowH = 44.0f;
				const float RowX = ModalX + 18.0f;
				const float RowW = ModalW - 36.0f;
				HUD->DrawRect(FLinearColor(0.045f, 0.075f, 0.065f, 0.90f), RowX, ItemY, RowW, RowH);
				HUD->DrawText(FString::Printf(TEXT("%s  x%d"), *FCWItemUtils::GetItemDisplayName(Stack.ItemID).ToString(), Stack.Count),
					FLinearColor(0.85f, 1.0f, 0.88f), RowX + 14.0f, ItemY + 11.0f, nullptr, 1.00f);

				const float BtnW = 114.0f;
				const float BtnH = 28.0f;
				const float BtnX = RowX + RowW - BtnW - 10.0f;
				const float BtnY = ItemY + 8.0f;
				HUD->PickpocketPlantButtonRects.Add(FBox2D(FVector2D(BtnX, BtnY), FVector2D(BtnX + BtnW, BtnY + BtnH)));
				HUD->PickpocketPlantPlayerIndices.Add(i);
				HUD->DrawRect(FLinearColor(0.14f, 0.34f, 0.22f, 0.95f), BtnX, BtnY, BtnW, BtnH);
				HUD->DrawText(TEXT("暗中塞入"), FLinearColor(0.65f, 1.0f, 0.75f), BtnX + 22.0f, BtnY + 5.0f, nullptr, 0.90f);

				ItemY += RowH + 6.0f;
				if (ValidStackCount >= 5) break;
			}
		}
		if (ValidStackCount == 0)
		{
			HUD->DrawText(TEXT("背包内暂无可塞入他人兜里的密匣、文书等栽赃物品。"),
				FLinearColor(0.68f, 0.72f, 0.78f), ModalX + 24.0f, ItemY + 24.0f, nullptr, 0.96f);
		}
		ValidStackCount = 1; // 避免触发下方“空空如也”提示
	}
	else if (PocketCont && PocketCont->Stacks.Num() > 0)
	{
		for (int32 i = 0; i < PocketCont->Stacks.Num(); ++i)
		{
			const FCWItemStack& Stack = PocketCont->Stacks[i];
			if (Stack.Count <= 0) continue;
			ValidStackCount++;

			const float RowH = 48.0f;
			const float RowX = ModalX + 18.0f;
			const float RowW = ModalW - 36.0f;

			const bool bItemHovered = (HUD->HoveredStealItemIndex == i);
			const FLinearColor RowBgCol = bItemHovered ? FLinearColor(0.11f, 0.14f, 0.21f, 0.96f) : FLinearColor(0.045f, 0.060f, 0.090f, 0.88f);
			HUD->DrawRect(RowBgCol, RowX, ItemY, RowW, RowH);

			if (bItemHovered)
			{
				HUD->DrawLine(RowX, ItemY, RowX + RowW, ItemY, GoldTitle, 1.4f);
				HUD->DrawLine(RowX, ItemY + RowH, RowX + RowW, ItemY + RowH, GoldTitle, 1.4f);
			}

			const FString ItemNameStr = FCWItemUtils::GetItemDisplayName(Stack.ItemID).ToString();

			const FString NameLabel = FString::Printf(TEXT("%s  x%d"), *ItemNameStr, Stack.Count);
			HUD->DrawText(NameLabel, bItemHovered ? GoldTitle : FLinearColor::White, RowX + 14.0f, ItemY + 13.0f, nullptr, 1.02f);

			const float StackWeight = Stack.UnitWeight * Stack.Count;
			const int32 StackValue = Stack.UnitValue * Stack.Count;
			const float Chance = UCWSpecialStatsComponent::EvaluatePickpocketSuccessChance(
				PlayerSleight, PlayerAGI, TargetPER, TargetOBS, StackWeight, StackValue
			);
			HUD->PickpocketSuccessChances.Add(Chance);

			const FString DetailLabel = FString::Printf(TEXT("%.1f kg  ·  %d 金币"), StackWeight, static_cast<int32>(StackValue));
			HUD->DrawText(DetailLabel, FLinearColor(0.72f, 0.78f, 0.86f), RowX + 285.0f, ItemY + 14.0f, nullptr, 0.92f);

			FLinearColor ChanceCol = FLinearColor(0.35f, 0.92f, 0.52f);
			if (Chance < 50.0f) { ChanceCol = FLinearColor(0.95f, 0.35f, 0.35f); }
			else if (Chance < 75.0f) { ChanceCol = FLinearColor(1.0f, 0.82f, 0.25f); }

			const float StealBtnW = 114.0f;
			const float StealBtnH = 30.0f;
			const float StealBtnX = RowX + RowW - StealBtnW - 10.0f;
			const float StealBtnY = ItemY + 9.0f;

			HUD->PickpocketStealButtonRects.Add(FBox2D(FVector2D(StealBtnX, StealBtnY), FVector2D(StealBtnX + StealBtnW, StealBtnY + StealBtnH)));

			const FLinearColor StealBtnBg = bItemHovered ? FLinearColor(0.14f, 0.18f, 0.28f, 0.95f) : FLinearColor(0.08f, 0.10f, 0.16f, 0.90f);
			HUD->DrawRect(StealBtnBg, StealBtnX, StealBtnY, StealBtnW, StealBtnH);
			HUD->DrawLine(StealBtnX, StealBtnY, StealBtnX + StealBtnW, StealBtnY, ChanceCol, 1.2f);
			HUD->DrawLine(StealBtnX, StealBtnY + StealBtnH, StealBtnX + StealBtnW, StealBtnY + StealBtnH, ChanceCol, 1.2f);
			HUD->DrawLine(StealBtnX, StealBtnY, StealBtnX, StealBtnY + StealBtnH, ChanceCol, 1.2f);
			HUD->DrawLine(StealBtnX + StealBtnW, StealBtnY, StealBtnX + StealBtnW, StealBtnY + StealBtnH, ChanceCol, 1.2f);

			HUD->DrawText(FString::Printf(TEXT("窃取 %.0f%%"), Chance), ChanceCol, StealBtnX + 14.0f, StealBtnY + 6.0f, nullptr, 0.92f);

			ItemY += RowH + 6.0f;
		}
	}

	if (ValidStackCount == 0)
	{
		HUD->DrawText(TEXT("目标随身口袋空空如也。"),
			FLinearColor(0.68f, 0.72f, 0.78f), ModalX + 24.0f, ItemY + 30.0f, nullptr, 1.00f);
	}

	// Bottom Risk Warning Banner
	const float WarningH = 52.0f;
	const float WarningY = ModalY + ModalH - WarningH - 12.0f;
	HUD->DrawRect(FLinearColor(0.08f, 0.03f, 0.03f, 0.92f), ModalX + 18.0f, WarningY, ModalW - 36.0f, WarningH);
	HUD->DrawLine(ModalX + 18.0f, WarningY, ModalX + ModalW - 18.0f, WarningY, FLinearColor(0.85f, 0.30f, 0.25f, 0.75f), 1.0f);

	HUD->DrawText(TEXT("失手被抓获将立即触发守卫追捕并追加悬赏"),
		FLinearColor(1.0f, 0.50f, 0.45f, 0.95f), ModalX + 28.0f, WarningY + 7.0f, nullptr, 0.90f);
	const TCHAR* PickpocketFooter = HUD->bPickpocketPlantTab
		? TEXT("点击右侧 [暗中塞入] 将物证栽赃入目标口袋  ·  [Esc] 收手退出")
		: TEXT("点击右侧 [窃取] 下手  ·  [Esc] 收手退出");
	HUD->DrawText(PickpocketFooter,
		FLinearColor(0.68f, 0.74f, 0.82f, 0.95f), ModalX + 28.0f, WarningY + 28.0f, nullptr, 0.88f);
}
