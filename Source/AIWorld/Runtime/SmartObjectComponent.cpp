// Copyright AIWorld Project. All Rights Reserved.

#include "SmartObjectComponent.h"
#include "AIWorldLog.h"

USmartObjectComponent::USmartObjectComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	AlertScore = 0.0f;
	AlertState = EAlertState::Hidden;
	bIsSmartObjectEnabled = true;
	bIsResolved = false;
}

void USmartObjectComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// In Caution state without continuous stimulus, gradually decay alert
	if (AlertState == EAlertState::Caution)
	{
		DecayAlert(DeltaTime, 10.0f);
	}
}

bool USmartObjectComponent::TryExecuteNativeTagInteraction(FName InstigatorID, const FGameplayTag& ActionTag)
{
	if (!bIsSmartObjectEnabled)
	{
		UE_LOG(LogAIWorld, Log, TEXT("[SmartObject] %s is inactive, rejecting action %s"), *SmartObjectID.ToString(), *ActionTag.ToString());
		return false;
	}

	// 0 AI cost direct tag matching
	if (ActionTag.IsValid() && SupportedActionTags.HasTag(ActionTag))
	{
		bIsResolved = true;
		UE_LOG(LogAIWorld, Log, TEXT("[SmartObject] %s matched native action %s from %s (0 AI Cost)"),
			*SmartObjectID.ToString(), *ActionTag.ToString(), *InstigatorID.ToString());

		OnSmartObjectInteracted.Broadcast(InstigatorID, ActionTag);
		return true;
	}

	UE_LOG(LogAIWorld, Log, TEXT("[SmartObject] %s does not support action %s"), *SmartObjectID.ToString(), *ActionTag.ToString());
	return false;
}

void USmartObjectComponent::AddAlertImpulse(float Impulse)
{
	if (AlertState == EAlertState::Danger)
	{
		return;
	}

	AlertScore = FMath::Clamp(AlertScore + Impulse, 0.0f, 100.0f);
	UpdateAlertStateFromScore();
}

void USmartObjectComponent::DecayAlert(float DeltaTime, float DecayRate)
{
	if (AlertState == EAlertState::Danger)
	{
		return;
	}

	if (AlertScore > 0.0f)
	{
		AlertScore = FMath::Clamp(AlertScore - (DecayRate * DeltaTime), 0.0f, 100.0f);
		UpdateAlertStateFromScore();
	}
}

void USmartObjectComponent::TriggerDanger()
{
	AlertScore = 100.0f;
	if (AlertState != EAlertState::Danger)
	{
		AlertState = EAlertState::Danger;
		UE_LOG(LogAIWorld, Warning, TEXT("[SmartObject] %s transitioned to DANGER!"), *SmartObjectID.ToString());
		OnAlertStateChanged.Broadcast(AlertState, AlertScore);
	}
}

void USmartObjectComponent::ResetAlert()
{
	AlertScore = 0.0f;
	AlertState = EAlertState::Hidden;
	OnAlertStateChanged.Broadcast(AlertState, AlertScore);
}

void USmartObjectComponent::UpdateAlertStateFromScore()
{
	EAlertState OldState = AlertState;

	if (AlertScore >= 100.0f)
	{
		AlertState = EAlertState::Detected;
	}
	else if (AlertScore >= 1.0f)
	{
		AlertState = EAlertState::Caution;
	}
	else
	{
		AlertState = EAlertState::Hidden;
	}

	if (OldState != AlertState)
	{
		UE_LOG(LogAIWorld, Log, TEXT("[SmartObject] %s alert shifted: %d -> %d (Score: %.1f)"),
			*SmartObjectID.ToString(), static_cast<int32>(OldState), static_cast<int32>(AlertState), AlertScore);
		OnAlertStateChanged.Broadcast(AlertState, AlertScore);
	}
}
