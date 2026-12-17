// Copyright CausalWorld Project. All Rights Reserved.

#include "Character/CWCharacter.h"
#include "Character/CWInputConfigDataAsset.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "Character/CWLocomotionComponent.h"
#include "Character/CWCharacterAnimSetDataAsset.h"
#include "Core/CWProjectSettings.h"
#include "Character/CWCharacterDebugLibrary.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWTargetingComponent.h"
#include "Core/CWSaveManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "EngineUtils.h"
#include "Simulation/CWWorldSimulation.h"
#include "Character/CWNPCCharacter.h"
#include "Interaction/CWInteractionComponent.h"
#include "Inventory/CWItemActor.h"
#include "Core/CWHUD.h"
#include "Core/CWGameModeBase.h"
#include "Simulation/CWWorldState.h"
#include "Core/CWLog.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimInstance.h"
#include "Combat/CWWeaponDataAsset.h"
#include "Kismet/GameplayStatics.h"

static FAutoConsoleCommand CCmdSetWalkSpeed(
	TEXT("cw.SetWalkSpeed"),
	TEXT("设置玩家步行基础速度 (cm/s). 示例: cw.SetWalkSpeed 220"),
	FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
	{
		if (Args.Num() > 0)
		{
			const float Val = FCString::Atof(*Args[0]);
			if (Val > 0.0f && GEngine)
			{
				for (const FWorldContext& Context : GEngine->GetWorldContexts())
				{
					if (UWorld* World = Context.World())
					{
						if (APlayerController* PC = World->GetFirstPlayerController())
						{
							if (ACWCharacter* CWChar = Cast<ACWCharacter>(PC->GetPawn()))
							{
								CWChar->SetWalkSpeed(Val);
								break;
							}
						}
					}
				}
			}
		}
	})
);

static FAutoConsoleCommand CCmdSetJogSpeed(
	TEXT("cw.SetJogSpeed"),
	TEXT("设置玩家慢跑基础速度 (cm/s). 示例: cw.SetJogSpeed 480"),
	FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
	{
		if (Args.Num() > 0)
		{
			const float Val = FCString::Atof(*Args[0]);
			if (Val > 0.0f && GEngine)
			{
				for (const FWorldContext& Context : GEngine->GetWorldContexts())
				{
					if (UWorld* World = Context.World())
					{
						if (APlayerController* PC = World->GetFirstPlayerController())
						{
							if (ACWCharacter* CWChar = Cast<ACWCharacter>(PC->GetPawn()))
							{
								CWChar->SetJogSpeed(Val);
								break;
							}
						}
					}
				}
			}
		}
	})
);

static FAutoConsoleCommand CCmdSetCrouchSpeed(
	TEXT("cw.SetCrouchSpeed"),
	TEXT("设置玩家潜行基础速度 (cm/s). 示例: cw.SetCrouchSpeed 160"),
	FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
	{
		if (Args.Num() > 0)
		{
			const float Val = FCString::Atof(*Args[0]);
			if (Val > 0.0f && GEngine)
			{
				for (const FWorldContext& Context : GEngine->GetWorldContexts())
				{
					if (UWorld* World = Context.World())
					{
						if (APlayerController* PC = World->GetFirstPlayerController())
						{
							if (ACWCharacter* CWChar = Cast<ACWCharacter>(PC->GetPawn()))
							{
								CWChar->SetCrouchSpeed(Val);
								break;
							}
						}
					}
				}
			}
		}
	})
);

static FAutoConsoleCommand CCmdToggleWalk(
	TEXT("cw.ToggleWalk"),
	TEXT("切换玩家步行/慢跑状态"),
	FConsoleCommandDelegate::CreateLambda([]()
	{
		if (GEngine)
		{
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				if (UWorld* World = Context.World())
				{
					if (APlayerController* PC = World->GetFirstPlayerController())
					{
						if (ACWCharacter* CWChar = Cast<ACWCharacter>(PC->GetPawn()))
						{
							CWChar->ToggleWalkRun();
							break;
						}
					}
				}
			}
		}
	})
);


ACWCharacter::ACWCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	// 1. 初始化胶囊体碰撞：半径 42cm，半高 96cm，碰撞预设设为 Pawn
	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);
	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));

	// 2. 玩家视角与移动解耦：禁止角色直接跟随控制器旋转（保持越肩自由度）
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// 3. 移动组件参数配置：移动方向即朝向，转动角速率 540 deg/s，跳跃初速度 500
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	GetCharacterMovement()->JumpZVelocity = 500.0f;
	GetCharacterMovement()->AirControl = 0.2f;
	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
	GetCharacterMovement()->SetCrouchedHalfHeight(56.0f);
	GetCharacterMovement()->bCrouchMaintainsBaseLocation = true;
	GetCharacterMovement()->MaxWalkSpeedCrouched = 180.0f;

	// 4. 越肩弹簧臂 (CameraBoom)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 350.0f;
	CameraBoom->SocketOffset = FVector(0.f, 45.f, 55.f); // 越肩偏移：右偏 45cm，抬高 55cm
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = false;

	// 5. 跟随摄像机 (FollowCamera)
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// 6. 交互探测组件 (InteractionComponent)
	InteractionComponent = CreateDefaultSubobject<UCWInteractionComponent>(TEXT("InteractionComponent"));
	InteractionComponent->TraceDistance = 400.0f;      // 400cm 视线探测
	InteractionComponent->MagneticSnapRadius = 50.0f;   // 50cm 磁吸对齐半径
	InteractionComponent->MagneticSnapMaxAngle = 15.0f; // 15度视锥对齐角

	// 7. SPECIAL 核心属性组件 (SpecialStats)
	SpecialStats = CreateDefaultSubobject<UCWSpecialStatsComponent>(TEXT("SpecialStats"));
	SpecialStats->NPCGuid = FGuid::NewGuid();
	SpecialStats->RoleName = FName(TEXT("Player"));
	SpecialStats->Strength = 6;
	SpecialStats->Perception = 6;
	SpecialStats->Endurance = 6;
	SpecialStats->Charisma = 6;
	SpecialStats->Intelligence = 6;
	SpecialStats->Agility = 6;
	SpecialStats->Luck = 6;
	// 初始分配口才点数：派生 Speech = 2 + (Charisma*2) + (Luck/2) + LevelUp = 2 + 12 + 3 + 15 = 32
	SpecialStats->SkillLevelUpPoints.Add(FName(TEXT("Speech")), 15);
	SpecialStats->CurrentHealth = SpecialStats->GetMaxHealth();
	SpecialStats->CurrentActionPoints = SpecialStats->GetMaxActionPoints();

	// 8. 白盒角色躯干网格体 (AvatarMesh)
	AvatarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AvatarMesh"));
	AvatarMesh->SetupAttachment(RootComponent);
	AvatarMesh->SetRelativeLocation(FVector(0.f, 0.f, 0.f));
	AvatarMesh->SetRelativeScale3D(FVector(0.85f, 0.85f, 1.92f));
	AvatarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// 白盒网格不再构造期硬编码加载：BeginPlay 时由 UCWProjectSettings::ResolveWhiteboxMesh 注入

	// 9. 白盒近战武器网格体 (MeleeWeaponMesh，仅用于纯胶囊几何白盒模式，默认隐藏)
	MeleeWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeleeWeaponMesh"));
	MeleeWeaponMesh->SetupAttachment(AvatarMesh);
	MeleeWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeleeWeaponMesh->SetVisibility(false);

	// 10. 类魂战斗组件 (CombatComponent)
	EquippedWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EquippedWeaponMesh"));
	// 注意：SKM_Manny_Simple 骨架默认并不提供 hand_r_socket（仅有 hand_r 骨骼），
	// 若直接挂 hand_r_socket 会挂接失败并使武器代理停留在网格体原点（脚底），进而使徒手扫掠判定全面失效。
	EquippedWeaponMesh->SetupAttachment(GetMesh(), FName(TEXT("hand_r")));
	EquippedWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// 规范骨骼网格体初始相对坐标与朝向 (96cm 胶囊体半高匹配 Z=-96cm，ECC_Visibility 忽略自身以避免 FootIK 自碰撞)
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -96.f));
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	GetMesh()->SetCollisionObjectType(ECC_Pawn);
	GetMesh()->SetCollisionResponseToAllChannels(ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	GetMesh()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	CombatComponent = CreateDefaultSubobject<UCWCombatComponent>(TEXT("CombatComponent"));

	// 动作资产（闪避/格挡/连招/受击/死亡/动画蓝图/默认招式）统一由 UCWCharacterAnimSetDataAsset 提供，
	// BeginPlay -> ApplyProjectAnimSet() 一次性解析；构造期零 ConstructorHelpers、零同步资产加载。

	// 11. 目标锁定镜头组件 (TargetingComponent)
	TargetingComponent = CreateDefaultSubobject<UCWTargetingComponent>(TEXT("TargetingComponent"));

	// 11.5 移动与潜行姿态组件 (LocomotionComponent)
	LocomotionComponent = CreateDefaultSubobject<UCWLocomotionComponent>(TEXT("LocomotionComponent"));

	// 12. 移动与姿态动画蓝图类（ABP_Unarmed / ABP_Crouch）由 ApplyProjectAnimSet() 从动作集注入。
}

