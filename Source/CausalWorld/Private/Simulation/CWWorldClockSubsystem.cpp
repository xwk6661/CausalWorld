// Copyright CausalWorld Project. All Rights Reserved.

#include "Simulation/CWWorldClockSubsystem.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"

void UCWWorldClockSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	CurrentHour = 14.0f;
	CurrentDay = 1;
	TotalElapsedHours = 14.0f;
	LastBroadcastIntHour = 14;

	// 无头自动测试模式下默认冻结时钟自动推进，确保测试结果完全确定（可通过 AdvanceHours 显式驱动）
	const bool bIsHeadlessBench = FApp::IsUnattended() || FParse::Param(FCommandLine::Get(), TEXT("aiwbench"));
	bClockPaused = bIsHeadlessBench;
}

TStatId UCWWorldClockSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCWWorldClockSubsystem, STATGROUP_Tickables);
}

bool UCWWorldClockSubsystem::IsTickable() const
{
	return !bClockPaused && TimeScaleHoursPerSecond > 0.0f && GetWorld() != nullptr && GetWorld()->IsGameWorld();
}

void UCWWorldClockSubsystem::Tick(float DeltaTime)
{
	if (!IsTickable() || DeltaTime <= 0.0f)
	{
		return;
	}
	AdvanceHours(DeltaTime * TimeScaleHoursPerSecond);

	if (bCrisisActive && !bCrisisExpired)
	{
		CrisisRemainingSeconds = FMath::Max(0.0f, CrisisRemainingSeconds - DeltaTime);
		if (CrisisRemainingSeconds <= 0.0f)
		{
			bCrisisExpired = true;
			bCrisisActive = false;
			OnCrisisExpired.Broadcast();
		}
	}
}

void UCWWorldClockSubsystem::StartCrisisCountdown(float DurationSeconds)
{
	CrisisRemainingSeconds = FMath::Max(1.0f, DurationSeconds);
	bCrisisActive = true;
	bCrisisExpired = false;
}

void UCWWorldClockSubsystem::StopCrisisCountdown()
{
	bCrisisActive = false;
}

void UCWWorldClockSubsystem::SetTimeOfDay(float InHour, int32 InDay)
{
	float WrappedHour = FMath::Fmod(InHour, 24.0f);
	if (WrappedHour < 0.0f)
	{
		WrappedHour += 24.0f;
	}
	CurrentHour = WrappedHour;
	if (InDay >= 1)
	{
		CurrentDay = InDay;
	}
	TotalElapsedHours = static_cast<float>(FMath::Max(0, CurrentDay - 1)) * 24.0f + CurrentHour;

	const int32 NewIntHour = GetCurrentIntHour();
	if (NewIntHour != LastBroadcastIntHour)
	{
		LastBroadcastIntHour = NewIntHour;
		OnHourChanged.Broadcast(NewIntHour, CurrentDay);
	}
}

void UCWWorldClockSubsystem::AdvanceHours(float DeltaHours)
{
	if (DeltaHours <= 0.0f)
	{
		return;
	}

	TotalElapsedHours += DeltaHours;
	float RawHour = CurrentHour + DeltaHours;
	while (RawHour >= 24.0f)
	{
		RawHour -= 24.0f;
		++CurrentDay;
	}
	CurrentHour = RawHour;

	const int32 NewIntHour = GetCurrentIntHour();
	if (NewIntHour != LastBroadcastIntHour)
	{
		LastBroadcastIntHour = NewIntHour;
		OnHourChanged.Broadcast(NewIntHour, CurrentDay);
	}
}

bool UCWWorldClockSubsystem::IsHourWithinWindow(float Hour, float StartHour, float EndHour)
{
	float NormHour = FMath::Fmod(Hour, 24.0f);
	if (NormHour < 0.0f)
	{
		NormHour += 24.0f;
	}

	// [0, 24] 或起止相等视为全天候窗口
	if (FMath::IsNearlyEqual(StartHour, EndHour, 0.01f) || (StartHour <= 0.01f && EndHour >= 23.99f))
	{
		return true;
	}

	float NormStart = FMath::Fmod(StartHour, 24.0f);
	if (NormStart < 0.0f) { NormStart += 24.0f; }
	float NormEnd = FMath::Fmod(EndHour, 24.0f);
	if (NormEnd < 0.0f) { NormEnd += 24.0f; }

	if (NormStart < NormEnd)
	{
		return NormHour >= NormStart && NormHour < NormEnd;
	}
	// 跨午夜区间 (例如 20:00 -> 06:00)
	return NormHour >= NormStart || NormHour < NormEnd;
}

FGameplayTag UCWWorldClockSubsystem::GetTimePhaseTag() const
{
	if (CurrentHour >= 5.0f && CurrentHour < 8.0f)
	{
		return FGameplayTag::RequestGameplayTag(FName(TEXT("Time.Phase.Dawn")), false);
	}
	if (CurrentHour >= 8.0f && CurrentHour < 18.0f)
	{
		return FGameplayTag::RequestGameplayTag(FName(TEXT("Time.Phase.Day")), false);
	}
	if (CurrentHour >= 18.0f && CurrentHour < 21.0f)
	{
		return FGameplayTag::RequestGameplayTag(FName(TEXT("Time.Phase.Dusk")), false);
	}
	return FGameplayTag::RequestGameplayTag(FName(TEXT("Time.Phase.Night")), false);
}
