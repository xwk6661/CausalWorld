// Copyright CausalWorld Project. All Rights Reserved.

#include "Character/CWNPCCharacter.h"
#include "Camera/CameraComponent.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWWeaponDataAsset.h"
#include "EngineUtils.h"
#include "Character/CWCharacter.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWHUD.h"
#include "WorldSimulation.h"
#include "WorldState.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SpecialStatsComponent.h"
#include "Interaction/CWSmartObjectComponent.h"
#include "Interaction/InteractionFlowDispatcher.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "Simulation/Quest/PreemptiveFactTracker.h"
#include "Dialogue/CWDialogueTypes.h"
#include "DrawDebugHelpers.h"
#include "Core/CWLog.h"
#include "AI/CWAIController.h"
#include "AI/CWNPCAIDataAsset.h"

// 全局感知可视化默认开启
bool ACWNPCCharacter::bGlobalPerceptionVisualizerEnabled = false;

void ACWNPCCharacter::ToggleGlobalPerceptionVisualizer()
{
	bGlobalPerceptionVisualizerEnabled = !bGlobalPerceptionVisualizerEnabled;
	UE_LOG(LogCW, Display, TEXT("[Perception Visualizer] 全局感知可视化切换为: %s"),
		bGlobalPerceptionVisualizerEnabled ? TEXT("开启 (ENABLED)") : TEXT("关闭 (DISABLED)"));
}

