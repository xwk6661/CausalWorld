// Copyright CausalWorld Project. All Rights Reserved.

#include "Character/CWLocomotionComponent.h"
#include "Character/CWCharacter.h"
#include "Character/CWNPCCharacter.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWWeaponDataAsset.h"
#include "Core/CWHUD.h"
#include "Core/CWLog.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimInstance.h"
#include "EngineUtils.h"
#include "TimerManager.h"

UCWLocomotionComponent::UCWLocomotionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

ACWCharacter* UCWLocomotionComponent::GetOwnerCharacter() const
{
	return Cast<ACWCharacter>(GetOwner());
}

void UCWLocomotionComponent::ToggleStealthMode()
{
	ACWCharacter* Char = GetOwnerCharacter();
	if (!Char)
	{
		return;
	}

	if (Char->IsInputBlockedForUI()) return;
	Char->SetStealthMode(!Char->bIsStealthMode);
}

void UCWLocomotionComponent::SetStealthMode(bool bEnable)
{
	ACWCharacter* Char = GetOwnerCharacter();
	if (!Char)
	{
		return;
	}

	if (Char->bIsStealthMode == bEnable)
	{
		return;
	}

	Char->bIsStealthMode = bEnable;

	// 1. 动静分流防漂移：
	//    - 若正在移动或按住方向键：跳过原地站定过渡蒙太奇，交由 ABP_Crouch/ABP_Unarmed 状态机顺滑混入步态（零卡顿、零漂移）
	//    - 若完全静止原地：保留 0.5s 防漂移保护，完整播完站定下蹲/起立全身动作后再解锁移动
	const bool bIsMovingOrHoldingMoveInput =
		(Char->GetVelocity().SizeSquared2D() > 400.0f) ||
		(Char->GetCharacterMovement() && !Char->GetCharacterMovement()->GetCurrentAcceleration().IsNearlyZero());
	if (bIsMovingOrHoldingMoveInput)
	{
		Char->bIsStanceTransitioning = false;
	}
	else
	{
		Char->bIsStanceTransitioning = true;
		if (Char->GetCharacterMovement())
		{
			Char->GetCharacterMovement()->StopMovementImmediately();
		}
	}

	// 2. 胶囊体与骨骼网格体严密贴地调校
	// 标准 Manny 骨架站立半高 96cm 对应骨骼网格体 Z=-96cm (足底与胶囊体底面完全贴合地面)
	// 蹲伏姿态半高 56cm 对应骨骼网格体 Z=-56cm (杜绝向上浮空与向下沉地)
	if (UCapsuleComponent* Capsule = Char->GetCapsuleComponent())
	{
		if (Char->bIsStealthMode)
		{
			// 潜行半蹲姿态：先收缩胶囊体再下移中心 40cm (bSweep=true 防止穿地)
			Capsule->SetCapsuleHalfHeight(56.0f, true);
			Char->AddActorWorldOffset(FVector(0.f, 0.f, -40.f), true);
			if (Char->GetMesh())
			{
				Char->GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -56.f));
			}
			if (Char->AvatarMesh)
			{
				Char->AvatarMesh->SetRelativeLocation(FVector(0.f, 0.f, -40.f));
				Char->AvatarMesh->SetRelativeScale3D(FVector(0.85f, 0.85f, 1.12f));
			}
			if (Char->MeleeWeaponMesh)
			{
				Char->MeleeWeaponMesh->SetRelativeLocation(FVector(20.f, 32.f, -25.f));
			}
		}
		else
		{
			// 恢复站立姿态：先向上抬升 40cm 再还原 96cm 胶囊体半高，严防胶囊体向下捅穿地面产生物理反弹
			Char->AddActorWorldOffset(FVector(0.f, 0.f, 40.f), true);
			Capsule->SetCapsuleHalfHeight(96.0f, true);
			if (Char->GetMesh())
			{
				Char->GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -96.f));
			}
			if (Char->AvatarMesh)
			{
				Char->AvatarMesh->SetRelativeLocation(FVector(0.f, 0.f, 0.f));
				Char->AvatarMesh->SetRelativeScale3D(FVector(0.85f, 0.85f, 1.92f));
			}
			if (Char->MeleeWeaponMesh)
			{
				Char->MeleeWeaponMesh->SetRelativeLocation(FVector(20.f, 32.f, -10.f));
			}
		}
	}

	Char->UpdateMovementConstraints();
	Char->UpdateLocomotionAnimInstance();

	// 3. 静止态播全身过渡（并锁移动防漂移）；移动态直接由 BlendSpace 混合，主动停掉残留过渡避免脚底打滑
	if (USkeletalMeshComponent* MeshComp = Char->GetMesh())
	{
		if (UAnimInstance* AnimInst = MeshComp->GetAnimInstance())
		{
			if (bIsMovingOrHoldingMoveInput)
			{
				AnimInst->Montage_Stop(0.12f);
				Char->GetWorldTimerManager().ClearTimer(Char->StanceTransitionTimerHandle);
				Char->bIsStanceTransitioning = false;
			}
			else if (Char->bIsStealthMode)
			{
				// 下蹲过渡：在 ABP_Crouch 的 DefaultSlot 中以 1.85x 速率播放 MM_Standing_To_Crouch (~0.50s)
				const float PlayRate = 1.85f;
				const TCHAR* CrouchSeqPath = TEXT("/Game/Combat/Animations/Crouch/MM_Standing_To_Crouch.MM_Standing_To_Crouch");
				if (UAnimSequence* TransSeq = LoadObject<UAnimSequence>(nullptr, CrouchSeqPath))
				{
					AnimInst->PlaySlotAnimationAsDynamicMontage(TransSeq, FName(TEXT("DefaultSlot")), 0.06f, 0.14f, PlayRate);
					const float TransDuration = FMath::Max(0.25f, (TransSeq->GetPlayLength() / PlayRate) - 0.02f);
					Char->GetWorldTimerManager().ClearTimer(Char->StanceTransitionTimerHandle);
					Char->GetWorldTimerManager().SetTimer(Char->StanceTransitionTimerHandle, [Char]()
					{
						if (IsValid(Char)) { Char->bIsStanceTransitioning = false; }
					}, TransDuration, false);
				}
				else
				{
					Char->bIsStanceTransitioning = false;
				}
			}
			else
			{
				// 起立过渡：跳过前段 0.34s 静默帧并在约 0.52s 内完整起身回稳，避免尾部冗余定格拖慢节奏
				const float PlayRate = 2.15f;
				const TCHAR* StandSeqPath = TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_To_Stand.MM_Crouch_To_Stand");
				if (UAnimSequence* TransSeq = LoadObject<UAnimSequence>(nullptr, StandSeqPath))
				{
					const float StartPos = 0.34f;
					const float ActiveTransDuration = 0.52f;
					AnimInst->PlaySlotAnimationAsDynamicMontage(
						TransSeq,
						FName(TEXT("DefaultSlot")),
						0.06f,
						0.18f,
						PlayRate,
						1,
						-1.0f,
						StartPos);
					Char->GetWorldTimerManager().ClearTimer(Char->StanceTransitionTimerHandle);
					Char->GetWorldTimerManager().SetTimer(Char->StanceTransitionTimerHandle, [Char, ActiveTransDuration]()
					{
						if (IsValid(Char)) { Char->bIsStanceTransitioning = false; }
					}, ActiveTransDuration, false);
				}
				else
				{
					Char->bIsStanceTransitioning = false;
				}
			}
		}
		else
		{
			Char->bIsStanceTransitioning = false;
		}
	}
	else
	{
		Char->bIsStanceTransitioning = false;
	}

	APlayerController* PC = Cast<APlayerController>(Char->GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD)
	{
		if (Char->bIsStealthMode)
		{
			AIHUD->ShowNotification(TEXT("【姿态切换】进入潜行模式 (脚步无声，隐匿感知生效)"), FLinearColor(0.2f, 0.85f, 0.95f), 2.0f);
		}
		else
		{
			AIHUD->ShowNotification(TEXT("【姿态切换】恢复站立行走"), FLinearColor(0.8f, 0.8f, 0.8f), 1.5f);
		}
	}

	UE_LOG(LogCW, Log, TEXT("[Player] 潜行状态变动: %s"), Char->bIsStealthMode ? TEXT("ENABLED") : TEXT("DISABLED"));
}