void ACWCharacter::ApplyProjectAnimSet()
{
	const UCWProjectSettings* Settings = UCWProjectSettings::Get();
	if (!Settings)
	{
		return;
	}

	// 1) 白盒占位网格（原先在构造函数里硬编码 /Engine/BasicShapes/Cylinder）
	if (UStaticMesh* CylinderMesh = Settings->ResolveWhiteboxMesh(ECWWhiteboxShape::Cylinder))
	{
		if (AvatarMesh && !AvatarMesh->GetStaticMesh())
		{
			AvatarMesh->SetStaticMesh(CylinderMesh);
		}
		if (MeleeWeaponMesh && !MeleeWeaponMesh->GetStaticMesh())
		{
			MeleeWeaponMesh->SetStaticMesh(CylinderMesh);
		}
	}

	// 2) 角色基础动作集
	const UCWCharacterAnimSetDataAsset* AnimSet = Settings->ResolveCharacterAnimSet();
	if (!AnimSet)
	{
		UE_LOG(LogCW, Warning,
			TEXT("[CWCharacter] 未配置 CharacterAnimSet（Project Settings -> Game -> CausalWorld），动作与招式将沿用蓝图内配置。"));
		return;
	}

	if (CombatComponent)
	{
		CombatComponent->ApplyAnimSetDefaults(AnimSet);
	}

	if (!UnarmedAnimBPClass && !AnimSet->UnarmedAnimBPClass.IsNull())
	{
		UnarmedAnimBPClass = AnimSet->UnarmedAnimBPClass.LoadSynchronous();
	}
	if (!CrouchAnimBPClass && !AnimSet->CrouchAnimBPClass.IsNull())
	{
		CrouchAnimBPClass = AnimSet->CrouchAnimBPClass.LoadSynchronous();
	}
	if (!DefaultMovesetAsset && !AnimSet->DefaultMoveset.IsNull())
	{
		DefaultMovesetAsset = AnimSet->DefaultMoveset.LoadSynchronous();
	}
}