ACWNPCCharacter::ACWNPCCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	// 1. 初始化胶囊体碰撞：半径 42cm，半高 96cm，碰撞通道设为 Pawn
	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);
	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = ACWAIController::StaticClass();

	// 2. 白盒圆柱外观躯干 (AvatarMesh)
	AvatarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AvatarMesh"));
	AvatarMesh->SetupAttachment(RootComponent);

	DialogueCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("DialogueCameraComponent"));
	DialogueCameraComponent->SetupAttachment(RootComponent);
	DialogueCameraComponent->SetRelativeLocation(FVector(180.0f, 45.0f, 155.0f));
	DialogueCameraComponent->SetRelativeRotation(FRotator(-4.0f, 165.0f, 0.0f));
	DialogueCameraComponent->FieldOfView = 65.0f;
	DialogueCameraComponent->bUsePawnControlRotation = false;
	AvatarMesh->SetRelativeLocation(FVector(0.f, 0.f, 0.f));
	AvatarMesh->SetRelativeScale3D(FVector(0.85f, 0.85f, 1.92f));
	AvatarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(
		TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderFinder.Succeeded())
	{
		AvatarMesh->SetStaticMesh(CylinderFinder.Object);
	}

	// 3. 白盒近战武器网格 (MeleeWeaponMesh)
	MeleeWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeleeWeaponMesh"));
	MeleeWeaponMesh->SetupAttachment(AvatarMesh);
	MeleeWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (CylinderFinder.Succeeded())
	{
		MeleeWeaponMesh->SetStaticMesh(CylinderFinder.Object);
	}
	MeleeWeaponMesh->SetRelativeLocation(FVector(20.f, 32.f, -10.f));
	MeleeWeaponMesh->SetRelativeRotation(FRotator(35.f, 15.f, -10.f));
	MeleeWeaponMesh->SetRelativeScale3D(FVector(0.14f, 0.14f, 1.05f));

	// 4. SPECIAL 核心属性组件 (USpecialStatsComponent)
	SpecialStats = CreateDefaultSubobject<USpecialStatsComponent>(TEXT("SpecialStats"));
	SpecialStats->NPCGuid = FGuid::NewGuid();
	SpecialStats->RoleName = FName(TEXT("Faction.Guard"));
	SpecialStats->Strength = 7;
	SpecialStats->Endurance = 6;
	SpecialStats->Charisma = 4;
	SpecialStats->Intelligence = 4;
	SpecialStats->Agility = 5;
	SpecialStats->Luck = 4;
	// 初始默认特质清空，由数据资产或关卡生成时按角色分配 (如守卫分配 Trait.Brave，平民分配 Trait.Craven)

	// 5. 智能对象组件 (SmartObject)
	SmartObject = CreateDefaultSubobject<UCWSmartObjectComponent>(TEXT("SmartObject"));
	SmartObject->SmartObjectID = FName(TEXT("SmartObject_Guard_Greg"));
	SmartObject->SupportedActionTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("SmartObject.Talk.Routine")), false));
	SmartObject->SupportedActionTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("SmartObject.Guard.Bribe")), false));

	DisplayName = FText::FromString(TEXT("北门哨卡守卫·格雷格"));
	BaseNegotiationDifficulty = 60;

	// 6. 类魂战斗组件 (CombatComponent)
	CombatComponent = CreateDefaultSubobject<UCWCombatComponent>(TEXT("CombatComponent"));

	// 7. 官方 Manny 骨骼与动画管线（与玩家统一，告别白盒圆柱站桩/挥砍）
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MannyMeshFinder(
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	static ConstructorHelpers::FClassFinder<UAnimInstance> UnarmedAnimBPFinder(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> AttackMontageFinder(
		TEXT("/Game/Combat/Animations/AM_ComboAttack.AM_ComboAttack"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> DeathAnimFinder(
		TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Front_01.MM_Death_Front_01"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> HitReactFinder(
		TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_Front_Lgt_01.MM_HitReact_Front_Lgt_01"));
	static ConstructorHelpers::FObjectFinder<UCWWeaponDataAsset> DefaultMovesetFinder(
		TEXT("/Game/Combat/Data/DA_MannyCombat.DA_MannyCombat"));

	if (MannyMeshFinder.Succeeded())
	{
		GetMesh()->SetSkeletalMeshAsset(MannyMeshFinder.Object);
		GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -96.f));
		GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		GetMesh()->SetCollisionObjectType(ECC_Pawn);
		GetMesh()->SetCollisionResponseToAllChannels(ECR_Ignore);
		GetMesh()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
		GetMesh()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		if (UnarmedAnimBPFinder.Succeeded())
		{
			UnarmedAnimBPClass = UnarmedAnimBPFinder.Class;
			GetMesh()->SetAnimInstanceClass(UnarmedAnimBPFinder.Class);
		}
		bUseSkeletalAnimation = true;
	}

	// 8. 骨骼网格体挂接的真实武器网格组件 (与玩家同款)
	EquippedWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EquippedWeaponMesh"));
	EquippedWeaponMesh->SetupAttachment(GetMesh(), FName(TEXT("hand_r")));
	EquippedWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	if (AttackMontageFinder.Succeeded())
	{
		AttackMontage = AttackMontageFinder.Object;
	}
	if (DeathAnimFinder.Succeeded())
	{
		DeathAnimSequence = DeathAnimFinder.Object;
	}
	if (HitReactFinder.Succeeded())
	{
		HitReactAnimSequence = HitReactFinder.Object;
	}
	if (DefaultMovesetFinder.Succeeded())
	{
		DefaultMovesetAsset = DefaultMovesetFinder.Object;
	}
}

UCWCombatComponent* ACWNPCCharacter::GetCombatComponent() const
{
	// 指针自愈：蓝图 CDO 序列化残留时按组件类回查，确保 NPC 迎击/受击结算永远能拿到战斗组件
	if (CombatComponent)
	{
		return CombatComponent;
	}
	return FindComponentByClass<UCWCombatComponent>();
}

USceneComponent* ACWNPCCharacter::GetWeaponMeshComponent() const
{
	// 动作系统极简解耦：移除物理武器网格体挂载，返回 nullptr 触发纯人体解剖学骨骼扫掠 (拳峰/脚尖自适应追踪)
	return nullptr;
}

TArray<FName> ACWNPCCharacter::GetWeaponTraceSockets() const
{
	// 徒手攻击：由人体解剖学骨骼自适应判定（返回空让采样器自适应走人体解剖学精准骨骼采样）
	return TArray<FName>();
}

void ACWNPCCharacter::BeginPlay()
{
	Super::BeginPlay();
	InitialSpawnLocation = GetActorLocation();

	// 组件指针自愈：防止蓝图 CDO 序列化残留导致 NPC 战斗组件指针为空
	if (!CombatComponent)
	{
		CombatComponent = FindComponentByClass<UCWCombatComponent>();
	}

	if (CombatComponent)
	{
		CombatComponent->OnWeaponEquipped.AddDynamic(this, &ACWNPCCharacter::HandleWeaponEquipped);
	}

	// 武器装配兜底：若尚未装配武器资产，自动装配默认招式资产 (与玩家同款)
	if (CombatComponent && !CombatComponent->GetCurrentWeapon() && DefaultMovesetAsset)
	{
		EquipWeapon(DefaultMovesetAsset);
	}
	else if (CombatComponent && CombatComponent->GetCurrentWeapon())
	{
		HandleWeaponEquipped(CombatComponent->GetCurrentWeapon());
	}

	// 骨骼动画模式下隐藏白盒圆柱与圆柱武器，避免双重外观
	if (bUseSkeletalAnimation)
	{
		if (AvatarMesh)
		{
			AvatarMesh->SetVisibility(false);
			AvatarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		if (MeleeWeaponMesh)
		{
			MeleeWeaponMesh->SetVisibility(false);
			MeleeWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		if (EquippedWeaponMesh)
		{
			EquippedWeaponMesh->SetStaticMesh(nullptr);
			EquippedWeaponMesh->SetVisibility(false);
			EquippedWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}

	// Step 2: 黑盐修道院 NPC 禁用 Step 1 北门守卫默认对白脚本，防止串戏至传统分支；同时配置差异化外观识别色
	const FString NPCIDString = NPCID.ToString();
	if (NPCIDString.Contains(TEXT("Vael")) || NPCIDString.Contains(TEXT("Corvus")) ||
		NPCIDString.Contains(TEXT("Nera")) || NPCIDString.Contains(TEXT("Dorn")))
	{
		DialogueScriptRelativePath.Empty();
		if (NPCID == FName(TEXT("NPC_InquisitorVael")))
		{
			AvatarBaseColor = FLinearColor(0.65f, 0.14f, 0.18f, 1.0f);
		}
		else if (NPCID == FName(TEXT("NPC_AbbotCorvus")))
		{
			AvatarBaseColor = FLinearColor(0.26f, 0.16f, 0.42f, 1.0f);
		}
		else if (NPCID == FName(TEXT("NPC_ApothecaryNera")))
		{
			AvatarBaseColor = FLinearColor(0.16f, 0.48f, 0.30f, 1.0f);
		}
		else if (NPCID == FName(TEXT("NPC_CaravanMasterDorn")))
		{
			AvatarBaseColor = FLinearColor(0.68f, 0.45f, 0.16f, 1.0f);
		}
		if (UMaterialInstanceDynamic* SkelMat = GetMesh() ? GetMesh()->CreateAndSetMaterialInstanceDynamic(0) : nullptr)
		{
			SkelMat->SetVectorParameterValue(TEXT("Tint"), AvatarBaseColor);
			SkelMat->SetVectorParameterValue(TEXT("BaseColor"), AvatarBaseColor);
		}
		// 挂载角色身份识别肩披挂饰（附着 spine_03，确保远距一眼区分 4 名修道院 NPC）
		if (GetMesh() && GetMesh()->DoesSocketExist(FName(TEXT("spine_03"))))
		{
			if (UStaticMesh* CubeAsset = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
			{
				UStaticMeshComponent* RoleCloak = NewObject<UStaticMeshComponent>(this, TEXT("MirehavenRoleCloak"));
				if (RoleCloak)
				{
					RoleCloak->SetStaticMesh(CubeAsset);
					RoleCloak->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					RoleCloak->RegisterComponent();
					RoleCloak->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, FName(TEXT("spine_03")));
					RoleCloak->SetRelativeLocation(FVector(0.0f, -12.0f, 8.0f));
					RoleCloak->SetRelativeRotation(FRotator(0.0f, 0.0f, 8.0f));
					RoleCloak->SetRelativeScale3D(FVector(0.38f, 0.08f, 0.48f));
					if (UMaterialInterface* FlatMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environments/Materials/M_FlatCol.M_FlatCol")))
					{
						if (UMaterialInstanceDynamic* CloakDyn = UMaterialInstanceDynamic::Create(FlatMat, this))
						{
							CloakDyn->SetVectorParameterValue(TEXT("Color"), AvatarBaseColor);
							CloakDyn->SetVectorParameterValue(TEXT("BaseColor"), AvatarBaseColor);
							RoleCloak->SetMaterial(0, CloakDyn);
						}
					}
				}
			}
		}
	}
	else
	{
		InitializeDialogue();
	}

	// Step 2: 若为修道院原型角色且未显式装配 ActionRuleSet，自动加载内建权限白名单
	if (!ActionRuleSet)
	{
		ActionRuleSet = UCWActionRuleSetDataAsset::CreateMirehavenDefaultRuleSet(this, NPCID);
	}

	// 初始化活体随身口袋容器 (Pocket_<NPCID>)，支持顺手牵羊窃取
	InitializePocketContainer();

	// 初始化并同步 AI 控制器通用行为包 (Elder Scrolls AI Package Stack)
	if (ACWAIController* CWAI = GetCWAIController())
	{
		if (AIDataAsset)
		{
			CWAI->AIDataAsset = AIDataAsset;
			CWAI->RegisterPackages(AIDataAsset->AIPackages);
		}
		if (InlineAIPackages.Num() > 0)
		{
			CWAI->RegisterPackages(InlineAIPackages);
		}
	}

	// 动态着色：初始化外观材质颜色
	if (AvatarMesh)
	{
		UMaterialInstanceDynamic* DynMat = AvatarMesh->CreateAndSetMaterialInstanceDynamic(0);
		if (DynMat)
		{
			DynMat->SetVectorParameterValue(TEXT("Color"), AvatarBaseColor);
		}
	}

	if (MeleeWeaponMesh)
	{
		UMaterialInstanceDynamic* WepMat = MeleeWeaponMesh->CreateAndSetMaterialInstanceDynamic(0);
		if (WepMat)
		{
			WepMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.7f, 0.75f, 0.85f));
		}
	}

	// 统一生命值上限与当前生命值 (RPG 框架统一)
	if (SpecialStats)
	{
		SpecialStats->CurrentHealth = SpecialStats->GetMaxHealth();
		SpecialStats->OnSpecialStatsChanged.Broadcast();
	}

	// 注册到 WorldState，确保 WorldSimulation 与全局因果模拟认可 NPC 真实血量
	if (ACWGameModeBase* GM = Cast<ACWGameModeBase>(GetWorld()->GetAuthGameMode()))
	{
		if (GM->WorldState)
		{
			if (!GM->WorldState->EntityHealth.Contains(NPCID))
			{
				const float InitHP = SpecialStats ? SpecialStats->GetMaxHealth() : 100.0f;
				if (GM->WorldSimulation)
				{
					GM->WorldSimulation->SyncEntityHealth(NPCID, InitHP);
				}
				else
				{
					GM->WorldState->SetEntityHealth(NPCID, InitHP);
				}
			}
		}
	}

	UpdateMovementConstraints();
}

void ACWNPCCharacter::UpdateMovementConstraints()
{
	if (!SpecialStats || !GetCharacterMovement())
	{
		return;
	}

	float TargetBaseSpeed = -1.0f;
	if (ACWAIController* CWAI = GetCWAIController())
	{
		if (CWAI->CurrentPackage.MovementSpeed > 0.0f)
		{
			TargetBaseSpeed = CWAI->CurrentPackage.MovementSpeed;
		}
	}

	const float DerivedSpeed = SpecialStats->CalculateDerivedMovementSpeed(TargetBaseSpeed, false);
	GetCharacterMovement()->MaxWalkSpeed = DerivedSpeed;

	if (SpecialStats->IsOverencumbered())
	{
		GetCharacterMovement()->JumpZVelocity = 0.0f;
	}
}

void ACWNPCCharacter::SetAvatarColor(FLinearColor NewColor)
{
	AvatarBaseColor = NewColor;
	if (AvatarMesh)
	{
		UMaterialInstanceDynamic* DynMat = Cast<UMaterialInstanceDynamic>(AvatarMesh->GetMaterial(0));
		if (!DynMat)
		{
			DynMat = AvatarMesh->CreateAndSetMaterialInstanceDynamic(0);
		}
		if (DynMat)
		{
			DynMat->SetVectorParameterValue(TEXT("Color"), NewColor);
		}
	}
}

bool ACWNPCCharacter::CanSeeLocation(const FVector& TargetLocation, float MaxSightDistance, float FieldOfViewDegrees, const AActor* ExtraIgnoreActor) const
{
	if (bIsDead)
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const FVector EyeLoc = GetActorLocation() + FVector(0.f, 0.f, 65.f);
	const float Dist = FVector::Dist(EyeLoc, TargetLocation);
	if (Dist > MaxSightDistance)
	{
		return false;
	}

	// 1. 近距离听觉半径免检定机制 (Proximity Hearing Exception):
	// 在 350cm (~3.5m) 范围内，正常站立行走的脚步声与交锋动静直接通过声音察知（无需朝向角判定），
	// 只要没有完全隔绝声波的实体厚墙（ECC_WorldStatic 单线检测）。
	// 但若目标处于潜行模式 (Stealth Mode)，脚步完全静音，只有贴身碰触 (<= 75cm) 才会暴露！
	float EffectiveHearingRadius = 350.0f;
	if (const ACWCharacter* Player = Cast<ACWCharacter>(ExtraIgnoreActor))
	{
		if (Player->IsInStealthMode())
		{
			EffectiveHearingRadius = 75.0f;
		}
	}

	if (Dist <= EffectiveHearingRadius)
	{
		FHitResult SoundHit;
		FCollisionQueryParams SoundParams(TEXT("NPCSoundTrace"), true, this);
		if (ExtraIgnoreActor)
		{
			SoundParams.AddIgnoredActor(ExtraIgnoreActor);
		}
		if (!World->LineTraceSingleByChannel(SoundHit, EyeLoc, TargetLocation, ECC_WorldStatic, SoundParams))
		{
			return true;
		}
		return false;
	}

	// 2. 135° 视锥范围点积判定 (Vision Cone Check):
	const FVector Forward = GetActorForwardVector();
	const FVector ToTarget = (TargetLocation - EyeLoc).GetSafeNormal();
	const float Dot = FVector::DotProduct(Forward, ToTarget);
	const float HalfFovCos = FMath::Cos(FMath::DegreesToRadians(FieldOfViewDegrees * 0.5f));

	if (Dot < HalfFovCos)
	{
		// 目标超出视锥角边界
		return false;
	}

	// 3. 视线阻挡射线投射 (Line-of-sight Raycast against WorldStatic geometry)
	FHitResult VisionHit;
	FCollisionQueryParams VisionParams(TEXT("NPCVisionTrace"), true, this);
	if (ExtraIgnoreActor)
	{
		VisionParams.AddIgnoredActor(ExtraIgnoreActor);
	}
	if (World->LineTraceSingleByChannel(VisionHit, EyeLoc, TargetLocation, ECC_WorldStatic, VisionParams))
	{
		// 视线遭到实体墙体或路障掩体遮挡
		return false;
	}

	return true;
}

bool ACWNPCCharacter::CanSeeActor(const AActor* TargetActor, float MaxSightDistance, float FieldOfViewDegrees) const
{
	if (!TargetActor || bIsDead)
	{
		return false;
	}

	float EffectiveSightDistance = MaxSightDistance;
	float ChestZOffset = 50.f;
	float HeadZOffset = 85.f;

	// 若目标为处于潜行状态的玩家：
	if (const ACWCharacter* Player = Cast<ACWCharacter>(TargetActor))
	{
		if (Player->IsInStealthMode())
		{
			// 1. 蹲伏姿态高度压缩：胸口与头部采样高度降低
			ChestZOffset = 30.f;
			HeadZOffset = 55.f;

			// 2. 玩家潜行技能对 NPC 视距的抑制效应：最高可削减 45% 视距
			int32 SneakSkill = Player->SpecialStats ? Player->SpecialStats->GetSneak() : 30;
			float Reduction = FMath::Clamp(static_cast<float>(SneakSkill) / 250.0f, 0.0f, 0.45f);
			EffectiveSightDistance = MaxSightDistance * (1.0f - Reduction);
		}
	}

	// 针对目标胸部发射视线光线
	const FVector TargetChest = TargetActor->GetActorLocation() + FVector(0.f, 0.f, ChestZOffset);
	if (CanSeeLocation(TargetChest, EffectiveSightDistance, FieldOfViewDegrees, TargetActor))
	{
		return true;
	}

	// 针对目标头部发射辅助视线光线（防止矮墙掩体露头漏判）
	const FVector TargetHead = TargetActor->GetActorLocation() + FVector(0.f, 0.f, HeadZOffset);
	if (CanSeeLocation(TargetHead, EffectiveSightDistance, FieldOfViewDegrees, TargetActor))
	{
		return true;
	}

	return false;
}

void ACWNPCCharacter::NotifyNearbyAlliesOfAttack(AActor* Attacker)
{
	if (!Attacker || !GetWorld())
	{
		return;
	}

	const FString MyRole = SpecialStats ? SpecialStats->RoleName.ToString() : FString();
	const bool bIsGuard = MyRole.Contains(TEXT("Guard"));

	// 平民 NPC 不具备守卫警备连带协同攻击职能
	if (!bIsGuard)
	{
		return;
	}

	// 遍历世界中的同阵营守卫
	for (TActorIterator<ACWNPCCharacter> It(GetWorld()); It; ++It)
	{
		ACWNPCCharacter* Ally = *It;
		if (!Ally || Ally == this || Ally->IsDead())
		{
			continue;
		}

		const FString AllyRole = Ally->SpecialStats ? Ally->SpecialStats->RoleName.ToString() : FString();
		if (!AllyRole.Contains(TEXT("Guard")))
		{
			continue;
		}

		// 若盟友已在与此目标交战，不重复调度
		if (Ally->CurrentBehaviorPackage == ENPCBehaviorPackage::Combat_Melee && Ally->CombatTarget.Get() == Attacker)
		{
			continue;
		}

		// 盟友需满足空间感知条件：能看见受害者(我) 或 能看见行凶者
		const bool bCanSeeVictim = Ally->CanSeeActor(this, Ally->PerceptionSightDistance, 135.0f);
		const bool bCanSeeAttacker = Ally->CanSeeActor(Attacker, Ally->PerceptionSightDistance, 135.0f);

		if (bCanSeeVictim || bCanSeeAttacker)
		{
			// 触发协同交战：切换至 Combat_Melee 行为包并锁定目标
			Ally->DispatchBehaviorPackage(ENPCBehaviorPackage::Combat_Melee);
			Ally->CombatTarget = Attacker;
			if (Ally->SpecialStats)
			{
				Ally->SpecialStats->Traits.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Emotion.Rage"), false));
			}

			// 盟友警备闪烁反馈
			Ally->DamageFlashTimer = 0.35f;

			UE_LOG(LogCW, Warning, TEXT("[守卫协同警戒] %s 目击了 %s 遭受攻击！加入战斗予以支援！"),
				*Ally->NPCID.ToString(), *NPCID.ToString());

			// 向单写者因果世界模拟器上报事件
			if (ACWGameModeBase* GM = GetWorld()->GetAuthGameMode<ACWGameModeBase>())
			{
				if (GM->WorldSimulation)
				{
					FString Payload = FString::Printf(TEXT("{\"Defender\":\"%s\",\"Ally\":\"%s\",\"Attacker\":\"%s\"}"),
						*NPCID.ToString(), *Ally->NPCID.ToString(), *Attacker->GetName());
					GM->WorldSimulation->EmitEvent(
						FGameplayTag::RequestGameplayTag(TEXT("Act.Combat.AllyAssisted"), false),
						Ally->NPCID,
						FName(*Attacker->GetName()),
						Payload
					);
				}
			}

			// 在玩家屏幕显示守卫增援警告横幅
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			{
				if (ACWHUD* HUD = Cast<ACWHUD>(PC->GetHUD()))
				{
					HUD->ShowNotification(
						FString::Printf(TEXT("【守卫协同警戒】%s 目睹了袭警，立即拔剑支援 %s！"),
							*Ally->DisplayName.ToString(), *DisplayName.ToString()),
						FLinearColor(1.0f, 0.35f, 0.2f)
					);
				}
			}
		}
	}
}

void ACWNPCCharacter::InitializeDialogue()
{
	if (DialogueScriptRelativePath.IsEmpty())
	{
		DialogueScript = nullptr;
		DialogueSession = nullptr;
		return;
	}

	DialogueScript = NewObject<UDialogueScriptAsset>(this);
	bool bLoaded = DialogueScript->LoadFromFile(DialogueScriptRelativePath);
	if (!bLoaded)
	{
		// 外部 DSL 文件加载失败时的内存保底回退脚本
		const FString FallbackDSL = TEXT(
			":Greeting\n"
			"Speaker: 北门哨卡守卫·格雷格\n"
			"Emotion: ALERT\n"
			"Text: 此地通往北境荒原，目前全城处于戒严状态。请出示合规通行凭证或特别手谕，否则一律禁止擅自放行。\n"
			"Tail: 别怪我没提醒你，私闯关卡可是掉脑袋的罪过。\n"
			"  * 【日常交涉】询问哨卡戒严指令与通行规矩\n"
			"    [channel 1]\n"
			"    [goto ExplainMartialLaw]\n"
			"  * 【威慑施压】凭借兵刃与强硬气场强令守卫放行 (需 力量>=6)\n"
			"    [channel 2]\n"
			"    [stat Strength 6]\n"
			"    [goto ThreatenSuccess]\n"
			"  * 【凭证出示】出示【领主银质烛台】\n"
			"    [channel 3]\n"
			"    [require Item_Silver_Candlestick]\n"
			"    [goto PresentCandlestick]\n"
			"  * 告辞离开\n"
			"    [goto end]\n"
			":ExplainMartialLaw\n"
			"Speaker: 北门哨卡守卫·格雷格\n"
			"Emotion: CALM\n"
			"Text: 昨夜领主府失窃了重要宝物，全城封锁排查。只有领主手谕或关键证物方可放行。\n"
			"Tail: 你要是知道什么线索，最好早点交代。\n"
			"  * 我明白了，还有其他事情要问。\n"
			"    [goto Greeting]\n"
			"  * 告辞。\n"
			"    [goto end]\n"
			":ThreatenSuccess\n"
			"Speaker: 北门哨卡守卫·格雷格\n"
			"Emotion: PANIC\n"
			"Text: 好……好强的气场！看你气度不凡，这次就网开一面放你过去，切勿在关外生事！\n"
			"Tail: 动作快点，趁别人没看见！\n"
			"[event Act.Gate.Open]\n"
			"  * 【通过哨卡】收起武器离开\n"
			"    [goto end]\n"
			":ThreatenFailed\n"
			"Speaker: 北门哨卡守卫·格雷格\n"
			"Emotion: RAGE\n"
			"Text: 少跟我来这套虚张声势！凭你这点底气也敢在北门哨卡吆五喝六？立即退后，否则当场缉拿！\n"
			"Tail: 哼，算你识相。\n"
			"  * 换个话题……\n"
			"    [goto Greeting]\n"
			"  * 告辞。\n"
			"    [goto end]\n"
			":PresentCandlestick\n"
			"Speaker: 北门哨卡守卫·格雷格\n"
			"Emotion: PANIC\n"
			"Text: 这……这居然是领主府的贴身秘物？！你怎么会有这个……快收起来！赶紧走，千万别跟任何人提起在北门见过我！\n"
			"Tail: 算我今天倒霉，赶紧走！\n"
			"[event Act.Gate.Open]\n"
			"  * 【通过哨卡】收起凭据离开\n"
			"    [goto end]\n"
			":GateAlreadyOpen\n"
			"Speaker: 北门哨卡守卫·格雷格\n"
			"Emotion: CALM\n"
			"Text: 哨卡大门已为您打开，荒原凶险，祝您一路顺风！\n"
			"Tail: 路上多保重。\n"
			"  * 告辞\n"
			"    [goto end]\n"
		);
		DialogueScript->ParseScriptText(FallbackDSL);
	}

	DialogueSession = NewObject<UDialogueSession>(this);
}

FVector ACWNPCCharacter::GetOverheadPromptLocation() const
{
	return GetActorLocation() + FVector(0.f, 0.f, 115.f);
}

FVector ACWNPCCharacter::GetLockOnTargetLocation() const
{
	return GetActorLocation() + FVector(0.f, 0.f, 45.f);
}

void ACWNPCCharacter::OnPoiseBreak(AActor* Attacker)
{
	UE_LOG(LogCW, Log, TEXT("[NPC %s] Poise broken by %s!"), *NPCID.ToString(), Attacker ? *Attacker->GetName() : TEXT("None"));
	if (AvatarMesh)
	{
		UMaterialInstanceDynamic* DynMat = Cast<UMaterialInstanceDynamic>(AvatarMesh->GetMaterial(0));
		if (DynMat)
		{
			DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.45f, 0.1f));
		}
	}
}

void ACWNPCCharacter::OnParrySuccess(AActor* Attacker)
{
	UE_LOG(LogCW, Log, TEXT("[NPC %s] Parried attack from %s!"), *NPCID.ToString(), Attacker ? *Attacker->GetName() : TEXT("None"));
}

void ACWNPCCharacter::OnDeflected(const FVector& HitPoint, const FVector& HitNormal)
{
	UE_LOG(LogCW, Log, TEXT("[NPC %s] Attack deflected at %s!"), *NPCID.ToString(), *HitPoint.ToString());
}

bool ACWNPCCharacter::IsInvulnerable() const
{
	return CombatComponent && CombatComponent->bIsIFrameActive;
}

void ACWNPCCharacter::ReceiveDamage(float DamageAmount, AActor* Attacker, float PoiseDamageOverride)
{
	if (bIsDead || IsInvulnerable() || DamageAmount <= 0.0f)
	{
		return;
	}

	if (CombatComponent)
	{
		// 招式数据可显式提供削韧值；未提供时沿用旧口径（伤害 × 1.2）
		CombatComponent->ApplyPoiseDamage(PoiseDamageOverride >= 0.0f ? PoiseDamageOverride : DamageAmount * 1.2f, Attacker);
	}

	FName AttackerID = Attacker ? Attacker->GetFName() : NAME_None;
	if (Cast<ACWCharacter>(Attacker))
	{
		AttackerID = FName(TEXT("Player"));
	}
	else if (ACWNPCCharacter* AttackerNPC = Cast<ACWNPCCharacter>(Attacker))
	{
		AttackerID = AttackerNPC->NPCID;
	}

	bool bKilledInSim = false;
	if (UWorld* World = GetWorld())
	{
		if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
		{
			if (GM->WorldSimulation && GM->WorldState)
			{
				if (!GM->WorldState->EntityHealth.Contains(NPCID))
				{
					const float InitHP = SpecialStats ? SpecialStats->CurrentHealth : 100.0f;
					GM->WorldSimulation->SyncEntityHealth(NPCID, InitHP);
				}
				if (GM->WorldSimulation->ApplyDamage(
					AttackerID,
					NPCID,
					DamageAmount,
					FGameplayTag::RequestGameplayTag(FName(TEXT("DamageType.Physical.Melee")), false),
					bKilledInSim))
				{
					if (SpecialStats)
					{
						SpecialStats->CurrentHealth = GM->WorldState->GetEntityHealth(NPCID, 0.0f);
						SpecialStats->OnSpecialStatsChanged.Broadcast();
					}
				}
			}
			else if (SpecialStats)
			{
				SpecialStats->TakeDamage(DamageAmount);
				SpecialStats->OnSpecialStatsChanged.Broadcast();
			}
		}
		else if (SpecialStats)
		{
			SpecialStats->TakeDamage(DamageAmount);
			SpecialStats->OnSpecialStatsChanged.Broadcast();
		}
	}
	else if (SpecialStats)
	{
		SpecialStats->TakeDamage(DamageAmount);
		SpecialStats->OnSpecialStatsChanged.Broadcast();
	}

	// 材质受创红闪
	DamageFlashTimer = 0.20f;
	if (AvatarMesh)
	{
		UMaterialInstanceDynamic* DynMat = Cast<UMaterialInstanceDynamic>(AvatarMesh->GetMaterial(0));
		if (DynMat)
		{
			DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.12f, 0.12f));
		}
	}

	// 骨骼动画受击反馈：非攻击中播放短促受击硬直
	if (bUseSkeletalAnimation && !bIsNPCAttacking && GetMesh() && GetMesh()->GetAnimInstance() && HitReactAnimSequence)
	{
		GetMesh()->GetAnimInstance()->PlaySlotAnimationAsDynamicMontage(
			HitReactAnimSequence,
			FName(TEXT("DefaultSlot")),
			0.04f, 0.08f, 1.0f
		);
	}

	// 被击中受挫微后仰
	if (Attacker)
	{
		FVector BlowDir = (GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D();
		if (!BlowDir.IsNearlyZero())
		{
			AddActorWorldOffset(BlowDir * 20.f, true);
		}
	}

	// 触发守卫协同警戒警报
	NotifyNearbyAlliesOfAttack(Attacker);

	if (SpecialStats && SpecialStats->IsDead())
	{
		Die();
		return;
	}

	// 若处于对话中，遭到攻击立刻中断对话
	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (ACWHUD* HUD = Cast<ACWHUD>(PC->GetHUD()))
			{
				if (HUD->CurrentDialogueNPC == this)
				{
					HUD->CloseDialogue();
				}
			}
		}
	}

	// 木桩受击傀儡模式：不触发逃跑或主动反击，仅原地吸收伤害与展示受击硬直
	if (bIsTrainingDummy)
	{
		return;
	}

	// 决断受击反馈：优先由通用 AI 控制器根据阵营与特质决策 (勇敢者迎战 vs 胆怯者逃跑)
	if (ACWAIController* CWAI = GetCWAIController())
	{
		if (CWAI->ShouldFleeFromThreat(Attacker))
		{
			CWAI->TriggerFlee(Attacker);
		}
		else
		{
			DispatchBehaviorPackage(ENPCBehaviorPackage::Combat_Melee);
			CombatTarget = Attacker;
			CWAI->TriggerHostileCombat(Attacker);
		}
	}
	else
	{
		// 无 AI 控制器挂载时的裸奔回退
		DispatchBehaviorPackage(ENPCBehaviorPackage::Combat_Melee);
		CombatTarget = Attacker;
	}

	if (SpecialStats)
	{
		SpecialStats->Traits.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Emotion.Rage"), false));
	}

	UE_LOG(LogCW, Warning, TEXT("[NPC Combat] %s 受到受击反馈！目标: %s (剩余 HP: %.1f)"),
		*NPCID.ToString(), Attacker ? *Attacker->GetName() : TEXT("None"), SpecialStats ? SpecialStats->CurrentHealth : 0.f);
}

