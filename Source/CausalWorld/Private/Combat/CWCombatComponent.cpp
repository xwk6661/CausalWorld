// Copyright CausalWorld Project. All Rights Reserved.

#include "Combat/CWCombatComponent.h"
#include "Combat/CWWeaponDataAsset.h"
#include "Combat/CWTargetingComponent.h"
#include "Combat/ICWCombatEntityInterface.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Character/CWNPCCharacter.h"
#include "Character/CWCharacter.h"
#include "Simulation/WorldSimulation.h"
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

#if WITH_EDITOR
#include "Animation/BlendSpace.h"
#include "Animation/AnimBlueprint.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "FileHelpers.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#endif

bool UCWCombatComponent::bGlobalCombatDebugEnabled = false;

void UCWCombatComponent::ToggleGlobalCombatDebug()
{
	bGlobalCombatDebugEnabled = !bGlobalCombatDebugEnabled;
}

bool UCWCombatComponent::IsGlobalCombatDebugEnabled()
{
	return bGlobalCombatDebugEnabled;
}

namespace
{
	/** @brief 战斗动作状态的可读名称，用于出招被拒时的诊断日志 */
	const TCHAR* CombatStateToText(ECWCombatActionState State)
	{
		switch (State)
		{
		case ECWCombatActionState::Idle:         return TEXT("Idle");
		case ECWCombatActionState::Windup:       return TEXT("Windup");
		case ECWCombatActionState::ActiveDamage: return TEXT("ActiveDamage");
		case ECWCombatActionState::Recovery:     return TEXT("Recovery");
		case ECWCombatActionState::Dodge:        return TEXT("Dodge");
		case ECWCombatActionState::Blocking:     return TEXT("Blocking");
		case ECWCombatActionState::Parrying:     return TEXT("Parrying");
		case ECWCombatActionState::Staggered:    return TEXT("Staggered");
		case ECWCombatActionState::PoiseBroken:  return TEXT("PoiseBroken");
		case ECWCombatActionState::Deflected:    return TEXT("Deflected");
		case ECWCombatActionState::Executing:    return TEXT("Executing");
		default:                                 return TEXT("Unknown");
		}
	}
}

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

	// 内置招式动作资产兜底：即使武器数据资产 (DA) 缺失/未装配，轻击与重击也必须持有可见的蒙太奇。
	// 否则 ExecuteAttack 会以"空蒙太奇"执行 —— 状态机照常走完，但角色毫无挥拳动作、也不产生任何判定，
	// 玩家侧表现即为"鼠标左键点击与 X 键重击完全无反应"（根因之一）。
	static ConstructorHelpers::FObjectFinder<UAnimMontage> ComboMontageFinder(
		TEXT("/Game/Combat/Animations/AM_ComboAttack.AM_ComboAttack"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> ChargedMontageFinder(
		TEXT("/Game/Combat/Animations/AM_ChargedAttack.AM_ChargedAttack"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> DashAnimFinder(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Dash.MM_Dash"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> BlockAnimFinder(
		TEXT("/Game/Combat/Animations/Unarmed/MM_Blocking_2.MM_Blocking_2"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> HitReactFinder(
		TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_Front_Lgt_01.MM_HitReact_Front_Lgt_01"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> HeavyHitReactFinder(
		TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_Front_Hvy_01.MM_HitReact_Front_Hvy_01"));

	UAnimMontage* ComboFallbackMontage = ComboMontageFinder.Succeeded() ? ComboMontageFinder.Object : nullptr;
	UAnimMontage* ChargedFallbackMontage = ChargedMontageFinder.Succeeded() ? ChargedMontageFinder.Object : nullptr;
	if (DashAnimFinder.Succeeded())
	{
		DodgeAnimSequence = DashAnimFinder.Object;
	}
	if (BlockAnimFinder.Succeeded())
	{
		BlockAnimSequence = BlockAnimFinder.Object;
	}
	if (HitReactFinder.Succeeded())
	{
		HitReactAnimSequence = HitReactFinder.Object;
	}
	if (HeavyHitReactFinder.Succeeded())
	{
		HeavyHitReactAnimSequence = HeavyHitReactFinder.Object;
	}

	ComboCancelRatio = 0.70f;
	GlobalAttackSpeedScale = 1.0f;
	StaggerRecoveryTime = 0.50f;
	AttackLungeSpeed = 220.0f;

	// 默认填充三段开箱即用的类魂轻击连招与重击参数
	if (LightAttackCombo.Num() == 0)
	{
		FCWAttackData Light1;
		Light1.AttackName = TEXT("Light_Slash_1");
		Light1.AttackType = ECWAttackType::Light1;
		Light1.StaminaCost = 16.0f;
		Light1.BaseDamage = 22.0f;
		Light1.PoiseDamage = 30.0f;
		Light1.Montage = ComboFallbackMontage;
		Light1.MontageSectionName = FName(TEXT("Melee01"));
		LightAttackCombo.Add(Light1);

		FCWAttackData Light2;
		Light2.AttackName = TEXT("Light_Slash_2");
		Light2.AttackType = ECWAttackType::Light2;
		Light2.StaminaCost = 18.0f;
		Light2.BaseDamage = 26.0f;
		Light2.PoiseDamage = 35.0f;
		Light2.Montage = ComboFallbackMontage;
		Light2.MontageSectionName = FName(TEXT("Melee02"));
		LightAttackCombo.Add(Light2);

		FCWAttackData Light3;
		Light3.AttackName = TEXT("Light_Slash_3_Finisher");
		Light3.AttackType = ECWAttackType::Light3;
		Light3.StaminaCost = 25.0f;
		Light3.BaseDamage = 38.0f;
		Light3.PoiseDamage = 55.0f;
		Light3.Montage = ComboFallbackMontage;
		Light3.MontageSectionName = FName(TEXT("Melee03"));
		LightAttackCombo.Add(Light3);
	}

	HeavyAttack.AttackName = TEXT("Heavy_Overhead");
	HeavyAttack.AttackType = ECWAttackType::Heavy1;
	HeavyAttack.StaminaCost = 35.0f;
	HeavyAttack.BaseDamage = 52.0f;
	HeavyAttack.PoiseDamage = 80.0f;
	HeavyAttack.bHasHyperArmor = true;
	HeavyAttack.Montage = ChargedFallbackMontage;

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

	// 5. 战斗碰撞与判定可视化绘制
	DrawCombatDebugVisuals();

	// 5.5 战斗戒备倒计时衰减 (脱离战斗后自动平滑回归和平休闲姿态)
	if (bIsInCombatStance && CombatStanceTimer > 0.0f)
	{
		CombatStanceTimer -= DeltaTime;
		if (CombatStanceTimer <= 0.0f)
		{
			bIsInCombatStance = false;
			CombatStanceTimer = 0.0f;
		}
	}

	// 6. 武器专属持握待战姿态更新 (站立静止时自动播放，跑动出招时平滑收起)
	UpdateWeaponIdleAnimation(DeltaTime);
}

void UCWCombatComponent::DrawCombatDebugVisuals()
{
	if (!IsCombatDebugVisualsEnabled())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || !GEngine || FParse::Param(FCommandLine::Get(), TEXT("aiwbench")))
	{
		return;
	}

	AActor* OwnerActor = GetOwner();
	if (!OwnerActor)
	{
		return;
	}

	ACharacter* OwnerChar = Cast<ACharacter>(OwnerActor);
	// 只对玩家控制的主视角角色执行常驻骨骼与附近敌人碰撞箱可视化（避免全图 NPC 刷屏）
	if (!OwnerChar || !OwnerChar->IsPlayerControlled())
	{
		return;
	}

	USkeletalMeshComponent* OwnerMesh = OwnerChar->GetMesh();
	if (OwnerMesh)
	{
		// 1. 玩家武器节点可视化 (动态侦测当前出拳/出脚骨骼及真实肢体朝向)
		const bool bIsKick = IsAttackKickType(PendingAttackData);
		const FVector Fwd = OwnerActor->GetActorForwardVector();
		const FVector PelvisLoc = OwnerMesh->DoesSocketExist(FName(TEXT("pelvis")))
			? OwnerMesh->GetSocketLocation(FName(TEXT("pelvis")))
			: OwnerActor->GetActorLocation();

		FName TargetSocket = NAME_None;
		FName ParentLimbSocket = NAME_None;
		FString NodeLabel;

		// 招式若指定了专属插槽列表则优先展示
		if (PendingAttackData.CustomTraceSockets.Num() > 0 && OwnerMesh->DoesSocketExist(PendingAttackData.CustomTraceSockets[0]))
		{
			TargetSocket = PendingAttackData.CustomTraceSockets[0];
			NodeLabel = FString::Printf(TEXT("【攻击节点: %s (自定义)】"), *TargetSocket.ToString());
		}
		else if (bIsKick)
		{
			const float FootRDist = FVector::DotProduct(OwnerMesh->GetSocketLocation(FName(TEXT("foot_r"))) - PelvisLoc, Fwd);
			const float FootLDist = OwnerMesh->DoesSocketExist(FName(TEXT("foot_l")))
				? FVector::DotProduct(OwnerMesh->GetSocketLocation(FName(TEXT("foot_l"))) - PelvisLoc, Fwd)
				: -9999.0f;
			if (FootLDist > FootRDist + 15.0f)
			{
				TargetSocket = FName(TEXT("foot_l"));
				ParentLimbSocket = FName(TEXT("calf_l"));
				NodeLabel = TEXT("【攻击节点: 左脚】");
			}
			else
			{
				TargetSocket = FName(TEXT("foot_r"));
				ParentLimbSocket = FName(TEXT("calf_r"));
				NodeLabel = TEXT("【攻击节点: 右脚】");
			}
		}
		else
		{
			FName HandRName = OwnerMesh->DoesSocketExist(FName(TEXT("hand_r_socket"))) ? FName(TEXT("hand_r_socket")) : FName(TEXT("hand_r"));
			const float HandRDist = FVector::DotProduct(OwnerMesh->GetSocketLocation(HandRName) - PelvisLoc, Fwd);
			const float HandLDist = OwnerMesh->DoesSocketExist(FName(TEXT("hand_l")))
				? FVector::DotProduct(OwnerMesh->GetSocketLocation(FName(TEXT("hand_l"))) - PelvisLoc, Fwd)
				: -9999.0f;
			if (HandLDist > HandRDist + 15.0f)
			{
				TargetSocket = FName(TEXT("hand_l"));
				ParentLimbSocket = FName(TEXT("lowerarm_l"));
				NodeLabel = TEXT("【攻击节点: 左拳】");
			}
			else
			{
				TargetSocket = HandRName;
				ParentLimbSocket = FName(TEXT("lowerarm_r"));
				NodeLabel = TEXT("【攻击节点: 右拳】");
			}
		}

		if (OwnerMesh->DoesSocketExist(TargetSocket))
		{
			const FVector SocketLoc = OwnerMesh->GetSocketLocation(TargetSocket);
			DrawDebugSphere(World, SocketLoc, 7.0f, 10, FColor::Cyan, false, -1.0f, 0, 1.2f);

			FRotator LimbRot = OwnerActor->GetActorRotation();
			if (ParentLimbSocket != NAME_None && OwnerMesh->DoesSocketExist(ParentLimbSocket))
			{
				const FVector LimbDir = (SocketLoc - OwnerMesh->GetSocketLocation(ParentLimbSocket)).GetSafeNormal();
				if (!LimbDir.IsNearlyZero())
				{
					LimbRot = LimbDir.Rotation();
				}
			}
			DrawDebugCoordinateSystem(World, SocketLoc, LimbRot, 14.0f, false, -1.0f, 0, 1.2f);
			DrawDebugString(World, SocketLoc + FVector(0.f, 0.f, 12.0f), NodeLabel, nullptr, FColor::Cyan, 0.0f, true, 0.8f);
		}
	}

	// 2. 附近敌人（<= 2500cm / 25m）的受击碰撞箱与躯干判定范围可视化
	const FVector PlayerLoc = OwnerActor->GetActorLocation();
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		ACharacter* OtherChar = *It;
		if (!OtherChar || OtherChar == OwnerChar)
		{
			continue;
		}

		const float DistToPlayer = FVector::Dist(PlayerLoc, OtherChar->GetActorLocation());
		if (DistToPlayer > 2500.0f)
		{
			continue;
		}

		// A. 胶囊体碰撞箱（黄绿线框）
		if (UCapsuleComponent* Capsule = OtherChar->GetCapsuleComponent())
		{
			const FVector CapLoc = Capsule->GetComponentLocation();
			const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
			const float Radius = Capsule->GetScaledCapsuleRadius();
			DrawDebugCapsule(World, CapLoc, HalfHeight, Radius, Capsule->GetComponentQuat(), FColor(255, 220, 50, 200), false, -1.0f, 0, 1.2f);
		}

		// B. 核心受创判定球 (spine_03 75cm / 终结技 110cm 门禁，橙红线框)
		USkeletalMeshComponent* OtherMesh = OtherChar->GetMesh();
		const FVector CoreLoc = (OtherMesh && OtherMesh->DoesSocketExist(FName(TEXT("spine_03"))))
			? OtherMesh->GetSocketLocation(FName(TEXT("spine_03")))
			: OtherChar->GetActorLocation();

		DrawDebugSphere(World, CoreLoc, 75.0f, 14, FColor(255, 120, 30, 160), false, -1.0f, 0, 1.0f);
		DrawDebugSphere(World, CoreLoc, 6.0f, 8, FColor::Red, false, -1.0f, 0, 1.5f);

		const FString InfoStr = FString::Printf(TEXT("【受击实体: %s】(%.1fm)\n[黄] 物理胶囊体 | [橙] 躯干有效判定(75cm)"), *OtherChar->GetName(), DistToPlayer * 0.01f);
		DrawDebugString(World, CoreLoc + FVector(0.f, 0.f, 85.0f), InfoStr, nullptr, FColor(255, 230, 80), 0.0f, true, 0.85f);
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

	// 格挡状态进入与退出：自适应切换为战术缓行步态 (180 cm/s)，避免防御滑步与原速狂奔
	if (NewState == ECWCombatActionState::Blocking)
	{
		if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
		{
			if (UCharacterMovementComponent* MoveComp = Char->GetCharacterMovement())
			{
				MoveComp->MaxWalkSpeed = 180.0f;
			}
		}
	}
	else if (OldState == ECWCombatActionState::Blocking && NewState != ECWCombatActionState::Blocking)
	{
		StopBlockMontage();
		if (ACWCharacter* CWChar = Cast<ACWCharacter>(GetOwner()))
		{
			CWChar->UpdateMovementConstraints();
		}
		else if (ACWNPCCharacter* CWNPC = Cast<ACWNPCCharacter>(GetOwner()))
		{
			CWNPC->UpdateMovementConstraints();
		}
		else if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
		{
			if (UCharacterMovementComponent* MoveComp = Char->GetCharacterMovement())
			{
				MoveComp->MaxWalkSpeed = 600.0f;
			}
		}
	}
	if (OldState == ECWCombatActionState::Parrying && NewState != ECWCombatActionState::Parrying)
	{
		bIsParryWindowOpen = false;
		StopParryMontage();
	}

	// 离开待命状态（如起手攻击、翻滚、受创、格挡）时立即打断待战姿态蒙太奇
	if (NewState != ECWCombatActionState::Idle && ActiveIdleMontage)
	{
		if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
		{
			if (UAnimInstance* AnimInst = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr)
			{
				AnimInst->Montage_Stop(0.15f, ActiveIdleMontage);
			}
		}
		ActiveIdleMontage = nullptr;
	}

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

bool UCWCombatComponent::IsAttackMontagePlaying() const
{
	if (!ActiveAttackMontage.IsValid())
	{
		return false;
	}

	const ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
	UAnimInstance* AnimInst = (OwnerChar && OwnerChar->GetMesh()) ? OwnerChar->GetMesh()->GetAnimInstance() : nullptr;
	return AnimInst && AnimInst->Montage_IsPlaying(ActiveAttackMontage.Get());
}

bool UCWCombatComponent::IsAttackKickType(const FCWAttackData& AttackData) const
{
	// 1. 招式数据中显式勾选了踢击/腿法标记 (可在编辑器中直接勾选)
	if (AttackData.bIsKickAttack)
	{
		return true;
	}

	// 2. 招式类型为轻击第3段 (三连击默认终结飞踢)
	if (AttackData.AttackType == ECWAttackType::Light3)
	{
		return true;
	}

	// 3. 蒙太奇分段指派为第3段踢击分段 (如 Attack_03 或 Melee03)
	const FString SectionStr = AttackData.MontageSectionName.ToString();
	if (SectionStr.Equals(TEXT("Attack_03"), ESearchCase::IgnoreCase) ||
		SectionStr.Equals(TEXT("Melee03"), ESearchCase::IgnoreCase))
	{
		return true;
	}

	// 4. 招式名称含有踢腿语义 (如 Art_SpinUpper、FlyingKick、SpinKick、Leg 等)
	const FString AttackNameStr = AttackData.AttackName.ToString();
	if (AttackNameStr.Contains(TEXT("Kick"), ESearchCase::IgnoreCase) ||
		AttackNameStr.Contains(TEXT("Spin"), ESearchCase::IgnoreCase) ||
		AttackNameStr.Contains(TEXT("Leg"), ESearchCase::IgnoreCase))
	{
		return true;
	}

	// 5. 正在播放的蒙太奇当前激活分段含有踢击语义
	if (ActiveAttackMontage.IsValid())
	{
		const ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
		UAnimInstance* AnimInst = (OwnerChar && OwnerChar->GetMesh()) ? OwnerChar->GetMesh()->GetAnimInstance() : nullptr;
		if (AnimInst)
		{
			const FName CurrentSection = AnimInst->Montage_GetCurrentSection(ActiveAttackMontage.Get());
			const FString CurrentSectionStr = CurrentSection.ToString();
			if (CurrentSectionStr.Equals(TEXT("Attack_03"), ESearchCase::IgnoreCase) ||
				CurrentSectionStr.Equals(TEXT("Melee03"), ESearchCase::IgnoreCase) ||
				CurrentSectionStr.Contains(TEXT("Kick"), ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
	}

	return false;
}

float UCWCombatComponent::GetActiveAttackProgress() const
{
	if (!IsAttackMontagePlaying())
	{
		return 1.0f;
	}

	const ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
	UAnimInstance* AnimInst = (OwnerChar && OwnerChar->GetMesh()) ? OwnerChar->GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInst || ActiveSectionLength <= KINDA_SMALL_NUMBER)
	{
		return 1.0f;
	}

	// 蒙太奇播放位置为"整段蒙太奇时间轴"上的坐标，需减去分段起始偏移换算为"本段内进度"
	const float LocalPos = AnimInst->Montage_GetPosition(ActiveAttackMontage.Get()) - ActiveSectionStartTime;
	return FMath::Clamp(LocalPos / ActiveSectionLength, 0.0f, 1.0f);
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

	float EffectivePoiseDamage = PoiseDamage;
	// 双手重型武器霸体减免：出招期间削韧损伤减免 30%
	if (CurrentWeapon && CurrentWeapon->IsTwoHanded())
	{
		if (CurrentCombatState == ECWCombatActionState::Windup ||
			CurrentCombatState == ECWCombatActionState::ActiveDamage ||
			CurrentCombatState == ECWCombatActionState::Executing)
		{
			EffectivePoiseDamage *= CurrentWeapon->TwoHandedPoiseDefenseMultiplier;
		}
	}

	CurrentPoise = FMath::Clamp(CurrentPoise - EffectivePoiseDamage, 0.0f, MaxPoise);
	PoiseDelayTimer = PoiseRegenDelay;
	OnPoiseChanged.Broadcast(CurrentPoise, MaxPoise);

	if (CurrentPoise <= 0.0f)
	{
		// 韧性打崩：架势破防！立即打断一切出招与判定，瘫痪倒地
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(StaggerRecoveryTimerHandle);
			World->GetTimerManager().ClearTimer(CombatActionEndTimerHandle);
			World->GetTimerManager().ClearTimer(ComboWindowTimerHandle);
			World->GetTimerManager().ClearTimer(FallbackHitTimerHandle);
			World->GetTimerManager().ClearTimer(FallbackRecoveryTimerHandle);
		}

		if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
		{
			if (UAnimInstance* AnimInst = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr)
			{
				AnimInst->Montage_Stop(0.12f);
				if (HeavyHitReactAnimSequence)
				{
					AnimInst->PlaySlotAnimationAsDynamicMontage(
						HeavyHitReactAnimSequence, FName(TEXT("DefaultSlot")), 0.05f, 0.20f, 0.85f);
				}
			}
		}

		SetCombatState(ECWCombatActionState::PoiseBroken);
		PoiseBrokenTimer = PoiseBrokenDuration;
		bIsHyperArmorActive = false;
		ActiveAttackMontage = nullptr;
		bIsComboWindowOpen = false;

		AActor* OwnerActor = GetOwner();
		if (ICWCombatEntityInterface* CombatEntity = Cast<ICWCombatEntityInterface>(OwnerActor))
		{
			CombatEntity->OnPoiseBreak(Attacker);
		}
	}
	else if (!bIsHyperArmorActive && CurrentCombatState != ECWCombatActionState::Blocking && CurrentCombatState != ECWCombatActionState::Deflected)
	{
		// 普通削韧受创硬直：立即打断非霸体出招并播放受击硬直，确立攻防先后手！
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(StaggerRecoveryTimerHandle);
			World->GetTimerManager().ClearTimer(CombatActionEndTimerHandle);
			World->GetTimerManager().ClearTimer(ComboWindowTimerHandle);
			World->GetTimerManager().ClearTimer(FallbackHitTimerHandle);
			World->GetTimerManager().ClearTimer(FallbackRecoveryTimerHandle);
		}

		if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
		{
			if (UAnimInstance* AnimInst = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr)
			{
				AnimInst->Montage_Stop(0.10f);
				if (HitReactAnimSequence)
				{
					AnimInst->PlaySlotAnimationAsDynamicMontage(
						HitReactAnimSequence, FName(TEXT("DefaultSlot")), 0.04f, 0.10f, 1.0f);
				}
			}
		}

		SetCombatState(ECWCombatActionState::Staggered);
		ActiveAttackMontage = nullptr;
		bIsComboWindowOpen = false;

		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(StaggerRecoveryTimerHandle, this, &UCWCombatComponent::RecoverFromStagger, StaggerRecoveryTime, false);
		}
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

	// 连招取消窗口：锁定在招式完成 65%~70% 之后（挥砍命中并进入收刀后摇阶段），避免动作未完即被斩断乱抽
	const float CancelGate = FMath::Max(ComboCancelRatio, 0.65f);
	const bool bInAttackState =
		(CurrentCombatState == ECWCombatActionState::Windup ||
		 CurrentCombatState == ECWCombatActionState::ActiveDamage ||
		 CurrentCombatState == ECWCombatActionState::Recovery);
	const bool bCanChainEarly = bInAttackState && IsAttackMontagePlaying() && GetActiveAttackProgress() >= CancelGate;

	if (CanPerformAttack() || bCanChainEarly)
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

		if (!ExecuteAttack(AttackToExecute))
		{
			return false;
		}
		CurrentComboIndex = (CurrentComboIndex + 1) % TotalSteps;
		ComboResetTimer = 0.0f;
		return true;
	}
	else if (CurrentCombatState == ECWCombatActionState::ActiveDamage || CurrentCombatState == ECWCombatActionState::Windup)
	{
		BufferedAttack = ECWAttackType::Light1;
		BufferTimer = MaxBufferTime;
	}
	else
	{
		// 诊断日志：明确告知出招被拒的原因（状态锁 / 精力不足 / 无招式表）
		UE_LOG(LogCW, Warning, TEXT("[Combat] 轻击被拒绝: 状态=%s 精力=%.1f/%.1f 连招窗口=%s 招式表=%d 段"),
			CombatStateToText(CurrentCombatState), CurrentStamina, MaxStamina,
			bIsComboWindowOpen ? TEXT("OPEN") : TEXT("CLOSED"), ActiveCombo.Num());
	}

	return false;
}

bool UCWCombatComponent::RequestHeavyAttack()
{
	const FCWAttackData& Heavy = (CurrentWeapon && (CurrentWeapon->HeavyAttack.Montage || CurrentWeapon->HeavyAttack.AnimSequence)) ?
		CurrentWeapon->HeavyAttack : HeavyAttack;

	if (CanPerformAttack())
	{
		if (ExecuteAttack(Heavy))
		{
			CurrentComboIndex = 0;
			return true;
		}
		return false;
	}
	else if (CurrentCombatState == ECWCombatActionState::ActiveDamage || CurrentCombatState == ECWCombatActionState::Windup)
	{
		BufferedAttack = ECWAttackType::Heavy1;
		BufferTimer = MaxBufferTime;
	}
	else
	{
		UE_LOG(LogCW, Warning, TEXT("[Combat] 重击被拒绝: 状态=%s 精力=%.1f/%.1f 动画=%s"),
			CombatStateToText(CurrentCombatState), CurrentStamina, MaxStamina,
			(Heavy.Montage || Heavy.AnimSequence) ? TEXT("已配置") : TEXT("缺失"));
	}
	return false;
}

bool UCWCombatComponent::RequestWeaponArt()
{
	if (!CurrentWeapon || (!CurrentWeapon->WeaponArt.Montage && !CurrentWeapon->WeaponArt.AnimSequence))
	{
		UE_LOG(LogCW, Warning,
			TEXT("[Combat] 战技被拒绝: %s"),
			!CurrentWeapon ? TEXT("当前没有装配任何武器数据资产 (CurrentWeapon = nullptr)，请在角色蓝图指定 DefaultWeapon / AvailableWeapons")
			              : TEXT("武器数据资产的 WeaponArt 蒙太奇与动画序列均为空"));
		return false;
	}

	const FCWAttackData& Art = CurrentWeapon->WeaponArt;
	if (CanPerformAttack())
	{
		if (ExecuteAttack(Art))
		{
			CurrentComboIndex = 0;
			return true;
		}
		return false;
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
	if (NewWeapon->HeavyAttack.Montage || NewWeapon->HeavyAttack.AnimSequence)
	{
		HeavyAttack = NewWeapon->HeavyAttack;
	}
	if (NewWeapon->DodgeAttack.Montage || NewWeapon->DodgeAttack.AnimSequence)
	{
		DodgeAttack = NewWeapon->DodgeAttack;
	}
	if (NewWeapon->RiposteAttack.Montage || NewWeapon->RiposteAttack.AnimSequence)
	{
		RiposteAttack = NewWeapon->RiposteAttack;
	}
	if (NewWeapon->BlockAnimSequence)
	{
		BlockAnimSequence = NewWeapon->BlockAnimSequence;
	}
	if (NewWeapon->ParryAnimSequence)
	{
		ParryAnimSequence = NewWeapon->ParryAnimSequence;
	}

	// 切换武器时打断旧武器待战姿态，以便新武器待战姿态顺利接管
	if (ActiveIdleMontage)
	{
		if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
		{
			if (UAnimInstance* AnimInst = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr)
			{
				AnimInst->Montage_Stop(0.15f, ActiveIdleMontage);
			}
		}
		ActiveIdleMontage = nullptr;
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

			// 格挡防御姿态：支持蒙太奇与动画序列动态循环播放，松开右键即刻收招（绝不调用 Montage_Pause 导致全身定格与滑步）
			if (BlockMontage)
			{
				if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
				{
					Char->PlayAnimMontage(BlockMontage, 1.0f, BlockSectionName);
				}
			}
			else if (BlockAnimSequence)
			{
				if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
				{
					if (UAnimInstance* AnimInst = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr)
					{
						ActiveBlockMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(
							BlockAnimSequence,
							FName(TEXT("DefaultSlot")),
							0.15f, 0.15f, 1.0f,
							0 // 0 = 循环播放保持防御姿态
						);
					}
				}
			}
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

	// 可选招架动画：若有蒙太奇则播放蒙太奇，若有招架序列则动态播放，否则仅使用时间窗口
	if (ParryMontage)
	{
		if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
		{
			Char->PlayAnimMontage(ParryMontage, ParryPlayRate, ParrySectionName);
			if (UAnimInstance* AnimInst = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr)
			{
				if (!ParrySectionName.IsNone())
				{
					AnimInst->Montage_SetNextSection(ParrySectionName, NAME_None, ParryMontage);
				}
			}
		}
	}
	else if (ParryAnimSequence)
	{
		if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
		{
			if (UAnimInstance* AnimInst = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr)
			{
				AnimInst->PlaySlotAnimationAsDynamicMontage(
					ParryAnimSequence,
					FName(TEXT("DefaultSlot")),
					0.08f, 0.12f, ParryPlayRate
				);
			}
		}
	}

	// 弹反有效窗口与架势收招均为限时，避免 Parrying 状态永久锁死
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ParryWindowTimerHandle);
		World->GetTimerManager().SetTimer(ParryWindowTimerHandle, [this]()
		{
			bIsParryWindowOpen = false;
		}, FMath::Max(0.05f, ParryWindowDuration), false);

		World->GetTimerManager().ClearTimer(ParryRecoveryTimerHandle);
		World->GetTimerManager().SetTimer(ParryRecoveryTimerHandle, this, &UCWCombatComponent::RecoverFromParry, FMath::Max(ParryWindowDuration, ParryRecoveryTime), false);
	}
	return true;
}

bool UCWCombatComponent::RequestRiposte(AActor* Target)
{
	if (!Target || CurrentCombatState != ECWCombatActionState::Idle)
	{
		return false;
	}

	// 目标必须处于破防状态，且位于近身处决距离内
	UCWCombatComponent* TargetCombat = Target->FindComponentByClass<UCWCombatComponent>();
	if (!TargetCombat || TargetCombat->CurrentCombatState != ECWCombatActionState::PoiseBroken)
	{
		return false;
	}

	AActor* OwnerActor = GetOwner();
	if (OwnerActor && FVector::Dist2D(OwnerActor->GetActorLocation(), Target->GetActorLocation()) > 350.0f)
	{
		return false;
	}

	ConsumeStamina(RiposteAttack.StaminaCost);
	SetCombatState(ECWCombatActionState::Executing);
	TargetCombat->SetCombatState(ECWCombatActionState::Executing);
	RiposteTarget = Target;

	// 处决直接结算：假命中没有 Actor 句柄，不能复用扫掠判定
	CommitDamage(Target, OwnerActor, RiposteAttack.BaseDamage, RiposteAttack.PoiseDamage);
	TriggerHitStop(0.12f, 0.05f);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RiposteRecoveryTimerHandle);
		World->GetTimerManager().SetTimer(RiposteRecoveryTimerHandle, this, &UCWCombatComponent::RecoverFromRiposte, RiposteRecoveryTime, false);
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
	else if (BufferedAttack == ECWAttackType::WeaponArt)
	{
		BufferedAttack = ECWAttackType::None;
		BufferTimer = 0.0f;
		RequestWeaponArt();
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

	// 本次攻击结束：清空蒙太奇进度追踪，避免进度判定读取到已停止播放的旧蒙太奇
	ActiveAttackMontage = nullptr;
	ActiveSectionStartTime = 0.0f;
	ActiveSectionLength = 0.0f;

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
	else if (BufferedAttack == ECWAttackType::WeaponArt)
	{
		BufferedAttack = ECWAttackType::None;
		BufferTimer = 0.0f;
		RequestWeaponArt();
	}
}

bool UCWCombatComponent::ExecuteAttack(const FCWAttackData& AttackData)
{
	// 刷新战斗戒备姿态
	RefreshCombatStance(5.0f);

	// 精力不足直接拒绝出招，杜绝“零消耗挥空”与数值失效
	if (!ConsumeStamina(AttackData.StaminaCost))
	{
		return false;
	}

	// 双手重型武器框架强化：双手持握具有高削韧加成与重击/战技天然霸体
	FCWAttackData EffectiveAttack = AttackData;
	if (CurrentWeapon && CurrentWeapon->IsTwoHanded())
	{
		EffectiveAttack.PoiseDamage *= CurrentWeapon->TwoHandedPoiseDamageMultiplier;
		if (EffectiveAttack.AttackType == ECWAttackType::HeavyCharged ||
			EffectiveAttack.AttackType == ECWAttackType::Heavy1 ||
			EffectiveAttack.AttackType == ECWAttackType::WeaponArt)
		{
			EffectiveAttack.bHasHyperArmor = true;
		}
	}

	bIsHyperArmorActive = EffectiveAttack.bHasHyperArmor;
	SetCombatState(ECWCombatActionState::Windup);
	PendingAttackData = EffectiveAttack;
	bIsComboWindowOpen = false;

	UE_LOG(LogCW, Log, TEXT("[Combat] 出招 [%s] 动画=%s 精力=%.1f 当前武器=%s (双手模式=%s 削韧=%.1f)"),
		*EffectiveAttack.AttackName.ToString(),
		EffectiveAttack.Montage ? *EffectiveAttack.Montage->GetName() : TEXT("NONE"),
		CurrentStamina,
		CurrentWeapon ? *CurrentWeapon->GetName() : TEXT("NONE"),
		(CurrentWeapon && CurrentWeapon->IsTwoHanded()) ? TEXT("TRUE") : TEXT("FALSE"),
		EffectiveAttack.PoiseDamage);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CombatActionEndTimerHandle);
		World->GetTimerManager().ClearTimer(ComboWindowTimerHandle);
		World->GetTimerManager().ClearTimer(FallbackHitTimerHandle);
		World->GetTimerManager().ClearTimer(FallbackRecoveryTimerHandle);
	}

	float MontageLength = 0.5f;
	bool bNeedsNativeFallback = true;

	// 有效攻速 = 招式数据自带倍率 × 全局手感倍率
	// 官方 Manny 徒手单段动作为 1.0s、终结技 1.67s，若按 1.0 倍播放，三段连招长达 3.6s，手感必然拖沓
	const float AttackRate = FMath::Clamp(AttackData.AttackSpeedMultiplier * FMath::Max(GlobalAttackSpeedScale, 0.1f), 0.1f, 4.0f);

	// 重置换算：记录本次攻击所用的蒙太奇与分段，供连招取消窗口 (ComboCancelRatio) 判定
	ActiveAttackMontage = AttackData.Montage;
	ActiveAttackSectionName = AttackData.MontageSectionName;
	ActiveSectionStartTime = 0.0f;
	ActiveSectionLength = 0.0f;

	if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
	{
		// 1. 刹住角色位移惯性，杜绝攻击出招时在地面溜冰漂移
		if (UCharacterMovementComponent* MoveComp = Char->GetCharacterMovement())
		{
			MoveComp->Velocity = FVector::ZeroVector;
		}

		// 2. 若有锁定目标，出招瞬间将角色朝向一次性对齐目标（之后由蒙太奇根运动接管）
		if (UCWTargetingComponent* TargetComp = Char->FindComponentByClass<UCWTargetingComponent>())
		{
			if (TargetComp->IsLockedOn())
			{
				if (AActor* LockedTarget = TargetComp->GetLockedTarget())
				{
					FVector ToTarget = (LockedTarget->GetActorLocation() - Char->GetActorLocation()).GetSafeNormal2D();
					if (!ToTarget.IsNearlyZero())
					{
						Char->SetActorRotation(FRotator(0.f, ToTarget.Rotation().Yaw, 0.f));
					}
				}
			}
		}

		UAnimInstance* AnimInst = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr;

		// 出招时平滑打断旧的武器待战动作，避免待战动画干扰出招姿态
		if (ActiveIdleMontage && AnimInst && AnimInst->Montage_IsPlaying(ActiveIdleMontage))
		{
			AnimInst->Montage_Stop(0.15f, ActiveIdleMontage);
			ActiveIdleMontage = nullptr;
		}

		if (AttackData.Montage)
		{
			bNeedsNativeFallback = !HasWeaponTraceNotify(AttackData.Montage);

			// 精确获取当前分段的时长与起始时间（若指定了 SectionName），杜绝以整段蒙太奇总长计算定时器
			float SectionLength = AttackData.Montage->GetPlayLength();
			float SectionStart = 0.0f;
			if (!AttackData.MontageSectionName.IsNone())
			{
				const int32 SecIdx = AttackData.Montage->GetSectionIndex(AttackData.MontageSectionName);
				if (SecIdx != INDEX_NONE)
				{
					float SectionEnd = 0.0f;
					AttackData.Montage->GetSectionStartAndEndTime(SecIdx, SectionStart, SectionEnd);
					SectionLength = AttackData.Montage->GetSectionLength(SecIdx);
				}
			}
			ActiveSectionStartTime = SectionStart;
			ActiveSectionLength = SectionLength;

			bool bJumped = false;
			if (AnimInst && AnimInst->Montage_IsPlaying(AttackData.Montage) && !AttackData.MontageSectionName.IsNone())
			{
				AnimInst->Montage_JumpToSection(AttackData.MontageSectionName, AttackData.Montage);
				AnimInst->Montage_SetNextSection(AttackData.MontageSectionName, NAME_None, AttackData.Montage);
				bJumped = true;
			}

			if (!bJumped)
			{
				const float PlayedDuration = Char->PlayAnimMontage(AttackData.Montage, AttackRate, AttackData.MontageSectionName);
				if (PlayedDuration > 0.0f && AnimInst && !AttackData.MontageSectionName.IsNone())
				{
					AnimInst->Montage_SetNextSection(AttackData.MontageSectionName, NAME_None, AttackData.Montage);
				}
			}

			MontageLength = SectionLength;
		}
		else if (AttackData.AnimSequence)
		{
			bNeedsNativeFallback = !HasWeaponTraceNotify(AttackData.AnimSequence);

			if (AnimInst)
			{
				// 攻击连携平滑融合：0.18s 既能快速衔接，又能避免姿态硬切造成的视觉跳变
				UAnimMontage* DynMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(
					AttackData.AnimSequence,
					FName(TEXT("DefaultSlot")),
					0.18f, 0.20f,
					AttackRate
				);
				if (DynMontage)
				{
					MontageLength = DynMontage->GetPlayLength();
					ActiveAttackMontage = DynMontage;
					ActiveSectionStartTime = 0.0f;
					ActiveSectionLength = MontageLength;
				}
			}
		}
	}

	if (MontageLength <= 0.0f)
	{
		MontageLength = 0.55f;
	}

	// 招式缺少任何动画资产时给出显式告警：避免"状态机照常走完、角色却毫无动作"的静默失效
	if (!AttackData.Montage && !AttackData.AnimSequence)
	{
		UE_LOG(LogCW, Error,
			TEXT("[Combat] 招式 [%s] 未配置蒙太奇/动画序列，本次出招没有任何动作表现！请检查 CombatComponent 的默认武器 (DefaultWeapon) 或角色蓝图 AvailableWeapons。"),
			*AttackData.AttackName.ToString());
	}

	const float ActualDuration = MontageLength / AttackRate;

	// 判断当前招式是否为连招终结技（如第3段飞踢、重击或战技）
	const bool bIsFinisher = (AttackData.AttackType == ECWAttackType::Light3 ||
	                          AttackData.AttackType == ECWAttackType::Heavy1 ||
	                          AttackData.AttackType == ECWAttackType::WeaponArt);

	if (UWorld* World = GetWorld())
	{
		// 连招窗口：普通段落在招式穿透命中后的后摇阶段（ComboCancelRatio ~ 0.70f）开启，避免前摇未完被切入
		const float WindowRatio = bIsFinisher ? 0.88f : FMath::Clamp(ComboCancelRatio, 0.65f, 0.85f);
		World->GetTimerManager().SetTimer(ComboWindowTimerHandle, this, &UCWCombatComponent::OpenComboWindow, ActualDuration * WindowRatio, false);

		World->GetTimerManager().SetTimer(CombatActionEndTimerHandle, this, &UCWCombatComponent::EndCurrentCombatAction, ActualDuration, false);

		if (bNeedsNativeFallback)
		{
			// 无 CWWeaponTrace 通知时，根据招式配置的 HitWindowStartRatio 开启原生刀锋扫掠判定窗口
			const float HitRatio = FMath::Clamp(AttackData.HitWindowStartRatio, 0.05f, 0.95f);
			World->GetTimerManager().SetTimer(FallbackHitTimerHandle, this, &UCWCombatComponent::ExecuteFallbackHitWindow, ActualDuration * HitRatio, false);
		}

		// 终结飞踢的腾空补偿：动画根运动被关闭后（防止滑步），由代码在起跳帧补一次垂直冲量
		if (AttackData.AttackType == ECWAttackType::Light3 && FinisherHopVelocity > 0.0f)
		{
			FTimerHandle HopHandle;
			const float HopVelocity = FinisherHopVelocity;
			World->GetTimerManager().SetTimer(HopHandle, [this, HopVelocity]()
			{
				if (ACharacter* OwnerChar = Cast<ACharacter>(GetOwner()))
				{
					OwnerChar->LaunchCharacter(FVector(0.f, 0.f, HopVelocity), false, true);
				}
			}, ActualDuration * 0.22f, false);
		}

		// 起手前冲（默认 0 = 完全站桩，杜绝滑步；需要突进感时可在组件上把 AttackLungeSpeed 调为 200~400）
		if (AttackLungeSpeed > 0.0f)
		{
			if (ACharacter* OwnerChar = Cast<ACharacter>(GetOwner()))
			{
				OwnerChar->LaunchCharacter(OwnerChar->GetActorForwardVector() * AttackLungeSpeed + FVector(0.f, 0.f, 60.f), true, false);
			}
		}
	}

	return true;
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

				// 弹反成功后防守方立即收招，避免长时间停留在 Parrying 姿态
				VictimCombat->RecoverFromParry();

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
					// 防御精力耗尽：破防崩架势并承受全额伤害（Poise 设为 0，防止 CommitDamage 重复施加削韧）
					VictimCombat->ApplyPoiseDamage(100.0f, Attacker);
					Result.bPoiseBroken = true;
					CommitDamage(Victim, Attacker, Damage, 0.0f);
				}
				else
				{
					Result.DamageDealt = Damage * (1.0f - DamageReduction);
					// 减免后的残余伤害必须真实结算，而非免伤
					CommitDamage(Victim, Attacker, Result.DamageDealt, PoiseDamage * 0.2f);

					// 黑魂经典反制：普通轻击砍到坚实盾牌上，触发攻击方弹刀反震！
					if (!bIsHyperArmorActive && PendingAttackData.AttackType != ECWAttackType::Heavy1 && PendingAttackData.AttackType != ECWAttackType::HeavyCharged)
					{
						TriggerDeflection(SweepHit.ImpactPoint, SweepHit.ImpactNormal);
					}
				}

				TriggerHitStop(0.08f, 0.08f);
				OnPrecisionHitLanded.Broadcast(Result);
				return;
			}
		}
	}

	// 4. 命中结算：单写者生命账本 + NPC 实体生命/AI 反馈
	CommitDamage(Victim, Attacker, Result.DamageDealt, PoiseDamage);

	LastHitVictimActor = Victim;

	// 5. 局部真实卡肉顿帧反馈 (0.06s 极速微顿，紧实打击手感)
	TriggerHitStop(0.06f, 0.05f);

	// 6. 命中镜头震动冲击感 (Camera Shake)
	if (Attacker)
	{
		if (APawn* AttackerPawn = Cast<APawn>(Attacker))
		{
			if (APlayerController* PC = Cast<APlayerController>(AttackerPawn->GetController()))
			{
				static UClass* ShakeClass = StaticLoadClass(UCameraShakeBase::StaticClass(), nullptr,
					TEXT("/Game/Core/Camera/BP_CameraShake_Hit_Enemy.BP_CameraShake_Hit_Enemy_C"));
				if (ShakeClass)
				{
					PC->ClientStartCameraShake(ShakeClass, 1.0f);
				}
			}
		}
	}

	// 7. 战斗判定可视化命中反馈 (红色标记球与受创数字)
	if (IsCombatDebugVisualsEnabled() && !FParse::Param(FCommandLine::Get(), TEXT("aiwbench")))
	{
		if (UWorld* World = GetWorld())
		{
			DrawDebugSphere(World, SweepHit.ImpactPoint, 10.0f, 12, FColor::Red, false, 2.0f, 0, 2.0f);
			DrawDebugLine(World, SweepHit.ImpactPoint, SweepHit.ImpactPoint + SwingDirection * 35.0f, FColor::Red, false, 2.0f, 0, 2.5f);
			DrawDebugString(World, SweepHit.ImpactPoint + FVector(0.f, 0.f, 25.0f),
				FString::Printf(TEXT("★ 命中！伤害: %.0f | 削韧: %.0f"), Damage, PoiseDamage),
				nullptr, FColor::Red, 2.0f, true, 1.0f);
		}
	}

	// 7. 受击物理微击退冲量 (物理打击感与防穿模)
	if (Victim)
	{
		FVector KnockbackDir = SwingDirection.GetSafeNormal2D();
		if (KnockbackDir.IsNearlyZero())
		{
			KnockbackDir = (Victim->GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D();
		}
		if (ACharacter* VictimChar = Cast<ACharacter>(Victim))
		{
			VictimChar->LaunchCharacter(KnockbackDir * 240.0f + FVector(0.f, 0.f, 30.f), false, false);
		}
		else
		{
			Victim->AddActorWorldOffset(KnockbackDir * 15.0f, true);
		}
	}

	if (ICWCombatEntityInterface* AttackerEntity = Cast<ICWCombatEntityInterface>(Attacker))
	{
		AttackerEntity->OnAttackHitLanded(Result);
	}

	OnPrecisionHitLanded.Broadcast(Result);
}

