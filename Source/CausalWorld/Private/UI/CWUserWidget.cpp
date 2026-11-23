// Copyright CausalWorld Project. All Rights Reserved.

#include "UI/CWUserWidget.h"
#include "Character/CWCharacter.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWHUD.h"
#include "Simulation/SpecialStatsComponent.h"
#include "Simulation/WorldSimulation.h"
#include "Simulation/WorldState.h"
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

USpecialStatsComponent* UCWUserWidget::GetOwningSpecialStats() const
{
	ACWCharacter* CWChar = GetOwningCWCharacter();
	return CWChar ? CWChar->FindComponentByClass<USpecialStatsComponent>() : nullptr;
}

ACWGameModeBase* UCWUserWidget::GetCWGameMode() const
{
	UWorld* World = GetWorld();
	return World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
}

UWorldSimulation* UCWUserWidget::GetWorldSimulation() const
{
	ACWGameModeBase* GM = GetCWGameMode();
	return GM ? GM->WorldSimulation : nullptr;
}

UWorldState* UCWUserWidget::GetWorldState() const
{
	ACWGameModeBase* GM = GetCWGameMode();
	return GM ? GM->WorldState : nullptr;
}

ACWHUD* UCWUserWidget::GetCWHUD() const
{
	APlayerController* PC = GetOwningPlayer();
	return PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
}
