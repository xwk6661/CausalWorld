// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/CWHUD.h"
#include "UI/CWInventoryWidget.h"
#include "Blueprint/UserWidget.h"
#include "Character/CWCharacter.h"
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
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Simulation/CWSpatialRegistrySubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameplayTagContainer.h"

#include "Core/HUD/CWHUDInventoryOverlay.h"

#include "UI/CWUIKitMap.h"

void UCWHUDInventoryOverlay::ToggleInventory(ACWHUD* HUD)
{
	if (!HUD) { return; }

	if (HUD->bIsInventoryActive)
	{
		HUD->CloseInventory();
	}
	else
	{
		OpenInventory(HUD);
	}
}


void UCWHUDInventoryOverlay::OpenInventory(ACWHUD* HUD)
{
	if (!HUD) { return; }

	if (HUD->bIsDialogueActive)
	{
		return;
	}

	HUD->CloseAllModalStates();
	HUD->bIsInventoryActive = true;
	HUD->bCloseButtonHovered = false;
	HUD->InventoryCategoryFilter = 0;
	HUD->SelectedInventorySlotIndex = 0;
	HUD->HoveredInventorySlotIndex = -1;

	// Seamless inventory modal - world ticks smoothly without pause stutter

	if (APlayerController* PC = HUD->GetOwningPlayerController())
	{
		PC->bShowMouseCursor = true;
		PC->bEnableClickEvents = true;
		PC->bEnableMouseOverEvents = true;

		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(InputMode);

		// 现代化 UMG 控件托管与装配
		if (HUD->InventoryWidgetClass)
		{
			if (!HUD->ActiveInventoryWidget)
			{
				HUD->ActiveInventoryWidget = CreateWidget<UCWInventoryWidget>(PC, HUD->InventoryWidgetClass);
			}
			if (HUD->ActiveInventoryWidget)
			{
				if (!HUD->ActiveInventoryWidget->IsInViewport())
				{
					HUD->ActiveInventoryWidget->AddToViewport(10);
				}
				HUD->ActiveInventoryWidget->OnModalOpened();
			}
		}
	}
}


void UCWHUDInventoryOverlay::DropInventoryItem(ACWHUD* HUD, int32 ItemIndex)
{
	if (!HUD) { return; }

	UWorld* World = HUD->GetWorld();
	if (!World)
	{
		return;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM || !GM->WorldState || !GM->WorldSimulation)
	{
		return;
	}

	const FName PlayerInvID(TEXT("Player_Inventory"));
	const FCWItemStackContainer* Inv = GM->WorldState->FindContainer(PlayerInvID);
	if (!Inv || !Inv->Stacks.IsValidIndex(ItemIndex))
	{
		return;
	}

	const FCWItemStack DroppedStack = Inv->Stacks[ItemIndex];
	const FName ItemID = DroppedStack.ItemID;
	const bool bStolen = DroppedStack.bIsStolen;
	const FName OriginalOwner = DroppedStack.OriginalOwnerID;

	APlayerController* PC = HUD->GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}

	// 1. Perform transaction via single-writer WorldSimulation
	const FName GroundContainerID(TEXT("Ground"));
	const bool bTransferred = GM->WorldSimulation->MoveItem(PlayerInvID, GroundContainerID, ItemID, 1, false, FName(TEXT("Player")));
	if (!bTransferred)
	{
		UE_LOG(LogCW, Warning, TEXT("[Inventory] MoveItem rejected dropping %s"), *ItemID.ToString());
		return;
	}

	// 2. Spawn physical item actor into world with physics launch
	const FVector Forward = Pawn->GetActorForwardVector();
	const FVector SpawnLoc = Pawn->GetActorLocation() + (Forward * 85.0f) + FVector(0.f, 0.f, 25.0f);
	const FVector LaunchVel = (Forward * 260.0f) + FVector(0.f, 0.f, 160.0f);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ACWItemActor* DroppedActor = World->SpawnActor<ACWItemActor>(ACWItemActor::StaticClass(), SpawnLoc, FRotator::ZeroRotator, SpawnParams);
	if (DroppedActor)
	{
		DroppedActor->ItemUniqueId = ItemID;
		DroppedActor->Count = 1;
		DroppedActor->bIsStolen = bStolen;
		DroppedActor->OriginalOwnerID = OriginalOwner;

		DroppedActor->DisplayName = FCWItemUtils::GetItemDisplayName(ItemID);

		DroppedActor->DropFrom(SpawnLoc, LaunchVel);
	}

	// 3. Recalculate carry weight & update movement constraints
	UCWSpecialStatsComponent* Stats = Pawn->FindComponentByClass<UCWSpecialStatsComponent>();
	if (Stats && Inv)
	{
		Stats->RecalculateCarryWeight(Inv->Stacks);
	}

	ACWCharacter* AIChar = Cast<ACWCharacter>(Pawn);
	if (AIChar)
	{
		AIChar->UpdateMovementConstraints();
	}

	UE_LOG(LogCW, Log, TEXT("[Inventory] Player dropped 1x %s into world at %s. New carry weight: %.1f kg"),
		*ItemID.ToString(), *SpawnLoc.ToString(), Stats ? Stats->CurrentCarryWeight : 0.f);
}


