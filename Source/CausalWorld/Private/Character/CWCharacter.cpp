// Copyright CausalWorld Project. All Rights Reserved.

#include "Character/CWCharacter.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWTargetingComponent.h"
#include "Core/CWSaveManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "EngineUtils.h"
#include "Simulation/WorldSimulation.h"
#include "Character/CWNPCCharacter.h"
#include "Interaction/CWInteractionComponent.h"
#include "Inventory/CWItemActor.h"
#include "Core/CWHUD.h"
#include "Core/CWGameModeBase.h"
#include "WorldState.h"
#include "Core/CWLog.h"
#include "SpecialStatsComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimInstance.h"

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
#include "Kismet/GameplayStatics.h"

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
	SpecialStats = CreateDefaultSubobject<USpecialStatsComponent>(TEXT("SpecialStats"));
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

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(
		TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderFinder.Succeeded())
	{
		AvatarMesh->SetStaticMesh(CylinderFinder.Object);
	}

	// 9. 白盒近战武器网格体 (MeleeWeaponMesh，仅用于纯胶囊几何白盒模式，默认隐藏)
	MeleeWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeleeWeaponMesh"));
	MeleeWeaponMesh->SetupAttachment(AvatarMesh);
	MeleeWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeleeWeaponMesh->SetVisibility(false);
	if (CylinderFinder.Succeeded())
	{
		MeleeWeaponMesh->SetStaticMesh(CylinderFinder.Object);
	}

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

	// 默认闪避动画：官方 MM_Dash（蓝图未显式覆盖时生效）
	static ConstructorHelpers::FObjectFinder<UAnimSequence> DashFinder(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Dash.MM_Dash"));
	if (DashFinder.Succeeded() && CombatComponent && !CombatComponent->DodgeAnimSequence)
	{
		CombatComponent->DodgeAnimSequence = DashFinder.Object;
	}

	// 默认格挡姿态动画：装载通用徒手防御动画序列
	static ConstructorHelpers::FObjectFinder<UAnimSequence> SoulsBlockFinder(
		TEXT("/Game/Combat/Animations/Unarmed/MM_Blocking_2.MM_Blocking_2"));
	if (SoulsBlockFinder.Succeeded() && CombatComponent)
	{
		CombatComponent->BlockAnimSequence = SoulsBlockFinder.Object;
		CombatComponent->BlockPoseTime = 0.2f;
	}

	// 默认招式数据资产：BP_CWCharacter 若未在 Details 面板指派，则由 C++ 兜底装载，
	// 彻底根除"战斗组件无武器数据资产 → 轻击/重击招式表为空蒙太奇 → 左键与 X 键无任何反应"的故障。
	static ConstructorHelpers::FObjectFinder<UCWWeaponDataAsset> DefaultMovesetFinder(
		TEXT("/Game/Combat/Data/DA_MannyCombat.DA_MannyCombat"));
	if (DefaultMovesetFinder.Succeeded())
	{
		DefaultMovesetAsset = DefaultMovesetFinder.Object;
	}

	// 11. 目标锁定镜头组件 (TargetingComponent)
	TargetingComponent = CreateDefaultSubobject<UCWTargetingComponent>(TEXT("TargetingComponent"));

	// 12. 移动与姿态动画蓝图预加载 (Unarmed / Crouch)
	static ConstructorHelpers::FClassFinder<UAnimInstance> UnarmedBPFinder(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));
	if (UnarmedBPFinder.Succeeded())
	{
		UnarmedAnimBPClass = UnarmedBPFinder.Class;
	}

	static ConstructorHelpers::FClassFinder<UAnimInstance> CrouchBPFinder(
		TEXT("/Game/Combat/Animations/Crouch/ABP_Crouch"));
	if (CrouchBPFinder.Succeeded())
	{
		CrouchAnimBPClass = CrouchBPFinder.Class;
	}
}

void ACWCharacter::BeginPlay()
{
	Super::BeginPlay();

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
			if (GM->WorldState && GM->WorldState->HasGlobalFact(FName(TEXT("Fact.Milestone.NorthGatePassed"))))
			{
				bReachedNorthGateMilestone = true;
			}
			if (SpecialStats && GM->WorldState)
			{
				const FName PlayerID(TEXT("Player"));
				if (GM->WorldState->EntityHealth.Contains(PlayerID))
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
					else
					{
						GM->WorldState->SetEntityHealth(PlayerID, SpecialStats->CurrentHealth);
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

void ACWCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// 轴映射：WASD 移动与鼠标视口旋转
	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &ACWCharacter::MoveForward);
	PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &ACWCharacter::MoveRight);
	PlayerInputComponent->BindAxis(TEXT("Turn"), this, &ACWCharacter::Turn);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &ACWCharacter::LookUp);

	// 按键绑定：支持暂停状态下触发 (bExecuteWhenPaused = true)，用于模态 UI 窗口导航
	PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &ACWCharacter::OnInteract).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::R, IE_Pressed, this, &ACWCharacter::OnDropItem).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::I, IE_Pressed, this, &ACWCharacter::OnToggleInventory).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::K, IE_Pressed, this, &ACWCharacter::OnToggleInventory).bExecuteWhenPaused = true;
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
	if (IsInputBlockedForUI() || bIsStanceTransitioning) return;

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
	if (IsInputBlockedForUI() || bIsStanceTransitioning) return;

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
		if (AIHUD->IsReadingDocumentOpen())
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
		if (AIHUD->IsReadingDocumentOpen())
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

