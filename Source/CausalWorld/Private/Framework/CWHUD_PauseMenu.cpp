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

void ACWHUD::OpenPauseMenu()
{
	bIsPauseMenuActive = true;
	PauseSubMenuMode = EPauseSubMenuMode::Main;
	HoveredPauseMenuItem = -1;

	bIsDialogueActive = false;
	bIsInventoryActive = false;
	bIsLootingActive = false;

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

void ACWHUD::ClosePauseMenu()
{
	bIsPauseMenuActive = false;
	PauseSubMenuMode = EPauseSubMenuMode::Main;
	HoveredPauseMenuItem = -1;
	PauseMenuButtonRects.Empty();
	SaveSlotRowRects.Empty();
	SaveSlotActionLoadRects.Empty();
	SaveSlotActionDeleteRects.Empty();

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

void ACWHUD::TogglePauseMenu()
{
	if (bIsPauseMenuActive)
	{
		if (PauseSubMenuMode != EPauseSubMenuMode::Main)
		{
			BackToPauseMainMenu();
		}
		else
		{
			ClosePauseMenu();
		}
	}
	else
	{
		OpenPauseMenu();
	}
}

void ACWHUD::OpenSaveGameBrowser()
{
	PauseSubMenuMode = EPauseSubMenuMode::SaveGameBrowser;
	RefreshSaveSlotList();
}

void ACWHUD::OpenLoadGameBrowser()
{
	PauseSubMenuMode = EPauseSubMenuMode::LoadGameBrowser;
	RefreshSaveSlotList();
}

void ACWHUD::BackToPauseMainMenu()
{
	PauseSubMenuMode = EPauseSubMenuMode::Main;
}

void ACWHUD::RefreshSaveSlotList()
{
	if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(this))
	{
		SaveMgr->EnumerateSaveSlots(CachedSaveSlots, true);
	}
}

void ACWHUD::DrawPauseMenuModal(float ScreenWidth, float ScreenHeight)
{
	// Fullscreen backdrop darkening mask
	DrawRect(FLinearColor(0.01f, 0.015f, 0.03f, 0.78f), 0.f, 0.f, ScreenWidth, ScreenHeight);

	const float MenuW = 460.0f;
	const float MenuH = 550.0f;
	const float MenuX = (ScreenWidth - MenuW) * 0.5f;
	const float MenuY = (ScreenHeight - MenuH) * 0.5f;

	// Shadow & Body
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.75f), MenuX + 6.0f, MenuY + 6.0f, MenuW, MenuH);
	DrawRect(FLinearColor(0.03f, 0.045f, 0.08f, 0.98f), MenuX, MenuY, MenuW, MenuH);

	// Borders
	const FLinearColor BlueBorder(0.2f, 0.65f, 0.95f, 0.92f);
	DrawLine(MenuX, MenuY, MenuX + MenuW, MenuY, BlueBorder, 2.0f);
	DrawLine(MenuX, MenuY + MenuH, MenuX + MenuW, MenuY + MenuH, BlueBorder, 2.0f);
	DrawLine(MenuX, MenuY, MenuX, MenuY + MenuH, BlueBorder, 2.0f);
	DrawLine(MenuX + MenuW, MenuY, MenuX + MenuW, MenuY + MenuH, BlueBorder, 2.0f);

	// Header Banner
	const float HeaderH = 50.0f;
	DrawRect(FLinearColor(0.06f, 0.09f, 0.16f, 0.98f), MenuX, MenuY, MenuW, HeaderH);
	DrawLine(MenuX, MenuY + HeaderH, MenuX + MenuW, MenuY + HeaderH, BlueBorder, 1.5f);

	DrawText(TEXT("系统暂停菜单 · SYSTEM PAUSE"), FLinearColor(1.0f, 0.88f, 0.35f), MenuX + 90.0f, MenuY + 14.0f, nullptr, 1.15f);

	// Player Status Briefing
	APlayerController* PC = GetOwningPlayerController();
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

	const FString Summary = FString::Printf(TEXT("生命: %.0f/%.0f  |  耐力: %.0f/%.0f  |  负重: %.1f/%.1f kg"), HP, MaxHP, AP, MaxAP, CurW, MaxW);
	DrawText(Summary, FLinearColor(0.7f, 0.82f, 0.95f), MenuX + 28.0f, MenuY + 62.0f, nullptr, 0.80f);

	// Menu Buttons
	const TCHAR* BtnLabels[] = {
		TEXT("【 继 续 游 戏 】  (Resume)"),
		TEXT("【 储 存 进 度 】  (Save Game Browser)"),
		TEXT("【 读 取 进 度 】  (Load Game Browser)"),
		TEXT("【 快 速 保 存 】  (Quick Save)"),
		TEXT("【 快 速 读 取 】  (Quick Load · F9)"),
		TEXT("【 角色与行囊 】  (Inventory & SPECIAL)"),
		TEXT("【 退 出 游 戏 】  (Quit Game)")
	};

	PauseMenuButtonRects.Empty();
	const float BtnW = 380.0f;
	const float BtnH = 40.0f;
	const float BtnSpacing = 10.0f;
	float BtnY = MenuY + 90.0f;

	for (int32 i = 0; i < 7; ++i)
	{
		const float BtnX = MenuX + (MenuW - BtnW) * 0.5f;
		PauseMenuButtonRects.Add(FBox2D(FVector2D(BtnX, BtnY), FVector2D(BtnX + BtnW, BtnY + BtnH)));

		const bool bHover = (HoveredPauseMenuItem == i);
		const FLinearColor BgCol = bHover ? FLinearColor(0.12f, 0.32f, 0.55f, 0.95f) : FLinearColor(0.05f, 0.08f, 0.14f, 0.88f);
		const FLinearColor BorderCol = bHover ? FLinearColor(0.4f, 0.85f, 1.0f, 1.0f) : FLinearColor(0.2f, 0.45f, 0.7f, 0.65f);
		const FLinearColor TextCol = bHover ? FLinearColor(1.0f, 0.92f, 0.45f) : FLinearColor(0.9f, 0.95f, 1.0f);

		DrawRect(BgCol, BtnX, BtnY, BtnW, BtnH);
		DrawLine(BtnX, BtnY, BtnX + BtnW, BtnY, BorderCol, 1.2f);
		DrawLine(BtnX, BtnY + BtnH, BtnX + BtnW, BtnY + BtnH, BorderCol, 1.2f);
		DrawLine(BtnX, BtnY, BtnX, BtnY + BtnH, BorderCol, 1.2f);
		DrawLine(BtnX + BtnW, BtnY, BtnX + BtnW, BtnY + BtnH, BorderCol, 1.2f);

		DrawText(BtnLabels[i], TextCol, BtnX + 48.0f, BtnY + 10.0f, nullptr, 0.88f);
		BtnY += BtnH + BtnSpacing;
	}

	// Footer Hint
	DrawText(TEXT("• 按 [Esc] 继续游戏 · 支持多槽位存档、快速读写与自动备份"),
		FLinearColor(0.45f, 0.75f, 1.0f, 0.85f), MenuX + 24.0f, MenuY + MenuH - 22.0f, nullptr, 0.75f);
}

