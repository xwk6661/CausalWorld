// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/HUD/CWHUDLootingOverlay.h"
#include "Core/CWHUD.h"
#include "Character/CWCharacter.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWTargetingComponent.h"
#include "Core/CWLog.h"
#include "Inventory/CWItemActor.h"
#include "Character/CWNPCCharacter.h"
#include "AI/CWAIController.h"
#include "Interaction/CWInteractionComponent.h"
#include "Interaction/CWInteractableActor.h"
#include "Core/CWGameModeBase.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/Quest/CWPreemptiveFactTracker.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameplayTagContainer.h"
#include "UI/CWUIKitMap.h"
#include "UI/CWUITheme.h"

namespace
{
bool ResolveLootingTarget(ACWHUD* HUD, FName& OutContainerID, FString& OutHeaderTitle, FString& OutEmptyMsg, bool& bOutIsInteractable)
{
	if (!HUD)
	{
		return false;
	}
	if (HUD->CurrentLootingInteractable)
	{
		ACWInteractableActor* Target = HUD->CurrentLootingInteractable;
		OutContainerID = Target->InteractableID.IsNone() ? FName(TEXT("Container_AlleyChest")) : Target->InteractableID;
		const FString NameStr = Target->DisplayName.IsEmpty() ? OutContainerID.ToString() : Target->DisplayName.ToString();
		if (Target->InteractableType == ECWInteractableType::Corpse)
		{
			OutHeaderTitle = FString::Printf(TEXT("勘验搜刮 · %s"), *NameStr);
			OutEmptyMsg = TEXT("(遗体随身衣物与行囊已翻检一空)");
		}
		else
		{
			OutHeaderTitle = FString::Printf(TEXT("容器物品 · %s"), *NameStr);
			OutEmptyMsg = TEXT("(此箱内物品已全部取走)");
		}
		bOutIsInteractable = true;
		return true;
	}
	if (HUD->CurrentLootingNPC)
	{
		OutContainerID = FName(*FString::Printf(TEXT("Corpse_%s"), *HUD->CurrentLootingNPC->NPCID.ToString()));
		OutHeaderTitle = FString::Printf(TEXT("搜刮 · %s"), *HUD->CurrentLootingNPC->DisplayName.ToString());
		OutEmptyMsg = TEXT("(此尸体已被搜刮一空，未发现任何有价值的物品)");
		bOutIsInteractable = false;
		return true;
	}
	return false;
}
}