void UCWCombatComponent::TriggerHitStop(float Duration, float TimeDilation)
{
	// 局部真实卡肉顿帧：仅对攻击者与受击目标施加 CustomTimeDilation，避免全局时间膨胀导致摄像机与世界时钟冻结
	AActor* Attacker = GetOwner();
	if (Attacker)
	{
		Attacker->CustomTimeDilation = TimeDilation;
	}
	if (LastHitVictimActor.IsValid())
	{
		LastHitVictimActor->CustomTimeDilation = TimeDilation;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HitStopTimerHandle);
		// 使用不受 Actor CustomTimeDilation 干扰的世界真实秒级计时
		World->GetTimerManager().SetTimer(HitStopTimerHandle, this, &UCWCombatComponent::RestoreTimeDilation, Duration, false);
	}
}

void UCWCombatComponent::RestoreTimeDilation()
{
	AActor* Attacker = GetOwner();
	if (Attacker)
	{
		Attacker->CustomTimeDilation = 1.0f;
	}
	if (LastHitVictimActor.IsValid())
	{
		LastHitVictimActor->CustomTimeDilation = 1.0f;
		LastHitVictimActor = nullptr;
	}
}

void UCWCombatComponent::TriggerDeflection(const FVector& ImpactPoint, const FVector& ImpactNormal)
{
	// 立即打断被弹刀方的出招动作与判定
	if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
	{
		if (UAnimInstance* AnimInst = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr)
		{
			AnimInst->Montage_Stop(0.15f);
			if (HitReactAnimSequence)
			{
				AnimInst->PlaySlotAnimationAsDynamicMontage(HitReactAnimSequence, FName(TEXT("DefaultSlot")), 0.05f, 0.15f, 1.25f);
			}
		}
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CombatActionEndTimerHandle);
		World->GetTimerManager().ClearTimer(ComboWindowTimerHandle);
		World->GetTimerManager().ClearTimer(FallbackHitTimerHandle);
		World->GetTimerManager().ClearTimer(FallbackRecoveryTimerHandle);
	}

	ActiveAttackMontage = nullptr;
	bIsComboWindowOpen = false;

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
		}, 0.55f, false);
	}
}