void UCWLocomotionComponent::UpdateStealthState(float DeltaTime)
{
	ACWCharacter* Char = GetOwnerCharacter();
	if (!Char)
	{
		return;
	}

	UWorld* World = Char->GetWorld();
	if (!World)
	{
		return;
	}

	ECWStealthState HighestState = ECWStealthState::Hidden;

	// 遍历场景中所有存活 NPC，取最高感知警戒级别
	for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
	{
		ACWNPCCharacter* NPC = *It;
		if (!NPC || NPC->IsDead())
		{
			continue;
		}

		// 判定是否有存活 NPC 能够直视玩家
		if (NPC->CanSeeActor(Char))
		{
			HighestState = ECWStealthState::Detected;
			break;
		}

		// 检查警戒状态：若有 NPC 处于战斗或警觉状态且在较近范围内
		const float Dist = FVector::Dist(Char->GetActorLocation(), NPC->GetActorLocation());
		if (Dist < NPC->PerceptionHearingRadius * 1.6f)
		{
			if (NPC->CurrentBehaviorPackage == ECWNPCBehaviorPackage::Combat_Melee)
			{
				if (HighestState < ECWStealthState::Caution)
				{
					HighestState = ECWStealthState::Caution;
				}
			}
		}
	}

	Char->CurrentStealthState = HighestState;
}