void UCWHUDInventoryOverlay::UseInventoryItem(ACWHUD* HUD, int32 ItemIndex)
{
	if (!HUD) { return; }

	const FCWInventoryUseResult Result = UCWInteractionFlowDispatcher::ExecuteUseInventoryItem(HUD->GetWorld(), ItemIndex);
	if (!Result.bHandled)
	{
		return;
	}

	if (Result.bOpenDocument)
	{
		OpenDocumentReader(HUD, Result.DocumentTitle, Result.DocumentContent);
	}
	if (Result.bShowFloatingHeal)
	{
		HUD->AddFloatingDamage(Result.HealAmount, true, Result.FloatingLocation);
	}
	if (!Result.NotificationMsg.IsEmpty())
	{
		HUD->ShowNotification(Result.NotificationMsg, Result.NotificationColor, Result.NotificationDuration);
	}
}


void UCWHUDInventoryOverlay::CloseInventory(ACWHUD* HUD)
{
	if (!HUD) { return; }

	HUD->bIsInventoryActive = false;
	HUD->bCloseButtonHovered = false;

	if (HUD->ActiveInventoryWidget && HUD->ActiveInventoryWidget->IsInViewport())
	{
		HUD->ActiveInventoryWidget->OnModalClosed();
		HUD->ActiveInventoryWidget->RemoveFromParent();
	}

	HUD->LastUIClosedTime = FPlatformTime::Seconds();
	if (APlayerController* MyPC = HUD->GetOwningPlayerController())
	{
		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(MyPC->GetPawn()))
		{
			PlayerChar->NotifyUIClosed();
		}
	}

	if (APlayerController* PC = HUD->GetOwningPlayerController())
	{
		PC->bShowMouseCursor = false;
		FInputModeGameOnly InputMode;
		PC->SetInputMode(InputMode);
	}
}