void UCWHUDLootingOverlay::OpenLooting(ACWHUD* HUD, ACWNPCCharacter* InNPC)
{
	if (!HUD || !InNPC) { return; }

	HUD->CloseAllModalStates();
	HUD->bIsLootingActive = true;
	HUD->CurrentLootingNPC = InNPC;
	HUD->HoveredLootItemIndex = -1;
	HUD->bLootTakeAllHovered = false;
	HUD->bLootCloseHovered = false;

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

void UCWHUDLootingOverlay::OpenInteractableLooting(ACWHUD* HUD, ACWInteractableActor* InInteractable)
{
	if (!HUD || !InInteractable) { return; }

	if (UWorld* World = HUD->GetWorld())
	{
		if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
		{
			if (GM->WorldSimulation)
			{
				InInteractable->EnsureContainerInitialized(GM->WorldSimulation);
			}
		}
	}

	HUD->CloseAllModalStates();
	HUD->bIsLootingActive = true;
	HUD->CurrentLootingInteractable = InInteractable;
	HUD->HoveredLootItemIndex = -1;
	HUD->bLootTakeAllHovered = false;
	HUD->bLootCloseHovered = false;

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


void UCWHUDLootingOverlay::CloseLooting(ACWHUD* HUD)
{
	if (!HUD) { return; }

	HUD->bIsLootingActive = false;
	HUD->CurrentLootingNPC = nullptr;
	HUD->CurrentLootingInteractable = nullptr;
	HUD->HoveredLootItemIndex = -1;
	HUD->bLootTakeAllHovered = false;
	HUD->bLootCloseHovered = false;
	HUD->LootItemButtonRects.Empty();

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

bool UCWHUDLootingOverlay::GetLootingTargetInfo(ACWHUD* HUD, FName& OutContainerID,
	FString& OutHeaderTitle, FString& OutEmptyMsg, bool& bOutIsInteractable)
{
	return ResolveLootingTarget(HUD, OutContainerID, OutHeaderTitle, OutEmptyMsg, bOutIsInteractable);
}


void UCWHUDLootingOverlay::LootItem(ACWHUD* HUD, int32 ItemIndex)
{
	if (!HUD) { return; }

	FName ContainerID;
	FString HeaderTitle;
	FString EmptyMsg;
	bool bIsInteractable = false;
	if (!ResolveLootingTarget(HUD, ContainerID, HeaderTitle, EmptyMsg, bIsInteractable))
	{
		return;
	}

	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	if (!GM || !GM->WorldSimulation || !GM->WorldState) return;

	const FCWItemStackContainer* CorpseCont = GM->WorldState->FindContainer(ContainerID);
	if (!CorpseCont || !CorpseCont->Stacks.IsValidIndex(ItemIndex)) return;

	FCWItemStack TargetStack = CorpseCont->Stacks[ItemIndex];
	if (TargetStack.Count <= 0) return;

	bool bOk = GM->WorldSimulation->MoveItem(
		ContainerID,
		FName(TEXT("Player_Inventory")),
		TargetStack.ItemID,
		TargetStack.Count,
		false,
		FName(TEXT("Player"))
	);

	if (bOk)
	{
		const FString ItemName = FCWItemUtils::GetItemDisplayName(TargetStack.ItemID).ToString();

		HUD->ShowNotification(FString::Printf(TEXT("【物品拾取】获得 %s x%d"), *ItemName, TargetStack.Count), FLinearColor(1.0f, 0.88f, 0.35f));

		if (APlayerController* PC = HUD->GetOwningPlayerController())
		{
			if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PC->GetPawn()))
			{
				if (PlayerChar->SpecialStats)
				{
					if (bIsInteractable && (TargetStack.bIsStolen ||
						(TargetStack.OriginalOwnerID != FName(TEXT("Player")) && TargetStack.OriginalOwnerID != FName(TEXT("Corpse_Messenger")))))
					{
						UCWPreemptiveFactTracker::CaptureTheftFact(GM->WorldSimulation, TargetStack.ItemID, TargetStack.OriginalOwnerID);
					}
					if (const FCWItemStackContainer* PlayerInv = GM->WorldState->FindContainer(FName(TEXT("Player_Inventory"))))
					{
						PlayerChar->SpecialStats->RecalculateCarryWeight(PlayerInv->Stacks);
					}
					PlayerChar->SpecialStats->OnSpecialStatsChanged.Broadcast();
				}
				PlayerChar->UpdateMovementConstraints();
			}
		}

		int32 RemainingCount = 0;
		for (const FCWItemStack& Stk : CorpseCont->Stacks)
		{
			if (Stk.Count > 0) RemainingCount++;
		}
		if (RemainingCount == 0)
		{
			if (bIsInteractable && HUD->CurrentLootingInteractable)
			{
				HUD->CurrentLootingInteractable->SyncOpenedStateFromContainer(GM->WorldState);
			}
			HUD->ShowNotification(bIsInteractable ? TEXT("【搜取完成】容器内物品已全部收入行囊！") : TEXT("【搜刮完成】尸体战利品已全部拾取！"), FLinearColor(0.3f, 1.0f, 0.45f));
			HUD->CloseLooting();
		}
	}
}


void UCWHUDLootingOverlay::LootAllItems(ACWHUD* HUD)
{
	if (!HUD) { return; }

	FName ContainerID;
	FString HeaderTitle;
	FString EmptyMsg;
	bool bIsInteractable = false;
	if (!ResolveLootingTarget(HUD, ContainerID, HeaderTitle, EmptyMsg, bIsInteractable))
	{
		return;
	}

	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	if (!GM || !GM->WorldSimulation || !GM->WorldState) return;

	const FCWItemStackContainer* CorpseCont = GM->WorldState->FindContainer(ContainerID);
	if (!CorpseCont) return;

	int32 TotalTaken = 0;
	TArray<FCWItemStack> StacksToMove = CorpseCont->Stacks;
	APlayerController* PC = HUD->GetOwningPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;

	for (const FCWItemStack& Stk : StacksToMove)
	{
		if (Stk.Count > 0)
		{
			bool bOk = GM->WorldSimulation->MoveItem(
				ContainerID,
				FName(TEXT("Player_Inventory")),
				Stk.ItemID,
				Stk.Count,
				false,
				FName(TEXT("Player"))
			);
			if (bOk)
			{
				TotalTaken++;
				if (bIsInteractable &&
					(Stk.bIsStolen || (Stk.OriginalOwnerID != FName(TEXT("Player")) && Stk.OriginalOwnerID != FName(TEXT("Corpse_Messenger")))))
				{
					UCWPreemptiveFactTracker::CaptureTheftFact(GM->WorldSimulation, Stk.ItemID, Stk.OriginalOwnerID);
				}
			}
		}
	}

	if (TotalTaken > 0)
	{
		HUD->ShowNotification(TEXT("【全部拾取】已将全部物品转移至随身行囊！"), FLinearColor(0.25f, 1.0f, 0.45f));

		if (PlayerChar)
		{
			if (PlayerChar->SpecialStats)
			{
				if (const FCWItemStackContainer* PlayerInv = GM->WorldState->FindContainer(FName(TEXT("Player_Inventory"))))
				{
					PlayerChar->SpecialStats->RecalculateCarryWeight(PlayerInv->Stacks);
				}
				PlayerChar->SpecialStats->OnSpecialStatsChanged.Broadcast();
			}
			PlayerChar->UpdateMovementConstraints();
		}
	}

	if (bIsInteractable && HUD->CurrentLootingInteractable)
	{
		HUD->CurrentLootingInteractable->SyncOpenedStateFromContainer(GM->WorldState);
	}

	HUD->CloseLooting();
}


void UCWHUDLootingOverlay::DrawLootingModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	FName ContainerID;
	FString HeaderTitle;
	FString EmptyMsg;
	bool bIsInteractable = false;
	if (!ResolveLootingTarget(HUD, ContainerID, HeaderTitle, EmptyMsg, bIsInteractable))
	{
		return;
	}

	const float ModalW = 660.0f;
	const float ModalH = 500.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	const FCWModalChromeLayout L = FCWModalChromeLayout::Build(ModalX, ModalY, ModalW, ModalH, 46.0f, 44.0f, 22.0f, 38.0f);

	// 1. 全屏暗角 + 统一金框主模态窗
	HUD->DrawRect(CWUITheme::ScreenScrim, 0.0f, 0.0f, ScreenWidth, ScreenHeight);
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_ModalGold"), ModalX, ModalY, ModalW, ModalH,
			CWUITheme::SpriteNormal, CWUITheme::ModalMaxCornerPx))
	{
		HUD->DrawRect(CWUITheme::FallbackPanelBg, ModalX, ModalY, ModalW, ModalH);
		HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, CWUITheme::GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, CWUITheme::GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, CWUITheme::GoldBorder, 2.0f);
		HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, CWUITheme::GoldBorder, 2.0f);
	}

	// 2. 顶栏横幅 + 标题 + 关闭按钮
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_HeaderBanner"), L.BannerX, L.BannerY, L.BannerW, L.BannerH,
			CWUITheme::SpriteNormal, 14.0f))
	{
		HUD->DrawRect(CWUITheme::FallbackCardBg, L.BannerX, L.BannerY, L.BannerW, L.BannerH);
		HUD->DrawLine(L.BannerX, L.BannerY + L.BannerH, L.BannerX + L.BannerW, L.BannerY + L.BannerH, CWUITheme::GoldBorder, 1.4f);
	}
	HUD->DrawText(HeaderTitle, CWUITheme::GoldTitle, L.HeaderLeftX, L.BannerY + 11.0f, nullptr, 1.12f);

	const float CloseW = 108.0f;
	const float CloseH = 28.0f;
	const float CloseX = L.HeaderRightX - CloseW;
	const float CloseY = L.BannerY + (L.BannerH - CloseH) * 0.5f;
	HUD->LootCloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FName CloseBtnAsset = HUD->bLootCloseHovered ? FName(TEXT("UI_Btn_DangerHover")) : FName(TEXT("UI_Btn_DangerNormal"));
	if (!HUD->DrawUIKitBrush(CloseBtnAsset, CloseX, CloseY, CloseW, CloseH,
			CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		const FLinearColor CloseBgCol = HUD->bLootCloseHovered ? CWUITheme::VitalDanger : CWUITheme::FallbackCardBg;
		HUD->DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	}
	HUD->DrawText(TEXT("✕ 关闭 [Esc]"), CWUITheme::TextPrimary, CloseX + 12.0f, CloseY + 5.0f, nullptr, 0.88f);

	// 3. 物品列表子容器
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_SubContainer"), L.ContentX, L.ContentY, L.ContentW, L.ContentH,
			CWUITheme::SpriteNormal, CWUITheme::CardMaxCornerPx))
	{
		HUD->DrawRect(CWUITheme::FallbackSubBg, L.ContentX, L.ContentY, L.ContentW, L.ContentH);
		HUD->DrawLine(L.ContentX, L.ContentY, L.ContentX + L.ContentW, L.ContentY, CWUITheme::GoldBorder, 1.0f);
	}

	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	const FCWItemStackContainer* CorpseCont = (GM && GM->WorldState) ? GM->WorldState->FindContainer(ContainerID) : nullptr;

	HUD->LootItemButtonRects.Empty();
	float ItemY = L.ContentY + 12.0f;
	const float MaxItemY = L.ContentY + L.ContentH - 12.0f;
	int32 ValidStackCount = 0;

	if (CorpseCont && CorpseCont->Stacks.Num() > 0)
	{
		for (int32 i = 0; i < CorpseCont->Stacks.Num(); ++i)
		{
			const FCWItemStack& Stack = CorpseCont->Stacks[i];
			if (Stack.Count <= 0) continue;
			const float RowH = 44.0f;
			if (ItemY + RowH > MaxItemY) { break; }
			ValidStackCount++;

			const float RowX = L.ContentX + 12.0f;
			const float RowW = L.ContentW - 24.0f;

			const bool bItemHovered = (HUD->HoveredLootItemIndex == i);
			if (!HUD->DrawUIKitBrush(TEXT("UI_Row_ListCard"), RowX, ItemY, RowW, RowH,
					bItemHovered ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, 12.0f))
			{
				HUD->DrawRect(bItemHovered ? CWUITheme::FallbackCardHover : CWUITheme::FallbackCardBg, RowX, ItemY, RowW, RowH);
				if (bItemHovered)
				{
					HUD->DrawLine(RowX, ItemY, RowX + RowW, ItemY, CWUITheme::GoldBorder, 1.2f);
					HUD->DrawLine(RowX, ItemY + RowH, RowX + RowW, ItemY + RowH, CWUITheme::GoldBorder, 1.2f);
				}
			}

			// 物品图标（28×28）
			const bool bHasIcon = HUD->DrawUIKitIconSize(CWUIKitMap::ItemIcon(Stack.ItemID), RowX + 12.0f, ItemY + 8.0f, 28.0f);
			const FString ItemNameStr = FCWItemUtils::GetItemDisplayName(Stack.ItemID).ToString();

			FString NameLabel = FString::Printf(TEXT("%s%s  x%d"), bHasIcon ? TEXT("") : TEXT("• "), *ItemNameStr, Stack.Count);
			if (Stack.bIsStolen)
			{
				NameLabel += TEXT("  [敏感/赃物]");
			}
			const FLinearColor NameCol = bItemHovered
				? CWUITheme::GoldTitle
				: (Stack.bIsStolen ? CWUITheme::VitalDanger : CWUITheme::TextPrimary);
			HUD->DrawText(NameLabel, NameCol, RowX + (bHasIcon ? 48.0f : 14.0f), ItemY + 12.0f, nullptr, 0.90f);

			const FString DetailLabel = FString::Printf(TEXT("%.1f kg  ·  %d 币"), Stack.UnitWeight * Stack.Count, Stack.UnitValue * Stack.Count);
			HUD->DrawText(DetailLabel, CWUITheme::TextSecondary, RowX + RowW - 210.0f, ItemY + 13.0f, nullptr, 0.80f);

			// Take Button [拾取]
			const float TakeBtnW = 74.0f;
			const float TakeBtnH = 28.0f;
			const float TakeBtnX = RowX + RowW - TakeBtnW - 10.0f;
			const float TakeBtnY = ItemY + 8.0f;

			HUD->LootItemButtonRects.Add(FBox2D(FVector2D(TakeBtnX, TakeBtnY), FVector2D(TakeBtnX + TakeBtnW, TakeBtnY + TakeBtnH)));

			const FName TakeAsset = bItemHovered ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_PrimaryNormal"));
			if (!HUD->DrawUIKitBrush(TakeAsset, TakeBtnX, TakeBtnY, TakeBtnW, TakeBtnH,
					CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
			{
				HUD->DrawRect(bItemHovered ? CWUITheme::GoldBorder : CWUITheme::FallbackCardHover, TakeBtnX, TakeBtnY, TakeBtnW, TakeBtnH);
			}
			HUD->DrawText(TEXT("拾取"), CWUITheme::TextPrimary, TakeBtnX + 20.0f, TakeBtnY + 6.0f, nullptr, 0.82f);

			ItemY += RowH + 6.0f;
		}
	}

	if (ValidStackCount == 0)
	{
		HUD->DrawText(EmptyMsg, CWUITheme::TextMuted, L.ContentX + 20.0f, ItemY + 24.0f, nullptr, 0.90f);
	}

	// 4. 底部操作栏（置于安全区净空内，不压底金边）
	const float TakeAllW = 166.0f;
	const float TakeAllH = 32.0f;
	const float TakeAllX = L.ContentX;
	const float TakeAllY = L.ContentY + L.ContentH + 8.0f;
	HUD->LootTakeAllButtonRect = FBox2D(FVector2D(TakeAllX, TakeAllY), FVector2D(TakeAllX + TakeAllW, TakeAllY + TakeAllH));

	const FName TakeAllAsset = HUD->bLootTakeAllHovered ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_ActionPositive"));
	if (!HUD->DrawUIKitBrush(TakeAllAsset, TakeAllX, TakeAllY, TakeAllW, TakeAllH,
			CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		HUD->DrawRect(HUD->bLootTakeAllHovered ? CWUITheme::GoldBorder : CWUITheme::FallbackCardHover, TakeAllX, TakeAllY, TakeAllW, TakeAllH);
	}
	HUD->DrawText(TEXT("[R] 全部拾取"), CWUITheme::TextPrimary, TakeAllX + 34.0f, TakeAllY + 7.0f, nullptr, 0.88f);

	HUD->DrawText(TEXT("点击 [拾取] 收入行囊  ·  [R] 全部拾取  ·  [E/Esc] 关闭"),
		CWUITheme::TextMuted, TakeAllX + TakeAllW + 18.0f, TakeAllY + 9.0f, nullptr, 0.80f);
}

// ============================================================================
// 活体双向顺手牵羊 / 潜行栽赃模态 (Steal / Plant)
// ============================================================================

void UCWHUDLootingOverlay::OpenPickpocketing(ACWHUD* HUD, ACWNPCCharacter* InNPC)
{
	if (!HUD || !InNPC || InNPC->IsDead()) { return; }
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

void UCWHUDLootingOverlay::ClosePickpocketing(ACWHUD* HUD)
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

void UCWHUDLootingOverlay::StealItem(ACWHUD* HUD, int32 ItemIndex)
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

void UCWHUDLootingOverlay::PlantItem(ACWHUD* HUD, int32 PlayerInvIndex)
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

void UCWHUDLootingOverlay::DrawPickpocketingModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD || !HUD->CurrentPickpocketNPC || HUD->CurrentPickpocketNPC->IsDead()) { return; }

	const float ModalW = 660.0f;
	const float ModalH = 520.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	const FCWModalChromeLayout L = FCWModalChromeLayout::Build(ModalX, ModalY, ModalW, ModalH, 46.0f, 58.0f, 22.0f, 38.0f);

	// 1. 全屏暗角 + 主模态框
	HUD->DrawRect(CWUITheme::ScreenScrim, 0.0f, 0.0f, ScreenWidth, ScreenHeight);
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_ModalGold"), ModalX, ModalY, ModalW, ModalH,
			CWUITheme::SpriteNormal, CWUITheme::ModalMaxCornerPx))
	{
		HUD->DrawRect(CWUITheme::FallbackPanelBg, ModalX, ModalY, ModalW, ModalH);
		HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, CWUITheme::GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, CWUITheme::GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, CWUITheme::GoldBorder, 2.0f);
		HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, CWUITheme::GoldBorder, 2.0f);
	}

	// 2. 顶栏横幅 + 标题 + 收手按钮
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_HeaderBanner"), L.BannerX, L.BannerY, L.BannerW, L.BannerH,
			CWUITheme::SpriteNormal, 14.0f))
	{
		HUD->DrawRect(CWUITheme::FallbackCardBg, L.BannerX, L.BannerY, L.BannerW, L.BannerH);
		HUD->DrawLine(L.BannerX, L.BannerY + L.BannerH, L.BannerX + L.BannerW, L.BannerY + L.BannerH, CWUITheme::GoldBorder, 1.4f);
	}
	HUD->DrawText(FString::Printf(TEXT("顺手牵羊 · %s"), *HUD->CurrentPickpocketNPC->DisplayName.ToString()),
		CWUITheme::GoldTitle, L.HeaderLeftX, L.BannerY + 11.0f, nullptr, 1.12f);

	const float CloseW = 112.0f;
	const float CloseH = 28.0f;
	const float CloseX = L.HeaderRightX - CloseW;
	const float CloseY = L.BannerY + (L.BannerH - CloseH) * 0.5f;
	HUD->PickpocketCloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FName CloseAsset = HUD->bPickpocketCloseHovered ? FName(TEXT("UI_Btn_DangerHover")) : FName(TEXT("UI_Btn_DangerNormal"));
	if (!HUD->DrawUIKitBrush(CloseAsset, CloseX, CloseY, CloseW, CloseH,
			CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		HUD->DrawRect(HUD->bPickpocketCloseHovered ? CWUITheme::VitalDanger : CWUITheme::FallbackCardBg, CloseX, CloseY, CloseW, CloseH);
	}
	HUD->DrawText(TEXT("✕ 收手 [Esc]"), CWUITheme::TextPrimary, CloseX + 12.0f, CloseY + 5.0f, nullptr, 0.88f);

	APlayerController* PC = HUD->GetOwningPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	const int32 PlayerAGI = PlayerChar && PlayerChar->SpecialStats ? PlayerChar->SpecialStats->Agility : 5;
	const int32 PlayerSleight = PlayerChar && PlayerChar->SpecialStats ? PlayerChar->SpecialStats->GetSleight() : 15;
	const int32 TargetPER = HUD->CurrentPickpocketNPC->SpecialStats ? HUD->CurrentPickpocketNPC->SpecialStats->Perception : 5;
	const int32 TargetOBS = HUD->CurrentPickpocketNPC->SpecialStats ? HUD->CurrentPickpocketNPC->SpecialStats->GetObservation() : 10;

	// 3. 数值对抗条
	const float SubheaderY = L.ContentY;
	const float SubheaderH = 30.0f;
	if (!HUD->DrawUIKitBrush(TEXT("UI_Box_InfoCyan"), L.ContentX, SubheaderY, L.ContentW, SubheaderH,
			CWUITheme::SpriteNormal, 12.0f))
	{
		HUD->DrawRect(CWUITheme::FallbackCardBg, L.ContentX, SubheaderY, L.ContentW, SubheaderH);
	}
	HUD->DrawText(FString::Printf(TEXT("敏捷 %d · 巧手 %d   对阵   感知 %d · 警觉 %d"), PlayerAGI, PlayerSleight, TargetPER, TargetOBS),
		CWUITheme::TextSecondary, L.ContentX + 16.0f, SubheaderY + 6.0f, nullptr, 0.90f);

	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	const FName PocketID = HUD->CurrentPickpocketNPC->GetPocketContainerID();
	const FCWItemStackContainer* PocketCont = (GM && GM->WorldState) ? GM->WorldState->FindContainer(PocketID) : nullptr;

	HUD->PickpocketStealButtonRects.Empty();
	HUD->PickpocketSuccessChances.Empty();
	HUD->PickpocketPlantButtonRects.Empty();
	HUD->PickpocketPlantPlayerIndices.Empty();

	// 4. 模式切换页签
	const float ModeTabY = SubheaderY + SubheaderH + 8.0f;
	const float ModeTabH = 28.0f;
	const float ModeTabW = (L.ContentW - 10.0f) * 0.5f;
	HUD->PickpocketStealTabRect = FBox2D(FVector2D(L.ContentX, ModeTabY), FVector2D(L.ContentX + ModeTabW, ModeTabY + ModeTabH));
	HUD->PickpocketPlantTabRect = FBox2D(FVector2D(L.ContentX + ModeTabW + 10.0f, ModeTabY), FVector2D(L.ContentX + L.ContentW, ModeTabY + ModeTabH));

	if (!HUD->DrawUIKitBrush(!HUD->bPickpocketPlantTab ? TEXT("UI_Tab_NavActive") : TEXT("UI_Tab_NavInactive"),
			L.ContentX, ModeTabY, ModeTabW, ModeTabH, CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		HUD->DrawRect(!HUD->bPickpocketPlantTab ? CWUITheme::GoldBorder : CWUITheme::FallbackCardBg, L.ContentX, ModeTabY, ModeTabW, ModeTabH);
	}
	HUD->DrawText(TEXT("口袋窃取 (Steal)"), !HUD->bPickpocketPlantTab ? CWUITheme::GoldTitle : CWUITheme::TextSecondary,
		L.ContentX + 86.0f, ModeTabY + 5.0f, nullptr, 0.88f);

	if (!HUD->DrawUIKitBrush(HUD->bPickpocketPlantTab ? TEXT("UI_Tab_NavActive") : TEXT("UI_Tab_NavInactive"),
			L.ContentX + ModeTabW + 10.0f, ModeTabY, ModeTabW, ModeTabH, CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		HUD->DrawRect(HUD->bPickpocketPlantTab ? CWUITheme::VitalAP : CWUITheme::FallbackCardBg,
			L.ContentX + ModeTabW + 10.0f, ModeTabY, ModeTabW, ModeTabH);
	}
	HUD->DrawText(TEXT("潜行塞入 / 栽赃 (Plant)"), HUD->bPickpocketPlantTab ? CWUITheme::GoldTitle : CWUITheme::TextSecondary,
		L.ContentX + ModeTabW + 70.0f, ModeTabY + 5.0f, nullptr, 0.88f);

	// 5. 口袋物品列表容器
	const float ListY = ModeTabY + ModeTabH + 8.0f;
	const float ListH = FMath::Max(100.0f, (L.ContentY + L.ContentH) - ListY);
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_SubContainer"), L.ContentX, ListY, L.ContentW, ListH,
			CWUITheme::SpriteNormal, CWUITheme::CardMaxCornerPx))
	{
		HUD->DrawRect(CWUITheme::FallbackSubBg, L.ContentX, ListY, L.ContentW, ListH);
	}

	float ItemY = ListY + 10.0f;
	const float MaxItemY = ListY + ListH - 10.0f;
	int32 ValidStackCount = 0;

	if (HUD->bPickpocketPlantTab)
	{
		const FCWItemStackContainer* PlayerInv = (GM && GM->WorldState) ? GM->WorldState->FindContainer(FName(TEXT("Player_Inventory"))) : nullptr;
		if (PlayerInv)
		{
			for (int32 i = 0; i < PlayerInv->Stacks.Num(); ++i)
			{
				const FCWItemStack& Stack = PlayerInv->Stacks[i];
				if (Stack.Count <= 0 || !Stack.bCanPlant) { continue; }
				const float RowH = 44.0f;
				if (ItemY + RowH > MaxItemY) { break; }
				ValidStackCount++;

				const float RowX = L.ContentX + 10.0f;
				const float RowW = L.ContentW - 20.0f;
				if (!HUD->DrawUIKitBrush(TEXT("UI_Row_ListCard"), RowX, ItemY, RowW, RowH,
						CWUITheme::SpriteNormal, 12.0f))
				{
					HUD->DrawRect(CWUITheme::FallbackCardBg, RowX, ItemY, RowW, RowH);
				}

				const bool bHasIcon = HUD->DrawUIKitIconSize(CWUIKitMap::ItemIcon(Stack.ItemID), RowX + 12.0f, ItemY + 8.0f, 28.0f);
				HUD->DrawText(FString::Printf(TEXT("%s  x%d"), *FCWItemUtils::GetItemDisplayName(Stack.ItemID).ToString(), Stack.Count),
					CWUITheme::TextPrimary, RowX + (bHasIcon ? 48.0f : 14.0f), ItemY + 11.0f, nullptr, 0.96f);

				const float BtnW = 114.0f;
				const float BtnH = 28.0f;
				const float BtnX = RowX + RowW - BtnW - 10.0f;
				const float BtnY = ItemY + 8.0f;
				HUD->PickpocketPlantButtonRects.Add(FBox2D(FVector2D(BtnX, BtnY), FVector2D(BtnX + BtnW, BtnY + BtnH)));
				HUD->PickpocketPlantPlayerIndices.Add(i);
				if (!HUD->DrawUIKitBrush(TEXT("UI_Btn_ActionPositive"), BtnX, BtnY, BtnW, BtnH,
						CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
				{
					HUD->DrawRect(CWUITheme::VitalAP, BtnX, BtnY, BtnW, BtnH);
				}
				HUD->DrawText(TEXT("暗中塞入"), CWUITheme::TextPrimary, BtnX + 24.0f, BtnY + 5.0f, nullptr, 0.88f);

				ItemY += RowH + 6.0f;
				if (ValidStackCount >= 5) { break; }
			}
		}
		if (ValidStackCount == 0)
		{
			HUD->DrawText(TEXT("背包内暂无可塞入他人兜里的密匣、文书等栽赃物品。"),
				CWUITheme::TextMuted, L.ContentX + 18.0f, ItemY + 20.0f, nullptr, 0.92f);
		}
		ValidStackCount = 1;
	}
	else if (PocketCont && PocketCont->Stacks.Num() > 0)
	{
		for (int32 i = 0; i < PocketCont->Stacks.Num(); ++i)
		{
			const FCWItemStack& Stack = PocketCont->Stacks[i];
			if (Stack.Count <= 0) { continue; }
			const float RowH = 46.0f;
			if (ItemY + RowH > MaxItemY) { break; }
			ValidStackCount++;

			const float RowX = L.ContentX + 10.0f;
			const float RowW = L.ContentW - 20.0f;

			const bool bItemHovered = (HUD->HoveredStealItemIndex == i);
			if (!HUD->DrawUIKitBrush(TEXT("UI_Row_ListCard"), RowX, ItemY, RowW, RowH,
					bItemHovered ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, 12.0f))
			{
				HUD->DrawRect(bItemHovered ? CWUITheme::FallbackCardHover : CWUITheme::FallbackCardBg, RowX, ItemY, RowW, RowH);
			}

			const bool bHasIcon = HUD->DrawUIKitIconSize(CWUIKitMap::ItemIcon(Stack.ItemID), RowX + 12.0f, ItemY + 9.0f, 28.0f);
			const FString ItemNameStr = FCWItemUtils::GetItemDisplayName(Stack.ItemID).ToString();
			HUD->DrawText(FString::Printf(TEXT("%s  x%d"), *ItemNameStr, Stack.Count),
				bItemHovered ? CWUITheme::GoldTitle : CWUITheme::TextPrimary, RowX + (bHasIcon ? 48.0f : 14.0f), ItemY + 12.0f, nullptr, 0.96f);

			const float StackWeight = Stack.UnitWeight * Stack.Count;
			const int32 StackValue = Stack.UnitValue * Stack.Count;
			const float Chance = UCWSpecialStatsComponent::EvaluatePickpocketSuccessChance(
				PlayerSleight, PlayerAGI, TargetPER, TargetOBS, StackWeight, StackValue);
			HUD->PickpocketSuccessChances.Add(Chance);

			HUD->DrawText(FString::Printf(TEXT("%.1f kg  ·  %d 币"), StackWeight, StackValue),
				CWUITheme::TextSecondary, RowX + RowW - 246.0f, ItemY + 13.0f, nullptr, 0.86f);

			FLinearColor ChanceCol = CWUITheme::VitalAP;
			if (Chance < 50.0f) { ChanceCol = CWUITheme::VitalDanger; }
			else if (Chance < 75.0f) { ChanceCol = CWUITheme::GoldTitle; }

			const float StealBtnW = 114.0f;
			const float StealBtnH = 30.0f;
			const float StealBtnX = RowX + RowW - StealBtnW - 10.0f;
			const float StealBtnY = ItemY + 8.0f;
			HUD->PickpocketStealButtonRects.Add(FBox2D(FVector2D(StealBtnX, StealBtnY), FVector2D(StealBtnX + StealBtnW, StealBtnY + StealBtnH)));

			const FName StealAsset = bItemHovered ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_PrimaryNormal"));
			if (!HUD->DrawUIKitBrush(StealAsset, StealBtnX, StealBtnY, StealBtnW, StealBtnH,
					CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
			{
				HUD->DrawRect(bItemHovered ? CWUITheme::FallbackCardHover : CWUITheme::FallbackCardBg, StealBtnX, StealBtnY, StealBtnW, StealBtnH);
			}
			HUD->DrawText(FString::Printf(TEXT("窃取 %.0f%%"), Chance), ChanceCol, StealBtnX + 16.0f, StealBtnY + 6.0f, nullptr, 0.88f);

			ItemY += RowH + 6.0f;
		}
	}

	if (ValidStackCount == 0)
	{
		HUD->DrawText(TEXT("目标随身口袋空空如也。"),
			CWUITheme::TextMuted, L.ContentX + 18.0f, ItemY + 24.0f, nullptr, 0.94f);
	}

	// 6. 底部风险警示区（安全区净空内，不压底金边）
	const float WarningH = 50.0f;
	const float WarningY = L.ContentY + L.ContentH + 8.0f;
	if (!HUD->DrawUIKitBrush(TEXT("UI_Box_AlertRed"), L.ContentX, WarningY, L.ContentW, WarningH,
			CWUITheme::SpriteNormal, 12.0f))
	{
		HUD->DrawRect(FLinearColor(0.08f, 0.03f, 0.03f, 0.92f), L.ContentX, WarningY, L.ContentW, WarningH);
		HUD->DrawLine(L.ContentX, WarningY, L.ContentX + L.ContentW, WarningY, CWUITheme::VitalDanger, 1.0f);
	}
	HUD->DrawText(TEXT("失手被抓获将立即触发守卫追捕并追加悬赏"),
		CWUITheme::VitalDanger, L.ContentX + 16.0f, WarningY + 7.0f, nullptr, 0.88f);
	const TCHAR* PickpocketFooter = HUD->bPickpocketPlantTab
		? TEXT("点击右侧 [暗中塞入] 将物证栽赃入目标口袋  ·  [Esc] 收手退出")
		: TEXT("点击右侧 [窃取] 下手  ·  [Esc] 收手退出");
	HUD->DrawText(PickpocketFooter,
		CWUITheme::TextSecondary, L.ContentX + 16.0f, WarningY + 27.0f, nullptr, 0.84f);
}