// =============================================================================
// 状态自动恢复与原生判定回退
// =============================================================================

void UCWCombatComponent::RecoverFromParry()
{
	bIsParryWindowOpen = false;
	if (CurrentCombatState == ECWCombatActionState::Parrying)
	{
		SetCombatState(ECWCombatActionState::Idle);
	}
	StopParryMontage();
}

void UCWCombatComponent::RecoverFromStagger()
{
	if (CurrentCombatState == ECWCombatActionState::Staggered)
	{
		SetCombatState(ECWCombatActionState::Idle);
	}
}

void UCWCombatComponent::RecoverFromRiposte()
{
	if (CurrentCombatState == ECWCombatActionState::Executing)
	{
		SetCombatState(ECWCombatActionState::Idle);
	}

	if (AActor* Target = RiposteTarget.Get())
	{
		if (UCWCombatComponent* TargetCombat = Target->FindComponentByClass<UCWCombatComponent>())
		{
			if (TargetCombat->CurrentCombatState == ECWCombatActionState::Executing)
			{
				TargetCombat->SetCombatState(ECWCombatActionState::Idle);
			}
		}
	}
	RiposteTarget = nullptr;
}

void UCWCombatComponent::RecoverFromActiveDamage()
{
	if (CurrentCombatState == ECWCombatActionState::ActiveDamage)
	{
		SetCombatState(ECWCombatActionState::Recovery);
	}
}