void UCWHUDInventoryOverlay::DrawCharacterInventoryModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	// 若存在处于视口中的现代 UMG 控件，直接旁路穿透
	if (HUD->ActiveInventoryWidget && HUD->ActiveInventoryWidget->IsInViewport())
	{
		return;
	}

	const float ModalW = 1040.0f;
	const float ModalH = 600.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	const FLinearColor GoldBorder(0.85f, 0.68f, 0.28f, 0.94f);
	const FLinearColor GoldTitle(1.0f, 0.88f, 0.42f, 1.0f);
	const FLinearColor SubPanelBg(0.016f, 0.022f, 0.036f, 0.94f);

	// 1. 商业级全屏暗角 + 行囊面板框架
	HUD->DrawRect(FLinearColor(0.005f, 0.008f, 0.015f, 0.65f), 0.f, 0.f, ScreenWidth, ScreenHeight);
	HUD->DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.82f), ModalX + 7.0f, ModalY + 7.0f, ModalW, ModalH);
	HUD->DrawRect(FLinearColor(0.024f, 0.031f, 0.048f, 0.98f), ModalX, ModalY, ModalW, ModalH);
	HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);

	// 2. 顶部导航标签 ([I] 随身行囊 vs [K] 角色档案)
	const float HeaderH = 48.0f;
	HUD->DrawRect(FLinearColor(0.042f, 0.058f, 0.092f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	HUD->DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, GoldBorder, 1.5f);

	const float TabY = ModalY + 9.0f;
	const float TabW = 166.0f;
	const float TabH = 30.0f;
	const float CharTabX = ModalX + 46.0f;
	HUD->InventorySwitchToCharSheetRect = FBox2D(FVector2D(CharTabX, TabY), FVector2D(CharTabX + TabW, TabY + TabH));
	HUD->DrawRect(FLinearColor(0.08f, 0.11f, 0.17f, 0.94f), CharTabX, TabY, TabW, TabH);
	HUD->DrawLine(CharTabX, TabY, CharTabX + TabW, TabY, FLinearColor(0.35f, 0.42f, 0.55f), 1.0f);
	HUD->DrawText(TEXT("切换：角色档案 [K]"), FLinearColor(0.80f, 0.86f, 0.94f), CharTabX + 16.0f, TabY + 6.0f, nullptr, 0.94f);

	const float InvTabX = CharTabX + TabW + 10.0f;
	HUD->DrawRect(FLinearColor(0.56f, 0.42f, 0.14f, 0.96f), InvTabX, TabY, TabW, TabH);
	HUD->DrawLine(InvTabX, TabY, InvTabX + TabW, TabY, GoldTitle, 1.6f);
	HUD->DrawText(TEXT("随身行囊与装备 [I]"), FLinearColor::White, InvTabX + 14.0f, TabY + 6.0f, nullptr, 0.96f);

	const float CloseW = 108.0f;
	const float CloseH = 30.0f;
	const float CloseX = ModalX + ModalW - CloseW - 46.0f;
	HUD->CloseButtonRect = FBox2D(FVector2D(CloseX, TabY), FVector2D(CloseX + CloseW, TabY + CloseH));
	HUD->DrawRect(HUD->bCloseButtonHovered ? FLinearColor(0.75f, 0.18f, 0.18f, 0.95f) : FLinearColor(0.10f, 0.13f, 0.18f, 0.92f), CloseX, TabY, CloseW, CloseH);
	HUD->DrawText(TEXT("✕ 关闭 [Esc]"), FLinearColor::White, CloseX + 12.0f, TabY + 6.0f, nullptr, 0.92f);

	APlayerController* PC = HUD->GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	UCWSpecialStatsComponent* Stats = Pawn ? Pawn->FindComponentByClass<UCWSpecialStatsComponent>() : nullptr;
	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	const UCWWorldState* WS = GM ? GM->WorldState : nullptr;
	const FCWItemStackContainer* Inv = WS ? WS->FindContainer(FName(TEXT("Player_Inventory"))) : nullptr;
	if (Stats && Inv)
	{
		Stats->RecalculateCarryWeight(Inv->Stacks);
	}

	const float CurW = Stats ? Stats->CurrentCarryWeight : 0.0f;
	const float MaxW = Stats ? Stats->GetMaxCarryWeight() : 150.0f;
	const bool bOver = Stats ? Stats->IsOverencumbered() : false;
	const int32 CoinsCount = WS ? WS->GetItemCount(FName(TEXT("Player_Inventory")), FName(TEXT("Item_PlayerCoins"))) : 0;
	HUD->DrawText(FString::Printf(TEXT("随身银币: %d   ·   负重: %.1f / %.1f kg%s"), CoinsCount, CurW, MaxW, bOver ? TEXT(" (已超重!)") : TEXT("")),
		bOver ? FLinearColor(1.0f, 0.42f, 0.42f) : GoldTitle, InvTabX + TabW + 28.0f, TabY + 6.0f, nullptr, 0.92f);

	// 3. 物品大类筛选标签栏 (全部 / 药剂补给 / 文书密信 / 物证钥匙 / 财货器具)
	const float FilterY = ModalY + HeaderH + 10.0f;
	const float FilterH = 26.0f;
	static const TCHAR* FilterNames[5] = { TEXT("全部物品"), TEXT("药剂补给"), TEXT("文书密信"), TEXT("物证钥匙"), TEXT("财货器具") };
	HUD->InventoryCategoryTabRects.Empty();
	float FilterX = ModalX + 18.0f;
	for (int32 f = 0; f < 5; ++f)
	{
		const float FW = 104.0f;
		HUD->InventoryCategoryTabRects.Add(FBox2D(FVector2D(FilterX, FilterY), FVector2D(FilterX + FW, FilterY + FilterH)));
		const bool bCatSel = (HUD->InventoryCategoryFilter == f);
		HUD->DrawRect(bCatSel ? FLinearColor(0.20f, 0.34f, 0.54f, 0.96f) : FLinearColor(0.05f, 0.07f, 0.11f, 0.92f), FilterX, FilterY, FW, FilterH);
		HUD->DrawLine(FilterX, FilterY, FilterX + FW, FilterY, bCatSel ? GoldTitle : FLinearColor(0.26f, 0.32f, 0.44f), 1.0f);
		HUD->DrawText(FilterNames[f], bCatSel ? GoldTitle : FLinearColor(0.78f, 0.84f, 0.92f), FilterX + 16.0f, FilterY + 4.0f, nullptr, 0.84f);
		FilterX += FW + 8.0f;
	}

	const float BodyY = FilterY + FilterH + 10.0f;
	const float BodyH = ModalH - (BodyY - ModalY) - 32.0f;

	// 4. 筛选可见物品堆叠列表（保留原始 BackingIndex）
	TArray<int32> FilteredIndices;
	if (Inv)
	{
		for (int32 i = 0; i < Inv->Stacks.Num(); ++i)
		{
			if (Inv->Stacks[i].Count <= 0)
			{
				continue;
			}
			const FCWItemMetadata Meta = FCWItemUtils::GetItemMetadata(Inv->Stacks[i].ItemID);
			if (HUD->InventoryCategoryFilter == 0 ||
				(HUD->InventoryCategoryFilter == 1 && Meta.Category == ECWItemCategory::Consumable) ||
				(HUD->InventoryCategoryFilter == 2 && Meta.Category == ECWItemCategory::Document) ||
				(HUD->InventoryCategoryFilter == 3 && Meta.Category == ECWItemCategory::Evidence) ||
				(HUD->InventoryCategoryFilter == 4 && Meta.Category == ECWItemCategory::Misc))
			{
				FilteredIndices.Add(i);
			}
		}
	}

	// 保证 SelectedInventorySlotIndex 始终指向当前有效筛选条目之一
	if (FilteredIndices.Num() > 0 && !FilteredIndices.Contains(HUD->SelectedInventorySlotIndex))
	{
		HUD->SelectedInventorySlotIndex = FilteredIndices[0];
	}
	else if (FilteredIndices.Num() == 0)
	{
		HUD->SelectedInventorySlotIndex = INDEX_NONE;
	}

	auto GetRarityColor = [](ECWItemRarity Rarity) -> FLinearColor
	{
		switch (Rarity)
		{
		case ECWItemRarity::KeyItem:  return FLinearColor(0.98f, 0.78f, 0.24f, 1.0f);
		case ECWItemRarity::Rare:     return FLinearColor(0.32f, 0.72f, 1.00f, 1.0f);
		case ECWItemRarity::Uncommon: return FLinearColor(0.32f, 0.88f, 0.50f, 1.0f);
		default:                      return FLinearColor(0.45f, 0.50f, 0.58f, 0.90f);
		}
	};

	auto GetRarityLabel = [](ECWItemRarity Rarity) -> const TCHAR*
	{
		switch (Rarity)
		{
		case ECWItemRarity::KeyItem:  return TEXT("关键要物");
		case ECWItemRarity::Rare:     return TEXT("珍稀物事");
		case ECWItemRarity::Uncommon: return TEXT("精良物件");
		default:                      return TEXT("寻常杂物");
		}
	};

	auto GetCategoryLabel = [](ECWItemCategory Cat) -> const TCHAR*
	{
		switch (Cat)
		{
		case ECWItemCategory::Consumable: return TEXT("药剂与补给");
		case ECWItemCategory::Document:   return TEXT("文书与密信");
		case ECWItemCategory::Evidence:   return TEXT("物证与钥匙");
		default:                          return TEXT("财货与器具");
		}
	};

	// ==============================================================
	// 左栏 (580px): 5x4 商业级物品槽位网格（占位图标 + 稀有度边框 + 堆叠角标）
	// ==============================================================
	const float GridPanelX = ModalX + 18.0f;
	const float GridPanelW = 580.0f;
	HUD->DrawRect(SubPanelBg, GridPanelX, BodyY, GridPanelW, BodyH);
	HUD->DrawLine(GridPanelX, BodyY, GridPanelX + GridPanelW, BodyY, GoldBorder, 1.2f);

	HUD->InventorySlotRects.Empty();
	HUD->InventorySlotBackingIndices.Empty();
	HUD->InventoryDropButtonRects.Empty();
	HUD->InventoryUseButtonRects.Empty();
	HUD->InventoryInspectorUseRect = FBox2D();
	HUD->InventoryInspectorDropRect = FBox2D();
	HUD->InventoryInspectorSlotIndex = HUD->SelectedInventorySlotIndex;

	const int32 GridCols = 5;
	const int32 GridRows = 4;
	const float SlotW = 102.0f;
	const float SlotH = 104.0f;
	const float SlotGapX = 10.0f;
	const float SlotGapY = 10.0f;
	const float GridOriginX = GridPanelX + 15.0f;
	const float GridOriginY = BodyY + 14.0f;

	for (int32 Slot = 0; Slot < GridCols * GridRows; ++Slot)
	{
		const int32 Col = Slot % GridCols;
		const int32 Row = Slot / GridCols;
		const float SX = GridOriginX + Col * (SlotW + SlotGapX);
		const float SY = GridOriginY + Row * (SlotH + SlotGapY);
		const FBox2D SlotRect(FVector2D(SX, SY), FVector2D(SX + SlotW, SY + SlotH));
		HUD->InventorySlotRects.Add(SlotRect);

		const int32 BackingIdx = FilteredIndices.IsValidIndex(Slot) ? FilteredIndices[Slot] : INDEX_NONE;
		HUD->InventorySlotBackingIndices.Add(BackingIdx);

		if (BackingIdx == INDEX_NONE || !Inv || !Inv->Stacks.IsValidIndex(BackingIdx))
		{
			// 空格位：2D-12 暗格槽位；缺图回退纯色暗块 + 上下细边
			if (!HUD->DrawUIKitBrush(TEXT("UI_Slot_Empty"), SX, SY, SlotW, SlotH))
			{
				HUD->DrawRect(FLinearColor(0.025f, 0.033f, 0.052f, 0.72f), SX, SY, SlotW, SlotH);
				HUD->DrawLine(SX, SY, SX + SlotW, SY, FLinearColor(0.16f, 0.20f, 0.28f, 0.65f), 1.0f);
				HUD->DrawLine(SX, SY + SlotH, SX + SlotW, SY + SlotH, FLinearColor(0.16f, 0.20f, 0.28f, 0.65f), 1.0f);
			}
			continue;
		}

		const FCWItemStack& Stack = Inv->Stacks[BackingIdx];
		const FCWItemMetadata Meta = FCWItemUtils::GetItemMetadata(Stack.ItemID);
		const FLinearColor RarityCol = GetRarityColor(Meta.Rarity);
		const bool bIsSelected = (HUD->SelectedInventorySlotIndex == BackingIdx);
		const bool bIsHovered = (HUD->HoveredInventorySlotIndex == Slot);

		const FLinearColor SlotBg = bIsSelected
			? FLinearColor(0.11f, 0.16f, 0.25f, 0.98f)
			: (bIsHovered ? FLinearColor(0.07f, 0.11f, 0.18f, 0.96f) : FLinearColor(0.036f, 0.048f, 0.074f, 0.94f));
		const FLinearColor RimCol = bIsSelected ? GoldTitle : (bIsHovered ? FLinearColor::White : RarityCol);
		const float RimThick = bIsSelected ? 2.2f : 1.3f;

		// 槽位：选中态用 2D-12 金框槽，其余按稀有度预合成的 CMP_Slot_* 着色底板
		const FName SlotAsset = bIsSelected
			? FName(TEXT("UI_Slot_Selected"))
			: (Meta.Rarity == ECWItemRarity::KeyItem ? FName(TEXT("CMP_Slot_KeyItem"))
				: Meta.Rarity == ECWItemRarity::Uncommon ? FName(TEXT("CMP_Slot_Uncommon"))
				: Meta.Rarity == ECWItemRarity::Rare ? FName(TEXT("CMP_Slot_Rare"))
				: FName(TEXT("CMP_Slot_Common")));
		if (!HUD->DrawUIKitBrush(SlotAsset, SX, SY, SlotW, SlotH, bIsSelected ? FLinearColor(1.12f, 1.08f, 0.96f, 1.0f) : FLinearColor::White))
		{
			HUD->DrawRect(SlotBg, SX, SY, SlotW, SlotH);
			HUD->DrawLine(SX, SY, SX + SlotW, SY, RimCol, RimThick);
			HUD->DrawLine(SX, SY + SlotH, SX + SlotW, SY + SlotH, RimCol, RimThick);
			HUD->DrawLine(SX, SY, SX, SY + SlotH, RimCol, RimThick);
			HUD->DrawLine(SX + SlotW, SY, SX + SlotW, SY + SlotH, RimCol, RimThick);
		}

		// 物品图标：2D-02 按 ItemID 映射（52×52）；缺图回退分层矢量占位徽章
		const float IconBoxSize = 52.0f;
		const float IX = SX + (SlotW - IconBoxSize) * 0.5f;
		const float IY = SY + 12.0f;
		if (!HUD->DrawUIKitIcon(CWUIKitMap::ItemIcon(Stack.ItemID), IX, IY, IconBoxSize, IconBoxSize))
		{
			HUD->DrawRect(FLinearColor(Meta.IconColor.R * 0.28f, Meta.IconColor.G * 0.28f, Meta.IconColor.B * 0.28f, 0.96f), IX, IY, IconBoxSize, IconBoxSize);
			HUD->DrawLine(IX, IY, IX + IconBoxSize, IY, Meta.IconColor, 1.4f);
			HUD->DrawLine(IX, IY + IconBoxSize, IX + IconBoxSize, IY + IconBoxSize, Meta.IconColor, 1.4f);
			HUD->DrawLine(IX, IY, IX, IY + IconBoxSize, Meta.IconColor, 1.4f);
			HUD->DrawLine(IX + IconBoxSize, IY, IX + IconBoxSize, IY + IconBoxSize, Meta.IconColor, 1.4f);
			HUD->DrawText(Meta.IconGlyph, Meta.IconColor, IX + 13.0f, IY + 9.0f, nullptr, 1.55f);
		}

		// 左上角赃物标记：2D-06 赃物徽章；缺图回退红块 + "赃"
		if (Stack.bIsStolen)
		{
			if (!HUD->DrawUIKitIconSize(TEXT("UI_Stolen"), SX + 4.0f, SY + 4.0f, 22.0f))
			{
				HUD->DrawRect(FLinearColor(0.76f, 0.14f, 0.16f, 0.95f), SX + 4.0f, SY + 4.0f, 20.0f, 18.0f);
				HUD->DrawText(TEXT("赃"), FLinearColor::White, SX + 7.0f, SY + 4.0f, nullptr, 0.72f);
			}
		}

		// 右下角堆叠计数徽章
		if (Stack.Count > 1)
		{
			HUD->DrawRect(FLinearColor(0.05f, 0.07f, 0.11f, 0.90f), IX + IconBoxSize - 26.0f, IY + IconBoxSize - 18.0f, 26.0f, 18.0f);
			HUD->DrawText(FString::Printf(TEXT("×%d"), Stack.Count), GoldTitle, IX + IconBoxSize - 24.0f, IY + IconBoxSize - 18.0f, nullptr, 0.76f);
		}

		// 槽位底端物品简称
		FString ShortTitle = Meta.DisplayName.ToString();
		if (ShortTitle.Len() > 6)
		{
			ShortTitle = ShortTitle.Left(6) + TEXT("…");
		}
		HUD->DrawText(ShortTitle, bIsSelected ? GoldTitle : FLinearColor(0.88f, 0.91f, 0.96f), SX + 8.0f, SY + 74.0f, nullptr, 0.78f);
	}

	// ==============================================================
	// 右栏 (410px): 商业化物品详情检视面板（大占位图标 + 元数据 + 详细描述 + 动作按钮）
	// ==============================================================
	const float InspX = GridPanelX + GridPanelW + 14.0f;
	const float InspW = ModalW - (InspX - ModalX) - 18.0f;
	HUD->DrawRect(SubPanelBg, InspX, BodyY, InspW, BodyH);
	HUD->DrawLine(InspX, BodyY, InspX + InspW, BodyY, GoldBorder, 1.2f);

	if (Inv && Inv->Stacks.IsValidIndex(HUD->SelectedInventorySlotIndex))
	{
		const FCWItemStack& SelStack = Inv->Stacks[HUD->SelectedInventorySlotIndex];
		const FCWItemMetadata SelMeta = FCWItemUtils::GetItemMetadata(SelStack.ItemID);
		const FLinearColor SelRarityCol = GetRarityColor(SelMeta.Rarity);

		// 顶部放大占位图标 + 标题栏
		const float BigIconSize = 78.0f;
		const float BIX = InspX + 18.0f;
		const float BIY = BodyY + 18.0f;
		// 检视大图标：2D-12 选中金框槽 + 2D-02 图标 78×78；缺图回退纯色框 + 单字
		if (!HUD->DrawUIKitBrush(TEXT("UI_Slot_Selected"), BIX, BIY, BigIconSize, BigIconSize))
		{
			HUD->DrawRect(FLinearColor(SelMeta.IconColor.R * 0.25f, SelMeta.IconColor.G * 0.25f, SelMeta.IconColor.B * 0.25f, 0.98f), BIX, BIY, BigIconSize, BigIconSize);
			HUD->DrawLine(BIX, BIY, BIX + BigIconSize, BIY, SelRarityCol, 2.0f);
			HUD->DrawLine(BIX, BIY + BigIconSize, BIX + BigIconSize, BIY + BigIconSize, SelRarityCol, 2.0f);
			HUD->DrawLine(BIX, BIY, BIX, BIY + BigIconSize, SelRarityCol, 2.0f);
			HUD->DrawLine(BIX + BigIconSize, BIY, BIX + BigIconSize, BIY + BigIconSize, SelRarityCol, 2.0f);
		}
		if (!HUD->DrawUIKitIcon(CWUIKitMap::ItemIcon(SelStack.ItemID), BIX + 5.0f, BIY + 5.0f,
				BigIconSize - 10.0f, BigIconSize - 10.0f))
		{
			HUD->DrawText(SelMeta.IconGlyph, SelMeta.IconColor, BIX + 20.0f, BIY + 15.0f, nullptr, 2.15f);
		}

		const float TitleX = BIX + BigIconSize + 16.0f;
		HUD->DrawText(SelMeta.DisplayName.ToString(), SelRarityCol, TitleX, BIY + 4.0f, nullptr, 1.15f);
		HUD->DrawText(FString::Printf(TEXT("%s  ·  %s"), GetRarityLabel(SelMeta.Rarity), GetCategoryLabel(SelMeta.Category)),
			FLinearColor(0.72f, 0.78f, 0.88f), TitleX, BIY + 32.0f, nullptr, 0.84f);
		if (SelStack.bIsStolen)
		{
			HUD->DrawRect(FLinearColor(0.68f, 0.14f, 0.16f, 0.92f), TitleX, BIY + 54.0f, 210.0f, 22.0f);
			HUD->DrawText(FString::Printf(TEXT("⚠ 脏物（原主: %s）"), *SelStack.OriginalOwnerID.ToString()),
				FLinearColor::White, TitleX + 8.0f, BIY + 57.0f, nullptr, 0.76f);
		}

		// 数值参数格
		float InfoY = BIY + BigIconSize + 18.0f;
		HUD->DrawLine(InspX + 16.0f, InfoY, InspX + InspW - 16.0f, InfoY, FLinearColor(0.24f, 0.30f, 0.42f, 0.8f), 1.0f);
		InfoY += 12.0f;
		HUD->DrawRect(FLinearColor(0.032f, 0.044f, 0.066f, 0.90f), InspX + 16.0f, InfoY, InspW - 32.0f, 44.0f);
		HUD->DrawText(FString::Printf(TEXT("持有数量: %d    |    单重: %.1f kg    |    总重: %.1f kg"),
			SelStack.Count, SelStack.UnitWeight, SelStack.UnitWeight * SelStack.Count),
			FLinearColor(0.86f, 0.90f, 0.95f), InspX + 26.0f, InfoY + 6.0f, nullptr, 0.80f);
		HUD->DrawText(FString::Printf(TEXT("估值单价: %d 枚    |    总估值: %d 枚    |    可交涉筹码: %s"),
			SelStack.UnitValue, SelStack.UnitValue * SelStack.Count,
			(SelMeta.Category == ECWItemCategory::Consumable) ? TEXT("常规补给") : TEXT("是")),
			FLinearColor(0.92f, 0.82f, 0.46f), InspX + 26.0f, InfoY + 24.0f, nullptr, 0.78f);

		// 物品详细描述区
		InfoY += 56.0f;
		HUD->DrawText(TEXT("◆ 物品详述与因果用途"), GoldTitle, InspX + 18.0f, InfoY, nullptr, 0.90f);
		InfoY += 24.0f;
		HUD->DrawWrappedText(SelMeta.Description.ToString(), FLinearColor(0.88f, 0.91f, 0.96f),
			InspX + 18.0f, InfoY, InspW - 36.0f, 24.0f, 0.92f);

		// 底部操作按钮区
		const float BtnY = BodyY + BodyH - 50.0f;
		const float DropW = 148.0f;
		const float DropH = 34.0f;
		const float DropX = InspX + InspW - DropW - 18.0f;
		HUD->InventoryInspectorDropRect = FBox2D(FVector2D(DropX, BtnY), FVector2D(DropX + DropW, BtnY + DropH));
		const bool bDropHov = (HUD->HoveredDropItemIndex == HUD->SelectedInventorySlotIndex);
		HUD->DrawRect(bDropHov ? FLinearColor(0.76f, 0.24f, 0.18f, 0.96f) : FLinearColor(0.24f, 0.14f, 0.16f, 0.92f), DropX, BtnY, DropW, DropH);
		HUD->DrawLine(DropX, BtnY, DropX + DropW, BtnY, FLinearColor(0.85f, 0.40f, 0.35f), 1.0f);
		HUD->DrawText(TEXT("丢弃 1 件 [R]"), FLinearColor::White, DropX + 26.0f, BtnY + 8.0f, nullptr, 0.88f);

		if (SelMeta.bUsable)
		{
			const float UseW = 192.0f;
			const float UseH = 34.0f;
			const float UseX = InspX + 18.0f;
			HUD->InventoryInspectorUseRect = FBox2D(FVector2D(UseX, BtnY), FVector2D(UseX + UseW, BtnY + UseH));
			const bool bUseHov = (HUD->HoveredUseItemIndex == HUD->SelectedInventorySlotIndex);
			const FLinearColor UseBg = SelMeta.bReadable
				? (bUseHov ? FLinearColor(0.82f, 0.60f, 0.16f, 0.98f) : FLinearColor(0.46f, 0.34f, 0.12f, 0.94f))
				: (bUseHov ? FLinearColor(0.20f, 0.70f, 0.36f, 0.98f) : FLinearColor(0.14f, 0.44f, 0.24f, 0.94f));
			HUD->DrawRect(UseBg, UseX, BtnY, UseW, UseH);
			HUD->DrawLine(UseX, BtnY, UseX + UseW, BtnY, GoldTitle, 1.2f);
			const TCHAR* ActionLabel = SelMeta.bReadable ? TEXT("研读全文")
				: (SelStack.ItemID == FName(TEXT("Item_SedativeVial")) ? TEXT("自主鉴毒 / 审视") : TEXT("使用 / 消耗"));
			HUD->DrawText(ActionLabel, FLinearColor::White, UseX + 46.0f, BtnY + 8.0f, nullptr, 0.90f);
		}
	}
	else
	{
		HUD->DrawText(TEXT("该分类下行囊空空如也\n\n在场景中对准物件按 [E] 拾取，或切换上方物品分类筛选。"),
			FLinearColor(0.62f, 0.68f, 0.78f), InspX + 24.0f, BodyY + 48.0f, nullptr, 0.92f);
	}

	HUD->DrawText(TEXT("[I/Tab] 关闭行囊  ·  [K] 切换角色属性档案  ·  点击槽位检视物品详述与图标"),
		FLinearColor(0.68f, 0.74f, 0.82f), ModalX + 20.0f, ModalY + ModalH - 22.0f, nullptr, 0.86f);
}


