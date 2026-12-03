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
						UCWPreemptiveFactTracker::CaptureTheftFact(PlayerChar->SpecialStats, TargetStack.ItemID, TargetStack.OriginalOwnerID);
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
				if (bIsInteractable && PlayerChar && PlayerChar->SpecialStats &&
					(Stk.bIsStolen || (Stk.OriginalOwnerID != FName(TEXT("Player")) && Stk.OriginalOwnerID != FName(TEXT("Corpse_Messenger")))))
				{
					UCWPreemptiveFactTracker::CaptureTheftFact(PlayerChar->SpecialStats, Stk.ItemID, Stk.OriginalOwnerID);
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

	const float ModalW = 640.0f;
	const float ModalH = 480.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	// Backdrop shadow & body (Unified Obsidian + Warm Gold)
	HUD->DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.78f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.96f), ModalX, ModalY, ModalW, ModalH);

	const FLinearColor GoldBorder(0.85f, 0.68f, 0.28f, 0.92f);
	const FLinearColor GoldTitle(1.0f, 0.88f, 0.42f, 1.0f);
	HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);

	// Header Banner
	const float HeaderH = 46.0f;
	HUD->DrawRect(FLinearColor(0.045f, 0.062f, 0.095f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	HUD->DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, GoldBorder, 1.5f);

	HUD->DrawText(HeaderTitle, GoldTitle, ModalX + 20.0f, ModalY + 11.0f, nullptr, 1.18f);

	// Close Button [✕ 关闭]
	const float CloseW = 104.0f;
	const float CloseH = 28.0f;
	const float CloseX = ModalX + ModalW - CloseW - 14.0f;
	const float CloseY = ModalY + 9.0f;
	HUD->LootCloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FLinearColor CloseBgCol = HUD->bLootCloseHovered ? FLinearColor(0.75f, 0.18f, 0.18f, 0.95f) : FLinearColor(0.10f, 0.13f, 0.18f, 0.90f);
	HUD->DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	HUD->DrawText(TEXT("✕ 关闭 [Esc]"), FLinearColor::White, CloseX + 12.0f, CloseY + 5.0f, nullptr, 0.90f);

	// Fetch Container Items
	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	const FCWItemStackContainer* CorpseCont = (GM && GM->WorldState) ? GM->WorldState->FindContainer(ContainerID) : nullptr;

	HUD->LootItemButtonRects.Empty();
	float ItemY = ModalY + 58.0f;
	int32 ValidStackCount = 0;

	if (CorpseCont && CorpseCont->Stacks.Num() > 0)
	{
		for (int32 i = 0; i < CorpseCont->Stacks.Num(); ++i)
		{
			const FCWItemStack& Stack = CorpseCont->Stacks[i];
			if (Stack.Count <= 0) continue;
			ValidStackCount++;

			const float RowH = 42.0f;
			const float RowX = ModalX + 16.0f;
			const float RowW = ModalW - 32.0f;

			const bool bItemHovered = (HUD->HoveredLootItemIndex == i);
			const FLinearColor RowBgCol = bItemHovered ? FLinearColor(0.18f, 0.15f, 0.06f, 0.95f) : FLinearColor(0.04f, 0.06f, 0.10f, 0.85f);
			HUD->DrawRect(RowBgCol, RowX, ItemY, RowW, RowH);

			if (bItemHovered)
			{
				HUD->DrawLine(RowX, ItemY, RowX + RowW, ItemY, GoldBorder, 1.2f);
				HUD->DrawLine(RowX, ItemY + RowH, RowX + RowW, ItemY + RowH, GoldBorder, 1.2f);
			}

			const FString ItemNameStr = FCWItemUtils::GetItemDisplayName(Stack.ItemID).ToString();

			FString NameLabel = FString::Printf(TEXT("• %s   x%d"), *ItemNameStr, Stack.Count);
			if (Stack.bIsStolen)
			{
				NameLabel += TEXT("  [敏感/赃物]");
			}
			const FLinearColor NameCol = bItemHovered
				? FLinearColor(1.0f, 0.95f, 0.5f)
				: (Stack.bIsStolen ? FLinearColor(1.0f, 0.62f, 0.45f) : FLinearColor::White);
			HUD->DrawText(NameLabel, NameCol, RowX + 12.0f, ItemY + 11.0f, nullptr, 0.90f);

			const FString DetailLabel = FString::Printf(TEXT("%.1f kg  |  %d 币"), Stack.UnitWeight * Stack.Count, Stack.UnitValue * Stack.Count);
			HUD->DrawText(DetailLabel, FLinearColor(0.8f, 0.85f, 0.95f), RowX + 350.0f, ItemY + 12.0f, nullptr, 0.80f);

			// Take Button [拾取]
			const float TakeBtnW = 68.0f;
			const float TakeBtnH = 26.0f;
			const float TakeBtnX = RowX + RowW - TakeBtnW - 8.0f;
			const float TakeBtnY = ItemY + 8.0f;

			HUD->LootItemButtonRects.Add(FBox2D(FVector2D(TakeBtnX, TakeBtnY), FVector2D(TakeBtnX + TakeBtnW, TakeBtnY + TakeBtnH)));

			const FLinearColor TakeBtnBgCol = bItemHovered ? FLinearColor(0.85f, 0.68f, 0.18f, 0.95f) : FLinearColor(0.18f, 0.28f, 0.42f, 0.85f);
			HUD->DrawRect(TakeBtnBgCol, TakeBtnX, TakeBtnY, TakeBtnW, TakeBtnH);
			HUD->DrawLine(TakeBtnX, TakeBtnY, TakeBtnX + TakeBtnW, TakeBtnY, GoldBorder, 1.0f);
			HUD->DrawLine(TakeBtnX, TakeBtnY + TakeBtnH, TakeBtnX + TakeBtnW, TakeBtnY + TakeBtnH, GoldBorder, 1.0f);
			HUD->DrawText(TEXT("拾取"), FLinearColor::White, TakeBtnX + 19.0f, TakeBtnY + 6.0f, nullptr, 0.80f);

			ItemY += RowH + 6.0f;
		}
	}

	if (ValidStackCount == 0)
	{
		HUD->DrawText(EmptyMsg, FLinearColor(0.65f, 0.65f, 0.7f), ModalX + 24.0f, ItemY + 30.0f, nullptr, 0.88f);
	}

	// Bottom Action Bar
	const float TakeAllW = 160.0f;
	const float TakeAllH = 34.0f;
	const float TakeAllX = ModalX + 16.0f;
	const float TakeAllY = ModalY + ModalH - TakeAllH - 12.0f;
	HUD->LootTakeAllButtonRect = FBox2D(FVector2D(TakeAllX, TakeAllY), FVector2D(TakeAllX + TakeAllW, TakeAllY + TakeAllH));

	const FLinearColor TakeAllBgCol = HUD->bLootTakeAllHovered ? FLinearColor(0.95f, 0.80f, 0.22f, 0.98f) : FLinearColor(0.12f, 0.24f, 0.38f, 0.90f);
	HUD->DrawRect(TakeAllBgCol, TakeAllX, TakeAllY, TakeAllW, TakeAllH);
	HUD->DrawLine(TakeAllX, TakeAllY, TakeAllX + TakeAllW, TakeAllY, GoldBorder, 1.5f);
	HUD->DrawLine(TakeAllX, TakeAllY + TakeAllH, TakeAllX + TakeAllW, TakeAllY + TakeAllH, GoldBorder, 1.5f);
	HUD->DrawLine(TakeAllX, TakeAllY, TakeAllX, TakeAllY + TakeAllH, GoldBorder, 1.5f);
	HUD->DrawLine(TakeAllX + TakeAllW, TakeAllY, TakeAllX + TakeAllW, TakeAllY + TakeAllH, GoldBorder, 1.5f);

	HUD->DrawText(TEXT("[R] 全部拾取 (Take All)"), HUD->bLootTakeAllHovered ? FLinearColor(0.05f, 0.05f, 0.05f) : FLinearColor(1.0f, 0.9f, 0.45f),
		TakeAllX + 14.0f, TakeAllY + 9.0f, nullptr, 0.85f);

	// Footer Hint
	HUD->DrawText(TEXT("• 按 [R] 快捷全部拾取 · 点击单项右侧 [拾取] 装入行囊 · [E/Esc] 关闭搜刮窗口"),
		FLinearColor(0.45f, 0.75f, 1.0f, 0.9f), ModalX + TakeAllW + 28.0f, ModalY + ModalH - 22.0f, nullptr, 0.75f);
}
