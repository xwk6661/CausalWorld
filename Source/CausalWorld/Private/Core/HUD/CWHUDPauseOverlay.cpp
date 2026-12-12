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