void UCWHUDInventoryOverlay::OpenDocumentReader(ACWHUD* HUD, const FText& InTitle, const FText& InBody)
{
	if (!HUD) { return; }

	HUD->bIsReadingDocument = true;
	HUD->ActiveDocumentTitle = InTitle;
	HUD->ActiveDocumentBody = InBody;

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


void UCWHUDInventoryOverlay::CloseDocumentReader(ACWHUD* HUD)
{
	if (!HUD) { return; }

	HUD->bIsReadingDocument = false;
	HUD->bDocumentCloseHovered = false;
	HUD->LastUIClosedTime = FPlatformTime::Seconds();

	if (APlayerController* PC = HUD->GetOwningPlayerController())
	{
		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PC->GetPawn()))
		{
			PlayerChar->NotifyUIClosed();
		}

		if (HUD->bIsInventoryActive)
		{
			PC->bShowMouseCursor = true;
			PC->bEnableClickEvents = true;
			PC->bEnableMouseOverEvents = true;
			FInputModeGameAndUI InputMode;
			InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			InputMode.SetHideCursorDuringCapture(false);
			PC->SetInputMode(InputMode);
		}
		else
		{
			PC->bShowMouseCursor = false;
			FInputModeGameOnly InputMode;
			PC->SetInputMode(InputMode);
		}
	}
}


