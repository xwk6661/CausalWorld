// Copyright CausalWorld Project. All Rights Reserved.

#include "Framework/CWHUD.h"
#include "Character/CWCharacter.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWTargetingComponent.h"
#include "Framework/CWLog.h"
#include "Inventory/CWItemActor.h"
#include "Character/CWNPCCharacter.h"
#include "AI/CWAIController.h"
#include "Components/CWInteractionComponent.h"
#include "Framework/CWGameModeBase.h"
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

void ACWHUD::OpenLooting(ACWNPCCharacter* InNPC)
{
	if (!InNPC) return;
	bIsLootingActive = true;
	CurrentLootingNPC = InNPC;
	HoveredLootItemIndex = -1;
	bLootTakeAllHovered = false;
	bLootCloseHovered = false;

	bIsDialogueActive = false;
	bIsInventoryActive = false;
	bIsPauseMenuActive = false;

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

void ACWHUD::CloseLooting()
{
	bIsLootingActive = false;
	CurrentLootingNPC = nullptr;
	HoveredLootItemIndex = -1;
	bLootTakeAllHovered = false;
	bLootCloseHovered = false;
	LootItemButtonRects.Empty();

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

void ACWHUD::LootItem(int32 ItemIndex)
{
	if (!CurrentLootingNPC) return;
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	if (!GM || !GM->WorldSimulation || !GM->WorldState) return;

	FName CorpseID = FName(*FString::Printf(TEXT("Corpse_%s"), *CurrentLootingNPC->NPCID.ToString()));
	FItemStackContainer* CorpseCont = GM->WorldState->Containers.Find(CorpseID);
	if (!CorpseCont || !CorpseCont->Stacks.IsValidIndex(ItemIndex)) return;

	FItemStack TargetStack = CorpseCont->Stacks[ItemIndex];
	if (TargetStack.Count <= 0) return;

	bool bOk = GM->WorldSimulation->MoveItem(
		CorpseID,
		FName(TEXT("Player_Inventory")),
		TargetStack.ItemID,
		TargetStack.Count,
		false,
		FName(TEXT("Player"))
	);

	if (bOk)
	{
		FString ItemName = TargetStack.ItemID.ToString();
		if (TargetStack.ItemID == FName(TEXT("Item_IronSword"))) { ItemName = TEXT("精钢直剑"); }
		else if (TargetStack.ItemID == FName(TEXT("Item_GateKey"))) { ItemName = TEXT("哨卡通行手谕钥匙"); }
		else if (TargetStack.ItemID == FName(TEXT("Item_GoldCoin"))) { ItemName = TEXT("领地金币"); }
		else if (TargetStack.ItemID == FName(TEXT("Item_Ration"))) { ItemName = TEXT("士兵干粮配给"); }

		ShowNotification(FString::Printf(TEXT("【战利品拾取】获得 %s x%d"), *ItemName, TargetStack.Count), FLinearColor(1.0f, 0.88f, 0.35f));

		if (APlayerController* PC = GetOwningPlayerController())
		{
			if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PC->GetPawn()))
			{
				if (PlayerChar->SpecialStats)
				{
					if (FItemStackContainer* PlayerInv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
					{
						PlayerChar->SpecialStats->RecalculateCarryWeight(PlayerInv->Stacks);
					}
				}
				PlayerChar->UpdateMovementConstraints();
			}
		}

		int32 RemainingCount = 0;
		for (const FItemStack& Stk : CorpseCont->Stacks)
		{
			if (Stk.Count > 0) RemainingCount++;
		}
		if (RemainingCount == 0)
		{
			ShowNotification(TEXT("【搜刮完成】尸体战利品已全部拾取！"), FLinearColor(0.3f, 1.0f, 0.45f));
			CloseLooting();
		}
	}
}

void ACWHUD::LootAllItems()
{
	if (!CurrentLootingNPC) return;
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	if (!GM || !GM->WorldSimulation || !GM->WorldState) return;

	FName CorpseID = FName(*FString::Printf(TEXT("Corpse_%s"), *CurrentLootingNPC->NPCID.ToString()));
	FItemStackContainer* CorpseCont = GM->WorldState->Containers.Find(CorpseID);
	if (!CorpseCont) return;

	int32 TotalTaken = 0;
	TArray<FItemStack> StacksToMove = CorpseCont->Stacks;
	for (const FItemStack& Stk : StacksToMove)
	{
		if (Stk.Count > 0)
		{
			bool bOk = GM->WorldSimulation->MoveItem(
				CorpseID,
				FName(TEXT("Player_Inventory")),
				Stk.ItemID,
				Stk.Count,
				false,
				FName(TEXT("Player"))
			);
			if (bOk) TotalTaken++;
		}
	}

	if (TotalTaken > 0)
	{
		ShowNotification(TEXT("【全部搜刮】已将所有战利品转移至背包！"), FLinearColor(0.25f, 1.0f, 0.45f));

		if (APlayerController* PC = GetOwningPlayerController())
		{
			if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PC->GetPawn()))
			{
				if (PlayerChar->SpecialStats)
				{
					if (FItemStackContainer* PlayerInv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
					{
						PlayerChar->SpecialStats->RecalculateCarryWeight(PlayerInv->Stacks);
					}
				}
				PlayerChar->UpdateMovementConstraints();
			}
		}
	}

	CloseLooting();
}

