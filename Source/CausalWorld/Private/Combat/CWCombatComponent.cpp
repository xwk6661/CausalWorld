// Copyright CausalWorld Project. All Rights Reserved.

#include "Combat/CWCombatComponent.h"
#include "Combat/CWWeaponDataAsset.h"
#include "Combat/ICWCombatEntityInterface.h"
#include "Simulation/WorldSimulation.h"
#include "Framework/CWGameModeBase.h"
#include "GameplayTagContainer.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"

UCWCombatComponent::UCWCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

	MaxStamina = 100.0f;
	CurrentStamina = 100.0f;
	StaminaRegenRate = 35.0f;
	StaminaRegenDelay = 1.0f;
	DodgeStaminaCost = 22.0f;
	ParryStaminaCost = 15.0f;

	MaxPoise = 100.0f;
	CurrentPoise = 100.0f;
	PoiseRegenRate = 22.0f;
	PoiseRegenDelay = 3.5f;
	PoiseBrokenDuration = 3.2f;

	CurrentCombatState = ECWCombatActionState::Idle;
	CurrentComboIndex = 0;
	bIsComboWindowOpen = false;
	bIsParryWindowOpen = false;
	bIsIFrameActive = false;
	bIsHyperArmorActive = false;

	// 默认填充三段开箱即用的类魂轻击连招与重击参数
	if (LightAttackCombo.Num() == 0)
	{
		FCWAttackData Light1;
		Light1.AttackName = TEXT("Light_Slash_1");
		Light1.AttackType = ECWAttackType::Light1;
		Light1.StaminaCost = 16.0f;
		Light1.BaseDamage = 22.0f;
		Light1.PoiseDamage = 30.0f;
		LightAttackCombo.Add(Light1);

		FCWAttackData Light2;
		Light2.AttackName = TEXT("Light_Slash_2");
		Light2.AttackType = ECWAttackType::Light2;
		Light2.StaminaCost = 18.0f;
		Light2.BaseDamage = 26.0f;
		Light2.PoiseDamage = 35.0f;
		LightAttackCombo.Add(Light2);

		FCWAttackData Light3;
		Light3.AttackName = TEXT("Light_Slash_3_Finisher");
		Light3.AttackType = ECWAttackType::Light3;
		Light3.StaminaCost = 25.0f;
		Light3.BaseDamage = 38.0f;
		Light3.PoiseDamage = 55.0f;
		LightAttackCombo.Add(Light3);
	}

	HeavyAttack.AttackName = TEXT("Heavy_Overhead");
	HeavyAttack.AttackType = ECWAttackType::Heavy1;
	HeavyAttack.StaminaCost = 35.0f;
	HeavyAttack.BaseDamage = 52.0f;
	HeavyAttack.PoiseDamage = 80.0f;
	HeavyAttack.bHasHyperArmor = true;

	RiposteAttack.AttackName = TEXT("Critical_Riposte");
	RiposteAttack.AttackType = ECWAttackType::Riposte;
	RiposteAttack.StaminaCost = 10.0f;
	RiposteAttack.BaseDamage = 110.0f;
	RiposteAttack.PoiseDamage = 100.0f;
}

void UCWCombatComponent::BeginPlay()
{
	Super::BeginPlay();

	if (DefaultWeapon)
	{
		EquipWeapon(DefaultWeapon);
	}
}

void UCWCombatComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// 1. 精力回复管理
	if (StaminaDelayTimer > 0.0f)
	{
		StaminaDelayTimer -= DeltaTime;
	}
	else if (CurrentStamina < MaxStamina && CurrentCombatState != ECWCombatActionState::Blocking)
	{
		CurrentStamina = FMath::Clamp(CurrentStamina + StaminaRegenRate * DeltaTime, 0.0f, MaxStamina);
		OnStaminaChanged.Broadcast(CurrentStamina, MaxStamina);
	}

	// 2. 韧性回复与破防计时管理
	if (CurrentCombatState == ECWCombatActionState::PoiseBroken)
	{
		PoiseBrokenTimer -= DeltaTime;
		if (PoiseBrokenTimer <= 0.0f)
		{
			ResetPoise();
			SetCombatState(ECWCombatActionState::Idle);
		}
	}
	else
	{
		if (PoiseDelayTimer > 0.0f)
		{
			PoiseDelayTimer -= DeltaTime;
		}
		else if (CurrentPoise < MaxPoise)
		{
			CurrentPoise = FMath::Clamp(CurrentPoise + PoiseRegenRate * DeltaTime, 0.0f, MaxPoise);
			OnPoiseChanged.Broadcast(CurrentPoise, MaxPoise);
		}
	}

	// 3. 输入预输入缓冲池衰减
	if (BufferTimer > 0.0f)
	{
		BufferTimer -= DeltaTime;
		if (BufferTimer <= 0.0f)
		{
			BufferedAttack = ECWAttackType::None;
		}
	}

	// 4. 连招段数超时回落
	if (CurrentComboIndex > 0 && CurrentCombatState == ECWCombatActionState::Idle)
	{
		ComboResetTimer += DeltaTime;
		if (ComboResetTimer >= MaxComboResetDelay)
		{
			CurrentComboIndex = 0;
			ComboResetTimer = 0.0f;
		}
	}
}