bool ACWNPCCharacter::IsAttacking() const
{
	if (bIsNPCAttacking)
	{
		return true;
	}
	if (CombatComponent && CombatComponent->IsAttackMontagePlaying())
	{
		return true;
	}
	return false;
}

bool ACWNPCCharacter::RequestCombatLightAttack()
{
	return CombatComponent ? CombatComponent->RequestLightAttack() : false;
}

bool ACWNPCCharacter::RequestCombatHeavyAttack()
{
	return CombatComponent ? CombatComponent->RequestHeavyAttack() : false;
}

bool ACWNPCCharacter::RequestCombatWeaponArt()
{
	return CombatComponent ? CombatComponent->RequestWeaponArt() : false;
}

bool ACWNPCCharacter::RequestCombatDodge(const FVector& Direction)
{
	return CombatComponent ? CombatComponent->RequestDodge(Direction) : false;
}

void ACWNPCCharacter::RequestCombatBlock(bool bEnable)
{
	if (CombatComponent)
	{
		CombatComponent->RequestBlock(bEnable);
	}
}

bool ACWNPCCharacter::RequestCombatParry()
{
	return CombatComponent ? CombatComponent->RequestParry() : false;
}

bool ACWNPCCharacter::TriggerMeleeAttack(AActor* TargetActor)
{
	if (bIsDead || IsAttacking())
	{
		return false;
	}

	CombatTarget = TargetActor;

	// 若已装配类魂战斗组件与武器资产，优先使用现代类魂连招系统（与玩家同款）
	if (CombatComponent && CombatComponent->GetCurrentWeapon() && bUseSkeletalAnimation)
	{
		return CombatComponent->RequestLightAttack();
	}

	bIsNPCAttacking = true;
	NPCAttackTimer = 0.0f;
	bDamageDeliveredThisSwing = false;

	// 骨骼动画模式：播放攻击蒙太奇指定段，并按段长安排伤害判定时刻
	if (bUseSkeletalAnimation && AttackMontage && GetMesh() && GetMesh()->GetAnimInstance())
	{
		UAnimInstance* AnimInst = GetMesh()->GetAnimInstance();
		const int32 SectionIndex = AttackMontage->GetSectionIndex(AttackSectionName);
		const float SectionLength = (SectionIndex != INDEX_NONE) ? AttackMontage->GetSectionLength(SectionIndex) : 0.0f;

		PlayAnimMontage(AttackMontage, 1.0f, AttackSectionName);
		AnimInst->Montage_SetNextSection(AttackSectionName, NAME_None, AttackMontage);

		NPCAttackDuration = (SectionLength > 0.05f) ? SectionLength : 0.6f;
		NPCAttackDamageTime = NPCAttackDuration * 0.45f;
	}
	else
	{
		NPCAttackDuration = 0.42f;
		NPCAttackDamageTime = 0.19f;
	}

	return true;
}