void UCWLocomotionComponent::UpdateMovementConstraints()
{
	ACWCharacter* Char = GetOwnerCharacter();
	if (!Char)
	{
		return;
	}

	if (!Char->SpecialStats || !Char->GetCharacterMovement())
	{
		return;
	}

	float TargetBaseSpeed = -1.0f;
	if (Char->bIsStealthMode)
	{
		TargetBaseSpeed = Char->SpecialStats->SneakWalkSpeed;
	}
	else if (Char->bIsWalking)
	{
		TargetBaseSpeed = Char->SpecialStats->WalkSpeed;
	}
	else
	{
		TargetBaseSpeed = Char->SpecialStats->JogSpeed;
	}

	const float DerivedSpeed = Char->SpecialStats->CalculateDerivedMovementSpeed(TargetBaseSpeed, Char->bIsStealthMode);
	Char->GetCharacterMovement()->MaxWalkSpeed = DerivedSpeed;

	// 负重约束：当持有总重量超过 SPECIAL 最大负重时，移速削减，禁用跳跃；潜行时亦禁用跳跃以保隐匿
	if (Char->SpecialStats->IsOverencumbered())
	{
		Char->GetCharacterMovement()->JumpZVelocity = 0.0f;
		UE_LOG(LogCW, Warning, TEXT("[Player] OVERENCUMBERED! Current: %.1fkg / Max: %.1fkg (Walk Speed: %.1f cm/s, Jump disabled)"),
			Char->SpecialStats->CurrentCarryWeight, Char->SpecialStats->GetMaxCarryWeight(), DerivedSpeed);
	}
	else
	{
		Char->GetCharacterMovement()->JumpZVelocity = Char->bIsStealthMode ? 0.0f : 500.0f;
	}
}

void UCWLocomotionComponent::ToggleWalkRun()
{
	ACWCharacter* Char = GetOwnerCharacter();
	if (!Char)
	{
		return;
	}

	if (Char->IsInputBlockedForUI()) return;
	Char->SetWalking(!Char->bIsWalking);
}