void ACWCharacter::BeginPlay()
{
	Super::BeginPlay();

	// 0. 应用 L1/L2 配置层的角色基础动作集（动作序列 / 蒙太奇 / 动画蓝图 / 默认招式 / 白盒网格）
	ApplyProjectAnimSet();

	// 强制对齐骨骼网格体相对坐标，防止蓝图 CDO 历史序列化偏移导致脚底陷地或悬空
	if (GetMesh())
	{
		GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -96.f));
		GetMesh()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	}

	// 视口输入焦点强制捕获：杜绝新窗口首次启动时因控制台抢占焦点导致的 WASD 移动无效
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->bShowMouseCursor = false;
		FInputModeGameOnly InputMode;
		InputMode.SetConsumeCaptureMouseDown(false);
		PC->SetInputMode(InputMode);
		RegisterEnhancedInputMappingContext(PC);
	}

	// 自动骨骼模型适配：若挂载了真实角色模型 (如 Paladin)，自动隐藏白模圆柱体与外挂圆柱武器
	if (GetMesh() && GetMesh()->GetSkeletalMeshAsset())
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
	}

	// 动态着色：玩家角色默认设定为科技蓝 (0.2, 0.5, 0.85)
	if (AvatarMesh)
	{
		UMaterialInstanceDynamic* DynMat = AvatarMesh->CreateAndSetMaterialInstanceDynamic(0);
		if (DynMat)
		{
			DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.5f, 0.85f));
		}
	}

	// ===== 战斗组件初始化：指针自愈 → 精力特化 → 武器数据资产装配 =====
	// 组件指针自愈：蓝图 CDO 在类重命名 / CoreRedirects 重定向后可能把 CombatComponent 序列化为空指针，
	// 但组件本体依然存在于组件列表中 —— 这会导致鼠标左键与 X 键输入找不到战斗组件而完全静默失效。
	if (!CombatComponent)
	{
		CombatComponent = FindComponentByClass<UCWCombatComponent>();
		UE_LOG(LogCW, Warning, TEXT("[Combat] 角色 CombatComponent 指针为空（蓝图序列化残留），已按组件类自动回查修复。"));
	}

	if (CombatComponent)
	{
		// 玩家角色耐力数值特化：提升精力上限与极速回精，大幅降低耐力门槛便于测试连招
		CombatComponent->MaxStamina = 200.0f;
		CombatComponent->CurrentStamina = 200.0f;
		CombatComponent->StaminaRegenRate = 65.0f;
		CombatComponent->StaminaRegenDelay = 0.35f;
		CombatComponent->DodgeStaminaCost = 16.0f;
		CombatComponent->ParryStaminaCost = 10.0f;

		CombatComponent->OnWeaponEquipped.AddDynamic(this, &ACWCharacter::HandleWeaponEquipped);

		// 动作系统极简解耦：开局 100% 默认锁定纯徒手搏击招式体系 (DA_MannyCombat)
		// 物理武器挂载已剥离解耦（详见 docs/02_工程执行/武器系统剥离与重新装载指南.md）
		AvailableWeapons.Empty();
		if (DefaultMovesetAsset)
		{
			AvailableWeapons.Add(DefaultMovesetAsset);
		}
		CurrentWeaponIndex = 0;

		UCWWeaponDataAsset* WeaponToEquip = DefaultMovesetAsset ? DefaultMovesetAsset : (AvailableWeapons.Num() > 0 ? AvailableWeapons[0] : nullptr);
		if (WeaponToEquip)
		{
			CombatComponent->EquipWeapon(WeaponToEquip);
		}
		else
		{
			UE_LOG(LogCW, Error, TEXT("[Combat] 玩家角色未能装配任何徒手招式资产！"));
		}

		// 战斗就绪自检日志：一眼确认"武器数据资产 / 轻击招式表 / 重击蒙太奇 / 骨骼网格体"四项是否齐备
		UE_LOG(LogCW, Log,
			TEXT("[Combat] 玩家战斗就绪自检: 武器=%s | 轻击招式表=%d 段 | 重击蒙太奇=%s | 骨骼网格体=%s"),
			CombatComponent->GetCurrentWeapon() ? *CombatComponent->GetCurrentWeapon()->GetName() : TEXT("NONE"),
			CombatComponent->LightAttackCombo.Num(),
			CombatComponent->HeavyAttack.Montage ? *CombatComponent->HeavyAttack.Montage->GetName() : TEXT("NONE"),
			(GetMesh() && GetMesh()->GetSkeletalMeshAsset()) ? TEXT("已挂载") : TEXT("缺失"));

		UpdateLocomotionAnimInstance();
	}

	if (MeleeWeaponMesh)
	{
		UMaterialInstanceDynamic* WepMat = MeleeWeaponMesh->CreateAndSetMaterialInstanceDynamic(0);
		if (WepMat)
		{
			WepMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.92f, 1.0f));
		}
	}

	// 初始化世界里程碑事实状态校验与单写者玩家生命同步
	if (UWorld* MyWorld = GetWorld())
	{
		if (ACWGameModeBase* GM = MyWorld->GetAuthGameMode<ACWGameModeBase>())
		{
			if (SpecialStats && GM->WorldState)
			{
				const FName PlayerID(TEXT("Player"));
				if (GM->WorldState->HasEntityHealth(PlayerID))
				{
					SpecialStats->CurrentHealth = GM->WorldState->GetEntityHealth(PlayerID, SpecialStats->GetMaxHealth());
				}
				else
				{
					SpecialStats->CurrentHealth = SpecialStats->GetMaxHealth();
					if (GM->WorldSimulation)
					{
						GM->WorldSimulation->SyncEntityHealth(PlayerID, SpecialStats->CurrentHealth);
					}
				}
				SpecialStats->OnSpecialStatsChanged.Broadcast();
			}
		}
	}

	// 视口焦点与输入捕获保障：确保在独立游戏视口 (-game) 下鼠标与键盘输入立即直通游戏视口
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->bShowMouseCursor = false;
		FInputModeGameOnly InputMode;
		InputMode.SetConsumeCaptureMouseDown(false);
		PC->SetInputMode(InputMode);
	}
}

void ACWCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	if (APlayerController* PC = Cast<APlayerController>(NewController))
	{
		PC->bShowMouseCursor = false;
		FInputModeGameOnly InputMode;
		InputMode.SetConsumeCaptureMouseDown(false);
		PC->SetInputMode(InputMode);
		RegisterEnhancedInputMappingContext(PC);
	}
}

void ACWCharacter::PostLoad()
{
	Super::PostLoad();

	// 蓝图 CDO 序列化自愈：若蓝图资产历史序列化了 nullptr，按组件类回查挂接，保证编辑器 Details 面板正常展示配置项
	if (!CombatComponent)
	{
		CombatComponent = FindComponentByClass<UCWCombatComponent>();
	}
}

void ACWCharacter::RegisterEnhancedInputMappingContext(APlayerController* PC)
{
	const UCWProjectSettings* Settings = UCWProjectSettings::Get();
	if (!PC || !Settings || !Settings->bUseEnhancedInput)
	{
		return;
	}
	const UCWInputConfigDataAsset* Config = Settings->ResolveInputConfig();
	if (!Config || !Config->DefaultMappingContext)
	{
		return;
	}
	if (ULocalPlayer* LP = PC->GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			InputSubsystem->RemoveMappingContext(Config->DefaultMappingContext);
			InputSubsystem->AddMappingContext(Config->DefaultMappingContext, Config->DefaultMappingPriority);
			UE_LOG(LogCW, Log, TEXT("[CWInput] Enhanced Input IMC registered: %s (Priority=%d)"),
				*GetNameSafe(Config->DefaultMappingContext), Config->DefaultMappingPriority);
		}
	}
}

