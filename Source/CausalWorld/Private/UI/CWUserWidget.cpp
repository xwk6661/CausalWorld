// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWUserWidget.h"
#include "Character/CWCharacter.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWHUD.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
#include "GameFramework/PlayerController.h"

UCWUserWidget::UCWUserWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UCWUserWidget::OnModalOpened()
{
	BP_OnModalOpened();
}

void UCWUserWidget::OnModalClosed()
{
	BP_OnModalClosed();
}

ACWCharacter* UCWUserWidget::GetOwningCWCharacter() const
{
	APlayerController* PC = GetOwningPlayer();
	return PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
}

UCWSpecialStatsComponent* UCWUserWidget::GetOwningSpecialStats() const
{
	ACWCharacter* CWChar = GetOwningCWCharacter();
	return CWChar ? CWChar->FindComponentByClass<UCWSpecialStatsComponent>() : nullptr;
}

ACWGameModeBase* UCWUserWidget::GetCWGameMode() const
{
	UWorld* World = GetWorld();
	return World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
}

UCWWorldSimulation* UCWUserWidget::GetWorldSimulation() const
{
	ACWGameModeBase* GM = GetCWGameMode();
	return GM ? GM->WorldSimulation : nullptr;
}

UCWWorldState* UCWUserWidget::GetWorldState() const
{
	ACWGameModeBase* GM = GetCWGameMode();
	return GM ? GM->WorldState : nullptr;
}

ACWHUD* UCWUserWidget::GetCWHUD() const
{
	APlayerController* PC = GetOwningPlayer();
	return PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
}
