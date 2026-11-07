// Copyright CausalWorld Project. All Rights Reserved.

#include "Components/CWSmartObjectComponent.h"
#include "Framework/CWLog.h"

UCWSmartObjectComponent::UCWSmartObjectComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;

	AlertScore = 0.0f;
	AlertState = EAlertState::Hidden;
	bIsSmartObjectEnabled = true;
	bIsResolved = false;
}

void UCWSmartObjectComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// 处于警觉 (Caution) 状态且未受持续刺激时，自动以每秒 10 点平滑衰减
	if (AlertState == EAlertState::Caution)
	{
		DecayAlert(DeltaTime, 10.0f);
	}
}

bool UCWSmartObjectComponent::TryExecuteNativeTagInteraction(FName InstigatorID, const FGameplayTag& ActionTag)
{
	if (!bIsSmartObjectEnabled)
	{
		UE_LOG(LogCW, Log, TEXT("[SmartObject] %s 当前处于非激活状态，驳回动作: %s"), *SmartObjectID.ToString(), *ActionTag.ToString());
		return false;
	}

	// 0 模型开销直接标签比对
	if (ActionTag.IsValid() && SupportedActionTags.HasTag(ActionTag))
	{
		bIsResolved = true;
		UE_LOG(LogCW, Log, TEXT("[SmartObject] %s 匹配成功原生动作 %s (发起者: %s, 0 AI 开销)"),
			*SmartObjectID.ToString(), *ActionTag.ToString(), *InstigatorID.ToString());

		OnSmartObjectInteracted.Broadcast(InstigatorID, ActionTag);
		return true;
	}

	UE_LOG(LogCW, Log, TEXT("[SmartObject] %s 不支持动作: %s"), *SmartObjectID.ToString(), *ActionTag.ToString());
	return false;
}

void UCWSmartObjectComponent::AddAlertImpulse(float Impulse)
{
	// 已经处于交战危险状态时不再处理低级脉冲
	if (AlertState == EAlertState::Danger)
	{
		return;
	}

	AlertScore = FMath::Clamp(AlertScore + Impulse, 0.0f, 100.0f);
	UpdateAlertStateFromScore();
}

void UCWSmartObjectComponent::DecayAlert(float DeltaTime, float DecayRate)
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

void UCWSmartObjectComponent::TriggerDanger()
{
	AlertScore = 100.0f;
	if (AlertState != EAlertState::Danger)
	{
		AlertState = EAlertState::Danger;
		UE_LOG(LogCW, Warning, TEXT("[SmartObject] %s 强制切入 DANGER 危险交战状态！"), *SmartObjectID.ToString());
		OnAlertStateChanged.Broadcast(AlertState, AlertScore);
	}
}

void UCWSmartObjectComponent::ResetAlert()
{
	AlertScore = 0.0f;
	AlertState = EAlertState::Hidden;
	OnAlertStateChanged.Broadcast(AlertState, AlertScore);
}

void UCWSmartObjectComponent::UpdateAlertStateFromScore()
{
	EAlertState OldState = AlertState;

	if (AlertScore >= 100.0f)
	{
		AlertState = EAlertState::Detected; // 满分 100: 察觉
	}
	else if (AlertScore >= 1.0f)
	{
		AlertState = EAlertState::Caution;  // 1-99: 警觉怀疑
	}
	else
	{
		AlertState = EAlertState::Hidden;   // 0: 完全隐蔽
	}

	if (OldState != AlertState)
	{
		UE_LOG(LogCW, Log, TEXT("[SmartObject] %s 警戒状态切换: %d -> %d (积分: %.1f)"),
			*SmartObjectID.ToString(), (int32)OldState, (int32)AlertState, AlertScore);
		OnAlertStateChanged.Broadcast(AlertState, AlertScore);
	}
}
