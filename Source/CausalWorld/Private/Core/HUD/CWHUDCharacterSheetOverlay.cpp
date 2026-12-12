// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/HUD/CWHUDCharacterSheetOverlay.h"

#include "UI/CWUIKitMap.h"
#include "UI/CWUITheme.h"
#include "Core/CWHUD.h"
#include "UI/CWCharacterSheetWidget.h"
#include "Character/CWCharacter.h"
#include "Core/CWGameModeBase.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWWorldState.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

void UCWHUDCharacterSheetOverlay::ToggleCharacterSheet(ACWHUD* HUD)
{
	if (!HUD)
	{
		return;
	}

	if (HUD->bIsCharacterSheetActive)
	{
		CloseCharacterSheet(HUD);
	}
	else
	{
		OpenCharacterSheet(HUD);
	}
}

void UCWHUDCharacterSheetOverlay::OpenCharacterSheet(ACWHUD* HUD)
{
	if (!HUD || HUD->bIsDialogueActive)
	{
		return;
	}

	HUD->CloseAllModalStates();
	HUD->bIsCharacterSheetActive = true;
	HUD->bCloseButtonHovered = false;

	if (APlayerController* PC = HUD->GetOwningPlayerController())
	{
		PC->bShowMouseCursor = true;
		PC->bEnableClickEvents = true;
		PC->bEnableMouseOverEvents = true;

		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(InputMode);

		if (HUD->CharacterSheetWidgetClass)
		{
			if (!HUD->ActiveCharacterSheetWidget)
			{
				HUD->ActiveCharacterSheetWidget = CreateWidget<UCWCharacterSheetWidget>(PC, HUD->CharacterSheetWidgetClass);
			}
			if (HUD->ActiveCharacterSheetWidget)
			{
				if (!HUD->ActiveCharacterSheetWidget->IsInViewport())
				{
					HUD->ActiveCharacterSheetWidget->AddToViewport(10);
				}
				HUD->ActiveCharacterSheetWidget->OnModalOpened();
			}
		}
	}
}

void UCWHUDCharacterSheetOverlay::CloseCharacterSheet(ACWHUD* HUD)
{
	if (!HUD)
	{
		return;
	}

	HUD->bIsCharacterSheetActive = false;
	HUD->bCloseButtonHovered = false;

	if (HUD->ActiveCharacterSheetWidget && HUD->ActiveCharacterSheetWidget->IsInViewport())
	{
		HUD->ActiveCharacterSheetWidget->OnModalClosed();
		HUD->ActiveCharacterSheetWidget->RemoveFromParent();
	}

	HUD->LastUIClosedTime = FPlatformTime::Seconds();
	if (APlayerController* PC = HUD->GetOwningPlayerController())
	{
		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PC->GetPawn()))
		{
			PlayerChar->NotifyUIClosed();
		}
		PC->bShowMouseCursor = false;
		FInputModeGameOnly InputMode;
		PC->SetInputMode(InputMode);
	}
}