void ACWNPCCharacter::Die()
{
	bIsDead = true;
	bIsCombatActive = false;
	bIsNPCAttacking = false;
	NPCAttackTimer = 0.0f;
	CurrentBehaviorPackage = ENPCBehaviorPackage::Dead_Ragdoll;
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);

	// 骨骼动画模式：播放阵亡倒地动画并停止移动
	if (bUseSkeletalAnimation)
	{
		if (GetMesh() && GetMesh()->GetAnimInstance() && DeathAnimSequence)
		{
			GetMesh()->GetAnimInstance()->PlaySlotAnimationAsDynamicMontage(
				DeathAnimSequence,
				FName(TEXT("DefaultSlot")),
				0.08f, 0.08f, 1.0f
			);
		}
		if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
		{
			MoveComp->StopMovementImmediately();
			MoveComp->DisableMovement();
		}
	}

	// 表现层：倒卧于地并褪色成沉寂灰黑
	if (AvatarMesh)
	{
		AvatarMesh->SetRelativeLocation(FVector(0.f, 0.f, -75.f));
		AvatarMesh->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
		UMaterialInstanceDynamic* DynMat = Cast<UMaterialInstanceDynamic>(AvatarMesh->GetMaterial(0));
		if (DynMat)
		{
			DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.25f, 0.25f, 0.25f));
		}
	}

	if (MeleeWeaponMesh)
	{
		MeleeWeaponMesh->SetRelativeLocation(FVector(25.f, 30.f, -85.f));
		MeleeWeaponMesh->SetRelativeRotation(FRotator(0.f, 35.f, 90.f));
	}

	// 在单真理源 WorldState 中初始化老滚式尸体掉落容器 (Corpse Container)
	if (SpecialStats)
	{
		SpecialStats->CurrentHealth = 0.0f;
		SpecialStats->OnSpecialStatsChanged.Broadcast();
	}

	if (UWorld* World = GetWorld())
	{
		if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
		{
			if (GM->WorldSimulation)
			{
				GM->WorldSimulation->SyncEntityHealth(NPCID, 0.0f);
			}
			else if (GM->WorldState)
			{
				GM->WorldState->MarkEntityDead(NPCID);
			}
			if (GM->WorldState)
			{
				FName CorpseContainerID = FName(*FString::Printf(TEXT("Corpse_%s"), *NPCID.ToString()));
				if (!GM->WorldState->Containers.Contains(CorpseContainerID))
				{
					FItemStackContainer CorpseContainer;
					FName PocketID = GetPocketContainerID();

					// 若活体随身口袋存在剩余物品，直接无损继承转移至尸体战利品容器中（避免物品凭空克隆）
					if (FItemStackContainer* PocketContainer = GM->WorldState->Containers.Find(PocketID))
					{
						CorpseContainer.Stacks = PocketContainer->Stacks;
						PocketContainer->Stacks.Empty();
						UE_LOG(LogCW, Log, TEXT("[NPC Combat] 尸体搜刮容器从随身口袋继承 %d 堆叠战利品"), CorpseContainer.Stacks.Num());
					}
					else
					{
						// 保底初始化基础战利品
						// 1. 守卫铁剑
						FItemStack SwordStack;
						SwordStack.ItemID = FName(TEXT("Item_IronSword"));
						SwordStack.Count = 1;
						SwordStack.UnitWeight = 4.5f;
						SwordStack.UnitValue = 45;
						SwordStack.bIsStolen = false;
						SwordStack.OriginalOwnerID = NPCID;
						CorpseContainer.Stacks.Add(SwordStack);

						// 2. 北门哨卡通行钥匙
						FItemStack KeyStack;
						KeyStack.ItemID = FName(TEXT("Item_GateKey"));
						KeyStack.Count = 1;
						KeyStack.UnitWeight = 0.2f;
						KeyStack.UnitValue = 100;
						KeyStack.bIsStolen = false;
						KeyStack.OriginalOwnerID = NPCID;
						CorpseContainer.Stacks.Add(KeyStack);

						// 3. 金币
						FItemStack GoldStack;
						GoldStack.ItemID = FName(TEXT("Item_GoldCoin"));
						GoldStack.Count = 35;
						GoldStack.UnitWeight = 0.1f;
						GoldStack.UnitValue = 35;
						GoldStack.bIsStolen = false;
						GoldStack.OriginalOwnerID = NPCID;
						CorpseContainer.Stacks.Add(GoldStack);

						// 4. 守卫野战干粮
						FItemStack RationStack;
						RationStack.ItemID = FName(TEXT("Item_Ration"));
						RationStack.Count = 2;
						RationStack.UnitWeight = 0.8f;
						RationStack.UnitValue = 10;
						RationStack.bIsStolen = false;
						RationStack.OriginalOwnerID = NPCID;
						CorpseContainer.Stacks.Add(RationStack);
					}

					GM->WorldState->Containers.Add(CorpseContainerID, CorpseContainer);
					UE_LOG(LogCW, Log, TEXT("[NPC Combat] 成功初始化尸体搜刮容器 %s"), *CorpseContainerID.ToString());
				}
			}
		}
	}

	// 物理阵亡事件与先置击杀事实同步至玩家感知链路
	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PC->GetPawn()))
			{
				if (PlayerChar->SpecialStats)
				{
					UPreemptiveFactTracker::CaptureEliminationFact(PlayerChar->SpecialStats, NPCID, DisplayName);
					PlayerChar->SpecialStats->OnSpecialStatsChanged.Broadcast();
				}
			}
		}
	}

	UE_LOG(LogCW, Warning, TEXT("[NPC Combat] NPC %s 已阵亡！"), *NPCID.ToString());
}

