// Copyright TheCovertWeb Project. All Rights Reserved.

#include "Combat/CWCombatAnimationLibrary.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWWeaponDataAsset.h"
#include "Combat/CWTargetingComponent.h"
#include "Combat/ICWCombatEntityInterface.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Character/CWNPCCharacter.h"
#include "Character/CWCharacter.h"
#include "Simulation/CWWorldSimulation.h"
#include "Core/CWGameModeBase.h"
#include "GameplayTagContainer.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "Core/CWLog.h"
#include "DrawDebugHelpers.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"



// 战斗戒备姿态维护、待机动画同步与编辑器 BlendSpace 校准


void UCWCombatAnimationLibrary::RefreshCombatStance(UCWCombatComponent* Combat, float Duration)
{
	if (!Combat) { return; }
	Combat->bIsInCombatStance = true;
	Combat->CombatStanceTimer = FMath::Max(Combat->CombatStanceTimer, Duration);
}

void UCWCombatAnimationLibrary::ExitCombatStance(UCWCombatComponent* Combat)
{
	if (!Combat) { return; }
	Combat->bIsInCombatStance = false;
	Combat->CombatStanceTimer = 0.0f;
}

void UCWCombatAnimationLibrary::UpdateWeaponIdleAnimation(UCWCombatComponent* Combat, float DeltaTime)
{
	if (!Combat) { return; }
	ACharacter* OwnerChar = Cast<ACharacter>(Combat->GetOwner());
	if (!OwnerChar || !OwnerChar->GetMesh())
	{
		return;
	}

	UAnimInstance* AnimInst = OwnerChar->GetMesh()->GetAnimInstance();
	if (!AnimInst)
	{
		return;
	}

	// 1. 潜行半蹲状态下由 ABP_Crouch 呈现潜行蹲伏姿态，严禁站立待战蒙太奇抢占
	if (ACWCharacter* CWChar = Cast<ACWCharacter>(OwnerChar))
	{
		if (CWChar->IsInStealthMode())
		{
			if (Combat->ActiveIdleMontage)
			{
				if (AnimInst->Montage_IsPlaying(Combat->ActiveIdleMontage))
				{
					AnimInst->Montage_Stop(0.20f, Combat->ActiveIdleMontage);
				}
				Combat->ActiveIdleMontage = nullptr;
			}
			return;
		}
	}

	// 2. 判定是否处于战斗激活状态
	ACWNPCCharacter* NPCChar = Cast<ACWNPCCharacter>(OwnerChar);
	const bool bNPCCombat = NPCChar ? NPCChar->IsCombatActive() : false;
	const bool bInActiveCombat = Combat->bIsInCombatStance || bNPCCombat;

	UAnimSequenceBase* TargetIdleSeq = nullptr;

	if (bInActiveCombat)
	{
		// 处于战斗中：优先播放当前武器的战斗待战姿态（如持剑架势、双手巨剑蓄势、或徒手格斗架势 MM_Fighting_Idle）
		TargetIdleSeq = (Combat->CurrentWeapon && Combat->CurrentWeapon->IdleAnimSequence) ? Combat->CurrentWeapon->IdleAnimSequence.Get() : nullptr;
	}
	else if (NPCChar)
	{
		// 非战斗状态下的 NPC：根据阵营/身份选择自然沉浸的生活待机 (守卫哨兵站姿 MM_Standing_Idle_3，平民返回 nullptr)
		TargetIdleSeq = NPCChar->GetPeacefulIdleAnimation();
	}
	else
	{
		// 非战斗状态下的玩家：自然站立待机由 ABP_Unarmed (BS_Idle_Walk_Run 中的 MM_Idle) 原生接管
		// 不需要通过 DefaultSlot 动态蒙太奇强行覆盖，置空即可平滑回到纯粹的自然呼吸 MM_Idle
		TargetIdleSeq = nullptr;
	}

	const bool bIsStationary = OwnerChar->GetVelocity().SizeSquared2D() < 100.0f; // 速度 < 10 cm/s
	const bool bCanPlayIdle = (Combat->CurrentCombatState == ECWCombatActionState::Idle) && bIsStationary && (TargetIdleSeq != nullptr);

	if (bCanPlayIdle)
	{
		// 出招或受创中禁止待战姿态打断
		const bool bIsAttackOrOtherPlaying = (Combat->ActiveAttackMontage.IsValid() && AnimInst->Montage_IsPlaying(Combat->ActiveAttackMontage.Get())) ||
			(Combat->CurrentCombatState != ECWCombatActionState::Idle);

		if (!bIsAttackOrOtherPlaying)
		{
			// 如果当前未在播放待机蒙太奇，或者目标待机序列已发生变化（如从哨兵站姿切入战斗姿态），则平滑切换
			const bool bNeedsNewMontage = !Combat->ActiveIdleMontage || 
				!AnimInst->Montage_IsPlaying(Combat->ActiveIdleMontage) ||
				(Combat->CurrentPlayingIdleSeq != TargetIdleSeq);

			if (bNeedsNewMontage)
			{
				if (Combat->ActiveIdleMontage && AnimInst->Montage_IsPlaying(Combat->ActiveIdleMontage))
				{
					AnimInst->Montage_Stop(0.20f, Combat->ActiveIdleMontage);
				}

				Combat->ActiveIdleMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(
					TargetIdleSeq,
					FName(TEXT("DefaultSlot")),
					0.35f, 0.25f, 1.0f,
					1
				);
				Combat->CurrentPlayingIdleSeq = TargetIdleSeq;

				if (Combat->ActiveIdleMontage && Combat->ActiveIdleMontage->CompositeSections.Num() > 0)
				{
					// 循环自连，实现无缝待战/站岗呼吸循环
					Combat->ActiveIdleMontage->CompositeSections[0].NextSectionName = Combat->ActiveIdleMontage->CompositeSections[0].SectionName;
				}
			}
		}
	}
	else
	{
		// 跑动、受创、出招或脱离战斗时平滑停止待战姿态蒙太奇，归还基础移动控制权与自然 MM_Idle
		if (Combat->ActiveIdleMontage)
		{
			if (AnimInst->Montage_IsPlaying(Combat->ActiveIdleMontage))
			{
				AnimInst->Montage_Stop(0.30f, Combat->ActiveIdleMontage);
			}
			Combat->ActiveIdleMontage = nullptr;
			Combat->CurrentPlayingIdleSeq = nullptr;
		}
	}
}