void ACWCharacter::ToggleStealthMode()
{
	if (IsInputBlockedForUI()) return;
	SetStealthMode(!bIsStealthMode);
}

void ACWCharacter::SetStealthMode(bool bEnable)
{
	if (bIsStealthMode == bEnable)
	{
		return;
	}

	bIsStealthMode = bEnable;

	// 1. 触发姿态过渡：锁定 WASD 输入并清除即时速度，杜绝动作播放期间漂移滑步
	bIsStanceTransitioning = true;
	if (GetCharacterMovement())
	{
		GetCharacterMovement()->StopMovementImmediately();
	}

	// 2. 胶囊体与骨骼网格体严密贴地调校
	// 标准 Manny 骨架站立半高 96cm 对应骨骼网格体 Z=-96cm (足底与胶囊体底面完全贴合地面)
	// 蹲伏姿态半高 56cm 对应骨骼网格体 Z=-56cm (杜绝向上浮空与向下沉地)
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		if (bIsStealthMode)
		{
			// 潜行半蹲姿态：先收缩胶囊体再下移中心 40cm (bSweep=true 防止穿地)
			Capsule->SetCapsuleHalfHeight(56.0f, true);
			AddActorWorldOffset(FVector(0.f, 0.f, -40.f), true);
			if (GetMesh())
			{
				GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -56.f));
			}
			if (AvatarMesh)
			{
				AvatarMesh->SetRelativeLocation(FVector(0.f, 0.f, -40.f));
				AvatarMesh->SetRelativeScale3D(FVector(0.85f, 0.85f, 1.12f));
			}
			if (MeleeWeaponMesh)
			{
				MeleeWeaponMesh->SetRelativeLocation(FVector(20.f, 32.f, -25.f));
			}
		}
		else
		{
			// 恢复站立姿态：先向上抬升 40cm 再还原 96cm 胶囊体半高，严防胶囊体向下捅穿地面产生物理反弹
			AddActorWorldOffset(FVector(0.f, 0.f, 40.f), true);
			Capsule->SetCapsuleHalfHeight(96.0f, true);
			if (GetMesh())
			{
				GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -96.f));
			}
			if (AvatarMesh)
			{
				AvatarMesh->SetRelativeLocation(FVector(0.f, 0.f, 0.f));
				AvatarMesh->SetRelativeScale3D(FVector(0.85f, 0.85f, 1.92f));
			}
			if (MeleeWeaponMesh)
			{
				MeleeWeaponMesh->SetRelativeLocation(FVector(20.f, 32.f, -10.f));
			}
		}
	}

	UpdateMovementConstraints();
	UpdateLocomotionAnimInstance();

	// 3. 顺滑播放过渡动画：约 0.50s~0.52s 紧凑完成，过渡期间锁定全部 WASD 输入与水平速度杜绝漂移
	if (USkeletalMeshComponent* MeshComp = GetMesh())
	{
		if (UAnimInstance* AnimInst = MeshComp->GetAnimInstance())
		{
			if (bIsStealthMode)
			{
				// 下蹲过渡：在 ABP_Crouch 的 DefaultSlot 中以 1.85x 速率播放 MM_Standing_To_Crouch (~0.50s)
				const float PlayRate = 1.85f;
				const TCHAR* CrouchSeqPath = TEXT("/Game/Combat/Animations/Crouch/MM_Standing_To_Crouch.MM_Standing_To_Crouch");
				if (UAnimSequence* TransSeq = LoadObject<UAnimSequence>(nullptr, CrouchSeqPath))
				{
					AnimInst->PlaySlotAnimationAsDynamicMontage(TransSeq, FName(TEXT("DefaultSlot")), 0.06f, 0.14f, PlayRate);
					const float TransDuration = FMath::Max(0.25f, (TransSeq->GetPlayLength() / PlayRate) - 0.02f);
					GetWorldTimerManager().ClearTimer(StanceTransitionTimerHandle);
					GetWorldTimerManager().SetTimer(StanceTransitionTimerHandle, [this]()
					{
						bIsStanceTransitioning = false;
					}, TransDuration, false);
				}
				else
				{
					bIsStanceTransitioning = false;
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
					GetWorldTimerManager().ClearTimer(StanceTransitionTimerHandle);
					GetWorldTimerManager().SetTimer(StanceTransitionTimerHandle, [this, ActiveTransDuration]()
					{
						bIsStanceTransitioning = false;
					}, ActiveTransDuration, false);
				}
				else
				{
					bIsStanceTransitioning = false;
				}
			}
		}
		else
		{
			bIsStanceTransitioning = false;
		}
	}
	else
	{
		bIsStanceTransitioning = false;
	}

	APlayerController* PC = Cast<APlayerController>(GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD)
	{
		if (bIsStealthMode)
		{
			AIHUD->ShowNotification(TEXT("【姿态切换】进入潜行模式 (脚步无声，隐匿感知生效)"), FLinearColor(0.2f, 0.85f, 0.95f), 2.0f);
		}
		else
		{
			AIHUD->ShowNotification(TEXT("【姿态切换】恢复站立行走"), FLinearColor(0.8f, 0.8f, 0.8f), 1.5f);
		}
	}

	UE_LOG(LogCW, Log, TEXT("[Player] 潜行状态变动: %s"), bIsStealthMode ? TEXT("ENABLED") : TEXT("DISABLED"));
}