bool ACWCharacter::TryBindEnhancedInput(UInputComponent* PlayerInputComponent)
{
	const UCWProjectSettings* Settings = UCWProjectSettings::Get();
	if (!Settings || !Settings->bUseEnhancedInput)
	{
		return false;
	}
	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	const UCWInputConfigDataAsset* Config = Settings->ResolveInputConfig();
	if (!EIC || !Config)
	{
		return false;
	}

	auto BindTriggered = [this, EIC](const UInputAction* Action, void (ACWCharacter::*Func)())
	{
		if (Action)
		{
			EIC->BindAction(Action, ETriggerEvent::Started, this, Func);
		}
	};

	if (Config->IA_Move)
	{
		EIC->BindAction(Config->IA_Move, ETriggerEvent::Triggered, this, &ACWCharacter::HandleEnhancedMove);
	}
	if (Config->IA_Look)
	{
		EIC->BindAction(Config->IA_Look, ETriggerEvent::Triggered, this, &ACWCharacter::HandleEnhancedLook);
	}

	BindTriggered(Config->IA_ToggleStealth, &ACWCharacter::ToggleStealthMode);
	BindTriggered(Config->IA_ToggleWalkRun, &ACWCharacter::ToggleWalkRun);
	BindTriggered(Config->IA_SpeedDecrease, &ACWCharacter::OnSpeedDecreaseKey);
	BindTriggered(Config->IA_SpeedIncrease, &ACWCharacter::OnSpeedIncreaseKey);

	BindTriggered(Config->IA_Attack, &ACWCharacter::OnLeftClick);
	BindTriggered(Config->IA_HeavyAttack, &ACWCharacter::OnHeavyAttack);
	if (Config->IA_Block)
	{
		EIC->BindAction(Config->IA_Block, ETriggerEvent::Started, this, &ACWCharacter::OnStartBlock);
		EIC->BindAction(Config->IA_Block, ETriggerEvent::Completed, this, &ACWCharacter::OnStopBlock);
		EIC->BindAction(Config->IA_Block, ETriggerEvent::Canceled, this, &ACWCharacter::OnStopBlock);
	}
	BindTriggered(Config->IA_Parry, &ACWCharacter::OnParry);
	BindTriggered(Config->IA_Dodge, &ACWCharacter::OnDodgeRoll);
	BindTriggered(Config->IA_LockOn, &ACWCharacter::OnToggleLockOn);
	BindTriggered(Config->IA_WeaponArt, &ACWCharacter::OnWeaponArt);
	BindTriggered(Config->IA_SwapWeapon, &ACWCharacter::OnSwapWeapon);

	BindTriggered(Config->IA_Interact, &ACWCharacter::OnInteract);
	BindTriggered(Config->IA_DropItem, &ACWCharacter::OnDropItem);
	BindTriggered(Config->IA_ToggleInventory, &ACWCharacter::OnToggleInventory);
	BindTriggered(Config->IA_ToggleCharacterSheet, &ACWCharacter::OnToggleCharacterSheet);
	BindTriggered(Config->IA_ToggleJournal, &ACWCharacter::OnToggleJournal);
	BindTriggered(Config->IA_CloseMenu, &ACWCharacter::OnKeyEscape);
	BindTriggered(Config->IA_DialogueChoice1, &ACWCharacter::OnKeyOne);
	BindTriggered(Config->IA_DialogueChoice2, &ACWCharacter::OnKeyTwo);
	BindTriggered(Config->IA_DialogueChoice3, &ACWCharacter::OnKeyThree);
	BindTriggered(Config->IA_DialogueChoice4, &ACWCharacter::OnKeyFour);
	BindTriggered(Config->IA_ScrollUp, &ACWCharacter::OnMouseScrollUp);
	BindTriggered(Config->IA_ScrollDown, &ACWCharacter::OnMouseScrollDown);

	BindTriggered(Config->IA_QuickSave, &ACWCharacter::QuickSaveGame);
	BindTriggered(Config->IA_QuickLoad, &ACWCharacter::QuickLoadGame);
	BindTriggered(Config->IA_ToggleTelemetry, &ACWCharacter::OnToggleCausalTelemetry);
	BindTriggered(Config->IA_TogglePerceptionDebug, &ACWCharacter::OnTogglePerceptionDebug);
	BindTriggered(Config->IA_ToggleCombatDebug, &ACWCharacter::OnToggleCombatDebug);
	BindTriggered(Config->IA_ToggleSlomo, &ACWCharacter::OnToggleSlomo);

	UE_LOG(LogCW, Log, TEXT("[CWInput] Enhanced Input bound via %s"), *GetNameSafe(Config));
	return true;
}

void ACWCharacter::HandleEnhancedMove(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (!FMath::IsNearlyZero(Axis.Y))
	{
		MoveForward(Axis.Y);
	}
	if (!FMath::IsNearlyZero(Axis.X))
	{
		MoveRight(Axis.X);
	}
}

void ACWCharacter::HandleEnhancedLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (!FMath::IsNearlyZero(Axis.X))
	{
		Turn(Axis.X);
	}
	if (!FMath::IsNearlyZero(Axis.Y))
	{
		LookUp(Axis.Y);
	}
}

void ACWCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (TryBindEnhancedInput(PlayerInputComponent))
	{
		return;
	}

	// 轴映射：WASD 移动与鼠标视口旋转
	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &ACWCharacter::MoveForward);
	PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &ACWCharacter::MoveRight);
	PlayerInputComponent->BindAxis(TEXT("Turn"), this, &ACWCharacter::Turn);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &ACWCharacter::LookUp);

	// 按键绑定：支持暂停状态下触发 (bExecuteWhenPaused = true)，用于模态 UI 窗口导航
	PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &ACWCharacter::OnInteract).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::R, IE_Pressed, this, &ACWCharacter::OnDropItem).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::I, IE_Pressed, this, &ACWCharacter::OnToggleInventory).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::K, IE_Pressed, this, &ACWCharacter::OnToggleCharacterSheet).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::J, IE_Pressed, this, &ACWCharacter::OnToggleJournal).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ACWCharacter::OnToggleInventory).bExecuteWhenPaused = true;

	// 对话通道数字键快速选择
	PlayerInputComponent->BindKey(EKeys::One, IE_Pressed, this, &ACWCharacter::OnKeyOne).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ACWCharacter::OnKeyTwo).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ACWCharacter::OnKeyThree).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::Four, IE_Pressed, this, &ACWCharacter::OnKeyFour).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ACWCharacter::OnKeyEscape).bExecuteWhenPaused = true;

	// 鼠标滚轮翻页
	PlayerInputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ACWCharacter::OnMouseScrollUp).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ACWCharacter::OnMouseScrollDown).bExecuteWhenPaused = true;

	// 调试与存档快捷键（采用避开引擎视口 F1-F8 快捷键的常规字符键：G=慢放, B=战斗碰撞盒, N=感知范围）
	// 双通道绑定（ActionMapping + BindKey）配合 100ms 去抖，确保在任何输入模式下 100% 触发且绝不重复翻转
	PlayerInputComponent->BindAction(TEXT("ToggleCombatDebug"), IE_Pressed, this, &ACWCharacter::OnToggleCombatDebug);
	PlayerInputComponent->BindAction(TEXT("ToggleSlomo"), IE_Pressed, this, &ACWCharacter::OnToggleSlomo);
	PlayerInputComponent->BindAction(TEXT("TogglePerceptionDebug"), IE_Pressed, this, &ACWCharacter::OnTogglePerceptionDebug);

	PlayerInputComponent->BindKey(EKeys::G, IE_Pressed, this, &ACWCharacter::OnToggleSlomo).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::B, IE_Pressed, this, &ACWCharacter::OnToggleCombatDebug).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::N, IE_Pressed, this, &ACWCharacter::OnTogglePerceptionDebug).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::F5, IE_Pressed, this, &ACWCharacter::QuickSaveGame).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::F8, IE_Pressed, this, &ACWCharacter::OnToggleCausalTelemetry).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::F9, IE_Pressed, this, &ACWCharacter::QuickLoadGame).bExecuteWhenPaused = true;

	// 潜行模式按键绑定 (C / Left Control)
	PlayerInputComponent->BindKey(EKeys::C, IE_Pressed, this, &ACWCharacter::ToggleStealthMode);
	PlayerInputComponent->BindKey(EKeys::LeftControl, IE_Pressed, this, &ACWCharacter::ToggleStealthMode);

	// 移动模式切换与手动调速按键 (CapsLock 步行/慢跑，[ 调低移速 / ] 调高移速)
	PlayerInputComponent->BindKey(EKeys::CapsLock, IE_Pressed, this, &ACWCharacter::ToggleWalkRun);
	PlayerInputComponent->BindKey(EKeys::LeftBracket, IE_Pressed, this, &ACWCharacter::OnSpeedDecreaseKey);
	PlayerInputComponent->BindKey(EKeys::RightBracket, IE_Pressed, this, &ACWCharacter::OnSpeedIncreaseKey);

	// ===== 类魂战斗按键 =====
	// 【重要】只允许「Action 映射」与「物理按键」其中之一绑定同一个键！
	// UPlayerInput::ProcessInputStack 会先把 ActionMappings 派生的 chord 与 KeyBindings 派生的 chord
	// 一起塞进 FoundChords 再统一派发，二者互不消费 —— 双绑必然导致"按一下左键出两刀"。
	// 本项目全部战斗键位已在 Config/DefaultInput.ini 中注册 ActionMapping，故统一走 Action 通道。
	PlayerInputComponent->BindAction(TEXT("Attack"), IE_Pressed, this, &ACWCharacter::OnLeftClick);

	PlayerInputComponent->BindAction(TEXT("LockOn"), IE_Pressed, this, &ACWCharacter::OnToggleLockOn);

	PlayerInputComponent->BindAction(TEXT("Block"), IE_Pressed, this, &ACWCharacter::OnStartBlock);
	PlayerInputComponent->BindAction(TEXT("Block"), IE_Released, this, &ACWCharacter::OnStopBlock);

	PlayerInputComponent->BindAction(TEXT("Parry"), IE_Pressed, this, &ACWCharacter::OnParry);

	PlayerInputComponent->BindAction(TEXT("Dodge"), IE_Pressed, this, &ACWCharacter::OnDodgeRoll);

	PlayerInputComponent->BindAction(TEXT("HeavyAttack"), IE_Pressed, this, &ACWCharacter::OnHeavyAttack);

	PlayerInputComponent->BindAction(TEXT("WeaponArt"), IE_Pressed, this, &ACWCharacter::OnWeaponArt);

	PlayerInputComponent->BindAction(TEXT("SwapWeapon"), IE_Pressed, this, &ACWCharacter::OnSwapWeapon);
}

