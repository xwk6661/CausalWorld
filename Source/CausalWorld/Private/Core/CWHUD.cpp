// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/CWHUD.h"
#include "Core/HUD/CWHUDCompassRenderer.h"
#include "Core/HUD/CWHUDDialogueOverlay.h"
#include "Core/HUD/CWHUDOfferTrayOverlay.h"
#include "Core/HUD/CWHUDInventoryOverlay.h"
#include "Core/HUD/CWHUDCharacterSheetOverlay.h"
#include "Core/HUD/CWHUDLootingOverlay.h"
#include "Core/HUD/CWHUDPauseOverlay.h"
#include "UI/CWInventoryWidget.h"
#include "UI/CWCharacterSheetWidget.h"
#include "UI/CWCausalTelemetryWidget.h"
#include "HAL/IConsoleManager.h"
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

ACWHUD::ACWHUD()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;

	// 顶部 8 方位罗盘几何尺寸设定
	CompassWidth = 420.0f;
	CompassHeight = 32.0f;
	CompassTopOffset = 22.0f;
	CompassHalfFOV = 45.0f;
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
}

void ACWHUD::CloseAllModalStates()
{
	bIsDialogueActive = false;
	bIsInventoryActive = false;
	bIsCharacterSheetActive = false;
	bIsLootingActive = false;
	bIsPickpocketActive = false;
	bIsPauseMenuActive = false;
	bIsReadingDocument = false;
	CurrentDialogueNPC = nullptr;
	CurrentDialogueInteractable = nullptr;
	CurrentLootingNPC = nullptr;
	CurrentLootingInteractable = nullptr;
	SceneDialogueActionIDs.Empty();
	SceneDialogueActionLabels.Empty();
	SceneDialogueActionTags.Empty();

	if (ActiveInventoryWidget && ActiveInventoryWidget->IsInViewport())
	{
		ActiveInventoryWidget->OnModalClosed();
		ActiveInventoryWidget->RemoveFromParent();
	}
	if (ActiveCharacterSheetWidget && ActiveCharacterSheetWidget->IsInViewport())
	{
		ActiveCharacterSheetWidget->OnModalClosed();
		ActiveCharacterSheetWidget->RemoveFromParent();
	}
}

void ACWHUD::RegisterPOI(FName Name, const FVector& Location, FLinearColor Color)
{
	// 若已存在同名地标，更新其坐标与着色
	for (FCWCompassPOI& POI : TrackedPOIs)
	{
		if (POI.Name == Name)
		{
			POI.WorldLocation = Location;
			POI.MarkerColor = Color;
			return;
		}
	}

	// 否则注册新地标
	FCWCompassPOI NewPOI;
	NewPOI.Name = Name;
	NewPOI.WorldLocation = Location;
	NewPOI.MarkerColor = Color;
	TrackedPOIs.Add(NewPOI);
}

bool ACWHUD::CalculateCompassPosition(
	float CenterX,
	float BarWidth,
	float HalfFOV,
	float CameraYaw,
	float TargetYaw,
	float& OutScreenX)
{
	// 计算摄像机朝向角与地标偏航角之间的标准化差值 [-180, 180]
	float DeltaYaw = FRotator::NormalizeAxis(TargetYaw - CameraYaw);
	if (FMath::Abs(DeltaYaw) > HalfFOV)
	{
		return false; // 超出罗盘半视场角，不渲染
	}

	// 映射到 [-1.0, 1.0] 空间并转换为屏幕像素坐标
	const float NormalizedOffset = DeltaYaw / HalfFOV;
	OutScreenX = CenterX + (NormalizedOffset * (BarWidth * 0.5f));
	return true;
}

int32 ACWHUD::DrawWrappedText(
	const FString& InText,
	const FLinearColor& Color,
	float StartX,
	float StartY,
	float MaxWidth,
	float LineSpacing,
	float Scale,
	UFont* InFont)
{
	if (InText.IsEmpty() || MaxWidth <= 0.0f)
	{
		return 0;
	}

	TArray<FString> SourceParagraphs;
	InText.ParseIntoArrayLines(SourceParagraphs, false);

	float CurrentY = StartY;
	int32 LineCount = 0;

	// 逐段逐字贪心断行算法，完美兼容 CJK 宽字符与标点
	for (const FString& Paragraph : SourceParagraphs)
	{
		if (Paragraph.IsEmpty())
		{
			CurrentY += LineSpacing;
			LineCount++;
			continue;
		}

		FString CurrentLine = TEXT("");
		for (int32 CharIdx = 0; CharIdx < Paragraph.Len(); ++CharIdx)
		{
			FString TestLine = CurrentLine + Paragraph.Mid(CharIdx, 1);
			float TestW = 0.f, TestH = 0.f;
			GetTextSize(TestLine, TestW, TestH, InFont, Scale);

			if (TestW > MaxWidth && !CurrentLine.IsEmpty())
			{
				DrawText(CurrentLine, Color, StartX, CurrentY, InFont, Scale);
				CurrentY += LineSpacing;
				LineCount++;
				CurrentLine = Paragraph.Mid(CharIdx, 1);
			}
			else
			{
				CurrentLine = TestLine;
			}
		}

		if (!CurrentLine.IsEmpty())
		{
			DrawText(CurrentLine, Color, StartX, CurrentY, InFont, Scale);
			CurrentY += LineSpacing;
			LineCount++;
		}
	}

	return LineCount;
}

void ACWHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas)
	{
		return;
	}

	const float ScreenWidth = Canvas->ClipX;
	const float ScreenHeight = Canvas->ClipY;
	const float CenterX = ScreenWidth * 0.5f;
	const float CenterY = ScreenHeight * 0.5f;

	APlayerController* PC = GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const float CameraYaw = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraRotation().Yaw : 0.0f;
	const FVector PawnLoc = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;

	if (bIsPauseMenuActive)
	{
		float MouseX = 0.f, MouseY = 0.f;
		if (PC && PC->GetMousePosition(MouseX, MouseY))
		{
			const FVector2D MousePos(MouseX, MouseY);

			if (PauseSubMenuMode == ECWPauseSubMenuMode::Main)
			{
				HoveredPauseMenuItem = -1;
				for (int32 i = 0; i < PauseMenuButtonRects.Num(); ++i)
				{
					if (PauseMenuButtonRects[i].bIsValid && PauseMenuButtonRects[i].IsInside(MousePos))
					{
						HoveredPauseMenuItem = i;
						break;
					}
				}
			}
			else if (PauseSubMenuMode == ECWPauseSubMenuMode::SaveGameBrowser)
			{
				bSaveCreateNewHovered = SaveCreateNewButtonRect.bIsValid && SaveCreateNewButtonRect.IsInside(MousePos);
				bSaveBackToMenuHovered = SaveBackToMenuButtonRect.bIsValid && SaveBackToMenuButtonRect.IsInside(MousePos);
				HoveredSaveSlotIndex = -1;
				for (int32 i = 0; i < SaveSlotRowRects.Num(); ++i)
				{
					if (SaveSlotRowRects[i].bIsValid && SaveSlotRowRects[i].IsInside(MousePos))
					{
						HoveredSaveSlotIndex = i;
						break;
					}
				}
			}
			else if (PauseSubMenuMode == ECWPauseSubMenuMode::LoadGameBrowser)
			{
				bSaveBackToMenuHovered = SaveBackToMenuButtonRect.bIsValid && SaveBackToMenuButtonRect.IsInside(MousePos);
				HoveredSaveSlotIndex = -1;
				HoveredSaveAction = -1;
				for (int32 i = 0; i < CachedSaveSlots.Num(); ++i)
				{
					if (SaveSlotActionLoadRects.IsValidIndex(i) && SaveSlotActionLoadRects[i].bIsValid && SaveSlotActionLoadRects[i].IsInside(MousePos))
					{
						HoveredSaveSlotIndex = i;
						HoveredSaveAction = 0; // Load
						break;
					}
					if (SaveSlotActionDeleteRects.IsValidIndex(i) && SaveSlotActionDeleteRects[i].bIsValid && SaveSlotActionDeleteRects[i].IsInside(MousePos))
					{
						HoveredSaveSlotIndex = i;
						HoveredSaveAction = 1; // Delete
						break;
					}
					if (SaveSlotRowRects.IsValidIndex(i) && SaveSlotRowRects[i].bIsValid && SaveSlotRowRects[i].IsInside(MousePos))
					{
						HoveredSaveSlotIndex = i;
						HoveredSaveAction = 0; // Default click row = Load
						break;
					}
				}
			}
		}

		if (PauseSubMenuMode == ECWPauseSubMenuMode::Main)
		{
			DrawPauseMenuModal(ScreenWidth, ScreenHeight);
		}
		else if (PauseSubMenuMode == ECWPauseSubMenuMode::SaveGameBrowser)
		{
			DrawSaveGameBrowserModal(ScreenWidth, ScreenHeight);
		}
		else if (PauseSubMenuMode == ECWPauseSubMenuMode::LoadGameBrowser)
		{
			DrawLoadGameBrowserModal(ScreenWidth, ScreenHeight);
		}
	}
	else if (bIsReadingDocument)
	{
		float MouseX = 0.f, MouseY = 0.f;
		bDocumentCloseHovered = false;
		if (PC && PC->GetMousePosition(MouseX, MouseY))
		{
			const FVector2D MousePos(MouseX, MouseY);
			bDocumentCloseHovered = DocumentCloseButtonRect.bIsValid && DocumentCloseButtonRect.IsInside(MousePos);
		}
		DrawDocumentReaderModal(ScreenWidth, ScreenHeight);
	}
	else if (bIsLootingActive)
	{
		// Update Looting Hover State
		float MouseX = 0.f, MouseY = 0.f;
		HoveredLootItemIndex = -1;
		bLootTakeAllHovered = false;
		bLootCloseHovered = false;

		if (PC && PC->GetMousePosition(MouseX, MouseY))
		{
			const FVector2D MousePos(MouseX, MouseY);
			bLootTakeAllHovered = LootTakeAllButtonRect.bIsValid && LootTakeAllButtonRect.IsInside(MousePos);
			bLootCloseHovered = LootCloseButtonRect.bIsValid && LootCloseButtonRect.IsInside(MousePos);

			for (int32 i = 0; i < LootItemButtonRects.Num(); ++i)
			{
				if (LootItemButtonRects[i].bIsValid && LootItemButtonRects[i].IsInside(MousePos))
				{
					HoveredLootItemIndex = i;
					break;
				}
			}
		}

		DrawLootingModal(ScreenWidth, ScreenHeight);
	}
	else if (bIsPickpocketActive)
	{
		// Update Pickpocketing Hover State
		float MouseX = 0.f, MouseY = 0.f;
		HoveredStealItemIndex = -1;
		bPickpocketCloseHovered = false;

		if (PC && PC->GetMousePosition(MouseX, MouseY))
		{
			const FVector2D MousePos(MouseX, MouseY);
			bPickpocketCloseHovered = PickpocketCloseButtonRect.bIsValid && PickpocketCloseButtonRect.IsInside(MousePos);

			for (int32 i = 0; i < PickpocketStealButtonRects.Num(); ++i)
			{
				if (PickpocketStealButtonRects[i].bIsValid && PickpocketStealButtonRects[i].IsInside(MousePos))
				{
					HoveredStealItemIndex = i;
					break;
				}
			}
		}

		DrawPickpocketingModal(ScreenWidth, ScreenHeight);
	}
	else if (bIsDialogueActive)
	{
		// Update mouse hover states
		float MouseX = 0.f, MouseY = 0.f;
		if (PC && PC->GetMousePosition(MouseX, MouseY))
		{
			const FVector2D MousePos(MouseX, MouseY);
			HoveredOptionIndex = -1;
			for (int32 i = 0; i < DynamicOptionRects.Num(); ++i)
			{
				if (DynamicOptionRects[i].bIsValid && DynamicOptionRects[i].IsInside(MousePos))
				{
					HoveredOptionIndex = i + 1;
					break;
				}
			}
			if (HoveredOptionIndex == -1)
			{
				for (int32 i = 0; i < 3; ++i)
				{
					if (OptionRects[i].bIsValid && OptionRects[i].IsInside(MousePos))
					{
						HoveredOptionIndex = i + 1;
						break;
					}
				}
			}
			bCloseButtonHovered = CloseButtonRect.bIsValid && CloseButtonRect.IsInside(MousePos);
		}

		// Draw Dialogue Modal ONLY
		DrawDialogueNegotiationModal(ScreenWidth, ScreenHeight);
	}
	else if (bIsCharacterSheetActive)
	{
		float MouseX = 0.f, MouseY = 0.f;
		bCloseButtonHovered = false;
		HoveredStatPlusName = NAME_None;
		HoveredSkillPlusName = NAME_None;

		if (PC && PC->GetMousePosition(MouseX, MouseY))
		{
			const FVector2D MousePos(MouseX, MouseY);
			bCloseButtonHovered = CloseButtonRect.bIsValid && CloseButtonRect.IsInside(MousePos);
			for (const auto& Pair : StatPlusButtonRects)
			{
				if (Pair.Value.bIsValid && Pair.Value.IsInside(MousePos))
				{
					HoveredStatPlusName = Pair.Key;
					break;
				}
			}
			for (const auto& Pair : SkillPlusButtonRects)
			{
				if (Pair.Value.bIsValid && Pair.Value.IsInside(MousePos))
				{
					HoveredSkillPlusName = Pair.Key;
					break;
				}
			}
		}

		DrawCharacterSheetModal(ScreenWidth, ScreenHeight);
	}
	else if (bIsInventoryActive)
	{
		// Update close button hover and item grid / inspector buttons hover
		float MouseX = 0.f, MouseY = 0.f;
		bCloseButtonHovered = false;
		HoveredDropItemIndex = -1;
		HoveredUseItemIndex = -1;
		HoveredInventorySlotIndex = -1;

		if (PC && PC->GetMousePosition(MouseX, MouseY))
		{
			const FVector2D MousePos(MouseX, MouseY);
			bCloseButtonHovered = CloseButtonRect.bIsValid && CloseButtonRect.IsInside(MousePos);

			for (int32 i = 0; i < InventorySlotRects.Num(); ++i)
			{
				if (InventorySlotRects[i].bIsValid && InventorySlotRects[i].IsInside(MousePos))
				{
					HoveredInventorySlotIndex = i;
					break;
				}
			}

			if (InventoryInspectorUseRect.bIsValid && InventoryInspectorUseRect.IsInside(MousePos) && InventoryInspectorSlotIndex != INDEX_NONE)
			{
				HoveredUseItemIndex = InventoryInspectorSlotIndex;
			}
			if (InventoryInspectorDropRect.bIsValid && InventoryInspectorDropRect.IsInside(MousePos) && InventoryInspectorSlotIndex != INDEX_NONE)
			{
				HoveredDropItemIndex = InventoryInspectorSlotIndex;
			}
		}

		// Draw Commercial RPG Inventory Grid + Inspector
		DrawCharacterInventoryModal(ScreenWidth, ScreenHeight);
	}
	else
	{
		// 1. Compass Bar
		DrawCompassBar(CenterX, CompassTopOffset, CameraYaw, PawnLoc);

		// Draw Crosshair
		DrawCrosshair(CenterX, CenterY);

		// Draw Stealth Reticle (if in stealth)
		DrawStealthReticle(CenterX, CenterY);

		// Draw Interaction Prompts
		DrawInteractionPrompt(CenterX, CenterY);

		// Draw Controls Guide (Bottom-Left) - Toggleable, default OFF for clean immersion
		if (bShowControlsHelp)
		{
			DrawControlsHelp(ScreenWidth, ScreenHeight);
		}

		// Draw Top-Right Situation Briefing Widget
		DrawSituationWidget(ScreenWidth, ScreenHeight);

		// Draw Combat HUD (HP, AP, Hit Feedback & Floating Numbers)
		DrawCombatHUD(ScreenWidth, ScreenHeight);
	}

	// Always overlay notifications at top center
	DrawNotifications(CenterX, CompassTopOffset + CompassHeight + 16.0f);
}