void ACWCharacter::UpdateStealthState(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	EStealthState HighestState = EStealthState::Hidden;

	// 遍历场景中所有存活 NPC，取最高感知警戒级别
	for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
	{
		ACWNPCCharacter* NPC = *It;
		if (!NPC || NPC->IsDead())
		{
			continue;
		}

		// 判定是否有存活 NPC 能够直视玩家
		if (NPC->CanSeeActor(this))
		{
			HighestState = EStealthState::Detected;
			break;
		}

		// 检查警戒状态：若有 NPC 处于战斗或警觉状态且在较近范围内
		const float Dist = FVector::Dist(GetActorLocation(), NPC->GetActorLocation());
		if (Dist < NPC->PerceptionHearingRadius * 1.6f)
		{
			if (NPC->CurrentBehaviorPackage == ENPCBehaviorPackage::Combat_Melee)
			{
				if (HighestState < EStealthState::Caution)
				{
					HighestState = EStealthState::Caution;
				}
			}
		}
	}

	CurrentStealthState = HighestState;
}

void ACWCharacter::UpdateMovementConstraints()
{
	if (!SpecialStats || !GetCharacterMovement())
	{
		return;
	}

	float TargetBaseSpeed = -1.0f;
	if (bIsStealthMode)
	{
		TargetBaseSpeed = SpecialStats->SneakWalkSpeed;
	}
	else if (bIsWalking)
	{
		TargetBaseSpeed = SpecialStats->WalkSpeed;
	}
	else
	{
		TargetBaseSpeed = SpecialStats->JogSpeed;
	}

	const float DerivedSpeed = SpecialStats->CalculateDerivedMovementSpeed(TargetBaseSpeed, bIsStealthMode);
	GetCharacterMovement()->MaxWalkSpeed = DerivedSpeed;

	// 负重约束：当持有总重量超过 SPECIAL 最大负重时，移速削减，禁用跳跃；潜行时亦禁用跳跃以保隐匿
	if (SpecialStats->IsOverencumbered())
	{
		GetCharacterMovement()->JumpZVelocity = 0.0f;
		UE_LOG(LogCW, Warning, TEXT("[Player] OVERENCUMBERED! Current: %.1fkg / Max: %.1fkg (Walk Speed: %.1f cm/s, Jump disabled)"),
			SpecialStats->CurrentCarryWeight, SpecialStats->GetMaxCarryWeight(), DerivedSpeed);
	}
	else
	{
		GetCharacterMovement()->JumpZVelocity = bIsStealthMode ? 0.0f : 500.0f;
	}
}

void ACWCharacter::ToggleWalkRun()
{
	if (IsInputBlockedForUI()) return;
	SetWalking(!bIsWalking);
}

void ACWCharacter::SetWalking(bool bEnable)
{
	bIsWalking = bEnable;
	UpdateMovementConstraints();

	APlayerController* PC = Cast<APlayerController>(GetController());
	ACWHUD* AIHUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD)
	{
		const float CurrentSpeed = GetCharacterMovement() ? GetCharacterMovement()->MaxWalkSpeed : 0.0f;
		if (bIsWalking)
		{
			AIHUD->ShowNotification(FString::Printf(TEXT("【移动模式】已切换为：沉稳步行 (Walk: %.0f cm/s)"), CurrentSpeed), FLinearColor(0.3f, 0.85f, 0.45f), 2.0f);
		}
		else
		{
			AIHUD->ShowNotification(FString::Printf(TEXT("【移动模式】已切换为：标准慢跑 (Jog: %.0f cm/s)"), CurrentSpeed), FLinearColor(0.9f, 0.75f, 0.3f), 2.0f);
		}
	}
}