void UCWCombatComponent::SetCombatState(ECWCombatActionState NewState)
{
	if (CurrentCombatState == NewState)
	{
		return;
	}

	const ECWCombatActionState OldState = CurrentCombatState;
	CurrentCombatState = NewState;

	bIsParryWindowOpen = (NewState == ECWCombatActionState::Parrying);
	bIsIFrameActive = (NewState == ECWCombatActionState::Dodge);

	OnCombatStateChanged.Broadcast(OldState, NewState);
}

bool UCWCombatComponent::CanPerformAttack() const
{
	if (CurrentCombatState == ECWCombatActionState::Idle ||
		CurrentCombatState == ECWCombatActionState::Recovery ||
		bIsComboWindowOpen)
	{
		return CurrentStamina >= 10.0f;
	}
	return false;
}

bool UCWCombatComponent::CanPerformDodge() const
{
	if (CurrentCombatState == ECWCombatActionState::Idle ||
		CurrentCombatState == ECWCombatActionState::Recovery ||
		CurrentCombatState == ECWCombatActionState::Windup ||
		CurrentCombatState == ECWCombatActionState::Blocking)
	{
		return CurrentStamina >= DodgeStaminaCost;
	}
	return false;
}

bool UCWCombatComponent::CanBlock() const
{
	return CurrentCombatState == ECWCombatActionState::Idle || CurrentCombatState == ECWCombatActionState::Recovery;
}

bool UCWCombatComponent::CanParry() const
{
	return (CurrentCombatState == ECWCombatActionState::Idle || CurrentCombatState == ECWCombatActionState::Blocking) &&
		CurrentStamina >= ParryStaminaCost;
}

bool UCWCombatComponent::ConsumeStamina(float Amount)
{
	if (CurrentStamina < Amount)
	{
		return false;
	}

	CurrentStamina = FMath::Clamp(CurrentStamina - Amount, 0.0f, MaxStamina);
	StaminaDelayTimer = StaminaRegenDelay;
	OnStaminaChanged.Broadcast(CurrentStamina, MaxStamina);
	return true;
}

void UCWCombatComponent::ApplyPoiseDamage(float PoiseDamage, AActor* Attacker)
{
	if (CurrentCombatState == ECWCombatActionState::Executing || bIsIFrameActive)
	{
		return;
	}

	CurrentPoise = FMath::Clamp(CurrentPoise - PoiseDamage, 0.0f, MaxPoise);
	PoiseDelayTimer = PoiseRegenDelay;
	OnPoiseChanged.Broadcast(CurrentPoise, MaxPoise);

	if (CurrentPoise <= 0.0f)
	{
		// 韧性打崩：架势破防！
		SetCombatState(ECWCombatActionState::PoiseBroken);
		PoiseBrokenTimer = PoiseBrokenDuration;

		AActor* OwnerActor = GetOwner();
		if (ICWCombatEntityInterface* CombatEntity = Cast<ICWCombatEntityInterface>(OwnerActor))
		{
			CombatEntity->OnPoiseBreak(Attacker);
		}
	}
	else if (!bIsHyperArmorActive && CurrentCombatState != ECWCombatActionState::Blocking && CurrentCombatState != ECWCombatActionState::Deflected)
	{
		// 普通削韧轻微受创硬直
		SetCombatState(ECWCombatActionState::Staggered);
	}
}

void UCWCombatComponent::ResetPoise()
{
	CurrentPoise = MaxPoise;
	PoiseDelayTimer = 0.0f;
	PoiseBrokenTimer = 0.0f;
	OnPoiseChanged.Broadcast(CurrentPoise, MaxPoise);
}