void ACWCharacter::MoveForward(float Value)
{
	if (IsInputBlockedForUI()) return;

	// 攻击招式执行中锁定移动输入，杜绝攻击动画与收招硬直期间滑步、人物漂移
	if (CombatComponent)
	{
		const ECWCombatActionState State = CombatComponent->CurrentCombatState;
		if (State == ECWCombatActionState::Windup ||
			State == ECWCombatActionState::ActiveDamage ||
			State == ECWCombatActionState::Executing ||
			State == ECWCombatActionState::Recovery ||
			State == ECWCombatActionState::Parrying ||
			State == ECWCombatActionState::Staggered ||
			State == ECWCombatActionState::PoiseBroken)
		{
			return;
		}
	}

	if ((Controller != nullptr) && (Value != 0.0f))
	{
		const FRotator Rotation = Controller->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);
		const FVector Direction = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		AddMovementInput(Direction, Value);
	}
}

void ACWCharacter::MoveRight(float Value)
{
	if (IsInputBlockedForUI()) return;

	// 攻击招式执行中锁定移动输入，杜绝攻击动画与收招硬直期间滑步、人物漂移
	if (CombatComponent)
	{
		const ECWCombatActionState State = CombatComponent->CurrentCombatState;
		if (State == ECWCombatActionState::Windup ||
			State == ECWCombatActionState::ActiveDamage ||
			State == ECWCombatActionState::Executing ||
			State == ECWCombatActionState::Recovery ||
			State == ECWCombatActionState::Parrying ||
			State == ECWCombatActionState::Staggered ||
			State == ECWCombatActionState::PoiseBroken)
		{
			return;
		}
	}

	if ((Controller != nullptr) && (Value != 0.0f))
	{
		const FRotator Rotation = Controller->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);
		const FVector Direction = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
		AddMovementInput(Direction, Value);
	}
}

void ACWCharacter::Turn(float Value)
{
	if (IsInputBlockedForUI()) return;
	AddControllerYawInput(Value);
}

void ACWCharacter::LookUp(float Value)
{
	if (IsInputBlockedForUI()) return;
	AddControllerPitchInput(Value);
}

bool ACWCharacter::IsInputBlockedForUI() const
{
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ACWHUD* AIHUD = Cast<ACWHUD>(PC->GetHUD()))
		{
			if (AIHUD->IsAnyModalOpen())
			{
				return true;
			}
		}
	}
	return false;
}

void ACWCharacter::NotifyUIClosed()
{
	LastUIClosedTimestamp = FPlatformTime::Seconds();
}

void ACWCharacter::OnInteract()
{
	// 250ms 防误触防抖动
	if (FPlatformTime::Seconds() - LastUIClosedTimestamp < 0.25)
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;

	// 若当前有模态 UI 开启，按 [E] 优先关闭对应模态窗口
	if (AIHUD)
	{
		if (AIHUD->IsQuestLogOpen())
		{
			AIHUD->CloseQuestLog();
			UE_LOG(LogCW, Log, TEXT("[Player] Key [E] closed quest log."));
			return;
		}
		else if (AIHUD->IsReadingDocumentOpen())
		{
			AIHUD->CloseDocumentReader();
			UE_LOG(LogCW, Log, TEXT("[Player] Key [E] closed document reader modal."));
			return;
		}
		else if (AIHUD->IsPickpocketOpen())
		{
			AIHUD->ClosePickpocketing();
			UE_LOG(LogCW, Log, TEXT("[Player] Key [E] closed pickpocket modal."));
			return;
		}
		if (AIHUD->IsLootingOpen())
		{
			AIHUD->CloseLooting();
			UE_LOG(LogCW, Log, TEXT("[Player] Key [E] closed looting modal."));
			return;
		}
		if (AIHUD->IsPauseMenuOpen())
		{
			AIHUD->ClosePauseMenu();
			UE_LOG(LogCW, Log, TEXT("[Player] Key [E] closed pause menu."));
			return;
		}
		if (AIHUD->IsDialogueOpen())
		{
			AIHUD->CloseDialogue();
			UE_LOG(LogCW, Log, TEXT("[Player] Key [E] closed dialogue modal."));
			return;
		}
		if (AIHUD->IsInventoryOpen())
		{
			AIHUD->CloseInventory();
			UE_LOG(LogCW, Log, TEXT("[Player] Key [E] closed inventory modal."));
			return;
		}
	}

	// 触发空间视线交互探测
	if (InteractionComponent)
	{
		bool bSuccess = InteractionComponent->TryInteract();
		UE_LOG(LogCW, Log, TEXT("[Player] Key [E] pressed -> Interaction result: %s"), bSuccess ? TEXT("SUCCESS") : TEXT("NONE"));
	}
}

void ACWCharacter::OnKeyOne()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD && AIHUD->IsDialogueOpen())
	{
		AIHUD->ExecuteChannelOption(1);
		UE_LOG(LogCW, Log, TEXT("[Player] Selected Channel 1 in dialogue."));
	}
}

void ACWCharacter::OnKeyTwo()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD && AIHUD->IsDialogueOpen())
	{
		AIHUD->ExecuteChannelOption(2);
		UE_LOG(LogCW, Log, TEXT("[Player] Selected Channel 2 in dialogue."));
	}
}