bool UCWCombatComponent::HasWeaponTraceNotify(const UAnimSequenceBase* AnimAsset) const
{
	if (!AnimAsset)
	{
		return false;
	}

	for (const FAnimNotifyEvent& Notify : AnimAsset->Notifies)
	{
		if (Notify.NotifyStateClass && Notify.NotifyStateClass->GetClass()->GetName().Contains(TEXT("CWWeaponTrace")))
		{
			return true;
		}
	}
	return false;
}

void UCWCombatComponent::ExecuteFallbackHitWindow()
{
	if (CurrentCombatState != ECWCombatActionState::Windup)
	{
		return;
	}

	SetCombatState(ECWCombatActionState::ActiveDamage);
	PerformNativeWeaponSweep(PendingAttackData.BaseDamage, PendingAttackData.PoiseDamage);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FallbackRecoveryTimerHandle);
		const float ActiveDuration = FMath::Clamp(PendingAttackData.HitWindowDuration, 0.04f, 0.40f);
		World->GetTimerManager().SetTimer(FallbackRecoveryTimerHandle, this, &UCWCombatComponent::RecoverFromActiveDamage, ActiveDuration, false);
	}
}

void UCWCombatComponent::PerformNativeWeaponSweep(float Damage, float PoiseDamage)
{
	AActor* OwnerActor = GetOwner();
	UWorld* World = GetWorld();
	if (!OwnerActor || !World)
	{
		return;
	}

	// 获取武器网格体与判定插槽（与 AnimNotifyState 使用同一契约）
	USceneComponent* WeaponComp = nullptr;
	TArray<FName> ActiveSockets;
	if (ICWCombatEntityInterface* Entity = Cast<ICWCombatEntityInterface>(OwnerActor))
	{
		WeaponComp = Entity->GetWeaponMeshComponent();
		ActiveSockets = Entity->GetWeaponTraceSockets();
	}
	if (!WeaponComp)
	{
		WeaponComp = OwnerActor->GetRootComponent();
	}
	if (!WeaponComp)
	{
		return;
	}

	ACharacter* OwnerChar = Cast<ACharacter>(OwnerActor);
	USkeletalMeshComponent* OwnerMesh = OwnerChar ? OwnerChar->GetMesh() : nullptr;

	// 招式专属自定义插槽优先覆盖 (供编辑器与数据资产自由指定特定骨骼或刀刃插槽)
	if (PendingAttackData.CustomTraceSockets.Num() > 0)
	{
		ActiveSockets = PendingAttackData.CustomTraceSockets;
	}

	// 拳刃判定：沿手部朝向向前采样真实拳风扫掠；飞踢则采样脚掌骨
	TArray<FVector> Points;
	for (const FName& SocketName : ActiveSockets)
	{
		if (WeaponComp && WeaponComp->DoesSocketExist(SocketName))
		{
			Points.Add(WeaponComp->GetSocketLocation(SocketName));
		}
		else if (OwnerMesh && OwnerMesh->DoesSocketExist(SocketName))
		{
			Points.Add(OwnerMesh->GetSocketLocation(SocketName));
		}
	}

	// 若配置了武器网格体（例如单手直剑/战斧白盒圆柱替代模型或实体武器 Mesh），沿武器刀刃插槽或主轴分布切削采样点
	FVector StrikeDirection = OwnerActor->GetActorForwardVector();

	FName BladeBaseName = FName(TEXT("Blade_Base"));
	FName BladeTipName = FName(TEXT("Blade_Tip"));
	if (CurrentWeapon)
	{
		if (!CurrentWeapon->BladeBaseSocketName.IsNone()) BladeBaseName = CurrentWeapon->BladeBaseSocketName;
		if (!CurrentWeapon->BladeTipSocketName.IsNone()) BladeTipName = CurrentWeapon->BladeTipSocketName;
	}

	if (WeaponComp && WeaponComp != OwnerMesh && WeaponComp->DoesSocketExist(BladeBaseName) && WeaponComp->DoesSocketExist(BladeTipName))
	{
		const FVector PBase = WeaponComp->GetSocketLocation(BladeBaseName);
		const FVector PTip  = WeaponComp->GetSocketLocation(BladeTipName);
		Points.Empty();
		// 沿真实刀刃插槽精准均匀采样 5 个紧密物理判定球，实现完全匹配 3D 几何体的毫米级切削
		for (int32 i = 0; i < 5; ++i)
		{
			const float Alpha = (float)i / 4.0f;
			Points.Add(FMath::Lerp(PBase, PTip, Alpha));
		}
		StrikeDirection = (PTip - PBase).GetSafeNormal();
	}
	else if (Points.Num() < 2 && WeaponComp && WeaponComp != OwnerMesh)
	{
		if (UStaticMeshComponent* StaticMeshComp = Cast<UStaticMeshComponent>(WeaponComp))
		{
			if (StaticMeshComp->GetStaticMesh())
			{
				const FTransform& WTransform = StaticMeshComp->GetComponentTransform();
				// 沿武器主轴从手部握柄到刃尖分布 5 个紧密采样点，构建密实刀刃扫掠包络面
				const FVector PBase = WTransform.TransformPosition(FVector(0.f, 0.f, -45.f));
				const FVector PMid1 = WTransform.TransformPosition(FVector(0.f, 0.f, -15.f));
				const FVector PMid2 = WTransform.TransformPosition(FVector(0.f, 0.f, 20.f));
				const FVector PTip  = WTransform.TransformPosition(FVector(0.f, 0.f, 50.f));
				const FVector PExt  = WTransform.TransformPosition(FVector(0.f, 0.f, 75.f)); // 锋刃延伸判定
				Points = { PBase, PMid1, PMid2, PTip, PExt };
				StrikeDirection = (PTip - PBase).GetSafeNormal();
			}
		}
	}

	// 徒手 / 未配置武器网格体时的兜底：以骨骼网格体真实发力锚点（右拳/左拳 hand_r/l、右脚/左脚 foot_r/l）向真实出招角度采样。
	const bool bIsKick = IsAttackKickType(PendingAttackData);

	if (Points.Num() < 2 && OwnerMesh)
	{
		const FVector Forward = OwnerActor->GetActorForwardVector();
		const FVector PelvisLoc = OwnerMesh->DoesSocketExist(FName(TEXT("pelvis")))
			? OwnerMesh->GetSocketLocation(FName(TEXT("pelvis")))
			: OwnerActor->GetActorLocation();

		if (bIsKick)
		{
			FName FootSocket = FName(TEXT("foot_r"));
			FName KneeSocket = FName(TEXT("calf_r"));
			FName BallSocket = FName(TEXT("ball_r"));

			// 动态检测左右脚伸展度（如为左腿起踢则自适应选用左腿骨骼）
			if (OwnerMesh->DoesSocketExist(FName(TEXT("foot_l"))))
			{
				const float DotR = FVector::DotProduct(OwnerMesh->GetSocketLocation(FName(TEXT("foot_r"))) - PelvisLoc, Forward);
				const float DotL = FVector::DotProduct(OwnerMesh->GetSocketLocation(FName(TEXT("foot_l"))) - PelvisLoc, Forward);
				if (DotL > DotR + 15.0f)
				{
					FootSocket = FName(TEXT("foot_l"));
					KneeSocket = FName(TEXT("calf_l"));
					BallSocket = FName(TEXT("ball_l"));
				}
			}

			if (OwnerMesh->DoesSocketExist(FootSocket))
			{
				const FVector FootLoc = OwnerMesh->GetSocketLocation(FootSocket);
				FVector LegDir = Forward;
				if (OwnerMesh->DoesSocketExist(KneeSocket))
				{
					const FVector KneeLoc = OwnerMesh->GetSocketLocation(KneeSocket);
					const FVector CalfDir = (FootLoc - KneeLoc).GetSafeNormal();
					if (!CalfDir.IsNearlyZero())
					{
						LegDir = CalfDir;
					}
				}

				if (OwnerMesh->DoesSocketExist(BallSocket))
				{
					const FVector BallLoc = OwnerMesh->GetSocketLocation(BallSocket);
					FVector ToeDir = (BallLoc - FootLoc).GetSafeNormal();
					if (ToeDir.IsNearlyZero())
					{
						ToeDir = LegDir;
					}
					// 沿真实踢击骨骼朝向：脚踝 -> 脚掌/脚背 -> 踢击杀伤延展面 (+32cm)
					Points = { FootLoc, BallLoc, BallLoc + ToeDir * 32.0f };
					StrikeDirection = ToeDir;
				}
				else
				{
					Points = { FootLoc, FootLoc + LegDir * 25.0f, FootLoc + LegDir * 55.0f };
					StrikeDirection = LegDir;
				}
			}
		}
		else
		{
			// 徒手拳击判定：检测左右手真实伸展度，并沿小臂->拳峰的真实出拳角度分布采样点
			FName HandSocket = FName(TEXT("hand_r"));
			FName ElbowSocket = FName(TEXT("lowerarm_r"));

			if (OwnerMesh->DoesSocketExist(FName(TEXT("hand_r_socket"))))
			{
				HandSocket = FName(TEXT("hand_r_socket"));
			}

			if (OwnerMesh->DoesSocketExist(FName(TEXT("hand_l"))))
			{
				const FVector HandRLoc = OwnerMesh->GetSocketLocation(HandSocket);
				const FVector HandLLoc = OwnerMesh->GetSocketLocation(FName(TEXT("hand_l")));
				const float DotR = FVector::DotProduct(HandRLoc - PelvisLoc, Forward);
				const float DotL = FVector::DotProduct(HandLLoc - PelvisLoc, Forward);
				if (DotL > DotR + 15.0f)
				{
					HandSocket = FName(TEXT("hand_l"));
					ElbowSocket = FName(TEXT("lowerarm_l"));
				}
			}

			if (OwnerMesh->DoesSocketExist(HandSocket))
			{
				const FVector FistLoc = OwnerMesh->GetSocketLocation(HandSocket);
				FVector PunchDir = Forward;
				if (OwnerMesh->DoesSocketExist(ElbowSocket))
				{
					const FVector ElbowLoc = OwnerMesh->GetSocketLocation(ElbowSocket);
					const FVector ForearmDir = (FistLoc - ElbowLoc).GetSafeNormal();
					if (!ForearmDir.IsNearlyZero())
					{
						PunchDir = ForearmDir;
					}
				}

				// 采样点严格依附于真实骨骼姿态的斜向/前伸出拳矢量：
				// 0: 手腕/掌心, 1: 拳峰外缘 (+24cm), 2: 拳击震波杀伤面 (+50cm)
				Points = { FistLoc, FistLoc + PunchDir * 24.0f, FistLoc + PunchDir * 50.0f };
				StrikeDirection = PunchDir;
			}
		}

		// 最后一层兜底：仍无有效骨骼锚点时，退用武器代理组件自身位置与朝向
		if (Points.Num() < 2)
		{
			const FVector Base = WeaponComp->GetComponentLocation();
			const FVector Fwd = WeaponComp->GetForwardVector();
			Points = { Base, Base + Fwd * 25.0f, Base + Fwd * 55.0f };
			StrikeDirection = Fwd;
		}
	}

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(CWNativeWeaponSweep), true, OwnerActor);
	QueryParams.AddIgnoredActor(OwnerActor);

	TSet<AActor*> HitActors;
	const FVector SwingDirection = StrikeDirection;

	auto TraceSegment = [&](const FVector& Start, const FVector& End)
	{
		TArray<FHitResult> Hits;
		World->SweepMultiByChannel(
			Hits,
			Start,
			End,
			FQuat::Identity,
			ECC_Pawn,
			FCollisionShape::MakeSphere(14.0f),
			QueryParams
		);

		for (const FHitResult& Hit : Hits)
		{
			AActor* Victim = Hit.GetActor();
			if (!Victim || Victim == OwnerActor || HitActors.Contains(Victim))
			{
				continue;
			}

			// 精准物理判定校验：过滤胶囊体外缘的大范围空砍假命中，确保必须真正触达角色躯干骨骼 (<= 60cm)
			if (ACharacter* VictimChar = Cast<ACharacter>(Victim))
			{
				USkeletalMeshComponent* VictimMesh = VictimChar->GetMesh();
				FVector CoreLoc = (VictimMesh && VictimMesh->DoesSocketExist(FName(TEXT("spine_03"))))
					? VictimMesh->GetSocketLocation(FName(TEXT("spine_03")))
					: VictimChar->GetActorLocation();
				const float MaxDist = IsAttackKickType(PendingAttackData) ? 110.0f : 75.0f;
				if (FVector::Dist2D(Hit.ImpactPoint, CoreLoc) > MaxDist)
				{
					continue;
				}
			}

			HitActors.Add(Victim);
			ProcessPrecisionHit(Hit, SwingDirection, Damage, PoiseDamage);
		}
	};

	// 1. 三段刀身位置的点扫掠
	for (const FVector& Point : Points)
	{
		TraceSegment(Point, Point);
	}

	// 2. 相邻锚点之间的连线扫掠，防止极薄刀锋在采样间隙穿透
	for (int32 i = 0; i < Points.Num() - 1; ++i)
	{
		TraceSegment(Points[i], Points[i + 1]);
	}

	// 3. 绘制判定扫掠轨迹与采样点（留存 1.5s 便于肉眼观察判定扇区与轨迹）
	const bool bDebugVisuals = IsCombatDebugVisualsEnabled() &&
		!FParse::Param(FCommandLine::Get(), TEXT("aiwbench"));
	if (bDebugVisuals)
	{
		for (const FVector& Pt : Points)
		{
			DrawDebugSphere(World, Pt, 7.0f, 10, FColor::Cyan, false, 1.5f, 0, 1.5f);
		}
		for (int32 i = 0; i < Points.Num() - 1; ++i)
		{
			DrawDebugLine(World, Points[i], Points[i + 1], FColor::Cyan, false, 1.5f, 0, 2.2f);

			// 绘制相邻采样点之间的扫掠碰撞胶囊线框，立体呈现层叠扫掠包络
			const FVector Segment = Points[i + 1] - Points[i];
			const float SegLen = Segment.Size();
			if (SegLen > 1.0f)
			{
				const FVector Center = (Points[i] + Points[i + 1]) * 0.5f;
				const FQuat CapsuleRot = FRotationMatrix::MakeFromZ(Segment.GetSafeNormal()).ToQuat();
				DrawDebugCapsule(World, Center, SegLen * 0.5f + 7.0f, 7.0f, CapsuleRot, FColor(0, 240, 255, 140), false, 1.5f, 0, 0.9f);
			}
		}
	}
}