void ACWHUD::DrawLootingModal(float ScreenWidth, float ScreenHeight)
{
	if (!CurrentLootingNPC) return;

	const float ModalW = 560.0f;
	const float ModalH = 440.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	// Backdrop shadow & body
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.75f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	DrawRect(FLinearColor(0.025f, 0.035f, 0.06f, 0.98f), ModalX, ModalY, ModalW, ModalH);

	// Borders (Warm Gold Skyrim Theme)
	const FLinearColor GoldBorder(0.95f, 0.78f, 0.25f, 0.92f);
	DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
	DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
	DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);

	// Header Banner
	const float HeaderH = 42.0f;
	DrawRect(FLinearColor(0.06f, 0.09f, 0.15f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, GoldBorder, 1.5f);

	DrawText(FString::Printf(TEXT("【搜刮战利品 · %s】"), *CurrentLootingNPC->DisplayName.ToString()),
		FLinearColor(1.0f, 0.88f, 0.35f), ModalX + 18.0f, ModalY + 11.0f, nullptr, 1.05f);

	// Close Button [✕ 关闭]
	const float CloseW = 84.0f;
	const float CloseH = 26.0f;
	const float CloseX = ModalX + ModalW - CloseW - 14.0f;
	const float CloseY = ModalY + 8.0f;
	LootCloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FLinearColor CloseBgCol = bLootCloseHovered ? FLinearColor(0.85f, 0.2f, 0.2f, 0.95f) : FLinearColor(0.15f, 0.22f, 0.32f, 0.85f);
	DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	DrawText(TEXT("✕ 关闭 [E/Esc]"), FLinearColor::White, CloseX + 6.0f, CloseY + 5.0f, nullptr, 0.75f);

	// Fetch Corpse Items
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	FName CorpseID = FName(*FString::Printf(TEXT("Corpse_%s"), *CurrentLootingNPC->NPCID.ToString()));
	FItemStackContainer* CorpseCont = (GM && GM->WorldState) ? GM->WorldState->Containers.Find(CorpseID) : nullptr;

	LootItemButtonRects.Empty();
	float ItemY = ModalY + 54.0f;
	int32 ValidStackCount = 0;

	if (CorpseCont && CorpseCont->Stacks.Num() > 0)
	{
		for (int32 i = 0; i < CorpseCont->Stacks.Num(); ++i)
		{
			const FItemStack& Stack = CorpseCont->Stacks[i];
			if (Stack.Count <= 0) continue;
			ValidStackCount++;

			const float RowH = 42.0f;
			const float RowX = ModalX + 16.0f;
			const float RowW = ModalW - 32.0f;

			const bool bItemHovered = (HoveredLootItemIndex == i);
			const FLinearColor RowBgCol = bItemHovered ? FLinearColor(0.18f, 0.15f, 0.06f, 0.95f) : FLinearColor(0.04f, 0.06f, 0.10f, 0.85f);
			DrawRect(RowBgCol, RowX, ItemY, RowW, RowH);

			if (bItemHovered)
			{
				DrawLine(RowX, ItemY, RowX + RowW, ItemY, GoldBorder, 1.2f);
				DrawLine(RowX, ItemY + RowH, RowX + RowW, ItemY + RowH, GoldBorder, 1.2f);
			}

			FString ItemNameStr = Stack.ItemID.ToString();
			if (Stack.ItemID == FName(TEXT("Item_IronSword"))) { ItemNameStr = TEXT("精钢直剑 (近战长兵)"); }
			else if (Stack.ItemID == FName(TEXT("Item_GateKey"))) { ItemNameStr = TEXT("关卡手谕钥匙 (关隘通行凭据)"); }
			else if (Stack.ItemID == FName(TEXT("Item_GoldCoin"))) { ItemNameStr = TEXT("领地军饷金币 (通用货币)"); }
			else if (Stack.ItemID == FName(TEXT("Item_Ration"))) { ItemNameStr = TEXT("士兵野战干粮 (口粮补给)"); }

			const FString NameLabel = FString::Printf(TEXT("• %s   x%d"), *ItemNameStr, Stack.Count);
			DrawText(NameLabel, bItemHovered ? FLinearColor(1.0f, 0.95f, 0.5f) : FLinearColor::White, RowX + 12.0f, ItemY + 11.0f, nullptr, 0.90f);

			const FString DetailLabel = FString::Printf(TEXT("%.1f kg  |  %d 金币"), Stack.UnitWeight * Stack.Count, Stack.UnitValue * Stack.Count);
			DrawText(DetailLabel, FLinearColor(0.8f, 0.85f, 0.95f), RowX + 270.0f, ItemY + 12.0f, nullptr, 0.80f);

			// Take Button [拾取]
			const float TakeBtnW = 64.0f;
			const float TakeBtnH = 26.0f;
			const float TakeBtnX = RowX + RowW - TakeBtnW - 8.0f;
			const float TakeBtnY = ItemY + 8.0f;

			LootItemButtonRects.Add(FBox2D(FVector2D(TakeBtnX, TakeBtnY), FVector2D(TakeBtnX + TakeBtnW, TakeBtnY + TakeBtnH)));

			const FLinearColor TakeBtnBgCol = bItemHovered ? FLinearColor(0.85f, 0.68f, 0.18f, 0.95f) : FLinearColor(0.18f, 0.28f, 0.42f, 0.85f);
			DrawRect(TakeBtnBgCol, TakeBtnX, TakeBtnY, TakeBtnW, TakeBtnH);
			DrawLine(TakeBtnX, TakeBtnY, TakeBtnX + TakeBtnW, TakeBtnY, GoldBorder, 1.0f);
			DrawLine(TakeBtnX, TakeBtnY + TakeBtnH, TakeBtnX + TakeBtnW, TakeBtnY + TakeBtnH, GoldBorder, 1.0f);
			DrawText(TEXT("拾取"), FLinearColor::White, TakeBtnX + 18.0f, TakeBtnY + 6.0f, nullptr, 0.80f);

			ItemY += RowH + 6.0f;
		}
	}

	if (ValidStackCount == 0)
	{
		DrawText(TEXT("(此尸体已被搜刮一空，未发现任何有价值的物品)"),
			FLinearColor(0.65f, 0.65f, 0.7f), ModalX + 24.0f, ItemY + 30.0f, nullptr, 0.88f);
	}

	// Bottom Action Bar
	const float TakeAllW = 160.0f;
	const float TakeAllH = 34.0f;
	const float TakeAllX = ModalX + 16.0f;
	const float TakeAllY = ModalY + ModalH - TakeAllH - 12.0f;
	LootTakeAllButtonRect = FBox2D(FVector2D(TakeAllX, TakeAllY), FVector2D(TakeAllX + TakeAllW, TakeAllY + TakeAllH));

	const FLinearColor TakeAllBgCol = bLootTakeAllHovered ? FLinearColor(0.95f, 0.80f, 0.22f, 0.98f) : FLinearColor(0.12f, 0.24f, 0.38f, 0.90f);
	DrawRect(TakeAllBgCol, TakeAllX, TakeAllY, TakeAllW, TakeAllH);
	DrawLine(TakeAllX, TakeAllY, TakeAllX + TakeAllW, TakeAllY, GoldBorder, 1.5f);
	DrawLine(TakeAllX, TakeAllY + TakeAllH, TakeAllX + TakeAllW, TakeAllY + TakeAllH, GoldBorder, 1.5f);
	DrawLine(TakeAllX, TakeAllY, TakeAllX, TakeAllY + TakeAllH, GoldBorder, 1.5f);
	DrawLine(TakeAllX + TakeAllW, TakeAllY, TakeAllX + TakeAllW, TakeAllY + TakeAllH, GoldBorder, 1.5f);

	DrawText(TEXT("[R] 全部拾取 (Take All)"), bLootTakeAllHovered ? FLinearColor(0.05f, 0.05f, 0.05f) : FLinearColor(1.0f, 0.9f, 0.45f),
		TakeAllX + 14.0f, TakeAllY + 9.0f, nullptr, 0.85f);

	// Footer Hint
	DrawText(TEXT("• 按 [R] 快捷全部拾取 · 点击单项右侧 [拾取] 装入行囊 · [E/Esc] 关闭搜刮窗口"),
		FLinearColor(0.45f, 0.75f, 1.0f, 0.9f), ModalX + TakeAllW + 28.0f, ModalY + ModalH - 22.0f, nullptr, 0.75f);
}
