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
#include "UI/CWUITheme.h"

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

	const float S = CWUITheme::ComputeUIScale(ScreenWidth, ScreenHeight);

	// 与角色档案 100% 共享的模态尺寸与安全区
	const float ModalW = CWUITheme::SharedModalBaseW * S;
	const float ModalH = CWUITheme::SharedModalBaseH * S;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	const FLinearColor GoldBorder = CWUITheme::GoldBorder;
	const FLinearColor GoldTitle = CWUITheme::GoldTitle;
	const FLinearColor SubPanelBg = CWUITheme::FallbackSubBg;

	const FCWModalChromeLayout L = FCWModalChromeLayout::Build(
		ModalX, ModalY, ModalW, ModalH, 48.0f, 26.0f, 22.0f, 44.0f, S);

	// 1. 全屏暗角 + 统一金框行囊主模态框架
	HUD->DrawRect(CWUITheme::ScreenScrim, 0.f, 0.f, ScreenWidth, ScreenHeight);
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_ModalGold"), ModalX, ModalY, ModalW, ModalH,
			CWUITheme::SpriteNormal, CWUITheme::ModalMaxCornerPx))
	{
		HUD->DrawRect(CWUITheme::FallbackPanelBg, ModalX, ModalY, ModalW, ModalH);
		HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	}

	// 2. 顶部横幅与等宽双页签（角色档案未激活 / 随身行囊激活）
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_HeaderBanner"), L.BannerX, L.BannerY, L.BannerW, L.BannerH,
			CWUITheme::SpriteNormal, 14.0f * S))
	{
		HUD->DrawRect(CWUITheme::FallbackCardBg, L.BannerX, L.BannerY, L.BannerW, L.BannerH);
		HUD->DrawLine(L.BannerX, L.BannerY + L.BannerH, L.BannerX + L.BannerW, L.BannerY + L.BannerH, GoldBorder, 1.5f);
	}

	const float TabH = 28.0f * S;
	const float TabW = 150.0f * S;
	const float TabY = L.BannerY + (L.BannerH - TabH) * 0.5f;
	const float CharTabX = L.HeaderLeftX;
	HUD->InventorySwitchToCharSheetRect = FBox2D(FVector2D(CharTabX, TabY), FVector2D(CharTabX + TabW, TabY + TabH));
	if (!HUD->DrawUIKitBrush(TEXT("UI_Tab_NavInactive"), CharTabX, TabY, TabW, TabH,
			CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		HUD->DrawRect(CWUITheme::FallbackCardBg, CharTabX, TabY, TabW, TabH);
		HUD->DrawLine(CharTabX, TabY, CharTabX + TabW, TabY, CWUITheme::HairlineDivider, 1.0f);
	}
	HUD->DrawTextCentered(TEXT("角色档案 [K]"), CWUITheme::TextSecondary, CharTabX, TabY, TabW, TabH, 0.94f * S, true);

	const float InvTabX = CharTabX + TabW + 10.0f * S;
	if (!HUD->DrawUIKitBrush(TEXT("UI_Tab_NavActive"), InvTabX, TabY, TabW, TabH,
			CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		HUD->DrawRect(FLinearColor(0.56f, 0.42f, 0.14f, 0.96f), InvTabX, TabY, TabW, TabH);
		HUD->DrawLine(InvTabX, TabY, InvTabX + TabW, TabY, GoldTitle, 1.6f);
	}
	HUD->DrawTextCentered(TEXT("随身行囊 [I]"), CWUITheme::TextPrimary, InvTabX, TabY, TabW, TabH, 0.94f * S, true);

	const float CloseW = 112.0f * S;
	const float CloseH = TabH;
	const float CloseX = L.HeaderRightX - CloseW;
	HUD->CloseButtonRect = FBox2D(FVector2D(CloseX, TabY), FVector2D(CloseX + CloseW, TabY + CloseH));
	const FName CloseAsset = HUD->bCloseButtonHovered ? FName(TEXT("UI_Btn_DangerHover")) : FName(TEXT("UI_Btn_DangerNormal"));
	if (!HUD->DrawUIKitBrush(CloseAsset, CloseX, TabY, CloseW, CloseH,
			HUD->bCloseButtonHovered ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		HUD->DrawRect(HUD->bCloseButtonHovered ? CWUITheme::VitalDanger : CWUITheme::FallbackCardBg, CloseX, TabY, CloseW, CloseH);
	}
	HUD->DrawTextCentered(TEXT("✕ 关闭 [Esc]"), CWUITheme::TextPrimary, CloseX, TabY, CloseW, CloseH, 0.90f * S, true);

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

	// 货币 / 负重：右对齐到关闭按钮左侧，数值列不与页签争抢空间
	const FString WealthText = FString::Printf(TEXT("银币 %d   ·   负重 %.1f / %.1f kg%s"),
		CoinsCount, CurW, MaxW, bOver ? TEXT(" (已超重!)") : TEXT(""));
	HUD->DrawTextRightAligned(WealthText, bOver ? CWUITheme::VitalDanger : GoldTitle,
		CloseX - 16.0f * S, TabY + (TabH - 16.0f * S) * 0.5f, 0.88f * S, true);

	// 3. 物品大类筛选标签栏（去蓝统一：选中态使用哑金高亮线皮肤）
	const float FilterY = L.ContentY;
	const float FilterH = 26.0f * S;
	static const TCHAR* FilterNames[5] = { TEXT("全部物品"), TEXT("药剂补给"), TEXT("文书密信"), TEXT("物证钥匙"), TEXT("财货器具") };
	HUD->InventoryCategoryTabRects.Empty();
	float FilterX = L.ContentX;
	for (int32 f = 0; f < 5; ++f)
	{
		const float FW = 108.0f * S;
		HUD->InventoryCategoryTabRects.Add(FBox2D(FVector2D(FilterX, FilterY), FVector2D(FilterX + FW, FilterY + FilterH)));
		const bool bCatSel = (HUD->InventoryCategoryFilter == f);
		const FName FilterAsset = bCatSel ? FName(TEXT("UI_Tab_FilterSelected")) : FName(TEXT("UI_Tab_NavInactive"));
		if (!HUD->DrawUIKitBrush(FilterAsset, FilterX, FilterY, FW, FilterH,
				CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
		{
			HUD->DrawRect(bCatSel ? CWUITheme::FallbackCardHover : CWUITheme::FallbackCardBg, FilterX, FilterY, FW, FilterH);
			HUD->DrawLine(FilterX, FilterY + FilterH, FilterX + FW, FilterY + FilterH,
				bCatSel ? CWUITheme::AntiqueBrass : CWUITheme::HairlineDivider, bCatSel ? 2.0f : 1.0f);
		}
		HUD->DrawTextCentered(FilterNames[f], bCatSel ? GoldTitle : CWUITheme::TextSecondary,
			FilterX, FilterY, FW, FilterH, 0.84f * S, true);
		FilterX += FW + 8.0f * S;
	}

	const float BodyY = FilterY + FilterH + 8.0f * S;
	const float BodyH = FMath::Max(120.0f * S, (L.ContentY + L.ContentH) - BodyY);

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
		case ECWItemRarity::KeyItem:  return FLinearColor(0.80f, 0.63f, 0.28f, 1.0f);
		case ECWItemRarity::Rare:     return FLinearColor(0.30f, 0.56f, 0.74f, 1.0f);
		case ECWItemRarity::Uncommon: return FLinearColor(0.24f, 0.58f, 0.38f, 1.0f);
		default:                      return CWUITheme::TextPrimary;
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
	// 左栏：5x4 物品槽位网格（动态列宽、左右对称居中）
	// ==============================================================
	const float GridPanelX = L.ContentX;
	const float GridPanelW = 574.0f * S;
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_SubContainer"), GridPanelX, BodyY, GridPanelW, BodyH,
			CWUITheme::SpriteNormal, CWUITheme::CardMaxCornerPx))
	{
		HUD->DrawRect(SubPanelBg, GridPanelX, BodyY, GridPanelW, BodyH);
		HUD->DrawLine(GridPanelX, BodyY, GridPanelX + GridPanelW, BodyY, GoldBorder, 1.2f);
	}

	HUD->InventorySlotRects.Empty();
	HUD->InventorySlotBackingIndices.Empty();
	HUD->InventoryDropButtonRects.Empty();
	HUD->InventoryUseButtonRects.Empty();
	HUD->InventoryInspectorUseRect = FBox2D();
	HUD->InventoryInspectorDropRect = FBox2D();
	HUD->InventoryInspectorSlotIndex = HUD->SelectedInventorySlotIndex;

	const int32 GridCols = 5;
	const int32 GridRows = 4;
	const float GridPadX = 17.0f * S;
	const float SlotGapX = 10.0f * S;
	const float SlotGapY = 8.0f * S;
	const float SlotW = (GridPanelW - GridPadX * 2.0f - SlotGapX * (GridCols - 1)) / GridCols;
	const float SlotH = 90.0f * S;
	const float GridOriginX = GridPanelX + GridPadX;
	const float GridOriginY = BodyY + 14.0f * S;

	// 槽位内部垂直分区：上部 62% 图标区 + 底部 22*S 文字安全带（距下金边 ≥5*S）
	const float SlotIconAreaH = SlotH * 0.62f;
	const float SlotTextBandH = 22.0f * S;
	const float SlotTextClearance = 5.0f * S;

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
			// 空格位：柔和暗化，避免抢走有物槽位的视觉焦点
			if (!HUD->DrawUIKitBrush(TEXT("UI_Slot_Empty"), SX, SY, SlotW, SlotH,
					FLinearColor(0.72f, 0.75f, 0.80f, 0.90f)))
			{
				HUD->DrawRect(FLinearColor(0.025f, 0.033f, 0.052f, 0.72f), SX, SY, SlotW, SlotH);
				HUD->DrawLine(SX, SY, SX + SlotW, SY, CWUITheme::HairlineDivider, 1.0f);
				HUD->DrawLine(SX, SY + SlotH, SX + SlotW, SY + SlotH, CWUITheme::HairlineDivider, 1.0f);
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
		const FLinearColor RimCol = bIsSelected ? GoldTitle : (bIsHovered ? CWUITheme::TextPrimary : RarityCol);
		const float RimThick = (bIsSelected ? 2.2f : 1.3f) * S;

		// 槽位：选中态用金框槽，其余按稀有度预合成底板
		const FName SlotAsset = bIsSelected
			? FName(TEXT("UI_Slot_Selected"))
			: (Meta.Rarity == ECWItemRarity::KeyItem ? FName(TEXT("CMP_Slot_KeyItem"))
				: Meta.Rarity == ECWItemRarity::Uncommon ? FName(TEXT("CMP_Slot_Uncommon"))
				: Meta.Rarity == ECWItemRarity::Rare ? FName(TEXT("CMP_Slot_Rare"))
				: FName(TEXT("CMP_Slot_Common")));
		if (!HUD->DrawUIKitBrush(SlotAsset, SX, SY, SlotW, SlotH,
				bIsSelected ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal))
		{
			HUD->DrawRect(SlotBg, SX, SY, SlotW, SlotH);
			HUD->DrawLine(SX, SY, SX + SlotW, SY, RimCol, RimThick);
			HUD->DrawLine(SX, SY + SlotH, SX + SlotW, SY + SlotH, RimCol, RimThick);
			HUD->DrawLine(SX, SY, SX, SY + SlotH, RimCol, RimThick);
			HUD->DrawLine(SX + SlotW, SY, SX + SlotW, SY + SlotH, RimCol, RimThick);
		}

		// 物品图标：居中落在上部 62% 图标区内，不顶上框
		const float IconBoxSize = FMath::Min(50.0f * S, SlotIconAreaH - 12.0f * S);
		const float IX = SX + (SlotW - IconBoxSize) * 0.5f;
		const float IY = SY + (SlotIconAreaH - IconBoxSize) * 0.5f;
		if (!HUD->DrawUIKitIcon(CWUIKitMap::ItemIcon(Stack.ItemID), IX, IY, IconBoxSize, IconBoxSize))
		{
			HUD->DrawRect(FLinearColor(Meta.IconColor.R * 0.28f, Meta.IconColor.G * 0.28f, Meta.IconColor.B * 0.28f, 0.96f), IX, IY, IconBoxSize, IconBoxSize);
			HUD->DrawLine(IX, IY, IX + IconBoxSize, IY, Meta.IconColor, 1.4f);
			HUD->DrawLine(IX, IY + IconBoxSize, IX + IconBoxSize, IY + IconBoxSize, Meta.IconColor, 1.4f);
			HUD->DrawLine(IX, IY, IX, IY + IconBoxSize, Meta.IconColor, 1.4f);
			HUD->DrawLine(IX + IconBoxSize, IY, IX + IconBoxSize, IY + IconBoxSize, Meta.IconColor, 1.4f);
			HUD->DrawTextCentered(Meta.IconGlyph, Meta.IconColor, IX, IY, IconBoxSize, IconBoxSize, 1.45f * S, false);
		}

		// 左上角赃物标记
		if (Stack.bIsStolen)
		{
			if (!HUD->DrawUIKitIconSize(TEXT("UI_Stolen"), SX + 4.0f * S, SY + 4.0f * S, 20.0f * S))
			{
				HUD->DrawRect(FLinearColor(0.56f, 0.10f, 0.08f, 0.95f), SX + 4.0f * S, SY + 4.0f * S, 20.0f * S, 18.0f * S);
				HUD->DrawTextCentered(TEXT("赃"), CWUITheme::TextPrimary, SX + 4.0f * S, SY + 4.0f * S, 20.0f * S, 18.0f * S, 0.70f * S, false);
			}
		}

		// 图标右下角轻量堆叠数（不遮挡底部文字带）
		if (Stack.Count > 1)
		{
			const FString CountStr = FString::Printf(TEXT("×%d"), Stack.Count);
			float CountW = 0.0f, CountH = 0.0f;
			HUD->GetTextSize(CountStr, CountW, CountH, nullptr, 0.72f * S);
			const float BadgeW = CountW + 8.0f * S;
			const float BadgeH = 15.0f * S;
			const float BadgeX = IX + IconBoxSize - BadgeW + 2.0f * S;
			const float BadgeY = IY + IconBoxSize - BadgeH + 2.0f * S;
			HUD->DrawRect(FLinearColor(0.012f, 0.016f, 0.025f, 0.86f), BadgeX, BadgeY, BadgeW, BadgeH);
			HUD->DrawTextCentered(CountStr, GoldTitle, BadgeX, BadgeY, BadgeW, BadgeH, 0.72f * S, false);
		}

		// 底部独立文字安全带：物品简称水平居中，绝不压下金边
		const float BandY = SY + SlotH - SlotTextClearance - SlotTextBandH;
		const FString ShortTitle = HUD->FitTextToWidth(Meta.DisplayName.ToString(), SlotW - 12.0f * S, 0.76f * S);
		HUD->DrawTextCentered(ShortTitle, bIsSelected ? GoldTitle : CWUITheme::TextPrimary,
			SX + 6.0f * S, BandY, SlotW - 12.0f * S, SlotTextBandH, 0.76f * S, true);
	}

	// ==============================================================
	// 右栏：物品详情检视面板
	// ==============================================================
	const float InspX = GridPanelX + GridPanelW + 14.0f * S;
	const float InspW = (L.ContentX + L.ContentW) - InspX;
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_SubContainer"), InspX, BodyY, InspW, BodyH,
			CWUITheme::SpriteNormal, CWUITheme::CardMaxCornerPx))
	{
		HUD->DrawRect(SubPanelBg, InspX, BodyY, InspW, BodyH);
		HUD->DrawLine(InspX, BodyY, InspX + InspW, BodyY, GoldBorder, 1.2f);
	}

	if (Inv && Inv->Stacks.IsValidIndex(HUD->SelectedInventorySlotIndex))
	{
		const FCWItemStack& SelStack = Inv->Stacks[HUD->SelectedInventorySlotIndex];
		const FCWItemMetadata SelMeta = FCWItemUtils::GetItemMetadata(SelStack.ItemID);
		const FLinearColor SelRarityCol = GetRarityColor(SelMeta.Rarity);

		// 顶部放大占位图标 + 标题栏
		const float BigIconSize = 78.0f * S;
		const float BIX = InspX + 18.0f * S;
		const float BIY = BodyY + 18.0f * S;
		if (!HUD->DrawUIKitBrush(TEXT("UI_Slot_Selected"), BIX, BIY, BigIconSize, BigIconSize))
		{
			HUD->DrawRect(FLinearColor(SelMeta.IconColor.R * 0.25f, SelMeta.IconColor.G * 0.25f, SelMeta.IconColor.B * 0.25f, 0.98f), BIX, BIY, BigIconSize, BigIconSize);
			HUD->DrawLine(BIX, BIY, BIX + BigIconSize, BIY, SelRarityCol, 2.0f);
			HUD->DrawLine(BIX, BIY + BigIconSize, BIX + BigIconSize, BIY + BigIconSize, SelRarityCol, 2.0f);
			HUD->DrawLine(BIX, BIY, BIX, BIY + BigIconSize, SelRarityCol, 2.0f);
			HUD->DrawLine(BIX + BigIconSize, BIY, BIX + BigIconSize, BIY + BigIconSize, SelRarityCol, 2.0f);
		}
		if (!HUD->DrawUIKitIcon(CWUIKitMap::ItemIcon(SelStack.ItemID), BIX + 5.0f * S, BIY + 5.0f * S,
				BigIconSize - 10.0f * S, BigIconSize - 10.0f * S))
		{
			HUD->DrawTextCentered(SelMeta.IconGlyph, SelMeta.IconColor, BIX, BIY, BigIconSize, BigIconSize, 2.0f * S, false);
		}

		const float TitleX = BIX + BigIconSize + 16.0f * S;
		const float TitleMaxW = InspX + InspW - 18.0f * S - TitleX;
		// 普通品质标题使用高对比羊皮纸白（修复暗灰低对比 Bug）
		HUD->DrawShadowedText(HUD->FitTextToWidth(SelMeta.DisplayName.ToString(), TitleMaxW, 1.12f * S),
			SelRarityCol, TitleX, BIY + 4.0f * S, 1.12f * S, 1.2f * S);
		HUD->DrawShadowedText(HUD->FitTextToWidth(FString::Printf(TEXT("%s  ·  %s"),
			GetRarityLabel(SelMeta.Rarity), GetCategoryLabel(SelMeta.Category)), TitleMaxW, 0.82f * S),
			CWUITheme::TextSecondary, TitleX, BIY + 32.0f * S, 0.82f * S, 1.0f * S);
		if (SelStack.bIsStolen)
		{
			const float AlertW = FMath::Min(216.0f * S, TitleMaxW);
			if (!HUD->DrawUIKitBrush(TEXT("UI_Box_AlertRed"), TitleX, BIY + 54.0f * S, AlertW, 22.0f * S,
					CWUITheme::SpriteNormal, 10.0f * S))
			{
				HUD->DrawRect(FLinearColor(0.32f, 0.06f, 0.06f, 0.92f), TitleX, BIY + 54.0f * S, AlertW, 22.0f * S);
			}
			HUD->DrawShadowedText(HUD->FitTextToWidth(FString::Printf(TEXT("⚠ 赃物（原主: %s）"), *SelStack.OriginalOwnerID.ToString()),
				AlertW - 20.0f * S, 0.74f * S), CWUITheme::TextPrimary, TitleX + 10.0f * S, BIY + 57.0f * S, 0.74f * S, 1.0f * S);
		}

		// 参数表：2 列 × 3 行键值网格卡片（标签左对齐柔和色，数值右对齐高对比）
		float InfoY = BIY + BigIconSize + 16.0f * S;
		HUD->DrawLine(InspX + 16.0f * S, InfoY, InspX + InspW - 16.0f * S, InfoY, CWUITheme::HairlineDivider, 1.0f);
		InfoY += 10.0f * S;

		const float GridCardX = InspX + 16.0f * S;
		const float GridCardW = InspW - 32.0f * S;
		const float GridRowH = 20.0f * S;
		const float GridCardH = GridRowH * 3.0f + 12.0f * S;
		if (!HUD->DrawUIKitBrush(TEXT("UI_Row_ListCard"), GridCardX, InfoY, GridCardW, GridCardH,
				CWUITheme::SpriteSubtle, 12.0f * S))
		{
			HUD->DrawRect(CWUITheme::FallbackCardBg, GridCardX, InfoY, GridCardW, GridCardH);
		}

		// 单重精度：极轻物品用两位小数，避免出现 "单重 0.0 kg / 总重 0.8 kg" 的矛盾
		const bool bTinyWeight = (SelStack.UnitWeight > 0.0f && SelStack.UnitWeight < 0.1f);
		const FString UnitWeightStr = bTinyWeight
			? FString::Printf(TEXT("%.2f kg"), SelStack.UnitWeight)
			: FString::Printf(TEXT("%.1f kg"), SelStack.UnitWeight);

		struct FKeyValue
		{
			const TCHAR* Label;
			FString Value;
			FLinearColor ValueColor;
		};
		const FKeyValue Cells[6] = {
			{ TEXT("持有数量"), FString::Printf(TEXT("%d 件"), SelStack.Count), CWUITheme::TextPrimary },
			{ TEXT("单件重量"), UnitWeightStr, CWUITheme::TextPrimary },
			{ TEXT("堆叠总重"), FString::Printf(TEXT("%.2f kg"), SelStack.UnitWeight * SelStack.Count), CWUITheme::TextPrimary },
			{ TEXT("估值单价"), FString::Printf(TEXT("%d 枚"), SelStack.UnitValue), GoldTitle },
			{ TEXT("总估值"), FString::Printf(TEXT("%d 枚"), SelStack.UnitValue * SelStack.Count), GoldTitle },
			{ TEXT("可交涉筹码"), (SelMeta.Category == ECWItemCategory::Consumable) ? TEXT("常规补给") : TEXT("是"), CWUITheme::TextPrimary }
		};

		const float CellW = (GridCardW - 24.0f * S) * 0.5f;
		for (int32 Cell = 0; Cell < 6; ++Cell)
		{
			const int32 CellCol = Cell % 2;
			const int32 CellRow = Cell / 2;
			const float CellX = GridCardX + 12.0f * S + CellCol * CellW;
			const float CellY = InfoY + 6.0f * S + CellRow * GridRowH;
			HUD->DrawText(Cells[Cell].Label, CWUITheme::TextMuted, CellX, CellY, nullptr, 0.76f * S);
			HUD->DrawTextRightAligned(Cells[Cell].Value, Cells[Cell].ValueColor, CellX + CellW - 12.0f * S, CellY, 0.78f * S, false);
		}

		// 物品详细描述区
		InfoY += GridCardH + 12.0f * S;
		HUD->DrawShadowedText(TEXT("◆ 物品详述与因果用途"), GoldTitle, InspX + 18.0f * S, InfoY, 0.88f * S, 1.0f * S);
		InfoY += 22.0f * S;
		HUD->DrawWrappedText(SelMeta.Description.ToString(), CWUITheme::TextPrimary,
			InspX + 18.0f * S, InfoY, InspW - 36.0f * S, 22.0f * S, 0.88f * S);

		// 底部操作栏：先用细分隔线独立分区，再排按钮
		const float BtnH = 34.0f * S;
		const float BtnY = BodyY + BodyH - BtnH - 16.0f * S;
		HUD->DrawLine(InspX + 16.0f * S, BtnY - 12.0f * S, InspX + InspW - 16.0f * S, BtnY - 12.0f * S,
			CWUITheme::HairlineDivider, 1.0f);

		const float DropW = 148.0f * S;
		const float DropX = InspX + InspW - DropW - 18.0f * S;
		HUD->InventoryInspectorDropRect = FBox2D(FVector2D(DropX, BtnY), FVector2D(DropX + DropW, BtnY + BtnH));
		const bool bDropHov = (HUD->HoveredDropItemIndex == HUD->SelectedInventorySlotIndex);
		const FName DropAsset = bDropHov ? FName(TEXT("UI_Btn_DangerHover")) : FName(TEXT("UI_Btn_DangerNormal"));
		if (!HUD->DrawUIKitBrush(DropAsset, DropX, BtnY, DropW, BtnH,
				bDropHov ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
		{
			HUD->DrawRect(bDropHov ? CWUITheme::VitalDanger : CWUITheme::FallbackCardBg, DropX, BtnY, DropW, BtnH);
			HUD->DrawLine(DropX, BtnY, DropX + DropW, BtnY, CWUITheme::VitalDanger, 1.0f);
		}
		HUD->DrawTextCentered(TEXT("丢弃 1 件 [R]"), CWUITheme::TextPrimary, DropX, BtnY, DropW, BtnH, 0.86f * S, true);

		if (SelMeta.bUsable)
		{
			const float UseW = 186.0f * S;
			const float UseX = InspX + 18.0f * S;
			HUD->InventoryInspectorUseRect = FBox2D(FVector2D(UseX, BtnY), FVector2D(UseX + UseW, BtnY + BtnH));
			const bool bUseHov = (HUD->HoveredUseItemIndex == HUD->SelectedInventorySlotIndex);
			const FName UseAsset = SelMeta.bReadable
				? (bUseHov ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_PrimaryNormal")))
				: (bUseHov ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_ActionPositive")));
			if (!HUD->DrawUIKitBrush(UseAsset, UseX, BtnY, UseW, BtnH,
					bUseHov ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
			{
				HUD->DrawRect(bUseHov ? CWUITheme::GoldBorder : CWUITheme::VitalAP, UseX, BtnY, UseW, BtnH);
				HUD->DrawLine(UseX, BtnY, UseX + UseW, BtnY, GoldTitle, 1.2f);
			}
			const TCHAR* ActionLabel = SelMeta.bReadable ? TEXT("研读全文")
				: (SelStack.ItemID == FName(TEXT("Item_SedativeVial")) ? TEXT("自主鉴毒 / 审视") : TEXT("使用 / 消耗"));
			HUD->DrawTextCentered(ActionLabel, CWUITheme::TextPrimary, UseX, BtnY, UseW, BtnH, 0.86f * S, true);
		}
	}
	else
	{
		HUD->DrawShadowedText(TEXT("该分类下行囊空空如也"), CWUITheme::TextSecondary,
			InspX + 24.0f * S, BodyY + 48.0f * S, 0.92f * S, 1.0f * S);
		HUD->DrawShadowedText(TEXT("在场景中对准物件按 [E] 拾取，或切换上方物品分类筛选。"), CWUITheme::TextMuted,
			InspX + 24.0f * S, BodyY + 76.0f * S, 0.84f * S, 1.0f * S);
	}

	HUD->DrawShadowedText(TEXT("[I/Tab] 关闭行囊  ·  [K] 切换角色属性档案  ·  点击槽位检视物品详述"),
		CWUITheme::TextSecondary, L.ContentX + 4.0f * S, L.FooterY, 0.82f * S, 1.0f * S);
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

	// Fullscreen scrim
	HUD->DrawRect(CWUITheme::ScreenScrim, 0.0f, 0.0f, ScreenWidth, ScreenHeight);

	// 木铜外框（2D-11 UI_Panel_DocFrame，中空 9-slice）；缺图回退深褐底 + 四边线
	const bool bDocFrameTex = HUD->DrawUIKitBrush(TEXT("UI_Panel_DocFrame"), ModalX, ModalY, ModalW, ModalH,
		CWUITheme::SpriteNormal, CWUITheme::ModalMaxCornerPx);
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
	if (!HUD->DrawUIKitBrush(CloseBtnAsset, CloseX, CloseY, CloseW, CloseH, CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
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