bool UCWCombatComponent::RequestLightAttack()
{
	const TArray<FCWAttackData>& ActiveCombo = (CurrentWeapon && CurrentWeapon->LightAttackCombo.Num() > 0) ?
		CurrentWeapon->LightAttackCombo : LightAttackCombo;

	if (ActiveCombo.Num() == 0)
	{
		return false;
	}

	if (CanPerformAttack())
	{
		int32 TotalSteps = ActiveCombo.Num();
		if (TotalSteps == 1 && ActiveCombo[0].Montage && ActiveCombo[0].Montage->CompositeSections.Num() > 1)
		{
			TotalSteps = ActiveCombo[0].Montage->CompositeSections.Num();
		}

		const int32 DataIndex = FMath::Clamp(CurrentComboIndex, 0, ActiveCombo.Num() - 1);
		FCWAttackData AttackToExecute = ActiveCombo[DataIndex];

		if (AttackToExecute.Montage && AttackToExecute.Montage->CompositeSections.Num() > 1 && AttackToExecute.MontageSectionName.IsNone())
		{
			const int32 SecIdx = FMath::Clamp(CurrentComboIndex, 0, AttackToExecute.Montage->CompositeSections.Num() - 1);
			AttackToExecute.MontageSectionName = AttackToExecute.Montage->CompositeSections[SecIdx].SectionName;
		}

		ExecuteAttack(AttackToExecute);
		CurrentComboIndex = (CurrentComboIndex + 1) % TotalSteps;
		ComboResetTimer = 0.0f;
		return true;
	}
	else if (CurrentCombatState == ECWCombatActionState::ActiveDamage || CurrentCombatState == ECWCombatActionState::Windup)
	{
		BufferedAttack = ECWAttackType::Light1;
		BufferTimer = MaxBufferTime;
	}

	return false;
}

bool UCWCombatComponent::RequestHeavyAttack()
{
	const FCWAttackData& Heavy = (CurrentWeapon && CurrentWeapon->HeavyAttack.Montage) ?
		CurrentWeapon->HeavyAttack : HeavyAttack;

	if (CanPerformAttack() && CurrentStamina >= Heavy.StaminaCost)
	{
		ExecuteAttack(Heavy);
		CurrentComboIndex = 0;
		return true;
	}
	else if (CurrentCombatState == ECWCombatActionState::ActiveDamage || CurrentCombatState == ECWCombatActionState::Windup)
	{
		BufferedAttack = ECWAttackType::Heavy1;
		BufferTimer = MaxBufferTime;
	}
	return false;
}

bool UCWCombatComponent::RequestWeaponArt()
{
	if (!CurrentWeapon || !CurrentWeapon->WeaponArt.Montage)
	{
		return false;
	}

	const FCWAttackData& Art = CurrentWeapon->WeaponArt;
	if (CanPerformAttack() && CurrentStamina >= Art.StaminaCost)
	{
		ExecuteAttack(Art);
		CurrentComboIndex = 0;
		return true;
	}
	else if (CurrentCombatState == ECWCombatActionState::ActiveDamage || CurrentCombatState == ECWCombatActionState::Windup)
	{
		BufferedAttack = ECWAttackType::WeaponArt;
		BufferTimer = MaxBufferTime;
	}
	return false;
}

bool UCWCombatComponent::EquipWeapon(UCWWeaponDataAsset* NewWeapon)
{
	if (!NewWeapon)
	{
		return false;
	}

	CurrentWeapon = NewWeapon;
	CurrentComboIndex = 0;

	if (NewWeapon->LightAttackCombo.Num() > 0)
	{
		LightAttackCombo = NewWeapon->LightAttackCombo;
	}
	if (NewWeapon->HeavyAttack.Montage)
	{
		HeavyAttack = NewWeapon->HeavyAttack;
	}
	if (NewWeapon->DodgeAttack.Montage)
	{
		DodgeAttack = NewWeapon->DodgeAttack;
	}
	if (NewWeapon->RiposteAttack.Montage)
	{
		RiposteAttack = NewWeapon->RiposteAttack;
	}

	OnWeaponEquipped.Broadcast(NewWeapon);
	return true;
}

