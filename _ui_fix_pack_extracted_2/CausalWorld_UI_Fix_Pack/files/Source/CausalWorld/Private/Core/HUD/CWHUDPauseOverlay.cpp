// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/CWHUD.h"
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
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameplayTagContainer.h"

#include "Core/HUD/CWHUDPauseOverlay.h"
#include "UI/CWUIKitMap.h"
#include "UI/CWUITheme.h"

void UCWHUDPauseOverlay::OpenPauseMenu(ACWHUD* HUD)
{
	if (!HUD) { return; }

	HUD->CloseAllModalStates();
	HUD->bIsPauseMenuActive = true;
	HUD->PauseSubMenuMode = ECWPauseSubMenuMode::Main;
	HUD->HoveredPauseMenuItem = -1;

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


void UCWHUDPauseOverlay::ClosePauseMenu(ACWHUD* HUD)
{
	if (!HUD) { return; }

	HUD->bIsPauseMenuActive = false;
	HUD->PauseSubMenuMode = ECWPauseSubMenuMode::Main;
	HUD->HoveredPauseMenuItem = -1;
	HUD->PauseMenuButtonRects.Empty();
	HUD->SaveSlotRowRects.Empty();
	HUD->SaveSlotActionLoadRects.Empty();
	HUD->SaveSlotActionDeleteRects.Empty();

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


void UCWHUDPauseOverlay::TogglePauseMenu(ACWHUD* HUD)
{
	if (!HUD) { return; }

	if (HUD->bIsPauseMenuActive)
	{
		if (HUD->PauseSubMenuMode != ECWPauseSubMenuMode::Main)
		{
			HUD->BackToPauseMainMenu();
		}
		else
		{
			HUD->ClosePauseMenu();
		}
	}
	else
	{
		OpenPauseMenu(HUD);
	}
}


void UCWHUDPauseOverlay::OpenSaveGameBrowser(ACWHUD* HUD)
{
	if (!HUD) { return; }

	HUD->PauseSubMenuMode = ECWPauseSubMenuMode::SaveGameBrowser;
	HUD->RefreshSaveSlotList();
}


void UCWHUDPauseOverlay::OpenLoadGameBrowser(ACWHUD* HUD)
{
	if (!HUD) { return; }

	HUD->PauseSubMenuMode = ECWPauseSubMenuMode::LoadGameBrowser;
	HUD->RefreshSaveSlotList();
}


void UCWHUDPauseOverlay::BackToPauseMainMenu(ACWHUD* HUD)
{
	if (!HUD) { return; }

	HUD->PauseSubMenuMode = ECWPauseSubMenuMode::Main;
}


void UCWHUDPauseOverlay::RefreshSaveSlotList(ACWHUD* HUD)
{
	if (!HUD) { return; }

	if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(HUD))
	{
		SaveMgr->EnumerateSaveSlots(HUD->CachedSaveSlots, true);
	}
}


void UCWHUDPauseOverlay::DrawPauseMenuModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	// Fullscreen backdrop darkening mask
	HUD->DrawRect(FLinearColor(0.01f, 0.015f, 0.03f, 0.78f), 0.f, 0.f, ScreenWidth, ScreenHeight);

	const float MenuW = 468.0f;
	const float MenuH = 584.0f;
	const float MenuX = (ScreenWidth - MenuW) * 0.5f;
	const float MenuY = (ScreenHeight - MenuH) * 0.5f;

	const FLinearColor GoldBorder = CWUITheme::GoldBorder;
	const FLinearColor GoldTitle = CWUITheme::GoldTitle;
	const float HeaderH = 48.0f;
	const FCWModalChromeLayout Layout = FCWModalChromeLayout::Build(MenuX, MenuY, MenuW, MenuH, HeaderH, 24.0f, 28.0f, 40.0f);

	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_ModalGold"), MenuX, MenuY, MenuW, MenuH, CWUITheme::SpriteNormal, CWUITheme::ModalMaxCornerPx))
	{
		HUD->DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.75f), MenuX + 6.0f, MenuY + 6.0f, MenuW, MenuH);
		HUD->DrawRect(CWUITheme::FallbackPanelBg, MenuX, MenuY, MenuW, MenuH);
		HUD->DrawLine(MenuX, MenuY, MenuX + MenuW, MenuY, GoldBorder, 2.0f);
		HUD->DrawLine(MenuX, MenuY + MenuH, MenuX + MenuW, MenuY + MenuH, GoldBorder, 2.0f);
		HUD->DrawLine(MenuX, MenuY, MenuX, MenuY + MenuH, GoldBorder, 2.0f);
		HUD->DrawLine(MenuX + MenuW, MenuY, MenuX + MenuW, MenuY + MenuH, GoldBorder, 2.0f);
	}

	// Header Banner（位于安全区内）
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_HeaderBanner"), Layout.BannerX, Layout.BannerY, Layout.BannerW, Layout.BannerH, CWUITheme::SpriteNormal, 14.0f))
	{
		HUD->DrawRect(FLinearColor(0.045f, 0.062f, 0.095f, 0.98f), Layout.BannerX, Layout.BannerY, Layout.BannerW, Layout.BannerH);
		HUD->DrawLine(Layout.BannerX, Layout.BannerY + Layout.BannerH, Layout.BannerX + Layout.BannerW, Layout.BannerY + Layout.BannerH, GoldBorder, 1.5f);
	}

	// 标题纹章与文字居中对齐
	const bool bLogoIcon = HUD->DrawUIKitIconSize(TEXT("UI_Logo_BlackRiver_Crest"), MenuX + 130.0f, Layout.BannerY + 7.0f, 34.0f);
	HUD->DrawText(TEXT("系统菜单"), GoldTitle, MenuX + (bLogoIcon ? 174.0f : 186.0f), Layout.BannerY + 12.0f, nullptr, 1.22f);

	// Player Status Briefing
	APlayerController* PC = HUD->GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	ACWCharacter* PlayerChar = Cast<ACWCharacter>(Pawn);
	float HP = 100.f, MaxHP = 100.f, AP = 83.f, MaxAP = 83.f, CurW = 0.f, MaxW = 150.f;
	if (PlayerChar && PlayerChar->SpecialStats)
	{
		HP = PlayerChar->SpecialStats->CurrentHealth;
		MaxHP = PlayerChar->SpecialStats->GetMaxHealth();
		AP = PlayerChar->SpecialStats->CurrentActionPoints;
		MaxAP = PlayerChar->SpecialStats->GetMaxActionPoints();
		CurW = PlayerChar->SpecialStats->CurrentCarryWeight;
		MaxW = PlayerChar->SpecialStats->GetMaxCarryWeight();
	}

	const FString Summary = FString::Printf(TEXT("生命 %.0f/%.0f  ·  耐力 %.0f/%.0f  ·  负重 %.1f/%.1f kg"), HP, MaxHP, AP, MaxAP, CurW, MaxW);
	HUD->DrawText(Summary, CWUITheme::TextSecondary, Layout.ContentX + 12.0f, Layout.ContentY + 2.0f, nullptr, 0.92f);

	// Menu Buttons (8 independent RPG entries)
	const TCHAR* BtnLabels[] = {
		TEXT("继续游戏"),
		TEXT("角色属性 [K]"),
		TEXT("随身行囊 [I]"),
		TEXT("储存进度"),
		TEXT("读取进度"),
		TEXT("快速保存"),
		TEXT("快速读取 [F9]"),
		TEXT("退出游戏")
	};

	HUD->PauseMenuButtonRects.Empty();
	const float BtnW = 384.0f;
	const float BtnH = 40.0f;
	const float BtnSpacing = 8.0f;
	float BtnY = Layout.ContentY + 32.0f;

	for (int32 i = 0; i < 8; ++i)
	{
		const float BtnX = MenuX + (MenuW - BtnW) * 0.5f;
		HUD->PauseMenuButtonRects.Add(FBox2D(FVector2D(BtnX, BtnY), FVector2D(BtnX + BtnW, BtnY + BtnH)));

		const bool bHover = (HUD->HoveredPauseMenuItem == i);
		const FLinearColor BgCol = bHover ? FLinearColor(0.11f, 0.14f, 0.21f, 0.96f) : FLinearColor(0.045f, 0.060f, 0.090f, 0.88f);
		const FLinearColor BorderCol = bHover ? GoldTitle : FLinearColor(0.45f, 0.40f, 0.24f, 0.55f);
		const FLinearColor TextCol = bHover ? GoldTitle : FLinearColor(0.95f, 0.96f, 0.98f);

		// 2D-13 主按钮皮肤：传 SpriteNormal / SpriteHover，严禁传深色 BgCol 压黑贴图
		const FName BtnSkin = (i == 7)
			? (bHover ? FName(TEXT("UI_Btn_DangerHover")) : FName(TEXT("UI_Btn_DangerNormal")))
			: (bHover ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_PrimaryNormal")));
		if (!HUD->DrawUIKitBrush(BtnSkin, BtnX, BtnY, BtnW, BtnH, bHover ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
		{
			HUD->DrawRect(BgCol, BtnX, BtnY, BtnW, BtnH);
			HUD->DrawLine(BtnX, BtnY, BtnX + BtnW, BtnY, BorderCol, bHover ? 1.8f : 1.0f);
			HUD->DrawLine(BtnX, BtnY + BtnH, BtnX + BtnW, BtnY + BtnH, BorderCol, bHover ? 1.8f : 1.0f);
			HUD->DrawLine(BtnX, BtnY, BtnX, BtnY + BtnH, BorderCol, bHover ? 1.8f : 1.0f);
			HUD->DrawLine(BtnX + BtnW, BtnY, BtnX + BtnW, BtnY + BtnH, BorderCol, bHover ? 1.8f : 1.0f);
		}

		HUD->DrawText(BtnLabels[i], TextCol, BtnX + 125.0f, BtnY + 11.0f, nullptr, 1.04f);
		BtnY += BtnH + BtnSpacing;
	}

	// Footer Hint（位于 Footer 安全区，与底部金边保持清晰净空）
	HUD->DrawText(TEXT("按 [Esc] 返回游戏"),
		CWUITheme::TextSecondary, MenuX + 168.0f, Layout.FooterY, nullptr, 0.88f);
}


void UCWHUDPauseOverlay::DrawSaveGameBrowserModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	HUD->DrawRect(FLinearColor(0.01f, 0.015f, 0.03f, 0.82f), 0.f, 0.f, ScreenWidth, ScreenHeight);

	const float ModalW = 720.0f;
	const float ModalH = 580.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	// Background and Border：2D-11 主模态框 + 标题横幅
	const FLinearColor GoldBorder(0.85f, 0.68f, 0.22f, 0.95f);
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_ModalGold"), ModalX, ModalY, ModalW, ModalH))
	{
		HUD->DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.80f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
		HUD->DrawRect(FLinearColor(0.03f, 0.045f, 0.08f, 0.98f), ModalX, ModalY, ModalW, ModalH);
		HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	}

	// Header
	const float HeaderH = 48.0f;
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_HeaderBanner"), ModalX + 12.0f, ModalY + 2.0f, ModalW - 24.0f, HeaderH - 2.0f))
	{
		HUD->DrawRect(FLinearColor(0.08f, 0.07f, 0.04f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
		HUD->DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, GoldBorder, 1.5f);
	}
	HUD->DrawText(TEXT("储存游戏 · SAVE GAME (上古卷轴式存档槽位)"), FLinearColor(1.0f, 0.90f, 0.40f), ModalX + 46.0f, ModalY + 13.0f, nullptr, 1.15f);

	// Create New Save Button
	const float NewBtnW = ModalW - 48.0f;
	const float NewBtnH = 36.0f;
	const float NewBtnX = ModalX + 24.0f;
	const float NewBtnY = ModalY + 58.0f;
	HUD->SaveCreateNewButtonRect = FBox2D(FVector2D(NewBtnX, NewBtnY), FVector2D(NewBtnX + NewBtnW, NewBtnY + NewBtnH));

	const FLinearColor NewBtnBgCol = HUD->bSaveCreateNewHovered ? FLinearColor(1.0f, 1.0f, 1.0f, 1.0f) : FLinearColor(0.75f, 0.78f, 0.85f, 1.0f);
	if (!HUD->DrawUIKitBrush(HUD->bSaveCreateNewHovered ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_PrimaryNormal")),
			NewBtnX, NewBtnY, NewBtnW, NewBtnH, NewBtnBgCol))
	{
		HUD->DrawRect(NewBtnBgCol, NewBtnX, NewBtnY, NewBtnW, NewBtnH);
		HUD->DrawLine(NewBtnX, NewBtnY, NewBtnX + NewBtnW, NewBtnY, GoldBorder, 1.2f);
		HUD->DrawLine(NewBtnX, NewBtnY + NewBtnH, NewBtnX + NewBtnW, NewBtnY + NewBtnH, GoldBorder, 1.2f);
		HUD->DrawLine(NewBtnX, NewBtnY, NewBtnX, NewBtnY + NewBtnH, GoldBorder, 1.2f);
		HUD->DrawLine(NewBtnX + NewBtnW, NewBtnY, NewBtnX + NewBtnW, NewBtnY + NewBtnH, GoldBorder, 1.2f);
	}

	HUD->DrawText(TEXT("+ 建立新存档槽位 (Create New Save)"),
		HUD->bSaveCreateNewHovered ? FLinearColor(0.05f, 0.05f, 0.05f) : FLinearColor(1.0f, 0.92f, 0.50f),
		NewBtnX + 200.0f, NewBtnY + 9.0f, nullptr, 0.95f);

	// Slot List
	HUD->SaveSlotRowRects.Empty();
	float SlotY = ModalY + 104.0f;
	const float CardW = ModalW - 48.0f;
	const float CardH = 68.0f;
	const float CardSpacing = 8.0f;

	const int32 DisplayCount = FMath::Min(HUD->CachedSaveSlots.Num(), 5);
	for (int32 i = 0; i < DisplayCount; ++i)
	{
		const FCWSaveSlotMetadata& Slot = HUD->CachedSaveSlots[i];
		const float CardX = ModalX + 24.0f;
		HUD->SaveSlotRowRects.Add(FBox2D(FVector2D(CardX, SlotY), FVector2D(CardX + CardW, SlotY + CardH)));

		const bool bHover = (HUD->HoveredSaveSlotIndex == i);
		const FLinearColor CardBg = bHover ? FLinearColor(0.12f, 0.22f, 0.38f, 0.96f) : FLinearColor(0.04f, 0.06f, 0.10f, 0.92f);
		const FLinearColor CardBorder = bHover ? FLinearColor(1.0f, 0.85f, 0.35f, 1.0f) : FLinearColor(0.25f, 0.40f, 0.60f, 0.70f);

		// 2D-12 通用列表行卡（存档槽底板）；缺图回退纯色 + 四边线
		if (!HUD->DrawUIKitBrush(TEXT("UI_Row_ListCard"), CardX, SlotY, CardW, CardH, bHover ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, 12.0f))
		{
			HUD->DrawRect(CardBg, CardX, SlotY, CardW, CardH);
			HUD->DrawLine(CardX, SlotY, CardX + CardW, SlotY, CardBorder, 1.2f);
			HUD->DrawLine(CardX, SlotY + CardH, CardX + CardW, SlotY + CardH, CardBorder, 1.2f);
			HUD->DrawLine(CardX, SlotY, CardX, SlotY + CardH, CardBorder, 1.2f);
			HUD->DrawLine(CardX + CardW, SlotY, CardX + CardW, SlotY + CardH, CardBorder, 1.2f);
		}

		// 2D-10 存档地标徽章（按区域名映射）置于槽卡右端，既不遮挡文字也强化区域辨识
		HUD->DrawUIKitIconSize(CWUIKitMap::LandmarkBadge(Slot.LocationName), CardX + CardW - 62.0f, SlotY + 8.0f, 52.0f);

		// Badge
		FString BadgeStr = TEXT("[手动]");
		FLinearColor BadgeCol = FLinearColor(0.2f, 0.9f, 0.4f);
		if (Slot.SaveType == ECWSaveSlotType::Quick)
		{
			BadgeStr = TEXT("[快速]");
			BadgeCol = FLinearColor(1.0f, 0.85f, 0.25f);
		}
		else if (Slot.SaveType == ECWSaveSlotType::Auto)
		{
			BadgeStr = TEXT("[自动]");
			BadgeCol = FLinearColor(0.3f, 0.8f, 1.0f);
		}
		HUD->DrawText(BadgeStr, BadgeCol, CardX + 12.0f, SlotY + 12.0f, nullptr, 0.88f);

		// Title & Location
		HUD->DrawText(Slot.DisplayName, bHover ? FLinearColor(1.0f, 0.95f, 0.6f) : FLinearColor::White, CardX + 68.0f, SlotY + 12.0f, nullptr, 0.92f);

		// Sub details
		const FString DetailStr = FString::Printf(TEXT("区域: %s  |  等级: Lv.%d  |  生命: %.0f/%.0f"),
			*Slot.LocationName, Slot.CharacterLevel, Slot.Health, Slot.MaxHealth);
		HUD->DrawText(DetailStr, FLinearColor(0.75f, 0.85f, 0.95f), CardX + 68.0f, SlotY + 34.0f, nullptr, 0.80f);

		// Timestamp & Playtime
		const FString TimeStr = FString::Printf(TEXT("时间: %s  |  游玩: %s"), *Slot.DateFormatted, *Slot.PlayTimeFormatted);
		HUD->DrawText(TimeStr, FLinearColor(0.60f, 0.70f, 0.85f), CardX + 68.0f, SlotY + 49.0f, nullptr, 0.75f);

		// Overwrite indicator
		HUD->DrawText(TEXT("[点击覆盖保存]"), bHover ? FLinearColor(1.0f, 0.85f, 0.35f) : FLinearColor(0.5f, 0.65f, 0.85f),
			CardX + CardW - 130.0f, SlotY + 24.0f, nullptr, 0.82f);

		SlotY += CardH + CardSpacing;
	}

	if (HUD->CachedSaveSlots.Num() == 0)
	{
		HUD->DrawText(TEXT("暂无存档记录，点击上方【+ 建立新存档槽位】创建"),
			FLinearColor(0.7f, 0.7f, 0.75f), ModalX + 160.0f, ModalY + 180.0f, nullptr, 0.95f);
	}

	// Back Button
	const float BackBtnW = 200.0f;
	const float BackBtnH = 34.0f;
	const float BackBtnX = ModalX + (ModalW - BackBtnW) * 0.5f;
	const float BackBtnY = ModalY + ModalH - BackBtnH - 24.0f;
	HUD->SaveBackToMenuButtonRect = FBox2D(FVector2D(BackBtnX, BackBtnY), FVector2D(BackBtnX + BackBtnW, BackBtnY + BackBtnH));

	const FName SaveBackSkin = HUD->bSaveBackToMenuHovered ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_PrimaryNormal"));
	if (!HUD->DrawUIKitBrush(SaveBackSkin, BackBtnX, BackBtnY, BackBtnW, BackBtnH, HUD->bSaveBackToMenuHovered ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		const FLinearColor BackBtnBgCol = HUD->bSaveBackToMenuHovered ? FLinearColor(0.25f, 0.45f, 0.75f, 0.95f) : FLinearColor(0.08f, 0.12f, 0.20f, 0.90f);
		HUD->DrawRect(BackBtnBgCol, BackBtnX, BackBtnY, BackBtnW, BackBtnH);
		HUD->DrawLine(BackBtnX, BackBtnY, BackBtnX + BackBtnW, BackBtnY, GoldBorder, 1.2f);
		HUD->DrawLine(BackBtnX, BackBtnY + BackBtnH, BackBtnX + BackBtnW, BackBtnY + BackBtnH, GoldBorder, 1.2f);
	}

	HUD->DrawText(TEXT("返 回 主 菜 单 (Back)"), HUD->bSaveBackToMenuHovered ? FLinearColor(1.0f, 0.95f, 0.5f) : FLinearColor::White,
		BackBtnX + 32.0f, BackBtnY + 8.0f, nullptr, 0.88f);
}


void UCWHUDPauseOverlay::DrawLoadGameBrowserModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	HUD->DrawRect(FLinearColor(0.01f, 0.015f, 0.03f, 0.82f), 0.f, 0.f, ScreenWidth, ScreenHeight);

	const float ModalW = 720.0f;
	const float ModalH = 580.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	// Background and Border：统一接入 UI_Panel_ModalBlue + UI_Panel_HeaderBanner
	const FLinearColor BlueBorder(0.2f, 0.65f, 0.95f, 0.92f);
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_ModalBlue"), ModalX, ModalY, ModalW, ModalH, CWUITheme::SpriteNormal, CWUITheme::ModalMaxCornerPx))
	{
		HUD->DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.80f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
		HUD->DrawRect(CWUITheme::FallbackPanelBg, ModalX, ModalY, ModalW, ModalH);
		HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, BlueBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, BlueBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, BlueBorder, 2.0f);
		HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, BlueBorder, 2.0f);
	}

	// Header
	const float HeaderH = 48.0f;
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_HeaderBanner"), ModalX + 14.0f, ModalY + 8.0f, ModalW - 28.0f, HeaderH, CWUITheme::SpriteNormal, 14.0f))
	{
		HUD->DrawRect(FLinearColor(0.05f, 0.09f, 0.16f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
		HUD->DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, BlueBorder, 1.5f);
	}
	HUD->DrawText(TEXT("读取进度 · LOAD GAME (上古卷轴式多存档管理)"), CWUITheme::CyanAccent, ModalX + 44.0f, ModalY + 19.0f, nullptr, 1.12f);

	// Slot List
	HUD->SaveSlotRowRects.Empty();
	HUD->SaveSlotActionLoadRects.Empty();
	HUD->SaveSlotActionDeleteRects.Empty();

	float SlotY = ModalY + 58.0f;
	const float CardW = ModalW - 48.0f;
	const float CardH = 68.0f;
	const float CardSpacing = 8.0f;

	const int32 DisplayCount = FMath::Min(HUD->CachedSaveSlots.Num(), 6);
	for (int32 i = 0; i < DisplayCount; ++i)
	{
		const FCWSaveSlotMetadata& Slot = HUD->CachedSaveSlots[i];
		const float CardX = ModalX + 24.0f;
		HUD->SaveSlotRowRects.Add(FBox2D(FVector2D(CardX, SlotY), FVector2D(CardX + CardW, SlotY + CardH)));

		const bool bHover = (HUD->HoveredSaveSlotIndex == i);
		const FLinearColor CardBg = bHover ? FLinearColor(0.10f, 0.22f, 0.38f, 0.96f) : FLinearColor(0.04f, 0.06f, 0.10f, 0.92f);
		const FLinearColor CardBorder = bHover ? FLinearColor(0.40f, 0.85f, 1.0f, 1.0f) : FLinearColor(0.20f, 0.35f, 0.55f, 0.70f);

		// 2D-12 通用列表行卡（存档槽底板）；缺图回退纯色 + 四边线
		if (!HUD->DrawUIKitBrush(TEXT("UI_Row_ListCard"), CardX, SlotY, CardW, CardH, bHover ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, 12.0f))
		{
			HUD->DrawRect(CardBg, CardX, SlotY, CardW, CardH);
			HUD->DrawLine(CardX, SlotY, CardX + CardW, SlotY, CardBorder, 1.2f);
			HUD->DrawLine(CardX, SlotY + CardH, CardX + CardW, SlotY + CardH, CardBorder, 1.2f);
			HUD->DrawLine(CardX, SlotY, CardX, SlotY + CardH, CardBorder, 1.2f);
			HUD->DrawLine(CardX + CardW, SlotY, CardX + CardW, SlotY + CardH, CardBorder, 1.2f);
		}

		// 2D-10 存档地标徽章（按区域名映射）置于槽卡右端，既不遮挡文字也强化区域辨识
		HUD->DrawUIKitIconSize(CWUIKitMap::LandmarkBadge(Slot.LocationName), CardX + CardW - 62.0f, SlotY + 8.0f, 52.0f);

		// Badge
		FString BadgeStr = TEXT("[手动]");
		FLinearColor BadgeCol = FLinearColor(0.2f, 0.9f, 0.4f);
		if (Slot.SaveType == ECWSaveSlotType::Quick)
		{
			BadgeStr = TEXT("[快速]");
			BadgeCol = FLinearColor(1.0f, 0.85f, 0.25f);
		}
		else if (Slot.SaveType == ECWSaveSlotType::Auto)
		{
			BadgeStr = TEXT("[自动]");
			BadgeCol = FLinearColor(0.3f, 0.8f, 1.0f);
		}
		HUD->DrawText(BadgeStr, BadgeCol, CardX + 12.0f, SlotY + 12.0f, nullptr, 0.88f);

		// Title & Location
		HUD->DrawText(Slot.DisplayName, bHover ? FLinearColor(1.0f, 0.95f, 0.6f) : FLinearColor::White, CardX + 68.0f, SlotY + 12.0f, nullptr, 0.92f);

		// Sub details
		const FString DetailStr = FString::Printf(TEXT("区域: %s  |  等级: Lv.%d  |  生命: %.0f/%.0f"),
			*Slot.LocationName, Slot.CharacterLevel, Slot.Health, Slot.MaxHealth);
		HUD->DrawText(DetailStr, FLinearColor(0.75f, 0.85f, 0.95f), CardX + 68.0f, SlotY + 34.0f, nullptr, 0.80f);

		// Timestamp & Playtime
		const FString TimeStr = FString::Printf(TEXT("时间: %s  |  游玩: %s"), *Slot.DateFormatted, *Slot.PlayTimeFormatted);
		HUD->DrawText(TimeStr, FLinearColor(0.60f, 0.70f, 0.85f), CardX + 68.0f, SlotY + 49.0f, nullptr, 0.75f);

		// Action Buttons: [读取] and [删除]
		const float ActionBtnH = 30.0f;
		const float LoadBtnW = 68.0f;
		const float DelBtnW = 54.0f;

		const float DelBtnX = CardX + CardW - DelBtnW - 12.0f;
		const float DelBtnY = SlotY + 18.0f;
		HUD->SaveSlotActionDeleteRects.Add(FBox2D(FVector2D(DelBtnX, DelBtnY), FVector2D(DelBtnX + DelBtnW, DelBtnY + ActionBtnH)));

		const float LoadBtnX = DelBtnX - LoadBtnW - 8.0f;
		const float LoadBtnY = SlotY + 18.0f;
		HUD->SaveSlotActionLoadRects.Add(FBox2D(FVector2D(LoadBtnX, LoadBtnY), FVector2D(LoadBtnX + LoadBtnW, LoadBtnY + ActionBtnH)));

		// Draw Load Button
		const bool bLoadHover = (HUD->HoveredSaveSlotIndex == i && HUD->HoveredSaveAction == 0);
		if (!HUD->DrawUIKitBrush(bLoadHover ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_PrimaryNormal")),
				LoadBtnX, LoadBtnY, LoadBtnW, ActionBtnH, bLoadHover ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, 10.0f))
		{
			const FLinearColor LoadBgCol = bLoadHover ? FLinearColor(0.95f, 0.80f, 0.25f, 0.98f) : FLinearColor(0.18f, 0.38f, 0.65f, 0.90f);
			HUD->DrawRect(LoadBgCol, LoadBtnX, LoadBtnY, LoadBtnW, ActionBtnH);
		}
		HUD->DrawText(TEXT("读取"), bLoadHover ? CWUITheme::GoldTitle : CWUITheme::TextPrimary, LoadBtnX + 18.0f, LoadBtnY + 7.0f, nullptr, 0.85f);

		// Draw Delete Button
		const bool bDelHover = (HUD->HoveredSaveSlotIndex == i && HUD->HoveredSaveAction == 1);
		if (!HUD->DrawUIKitBrush(bDelHover ? FName(TEXT("UI_Btn_DangerHover")) : FName(TEXT("UI_Btn_DangerNormal")),
				DelBtnX, DelBtnY, DelBtnW, ActionBtnH, bDelHover ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, 10.0f))
		{
			const FLinearColor DelBgCol = bDelHover ? FLinearColor(0.90f, 0.20f, 0.20f, 0.98f) : FLinearColor(0.40f, 0.12f, 0.12f, 0.85f);
			HUD->DrawRect(DelBgCol, DelBtnX, DelBtnY, DelBtnW, ActionBtnH);
		}
		HUD->DrawText(TEXT("删除"), CWUITheme::TextPrimary, DelBtnX + 13.0f, DelBtnY + 7.0f, nullptr, 0.82f);

		SlotY += CardH + CardSpacing;
	}

	if (HUD->CachedSaveSlots.Num() == 0)
	{
		HUD->DrawText(TEXT("未找到任何存档文件，请先在游戏中或暂停菜单中保存"),
			FLinearColor(0.7f, 0.7f, 0.75f), ModalX + 170.0f, ModalY + 180.0f, nullptr, 0.95f);
	}

	// Back Button
	const float BackBtnW = 200.0f;
	const float BackBtnH = 34.0f;
	const float BackBtnX = ModalX + (ModalW - BackBtnW) * 0.5f;
	const float BackBtnY = ModalY + ModalH - BackBtnH - 24.0f;
	HUD->SaveBackToMenuButtonRect = FBox2D(FVector2D(BackBtnX, BackBtnY), FVector2D(BackBtnX + BackBtnW, BackBtnY + BackBtnH));

	const FName LoadBackSkin = HUD->bSaveBackToMenuHovered ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_PrimaryNormal"));
	if (!HUD->DrawUIKitBrush(LoadBackSkin, BackBtnX, BackBtnY, BackBtnW, BackBtnH, HUD->bSaveBackToMenuHovered ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		const FLinearColor BackBtnBgCol = HUD->bSaveBackToMenuHovered ? FLinearColor(0.25f, 0.45f, 0.75f, 0.95f) : FLinearColor(0.08f, 0.12f, 0.20f, 0.90f);
		HUD->DrawRect(BackBtnBgCol, BackBtnX, BackBtnY, BackBtnW, BackBtnH);
	}

	HUD->DrawText(TEXT("返 回 主 菜 单 (Back)"), HUD->bSaveBackToMenuHovered ? FLinearColor(1.0f, 0.95f, 0.5f) : FLinearColor::White,
		BackBtnX + 32.0f, BackBtnY + 8.0f, nullptr, 0.88f);
}