void ACWCharacter::OnKeyThree()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD && AIHUD->IsDialogueOpen())
	{
		AIHUD->ExecuteChannelOption(3);
		UE_LOG(LogCW, Log, TEXT("[Player] Selected Channel 3 in dialogue."));
	}
}

void ACWCharacter::OnKeyFour()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD && AIHUD->IsDialogueOpen())
	{
		AIHUD->ExecuteChannelOption(4);
		UE_LOG(LogCW, Log, TEXT("[Player] Selected Option 4 in dialogue."));
	}
}

void ACWCharacter::OnKeyEscape()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD)
	{
		if (AIHUD->IsQuestLogOpen())
		{
			AIHUD->CloseQuestLog();
			UE_LOG(LogCW, Log, TEXT("[Player] Key [Escape] closed quest log."));
			return;
		}
		else if (AIHUD->IsReadingDocumentOpen())
		{
			AIHUD->CloseDocumentReader();
			UE_LOG(LogCW, Log, TEXT("[Player] Key [Escape] closed document reader modal."));
			return;
		}
		else if (AIHUD->IsPickpocketOpen())
		{
			AIHUD->ClosePickpocketing();
			UE_LOG(LogCW, Log, TEXT("[Player] Key [Escape] closed pickpocket modal."));
		}
		else if (AIHUD->IsLootingOpen())
		{
			AIHUD->CloseLooting();
			UE_LOG(LogCW, Log, TEXT("[Player] Key [Escape] closed looting modal."));
		}
		else if (AIHUD->IsInventoryOpen())
		{
			AIHUD->CloseInventory();
			UE_LOG(LogCW, Log, TEXT("[Player] Key [Escape] closed inventory modal."));
		}
		else if (AIHUD->IsCharacterSheetOpen())
		{
			AIHUD->CloseCharacterSheet();
			UE_LOG(LogCW, Log, TEXT("[Player] Key [Escape] closed character sheet modal."));
		}
		else if (AIHUD->IsDialogueOpen())
		{
			AIHUD->CloseDialogue();
			UE_LOG(LogCW, Log, TEXT("[Player] Key [Escape] closed dialogue modal."));
		}
		else if (AIHUD->IsPauseMenuOpen())
		{
			AIHUD->ClosePauseMenu();
			UE_LOG(LogCW, Log, TEXT("[Player] Key [Escape] closed pause menu."));
		}
		else
		{
			AIHUD->OpenPauseMenu();
			UE_LOG(LogCW, Log, TEXT("[Player] Key [Escape] opened pause menu."));
		}
	}
}

void ACWCharacter::OnMouseScrollUp()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD && AIHUD->IsDialogueOpen())
	{
		AIHUD->ScrollDialogueOptions(-1);
	}
}

void ACWCharacter::OnMouseScrollDown()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD && AIHUD->IsDialogueOpen())
	{
		AIHUD->ScrollDialogueOptions(1);
	}
}

void ACWCharacter::OnToggleInventory()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD)
	{
		AIHUD->ToggleInventory();
	}
}

void ACWCharacter::OnToggleCharacterSheet()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD)
	{
		AIHUD->ToggleCharacterSheet();
	}
}

void ACWCharacter::OnToggleJournal()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD)
	{
		AIHUD->ToggleQuestLog();
	}
}

void ACWCharacter::OnToggleCausalTelemetry()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD)
	{
		AIHUD->ToggleCausalTelemetry();
	}
}


void ACWCharacter::QuickSaveGame()
{
	if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(this))
	{
		SaveMgr->QuickSave();
		return;
	}

	UWorld* World = GetWorld();
	if (!World) return;

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		UE_LOG(LogCW, Warning, TEXT("[QuickSave] WorldSimulation not ready"));
		return;
	}

	// 降级回退序列化
	FString DeltaJson;
	if (GM->WorldSimulation->ExportDeltaSave(DeltaJson))
	{
		FString SaveFilePath = FPaths::ProjectSavedDir() / TEXT("SaveGames/QuickSave.json");
		FFileHelper::SaveStringToFile(DeltaJson, *SaveFilePath);
	}
}

void ACWCharacter::QuickLoadGame()
{
	if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(this))
	{
		SaveMgr->QuickLoad();
		return;
	}

	UWorld* World = GetWorld();
	if (!World) return;

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		UE_LOG(LogCW, Warning, TEXT("[QuickLoad] WorldSimulation not ready"));
		return;
	}

	FString SaveFilePath = FPaths::ProjectSavedDir() / TEXT("SaveGames/QuickSave.json");
	FString DeltaJson;
	if (FFileHelper::LoadFileToString(DeltaJson, *SaveFilePath))
	{
		GM->WorldSimulation->ImportDeltaSave(DeltaJson);
	}
}

UCWLocomotionComponent* ACWCharacter::GetLocomotionComponent() const
{
	if (LocomotionComponent)
	{
		return LocomotionComponent;
	}
	return FindComponentByClass<UCWLocomotionComponent>();
}

// ==========================================
// 移动与潜行姿态转发（由 UCWLocomotionComponent 承载）
// ==========================================

void ACWCharacter::ToggleStealthMode() { if (UCWLocomotionComponent* L = GetLocomotionComponent()) { L->ToggleStealthMode(); } }
void ACWCharacter::SetStealthMode(bool bEnable) { if (UCWLocomotionComponent* L = GetLocomotionComponent()) { L->SetStealthMode(bEnable); } }
void ACWCharacter::UpdateStealthState(float DeltaTime) { if (UCWLocomotionComponent* L = GetLocomotionComponent()) { L->UpdateStealthState(DeltaTime); } }
void ACWCharacter::UpdateMovementConstraints() { if (UCWLocomotionComponent* L = GetLocomotionComponent()) { L->UpdateMovementConstraints(); } }
void ACWCharacter::ToggleWalkRun() { if (UCWLocomotionComponent* L = GetLocomotionComponent()) { L->ToggleWalkRun(); } }
void ACWCharacter::SetWalking(bool bEnable) { if (UCWLocomotionComponent* L = GetLocomotionComponent()) { L->SetWalking(bEnable); } }
void ACWCharacter::AdjustCurrentMovementSpeed(float DeltaSpeed) { if (UCWLocomotionComponent* L = GetLocomotionComponent()) { L->AdjustCurrentMovementSpeed(DeltaSpeed); } }
void ACWCharacter::OnSpeedDecreaseKey() { if (UCWLocomotionComponent* L = GetLocomotionComponent()) { L->OnSpeedDecreaseKey(); } }
void ACWCharacter::OnSpeedIncreaseKey() { if (UCWLocomotionComponent* L = GetLocomotionComponent()) { L->OnSpeedIncreaseKey(); } }
void ACWCharacter::SetWalkSpeed(float NewSpeed) { if (UCWLocomotionComponent* L = GetLocomotionComponent()) { L->SetWalkSpeed(NewSpeed); } }
void ACWCharacter::SetJogSpeed(float NewSpeed) { if (UCWLocomotionComponent* L = GetLocomotionComponent()) { L->SetJogSpeed(NewSpeed); } }
void ACWCharacter::SetCrouchSpeed(float NewSpeed) { if (UCWLocomotionComponent* L = GetLocomotionComponent()) { L->SetCrouchSpeed(NewSpeed); } }
void ACWCharacter::SetSpeedMultiplier(float NewMultiplier) { if (UCWLocomotionComponent* L = GetLocomotionComponent()) { L->SetSpeedMultiplier(NewMultiplier); } }
void ACWCharacter::ApplyRootMotionMode() { if (UCWLocomotionComponent* L = GetLocomotionComponent()) { L->ApplyRootMotionMode(); } }
void ACWCharacter::UpdateLocomotionAnimInstance() { if (UCWLocomotionComponent* L = GetLocomotionComponent()) { L->UpdateLocomotionAnimInstance(); } }

void ACWCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	if (UCWLocomotionComponent* L = GetLocomotionComponent())
	{
		L->HandleCrouchStateChanged(true);
	}
}

void ACWCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	if (UCWLocomotionComponent* L = GetLocomotionComponent())
	{
		L->HandleCrouchStateChanged(false);
	}
}

// ==========================================
// 调试热键、测试道具与 Tick/受击转发
// ==========================================

void ACWCharacter::DropTestItem() { UCWCharacterDebugLibrary::DropTestItem(this); }
void ACWCharacter::OnTogglePerceptionDebug() { UCWCharacterDebugLibrary::TogglePerceptionDebug(this); }
void ACWCharacter::OnToggleCombatDebug() { UCWCharacterDebugLibrary::ToggleCombatDebug(this); }
void ACWCharacter::OnToggleSlomo() { UCWCharacterDebugLibrary::ToggleSlomo(this); }
void ACWCharacter::ReceiveDamage(float DamageAmount, AActor* Attacker, float PoiseDamageOverride)
{
	UCWCharacterDebugLibrary::ApplyCharacterDamage(this, DamageAmount, Attacker, PoiseDamageOverride);
}

void ACWCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bRootMotionModeApplied)
	{
		ApplyRootMotionMode();
	}

	if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(this))
	{
		SaveMgr->TickPlayTime(DeltaTime);
	}

	UCWCharacterDebugLibrary::TickFallbackMovement(this);
	UCWCharacterDebugLibrary::TickZoneEntryMilestones(this);

	if (SpecialStats)
	{
		SpecialStats->RegenerateActionPoints(DeltaTime, 12.0f);
	}

	UpdateStealthState(DeltaTime);

	if (DamageFlashTimer > 0.0f)
	{
		DamageFlashTimer -= DeltaTime;
		if (DamageFlashTimer <= 0.0f && AvatarMesh)
		{
			if (UMaterialInstanceDynamic* DynMat = Cast<UMaterialInstanceDynamic>(AvatarMesh->GetMaterial(0)))
			{
				DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.5f, 0.85f));
			}
		}
	}

	UCWCharacterDebugLibrary::TickWhiteboxMeleeSweep(this, DeltaTime);
}

void ACWCharacter::OnLeftClick()
{
	// 诊断锚点：一次物理点击应当只打印一行；若同一帧出现两行，说明键位被重复绑定（Action + Key）
	UE_LOG(LogCW, Log, TEXT("[Input] OnLeftClick 派发"));

	APlayerController* PC = Cast<APlayerController>(GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD && AIHUD->IsAnyModalOpen())
	{
		AIHUD->HandleMouseClick();
		return;
	}

	// 防抖动：防止点击关闭 UI 按钮的操作透传到主场景误触发近战挥砍
	if (LastUIClosedTimestamp > 0.0 && (FPlatformTime::Seconds() - LastUIClosedTimestamp < 0.25))
	{
		return;
	}

	OnLightAttack();
}

bool ACWCharacter::IsDuplicateCombatInput(float Window)
{
	const double Now = FPlatformTime::Seconds();
	if (LastCombatInputTime > 0.0 && (Now - LastCombatInputTime) < Window)
	{
		return true;
	}
	LastCombatInputTime = Now;
	return false;
}

void ACWCharacter::OnLightAttack()
{
	if (IsInputBlockedForUI()) return;
	if (IsDuplicateCombatInput()) return;

	// 刹停角色当前跑步/移动惯性，杜绝攻击起手在地面滑步
	if (GetCharacterMovement())
	{
		GetCharacterMovement()->StopMovementImmediately();
	}

	if (CombatComponent)
	{
		CombatComponent->RequestLightAttack();
	}
}

void ACWCharacter::OnHeavyAttack()
{
	if (IsInputBlockedForUI()) return;
	if (IsDuplicateCombatInput()) return;

	// 刹停角色当前跑步/移动惯性，杜绝蓄力重击起手在地面滑步
	if (GetCharacterMovement())
	{
		GetCharacterMovement()->StopMovementImmediately();
	}

	if (CombatComponent)
	{
		CombatComponent->RequestHeavyAttack();
	}
}

void ACWCharacter::OnStartBlock()
{
	if (IsInputBlockedForUI()) return;

	if (CombatComponent)
	{
		CombatComponent->RequestBlock(true);
	}
}

void ACWCharacter::OnStopBlock()
{
	if (CombatComponent)
	{
		CombatComponent->RequestBlock(false);
	}
}

void ACWCharacter::OnParry()
{
	if (IsInputBlockedForUI()) return;

	if (CombatComponent)
	{
		if (CombatComponent->RequestParry())
		{
			APlayerController* PC = Cast<APlayerController>(GetController());
			if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
			{
				HUD->ShowNotification(TEXT("【招架】启动精准弹反姿态 (Parrying)"), FLinearColor(1.0f, 0.85f, 0.2f), 1.2f);
			}
		}
	}
}

void ACWCharacter::OnDodgeRoll()
{
	if (IsInputBlockedForUI()) return;

	if (CombatComponent)
	{
		FVector DodgeDir = GetLastMovementInputVector();
		if (DodgeDir.IsNearlyZero())
		{
			DodgeDir = GetActorForwardVector();
		}

		if (GetCharacterMovement())
		{
			GetCharacterMovement()->StopMovementImmediately();
		}

		if (CombatComponent->RequestDodge(DodgeDir))
		{
			LaunchCharacter(DodgeDir.GetSafeNormal() * 850.0f, true, false);
			APlayerController* PC = Cast<APlayerController>(GetController());
			if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
			{
				HUD->ShowNotification(TEXT("【翻滚】触发无敌帧闪避 (Dodge Roll)"), FLinearColor(0.3f, 0.95f, 0.6f), 1.0f);
			}
		}
	}
}