void ACWHUD::DrawSaveGameBrowserModal(float ScreenWidth, float ScreenHeight)
{
	DrawRect(FLinearColor(0.01f, 0.015f, 0.03f, 0.82f), 0.f, 0.f, ScreenWidth, ScreenHeight);

	const float ModalW = 720.0f;
	const float ModalH = 580.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	// Background and Border
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.80f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	DrawRect(FLinearColor(0.03f, 0.045f, 0.08f, 0.98f), ModalX, ModalY, ModalW, ModalH);

	const FLinearColor GoldBorder(0.85f, 0.68f, 0.22f, 0.95f);
	DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
	DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
	DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);

	// Header
	const float HeaderH = 48.0f;
	DrawRect(FLinearColor(0.08f, 0.07f, 0.04f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, GoldBorder, 1.5f);
	DrawText(TEXT("储存游戏 · SAVE GAME (上古卷轴式存档槽位)"), FLinearColor(1.0f, 0.90f, 0.40f), ModalX + 24.0f, ModalY + 13.0f, nullptr, 1.15f);

	// Create New Save Button
	const float NewBtnW = ModalW - 48.0f;
	const float NewBtnH = 36.0f;
	const float NewBtnX = ModalX + 24.0f;
	const float NewBtnY = ModalY + 58.0f;
	SaveCreateNewButtonRect = FBox2D(FVector2D(NewBtnX, NewBtnY), FVector2D(NewBtnX + NewBtnW, NewBtnY + NewBtnH));

	const FLinearColor NewBtnBgCol = bSaveCreateNewHovered ? FLinearColor(0.85f, 0.70f, 0.22f, 0.98f) : FLinearColor(0.10f, 0.25f, 0.45f, 0.90f);
	DrawRect(NewBtnBgCol, NewBtnX, NewBtnY, NewBtnW, NewBtnH);
	DrawLine(NewBtnX, NewBtnY, NewBtnX + NewBtnW, NewBtnY, GoldBorder, 1.2f);
	DrawLine(NewBtnX, NewBtnY + NewBtnH, NewBtnX + NewBtnW, NewBtnY + NewBtnH, GoldBorder, 1.2f);
	DrawLine(NewBtnX, NewBtnY, NewBtnX, NewBtnY + NewBtnH, GoldBorder, 1.2f);
	DrawLine(NewBtnX + NewBtnW, NewBtnY, NewBtnX + NewBtnW, NewBtnY + NewBtnH, GoldBorder, 1.2f);

	DrawText(TEXT("+ 建立新存档槽位 (Create New Save)"),
		bSaveCreateNewHovered ? FLinearColor(0.05f, 0.05f, 0.05f) : FLinearColor(1.0f, 0.92f, 0.50f),
		NewBtnX + 200.0f, NewBtnY + 9.0f, nullptr, 0.95f);

	// Slot List
	SaveSlotRowRects.Empty();
	float SlotY = ModalY + 104.0f;
	const float CardW = ModalW - 48.0f;
	const float CardH = 68.0f;
	const float CardSpacing = 8.0f;

	const int32 DisplayCount = FMath::Min(CachedSaveSlots.Num(), 5);
	for (int32 i = 0; i < DisplayCount; ++i)
	{
		const FCWSaveSlotMetadata& Slot = CachedSaveSlots[i];
		const float CardX = ModalX + 24.0f;
		SaveSlotRowRects.Add(FBox2D(FVector2D(CardX, SlotY), FVector2D(CardX + CardW, SlotY + CardH)));

		const bool bHover = (HoveredSaveSlotIndex == i);
		const FLinearColor CardBg = bHover ? FLinearColor(0.12f, 0.22f, 0.38f, 0.96f) : FLinearColor(0.04f, 0.06f, 0.10f, 0.92f);
		const FLinearColor CardBorder = bHover ? FLinearColor(1.0f, 0.85f, 0.35f, 1.0f) : FLinearColor(0.25f, 0.40f, 0.60f, 0.70f);

		DrawRect(CardBg, CardX, SlotY, CardW, CardH);
		DrawLine(CardX, SlotY, CardX + CardW, SlotY, CardBorder, 1.2f);
		DrawLine(CardX, SlotY + CardH, CardX + CardW, SlotY + CardH, CardBorder, 1.2f);
		DrawLine(CardX, SlotY, CardX, SlotY + CardH, CardBorder, 1.2f);
		DrawLine(CardX + CardW, SlotY, CardX + CardW, SlotY + CardH, CardBorder, 1.2f);

		// Badge
		FString BadgeStr = TEXT("[手动]");
		FLinearColor BadgeCol = FLinearColor(0.2f, 0.9f, 0.4f);
		if (Slot.SaveType == ESaveSlotType::Quick)
		{
			BadgeStr = TEXT("[快速]");
			BadgeCol = FLinearColor(1.0f, 0.85f, 0.25f);
		}
		else if (Slot.SaveType == ESaveSlotType::Auto)
		{
			BadgeStr = TEXT("[自动]");
			BadgeCol = FLinearColor(0.3f, 0.8f, 1.0f);
		}
		DrawText(BadgeStr, BadgeCol, CardX + 12.0f, SlotY + 12.0f, nullptr, 0.88f);

		// Title & Location
		DrawText(Slot.DisplayName, bHover ? FLinearColor(1.0f, 0.95f, 0.6f) : FLinearColor::White, CardX + 68.0f, SlotY + 12.0f, nullptr, 0.92f);

		// Sub details
		const FString DetailStr = FString::Printf(TEXT("区域: %s  |  等级: Lv.%d  |  生命: %.0f/%.0f"),
			*Slot.LocationName, Slot.CharacterLevel, Slot.Health, Slot.MaxHealth);
		DrawText(DetailStr, FLinearColor(0.75f, 0.85f, 0.95f), CardX + 68.0f, SlotY + 34.0f, nullptr, 0.80f);

		// Timestamp & Playtime
		const FString TimeStr = FString::Printf(TEXT("时间: %s  |  游玩: %s"), *Slot.DateFormatted, *Slot.PlayTimeFormatted);
		DrawText(TimeStr, FLinearColor(0.60f, 0.70f, 0.85f), CardX + 68.0f, SlotY + 49.0f, nullptr, 0.75f);

		// Overwrite indicator
		DrawText(TEXT("[点击覆盖保存]"), bHover ? FLinearColor(1.0f, 0.85f, 0.35f) : FLinearColor(0.5f, 0.65f, 0.85f),
			CardX + CardW - 130.0f, SlotY + 24.0f, nullptr, 0.82f);

		SlotY += CardH + CardSpacing;
	}

	if (CachedSaveSlots.Num() == 0)
	{
		DrawText(TEXT("暂无存档记录，点击上方【+ 建立新存档槽位】创建"),
			FLinearColor(0.7f, 0.7f, 0.75f), ModalX + 160.0f, ModalY + 180.0f, nullptr, 0.95f);
	}

	// Back Button
	const float BackBtnW = 200.0f;
	const float BackBtnH = 34.0f;
	const float BackBtnX = ModalX + (ModalW - BackBtnW) * 0.5f;
	const float BackBtnY = ModalY + ModalH - BackBtnH - 12.0f;
	SaveBackToMenuButtonRect = FBox2D(FVector2D(BackBtnX, BackBtnY), FVector2D(BackBtnX + BackBtnW, BackBtnY + BackBtnH));

	const FLinearColor BackBtnBgCol = bSaveBackToMenuHovered ? FLinearColor(0.25f, 0.45f, 0.75f, 0.95f) : FLinearColor(0.08f, 0.12f, 0.20f, 0.90f);
	DrawRect(BackBtnBgCol, BackBtnX, BackBtnY, BackBtnW, BackBtnH);
	DrawLine(BackBtnX, BackBtnY, BackBtnX + BackBtnW, BackBtnY, GoldBorder, 1.2f);
	DrawLine(BackBtnX, BackBtnY + BackBtnH, BackBtnX + BackBtnW, BackBtnY + BackBtnH, GoldBorder, 1.2f);
	DrawLine(BackBtnX, BackBtnY, BackBtnX, BackBtnY + BackBtnH, GoldBorder, 1.2f);
	DrawLine(BackBtnX + BackBtnW, BackBtnY, BackBtnX + BackBtnW, BackBtnY + BackBtnH, GoldBorder, 1.2f);

	DrawText(TEXT("返 回 主 菜 单 (Back)"), bSaveBackToMenuHovered ? FLinearColor(1.0f, 0.95f, 0.5f) : FLinearColor::White,
		BackBtnX + 32.0f, BackBtnY + 8.0f, nullptr, 0.88f);
}

