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

	const float S = CWUITheme::ComputeUIScale(ScreenWidth, ScreenHeight);

	// Fullscreen backdrop darkening mask
	HUD->DrawRect(CWUITheme::ScreenScrim, 0.f, 0.f, ScreenWidth, ScreenHeight);

	const float MenuW = 468.0f * S;
	const float MenuH = 584.0f * S;
	const float MenuX = (ScreenWidth - MenuW) * 0.5f;
	const float MenuY = (ScreenHeight - MenuH) * 0.5f;

	const FLinearColor GoldBorder = CWUITheme::GoldBorder;
	const FLinearColor GoldTitle = CWUITheme::GoldTitle;
	const float HeaderH = 48.0f;
	const FCWModalChromeLayout Layout = FCWModalChromeLayout::Build(
		MenuX, MenuY, MenuW, MenuH, HeaderH, 24.0f, 28.0f, 40.0f, S);

	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_ModalGold"), MenuX, MenuY, MenuW, MenuH, CWUITheme::SpriteNormal, CWUITheme::ModalMaxCornerPx))
	{
		HUD->DrawRect(CWUITheme::FallbackPanelBg, MenuX, MenuY, MenuW, MenuH);
		HUD->DrawLine(MenuX, MenuY, MenuX + MenuW, MenuY, GoldBorder, 2.0f);
		HUD->DrawLine(MenuX, MenuY + MenuH, MenuX + MenuW, MenuY + MenuH, GoldBorder, 2.0f);
		HUD->DrawLine(MenuX, MenuY, MenuX, MenuY + MenuH, GoldBorder, 2.0f);
		HUD->DrawLine(MenuX + MenuW, MenuY, MenuX + MenuW, MenuY + MenuH, GoldBorder, 2.0f);
	}

	// Header Banner（位于安全区内）
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_HeaderBanner"), Layout.BannerX, Layout.BannerY, Layout.BannerW, Layout.BannerH, CWUITheme::SpriteNormal, 14.0f * S))
	{
		HUD->DrawRect(CWUITheme::FallbackCardBg, Layout.BannerX, Layout.BannerY, Layout.BannerW, Layout.BannerH);
		HUD->DrawLine(Layout.BannerX, Layout.BannerY + Layout.BannerH, Layout.BannerX + Layout.BannerW, Layout.BannerY + Layout.BannerH, GoldBorder, 1.5f);
	}

	// 标题纹章 + 居中标题
	const float CrestSize = 30.0f * S;
	float TitleW = 0.0f, TitleH = 0.0f;
	HUD->GetTextSize(TEXT("系统菜单"), TitleW, TitleH, nullptr, 1.18f * S);
	const float TitleGroupW = CrestSize + 10.0f * S + TitleW;
	const float TitleGroupX = MenuX + (MenuW - TitleGroupW) * 0.5f;
	HUD->DrawUIKitIconSize(TEXT("UI_Logo_BlackRiver_Crest"), TitleGroupX, Layout.BannerY + (Layout.BannerH - CrestSize) * 0.5f, CrestSize);
	HUD->DrawShadowedText(TEXT("系统菜单"), GoldTitle, TitleGroupX + CrestSize + 10.0f * S,
		Layout.BannerY + (Layout.BannerH - TitleH) * 0.5f, 1.18f * S, 1.2f * S);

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
	HUD->DrawTextCentered(Summary, CWUITheme::TextSecondary, Layout.ContentX, Layout.ContentY, Layout.ContentW, 20.0f * S, 0.88f * S, true);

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
	const float BtnW = 384.0f * S;
	const float BtnH = 40.0f * S;
	const float BtnSpacing = 8.0f * S;
	float BtnY = Layout.ContentY + 30.0f * S;

	for (int32 i = 0; i < 8; ++i)
	{
		const float BtnX = MenuX + (MenuW - BtnW) * 0.5f;
		HUD->PauseMenuButtonRects.Add(FBox2D(FVector2D(BtnX, BtnY), FVector2D(BtnX + BtnW, BtnY + BtnH)));

		const bool bHover = (HUD->HoveredPauseMenuItem == i);

		const FName BtnSkin = (i == 7)
			? (bHover ? FName(TEXT("UI_Btn_DangerHover")) : FName(TEXT("UI_Btn_DangerNormal")))
			: (bHover ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_PrimaryNormal")));
		if (!HUD->DrawUIKitBrush(BtnSkin, BtnX, BtnY, BtnW, BtnH, bHover ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
		{
			const FLinearColor BgCol = bHover ? CWUITheme::FallbackCardHover : CWUITheme::FallbackCardBg;
			const FLinearColor BorderCol = bHover ? GoldTitle : CWUITheme::HairlineDivider;
			HUD->DrawRect(BgCol, BtnX, BtnY, BtnW, BtnH);
			HUD->DrawLine(BtnX, BtnY, BtnX + BtnW, BtnY, BorderCol, bHover ? 1.8f : 1.0f);
			HUD->DrawLine(BtnX, BtnY + BtnH, BtnX + BtnW, BtnY + BtnH, BorderCol, bHover ? 1.8f : 1.0f);
			HUD->DrawLine(BtnX, BtnY, BtnX, BtnY + BtnH, BorderCol, bHover ? 1.8f : 1.0f);
			HUD->DrawLine(BtnX + BtnW, BtnY, BtnX + BtnW, BtnY + BtnH, BorderCol, bHover ? 1.8f : 1.0f);
		}

		HUD->DrawTextCentered(BtnLabels[i], bHover ? GoldTitle : CWUITheme::TextPrimary,
			BtnX, BtnY, BtnW, BtnH, 1.00f * S, true);
		BtnY += BtnH + BtnSpacing;
	}

	// Footer Hint（位于 Footer 安全区，与底部金边保持清晰净空）
	HUD->DrawTextCentered(TEXT("按 [Esc] 返回游戏"), CWUITheme::TextSecondary,
		Layout.ContentX, Layout.FooterY, Layout.ContentW, 18.0f * S, 0.86f * S, true);
}


void UCWHUDPauseOverlay::DrawSaveGameBrowserModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	const float S = CWUITheme::ComputeUIScale(ScreenWidth, ScreenHeight);

	HUD->DrawRect(CWUITheme::ScreenScrim, 0.f, 0.f, ScreenWidth, ScreenHeight);

	const float ModalW = 720.0f * S;
	const float ModalH = 580.0f * S;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	const FLinearColor GoldBorder = CWUITheme::GoldBorder;
	const FLinearColor GoldTitle = CWUITheme::GoldTitle;

	const FCWModalChromeLayout L = FCWModalChromeLayout::Build(
		ModalX, ModalY, ModalW, ModalH, 48.0f, 26.0f, 24.0f, 44.0f, S);

	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_ModalGold"), ModalX, ModalY, ModalW, ModalH,
			CWUITheme::SpriteNormal, CWUITheme::ModalMaxCornerPx))
	{
		HUD->DrawRect(CWUITheme::FallbackPanelBg, ModalX, ModalY, ModalW, ModalH);
		HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
		HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	}

	// Header（清理开发态残留文案）
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_HeaderBanner"), L.BannerX, L.BannerY, L.BannerW, L.BannerH,
			CWUITheme::SpriteNormal, 14.0f * S))
	{
		HUD->DrawRect(CWUITheme::FallbackCardBg, L.BannerX, L.BannerY, L.BannerW, L.BannerH);
		HUD->DrawLine(L.BannerX, L.BannerY + L.BannerH, L.BannerX + L.BannerW, L.BannerY + L.BannerH, GoldBorder, 1.5f);
	}
	HUD->DrawShadowedText(TEXT("储存游戏"), GoldTitle, L.HeaderLeftX, L.BannerY + 8.0f * S, 1.14f * S, 1.2f * S);
	HUD->DrawTextRightAligned(TEXT("选择存档槽位覆盖，或新建存档"), CWUITheme::TextMuted,
		L.HeaderRightX, L.BannerY + 16.0f * S, 0.78f * S, false);

	// Create New Save Button（提升视觉权重：Primary 皮肤 + 居中文字）
	const float NewBtnW = L.ContentW;
	const float NewBtnH = 36.0f * S;
	const float NewBtnX = L.ContentX;
	const float NewBtnY = L.ContentY;
	HUD->SaveCreateNewButtonRect = FBox2D(FVector2D(NewBtnX, NewBtnY), FVector2D(NewBtnX + NewBtnW, NewBtnY + NewBtnH));

	if (!HUD->DrawUIKitBrush(HUD->bSaveCreateNewHovered ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_PrimaryNormal")),
			NewBtnX, NewBtnY, NewBtnW, NewBtnH, HUD->bSaveCreateNewHovered ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		HUD->DrawRect(HUD->bSaveCreateNewHovered ? CWUITheme::FallbackCardHover : CWUITheme::FallbackCardBg, NewBtnX, NewBtnY, NewBtnW, NewBtnH);
		HUD->DrawLine(NewBtnX, NewBtnY, NewBtnX + NewBtnW, NewBtnY, GoldBorder, 1.2f);
		HUD->DrawLine(NewBtnX, NewBtnY + NewBtnH, NewBtnX + NewBtnW, NewBtnY + NewBtnH, GoldBorder, 1.2f);
	}
	HUD->DrawTextCentered(TEXT("+ 建立新存档槽位"), HUD->bSaveCreateNewHovered ? GoldTitle : CWUITheme::TextPrimary,
		NewBtnX, NewBtnY, NewBtnW, NewBtnH, 0.96f * S, true);

	// Slot List：三列物理隔离（左地标 / 中信息 / 右操作）
	HUD->SaveSlotRowRects.Empty();
	float SlotY = NewBtnY + NewBtnH + 10.0f * S;
	const float CardX = L.ContentX;
	const float CardW = L.ContentW;
	const float CardH = 58.0f * S;
	const float CardSpacing = 5.0f * S;
	const float RightColW = 136.0f * S;
	const float MidX = CardX + 72.0f * S;
	const float MidW = CardW - 72.0f * S - RightColW - 12.0f * S;

	const int32 DisplayCount = FMath::Min(HUD->CachedSaveSlots.Num(), 5);
	for (int32 i = 0; i < DisplayCount; ++i)
	{
		const FCWSaveSlotMetadata& Slot = HUD->CachedSaveSlots[i];
		HUD->SaveSlotRowRects.Add(FBox2D(FVector2D(CardX, SlotY), FVector2D(CardX + CardW, SlotY + CardH)));

		const bool bHover = (HUD->HoveredSaveSlotIndex == i);

		if (!HUD->DrawUIKitBrush(TEXT("UI_Row_ListCard"), CardX, SlotY, CardW, CardH,
				bHover ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, 12.0f * S))
		{
			HUD->DrawRect(bHover ? CWUITheme::FallbackCardHover : CWUITheme::FallbackCardBg, CardX, SlotY, CardW, CardH);
			const FLinearColor CardBorder = bHover ? GoldTitle : CWUITheme::HairlineDivider;
			HUD->DrawLine(CardX, SlotY, CardX + CardW, SlotY, CardBorder, 1.2f);
			HUD->DrawLine(CardX, SlotY + CardH, CardX + CardW, SlotY + CardH, CardBorder, 1.2f);
			HUD->DrawLine(CardX, SlotY, CardX, SlotY + CardH, CardBorder, 1.2f);
			HUD->DrawLine(CardX + CardW, SlotY, CardX + CardW, SlotY + CardH, CardBorder, 1.2f);
		}

		// 左列：地标视觉锚点（垂直居中，柔和色调融入黑曜石哑金氛围）
		HUD->DrawUIKitIconSize(CWUIKitMap::LandmarkBadge(Slot.LocationName), CardX + 12.0f * S,
			SlotY + (CardH - 44.0f * S) * 0.5f, 44.0f * S, FLinearColor(0.84f, 0.88f, 0.90f, 0.95f));

		// 中列第 1 行：紧凑类型胶囊 + 存档名称
		FString BadgeStr = TEXT("手动");
		FLinearColor BadgeCol = CWUITheme::VitalAP;
		if (Slot.SaveType == ECWSaveSlotType::Quick)
		{
			BadgeStr = TEXT("快速");
			BadgeCol = CWUITheme::VitalAmber;
		}
		else if (Slot.SaveType == ECWSaveSlotType::Auto)
		{
			BadgeStr = TEXT("自动");
			BadgeCol = CWUITheme::MutedTeal;
		}
		float BadgeTextW = 0.0f, BadgeTextH = 0.0f;
		HUD->GetTextSize(BadgeStr, BadgeTextW, BadgeTextH, nullptr, 0.72f * S);
		const float BadgeW = BadgeTextW + 12.0f * S;
		const float BadgeH = 16.0f * S;
		const float BadgeX = MidX;
		const float BadgeY = SlotY + 8.0f * S;
		HUD->DrawRect(FLinearColor(0.012f, 0.016f, 0.025f, 0.90f), BadgeX, BadgeY, BadgeW, BadgeH);
		HUD->DrawLine(BadgeX, BadgeY + BadgeH, BadgeX + BadgeW, BadgeY + BadgeH, BadgeCol, 1.0f);
		HUD->DrawTextCentered(BadgeStr, BadgeCol, BadgeX, BadgeY, BadgeW, BadgeH, 0.72f * S, false);

		const float NameX = BadgeX + BadgeW + 8.0f * S;
		HUD->DrawShadowedText(HUD->FitTextToWidth(Slot.DisplayName, MidX + MidW - NameX, 0.90f * S),
			bHover ? GoldTitle : CWUITheme::TextPrimary, NameX, SlotY + 7.0f * S, 0.90f * S, 1.0f * S);

		// 中列第 2 行：区域 / 等级 / 生命 + 时间 / 游玩时长（异常值兜底）
		const FString DateStr = Slot.DateFormatted.StartsWith(TEXT("1970-")) ? TEXT("早期记录") : Slot.DateFormatted;
		const FString PlayStr = Slot.PlayTimeFormatted.IsEmpty() ? TEXT("--:--:--") : Slot.PlayTimeFormatted;
		const FString DetailStr = FString::Printf(TEXT("区域: %s  ·  Lv.%d  ·  HP %.0f/%.0f"),
			*Slot.LocationName, Slot.CharacterLevel, Slot.Health, Slot.MaxHealth);
		const FString TimeStr = FString::Printf(TEXT("%s  ·  游玩 %s"), *DateStr, *PlayStr);
		HUD->DrawShadowedText(HUD->FitTextToWidth(DetailStr, MidW, 0.76f * S),
			CWUITheme::TextSecondary, MidX, SlotY + 28.0f * S, 0.76f * S, 1.0f * S);
		HUD->DrawShadowedText(HUD->FitTextToWidth(TimeStr, MidW, 0.72f * S),
			CWUITheme::TextMuted, MidX, SlotY + 42.0f * S, 0.72f * S, 1.0f * S);

		// 右列：独立操作区（绝不与徽章/文字重叠）
		HUD->DrawUIKitTagPill(TEXT("覆盖保存"), bHover ? GoldTitle : CWUITheme::TextSecondary,
			CardX + CardW - 12.0f * S, SlotY + CardH * 0.5f, 24.0f * S, 0.80f * S, 96.0f * S);

		SlotY += CardH + CardSpacing;
	}

	if (HUD->CachedSaveSlots.Num() == 0)
	{
		HUD->DrawTextCentered(TEXT("暂无存档记录，点击上方【+ 建立新存档槽位】创建"),
			CWUITheme::TextSecondary, L.ContentX, NewBtnY + NewBtnH + 40.0f * S, L.ContentW, 24.0f * S, 0.92f * S, true);
	}

	// Back Button（纯中文 + 居中）
	const float BackBtnW = 200.0f * S;
	const float BackBtnH = 32.0f * S;
	const float BackBtnX = ModalX + (ModalW - BackBtnW) * 0.5f;
	const float BackBtnY = L.FooterY - BackBtnH - 2.0f * S;
	HUD->SaveBackToMenuButtonRect = FBox2D(FVector2D(BackBtnX, BackBtnY), FVector2D(BackBtnX + BackBtnW, BackBtnY + BackBtnH));

	const FName SaveBackSkin = HUD->bSaveBackToMenuHovered ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_PrimaryNormal"));
	if (!HUD->DrawUIKitBrush(SaveBackSkin, BackBtnX, BackBtnY, BackBtnW, BackBtnH, HUD->bSaveBackToMenuHovered ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		HUD->DrawRect(HUD->bSaveBackToMenuHovered ? CWUITheme::FallbackCardHover : CWUITheme::FallbackCardBg, BackBtnX, BackBtnY, BackBtnW, BackBtnH);
		HUD->DrawLine(BackBtnX, BackBtnY, BackBtnX + BackBtnW, BackBtnY, GoldBorder, 1.2f);
		HUD->DrawLine(BackBtnX, BackBtnY + BackBtnH, BackBtnX + BackBtnW, BackBtnY + BackBtnH, GoldBorder, 1.2f);
	}
	HUD->DrawTextCentered(TEXT("返回主菜单 [Esc]"), HUD->bSaveBackToMenuHovered ? GoldTitle : CWUITheme::TextPrimary,
		BackBtnX, BackBtnY, BackBtnW, BackBtnH, 0.88f * S, true);
}


void UCWHUDPauseOverlay::DrawLoadGameBrowserModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	const float S = CWUITheme::ComputeUIScale(ScreenWidth, ScreenHeight);

	HUD->DrawRect(CWUITheme::ScreenScrim, 0.f, 0.f, ScreenWidth, ScreenHeight);

	const float ModalW = 720.0f * S;
	const float ModalH = 580.0f * S;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	const FLinearColor BlueBorder = CWUITheme::MutedTeal;

	const FCWModalChromeLayout L = FCWModalChromeLayout::Build(
		ModalX, ModalY, ModalW, ModalH, 48.0f, 26.0f, 24.0f, 44.0f, S);

	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_ModalBlue"), ModalX, ModalY, ModalW, ModalH,
			CWUITheme::SpriteNormal, CWUITheme::ModalMaxCornerPx))
	{
		HUD->DrawRect(CWUITheme::FallbackPanelBg, ModalX, ModalY, ModalW, ModalH);
		HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, BlueBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, BlueBorder, 2.0f);
		HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, BlueBorder, 2.0f);
		HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, BlueBorder, 2.0f);
	}

	// Header（清理开发态残留文案）
	if (!HUD->DrawUIKitBrush(TEXT("UI_Panel_HeaderBanner"), L.BannerX, L.BannerY, L.BannerW, L.BannerH,
			CWUITheme::SpriteNormal, 14.0f * S))
	{
		HUD->DrawRect(CWUITheme::FallbackCardBg, L.BannerX, L.BannerY, L.BannerW, L.BannerH);
		HUD->DrawLine(L.BannerX, L.BannerY + L.BannerH, L.BannerX + L.BannerW, L.BannerY + L.BannerH, BlueBorder, 1.5f);
	}
	HUD->DrawShadowedText(TEXT("读取进度"), CWUITheme::GoldTitle, L.HeaderLeftX, L.BannerY + 8.0f * S, 1.14f * S, 1.2f * S);
	HUD->DrawTextRightAligned(TEXT("选择存档槽位读取或删除"), CWUITheme::TextMuted,
		L.HeaderRightX, L.BannerY + 16.0f * S, 0.78f * S, false);

	// Slot List：三列物理隔离（左地标 / 中信息 / 右操作）
	HUD->SaveSlotRowRects.Empty();
	HUD->SaveSlotActionLoadRects.Empty();
	HUD->SaveSlotActionDeleteRects.Empty();

	float SlotY = L.ContentY;
	const float CardX = L.ContentX;
	const float CardW = L.ContentW;
	const float CardH = 58.0f * S;
	const float CardSpacing = 5.0f * S;
	const float RightColW = 136.0f * S;
	const float MidX = CardX + 72.0f * S;
	const float MidW = CardW - 72.0f * S - RightColW - 12.0f * S;

	const int32 DisplayCount = FMath::Min(HUD->CachedSaveSlots.Num(), 6);
	for (int32 i = 0; i < DisplayCount; ++i)
	{
		const FCWSaveSlotMetadata& Slot = HUD->CachedSaveSlots[i];
		HUD->SaveSlotRowRects.Add(FBox2D(FVector2D(CardX, SlotY), FVector2D(CardX + CardW, SlotY + CardH)));

		const bool bHover = (HUD->HoveredSaveSlotIndex == i);

		if (!HUD->DrawUIKitBrush(TEXT("UI_Row_ListCard"), CardX, SlotY, CardW, CardH,
				bHover ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, 12.0f * S))
		{
			HUD->DrawRect(bHover ? CWUITheme::FallbackCardHover : CWUITheme::FallbackCardBg, CardX, SlotY, CardW, CardH);
			const FLinearColor CardBorder = bHover ? CWUITheme::MutedTeal : CWUITheme::HairlineDivider;
			HUD->DrawLine(CardX, SlotY, CardX + CardW, SlotY, CardBorder, 1.2f);
			HUD->DrawLine(CardX, SlotY + CardH, CardX + CardW, SlotY + CardH, CardBorder, 1.2f);
			HUD->DrawLine(CardX, SlotY, CardX, SlotY + CardH, CardBorder, 1.2f);
			HUD->DrawLine(CardX + CardW, SlotY, CardX + CardW, SlotY + CardH, CardBorder, 1.2f);
		}

		// 左列：地标视觉锚点（垂直居中）
		HUD->DrawUIKitIconSize(CWUIKitMap::LandmarkBadge(Slot.LocationName), CardX + 12.0f * S,
			SlotY + (CardH - 44.0f * S) * 0.5f, 44.0f * S, FLinearColor(0.84f, 0.88f, 0.90f, 0.95f));

		// 中列第 1 行：紧凑类型胶囊 + 存档名称
		FString BadgeStr = TEXT("手动");
		FLinearColor BadgeCol = CWUITheme::VitalAP;
		if (Slot.SaveType == ECWSaveSlotType::Quick)
		{
			BadgeStr = TEXT("快速");
			BadgeCol = CWUITheme::VitalAmber;
		}
		else if (Slot.SaveType == ECWSaveSlotType::Auto)
		{
			BadgeStr = TEXT("自动");
			BadgeCol = CWUITheme::MutedTeal;
		}
		float BadgeTextW = 0.0f, BadgeTextH = 0.0f;
		HUD->GetTextSize(BadgeStr, BadgeTextW, BadgeTextH, nullptr, 0.72f * S);
		const float BadgeW = BadgeTextW + 12.0f * S;
		const float BadgeH = 16.0f * S;
		const float BadgeX = MidX;
		const float BadgeY = SlotY + 8.0f * S;
		HUD->DrawRect(FLinearColor(0.012f, 0.016f, 0.025f, 0.90f), BadgeX, BadgeY, BadgeW, BadgeH);
		HUD->DrawLine(BadgeX, BadgeY + BadgeH, BadgeX + BadgeW, BadgeY + BadgeH, BadgeCol, 1.0f);
		HUD->DrawTextCentered(BadgeStr, BadgeCol, BadgeX, BadgeY, BadgeW, BadgeH, 0.72f * S, false);

		const float NameX = BadgeX + BadgeW + 8.0f * S;
		HUD->DrawShadowedText(HUD->FitTextToWidth(Slot.DisplayName, MidX + MidW - NameX, 0.90f * S),
			bHover ? CWUITheme::GoldTitle : CWUITheme::TextPrimary, NameX, SlotY + 7.0f * S, 0.90f * S, 1.0f * S);

		// 中列第 2 行：区域 / 等级 / 生命 + 时间 / 游玩时长（异常值兜底）
		const FString DateStr = Slot.DateFormatted.StartsWith(TEXT("1970-")) ? TEXT("早期记录") : Slot.DateFormatted;
		const FString PlayStr = Slot.PlayTimeFormatted.IsEmpty() ? TEXT("--:--:--") : Slot.PlayTimeFormatted;
		const FString DetailStr = FString::Printf(TEXT("区域: %s  ·  Lv.%d  ·  HP %.0f/%.0f"),
			*Slot.LocationName, Slot.CharacterLevel, Slot.Health, Slot.MaxHealth);
		const FString TimeStr = FString::Printf(TEXT("%s  ·  游玩 %s"), *DateStr, *PlayStr);
		HUD->DrawShadowedText(HUD->FitTextToWidth(DetailStr, MidW, 0.76f * S),
			CWUITheme::TextSecondary, MidX, SlotY + 28.0f * S, 0.76f * S, 1.0f * S);
		HUD->DrawShadowedText(HUD->FitTextToWidth(TimeStr, MidW, 0.72f * S),
			CWUITheme::TextMuted, MidX, SlotY + 42.0f * S, 0.72f * S, 1.0f * S);

		// 右列：读取 / 删除 两个独立按钮并排右对齐（彻底修复与地标徽章叠压）
		const float ActionBtnH = 30.0f * S;
		const float LoadBtnW = 70.0f * S;
		const float DelBtnW = 56.0f * S;
		const float BtnGap = 10.0f * S;
		const float DelBtnX = CardX + CardW - DelBtnW - 12.0f * S;
		const float LoadBtnX = DelBtnX - LoadBtnW - BtnGap;
		const float ActionBtnY = SlotY + (CardH - ActionBtnH) * 0.5f;

		HUD->SaveSlotActionDeleteRects.Add(FBox2D(FVector2D(DelBtnX, ActionBtnY), FVector2D(DelBtnX + DelBtnW, ActionBtnY + ActionBtnH)));
		HUD->SaveSlotActionLoadRects.Add(FBox2D(FVector2D(LoadBtnX, ActionBtnY), FVector2D(LoadBtnX + LoadBtnW, ActionBtnY + ActionBtnH)));

		const bool bLoadHover = (bHover && HUD->HoveredSaveAction == 0);
		if (!HUD->DrawUIKitBrush(bLoadHover ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_PrimaryNormal")),
				LoadBtnX, ActionBtnY, LoadBtnW, ActionBtnH, bLoadHover ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, 10.0f * S))
		{
			HUD->DrawRect(bLoadHover ? CWUITheme::FallbackCardHover : CWUITheme::FallbackCardBg, LoadBtnX, ActionBtnY, LoadBtnW, ActionBtnH);
		}
		HUD->DrawTextCentered(TEXT("读取"), bLoadHover ? CWUITheme::GoldTitle : CWUITheme::TextPrimary,
			LoadBtnX, ActionBtnY, LoadBtnW, ActionBtnH, 0.84f * S, true);

		const bool bDelHover = (bHover && HUD->HoveredSaveAction == 1);
		if (!HUD->DrawUIKitBrush(bDelHover ? FName(TEXT("UI_Btn_DangerHover")) : FName(TEXT("UI_Btn_DangerNormal")),
				DelBtnX, ActionBtnY, DelBtnW, ActionBtnH, bDelHover ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, 10.0f * S))
		{
			HUD->DrawRect(bDelHover ? CWUITheme::VitalDanger : CWUITheme::FallbackCardBg, DelBtnX, ActionBtnY, DelBtnW, ActionBtnH);
		}
		HUD->DrawTextCentered(TEXT("删除"), CWUITheme::TextPrimary, DelBtnX, ActionBtnY, DelBtnW, ActionBtnH, 0.82f * S, true);

		SlotY += CardH + CardSpacing;
	}

	if (HUD->CachedSaveSlots.Num() == 0)
	{
		HUD->DrawTextCentered(TEXT("未找到任何存档文件，请先在游戏中或暂停菜单中保存"),
			CWUITheme::TextSecondary, L.ContentX, L.ContentY + 40.0f * S, L.ContentW, 24.0f * S, 0.92f * S, true);
	}

	// Back Button（纯中文 + 居中）
	const float BackBtnW = 200.0f * S;
	const float BackBtnH = 32.0f * S;
	const float BackBtnX = ModalX + (ModalW - BackBtnW) * 0.5f;
	const float BackBtnY = L.FooterY - BackBtnH - 2.0f * S;
	HUD->SaveBackToMenuButtonRect = FBox2D(FVector2D(BackBtnX, BackBtnY), FVector2D(BackBtnX + BackBtnW, BackBtnY + BackBtnH));

	const FName LoadBackSkin = HUD->bSaveBackToMenuHovered ? FName(TEXT("UI_Btn_PrimaryHover")) : FName(TEXT("UI_Btn_PrimaryNormal"));
	if (!HUD->DrawUIKitBrush(LoadBackSkin, BackBtnX, BackBtnY, BackBtnW, BackBtnH, HUD->bSaveBackToMenuHovered ? CWUITheme::SpriteHover : CWUITheme::SpriteNormal, CWUITheme::BtnMaxCornerPx))
	{
		HUD->DrawRect(HUD->bSaveBackToMenuHovered ? CWUITheme::FallbackCardHover : CWUITheme::FallbackCardBg, BackBtnX, BackBtnY, BackBtnW, BackBtnH);
	}
	HUD->DrawTextCentered(TEXT("返回主菜单 [Esc]"), HUD->bSaveBackToMenuHovered ? CWUITheme::GoldTitle : CWUITheme::TextPrimary,
		BackBtnX, BackBtnY, BackBtnW, BackBtnH, 0.88f * S, true);
}