void UCWCombatComponent::StopBlockMontage()
{
	if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
	{
		if (UAnimInstance* AnimInst = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr)
		{
			if (ActiveBlockMontage)
			{
				AnimInst->Montage_Stop(0.15f, ActiveBlockMontage);
				ActiveBlockMontage = nullptr;
			}
			if (BlockMontage)
			{
				AnimInst->Montage_Stop(0.15f, BlockMontage);
			}
			AnimInst->StopSlotAnimation(0.15f, FName(TEXT("DefaultSlot")));
		}
	}
}

void UCWCombatComponent::StopParryMontage()
{
	if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
	{
		if (UAnimInstance* AnimInst = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr)
		{
			if (ParryMontage)
			{
				AnimInst->Montage_Stop(0.12f, ParryMontage);
			}
			else if (ParryAnimSequence)
			{
				AnimInst->StopSlotAnimation(0.12f, FName(TEXT("DefaultSlot")));
			}
		}
	}
}

void UCWCombatComponent::CommitDamage(AActor* Victim, AActor* Attacker, float Damage, float PoiseDamage)
{
	if (!Victim || Damage <= 0.0f)
	{
		return;
	}

	// 权威实体 ID 映射：玩家固定为 Player，NPC 使用稳定 NPCID（而非瞬态 ActorName）
	FName AttackerID = Attacker ? Attacker->GetFName() : NAME_None;
	if (Cast<ACWCharacter>(Attacker))
	{
		AttackerID = FName(TEXT("Player"));
	}
	else if (ACWNPCCharacter* AttackerNPC = Cast<ACWNPCCharacter>(Attacker))
	{
		AttackerID = AttackerNPC->NPCID;
	}

	FName VictimID = Victim->GetFName();
	if (ACWNPCCharacter* VictimNPC = Cast<ACWNPCCharacter>(Victim))
	{
		VictimID = VictimNPC->NPCID;
	}

	// 实体层受创与单写者权威收敛：
	// 对玩家与 NPC，由 ReceiveDamage 优先执行 I-Frame / 格挡 / 弹反减免判定后统一写入 WorldSimulation，
	// 防止未减伤前污染权威血量账本或发生双重扣血。
	if (ACWNPCCharacter* VictimNPC = Cast<ACWNPCCharacter>(Victim))
	{
		VictimNPC->ReceiveDamage(Damage, Attacker, PoiseDamage);
	}
	else if (ACWCharacter* VictimPlayer = Cast<ACWCharacter>(Victim))
	{
		VictimPlayer->ReceiveDamage(Damage, Attacker, PoiseDamage);
	}
	else
	{
		if (UWorld* World = GetWorld())
		{
			if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
			{
				if (GM->WorldSimulation)
				{
					bool bKilled = false;
					GM->WorldSimulation->ApplyDamage(
						AttackerID,
						VictimID,
						Damage,
						FGameplayTag::RequestGameplayTag(FName(TEXT("DamageType.Physical.Melee")), false),
						bKilled
					);
				}
			}
		}

		if (UCWCombatComponent* VictimCombat = Victim->FindComponentByClass<UCWCombatComponent>())
		{
			VictimCombat->ApplyPoiseDamage(PoiseDamage, Attacker);
		}
	}
}