bool UCWCombatComponent::RequestDodge(const FVector& Direction)
{
	if (!CanPerformDodge())
	{
		return false;
	}

	if (!ConsumeStamina(DodgeStaminaCost))
	{
		return false;
	}

	SetCombatState(ECWCombatActionState::Dodge);

	float DodgeDuration = 0.55f;

	// 冲刺与物理位移
	if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
	{
		if (DodgeMontage)
		{
			float Length = Char->PlayAnimMontage(DodgeMontage);
			if (Length > 0.0f) DodgeDuration = Length;
		}
		else if (DodgeAnimSequence)
		{
			if (UAnimInstance* AnimInst = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr)
			{
				UAnimMontage* DynMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(
					DodgeAnimSequence,
					FName(TEXT("DefaultSlot")),
					0.15f, 0.15f, 1.0f
				);
				if (DynMontage)
				{
					DodgeDuration = DynMontage->GetPlayLength();
				}
			}
		}

		FVector DodgeDir = Direction.GetSafeNormal2D();
		if (DodgeDir.IsNearlyZero())
		{
			DodgeDir = Char->GetActorForwardVector();
		}
		Char->LaunchCharacter(DodgeDir * 750.0f + FVector(0.f, 0.f, 50.f), true, false);
	}

	bIsIFrameActive = true;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(IFrameTimerHandle);
		World->GetTimerManager().SetTimer(IFrameTimerHandle, [this]()
		{
			bIsIFrameActive = false;
		}, FMath::Min(0.35f, DodgeDuration * 0.7f), false);

		World->GetTimerManager().ClearTimer(DodgeTimerHandle);
		World->GetTimerManager().SetTimer(DodgeTimerHandle, [this]()
		{
			if (CurrentCombatState == ECWCombatActionState::Dodge)
			{
				SetCombatState(ECWCombatActionState::Idle);
			}
		}, DodgeDuration, false);
	}

	return true;
}

void UCWCombatComponent::RequestBlock(bool bEnable)
{
	if (bEnable)
	{
		if (CanBlock())
		{
			SetCombatState(ECWCombatActionState::Blocking);
		}
	}
	else if (CurrentCombatState == ECWCombatActionState::Blocking)
	{
		SetCombatState(ECWCombatActionState::Idle);
	}
}

bool UCWCombatComponent::RequestParry()
{
	if (!CanParry())
	{
		return false;
	}

	if (!ConsumeStamina(ParryStaminaCost))
	{
		return false;
	}

	SetCombatState(ECWCombatActionState::Parrying);
	return true;
}

bool UCWCombatComponent::RequestRiposte(AActor* Target)
{
	if (!Target || CurrentCombatState != ECWCombatActionState::Idle)
	{
		return false;
	}

	// 目标必须处于破防状态
	UCWCombatComponent* TargetCombat = Target->FindComponentByClass<UCWCombatComponent>();
	if (!TargetCombat || TargetCombat->CurrentCombatState != ECWCombatActionState::PoiseBroken)
	{
		return false;
	}

	ConsumeStamina(RiposteAttack.StaminaCost);
	SetCombatState(ECWCombatActionState::Executing);
	TargetCombat->SetCombatState(ECWCombatActionState::Executing);

	// 处决直接造成极高伤害并清算
	if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
	{
		FHitResult FakeHit;
		FakeHit.ImpactPoint = Target->GetActorLocation();
		FakeHit.ImpactNormal = (Char->GetActorLocation() - Target->GetActorLocation()).GetSafeNormal();
		ProcessPrecisionHit(FakeHit, Char->GetActorForwardVector(), RiposteAttack.BaseDamage, RiposteAttack.PoiseDamage);
	}

	return true;
}

void UCWCombatComponent::OpenComboWindow()
{
	bIsComboWindowOpen = true;

	// 若缓冲池已有待发指令，立即消费执行
	if (BufferedAttack == ECWAttackType::Light1)
	{
		BufferedAttack = ECWAttackType::None;
		BufferTimer = 0.0f;
		RequestLightAttack();
	}
	else if (BufferedAttack == ECWAttackType::Heavy1)
	{
		BufferedAttack = ECWAttackType::None;
		BufferTimer = 0.0f;
		RequestHeavyAttack();
	}
}

void UCWCombatComponent::CloseComboWindow()
{
	bIsComboWindowOpen = false;
}

void UCWCombatComponent::EndCurrentCombatAction()
{
	SetCombatState(ECWCombatActionState::Idle);
	CloseComboWindow();

	if (BufferedAttack == ECWAttackType::Light1)
	{
		BufferedAttack = ECWAttackType::None;
		BufferTimer = 0.0f;
		RequestLightAttack();
	}
	else if (BufferedAttack == ECWAttackType::Heavy1)
	{
		BufferedAttack = ECWAttackType::None;
		BufferTimer = 0.0f;
		RequestHeavyAttack();
	}
}