void ACWHUD::HandleMouseClick()
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC)
	{
		return;
	}

	float MouseX = 0.f, MouseY = 0.f;
	if (!PC->GetMousePosition(MouseX, MouseY))
	{
		return;
	}
	const FVector2D MousePos(MouseX, MouseY);

	// Case 1: Pause Menu is active
	if (bIsPauseMenuActive)
	{
		UCWSaveManager* SaveMgr = UCWSaveManager::Get(this);
		ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;

		if (PauseSubMenuMode == ECWPauseSubMenuMode::Main)
		{
			int32 ClickedItem = HoveredPauseMenuItem;
			if (ClickedItem < 0)
			{
				for (int32 i = 0; i < PauseMenuButtonRects.Num(); ++i)
				{
					if (PauseMenuButtonRects[i].bIsValid && PauseMenuButtonRects[i].IsInside(MousePos))
					{
						ClickedItem = i;
						break;
					}
				}
			}

			if (ClickedItem >= 0)
			{
				switch (ClickedItem)
				{
				case 0: // 继续游戏 (Resume)
					ClosePauseMenu();
					break;
				case 1: // 角色属性 (Character Sheet [K])
					ClosePauseMenu();
					OpenCharacterSheet();
					break;
				case 2: // 随身行囊 (Inventory [I])
					ClosePauseMenu();
					OpenInventory();
					break;
				case 3: // 储存游戏 (Save Game Browser)
					OpenSaveGameBrowser();
					break;
				case 4: // 读取进度 (Load Game Browser)
					OpenLoadGameBrowser();
					break;
				case 5: // 快速保存 (Quick Save)
					if (SaveMgr)
					{
						SaveMgr->QuickSave();
					}
					else if (PlayerChar)
					{
						PlayerChar->QuickSaveGame();
					}
					break;
				case 6: // 快速读取 (Quick Load)
					ClosePauseMenu();
					if (SaveMgr)
					{
						SaveMgr->QuickLoad();
					}
					else if (PlayerChar)
					{
						PlayerChar->QuickLoadGame();
					}
					break;
				case 7: // 退出游戏 (Quit Game)
					UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
					break;
				default:
					break;
				}
			}
			return;
		}
		else if (PauseSubMenuMode == ECWPauseSubMenuMode::SaveGameBrowser)
		{
			if (bSaveBackToMenuHovered || (SaveBackToMenuButtonRect.bIsValid && SaveBackToMenuButtonRect.IsInside(MousePos)))
			{
				BackToPauseMainMenu();
				return;
			}
			if (bSaveCreateNewHovered || (SaveCreateNewButtonRect.bIsValid && SaveCreateNewButtonRect.IsInside(MousePos)))
			{
				if (SaveMgr)
				{
					FString NewSlot = SaveMgr->GenerateNewManualSlotName();
					SaveMgr->SaveGame(NewSlot, ECWSaveSlotType::Manual);
					RefreshSaveSlotList();
				}
				return;
			}
			for (int32 i = 0; i < SaveSlotRowRects.Num(); ++i)
			{
				if (SaveSlotRowRects[i].bIsValid && SaveSlotRowRects[i].IsInside(MousePos))
				{
					if (CachedSaveSlots.IsValidIndex(i) && SaveMgr)
					{
						SaveMgr->SaveGame(CachedSaveSlots[i].SlotName, CachedSaveSlots[i].SaveType, CachedSaveSlots[i].DisplayName);
						RefreshSaveSlotList();
					}
					return;
				}
			}
			return;
		}
		else if (PauseSubMenuMode == ECWPauseSubMenuMode::LoadGameBrowser)
		{
			if (bSaveBackToMenuHovered || (SaveBackToMenuButtonRect.bIsValid && SaveBackToMenuButtonRect.IsInside(MousePos)))
			{
				BackToPauseMainMenu();
				return;
			}
			for (int32 i = 0; i < CachedSaveSlots.Num(); ++i)
			{
				// Load button check
				if (SaveSlotActionLoadRects.IsValidIndex(i) && SaveSlotActionLoadRects[i].bIsValid && SaveSlotActionLoadRects[i].IsInside(MousePos))
				{
					if (SaveMgr)
					{
						ClosePauseMenu();
						SaveMgr->LoadGame(CachedSaveSlots[i].SlotName);
					}
					return;
				}
				// Delete button check
				if (SaveSlotActionDeleteRects.IsValidIndex(i) && SaveSlotActionDeleteRects[i].bIsValid && SaveSlotActionDeleteRects[i].IsInside(MousePos))
				{
					if (SaveMgr)
					{
						SaveMgr->DeleteSaveSlot(CachedSaveSlots[i].SlotName);
						RefreshSaveSlotList();
					}
					return;
				}
				// Direct row click -> Load
				if (SaveSlotRowRects.IsValidIndex(i) && SaveSlotRowRects[i].bIsValid && SaveSlotRowRects[i].IsInside(MousePos))
				{
					if (SaveMgr)
					{
						ClosePauseMenu();
						SaveMgr->LoadGame(CachedSaveSlots[i].SlotName);
					}
					return;
				}
			}
			return;
		}
	}

	// Case 2: Corpse Looting is active (Skyrim-style)
	if (bIsLootingActive)
	{
		// 1. Close button check
		if (bLootCloseHovered || (LootCloseButtonRect.bIsValid && LootCloseButtonRect.IsInside(MousePos)))
		{
			CloseLooting();
			return;
		}

		// 2. Take All button check
		if (bLootTakeAllHovered || (LootTakeAllButtonRect.bIsValid && LootTakeAllButtonRect.IsInside(MousePos)))
		{
			LootAllItems();
			return;
		}

		// 3. Single Item pickup check
		if (HoveredLootItemIndex >= 0)
		{
			LootItem(HoveredLootItemIndex);
			return;
		}

		for (int32 i = 0; i < LootItemButtonRects.Num(); ++i)
		{
			if (LootItemButtonRects[i].bIsValid && LootItemButtonRects[i].IsInside(MousePos))
			{
				LootItem(i);
				return;
			}
		}
		return;
	}

	// Case 3: Pickpocketing is active (含双向窃取 / 潜行栽赃)
	if (bIsPickpocketActive)
	{
		// 1. Close button check
		if (bPickpocketCloseHovered || (PickpocketCloseButtonRect.bIsValid && PickpocketCloseButtonRect.IsInside(MousePos)))
		{
			ClosePickpocketing();
			return;
		}

		// 1.5 Steal / Plant tab toggle check
		if (PickpocketStealTabRect.bIsValid && PickpocketStealTabRect.IsInside(MousePos))
		{
			bPickpocketPlantTab = false;
			return;
		}
		if (PickpocketPlantTabRect.bIsValid && PickpocketPlantTabRect.IsInside(MousePos))
		{
			bPickpocketPlantTab = true;
			return;
		}

		if (bPickpocketPlantTab)
		{
			for (int32 i = 0; i < PickpocketPlantButtonRects.Num(); ++i)
			{
				if (PickpocketPlantButtonRects[i].bIsValid && PickpocketPlantButtonRects[i].IsInside(MousePos) &&
					PickpocketPlantPlayerIndices.IsValidIndex(i))
				{
					PlantItem(PickpocketPlantPlayerIndices[i]);
					return;
				}
			}
			return;
		}

		// 2. Single Item steal check
		if (HoveredStealItemIndex >= 0)
		{
			StealItem(HoveredStealItemIndex);
			return;
		}

		for (int32 i = 0; i < PickpocketStealButtonRects.Num(); ++i)
		{
			if (PickpocketStealButtonRects[i].bIsValid && PickpocketStealButtonRects[i].IsInside(MousePos))
			{
				StealItem(i);
				return;
			}
		}
		return;
	}

	// Case 2.5: Document reading modal is open
	if (bIsReadingDocument)
	{
		CloseDocumentReader();
		return;
	}

	// Case 2.8: Independent Character Sheet is open ([K])
	if (bIsCharacterSheetActive)
	{
		if (bCloseButtonHovered || (CloseButtonRect.bIsValid && CloseButtonRect.IsInside(MousePos)))
		{
			CloseCharacterSheet();
			return;
		}
		if (CharSheetSwitchToInventoryRect.bIsValid && CharSheetSwitchToInventoryRect.IsInside(MousePos))
		{
			OpenInventory();
			return;
		}
		for (const auto& Pair : StatPlusButtonRects)
		{
			if (Pair.Value.bIsValid && Pair.Value.IsInside(MousePos))
			{
				if (APawn* Pawn = PC ? PC->GetPawn() : nullptr)
				{
					if (UCWSpecialStatsComponent* Stats = Pawn->FindComponentByClass<UCWSpecialStatsComponent>())
					{
						if (Stats->AllocateStatPoint(Pair.Key))
						{
							ShowNotification(FString::Printf(TEXT("【属性提升】%s 属性已提升！剩余属性点: %d"),
								*Pair.Key.ToString(), Stats->UnassignedStatPoints),
								FLinearColor(1.0f, 0.88f, 0.25f), 2.5f);
							return;
						}
					}
				}
			}
		}
		for (const auto& Pair : SkillPlusButtonRects)
		{
			if (Pair.Value.bIsValid && Pair.Value.IsInside(MousePos))
			{
				if (APawn* Pawn = PC ? PC->GetPawn() : nullptr)
				{
					if (UCWSpecialStatsComponent* Stats = Pawn->FindComponentByClass<UCWSpecialStatsComponent>())
					{
						if (Stats->AllocateSkillPoint(Pair.Key))
						{
							ShowNotification(FString::Printf(TEXT("【技能强化】%s 技能已提升至 %d！剩余技能点: %d"),
								*Pair.Key.ToString(), Stats->GetDerivedSkill(Pair.Key), Stats->UnassignedSkillPoints),
								FLinearColor(0.2f, 0.9f, 0.45f), 2.5f);
							return;
						}
					}
				}
			}
		}
		return;
	}

	// Case 3: Commercial Inventory is open ([I] / [Tab])
	if (bIsInventoryActive)
	{
		if (bCloseButtonHovered || (CloseButtonRect.bIsValid && CloseButtonRect.IsInside(MousePos)))
		{
			CloseInventory();
			return;
		}

		if (InventorySwitchToCharSheetRect.bIsValid && InventorySwitchToCharSheetRect.IsInside(MousePos))
		{
			OpenCharacterSheet();
			return;
		}

		for (int32 i = 0; i < InventoryCategoryTabRects.Num(); ++i)
		{
			if (InventoryCategoryTabRects[i].bIsValid && InventoryCategoryTabRects[i].IsInside(MousePos))
			{
				InventoryCategoryFilter = i;
				SelectedInventorySlotIndex = 0;
				return;
			}
		}

		for (int32 i = 0; i < InventorySlotRects.Num(); ++i)
		{
			if (InventorySlotRects[i].bIsValid && InventorySlotRects[i].IsInside(MousePos))
			{
				if (InventorySlotBackingIndices.IsValidIndex(i) && InventorySlotBackingIndices[i] != INDEX_NONE)
				{
					SelectedInventorySlotIndex = InventorySlotBackingIndices[i];
				}
				return;
			}
		}

		if (InventoryInspectorUseRect.bIsValid && InventoryInspectorUseRect.IsInside(MousePos) && InventoryInspectorSlotIndex != INDEX_NONE)
		{
			UseInventoryItem(InventoryInspectorSlotIndex);
			return;
		}

		if (InventoryInspectorDropRect.bIsValid && InventoryInspectorDropRect.IsInside(MousePos) && InventoryInspectorSlotIndex != INDEX_NONE)
		{
			DropInventoryItem(InventoryInspectorSlotIndex);
			return;
		}
		return;
	}

	// Case 4: Dialogue is open
	if (bIsDialogueActive)
	{
		// 1. Close button check
		if (bCloseButtonHovered || (CloseButtonRect.bIsValid && CloseButtonRect.IsInside(MousePos)))
		{
			CloseDialogue();
			return;
		}

		// 1.2 Dialogue History Drawer Toggle
		if (DialogueHistoryToggleRect.bIsValid && DialogueHistoryToggleRect.IsInside(MousePos))
		{
			bShowDialogueHistory = !bShowDialogueHistory;
			DialogueHistoryScrollOffset = 0;
			return;
		}

		// 1.3 When History Drawer is open, handle history scrolling and swallow clicks
		if (bShowDialogueHistory)
		{
			if (DialogueHistoryUpRect.bIsValid && DialogueHistoryUpRect.IsInside(MousePos))
			{
				DialogueHistoryScrollOffset = FMath::Max(0, DialogueHistoryScrollOffset - 1);
				return;
			}
			if (DialogueHistoryDownRect.bIsValid && DialogueHistoryDownRect.IsInside(MousePos))
			{
				DialogueHistoryScrollOffset++;
				return;
			}
			return;
		}

		// 1.4 Click speech box to skip typewriter immediately if still typing
		if (!bDialogueTypewriterComplete && DialogueSpeechBoxRect.bIsValid && DialogueSpeechBoxRect.IsInside(MousePos))
		{
			SkipDialogueTypewriter();
			return;
		}

		// 1.5 Offer Tray mode toggle (only for NPC dialogue)
		if (CurrentDialogueNPC && OfferTrayTabToggleRect.bIsValid && OfferTrayTabToggleRect.IsInside(MousePos))
		{
			bOfferTrayTabActive = !bOfferTrayTabActive;
			OfferTrayChipPage = 0;
			return;
		}

		if (bOfferTrayTabActive)
		{
			if (OfferTrayCatItemsRect.bIsValid && OfferTrayCatItemsRect.IsInside(MousePos))
			{
				OfferTrayChipCategory = 0;
				OfferTrayChipPage = 0;
				return;
			}
			if (OfferTrayCatCluesRect.bIsValid && OfferTrayCatCluesRect.IsInside(MousePos))
			{
				OfferTrayChipCategory = 1;
				OfferTrayChipPage = 0;
				return;
			}
			if (OfferTrayChipPrevRect.bIsValid && OfferTrayChipPrevRect.IsInside(MousePos))
			{
				OfferTrayChipPage = FMath::Max(0, OfferTrayChipPage - 1);
				return;
			}
			if (OfferTrayChipNextRect.bIsValid && OfferTrayChipNextRect.IsInside(MousePos))
			{
				OfferTrayChipPage++;
				return;
			}

			for (int32 i = 0; i < OfferTrayIntentRects.Num(); ++i)
			{
				if (OfferTrayIntentRects[i].bIsValid && OfferTrayIntentRects[i].IsInside(MousePos))
				{
					OfferTrayIntent = static_cast<ECWSocialIntent>(i);
					return;
				}
			}

			for (int32 i = 0; i < OfferTrayChipRects.Num(); ++i)
			{
				if (OfferTrayChipRects[i].bIsValid && OfferTrayChipRects[i].IsInside(MousePos) && OfferTrayChipIDs.IsValidIndex(i))
				{
					const FName ChipID = OfferTrayChipIDs[i];
					if (OfferTraySelectedChips.Contains(ChipID))
					{
						OfferTraySelectedChips.Remove(ChipID);
					}
					else if (OfferTraySelectedChips.Num() < 2)
					{
						OfferTraySelectedChips.Add(ChipID);
					}
					return;
				}
			}

			for (int32 i = 0; i < OfferTrayTargetRects.Num(); ++i)
			{
				if (OfferTrayTargetRects[i].bIsValid && OfferTrayTargetRects[i].IsInside(MousePos) && OfferTrayTargetIDs.IsValidIndex(i))
				{
					OfferTrayOptionalTarget = OfferTrayTargetIDs[i];
					return;
				}
			}

			for (int32 i = 0; i < OfferTrayProposalRects.Num(); ++i)
			{
				if (OfferTrayProposalRects[i].bIsValid && OfferTrayProposalRects[i].IsInside(MousePos) && OfferTrayProposals.IsValidIndex(i))
				{
					const FCWCausalOfferProposal& Prop = OfferTrayProposals[i];
					OfferTrayIntent = Prop.Intent;
					OfferTraySelectedChips = Prop.ChipIDs;
					OfferTrayOptionalTarget = Prop.OptionalTargetID;
					return;
				}
			}

			if (OfferTraySubmitRect.bIsValid && OfferTraySubmitRect.IsInside(MousePos))
			{
				if (bOfferTrayAwaitingResponse)
				{
					if (UWorld* World = GetWorld())
					{
						if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
						{
							if (GM->InteractionDispatcher)
							{
								GM->InteractionDispatcher->CancelPendingOfferTray(CurrentDialogueNPC);
							}
						}
					}
					bOfferTrayAwaitingResponse = false;
				}
				else
				{
					SubmitOfferTray();
				}
				return;
			}
			return;
		}

		// 2. Scroll Up/Down arrow button check
		if (DialogueScrollUpRect.bIsValid && DialogueScrollUpRect.IsInside(MousePos))
		{
			ScrollDialogueOptions(-1);
			return;
		}
		if (DialogueScrollDownRect.bIsValid && DialogueScrollDownRect.IsInside(MousePos))
		{
			ScrollDialogueOptions(1);
			return;
		}

		// 3. Dynamic options check (1-based index)
		for (int32 i = 0; i < DynamicOptionRects.Num(); ++i)
		{
			if (DynamicOptionRects[i].bIsValid && DynamicOptionRects[i].IsInside(MousePos))
			{
				ExecuteChannelOption(i + 1);
				return;
			}
		}

		// 3. Fallback fixed 3 options
		for (int32 i = 0; i < 3; ++i)
		{
			if (OptionRects[i].bIsValid && OptionRects[i].IsInside(MousePos))
			{
				ExecuteChannelOption(i + 1);
				return;
			}
		}
		return;
	}
}