void ACWCharacter::AdjustCurrentMovementSpeed(float DeltaSpeed)
{
	if (!SpecialStats) return;

	FString ModeName;
	float NewBase = 0.0f;

	if (bIsStealthMode)
	{
		ModeName = TEXT("潜行 (Stealth)");
		SpecialStats->SneakWalkSpeed = FMath::Clamp(SpecialStats->SneakWalkSpeed + DeltaSpeed, 40.0f, 220.0f);
		NewBase = SpecialStats->SneakWalkSpeed;
	}
	else if (bIsWalking)
	{
		ModeName = TEXT("步行 (Walk)");
		SpecialStats->WalkSpeed = FMath::Clamp(SpecialStats->WalkSpeed + DeltaSpeed, 40.0f, 400.0f);
		NewBase = SpecialStats->WalkSpeed;
	}
	else
	{
		ModeName = TEXT("慢跑 (Jog)");
		SpecialStats->JogSpeed = FMath::Clamp(SpecialStats->JogSpeed + DeltaSpeed, 100.0f, 1000.0f);
		NewBase = SpecialStats->JogSpeed;
	}

	UpdateMovementConstraints();

	const float Effective = GetCharacterMovement() ? GetCharacterMovement()->MaxWalkSpeed : NewBase;

	APlayerController* PC = Cast<APlayerController>(GetController());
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

void ACWCharacter::OnSpeedDecreaseKey()
{
	if (IsInputBlockedForUI()) return;
	AdjustCurrentMovementSpeed(-20.0f);
}

void ACWCharacter::OnSpeedIncreaseKey()
{
	if (IsInputBlockedForUI()) return;
	AdjustCurrentMovementSpeed(20.0f);
}

void ACWCharacter::SetWalkSpeed(float NewSpeed)
{
	if (SpecialStats && NewSpeed > 0.0f)
	{
		SpecialStats->WalkSpeed = NewSpeed;
		UpdateMovementConstraints();
		AdjustCurrentMovementSpeed(0.0f);
	}
}

void ACWCharacter::SetJogSpeed(float NewSpeed)
{
	if (SpecialStats && NewSpeed > 0.0f)
	{
		SpecialStats->JogSpeed = NewSpeed;
		UpdateMovementConstraints();
		AdjustCurrentMovementSpeed(0.0f);
	}
}

void ACWCharacter::SetCrouchSpeed(float NewSpeed)
{
	if (SpecialStats && NewSpeed > 0.0f)
	{
		SpecialStats->SneakWalkSpeed = FMath::Clamp(NewSpeed, 40.0f, 220.0f);
		UpdateMovementConstraints();
		AdjustCurrentMovementSpeed(0.0f);
	}
}

void ACWCharacter::SetSpeedMultiplier(float NewMultiplier)
{
	if (SpecialStats && NewMultiplier > 0.0f)
	{
		SpecialStats->CustomSpeedMultiplier = NewMultiplier;
		UpdateMovementConstraints();
		AdjustCurrentMovementSpeed(0.0f);
	}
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
		if (FItemStackContainer* Inv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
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

void ACWCharacter::DropTestItem()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector SpawnLoc = GetActorLocation() + (GetActorForwardVector() * 90.0f) + FVector(0.f, 0.f, 30.0f);
	const FVector LaunchVel = (GetActorForwardVector() * 350.0f) + FVector(0.f, 0.f, 180.0f);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ACWItemActor* DroppedItem = World->SpawnActor<ACWItemActor>(ACWItemActor::StaticClass(), SpawnLoc, FRotator::ZeroRotator, SpawnParams);
	if (DroppedItem)
	{
		DroppedItem->ItemUniqueId = FName(TEXT("Item_Woodcutter_Axe"));
		DroppedItem->DisplayName = FText::FromString(TEXT("木工伐木斧"));
		DroppedItem->OriginalOwnerID = FName(TEXT("Town"));
		DroppedItem->bIsStolen = false;
		DroppedItem->DropFrom(SpawnLoc, LaunchVel);

		UE_LOG(LogCW, Log, TEXT("[Player] Dropped physics item %s with velocity %s"),
			*DroppedItem->ItemUniqueId.ToString(), *LaunchVel.ToString());
	}
}

void ACWCharacter::ApplyRootMotionMode()
{
	UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!AnimInst)
	{
		return;
	}

	AnimInst->RootMotionMode = bAllowMontageRootMotion
		? ERootMotionMode::RootMotionFromMontagesOnly
		: ERootMotionMode::IgnoreRootMotion;
	bRootMotionModeApplied = true;

	UE_LOG(LogCW, Log, TEXT("[Combat] 根运动模式已同步: %s（关闭时动画不再驱动胶囊体，位移完全由代码控制）"),
		bAllowMontageRootMotion ? TEXT("RootMotionFromMontagesOnly") : TEXT("IgnoreRootMotion"));
}

void ACWCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 0. 根运动模式惰性同步（动画实例创建时机晚于 BeginPlay）
	if (!bRootMotionModeApplied)
	{
		ApplyRootMotionMode();
	}

	// 0. 更新存档系统的累计游戏时间统计
	if (UCWSaveManager* SaveMgr = UCWSaveManager::Get(this))
	{
		SaveMgr->TickPlayTime(DeltaTime);
	}

	// 0.04 姿态过渡期强硬锁定水平速度，杜绝惯性或任何输入源造成的滑动漂移
	if (bIsStanceTransitioning && GetCharacterMovement())
	{
		GetCharacterMovement()->Velocity.X = 0.0f;
		GetCharacterMovement()->Velocity.Y = 0.0f;
		ConsumeMovementInputVector();
	}

	// 0.05 独立视口移动输入兜底自愈：若处于独立游戏视口 (-game) 或 Legacy 轴映射被过滤，
	// 直接通过 PlayerController 查询物理按键（W/A/S/D）补发移动，确保 100% 具备最高鲁棒性
	if (!IsInputBlockedForUI() && !bIsStanceTransitioning && Controller && Controller->IsPlayerController())
	{
		bool bBlockedByCombat = false;
		if (CombatComponent)
		{
			const ECWCombatActionState State = CombatComponent->CurrentCombatState;
			bBlockedByCombat = (State == ECWCombatActionState::Windup ||
								State == ECWCombatActionState::ActiveDamage ||
								State == ECWCombatActionState::Executing ||
								State == ECWCombatActionState::Recovery ||
								State == ECWCombatActionState::Parrying ||
								State == ECWCombatActionState::Staggered ||
								State == ECWCombatActionState::PoiseBroken);
		}

		if (!bBlockedByCombat)
		{
			APlayerController* PC = Cast<APlayerController>(Controller);
			if (PC && GetPendingMovementInputVector().IsNearlyZero())
			{
				float ForwardVal = 0.0f;
				if (PC->IsInputKeyDown(EKeys::W)) ForwardVal += 1.0f;
				if (PC->IsInputKeyDown(EKeys::S)) ForwardVal -= 1.0f;

				float RightVal = 0.0f;
				if (PC->IsInputKeyDown(EKeys::D)) RightVal += 1.0f;
				if (PC->IsInputKeyDown(EKeys::A)) RightVal -= 1.0f;

				if (!FMath::IsNearlyZero(ForwardVal) || !FMath::IsNearlyZero(RightVal))
				{
					const FRotator Rotation = Controller->GetControlRotation();
					const FRotator YawRotation(0, Rotation.Yaw, 0);

					if (!FMath::IsNearlyZero(ForwardVal))
					{
						const FVector DirX = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
						AddMovementInput(DirX, ForwardVal);
					}
					if (!FMath::IsNearlyZero(RightVal))
					{
						const FVector DirY = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
						AddMovementInput(DirY, RightVal);
					}
				}
			}
		}
	}

	// 0.1 探索里程碑检测：仅在 L_Town 城镇地图中检测跨越北门哨卡分界线 (X > 550)
	if (!bReachedNorthGateMilestone && GetActorLocation().X > 550.0f &&
		GetWorld() && GetWorld()->GetMapName().Contains(TEXT("Town")))
	{
		bReachedNorthGateMilestone = true;
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (ACWHUD* AIHUD = Cast<ACWHUD>(PC->GetHUD()))
			{
				AIHUD->ShowNotification(TEXT("★★★【探索里程碑达成】成功突破北门哨卡，进入北境荒原！★★★"), FLinearColor(1.0f, 0.88f, 0.2f), 7.0f);
			}
		}

		if (UWorld* MyWorld = GetWorld())
		{
			if (ACWGameModeBase* GM = MyWorld->GetAuthGameMode<ACWGameModeBase>())
			{
				if (GM->WorldSimulation)
				{
					FSemanticEntry MilestoneFact;
					MilestoneFact.EntryID = FName(TEXT("Fact.Milestone.NorthGatePassed"));
					MilestoneFact.PayloadType = EPayloadType::WorldFact;
					MilestoneFact.DisplayName = FText::FromString(TEXT("成功突破北门哨卡进入荒原"));
					GM->WorldSimulation->AddGlobalFact(MilestoneFact);
				}
			}
		}
	}

	// 1. 每帧自然回复行动点 (AP)，基准速率 12 点/秒
	if (SpecialStats)
	{
		SpecialStats->RegenerateActionPoints(DeltaTime, 12.0f);
	}

	// 1.05 潜行感知警戒状态刷新 (驱动 HUD 潜行警戒准星)
	UpdateStealthState(DeltaTime);

	// 1.1 受创材质红闪恢复倒计时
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
					DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.5f, 0.85f));
				}
			}
		}
	}

	// 2. 近战挥砍轨迹程序化插值 (白盒圆柱动力学表现)
	if (bIsAttacking)
	{
		AttackTimer += DeltaTime;
		float Alpha = FMath::Clamp(AttackTimer / AttackDuration, 0.0f, 1.0f);

		// 关键帧姿态：静止、蓄力抬刀、最大砍击峰值
		const FVector RestLoc(20.f, 32.f, -10.f);
		const FRotator RestRot(35.f, 15.f, -10.f);

		const FVector WindupLoc(15.f, 45.f, 45.f);
		const FRotator WindupRot(70.f, 40.f, -30.f);

		const FVector SlashPeakLoc(95.f, -35.f, 10.f);
		const FRotator SlashPeakRot(-40.f, -65.f, 75.f);

		FVector CurrentLoc;
		FRotator CurrentRot;
		FVector CurrentScale = FVector(0.12f, 0.12f, 0.95f);

		if (Alpha < 0.25f)
		{
			// [0.0 - 0.25] 蓄力扬起阶段
			float SubAlpha = Alpha / 0.25f;
			CurrentLoc = FMath::Lerp(RestLoc, WindupLoc, SubAlpha);
			CurrentRot = FMath::Lerp(RestRot, WindupRot, SubAlpha);
		}
		else if (Alpha < 0.65f)
		{
			// [0.25 - 0.65] 极速劈砍阶段与动量拉伸
			float SubAlpha = (Alpha - 0.25f) / 0.40f;
			CurrentLoc = FMath::Lerp(WindupLoc, SlashPeakLoc, SubAlpha);
			CurrentRot = FMath::Lerp(WindupRot, SlashPeakRot, SubAlpha);
			CurrentScale = FVector(0.16f, 0.16f, 1.25f); // 动力学动量拉伸

			// 在挥击判定活跃区间 (Alpha >= 0.30) 执行多点物理骨骼切削扫掠 (Precision Blade Sweep)
			if (!bHitAppliedThisSwing && Alpha >= 0.30f)
			{
				bHitAppliedThisSwing = true;

				UWorld* World = GetWorld();
				if (World && MeleeWeaponMesh)
				{
					const FVector BladeBase = MeleeWeaponMesh->GetComponentLocation();
					const FVector BladeTip = BladeBase + (MeleeWeaponMesh->GetForwardVector() * 85.0f);
					const FVector BladeMid = (BladeBase + BladeTip) * 0.5f;

					FCollisionShape SphereShape = FCollisionShape::MakeSphere(22.0f);
					TArray<FHitResult> Hits;
					FCollisionQueryParams TraceParams(TEXT("MeleePrecisionBladeSweep"), false, this);

					// 沿刀刃中轴进行物理扫掠
					if (World->SweepMultiByChannel(Hits, BladeBase, BladeTip, FQuat::Identity, ECC_Pawn, SphereShape, TraceParams))
					{
						for (const FHitResult& Hit : Hits)
						{
							if (ACWNPCCharacter* TargetNPC = Cast<ACWNPCCharacter>(Hit.GetActor()))
							{
								if (!TargetNPC->IsDead())
								{
									// 依据力量与幸运派生伤害与暴击
									float BaseDMG = SpecialStats ? SpecialStats->GetMeleeDamage() : 25.0f;
									bool bCrit = SpecialStats && (FMath::FRandRange(0.f, 100.f) < SpecialStats->GetCriticalChance());
									float FinalDMG = bCrit ? (BaseDMG * 1.75f) : BaseDMG;
									float PoiseDMG = 35.0f;

									if (CombatComponent)
									{
										CombatComponent->ProcessPrecisionHit(Hit, GetActorForwardVector(), FinalDMG, PoiseDMG);
									}
									else
									{
										TargetNPC->ReceiveDamage(FinalDMG, this);
									}

									// 物理击退冲量
									FVector KnockDir = (TargetNPC->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
									TargetNPC->LaunchCharacter(KnockDir * 320.0f + FVector(0.f, 0.f, 140.0f), true, true);

									// HUD 打击反馈：命中准心 + 浮动伤害跳字
									APlayerController* PC = Cast<APlayerController>(GetController());
									if (PC)
									{
										if (ACWHUD* AIHUD = Cast<ACWHUD>(PC->GetHUD()))
										{
											AIHUD->ShowHitMarker();
											AIHUD->AddFloatingDamage(FinalDMG, bCrit, Hit.ImpactPoint);
										}
									}

									UE_LOG(LogCW, Log, TEXT("[Combat] Precision blade sweep hit %s for %.1f damage at %s (Crit=%s)"),
										*TargetNPC->NPCID.ToString(), FinalDMG, *Hit.ImpactPoint.ToString(), bCrit ? TEXT("True") : TEXT("False"));
									break;
								}
							}
						}
					}
				}
			}
		}
		else
		{
			// [0.65 - 1.0] 收刀复位阶段
			float SubAlpha = (Alpha - 0.65f) / 0.35f;
			CurrentLoc = FMath::Lerp(SlashPeakLoc, RestLoc, SubAlpha);
			CurrentRot = FMath::Lerp(SlashPeakRot, RestRot, SubAlpha);
		}

		if (MeleeWeaponMesh)
		{
			MeleeWeaponMesh->SetRelativeLocation(CurrentLoc);
			MeleeWeaponMesh->SetRelativeRotation(CurrentRot);
			MeleeWeaponMesh->SetRelativeScale3D(CurrentScale);
		}

		// 挥砍周期结束复位
		if (Alpha >= 1.0f)
		{
			bIsAttacking = false;
			bHitAppliedThisSwing = false;
			if (MeleeWeaponMesh)
			{
				MeleeWeaponMesh->SetRelativeLocation(RestLoc);
				MeleeWeaponMesh->SetRelativeRotation(RestRot);
				MeleeWeaponMesh->SetRelativeScale3D(FVector(0.12f, 0.12f, 0.95f));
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

void ACWCharacter::ReceiveDamage(float DamageAmount, AActor* Attacker, float PoiseDamageOverride)
{
	// 1. 无敌帧闪避免疫 (I-Frames) 与无效伤害早退
	if (IsInvulnerable())
	{
		UE_LOG(LogCW, Log, TEXT("[Player] Damage avoided via I-Frame!"));
		return;
	}
	if (DamageAmount <= 0.0f)
	{
		return;
	}

	// 2. 先行完成削韧与防御减免裁决，再向单写者提交真实有效伤害
	if (PoiseDamageOverride >= 0.0f)
	{
		if (CombatComponent)
		{
			CombatComponent->ApplyPoiseDamage(PoiseDamageOverride, Attacker);
		}
	}
	else if (CombatComponent)
	{
		// 回退路径：外部直接调用 ReceiveDamage（如测试套件或原生近战）
		if (CombatComponent->bIsParryWindowOpen)
		{
			OnParrySuccess(Attacker);
			if (ICWCombatEntityInterface* Entity = Cast<ICWCombatEntityInterface>(Attacker))
			{
				Entity->OnDeflected(GetActorLocation(), GetActorForwardVector());
				if (UCWCombatComponent* AtkCombat = Attacker->FindComponentByClass<UCWCombatComponent>())
				{
					AtkCombat->ApplyPoiseDamage(100.0f, this);
				}
			}
			return;
		}

		if (CombatComponent->CurrentCombatState == ECWCombatActionState::Blocking)
		{
			const float StaminaCost = DamageAmount * 0.75f;
			if (CombatComponent->ConsumeStamina(StaminaCost))
			{
				DamageAmount *= 0.15f; // 85% 伤害减免
				CombatComponent->TriggerHitStop(0.06f, 0.08f);
			}
			else
			{
				// 防御精力打崩：架势破防！
				CombatComponent->ApplyPoiseDamage(100.0f, Attacker);
				OnPoiseBreak(Attacker);
			}
		}
		else
		{
			CombatComponent->ApplyPoiseDamage(DamageAmount * 1.2f, Attacker);
		}
	}

	// 3. 单写者权威生命扣减与本地表现层镜像同步
	const FName PlayerID(TEXT("Player"));
	FName AttackerID = Attacker ? Attacker->GetFName() : NAME_None;
	if (ACWNPCCharacter* AttackerNPC = Cast<ACWNPCCharacter>(Attacker))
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
				if (!GM->WorldState->EntityHealth.Contains(PlayerID))
				{
					const float InitHP = SpecialStats ? SpecialStats->CurrentHealth : 200.0f;
					GM->WorldSimulation->SyncEntityHealth(PlayerID, InitHP);
				}
				if (GM->WorldSimulation->ApplyDamage(
					AttackerID,
					PlayerID,
					DamageAmount,
					FGameplayTag::RequestGameplayTag(FName(TEXT("DamageType.Physical.Melee")), false),
					bKilledInSim))
				{
					if (SpecialStats)
					{
						SpecialStats->CurrentHealth = GM->WorldState->GetEntityHealth(PlayerID, 0.0f);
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

	// 角色材质红闪反馈
	DamageFlashTimer = 0.22f;
	if (AvatarMesh)
	{
		UMaterialInstanceDynamic* DynMat = Cast<UMaterialInstanceDynamic>(AvatarMesh->GetMaterial(0));
		if (DynMat)
		{
			DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.15f, 0.15f));
		}
	}

	// 被击退受击冲量
	if (Attacker)
	{
		FVector KnockDir = (GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D();
		if (!KnockDir.IsNearlyZero())
		{
			LaunchCharacter(KnockDir * 200.f + FVector(0.f, 0.f, 80.f), false, false);
		}
	}

	// HUD 伤害通知
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ACWHUD* HUD = Cast<ACWHUD>(PC->GetHUD()))
		{
			HUD->ShowNotification(FString::Printf(TEXT("【受创】遭到敌意近战打击，损失 %.1f 点生命值！"), DamageAmount), FLinearColor(1.0f, 0.25f, 0.25f));
		}
	}

	// 玩家阵亡逻辑
	if (SpecialStats && SpecialStats->IsDead())
	{
		UE_LOG(LogCW, Warning, TEXT("[Player] Player died from combat damage!"));
		if (AvatarMesh)
		{
			AvatarMesh->SetRelativeLocation(FVector(0.f, 0.f, -75.f));
			AvatarMesh->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
		}
		GetCharacterMovement()->DisableMovement();
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (ACWHUD* HUD = Cast<ACWHUD>(PC->GetHUD()))
			{
				HUD->ShowNotification(TEXT("【阵亡】生命值已耗尽！请按 [F9] 快速读取存档。"), FLinearColor(1.0f, 0.15f, 0.15f));
			}
		}
	}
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

void ACWCharacter::OnTogglePerceptionDebug()
{
	static double LastPerceptionToggleTime = 0.0;
	const double Now = FPlatformTime::Seconds();
	if (Now - LastPerceptionToggleTime < 0.10)
	{
		return;
	}
	LastPerceptionToggleTime = Now;

	ACWNPCCharacter::ToggleGlobalPerceptionVisualizer();
	const bool bEnabled = ACWNPCCharacter::IsGlobalPerceptionVisualizerEnabled();
	UE_LOG(LogCW, Warning, TEXT("[Input] OnTogglePerceptionDebug [N] 触发! 当前NPC感知可视化=%s"), bEnabled ? TEXT("开启") : TEXT("关闭"));

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ACWHUD* HUD = Cast<ACWHUD>(PC->GetHUD()))
		{
			if (bEnabled)
			{
				HUD->ShowNotification(
					TEXT("【调试可视化】NPC 视野与感知范围已开启 (按 N 关闭 | 青色=135°视锥/黄色=3.5m听觉圈)"),
					FLinearColor(0.2f, 0.9f, 1.0f),
					4.0f
				);
			}
			else
			{
				HUD->ShowNotification(
					TEXT("【调试可视化】NPC 视野与感知范围已关闭 (按 N 开启)"),
					FLinearColor(0.7f, 0.7f, 0.7f),
					2.5f
				);
			}
		}
	}
}

void ACWCharacter::OnToggleCombatDebug()
{
	static double LastCombatDebugToggleTime = 0.0;
	const double Now = FPlatformTime::Seconds();
	if (Now - LastCombatDebugToggleTime < 0.10)
	{
		return;
	}
	LastCombatDebugToggleTime = Now;

	UCWCombatComponent::ToggleGlobalCombatDebug();
	const bool bEnabled = UCWCombatComponent::IsGlobalCombatDebugEnabled();
	if (CombatComponent)
	{
		CombatComponent->bShowCombatDebug = bEnabled;
	}
	UE_LOG(LogCW, Warning, TEXT("[Input] OnToggleCombatDebug [B] 触发! 当前战斗碰撞箱可视化=%s"), bEnabled ? TEXT("开启") : TEXT("关闭"));

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ACWHUD* HUD = Cast<ACWHUD>(PC->GetHUD()))
		{
			if (bEnabled)
			{
				HUD->ShowNotification(
					TEXT("【调试可视化】战斗碰撞盒已开启 (按 B 关闭 | 青色=拳脚节点与立体扫掠框/黄色=敌人胶囊体/橙色=75cm躯干有效判定)"),
					FLinearColor(0.2f, 1.0f, 0.4f),
					4.0f
				);
			}
			else
			{
				HUD->ShowNotification(
					TEXT("【调试可视化】战斗碰撞盒已关闭 (按 B 开启)"),
					FLinearColor(0.7f, 0.7f, 0.7f),
					2.5f
				);
			}
		}
	}
}