void UCWLocomotionComponent::SetWalking(bool bEnable)
{
	ACWCharacter* Char = GetOwnerCharacter();
	if (!Char)
	{
		return;
	}

	Char->bIsWalking = bEnable;
	Char->UpdateMovementConstraints();

	APlayerController* PC = Cast<APlayerController>(Char->GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD)
	{
		const float CurrentSpeed = Char->GetCharacterMovement() ? Char->GetCharacterMovement()->MaxWalkSpeed : 0.0f;
		if (Char->bIsWalking)
		{
			AIHUD->ShowNotification(FString::Printf(TEXT("【移动模式】已切换为：沉稳步行 (Walk: %.0f cm/s)"), CurrentSpeed), FLinearColor(0.3f, 0.85f, 0.45f), 2.0f);
		}
		else
		{
			AIHUD->ShowNotification(FString::Printf(TEXT("【移动模式】已切换为：标准慢跑 (Jog: %.0f cm/s)"), CurrentSpeed), FLinearColor(0.9f, 0.75f, 0.3f), 2.0f);
		}
	}
}

void UCWLocomotionComponent::AdjustCurrentMovementSpeed(float DeltaSpeed)
{
	ACWCharacter* Char = GetOwnerCharacter();
	if (!Char)
	{
		return;
	}

	if (!Char->SpecialStats) return;

	FString ModeName;
	float NewBase = 0.0f;

	if (Char->bIsStealthMode)
	{
		ModeName = TEXT("潜行 (Stealth)");
		Char->SpecialStats->SneakWalkSpeed = FMath::Clamp(Char->SpecialStats->SneakWalkSpeed + DeltaSpeed, 40.0f, 220.0f);
		NewBase = Char->SpecialStats->SneakWalkSpeed;
	}
	else if (Char->bIsWalking)
	{
		ModeName = TEXT("步行 (Walk)");
		Char->SpecialStats->WalkSpeed = FMath::Clamp(Char->SpecialStats->WalkSpeed + DeltaSpeed, 40.0f, 400.0f);
		NewBase = Char->SpecialStats->WalkSpeed;
	}
	else
	{
		ModeName = TEXT("慢跑 (Jog)");
		Char->SpecialStats->JogSpeed = FMath::Clamp(Char->SpecialStats->JogSpeed + DeltaSpeed, 100.0f, 1000.0f);
		NewBase = Char->SpecialStats->JogSpeed;
	}

	Char->UpdateMovementConstraints();

	const float Effective = Char->GetCharacterMovement() ? Char->GetCharacterMovement()->MaxWalkSpeed : NewBase;

	APlayerController* PC = Cast<APlayerController>(Char->GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD)
	{
		AIHUD->ShowNotification(
			FString::Printf(TEXT("【移速微调】模式: %s | 设定: %.0f cm/s (实际派生: %.0f cm/s)"), *ModeName, NewBase, Effective),
			FLinearColor(0.25f, 0.85f, 1.0f), 
			1.5f
		);
	}
	UE_LOG(LogCW, Log, TEXT("[MovementSpeed] Mode: %s, Base: %.1f, Derived: %.1f"), *ModeName, NewBase, Effective);
}

void UCWLocomotionComponent::OnSpeedDecreaseKey()
{
	ACWCharacter* Char = GetOwnerCharacter();
	if (!Char)
	{
		return;
	}

	if (Char->IsInputBlockedForUI()) return;
	Char->AdjustCurrentMovementSpeed(-20.0f);
}

void UCWLocomotionComponent::OnSpeedIncreaseKey()
{
	ACWCharacter* Char = GetOwnerCharacter();
	if (!Char)
	{
		return;
	}

	if (Char->IsInputBlockedForUI()) return;
	Char->AdjustCurrentMovementSpeed(20.0f);
}

void UCWLocomotionComponent::SetWalkSpeed(float NewSpeed)
{
	ACWCharacter* Char = GetOwnerCharacter();
	if (!Char)
	{
		return;
	}

	if (Char->SpecialStats && NewSpeed > 0.0f)
	{
		Char->SpecialStats->WalkSpeed = NewSpeed;
		Char->UpdateMovementConstraints();
		Char->AdjustCurrentMovementSpeed(0.0f);
	}
}