void UCWCombatComponent::RefreshCombatStance(float Duration)
{
	bIsInCombatStance = true;
	CombatStanceTimer = FMath::Max(CombatStanceTimer, Duration);
}

void UCWCombatComponent::ExitCombatStance()
{
	bIsInCombatStance = false;
	CombatStanceTimer = 0.0f;
}

void UCWCombatComponent::UpdateWeaponIdleAnimation(float DeltaTime)
{
	ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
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
			if (ActiveIdleMontage)
			{
				if (AnimInst->Montage_IsPlaying(ActiveIdleMontage))
				{
					AnimInst->Montage_Stop(0.20f, ActiveIdleMontage);
				}
				ActiveIdleMontage = nullptr;
			}
			return;
		}
	}

	// 2. 判定是否处于战斗激活状态
	ACWNPCCharacter* NPCChar = Cast<ACWNPCCharacter>(OwnerChar);
	const bool bNPCCombat = NPCChar ? NPCChar->IsCombatActive() : false;
	const bool bInActiveCombat = bIsInCombatStance || bNPCCombat;

	UAnimSequenceBase* TargetIdleSeq = nullptr;

	if (bInActiveCombat)
	{
		// 处于战斗中：优先播放当前武器的战斗待战姿态（如持剑架势、双手巨剑蓄势、或徒手格斗架势 MM_Fighting_Idle）
		TargetIdleSeq = (CurrentWeapon && CurrentWeapon->IdleAnimSequence) ? CurrentWeapon->IdleAnimSequence.Get() : nullptr;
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
	const bool bCanPlayIdle = (CurrentCombatState == ECWCombatActionState::Idle) && bIsStationary && (TargetIdleSeq != nullptr);

	if (bCanPlayIdle)
	{
		// 出招或受创中禁止待战姿态打断
		const bool bIsAttackOrOtherPlaying = (ActiveAttackMontage.IsValid() && AnimInst->Montage_IsPlaying(ActiveAttackMontage.Get())) ||
			(CurrentCombatState != ECWCombatActionState::Idle);

		if (!bIsAttackOrOtherPlaying)
		{
			// 如果当前未在播放待机蒙太奇，或者目标待机序列已发生变化（如从哨兵站姿切入战斗姿态），则平滑切换
			const bool bNeedsNewMontage = !ActiveIdleMontage || 
				!AnimInst->Montage_IsPlaying(ActiveIdleMontage) ||
				(CurrentPlayingIdleSeq != TargetIdleSeq);

			if (bNeedsNewMontage)
			{
				if (ActiveIdleMontage && AnimInst->Montage_IsPlaying(ActiveIdleMontage))
				{
					AnimInst->Montage_Stop(0.20f, ActiveIdleMontage);
				}

				ActiveIdleMontage = AnimInst->PlaySlotAnimationAsDynamicMontage(
					TargetIdleSeq,
					FName(TEXT("DefaultSlot")),
					0.35f, 0.25f, 1.0f,
					1
				);
				CurrentPlayingIdleSeq = TargetIdleSeq;

				if (ActiveIdleMontage && ActiveIdleMontage->CompositeSections.Num() > 0)
				{
					// 循环自连，实现无缝待战/站岗呼吸循环
					ActiveIdleMontage->CompositeSections[0].NextSectionName = ActiveIdleMontage->CompositeSections[0].SectionName;
				}
			}
		}
	}
	else
	{
		// 跑动、受创、出招或脱离战斗时平滑停止待战姿态蒙太奇，归还基础移动控制权与自然 MM_Idle
		if (ActiveIdleMontage)
		{
			if (AnimInst->Montage_IsPlaying(ActiveIdleMontage))
			{
				AnimInst->Montage_Stop(0.30f, ActiveIdleMontage);
			}
			ActiveIdleMontage = nullptr;
			CurrentPlayingIdleSeq = nullptr;
		}
	}
}