void UCWHUDInventoryOverlay::DrawDocumentReaderModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	if (!HUD->bIsReadingDocument) return;

	const float ModalW = 740.0f;
	const float ModalH = 500.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	// Backdrop shadow
	HUD->DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.80f), ModalX + 8.0f, ModalY + 8.0f, ModalW, ModalH);

	// 木铜外框（2D-11 UI_Panel_DocFrame，中空 9-slice）；缺图回退深褐底 + 四边线
	const bool bDocFrameTex = HUD->DrawUIKitBrush(TEXT("UI_Panel_DocFrame"), ModalX, ModalY, ModalW, ModalH);
	if (!bDocFrameTex)
	{
		HUD->DrawRect(FLinearColor(0.10f, 0.08f, 0.06f, 0.98f), ModalX, ModalY, ModalW, ModalH);
		HUD->DrawLine(ModalX + 6.0f, ModalY + 6.0f, ModalX + ModalW - 6.0f, ModalY + 6.0f, FLinearColor(0.55f, 0.38f, 0.18f, 0.95f), 3.0f);
		HUD->DrawLine(ModalX + 6.0f, ModalY + ModalH - 6.0f, ModalX + ModalW - 6.0f, ModalY + ModalH - 6.0f, FLinearColor(0.55f, 0.38f, 0.18f, 0.95f), 3.0f);
		HUD->DrawLine(ModalX + 6.0f, ModalY + 6.0f, ModalX + 6.0f, ModalY + ModalH - 6.0f, FLinearColor(0.55f, 0.38f, 0.18f, 0.95f), 3.0f);
		HUD->DrawLine(ModalX + ModalW - 6.0f, ModalY + 6.0f, ModalX + ModalW - 6.0f, ModalY + ModalH - 6.0f, FLinearColor(0.55f, 0.38f, 0.18f, 0.95f), 3.0f);
	}

	// 羊皮纸底图：2D-03 按文书标题挑一张（中央大面积留白，供深棕正文叠加）
	const float PaperInset = bDocFrameTex ? 26.0f : 6.0f;
	const FName ParchmentId = CWUIKitMap::ParchmentForTitle(HUD->ActiveDocumentTitle.ToString());
	if (!HUD->DrawUIKitTexture(ParchmentId,
			ModalX + PaperInset, ModalY + PaperInset,
			ModalW - PaperInset * 2.0f, ModalH - PaperInset * 2.0f,
			FLinearColor(1.0f, 1.0f, 1.0f, 0.96f)))
	{
		HUD->DrawRect(FLinearColor(0.92f, 0.87f, 0.74f, 0.95f), ModalX + PaperInset, ModalY + PaperInset,
			ModalW - PaperInset * 2.0f, ModalH - PaperInset * 2.0f);
	}

	// Header Seal Banner
	HUD->DrawText(HUD->ActiveDocumentTitle.ToString(), FLinearColor(0.28f, 0.12f, 0.05f), ModalX + 28.0f, ModalY + 22.0f, nullptr, 1.15f);
	if (UWorld* World = HUD->GetWorld())
	{
		// [P1-4] 每帧热路径：改走空间网格邻域查询（威胁判定半径 3000cm）
		const APlayerController* OwningPC = HUD->GetOwningPlayerController();
		APawn* PlayerPawn = OwningPC ? OwningPC->GetPawn() : nullptr;
		const FVector ThreatOrigin = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector::ZeroVector;
		if (UCWSpatialRegistrySubsystem* Spatial = UCWSpatialRegistrySubsystem::Get(World))
		{
			TArray<ACWNPCCharacter*> NearbyNPCs;
			Spatial->QueryNPCsInRadius(ThreatOrigin, 3000.0f, NearbyNPCs, /*bAliveOnly*/ true);
			for (ACWNPCCharacter* NPC : NearbyNPCs)
			{
				if (NPC && NPC->GetCWAIController() && NPC->GetCWAIController()->GetAlertLevel() == ECWAlertLevel::Hostile)
				{
					HUD->DrawText(TEXT("⚠ 附近存在敌对威胁，请留意自身安全"), FLinearColor(0.75f, 0.10f, 0.10f), ModalX + ModalW - 285.0f, ModalY + 26.0f, nullptr, 0.82f);
					break;
				}
			}
		}
	}
	HUD->DrawLine(ModalX + 28.0f, ModalY + 54.0f, ModalX + ModalW - 28.0f, ModalY + 54.0f, FLinearColor(0.55f, 0.38f, 0.18f, 0.8f), 1.5f);

	// Auto-measure wrapped lines so tall decrees/letters never clip or touch bottom Close button
	TArray<FString> BodyLines;
	HUD->ActiveDocumentBody.ToString().ParseIntoArrayLines(BodyLines);
	const float WrapWidth = ModalW - 64.0f;
	const float LineH = 22.0f;
	float TextY = ModalY + 68.0f;
	const float MaxBottomY = ModalY + ModalH - 68.0f;
	for (const FString& LineStr : BodyLines)
	{
		if (TextY > MaxBottomY)
		{
			break;
		}
		if (LineStr.IsEmpty())
		{
			TextY += 10.0f;
			continue;
		}
		const int32 WrappedCount = HUD->DrawWrappedText(LineStr, FLinearColor(0.18f, 0.12f, 0.07f), ModalX + 32.0f, TextY, WrapWidth, LineH, 0.88f);
		TextY += (FMath::Max(1, WrappedCount) * LineH) + 6.0f;
	}

	// Close Button [✕ 关闭阅读 (Esc)] / [✕ 放回行囊 (Esc)]
	const float CloseW = 180.0f;
	const float CloseH = 38.0f;
	const float CloseX = ModalX + (ModalW - CloseW) * 0.5f;
	const float CloseY = ModalY + ModalH - CloseH - 20.0f;
	HUD->DocumentCloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	// 关闭钮：2D-13 危险按钮皮肤（悬停/常态两态）；缺图回退纯色框
	const FName CloseBtnAsset = HUD->bDocumentCloseHovered ? FName(TEXT("UI_Btn_DangerHover")) : FName(TEXT("UI_Btn_DangerNormal"));
	if (!HUD->DrawUIKitBrush(CloseBtnAsset, CloseX, CloseY, CloseW, CloseH))
	{
		const FLinearColor CloseBgCol = HUD->bDocumentCloseHovered ? FLinearColor(0.85f, 0.25f, 0.18f, 0.95f) : FLinearColor(0.38f, 0.24f, 0.12f, 0.9f);
		HUD->DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
		HUD->DrawLine(CloseX, CloseY, CloseX + CloseW, CloseY, FLinearColor(0.55f, 0.38f, 0.18f, 0.8f), 1.5f);
		HUD->DrawLine(CloseX, CloseY + CloseH, CloseX + CloseW, CloseY + CloseH, FLinearColor(0.55f, 0.38f, 0.18f, 0.8f), 1.5f);
		HUD->DrawLine(CloseX, CloseY, CloseX, CloseY + CloseH, FLinearColor(0.55f, 0.38f, 0.18f, 0.8f), 1.5f);
		HUD->DrawLine(CloseX + CloseW, CloseY, CloseX + CloseW, CloseY + CloseH, FLinearColor(0.55f, 0.38f, 0.18f, 0.8f), 1.5f);
	}

	const FString CloseLabel = HUD->bIsInventoryActive ? TEXT("✕ 放回行囊 [Esc]") : TEXT("✕ 关闭阅读 [Esc]");
	HUD->DrawText(CloseLabel, FLinearColor(0.96f, 0.94f, 0.88f), CloseX + 22.0f, CloseY + 10.0f, nullptr, 0.85f);
}