void ACWCharacter::OnToggleSlomo()
{
	static double LastSlomoToggleTime = 0.0;
	const double Now = FPlatformTime::Seconds();
	if (Now - LastSlomoToggleTime < 0.10)
	{
		return;
	}
	LastSlomoToggleTime = Now;

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// 循环切换全局时间流速：1.0 (正常) -> 0.20 (5倍慢放) -> 0.05 (20倍超慢放，逐帧观察出拳轨迹与扫掠盒) -> 1.0
	if (CurrentTimeDilation >= 0.95f)
	{
		CurrentTimeDilation = 0.20f;
	}
	else if (CurrentTimeDilation >= 0.15f)
	{
		CurrentTimeDilation = 0.05f;
	}
	else
	{
		CurrentTimeDilation = 1.0f;
	}

	UGameplayStatics::SetGlobalTimeDilation(World, CurrentTimeDilation);
	UE_LOG(LogCW, Warning, TEXT("[Input] OnToggleSlomo [G] 触发! 当前时间流速=%.2f"), CurrentTimeDilation);

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ACWHUD* HUD = Cast<ACWHUD>(PC->GetHUD()))
		{
			FString Msg;
			FLinearColor Color;
			if (FMath::IsNearlyEqual(CurrentTimeDilation, 1.0f))
			{
				Msg = TEXT("【时间流速】正常速度 (1.0x) | 按 G 切换慢放");
				Color = FLinearColor(0.85f, 0.85f, 0.85f);
			}
			else if (CurrentTimeDilation > 0.10f)
			{
				Msg = TEXT("【时间流速】慢放模式 (0.2x 速度) | 按 G 切换超慢放 / 恢复正常");
				Color = FLinearColor(0.3f, 0.9f, 1.0f);
			}
			else
			{
				Msg = TEXT("【时间流速】极度慢放 (0.05x 逐帧观察) | 出招扫掠与碰撞箱纤毫毕现 | 按 G 恢复正常");
				Color = FLinearColor(1.0f, 0.85f, 0.2f);
			}
			HUD->ShowNotification(Msg, Color, 3.5f);
		}
	}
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

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
	{
		HUD->ShowNotification(
			TEXT("【纯净格斗模式】当前采用纯徒手搏击与肢体动作体系（为 0.5B 语义路由与因果世界解耦）"),
			FLinearColor(0.2f, 0.85f, 1.0f), 2.5f);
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

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (ACWHUD* HUD = PC ? Cast<ACWHUD>(PC->GetHUD()) : nullptr)
	{
		HUD->ShowNotification(
			TEXT("【纯净格斗模式】徒手搏击已激活 (直拳->勾拳->飞踢 | 霸体蓄力拳 | 升龙回旋踢)"),
			FLinearColor(0.2f, 0.85f, 1.0f), 2.2f);
	}

	UpdateLocomotionAnimInstance();
}