FName ACWNPCCharacter::GetPocketContainerID() const
{
	return FName(*FString::Printf(TEXT("Pocket_%s"), *NPCID.ToString()));
}

void ACWNPCCharacter::InitializePocketContainer()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM || !GM->WorldState)
	{
		return;
	}

	FName PocketID = GetPocketContainerID();
	if (GM->WorldState->Containers.Contains(PocketID))
	{
		return; // 已经存在，保留现有进度
	}

	FItemStackContainer PocketContainer;
	const FString IDStr = NPCID.ToString();

	if (IDStr.Contains(TEXT("Greg")))
	{
		// 格雷格：关卡钥匙、军饷金币、精钢长剑与口粮
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_GateKey")), 1, false, NPCID, 0.2f, 100));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_GoldCoin")), 35, false, NPCID, 0.05f, 35));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_IronSword")), 1, false, NPCID, 4.5f, 45));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_Ration")), 2, false, NPCID, 0.8f, 10));
	}
	else if (IDStr.Contains(TEXT("Hans")))
	{
		// 汉斯：协防长剑、金币与口粮
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_GoldCoin")), 30, false, NPCID, 0.05f, 30));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_IronSword")), 1, false, NPCID, 4.5f, 45));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_Ration")), 2, false, NPCID, 0.8f, 10));
	}
	else if (IDStr.Contains(TEXT("Radim")))
	{
		// 治安官拉迪姆：特别手谕、金币与公堂文书
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_PassagePermit")), 1, false, NPCID, 0.1f, 80));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_GoldCoin")), 60, false, NPCID, 0.05f, 60));
	}
	else if (IDStr.Contains(TEXT("Kunesh")))
	{
		// 木工库尼什：木箱钥匙、金币与伐木斧
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_ChestKey")), 1, false, NPCID, 0.2f, 50));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_GoldCoin")), 25, false, NPCID, 0.05f, 25));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_Woodcutter_Axe")), 1, false, NPCID, 3.2f, 25));
	}
	else if (IDStr.Contains(TEXT("Alena")))
	{
		// 杂货商阿廖娜：金创药水、草药与金币
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_Potion_Health")), 2, false, NPCID, 0.5f, 30));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_GoldCoin")), 45, false, NPCID, 0.05f, 45));
	}
	else if (IDStr.Contains(TEXT("Fritz")))
	{
		// 黑市弗里茨：开锁工具包与大量黑钱
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_Lockpick_Kit")), 2, false, NPCID, 0.3f, 45));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_GoldCoin")), 120, false, NPCID, 0.05f, 120));
	}
	else if (NPCID == FName(TEXT("NPC_InquisitorVael")))
	{
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_RoyalPass")), 1, false, NPCID, 0.1f, 150));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_StudyKey")), 1, false, NPCID, 0.2f, 80));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_PlayerCoins")), 40, false, NPCID, 0.05f, 40));
	}
	else if (NPCID == FName(TEXT("NPC_AbbotCorvus")))
	{
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_BellTowerKey")), 1, false, NPCID, 0.2f, 120));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_PlayerCoins")), 50, false, NPCID, 0.05f, 50));
	}
	else if (NPCID == FName(TEXT("NPC_ApothecaryNera")))
	{
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_LockpickSet")), 2, false, NPCID, 0.3f, 25));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_ApothecaryNote")), 1, false, NPCID, 0.1f, 30));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_PlayerCoins")), 35, false, NPCID, 0.05f, 35));
	}
	else if (NPCID == FName(TEXT("NPC_CaravanMasterDorn")))
	{
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_StableKey")), 1, false, NPCID, 0.2f, 90));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_CaravanGold")), 1, false, NPCID, 0.8f, 100));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_AconiteResidue")), 1, false, NPCID, 0.2f, 60));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_PlayerCoins")), 75, false, NPCID, 0.05f, 75));
	}
	else
	{
		// 通用保底口袋
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_GoldCoin")), 20, false, NPCID, 0.05f, 20));
		PocketContainer.Stacks.Add(FItemStack(FName(TEXT("Item_Ration")), 1, false, NPCID, 0.8f, 10));
	}

	GM->WorldState->Containers.Add(PocketID, PocketContainer);

	// 计算随身口袋道具对 NPC 的负重累积并同步移动约束 (RPG 统一框架)
	if (SpecialStats)
	{
		SpecialStats->RecalculateCarryWeight(PocketContainer.Stacks);
		UpdateMovementConstraints();
	}

	UE_LOG(LogCW, Log, TEXT("[Pickpocket] 成功初始化 %s 的随身口袋容器 %s (包含 %d 堆叠道具, 初始负重: %.2f kg)"),
		*NPCID.ToString(), *PocketID.ToString(), PocketContainer.Stacks.Num(),
		SpecialStats ? SpecialStats->CurrentCarryWeight : 0.0f);
}

void ACWNPCCharacter::Revive()
{
	bIsDead = false;
	bIsCombatActive = false;
	bIsNPCAttacking = false;
	NPCAttackTimer = 0.0f;
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);

	if (AvatarMesh)
	{
		AvatarMesh->SetRelativeLocation(FVector(0.f, 0.f, 0.f));
		AvatarMesh->SetRelativeRotation(FRotator(0.f, 0.f, 0.f));
		UMaterialInstanceDynamic* DynMat = Cast<UMaterialInstanceDynamic>(AvatarMesh->GetMaterial(0));
		if (DynMat)
		{
			DynMat->SetVectorParameterValue(TEXT("Color"), AvatarBaseColor);
		}
	}

	if (MeleeWeaponMesh)
	{
		MeleeWeaponMesh->SetRelativeLocation(FVector(20.f, 25.f, -10.f));
		MeleeWeaponMesh->SetRelativeRotation(FRotator(35.f, 15.f, -10.f));
	}

	if (SpecialStats)
	{
		SpecialStats->CurrentHealth = SpecialStats->GetMaxHealth();
		SpecialStats->OnSpecialStatsChanged.Broadcast();
	}

	if (UWorld* World = GetWorld())
	{
		if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
		{
			const float RevivedHP = SpecialStats ? SpecialStats->CurrentHealth : 100.0f;
			if (GM->WorldSimulation)
			{
				GM->WorldSimulation->SyncEntityHealth(NPCID, RevivedHP);
			}
			else if (GM->WorldState)
			{
				GM->WorldState->DeadEntities.Remove(NPCID);
				GM->WorldState->SetEntityHealth(NPCID, RevivedHP);
			}
		}
	}

	DispatchBehaviorPackage(ENPCBehaviorPackage::Sentry_Idle);
	UE_LOG(LogCW, Display, TEXT("[NPC] %s 已复活并恢复哨卡站岗状态！"), *NPCID.ToString());
}

void ACWNPCCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 绘制原生空间感知范围与调试信息
	DrawPerceptionDebug(DeltaTime);

	if (bIsDead)
	{
		return;
	}

	// 0. 受创材质红闪恢复管理
	if (DamageFlashTimer > 0.0f)
	{
		DamageFlashTimer -= DeltaTime;
		if (DamageFlashTimer <= 0.0f)
		{
			if (AvatarMesh)
			{
				UMaterialInstanceDynamic* DynMat = Cast<UMaterialInstanceDynamic>(AvatarMesh->GetMaterial(0));
				if (DynMat)
				{
					if (CurrentBehaviorPackage == ENPCBehaviorPackage::Combat_Melee)
					{
						DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.15f, 0.15f));
					}
					else if (CurrentBehaviorPackage == ENPCBehaviorPackage::Yield_OpenGate)
					{
						DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.65f, 0.35f));
					}
					else
					{
						DynMat->SetVectorParameterValue(TEXT("Color"), AvatarBaseColor);
					}
				}
			}
		}
	}

	// 1. 近战攻击表现与伤害判定（骨骼动画由蒙太奇驱动，白盒模式回退到圆柱挥砍）
	if (bIsNPCAttacking)
	{
		NPCAttackTimer += DeltaTime;

		if (!bUseSkeletalAnimation)
		{
			const float LegacyDuration = 0.42f;
			const float Progress = FMath::Clamp(NPCAttackTimer / LegacyDuration, 0.0f, 1.0f);
			const float SwingAlpha = FMath::Sin(Progress * PI);

			const FRotator RestRot(75.f, 20.f, 0.f);
			const FRotator SlashRot(-25.f, -40.f, 65.f);
			const FVector RestLoc(30.f, 25.f, 20.f);
			const FVector SlashLoc(55.f, 10.f, -5.f);

			if (MeleeWeaponMesh)
			{
				MeleeWeaponMesh->SetRelativeRotation(FMath::Lerp(RestRot, SlashRot, SwingAlpha));
				MeleeWeaponMesh->SetRelativeLocation(FMath::Lerp(RestLoc, SlashLoc, SwingAlpha));
			}
		}

		// 在动画伤害判定时刻施加一次命中
		if (!bDamageDeliveredThisSwing && NPCAttackTimer >= NPCAttackDamageTime)
		{
			bDamageDeliveredThisSwing = true;
			float Dist = CombatTarget.IsValid() ? FVector::Dist2D(GetActorLocation(), CombatTarget->GetActorLocation()) : 999.0f;
			if (Dist <= 175.0f)
			{
				if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(CombatTarget.Get()))
				{
					PlayerChar->ReceiveDamage(12.0f, this);
					UE_LOG(LogCW, Log, TEXT("[NPC Combat] %s 命中玩家，发起 12 点近战判定！"), *NPCID.ToString());
				}
			}
		}

		if (NPCAttackTimer >= NPCAttackDuration)
		{
			bIsNPCAttacking = false;
			if (!bUseSkeletalAnimation && MeleeWeaponMesh)
			{
				MeleeWeaponMesh->SetRelativeRotation(FRotator(75.f, 20.f, 0.f));
				MeleeWeaponMesh->SetRelativeLocation(FVector(30.f, 25.f, 20.f));
			}
		}
	}

	// 2. 无 AIController 控制器挂载时的保底位移逻辑 (Fallback Locomotion)
	// 当挂载通用 AIController 时，由其全权单点掌控朝向与位移 (Single-Writer Locomotion Authority)，避免双向竞态冲突导致视角向左锁死与抽搐倒退
	if (!GetCWAIController())
	{
		if (CurrentBehaviorPackage == ENPCBehaviorPackage::Combat_Melee && CombatTarget.IsValid())
		{
			float Dist = FVector::Dist2D(GetActorLocation(), CombatTarget->GetActorLocation());
			FVector ToTarget = (CombatTarget->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			if (!ToTarget.IsNearlyZero())
			{
				FRotator TargetRot = ToTarget.Rotation();
				SetActorRotation(FMath::RInterpTo(GetActorRotation(), TargetRot, DeltaTime, 10.0f));
			}

			// 移动追击
			if (!bIsNPCAttacking)
			{
				if (Dist > 140.0f)
				{
					const float MoveSpeed = 240.0f;
					FHitResult SweepHit;
					AddActorWorldOffset(ToTarget * (MoveSpeed * DeltaTime), true, &SweepHit);
					AddMovementInput(ToTarget, 1.0f);
				}
				else
				{
					MeleeAttackCooldown -= DeltaTime;
					if (MeleeAttackCooldown <= 0.0f)
					{
						TriggerMeleeAttack(CombatTarget.Get());
						MeleeAttackCooldown = 1.35f;
						UE_LOG(LogCW, Log, TEXT("[NPC Combat Fallback] %s 发动了近战劈砍！"), *NPCID.ToString());
					}
				}
			}
		}
		else if (CurrentBehaviorPackage == ENPCBehaviorPackage::Yield_OpenGate)
		{
			FVector YieldTarget = InitialSpawnLocation + FVector(0.f, 220.f, 0.f);
			if (FVector::Dist2D(GetActorLocation(), YieldTarget) > 15.0f)
			{
				FVector Dir = (YieldTarget - GetActorLocation()).GetSafeNormal2D();
				FHitResult SweepHit;
				AddActorWorldOffset(Dir * (180.0f * DeltaTime), true, &SweepHit);
				AddMovementInput(Dir, 0.5f);
				SetActorRotation(FMath::RInterpTo(GetActorRotation(), Dir.Rotation(), DeltaTime, 8.0f));
			}
		}
	}
}

void ACWNPCCharacter::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	if (DialogueCameraComponent && DialogueCameraComponent->IsActive())
	{
		DialogueCameraComponent->GetCameraView(DeltaTime, OutResult);
		return;
	}
	Super::CalcCamera(DeltaTime, OutResult);
}

void ACWNPCCharacter::SetupDialogueCameraForPlayer(APawn* PlayerPawn)
{
	if (!PlayerPawn)
	{
		return;
	}

	// 立即停止 NPC 位移与寻路，防止对话期间漂移
	if (GetCharacterMovement())
	{
		GetCharacterMovement()->StopMovementImmediately();
	}
	if (AController* C = GetController())
	{
		C->StopMovement();
	}

	const FVector NPCLoc = GetActorLocation();
	const FVector PlayerLoc = PlayerPawn->GetActorLocation();
	FVector ToPlayer = (PlayerLoc - NPCLoc).GetSafeNormal2D();
	if (ToPlayer.IsNearlyZero())
	{
		ToPlayer = GetActorForwardVector().GetSafeNormal2D();
	}

	// NPC 严格转向玩家正面
	FRotator LookRot = ToPlayer.Rotation();
	SetActorRotation(LookRot);

	// 计算玩家朝向向量与玩家右侧向量
	const FVector PlayerForward = -ToPlayer;
	const FVector PlayerRight = FVector::CrossProduct(FVector::UpVector, PlayerForward).GetSafeNormal();

	// 摄像机安放于玩家右肩正后方：后撤 45cm，右偏 48cm，提升至视平线高度 155cm
	const FVector CamWorldLoc = PlayerLoc - (PlayerForward * 45.0f) + (PlayerRight * 48.0f) + FVector(0.0f, 0.0f, 155.0f);

	// 目标视线焦点：NPC 头部/胸膛偏右 (在镜头中呈现在左侧 35% 黄金分割点)
	const FVector FocalPoint = NPCLoc + FVector(0.0f, 0.0f, 145.0f) + (PlayerRight * 18.0f);
	const FRotator CamWorldRot = (FocalPoint - CamWorldLoc).Rotation();

	if (DialogueCameraComponent)
	{
		DialogueCameraComponent->bUsePawnControlRotation = false;
		DialogueCameraComponent->SetUsingAbsoluteLocation(true);
		DialogueCameraComponent->SetUsingAbsoluteRotation(true);
		DialogueCameraComponent->SetWorldLocationAndRotation(CamWorldLoc, CamWorldRot);
		DialogueCameraComponent->FieldOfView = 58.0f;
	}

	if (APlayerController* PC = Cast<APlayerController>(PlayerPawn->GetController()))
	{
		PC->SetControlRotation(CamWorldRot);
	}

	UE_LOG(LogCW, Warning, TEXT("[SetupDialogueCam] NPC=%s CamLoc=%s CamRot=%s Focal=%s"),
		*NPCID.ToString(), *CamWorldLoc.ToString(), *CamWorldRot.ToString(), *FocalPoint.ToString());
}