void UCWCombatComponent::ExecuteAttack(const FCWAttackData& AttackData)
{
	ConsumeStamina(AttackData.StaminaCost);
	bIsHyperArmorActive = AttackData.bHasHyperArmor;
	SetCombatState(ECWCombatActionState::Windup);

	float MontageLength = 0.5f;

	if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
	{
		UAnimInstance* AnimInst = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr;

		if (AttackData.Montage)
		{
			bool bJumped = false;
			if (AnimInst && AnimInst->Montage_IsPlaying(AttackData.Montage) && !AttackData.MontageSectionName.IsNone())
			{
				AnimInst->Montage_JumpToSection(AttackData.MontageSectionName, AttackData.Montage);
				bJumped = true;
				const int32 SecIdx = AttackData.Montage->GetSectionIndex(AttackData.MontageSectionName);
				if (SecIdx != INDEX_NONE)
				{
					MontageLength = AttackData.Montage->GetSectionLength(SecIdx);
				}
			}

			if (!bJumped)
			{
				MontageLength = Char->PlayAnimMontage(AttackData.Montage, AttackData.AttackSpeedMultiplier, AttackData.MontageSectionName);
			}
		}
		else if (AttackData.AnimSequence)
		{
			if (AnimInst)
			{
				UAnimMontage* DynMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(
					AttackData.AnimSequence,
					FName(TEXT("DefaultSlot")),
					0.12f, 0.12f,
					AttackData.AttackSpeedMultiplier
				);
				if (DynMontage)
				{
					MontageLength = DynMontage->GetPlayLength();
				}
			}
		}
	}

	if (MontageLength <= 0.0f)
	{
		MontageLength = 0.55f;
	}

	const float SpeedMult = FMath::Max(AttackData.AttackSpeedMultiplier, 0.1f);
	const float ActualDuration = MontageLength / SpeedMult;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ComboWindowTimerHandle);
		World->GetTimerManager().SetTimer(ComboWindowTimerHandle, this, &UCWCombatComponent::OpenComboWindow, ActualDuration * 0.30f, false);

		World->GetTimerManager().ClearTimer(CombatActionEndTimerHandle);
		World->GetTimerManager().SetTimer(CombatActionEndTimerHandle, this, &UCWCombatComponent::EndCurrentCombatAction, ActualDuration, false);
	}
}