void ACWCharacter::OnToggleLockOn()
{
	if (IsInputBlockedForUI()) return;

	if (TargetingComponent)
	{
		TargetingComponent->ToggleLockOn();
		APlayerController* PC = Cast<APlayerController>(GetController());
		if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
		{
			if (TargetingComponent->IsLockedOn())
			{
				AActor* Target = TargetingComponent->GetLockedTarget();
				HUD->ShowNotification(FString::Printf(TEXT("【锁定镜头】目标：%s"), *Target->GetName()), FLinearColor(1.0f, 0.45f, 0.15f), 1.5f);
			}
			else
			{
				HUD->ShowNotification(TEXT("【解除锁定】恢复自由越肩视角"), FLinearColor(0.7f, 0.7f, 0.7f), 1.2f);
			}
		}
	}
}

void ACWCharacter::OnDropItem()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;

	// 在搜刮尸体状态下，[R] 按键扮演老滚式一键“全部拿走 (Take All)”功能
	if (AIHUD && AIHUD->IsLootingOpen())
	{
		AIHUD->LootAllItems();
		return;
	}

	if (IsInputBlockedForUI()) return;
	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	if (GM && GM->WorldState)
	{
		if (const FCWItemStackContainer* Inv = GM->WorldState->FindContainer(FName(TEXT("Player_Inventory"))))
		{
			if (Inv->Stacks.Num() > 0)
			{
				if (AIHUD)
				{
					AIHUD->DropInventoryItem(0);
					return;
				}
			}
		}
	}
}

void ACWCharacter::StartMeleeAttack()
{
	if (bIsAttacking || (SpecialStats && SpecialStats->IsDead()))
	{
		return;
	}

	// 挥砍耐力消耗校验：每次挥刀扣除 15 点行动点 (AP)
	const float APCost = 15.0f;
	if (SpecialStats && !SpecialStats->ConsumeActionPoints(APCost))
	{
		UE_LOG(LogCW, Log, TEXT("[Player] Melee swing failed: Not enough stamina (AP: %.1f < %.1f)"),
			SpecialStats->CurrentActionPoints, APCost);
		return;
	}

	if (AttackMontage && GetMesh() && GetMesh()->GetAnimInstance())
	{
		PlayAnimMontage(AttackMontage);
	}

	bIsAttacking = true;
	AttackTimer = 0.0f;
	bHitAppliedThisSwing = false;
	UE_LOG(LogCW, Log, TEXT("[Player] Started melee slash swing (Moving cylinder)"));
}

UCWCombatComponent* ACWCharacter::GetCombatComponent() const
{
	// 指针自愈：蓝图 CDO 序列化残留时按组件类回查，确保攻击输入永远能拿到战斗组件
	if (CombatComponent)
	{
		return CombatComponent;
	}
	return FindComponentByClass<UCWCombatComponent>();
}

USceneComponent* ACWCharacter::GetWeaponMeshComponent() const
{
	// 动作系统极简解耦：移除所有物理武器网格体挂载，返回 nullptr 触发纯肢体解剖学骨骼扫掠 (右手拳峰/左勾拳/踢击脚尖)
	return nullptr;
}

TArray<FName> ACWCharacter::GetWeaponTraceSockets() const
{
	// 徒手攻击：由人体解剖学骨骼自适应判定（返回空让采样器自适应走人体解剖学精准骨骼采样）
	return TArray<FName>();
}

bool ACWCharacter::IsInvulnerable() const
{
	return CombatComponent && CombatComponent->bIsIFrameActive;
}

void ACWCharacter::OnAttackHitLanded(const FCWPrecisionHitResult& HitInfo)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
	{
		HUD->ShowHitMarker();
		if (HitInfo.DamageDealt > 0.0f)
		{
			HUD->AddFloatingDamage(HitInfo.DamageDealt, false, HitInfo.HitLocation);
		}
	}
}

void ACWCharacter::OnParrySuccess(AActor* Attacker)
{
	UE_LOG(LogCW, Log, TEXT("[Player] Parry SUCCESS against attacker %s!"), Attacker ? *Attacker->GetName() : TEXT("None"));
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
	{
		HUD->ShowNotification(TEXT("★★★【精准弹反成功 (PARRY)】目标架势崩溃！可按 [X] 强力处决！★★★"), FLinearColor(1.0f, 0.85f, 0.1f), 2.0f);
	}
}

void ACWCharacter::OnPoiseBreak(AActor* Attacker)
{
	UE_LOG(LogCW, Warning, TEXT("[Player] Poise broken by %s!"), Attacker ? *Attacker->GetName() : TEXT("None"));
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
	{
		HUD->ShowNotification(TEXT("【架势崩溃】韧性被打崩，陷入重度失衡硬直！"), FLinearColor(1.0f, 0.2f, 0.2f), 2.0f);
	}
}

void ACWCharacter::OnDeflected(const FVector& HitPoint, const FVector& HitNormal)
{
	UE_LOG(LogCW, Log, TEXT("[Player] Melee attack deflected!"));
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
	{
		HUD->ShowNotification(TEXT("【弹刀】武器砍中坚固防御，陷入反冲僵直！"), FLinearColor(1.0f, 0.5f, 0.2f), 1.5f);
	}
}

FVector ACWCharacter::GetLockOnTargetLocation() const
{
	return GetActorLocation() + FVector(0.f, 0.f, 40.f);
}

void ACWCharacter::OnWeaponArt()
{
	if (IsInputBlockedForUI()) return;

	// 刹停角色当前跑步/移动惯性，杜绝战技起手在地面滑步
	if (GetCharacterMovement())
	{
		GetCharacterMovement()->StopMovementImmediately();
	}

	if (CombatComponent)
	{
		if (CombatComponent->RequestWeaponArt())
		{
			APlayerController* PC = Cast<APlayerController>(GetController());
			if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
			{
				HUD->ShowNotification(TEXT("【武器战技】触发武器专属战技 (Weapon Art)"), FLinearColor(1.0f, 0.65f, 0.15f), 1.8f);
			}
		}
	}
}

void ACWCharacter::OnSwapWeapon()
{
	if (IsInputBlockedForUI()) return;

	// 动作系统极简解耦：仅保留空手搏击与肢体动作体系（服务于开放世界因果模拟与 0.5B 语义路由规划）
	// 直接移除外挂武器网格体与多武器挂载复杂性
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

	if (CombatComponent && DefaultMovesetAsset)
	{
		CombatComponent->EquipWeapon(DefaultMovesetAsset);
	}

	UpdateLocomotionAnimInstance();
}

void ACWCharacter::HandleWeaponEquipped(UCWWeaponDataAsset* WeaponData)
{
	if (!WeaponData) return;

	// 动作系统极简：物理武器网格体全部解耦移除，角色保持纯净 Manny 空手人体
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

	const FString MapName = GetWorld() ? GetWorld()->GetMapName() : TEXT("");
	if (MapName.Contains(TEXT("Arena")))
	{
		APlayerController* PC = Cast<APlayerController>(GetController());
		if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
		{
			HUD->ShowNotification(
				TEXT("【格斗训练模式】徒手招式已就绪 (轻击三段 | 蓄力重击 | 闪避与弹反)"),
				FLinearColor(0.2f, 0.85f, 1.0f), 2.2f);
		}
	}

	UpdateLocomotionAnimInstance();
}