void ACWHUD::DrawLoadGameBrowserModal(float ScreenWidth, float ScreenHeight)
{
	DrawRect(FLinearColor(0.01f, 0.015f, 0.03f, 0.82f), 0.f, 0.f, ScreenWidth, ScreenHeight);

	const float ModalW = 720.0f;
	const float ModalH = 580.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	// Background and Border
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.80f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	DrawRect(FLinearColor(0.03f, 0.045f, 0.08f, 0.98f), ModalX, ModalY, ModalW, ModalH);

	const FLinearColor BlueBorder(0.2f, 0.65f, 0.95f, 0.92f);
	DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, BlueBorder, 2.0f);
	DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, BlueBorder, 2.0f);
	DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, BlueBorder, 2.0f);
	DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, BlueBorder, 2.0f);

	// Header
	const float HeaderH = 48.0f;
	DrawRect(FLinearColor(0.05f, 0.09f, 0.16f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, BlueBorder, 1.5f);
	DrawText(TEXT("读取进度 · LOAD GAME (上古卷轴式多存档管理)"), FLinearColor(0.35f, 0.85f, 1.0f), ModalX + 24.0f, ModalY + 13.0f, nullptr, 1.15f);

	// Slot List
	SaveSlotRowRects.Empty();
	SaveSlotActionLoadRects.Empty();
	SaveSlotActionDeleteRects.Empty();

	float SlotY = ModalY + 58.0f;
	const float CardW = ModalW - 48.0f;
	const float CardH = 68.0f;
	const float CardSpacing = 8.0f;

	const int32 DisplayCount = FMath::Min(CachedSaveSlots.Num(), 6);
	for (int32 i = 0; i < DisplayCount; ++i)
	{
		const FCWSaveSlotMetadata& Slot = CachedSaveSlots[i];
		const float CardX = ModalX + 24.0f;
		SaveSlotRowRects.Add(FBox2D(FVector2D(CardX, SlotY), FVector2D(CardX + CardW, SlotY + CardH)));

		const bool bHover = (HoveredSaveSlotIndex == i);
		const FLinearColor CardBg = bHover ? FLinearColor(0.10f, 0.22f, 0.38f, 0.96f) : FLinearColor(0.04f, 0.06f, 0.10f, 0.92f);
		const FLinearColor CardBorder = bHover ? FLinearColor(0.40f, 0.85f, 1.0f, 1.0f) : FLinearColor(0.20f, 0.35f, 0.55f, 0.70f);

		DrawRect(CardBg, CardX, SlotY, CardW, CardH);
		DrawLine(CardX, SlotY, CardX + CardW, SlotY, CardBorder, 1.2f);
		DrawLine(CardX, SlotY + CardH, CardX + CardW, SlotY + CardH, CardBorder, 1.2f);
		DrawLine(CardX, SlotY, CardX, SlotY + CardH, CardBorder, 1.2f);
		DrawLine(CardX + CardW, SlotY, CardX + CardW, SlotY + CardH, CardBorder, 1.2f);

		// Badge
		FString BadgeStr = TEXT("[手动]");
		FLinearColor BadgeCol = FLinearColor(0.2f, 0.9f, 0.4f);
		if (Slot.SaveType == ESaveSlotType::Quick)
		{
			BadgeStr = TEXT("[快速]");
			BadgeCol = FLinearColor(1.0f, 0.85f, 0.25f);
		}
		else if (Slot.SaveType == ESaveSlotType::Auto)
		{
			BadgeStr = TEXT("[自动]");
			BadgeCol = FLinearColor(0.3f, 0.8f, 1.0f);
		}
		DrawText(BadgeStr, BadgeCol, CardX + 12.0f, SlotY + 12.0f, nullptr, 0.88f);

		// Title & Location
		DrawText(Slot.DisplayName, bHover ? FLinearColor(1.0f, 0.95f, 0.6f) : FLinearColor::White, CardX + 68.0f, SlotY + 12.0f, nullptr, 0.92f);

		// Sub details
		const FString DetailStr = FString::Printf(TEXT("区域: %s  |  等级: Lv.%d  |  生命: %.0f/%.0f"),
			*Slot.LocationName, Slot.CharacterLevel, Slot.Health, Slot.MaxHealth);
		DrawText(DetailStr, FLinearColor(0.75f, 0.85f, 0.95f), CardX + 68.0f, SlotY + 34.0f, nullptr, 0.80f);

		// Timestamp & Playtime
		const FString TimeStr = FString::Printf(TEXT("时间: %s  |  游玩: %s"), *Slot.DateFormatted, *Slot.PlayTimeFormatted);
		DrawText(TimeStr, FLinearColor(0.60f, 0.70f, 0.85f), CardX + 68.0f, SlotY + 49.0f, nullptr, 0.75f);

		// Action Buttons: [读取] and [删除]
		const float ActionBtnH = 30.0f;
		const float LoadBtnW = 68.0f;
		const float DelBtnW = 54.0f;

		const float DelBtnX = CardX + CardW - DelBtnW - 12.0f;
		const float DelBtnY = SlotY + 18.0f;
		SaveSlotActionDeleteRects.Add(FBox2D(FVector2D(DelBtnX, DelBtnY), FVector2D(DelBtnX + DelBtnW, DelBtnY + ActionBtnH)));

		const float LoadBtnX = DelBtnX - LoadBtnW - 8.0f;
		const float LoadBtnY = SlotY + 18.0f;
		SaveSlotActionLoadRects.Add(FBox2D(FVector2D(LoadBtnX, LoadBtnY), FVector2D(LoadBtnX + LoadBtnW, LoadBtnY + ActionBtnH)));

		// Draw Load Button
		const bool bLoadHover = (HoveredSaveSlotIndex == i && HoveredSaveAction == 0);
		const FLinearColor LoadBgCol = bLoadHover ? FLinearColor(0.95f, 0.80f, 0.25f, 0.98f) : FLinearColor(0.18f, 0.38f, 0.65f, 0.90f);
		DrawRect(LoadBgCol, LoadBtnX, LoadBtnY, LoadBtnW, ActionBtnH);
		DrawLine(LoadBtnX, LoadBtnY, LoadBtnX + LoadBtnW, LoadBtnY, BlueBorder, 1.0f);
		DrawLine(LoadBtnX, LoadBtnY + ActionBtnH, LoadBtnX + LoadBtnW, LoadBtnY + ActionBtnH, BlueBorder, 1.0f);
		DrawLine(LoadBtnX, LoadBtnY, LoadBtnX, LoadBtnY + ActionBtnH, BlueBorder, 1.0f);
		DrawLine(LoadBtnX + LoadBtnW, LoadBtnY, LoadBtnX + LoadBtnW, LoadBtnY + ActionBtnH, BlueBorder, 1.0f);
		DrawText(TEXT("读取"), bLoadHover ? FLinearColor(0.05f, 0.05f, 0.05f) : FLinearColor::White, LoadBtnX + 18.0f, LoadBtnY + 7.0f, nullptr, 0.85f);

		// Draw Delete Button
		const bool bDelHover = (HoveredSaveSlotIndex == i && HoveredSaveAction == 1);
		const FLinearColor DelBgCol = bDelHover ? FLinearColor(0.90f, 0.20f, 0.20f, 0.98f) : FLinearColor(0.40f, 0.12f, 0.12f, 0.85f);
		DrawRect(DelBgCol, DelBtnX, DelBtnY, DelBtnW, ActionBtnH);
		DrawLine(DelBtnX, DelBtnY, DelBtnX + DelBtnW, DelBtnY, FLinearColor(0.8f, 0.2f, 0.2f), 1.0f);
		DrawLine(DelBtnX, DelBtnY + ActionBtnH, DelBtnX + DelBtnW, DelBtnY + ActionBtnH, FLinearColor(0.8f, 0.2f, 0.2f), 1.0f);
		DrawLine(DelBtnX, DelBtnY, DelBtnX, DelBtnY + ActionBtnH, FLinearColor(0.8f, 0.2f, 0.2f), 1.0f);
		DrawLine(DelBtnX + DelBtnW, DelBtnY, DelBtnX + DelBtnW, DelBtnY + ActionBtnH, FLinearColor(0.8f, 0.2f, 0.2f), 1.0f);
		DrawText(TEXT("删除"), FLinearColor::White, DelBtnX + 13.0f, DelBtnY + 7.0f, nullptr, 0.82f);

		SlotY += CardH + CardSpacing;
	}

	if (CachedSaveSlots.Num() == 0)
	{
		DrawText(TEXT("未找到任何存档文件，请先在游戏中或暂停菜单中保存"),
			FLinearColor(0.7f, 0.7f, 0.75f), ModalX + 170.0f, ModalY + 180.0f, nullptr, 0.95f);
	}

	// Back Button
	const float BackBtnW = 200.0f;
	const float BackBtnH = 34.0f;
	const float BackBtnX = ModalX + (ModalW - BackBtnW) * 0.5f;
	const float BackBtnY = ModalY + ModalH - BackBtnH - 12.0f;
	SaveBackToMenuButtonRect = FBox2D(FVector2D(BackBtnX, BackBtnY), FVector2D(BackBtnX + BackBtnW, BackBtnY + BackBtnH));

	const FLinearColor BackBtnBgCol = bSaveBackToMenuHovered ? FLinearColor(0.25f, 0.45f, 0.75f, 0.95f) : FLinearColor(0.08f, 0.12f, 0.20f, 0.90f);
	DrawRect(BackBtnBgCol, BackBtnX, BackBtnY, BackBtnW, BackBtnH);
	DrawLine(BackBtnX, BackBtnY, BackBtnX + BackBtnW, BackBtnY, BlueBorder, 1.2f);
	DrawLine(BackBtnX, BackBtnY + BackBtnH, BackBtnX + BackBtnW, BackBtnY + BackBtnH, BlueBorder, 1.2f);
	DrawLine(BackBtnX, BackBtnY, BackBtnX, BackBtnY + BackBtnH, BlueBorder, 1.2f);
	DrawLine(BackBtnX + BackBtnW, BackBtnY, BackBtnX + BackBtnW, BackBtnY + BackBtnH, BlueBorder, 1.2f);

	DrawText(TEXT("返 回 主 菜 单 (Back)"), bSaveBackToMenuHovered ? FLinearColor(1.0f, 0.95f, 0.5f) : FLinearColor::White,
		BackBtnX + 32.0f, BackBtnY + 8.0f, nullptr, 0.88f);
}