void UCWLocomotionComponent::SetJogSpeed(float NewSpeed)
{
	ACWCharacter* Char = GetOwnerCharacter();
	if (!Char)
	{
		return;
	}

	if (Char->SpecialStats && NewSpeed > 0.0f)
	{
		Char->SpecialStats->JogSpeed = NewSpeed;
		Char->UpdateMovementConstraints();
		Char->AdjustCurrentMovementSpeed(0.0f);
	}
}

void UCWLocomotionComponent::SetCrouchSpeed(float NewSpeed)
{
	ACWCharacter* Char = GetOwnerCharacter();
	if (!Char)
	{
		return;
	}

	if (Char->SpecialStats && NewSpeed > 0.0f)
	{
		Char->SpecialStats->SneakWalkSpeed = FMath::Clamp(NewSpeed, 40.0f, 220.0f);
		Char->UpdateMovementConstraints();
		Char->AdjustCurrentMovementSpeed(0.0f);
	}
}

void UCWLocomotionComponent::SetSpeedMultiplier(float NewMultiplier)
{
	ACWCharacter* Char = GetOwnerCharacter();
	if (!Char)
	{
		return;
	}

	if (Char->SpecialStats && NewMultiplier > 0.0f)
	{
		Char->SpecialStats->CustomSpeedMultiplier = NewMultiplier;
		Char->UpdateMovementConstraints();
		Char->AdjustCurrentMovementSpeed(0.0f);
	}
}

void UCWLocomotionComponent::ApplyRootMotionMode()
{
	ACWCharacter* Char = GetOwnerCharacter();
	if (!Char)
	{
		return;
	}

	UAnimInstance* AnimInst = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInst)
	{
		return;
	}

	AnimInst->RootMotionMode = Char->bAllowMontageRootMotion
		? ERootMotionMode::RootMotionFromMontagesOnly
		: ERootMotionMode::IgnoreRootMotion;
	Char->bRootMotionModeApplied = true;

	UE_LOG(LogCW, Log, TEXT("[Combat] 根运动模式已同步: %s（关闭时动画不再驱动胶囊体，位移完全由代码控制）"),
		Char->bAllowMontageRootMotion ? TEXT("RootMotionFromMontagesOnly") : TEXT("IgnoreRootMotion"));
}

void UCWLocomotionComponent::UpdateLocomotionAnimInstance()
{
	ACWCharacter* Char = GetOwnerCharacter();
	if (!Char)
	{
		return;
	}

	USkeletalMeshComponent* MeshComp = Char->GetMesh();
	if (!MeshComp)
	{
		return;
	}

	TSubclassOf<UAnimInstance> TargetClass = nullptr;

	if (Char->bIsStealthMode)
	{
		TargetClass = Char->CrouchAnimBPClass;
		if (!TargetClass)
		{
			TargetClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Combat/Animations/Crouch/ABP_Crouch.ABP_Crouch_C"));
		}
	}
	else
	{
		TargetClass = Char->UnarmedAnimBPClass;
		if (!TargetClass)
		{
			TargetClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C"));
		}
	}

	if (!TargetClass)
	{
		TargetClass = Char->UnarmedAnimBPClass;
		if (!TargetClass)
		{
			TargetClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C"));
		}
	}

	if (TargetClass && TargetClass != Char->CurrentAppliedAnimBPClass)
	{
		MeshComp->SetAnimInstanceClass(TargetClass);
		Char->CurrentAppliedAnimBPClass = TargetClass;
		Char->bRootMotionModeApplied = false;
		Char->ApplyRootMotionMode();
		UE_LOG(LogCW, Log, TEXT("[Combat] 角色移动动画蓝图已更新: %s (潜行=%s, 纯徒手基座)"),
			*TargetClass->GetName(),
			Char->bIsStealthMode ? TEXT("True") : TEXT("False"));
	}
}