void ACWNPCCharacter::DispatchBehaviorPackage(ENPCBehaviorPackage NewPackage)
{
	CurrentBehaviorPackage = NewPackage;

	switch (NewPackage)
	{
	case ENPCBehaviorPackage::Combat_Melee:
	{
		bIsCombatActive = true;
		if (MeleeWeaponMesh)
		{
			// 前举武器进入战备迎击姿态
			MeleeWeaponMesh->SetRelativeRotation(FRotator(75.f, 20.f, 0.f));
			MeleeWeaponMesh->SetRelativeLocation(FVector(30.f, 25.f, 20.f));
		}
		if (AvatarMesh)
		{
			UMaterialInstanceDynamic* DynMat = Cast<UMaterialInstanceDynamic>(AvatarMesh->GetMaterial(0));
			if (DynMat)
			{
				DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.15f, 0.15f));
			}
		}
		UE_LOG(LogCW, Warning, TEXT("[NPC ActionPackage] %s 进入 Combat_Melee 迎击战斗状态！"), *NPCID.ToString());
		break;
	}
	case ENPCBehaviorPackage::Yield_OpenGate:
	{
		bHasYielded = true;
		bIsCombatActive = false;
		if (MeleeWeaponMesh)
		{
			// 放下兵刃垂于身侧
			MeleeWeaponMesh->SetRelativeRotation(FRotator(0.f, 0.f, 0.f));
			MeleeWeaponMesh->SetRelativeLocation(FVector(20.f, 32.f, -10.f));
		}
		if (AvatarMesh)
		{
			UMaterialInstanceDynamic* DynMat = Cast<UMaterialInstanceDynamic>(AvatarMesh->GetMaterial(0));
			if (DynMat)
			{
				DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.65f, 0.35f));
			}
		}

		// 收起/打开北门实体路障（统一经 UInteractionFlowDispatcher 停用碰撞）
		if (UWorld* World = GetWorld())
		{
			UInteractionFlowDispatcher::RetractNorthGateBarriers(World);

			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				if (ACWHUD* HUD = Cast<ACWHUD>(PC->GetHUD()))
				{
					HUD->ShowNotification(TEXT("【哨卡放行】北门守卫移步至路旁，哨卡大门已开启！"), FLinearColor(0.2f, 0.9f, 0.4f));
				}
			}

			// 关卡联动：若一名守卫妥协放行，600 单位内的同盟关卡哨兵一同解除警备
			for (TActorIterator<ACWNPCCharacter> AllyIt(World); AllyIt; ++AllyIt)
			{
				ACWNPCCharacter* OtherGuard = *AllyIt;
				if (OtherGuard && OtherGuard != this && !OtherGuard->IsDead())
				{
					if (OtherGuard->SpecialStats && OtherGuard->SpecialStats->RoleName.ToString().Contains(TEXT("Guard")))
					{
						if (FVector::Dist2D(GetActorLocation(), OtherGuard->GetActorLocation()) < 600.0f)
						{
							if (OtherGuard->CurrentBehaviorPackage != ENPCBehaviorPackage::Yield_OpenGate)
							{
								OtherGuard->DispatchBehaviorPackage(ENPCBehaviorPackage::Yield_OpenGate);
							}
						}
					}
				}
			}
		}
		UE_LOG(LogCW, Display, TEXT("[NPC ActionPackage] %s 状态机转换为 Yield_OpenGate！"), *NPCID.ToString());
		break;
	}
	default:
		break;
	}

	// 行为包切换后同步刷新移动速度约束
	UpdateMovementConstraints();
}

void ACWNPCCharacter::DrawPerceptionDebug(float DeltaTime)
{
	if (!bGlobalPerceptionVisualizerEnabled && !bShowPerceptionVisualizer)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// 自动化基准测试与纯空跑模式跳过绘制，维持 0 开销
	if (FParse::Param(FCommandLine::Get(), TEXT("aiwbench")) || FParse::Param(FCommandLine::Get(), TEXT("nullrhi")))
	{
		return;
	}

	if (bIsDead)
	{
		return;
	}

	const FVector ActorLoc = GetActorLocation();
	const float HalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 96.0f;
	const FVector GroundOrigin = ActorLoc - FVector(0.f, 0.f, HalfHeight - 3.0f);
	const FVector EyeLoc = ActorLoc + FVector(0.f, 0.f, 65.0f);
	const FVector Forward = GetActorForwardVector();

	const float SightDistance = PerceptionSightDistance;
	const float FOVDegrees = 135.0f;
	const float HalfFOVDeg = FOVDegrees * 0.5f; // 67.5 度
	const float HearingRadius = PerceptionHearingRadius;

	// 1. 确定感知扇区主色调
	FColor VisionColor = FColor(0, 215, 230, 200); // 默认巡逻青色
	if (CurrentBehaviorPackage == ENPCBehaviorPackage::Combat_Melee)
	{
		VisionColor = FColor(255, 45, 45, 240); // 战斗交锋红色
	}
	else if (CurrentBehaviorPackage == ENPCBehaviorPackage::Yield_OpenGate)
	{
		VisionColor = FColor(45, 220, 85, 200); // 妥协放行绿色
	}

	// 检查玩家是否处于视野内，若察知则将巡逻青色动态提升为戒备金黄色
	APlayerController* PC = World->GetFirstPlayerController();
	AActor* PlayerPawn = PC ? PC->GetPawn() : nullptr;
	bool bPlayerInSight = false;
	bool bPlayerInHearing = false;
	bool bPlayerBlocked = false;
	float DistToPlayer = 0.0f;

	if (PlayerPawn && PlayerPawn != this)
	{
		const FVector PlayerChest = PlayerPawn->GetActorLocation() + FVector(0.f, 0.f, 50.0f);
		DistToPlayer = FVector::Dist(EyeLoc, PlayerChest);

		if (DistToPlayer <= SightDistance)
		{
			const FVector ToPlayer = (PlayerChest - EyeLoc).GetSafeNormal();
			const float Dot = FVector::DotProduct(Forward, ToPlayer);
			const float HalfFovCos = FMath::Cos(FMath::DegreesToRadians(HalfFOVDeg));
			const bool bInFOV = (Dot >= HalfFovCos);
			bPlayerInHearing = (DistToPlayer <= HearingRadius);

			if (bInFOV || bPlayerInHearing)
			{
				FHitResult Hit;
				FCollisionQueryParams TraceParams(TEXT("PerceptionVisTrace"), true, this);
				TraceParams.AddIgnoredActor(PlayerPawn);
				const bool bHitStatic = World->LineTraceSingleByChannel(Hit, EyeLoc, PlayerChest, ECC_WorldStatic, TraceParams);

				if (!bHitStatic)
				{
					bPlayerInSight = true;
				}
				else
				{
					bPlayerBlocked = true;
				}

				// 绘制视线追踪动态射线
				if (bPlayerInSight)
				{
					const FColor RayColor = bInFOV ? FColor(30, 255, 75, 255) : FColor(255, 215, 30, 255);
					DrawDebugLine(World, EyeLoc, PlayerChest, RayColor, false, -1.0f, 0, 2.5f);
					DrawDebugSphere(World, PlayerChest, 10.0f, 8, RayColor, false, -1.0f, 0, 1.5f);

					const FVector Mid = (EyeLoc + PlayerChest) * 0.5f + FVector(0.f, 0.f, 25.0f);
					const FString Label = bInFOV ?
						FString::Printf(TEXT("【目标可见! 距:%.0fcm】"), DistToPlayer) :
						FString::Printf(TEXT("【听觉察知! 距:%.0fcm】"), DistToPlayer);
					DrawDebugString(World, Mid, Label, nullptr, RayColor, 0.0f, true, 0.95f);
				}
				else if (bPlayerBlocked)
				{
					// 视线遭到实体路障阻挡
					DrawDebugLine(World, EyeLoc, Hit.ImpactPoint, FColor(255, 45, 45, 240), false, -1.0f, 0, 2.0f);
					DrawDebugSphere(World, Hit.ImpactPoint, 9.0f, 8, FColor(255, 45, 45, 240), false, -1.0f, 0, 1.5f);
					DrawDebugLine(World, Hit.ImpactPoint, PlayerChest, FColor(140, 40, 40, 120), false, -1.0f, 0, 1.0f);

					DrawDebugString(World, Hit.ImpactPoint + FVector(0.f, 0.f, 20.0f),
						TEXT("【视线受阻: 障碍物遮挡】"), nullptr, FColor(255, 60, 60), 0.0f, true, 0.9f);
				}
			}
		}
	}

	if (CurrentBehaviorPackage == ENPCBehaviorPackage::Sentry_Idle && bPlayerInSight)
	{
		VisionColor = FColor(255, 185, 30, 230); // 戒备金黄色
	}

	// 2. 在地面绘制 135° 视锥扇区
	const FVector LeftDir = FRotator(0.f, -HalfFOVDeg, 0.f).RotateVector(Forward);
	const FVector RightDir = FRotator(0.f, HalfFOVDeg, 0.f).RotateVector(Forward);
	const FVector LeftGround = GroundOrigin + LeftDir * SightDistance;
	const FVector RightGround = GroundOrigin + RightDir * SightDistance;
	const FVector CenterGround = GroundOrigin + Forward * SightDistance;

	// 扇区边界射线
	DrawDebugLine(World, GroundOrigin, LeftGround, VisionColor, false, -1.0f, 0, 2.2f);
	DrawDebugLine(World, GroundOrigin, RightGround, VisionColor, false, -1.0f, 0, 2.2f);
	DrawDebugLine(World, GroundOrigin, CenterGround, FColor(VisionColor.R, VisionColor.G, VisionColor.B, 110), false, -1.0f, 0, 1.0f);

	// 扇形圆弧 (16 段细分)
	const int32 ArcSegments = 16;
	FVector PrevArcPt = LeftGround;
	for (int32 i = 1; i <= ArcSegments; ++i)
	{
		const float Alpha = (float)i / (float)ArcSegments;
		const float AngleDeg = -HalfFOVDeg + (Alpha * FOVDegrees);
		const FVector Dir = FRotator(0.f, AngleDeg, 0.f).RotateVector(Forward);
		const FVector NextArcPt = GroundOrigin + Dir * SightDistance;
		DrawDebugLine(World, PrevArcPt, NextArcPt, VisionColor, false, -1.0f, 0, 2.0f);
		PrevArcPt = NextArcPt;
	}

	// 3. 绘制 360° 听觉察知圈 (350cm ~ 3.5m)
	const FColor HearingColor = FColor(255, 205, 45, 220); // 琥珀黄
	const int32 CircleSegments = 24;
	FVector PrevCirclePt = GroundOrigin + FVector(HearingRadius, 0.f, 0.f);
	for (int32 i = 1; i <= CircleSegments; ++i)
	{
		const float Rad = (float)i / (float)CircleSegments * 2.0f * PI;
		const FVector NextCirclePt = GroundOrigin + FVector(FMath::Cos(Rad) * HearingRadius, FMath::Sin(Rad) * HearingRadius, 0.f);
		DrawDebugLine(World, PrevCirclePt, NextCirclePt, HearingColor, false, -1.0f, 0, 1.8f);
		PrevCirclePt = NextCirclePt;
	}

	// 4. 守卫联防互保视线连线
	const FString MyRole = SpecialStats ? SpecialStats->RoleName.ToString() : FString();
	if (MyRole.Contains(TEXT("Guard")))
	{
		for (TActorIterator<ACWNPCCharacter> AllyIt(World); AllyIt; ++AllyIt)
		{
			ACWNPCCharacter* Ally = *AllyIt;
			if (!Ally || Ally == this || Ally->bIsDead)
			{
				continue;
			}

			const FString AllyRole = Ally->SpecialStats ? Ally->SpecialStats->RoleName.ToString() : FString();
			if (AllyRole.Contains(TEXT("Guard")) && this < Ally) // 每对守卫仅绘制一次
			{
				const FVector AllyEye = Ally->GetActorLocation() + FVector(0.f, 0.f, 65.0f);
				const bool bCanSee = CanSeeActor(Ally) || Ally->CanSeeActor(this);
				if (bCanSee)
				{
					DrawDebugLine(World, EyeLoc, AllyEye, FColor(75, 195, 255, 190), false, -1.0f, 0, 1.6f);
					const FVector AllyMid = (EyeLoc + AllyEye) * 0.5f + FVector(0.f, 0.f, 15.0f);
					DrawDebugString(World, AllyMid, TEXT("【守卫联防视线互保】"), nullptr, FColor(75, 195, 255), 0.0f, true, 0.85f);
				}
			}
		}
	}

	// 5. 头顶 3D 状态看板 (Billboard)
	const FVector OverheadLoc = ActorLoc + FVector(0.f, 0.f, HalfHeight + 35.0f);

	FString PkgStr = TEXT("哨卡站岗 (Sentry)");
	if (CurrentBehaviorPackage == ENPCBehaviorPackage::Combat_Melee)
	{
		PkgStr = TEXT("近战交锋 (Combat)");
	}
	else if (CurrentBehaviorPackage == ENPCBehaviorPackage::Yield_OpenGate)
	{
		PkgStr = TEXT("妥协放行 (Yield)");
	}

	const FString TraitStr = (SpecialStats && SpecialStats->Traits.Num() > 0) ?
		SpecialStats->Traits.ToStringSimple() : TEXT("无");

	const float CurHP = SpecialStats ? SpecialStats->CurrentHealth : 100.0f;
	const float MaxHP = SpecialStats ? SpecialStats->GetMaxHealth() : 100.0f;

	FString PlayerStatusStr = TEXT("在视锥范围外");
	if (bPlayerInSight)
	{
		PlayerStatusStr = FString::Printf(TEXT("目标可见 (距离: %.0fcm)"), DistToPlayer);
	}
	else if (bPlayerBlocked)
	{
		PlayerStatusStr = FString::Printf(TEXT("视线被掩体阻挡 (距离: %.0fcm)"), DistToPlayer);
	}
	else if (bPlayerInHearing)
	{
		PlayerStatusStr = FString::Printf(TEXT("听觉范围内 (距离: %.0fcm)"), DistToPlayer);
	}

	const FString DebugHeader = FString::Printf(
		TEXT("【%s】%s\n状态: %s | 生命: %.0f/%.0f\n感知: 视锥 135° (%.1fm) | 听觉 %.1fm\n玩家探测: %s\n特质: %s"),
		*NPCID.ToString(),
		*DisplayName.ToString(),
		*PkgStr,
		CurHP, MaxHP,
		SightDistance / 100.0f,
		HearingRadius / 100.0f,
		*PlayerStatusStr,
		*TraitStr
	);

	DrawDebugString(World, OverheadLoc, DebugHeader, nullptr, VisionColor, 0.0f, true, 0.95f);
}