#if WITH_EDITOR
static bool BypassControlRigInAnimBP(const TCHAR* Path, TArray<UPackage*>& OutPackagesToSave)
{
	UAnimBlueprint* AnimBP = Cast<UAnimBlueprint>(StaticLoadObject(UAnimBlueprint::StaticClass(), nullptr, Path));
	if (!AnimBP)
	{
		UE_LOG(LogCW, Error, TEXT("[Animation] Failed to load AnimBlueprint: %s"), Path);
		return false;
	}

	bool bModified = false;
	TArray<UEdGraph*> Graphs;
	AnimBP->GetAllGraphs(Graphs);

	for (UEdGraph* Graph : Graphs)
	{
		TArray<UEdGraphNode*> NodesToRemove;
		for (UEdGraphNode* Node : Graph->Nodes)
		{
			if (!Node) continue;
			
			// Detect ControlRig node
			if (Node->GetClass()->GetName().Contains(TEXT("ControlRig")))
			{
				UE_LOG(LogCW, Warning, TEXT("[Animation] Found ControlRig Node '%s' in Graph '%s' of %s"),
					*Node->GetName(), *Graph->GetName(), Path);

				UEdGraphPin* PoseInputPin = nullptr;
				UEdGraphPin* PoseOutputPin = nullptr;

				for (UEdGraphPin* Pin : Node->Pins)
				{
					if (!Pin) continue;
					if (Pin->Direction == EGPD_Input && (Pin->PinName == FName(TEXT("SourcePose")) || Pin->PinName == FName(TEXT("ComponentPose")) || Pin->PinName == FName(TEXT("Pose"))))
					{
						PoseInputPin = Pin;
					}
					else if (Pin->Direction == EGPD_Output && (Pin->PinName == FName(TEXT("Pose")) || Pin->PinName == FName(TEXT("ComponentPose"))))
					{
						PoseOutputPin = Pin;
					}
				}

				if (!PoseInputPin || !PoseOutputPin)
				{
					for (UEdGraphPin* Pin : Node->Pins)
					{
						if (!Pin) continue;
						if (Pin->Direction == EGPD_Input && !PoseInputPin && Pin->PinType.PinCategory == TEXT("struct"))
						{
							PoseInputPin = Pin;
						}
						else if (Pin->Direction == EGPD_Output && !PoseOutputPin && Pin->PinType.PinCategory == TEXT("struct"))
						{
							PoseOutputPin = Pin;
						}
					}
				}

				if (PoseInputPin && PoseOutputPin)
				{
					UE_LOG(LogCW, Warning, TEXT("[Animation] PoseInputPin: %s (Linked: %d), PoseOutputPin: %s (Linked: %d)"),
						*PoseInputPin->PinName.ToString(), PoseInputPin->LinkedTo.Num(),
						*PoseOutputPin->PinName.ToString(), PoseOutputPin->LinkedTo.Num());

					if (PoseInputPin->LinkedTo.Num() > 0 && PoseOutputPin->LinkedTo.Num() > 0)
					{
						UEdGraphPin* UpstreamPin = PoseInputPin->LinkedTo[0];
						TArray<UEdGraphPin*> DownstreamPins = PoseOutputPin->LinkedTo;

						UE_LOG(LogCW, Warning, TEXT("[Animation] Bypassing ControlRig: Linking Upstream [%s:%s] directly to Downstream [%s:%s]"),
							*UpstreamPin->GetOwningNode()->GetName(), *UpstreamPin->PinName.ToString(),
							*DownstreamPins[0]->GetOwningNode()->GetName(), *DownstreamPins[0]->PinName.ToString());

						Node->BreakAllNodeLinks();

						for (UEdGraphPin* DownstreamPin : DownstreamPins)
						{
							UpstreamPin->MakeLinkTo(DownstreamPin);
						}

						NodesToRemove.Add(Node);
						bModified = true;
					}
				}
			}
		}

		for (UEdGraphNode* NodeToRemove : NodesToRemove)
		{
			Graph->RemoveNode(NodeToRemove);
		}
	}

	if (bModified)
	{
		FBlueprintEditorUtils::MarkBlueprintAsModified(AnimBP);
		FKismetEditorUtilities::CompileBlueprint(AnimBP);
		AnimBP->MarkPackageDirty();
		OutPackagesToSave.Add(AnimBP->GetPackage());
		UE_LOG(LogCW, Warning, TEXT("[Animation] Successfully bypassed ControlRig and recompiled %s"), Path);
	}

	return bModified;
}