void ACWCharacter::UpdateLocomotionAnimInstance()
{
	USkeletalMeshComponent* MeshComp = GetMesh();
	if (!MeshComp)
	{
		return;
	}

	TSubclassOf<UAnimInstance> TargetClass = nullptr;

	if (bIsStealthMode)
	{
		TargetClass = CrouchAnimBPClass;
		if (!TargetClass)
		{
			TargetClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Combat/Animations/Crouch/ABP_Crouch.ABP_Crouch_C"));
		}
	}
	else
	{
		TargetClass = UnarmedAnimBPClass;
		if (!TargetClass)
		{
			TargetClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C"));
		}
	}

	if (!TargetClass)
	{
		TargetClass = UnarmedAnimBPClass;
		if (!TargetClass)
		{
			TargetClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C"));
		}
	}

	if (TargetClass && TargetClass != CurrentAppliedAnimBPClass)
	{
		MeshComp->SetAnimInstanceClass(TargetClass);
		CurrentAppliedAnimBPClass = TargetClass;
		bRootMotionModeApplied = false;
		ApplyRootMotionMode();
		UE_LOG(LogCW, Log, TEXT("[Combat] 角色移动动画蓝图已更新: %s (潜行=%s, 纯徒手基座)"),
			*TargetClass->GetName(),
			bIsStealthMode ? TEXT("True") : TEXT("False"));
	}
}