ACWAIController* ACWNPCCharacter::GetCWAIController() const
{
	return Cast<ACWAIController>(GetController());
}

void ACWNPCCharacter::EquipWeapon(UCWWeaponDataAsset* WeaponData)
{
	if (!WeaponData)
	{
		return;
	}

	if (CombatComponent)
	{
		CombatComponent->EquipWeapon(WeaponData);
	}
	else
	{
		HandleWeaponEquipped(WeaponData);
	}
}

void ACWNPCCharacter::HandleWeaponEquipped(UCWWeaponDataAsset* WeaponData)
{
	if (!WeaponData) return;

	// 动作系统极简：物理武器网格体全部解耦移除，NPC 保持纯净 Manny 空手人体
	if (EquippedWeaponMesh)
	{
		EquippedWeaponMesh->SetStaticMesh(nullptr);
		EquippedWeaponMesh->SetVisibility(false);
		EquippedWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (MeleeWeaponMesh)
	{
		MeleeWeaponMesh->SetVisibility(false);
		MeleeWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	UpdateLocomotionAnimInstance();
}

void ACWNPCCharacter::UpdateLocomotionAnimInstance()
{
	USkeletalMeshComponent* MeshComp = GetMesh();
	if (!MeshComp)
	{
		return;
	}

	TSubclassOf<UAnimInstance> TargetClass = UnarmedAnimBPClass;
	if (!TargetClass)
	{
		TargetClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C"));
	}

	if (TargetClass && TargetClass != CurrentAppliedAnimBPClass)
	{
		MeshComp->SetAnimInstanceClass(TargetClass);
		CurrentAppliedAnimBPClass = TargetClass;
		UE_LOG(LogCW, Log, TEXT("[NPCCombat] NPC [%s] 移动动画蓝图已切换: %s"),
			*GetName(), *TargetClass->GetName());
	}
}

bool ACWNPCCharacter::PlayGesture(FName GestureName, float PlayRate)
{
	if (!GetMesh() || !GetMesh()->GetAnimInstance() || bIsDead)
	{
		return false;
	}

	FString AnimPath;
	const FString NameStr = GestureName.ToString().ToLower();
	if (NameStr.Contains(TEXT("talk")))
	{
		AnimPath = TEXT("/Game/Combat/Animations/Gestures/MM_Talking.MM_Talking");
	}
	else if (NameStr.Contains(TEXT("nod")) || NameStr.Contains(TEXT("agree")) || NameStr.Contains(TEXT("yes")))
	{
		AnimPath = TEXT("/Game/Combat/Animations/Gestures/MM_Head_Nod_Yes.MM_Head_Nod_Yes");
	}
	else if (NameStr.Contains(TEXT("dismiss")) || NameStr.Contains(TEXT("reject")) || NameStr.Contains(TEXT("refuse")))
	{
		AnimPath = TEXT("/Game/Combat/Animations/Gestures/MM_Dismissing_Gesture.MM_Dismissing_Gesture");
	}
	else if (NameStr.Contains(TEXT("point")) || NameStr.Contains(TEXT("gate")) || NameStr.Contains(TEXT("pass")))
	{
		AnimPath = TEXT("/Game/Combat/Animations/Gestures/MM_Pointing_Gesture.MM_Pointing_Gesture");
	}
	else if (NameStr.Contains(TEXT("pain")) || NameStr.Contains(TEXT("panic")) || NameStr.Contains(TEXT("scared")) || NameStr.Contains(TEXT("threaten")))
	{
		AnimPath = TEXT("/Game/Combat/Animations/Gestures/MM_Pain_Gesture.MM_Pain_Gesture");
	}
	else if (NameStr.Contains(TEXT("bow")) || NameStr.Contains(TEXT("formal")))
	{
		AnimPath = TEXT("/Game/Combat/Animations/Gestures/MM_Quick_Formal_Bow.MM_Quick_Formal_Bow");
	}
	else
	{
		AnimPath = TEXT("/Game/Combat/Animations/Gestures/MM_Talking.MM_Talking");
	}

	if (UAnimSequence* AnimSeq = LoadObject<UAnimSequence>(nullptr, *AnimPath))
	{
		GetMesh()->GetAnimInstance()->PlaySlotAnimationAsDynamicMontage(
			AnimSeq, FName(TEXT("DefaultSlot")), 0.15f, 0.20f, PlayRate);
		UE_LOG(LogCW, Log, TEXT("[NPC Gesture] %s 成功播放表演动画: %s (速率: %.2f)"),
			*NPCID.ToString(), *AnimPath, PlayRate);
		return true;
	}
	return false;
}

UAnimSequenceBase* ACWNPCCharacter::GetPeacefulIdleAnimation() const
{
	const bool bIsGuard = NPCID.ToString().Contains(TEXT("Guard")) ||
		(SpecialStats && SpecialStats->FactionTag.MatchesTag(FGameplayTag::RequestGameplayTag(TEXT("Faction.Guard"), false)));

	// 阵营为卫兵且处于站岗待命状态时，播放严谨挺拔的哨兵站姿 MM_Standing_Idle_3
	if (bIsGuard)
	{
		static UAnimSequence* GuardIdleSeq = LoadObject<UAnimSequence>(
			nullptr, TEXT("/Game/Combat/Animations/Sword/MM_Standing_Idle_3.MM_Standing_Idle_3"));
		return GuardIdleSeq;
	}

	// 平民、商人、黑市掮客：返回 nullptr，使 DefaultSlot 留空，由 ABP_Unarmed (BS_Idle_Walk_Run) 原生驱动松弛呼吸的 MM_Idle
	return nullptr;
}