bool UCWCombatComponent::FixupLocomotionBlendSpaces()
{
	UE_LOG(LogCW, Warning, TEXT("=================================================="));
	UE_LOG(LogCW, Warning, TEXT("[Animation] Starting FixupLocomotionBlendSpaces..."));
	UE_LOG(LogCW, Warning, TEXT("=================================================="));

	TArray<UPackage*> PackagesToSave;

	auto LoadAnim = [](const TCHAR* Path) -> UAnimSequence*
	{
		UAnimSequence* Anim = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, Path));
		if (!Anim)
		{
			UE_LOG(LogCW, Error, TEXT("[Animation] Failed to load AnimSequence: %s"), Path);
		}
		return Anim;
	};

	auto LoadBS = [](const TCHAR* Path) -> UBlendSpace*
	{
		UBlendSpace* BS = Cast<UBlendSpace>(StaticLoadObject(UBlendSpace::StaticClass(), nullptr, Path));
		if (!BS)
		{
			UE_LOG(LogCW, Error, TEXT("[Animation] Failed to load BlendSpace: %s"), Path);
		}
		return BS;
	};

	// 1. Sword Locomotion
	UAnimSequence* SwordIdle = LoadAnim(TEXT("/Game/Combat/Animations/Sword/MM_Sword_And_Shield_Idle_4.MM_Sword_And_Shield_Idle_4"));
	UAnimSequence* SwordWalk = LoadAnim(TEXT("/Game/Combat/Animations/Sword/MM_Sword_And_Shield_Walk.MM_Sword_And_Shield_Walk"));
	UAnimSequence* SwordRun  = LoadAnim(TEXT("/Game/Combat/Animations/Sword/MM_Sword_And_Shield_Run.MM_Sword_And_Shield_Run"));
	UBlendSpace* BSSword     = LoadBS(TEXT("/Game/Combat/Animations/Sword/BS_Sword_Locomotion.BS_Sword_Locomotion"));

	if (BSSword && SwordIdle && SwordWalk && SwordRun)
	{
		const int32 NumSamples = BSSword->GetNumberOfBlendSamples();
		for (int32 i = 0; i < NumSamples; ++i)
		{
			const float Speed = BSSword->GetBlendSample(i).SampleValue.Y;
			if (FMath::IsNearlyZero(Speed, 10.0f))
			{
				BSSword->ReplaceSampleAnimation(i, SwordIdle);
			}
			else if (Speed < 450.0f)
			{
				BSSword->ReplaceSampleAnimation(i, SwordWalk);
			}
			else
			{
				BSSword->ReplaceSampleAnimation(i, SwordRun);
			}
		}
		BSSword->ValidateSampleData();
		BSSword->ResampleData();
		BSSword->MarkPackageDirty();
		PackagesToSave.Add(BSSword->GetPackage());
		UE_LOG(LogCW, Warning, TEXT("[Animation] BS_Sword_Locomotion updated with %d samples."), NumSamples);
	}

	// 2. GreatSword Locomotion
	UAnimSequence* GSIdle = LoadAnim(TEXT("/Game/Combat/Animations/GreatSword/MM_Great_Sword_Idle.MM_Great_Sword_Idle"));
	UAnimSequence* GSWalk = LoadAnim(TEXT("/Game/Combat/Animations/GreatSword/MM_Great_Sword_Walk.MM_Great_Sword_Walk"));
	UAnimSequence* GSRun  = LoadAnim(TEXT("/Game/Combat/Animations/GreatSword/MM_Great_Sword_Run.MM_Great_Sword_Run"));
	UBlendSpace* BSGS     = LoadBS(TEXT("/Game/Combat/Animations/GreatSword/BS_GreatSword_Locomotion.BS_GreatSword_Locomotion"));

	if (BSGS && GSIdle && GSWalk && GSRun)
	{
		const int32 NumSamples = BSGS->GetNumberOfBlendSamples();
		for (int32 i = 0; i < NumSamples; ++i)
		{
			const float Speed = BSGS->GetBlendSample(i).SampleValue.Y;
			if (FMath::IsNearlyZero(Speed, 10.0f))
			{
				BSGS->ReplaceSampleAnimation(i, GSIdle);
			}
			else if (Speed < 450.0f)
			{
				BSGS->ReplaceSampleAnimation(i, GSWalk);
			}
			else
			{
				BSGS->ReplaceSampleAnimation(i, GSRun);
			}
		}
		BSGS->ValidateSampleData();
		BSGS->ResampleData();
		BSGS->MarkPackageDirty();
		PackagesToSave.Add(BSGS->GetPackage());
		UE_LOG(LogCW, Warning, TEXT("[Animation] BS_GreatSword_Locomotion updated with %d samples."), NumSamples);
	}

	// 3. Crouch Locomotion (100% 纯正空手自然蹲伏待机与 Sneaking Forward 潜行步态，坚决根除持枪姿态与骨盆位移闪现)
	UAnimSequence* CrouchIdle     = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Idle.MM_Crouch_Idle"));
	UAnimSequence* CrouchSneak    = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Sneaking_Forward.MM_Sneaking_Forward"));
	if (!CrouchSneak)
	{
		CrouchSneak = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Walking.MM_Crouch_Walking"));
	}
	UAnimSequence* CrouchWalkFwd  = CrouchSneak;
	UAnimSequence* CrouchWalkBwd  = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Walking_Backwards.MM_Crouch_Walking_Backwards"));
	UAnimSequence* CrouchStrafeL  = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Walk_Strafe_Left.MM_Crouch_Walk_Strafe_Left"));
	UAnimSequence* CrouchStrafeR  = LoadAnim(TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Walk_Strafe_Right.MM_Crouch_Walk_Strafe_Right"));
	UBlendSpace* BSCrouch         = LoadBS(TEXT("/Game/Combat/Animations/Crouch/BS_Crouch_Locomotion.BS_Crouch_Locomotion"));

	auto EnsureInPlaceAnim = [&PackagesToSave](UAnimSequence* Anim)
	{
		if (Anim)
		{
			Anim->bForceRootLock = true;
			Anim->bEnableRootMotion = false;
			Anim->RootMotionRootLock = ERootMotionRootLock::RefPose;
			Anim->MarkPackageDirty();
			PackagesToSave.Add(Anim->GetPackage());
		}
	};
	EnsureInPlaceAnim(CrouchIdle);
	EnsureInPlaceAnim(CrouchSneak);
	EnsureInPlaceAnim(CrouchWalkFwd);
	EnsureInPlaceAnim(CrouchWalkBwd);
	EnsureInPlaceAnim(CrouchStrafeL);
	EnsureInPlaceAnim(CrouchStrafeR);

	if (BSCrouch && CrouchIdle && CrouchSneak && CrouchWalkFwd && CrouchWalkBwd && CrouchStrafeL && CrouchStrafeR)
	{
		const int32 NumSamples = BSCrouch->GetNumberOfBlendSamples();
		for (int32 i = 0; i < NumSamples; ++i)
		{
			float Speed = BSCrouch->GetBlendSample(i).SampleValue.Y;
			const float Direction = BSCrouch->GetBlendSample(i).SampleValue.X;

			if (FMath::IsNearlyEqual(Speed, 150.0f, 5.0f) || FMath::IsNearlyEqual(Speed, 218.0f, 5.0f))
			{
				Speed = 218.0f;
				BSCrouch->EditSampleValue(i, FVector(Direction, Speed, 0.0f));
			}
			else if (FMath::IsNearlyEqual(Speed, 300.0f, 5.0f) || FMath::IsNearlyEqual(Speed, 320.0f, 5.0f) || FMath::IsNearlyEqual(Speed, 600.0f, 5.0f))
			{
				Speed = 320.0f;
				BSCrouch->EditSampleValue(i, FVector(Direction, Speed, 0.0f));
			}

			if (FMath::IsNearlyZero(Speed, 10.0f))
			{
				BSCrouch->ReplaceSampleAnimation(i, CrouchIdle);
			}
			else
			{
				if (FMath::Abs(Direction) <= 22.5f)
				{
					BSCrouch->ReplaceSampleAnimation(i, (Speed < 450.0f) ? CrouchSneak : CrouchWalkFwd);
				}
				else if (FMath::Abs(Direction) >= 135.0f)
				{
					BSCrouch->ReplaceSampleAnimation(i, CrouchWalkBwd);
				}
				else if (Direction < 0.0f)
				{
					BSCrouch->ReplaceSampleAnimation(i, CrouchStrafeL);
				}
				else
				{
					BSCrouch->ReplaceSampleAnimation(i, CrouchStrafeR);
				}
			}
		}
		BSCrouch->ValidateSampleData();
		BSCrouch->ResampleData();
		BSCrouch->MarkPackageDirty();
		PackagesToSave.Add(BSCrouch->GetPackage());
		UE_LOG(LogCW, Warning, TEXT("[Animation] BS_Crouch_Locomotion updated with %d samples."), NumSamples);
	}

	// 4. Bypass FootIK Control Rig on retargeted Mixamo AnimBPs (removes 45-degree lean, foot-pinning, and rubber-band stretching)
	BypassControlRigInAnimBP(TEXT("/Game/Combat/Animations/Sword/ABP_Sword.ABP_Sword"), PackagesToSave);
	BypassControlRigInAnimBP(TEXT("/Game/Combat/Animations/GreatSword/ABP_GreatSword.ABP_GreatSword"), PackagesToSave);
	BypassControlRigInAnimBP(TEXT("/Game/Combat/Animations/Crouch/ABP_Crouch.ABP_Crouch"), PackagesToSave);

	// 5. Replace any remaining standing MM_Idle in ABP_Crouch with MM_Crouch_Idle
	{
		const TCHAR* CrouchAnimBPPath = TEXT("/Game/Combat/Animations/Crouch/ABP_Crouch.ABP_Crouch");
		UAnimBlueprint* CrouchBP = Cast<UAnimBlueprint>(StaticLoadObject(UAnimBlueprint::StaticClass(), nullptr, CrouchAnimBPPath));
		UAnimSequence* TargetCrouchIdle = Cast<UAnimSequence>(StaticLoadObject(UAnimSequence::StaticClass(), nullptr, TEXT("/Game/Combat/Animations/Crouch/MM_Crouch_Idle.MM_Crouch_Idle")));
		if (CrouchBP && TargetCrouchIdle)
		{
			bool bCrouchBPModified = false;
			TArray<UEdGraph*> AllGraphs;
			CrouchBP->GetAllGraphs(AllGraphs);
			for (UEdGraph* Graph : AllGraphs)
			{
				for (UEdGraphNode* Node : Graph->Nodes)
				{
					if (UAnimGraphNode_SequencePlayer* SeqPlayerNode = Cast<UAnimGraphNode_SequencePlayer>(Node))
					{
						if (SeqPlayerNode->Node.GetSequence() && SeqPlayerNode->Node.GetSequence()->GetName().Contains(TEXT("MM_Idle")))
						{
							UE_LOG(LogCW, Warning, TEXT("[Animation] Replacing standing Idle in ABP_Crouch node '%s' with MM_Crouch_Idle"), *SeqPlayerNode->GetName());
							SeqPlayerNode->Node.SetSequence(TargetCrouchIdle);
							bCrouchBPModified = true;
						}
					}
				}
			}
			if (bCrouchBPModified)
			{
				FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(CrouchBP);
				FKismetEditorUtilities::CompileBlueprint(CrouchBP);
				PackagesToSave.Add(CrouchBP->GetPackage());
			}
		}
	}

	bool bSaved = false;
	FSavePackageArgs SaveArgs;
	for (UPackage* Pkg : PackagesToSave)
	{
		if (Pkg)
		{
			FString PkgFilename = FPackageName::LongPackageNameToFilename(Pkg->GetName(), FPackageName::GetAssetPackageExtension());
			UObject* MainAsset = Pkg->FindAssetInPackage();
			if (UPackage::SavePackage(Pkg, MainAsset, *PkgFilename, SaveArgs))
			{
				bSaved = true;
				UE_LOG(LogCW, Display, TEXT("[Animation] UPackage::SavePackage saved: %s"), *PkgFilename);
			}
		}
	}
	UE_LOG(LogCW, Warning, TEXT("[Animation] Direct Package Save result: %s (Processed %d packages)"),
		bSaved ? TEXT("SUCCESS") : TEXT("PARTIAL/NONE"), PackagesToSave.Num());

	return bSaved;
}
#endif