void UCWCombatComponent::ProcessPrecisionHit(const FHitResult& SweepHit, const FVector& SwingDirection, float Damage, float PoiseDamage)
{
	AActor* Victim = SweepHit.GetActor();
	AActor* Attacker = GetOwner();
	if (!Victim || Victim == Attacker)
	{
		return;
	}

	FCWPrecisionHitResult Result;
	Result.HitLocation = SweepHit.ImpactPoint;
	Result.HitNormal = SweepHit.ImpactNormal;
	Result.HitDirection = SwingDirection;
	Result.Attacker = Attacker;
	Result.VictimActor = Victim;
	Result.HitComponent = SweepHit.GetComponent();
	Result.HitBoneName = SweepHit.BoneName;
	Result.DamageDealt = Damage;
	Result.PoiseDamageDealt = PoiseDamage;

	// 检查目标受创防御状态
	UCWCombatComponent* VictimCombat = Victim->FindComponentByClass<UCWCombatComponent>();
	if (VictimCombat)
	{
		// 1. 无敌帧闪避判定
		if (VictimCombat->bIsIFrameActive)
		{
			return; // 规避一切伤害
		}

		// 2. 精准弹反判定 (必须正面相对，且目标在弹反窗口内)
		if (VictimCombat->bIsParryWindowOpen || VictimCombat->CurrentCombatState == ECWCombatActionState::Parrying)
		{
			FVector ToAttacker = (Attacker->GetActorLocation() - Victim->GetActorLocation()).GetSafeNormal2D();
			float FacingDot = FVector::DotProduct(Victim->GetActorForwardVector(), ToAttacker);
			if (FacingDot > 0.35f) // 面向攻击者
			{
				Result.bParried = true;
				// 攻击者被弹反：破防并弹刀
				ApplyPoiseDamage(80.0f, Victim);
				if (CurrentCombatState != ECWCombatActionState::PoiseBroken)
				{
					TriggerDeflection(SweepHit.ImpactPoint, SweepHit.ImpactNormal);
				}

				if (ICWCombatEntityInterface* VictimEntity = Cast<ICWCombatEntityInterface>(Victim))
				{
					VictimEntity->OnParrySuccess(Attacker);
				}
				OnPrecisionHitLanded.Broadcast(Result);
				return;
			}
		}

		// 3. 举盾防御判定
		if (VictimCombat->CurrentCombatState == ECWCombatActionState::Blocking)
		{
			FVector ToAttacker = (Attacker->GetActorLocation() - Victim->GetActorLocation()).GetSafeNormal2D();
			float FacingDot = FVector::DotProduct(Victim->GetActorForwardVector(), ToAttacker);
			if (FacingDot > 0.45f)
			{
				Result.bBlocked = true;
				// 防御成功：消耗精力与少量韧性，受害者承担极低削减伤害
				float DamageReduction = VictimCombat->CurrentWeapon ? VictimCombat->CurrentWeapon->BlockDamageReduction : 0.85f;
				float StaminaMult = VictimCombat->CurrentWeapon ? VictimCombat->CurrentWeapon->BlockStaminaCostMultiplier : 0.75f;

				const float BlockStaminaCost = Damage * StaminaMult;
				if (!VictimCombat->ConsumeStamina(BlockStaminaCost))
				{
					// 防御精力耗尽：破防崩架势！
					VictimCombat->ApplyPoiseDamage(100.0f, Attacker);
					Result.bPoiseBroken = true;
				}
				else
				{
					Result.DamageDealt = Damage * (1.0f - DamageReduction);
					VictimCombat->ApplyPoiseDamage(PoiseDamage * 0.2f, Attacker);
				}

				TriggerHitStop(0.06f, 0.08f);
				OnPrecisionHitLanded.Broadcast(Result);
				return;
			}
		}

		// 4. 实打实劈砍命中：施加韧性伤害
		VictimCombat->ApplyPoiseDamage(PoiseDamage, Attacker);
	}

	// 5. 权威单写者结算生命扣减 (WorldSimulation)
	if (UWorld* World = GetWorld())
	{
		if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
		{
			if (GM->WorldSimulation)
			{
				bool bKilled = false;
				GM->WorldSimulation->ApplyDamage(Attacker ? Attacker->GetFName() : NAME_None,
					Victim->GetFName(),
					Result.DamageDealt,
					FGameplayTag::RequestGameplayTag(FName(TEXT("DamageType.Physical.Melee")), false),
					bKilled);
			}
		}
	}

	// 6. 卡肉顿帧反馈 (0.08s 顿帧)
	TriggerHitStop(0.08f, 0.05f);

	if (ICWCombatEntityInterface* AttackerEntity = Cast<ICWCombatEntityInterface>(Attacker))
	{
		AttackerEntity->OnAttackHitLanded(Result);
	}

	OnPrecisionHitLanded.Broadcast(Result);
}

void UCWCombatComponent::TriggerHitStop(float Duration, float TimeDilation)
{
	if (UWorld* World = GetWorld())
	{
		UGameplayStatics::SetGlobalTimeDilation(World, TimeDilation);
		World->GetTimerManager().SetTimer(HitStopTimerHandle, this, &UCWCombatComponent::RestoreTimeDilation, Duration, false);
	}
}

void UCWCombatComponent::RestoreTimeDilation()
{
	if (UWorld* World = GetWorld())
	{
		UGameplayStatics::SetGlobalTimeDilation(World, 1.0f);
	}
}

void UCWCombatComponent::TriggerDeflection(const FVector& ImpactPoint, const FVector& ImpactNormal)
{
	SetCombatState(ECWCombatActionState::Deflected);

	AActor* OwnerActor = GetOwner();
	if (ICWCombatEntityInterface* CombatEntity = Cast<ICWCombatEntityInterface>(OwnerActor))
	{
		CombatEntity->OnDeflected(ImpactPoint, ImpactNormal);
	}

	// 弹刀后摇恢复
	if (UWorld* World = GetWorld())
	{
		FTimerHandle DeflectHandle;
		World->GetTimerManager().SetTimer(DeflectHandle, [this]()
		{
			if (CurrentCombatState == ECWCombatActionState::Deflected)
			{
				SetCombatState(ECWCombatActionState::Idle);
			}
		}, 0.65f, false);
	}
}