// HUD 子渲染器与模态覆层薄转发

void ACWHUD::DrawCompassBar(float CenterX, float TopY, float CameraYaw, const FVector& PawnLoc)
{
	UCWHUDCompassRenderer::DrawCompassBar(this, CenterX, TopY, CameraYaw, PawnLoc);
}

void ACWHUD::DrawCrosshair(float CenterX, float CenterY)
{
	UCWHUDCompassRenderer::DrawCrosshair(this, CenterX, CenterY);
}

void ACWHUD::DrawInteractionPrompt(float CenterX, float CenterY)
{
	UCWHUDCompassRenderer::DrawInteractionPrompt(this, CenterX, CenterY);
}

void ACWHUD::DrawControlsHelp(float ScreenWidth, float ScreenHeight)
{
	UCWHUDCompassRenderer::DrawControlsHelp(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::DrawSituationWidget(float ScreenWidth, float ScreenHeight)
{
	UCWHUDCompassRenderer::DrawSituationWidget(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::AddFloatingDamage(float InDamage, bool bInCrit, const FVector& InWorldLoc)
{
	UCWHUDCompassRenderer::AddFloatingDamage(this, InDamage, bInCrit, InWorldLoc);
}

void ACWHUD::DrawCombatHUD(float ScreenWidth, float ScreenHeight)
{
	UCWHUDCompassRenderer::DrawCombatHUD(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::ShowNotification(const FString& Message, FLinearColor Color, float Duration)
{
	UCWHUDCompassRenderer::ShowNotification(this, Message, Color, Duration);
}

void ACWHUD::DrawNotifications(float CenterX, float TopY)
{
	UCWHUDCompassRenderer::DrawNotifications(this, CenterX, TopY);
}

void ACWHUD::DrawStealthReticle(float CenterX, float CenterY)
{
	UCWHUDCompassRenderer::DrawStealthReticle(this, CenterX, CenterY);
}

void ACWHUD::OpenDialogue(ACWNPCCharacter* InNPC)
{
	UCWHUDDialogueOverlay::OpenDialogue(this, InNPC);
}

void ACWHUD::OpenInteractableDialogue(ACWInteractableActor* InInteractable)
{
	UCWHUDDialogueOverlay::OpenInteractableDialogue(this, InInteractable);
}

void ACWHUD::CloseDialogue()
{
	UCWHUDDialogueOverlay::CloseDialogue(this);
}

void ACWHUD::ScrollDialogueOptions(int32 Delta)
{
	UCWHUDDialogueOverlay::ScrollDialogueOptions(this, Delta);
}

void ACWHUD::ExecuteChannelOption(int32 OptionIndex)
{
	UCWHUDDialogueOverlay::ExecuteChannelOption(this, OptionIndex);
}

void ACWHUD::DrawDialogueNegotiationModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDDialogueOverlay::DrawDialogueNegotiationModal(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::OpenPickpocketing(ACWNPCCharacter* InNPC)
{
	UCWHUDOfferTrayOverlay::OpenPickpocketing(this, InNPC);
}

void ACWHUD::ClosePickpocketing()
{
	UCWHUDOfferTrayOverlay::ClosePickpocketing(this);
}

void ACWHUD::StealItem(int32 ItemIndex)
{
	UCWHUDOfferTrayOverlay::StealItem(this, ItemIndex);
}

void ACWHUD::PlantItem(int32 PlayerInvIndex)
{
	UCWHUDOfferTrayOverlay::PlantItem(this, PlayerInvIndex);
}

void ACWHUD::SubmitOfferTray()
{
	UCWHUDOfferTrayOverlay::SubmitOfferTray(this);
}

void ACWHUD::DrawPickpocketingModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDOfferTrayOverlay::DrawPickpocketingModal(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::ToggleInventory()
{
	UCWHUDInventoryOverlay::ToggleInventory(this);
}

void ACWHUD::OpenInventory()
{
	UCWHUDInventoryOverlay::OpenInventory(this);
}

void ACWHUD::DropInventoryItem(int32 ItemIndex)
{
	UCWHUDInventoryOverlay::DropInventoryItem(this, ItemIndex);
}

void ACWHUD::UseInventoryItem(int32 ItemIndex)
{
	UCWHUDInventoryOverlay::UseInventoryItem(this, ItemIndex);
}

void ACWHUD::CloseInventory()
{
	UCWHUDInventoryOverlay::CloseInventory(this);
}

void ACWHUD::DrawCharacterInventoryModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDInventoryOverlay::DrawCharacterInventoryModal(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::ToggleCharacterSheet()
{
	UCWHUDCharacterSheetOverlay::ToggleCharacterSheet(this);
}

void ACWHUD::OpenCharacterSheet()
{
	UCWHUDCharacterSheetOverlay::OpenCharacterSheet(this);
}

void ACWHUD::CloseCharacterSheet()
{
	UCWHUDCharacterSheetOverlay::CloseCharacterSheet(this);
}

void ACWHUD::DrawCharacterSheetModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDCharacterSheetOverlay::DrawCharacterSheetModal(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::OpenDocumentReader(const FText& InTitle, const FText& InBody)
{
	UCWHUDInventoryOverlay::OpenDocumentReader(this, InTitle, InBody);
}

void ACWHUD::CloseDocumentReader()
{
	UCWHUDInventoryOverlay::CloseDocumentReader(this);
}

void ACWHUD::DrawDocumentReaderModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDInventoryOverlay::DrawDocumentReaderModal(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::OpenLooting(ACWNPCCharacter* InNPC)
{
	UCWHUDLootingOverlay::OpenLooting(this, InNPC);
}

void ACWHUD::OpenInteractableLooting(ACWInteractableActor* InInteractable)
{
	UCWHUDLootingOverlay::OpenInteractableLooting(this, InInteractable);
}

void ACWHUD::CloseLooting()
{
	UCWHUDLootingOverlay::CloseLooting(this);
}

void ACWHUD::LootItem(int32 ItemIndex)
{
	UCWHUDLootingOverlay::LootItem(this, ItemIndex);
}

void ACWHUD::LootAllItems()
{
	UCWHUDLootingOverlay::LootAllItems(this);
}

void ACWHUD::DrawLootingModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDLootingOverlay::DrawLootingModal(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::OpenPauseMenu()
{
	UCWHUDPauseOverlay::OpenPauseMenu(this);
}

void ACWHUD::ClosePauseMenu()
{
	UCWHUDPauseOverlay::ClosePauseMenu(this);
}

void ACWHUD::TogglePauseMenu()
{
	UCWHUDPauseOverlay::TogglePauseMenu(this);
}

void ACWHUD::OpenSaveGameBrowser()
{
	UCWHUDPauseOverlay::OpenSaveGameBrowser(this);
}

void ACWHUD::OpenLoadGameBrowser()
{
	UCWHUDPauseOverlay::OpenLoadGameBrowser(this);
}

void ACWHUD::BackToPauseMainMenu()
{
	UCWHUDPauseOverlay::BackToPauseMainMenu(this);
}

void ACWHUD::RefreshSaveSlotList()
{
	UCWHUDPauseOverlay::RefreshSaveSlotList(this);
}

void ACWHUD::DrawPauseMenuModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDPauseOverlay::DrawPauseMenuModal(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::DrawSaveGameBrowserModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDPauseOverlay::DrawSaveGameBrowserModal(this, ScreenWidth, ScreenHeight);
}

void ACWHUD::DrawLoadGameBrowserModal(float ScreenWidth, float ScreenHeight)
{
	UCWHUDPauseOverlay::DrawLoadGameBrowserModal(this, ScreenWidth, ScreenHeight);
}

static FAutoConsoleCommandWithWorldAndArgs GCmdToggleCausalTelemetry(
	TEXT("cw.Telemetry.Toggle"),
	TEXT("Toggle the v3.0 Causal Telemetry Diagnostic HUD widget"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (ACWHUD* HUD = Cast<ACWHUD>(PC->GetHUD()))
			{
				HUD->ToggleCausalTelemetry();
			}
		}
	}));

void ACWHUD::ToggleCausalTelemetry()
{
	SetCausalTelemetryVisible(!bIsCausalTelemetryVisible);
}

void ACWHUD::SetCausalTelemetryVisible(bool bVisible)
{
	bIsCausalTelemetryVisible = bVisible;
	APlayerController* PC = GetOwningPlayerController();

	if (bIsCausalTelemetryVisible)
	{
		TSubclassOf<UCWCausalTelemetryWidget> WidgetCls = CausalTelemetryWidgetClass
			? CausalTelemetryWidgetClass
			: TSubclassOf<UCWCausalTelemetryWidget>(UCWCausalTelemetryWidget::StaticClass());

		if (!ActiveCausalTelemetryWidget && PC && WidgetCls)
		{
			ActiveCausalTelemetryWidget = CreateWidget<UCWCausalTelemetryWidget>(PC, WidgetCls);
		}
		if (ActiveCausalTelemetryWidget)
		{
			if (!ActiveCausalTelemetryWidget->IsInViewport())
			{
				ActiveCausalTelemetryWidget->AddToViewport(50);
			}
			ActiveCausalTelemetryWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			ActiveCausalTelemetryWidget->ActivateTelemetryOverlay();
		}
	}
	else if (ActiveCausalTelemetryWidget)
	{
		ActiveCausalTelemetryWidget->DeactivateTelemetryOverlay();
		if (ActiveCausalTelemetryWidget->IsInViewport())
		{
			ActiveCausalTelemetryWidget->RemoveFromParent();
		}
	}
}
