// Copyright CausalWorld Project. All Rights Reserved.

#include "Character/CWNPCCharacter.h"
#include "Character/CWNPCPerceptionComponent.h"
#include "Character/CWNPCCombatLibrary.h"
#include "AI/CWTerritoryEscalationComponent.h"
#include "AI/CWNPCCognitiveComponent.h"
#include "Camera/CameraComponent.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWWeaponDataAsset.h"
#include "EngineUtils.h"
#include "Character/CWCharacter.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWHUD.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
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
#include "Simulation/CWSpecialStatsComponent.h"
#include "Interaction/CWSmartObjectComponent.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "Dialogue/CWTopicCardDataAsset.h"
#include "Simulation/Quest/CWPreemptiveFactTracker.h"
#include "Dialogue/CWDialogueTypes.h"
#include "Dialogue/CWDialogueScriptAsset.h"
#include "Dialogue/CWDialogueSession.h"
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

	// 4. SPECIAL 核心属性组件 (UCWSpecialStatsComponent)
	SpecialStats = CreateDefaultSubobject<UCWSpecialStatsComponent>(TEXT("SpecialStats"));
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
	PerceptionComponent = CreateDefaultSubobject<UCWNPCPerceptionComponent>(TEXT("PerceptionComponent"));
	TerritoryEscalation = CreateDefaultSubobject<UCWTerritoryEscalationComponent>(TEXT("TerritoryEscalation"));
	CognitiveComponent = CreateDefaultSubobject<UCWNPCCognitiveComponent>(TEXT("CognitiveComponent"));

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

	// Step 2: 黑盐修道院 NPC 绑定专属传统 RPG 问询对白（Plan A 单一对话流 + 上下文一键进入出示/指证抽屉），并配置差异化外观识别色
	const FString NPCIDString = NPCID.ToString();
	if (NPCIDString.Contains(TEXT("Vael")) || NPCIDString.Contains(TEXT("Corvus")) ||
		NPCIDString.Contains(TEXT("Nera")) || NPCIDString.Contains(TEXT("Dorn")))
	{
		if (NPCID == FName(TEXT("NPC_InquisitorVael")))
		{
			DialogueScriptRelativePath = TEXT("Narrative/Dialogues/Mirehaven_Vael.dialogue");
			AvatarBaseColor = FLinearColor(0.65f, 0.14f, 0.18f, 1.0f);
		}
		else if (NPCID == FName(TEXT("NPC_AbbotCorvus")))
		{
			DialogueScriptRelativePath = TEXT("Narrative/Dialogues/Mirehaven_Corvus.dialogue");
			AvatarBaseColor = FLinearColor(0.26f, 0.16f, 0.42f, 1.0f);
		}
		else if (NPCID == FName(TEXT("NPC_ApothecaryNera")))
		{
			DialogueScriptRelativePath = TEXT("Narrative/Dialogues/Mirehaven_Nera.dialogue");
			AvatarBaseColor = FLinearColor(0.16f, 0.48f, 0.30f, 1.0f);
		}
		else if (NPCID == FName(TEXT("NPC_CaravanMasterDorn")))
		{
			DialogueScriptRelativePath = TEXT("Narrative/Dialogues/Mirehaven_Dorn.dialogue");
			AvatarBaseColor = FLinearColor(0.68f, 0.45f, 0.16f, 1.0f);
		}
		InitializeDialogue();
		if (UMaterialInstanceDynamic* SkelMat = GetMesh() ? GetMesh()->CreateAndSetMaterialInstanceDynamic(0) : nullptr)
		{
			SkelMat->SetVectorParameterValue(TEXT("Tint"), AvatarBaseColor);
			SkelMat->SetVectorParameterValue(TEXT("BaseColor"), AvatarBaseColor);
		}
		// 挂载贴合躯干的双面阵营罩袍/披风与个体辨识饰件（前后远距一眼区分 4 名修道院 NPC）
		if (GetMesh() && GetMesh()->DoesSocketExist(FName(TEXT("spine_03"))))
		{
			UStaticMesh* CubeAsset = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
			UStaticMesh* CylAsset = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
			UMaterialInterface* BaseColorMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
			if (!BaseColorMat)
			{
				BaseColorMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environments/Materials/M_FlatCol.M_FlatCol"));
			}
			auto MakeRolePiece = [&](const TCHAR* CompName, UStaticMesh* MeshAsset, FName Socket, const FVector& RelLoc, const FRotator& RelRot, const FVector& RelScale, const FLinearColor& PieceCol, float Roughness = 0.65f, float Metallic = 0.05f)
			{
				if (!MeshAsset || !GetMesh()->DoesSocketExist(Socket))
				{
					return;
				}
				UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, CompName);
				if (!Comp)
				{
					return;
				}
				Comp->SetStaticMesh(MeshAsset);
				Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Comp->RegisterComponent();
				Comp->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
				Comp->SetRelativeLocation(RelLoc);
				Comp->SetRelativeRotation(RelRot);
				Comp->SetRelativeScale3D(RelScale);
				if (BaseColorMat)
				{
					if (UMaterialInstanceDynamic* Dyn = UMaterialInstanceDynamic::Create(BaseColorMat, this))
					{
						Dyn->SetVectorParameterValue(TEXT("Color"), PieceCol);
						Dyn->SetVectorParameterValue(TEXT("BaseColor"), PieceCol);
						Dyn->SetScalarParameterValue(TEXT("Roughness"), Roughness);
						Dyn->SetScalarParameterValue(TEXT("Metallic"), Metallic);
						Comp->SetMaterial(0, Dyn);
					}
				}
			};

			// 1. 贴合躯干前后罩袍 (X=左右宽, Y=前后厚, Z=上下高) 与合身肩披
			MakeRolePiece(TEXT("MirehavenRoleTabard"), CubeAsset, FName(TEXT("spine_03")), FVector(0.0f, 0.0f, 2.0f), FRotator::ZeroRotator, FVector(0.30f, 0.25f, 0.38f), AvatarBaseColor, 0.72f, 0.05f);
			MakeRolePiece(TEXT("MirehavenRoleCloak"), CubeAsset, FName(TEXT("spine_03")), FVector(0.0f, -12.5f, -4.0f), FRotator(0.0f, 0.0f, 4.0f), FVector(0.34f, 0.04f, 0.56f), AvatarBaseColor * 0.78f, 0.80f, 0.0f);

			// 2. 个体辨识特征：裁判官金边肩领 / 院长高冠 / 草药商药囊 / 商队领队重甲左肩
			if (NPCID == FName(TEXT("NPC_InquisitorVael")))
			{
				MakeRolePiece(TEXT("MirehavenRoleCollar"), CubeAsset, FName(TEXT("spine_03")), FVector(0.0f, 0.0f, 21.0f), FRotator::ZeroRotator, FVector(0.42f, 0.26f, 0.07f), FLinearColor(0.88f, 0.70f, 0.20f, 1.0f), 0.30f, 0.85f);
			}
			else if (NPCID == FName(TEXT("NPC_AbbotCorvus")))
			{
				// 采用正肩圣带护领（spine_03 轴向稳定），避免 head 骨骼侧倾导致头冠偏移
				MakeRolePiece(TEXT("MirehavenRoleStole"), CubeAsset, FName(TEXT("spine_03")), FVector(0.0f, 1.5f, 20.5f), FRotator::ZeroRotator, FVector(0.44f, 0.28f, 0.07f), FLinearColor(0.88f, 0.72f, 0.22f, 1.0f), 0.35f, 0.70f);
			}
			else if (NPCID == FName(TEXT("NPC_ApothecaryNera")))
			{
				MakeRolePiece(TEXT("MirehavenRoleSatchel"), CubeAsset, FName(TEXT("spine_03")), FVector(-17.0f, 4.0f, -10.0f), FRotator(0.0f, 0.0f, -10.0f), FVector(0.12f, 0.20f, 0.18f), FLinearColor(0.48f, 0.32f, 0.14f, 1.0f), 0.78f, 0.0f);
			}
			else if (NPCID == FName(TEXT("NPC_CaravanMasterDorn")))
			{
				MakeRolePiece(TEXT("MirehavenRolePauldron"), CubeAsset, FName(TEXT("spine_03")), FVector(-19.0f, 0.0f, 14.0f), FRotator(0.0f, 0.0f, 14.0f), FVector(0.18f, 0.24f, 0.14f), FLinearColor(0.32f, 0.22f, 0.12f, 1.0f), 0.50f, 0.35f);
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
		if (GM->WorldState && GM->WorldSimulation)
		{
			if (!GM->WorldState->HasEntityHealth(NPCID))
			{
				const float InitHP = SpecialStats ? SpecialStats->GetMaxHealth() : 100.0f;
				GM->WorldSimulation->SyncEntityHealth(NPCID, InitHP);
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


void ACWNPCCharacter::InitializeDialogue()
{
	if (DialogueScriptRelativePath.IsEmpty())
	{
		DialogueScript = nullptr;
		DialogueSession = nullptr;
		return;
	}

	DialogueScript = NewObject<UCWDialogueScriptAsset>(this);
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

	DialogueSession = NewObject<UCWDialogueSession>(this);

	// 自动加载黑盐修道院或同前缀的扁平事实黑板话题清单 (Content/Narrative/Topics/Mirehaven_Topics.csv)
	if (!TopicCardAsset && NPCID != NAME_None)
	{
		UCWTopicCardDataAsset* LoadedTopics = NewObject<UCWTopicCardDataAsset>(this);
		if (LoadedTopics->LoadFromCSVFile(TEXT("Narrative/Topics/Mirehaven_Topics.csv"), NPCID))
		{
			TopicCardAsset = LoadedTopics;
		}
	}
	if (TopicCardAsset)
	{
		DialogueSession->SetTopicCardAsset(TopicCardAsset);
	}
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
					if (CurrentBehaviorPackage == ECWNPCBehaviorPackage::Combat_Melee)
					{
						DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.15f, 0.15f));
					}
					else if (CurrentBehaviorPackage == ECWNPCBehaviorPackage::Yield_OpenGate)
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
		if (CurrentBehaviorPackage == ECWNPCBehaviorPackage::Combat_Melee && CombatTarget.IsValid())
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
		else if (CurrentBehaviorPackage == ECWNPCBehaviorPackage::Yield_OpenGate)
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

void ACWNPCCharacter::DispatchBehaviorPackage(ECWNPCBehaviorPackage NewPackage)
{
	CurrentBehaviorPackage = NewPackage;

	switch (NewPackage)
	{
	case ECWNPCBehaviorPackage::Combat_Melee:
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
	case ECWNPCBehaviorPackage::Yield_OpenGate:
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

		// 收起/打开北门实体路障（统一经 UCWInteractionFlowDispatcher 停用碰撞）
		if (UWorld* World = GetWorld())
		{
			UCWInteractionFlowDispatcher::RetractNorthGateBarriers(World);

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
							if (OtherGuard->CurrentBehaviorPackage != ECWNPCBehaviorPackage::Yield_OpenGate)
							{
								OtherGuard->DispatchBehaviorPackage(ECWNPCBehaviorPackage::Yield_OpenGate);
							}
						}
					}
				}
			}
		}
		UE_LOG(LogCW, Display, TEXT("[NPC ActionPackage] %s 状态机转换为 Yield_OpenGate！"), *NPCID.ToString());
		break;
	}
	case ECWNPCBehaviorPackage::Sentry_Idle:
	{
		bIsCombatActive = false;
		if (MeleeWeaponMesh)
		{
			// 回到待命状态：放下兵刃垂于身侧
			MeleeWeaponMesh->SetRelativeRotation(FRotator(0.f, 0.f, 0.f));
			MeleeWeaponMesh->SetRelativeLocation(FVector(20.f, 32.f, -10.f));
		}
		break;
	}
	default:
		break;
	}

	// 行为包切换后同步刷新移动速度约束
	UpdateMovementConstraints();
}


ACWAIController* ACWNPCCharacter::GetCWAIController() const
{
	return Cast<ACWAIController>(GetController());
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

bool ACWNPCCharacter::PlayGesture(FName GestureName, float PlayRate, bool bUpperBodyOnly)
{
	if (!GetMesh() || !GetMesh()->GetAnimInstance() || bIsDead)
	{
		return false;
	}

	FString AnimPath;
	const FString NameStr = GestureName.ToString().ToLower();
	bool bDefaultFullBody = false;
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
	else if (NameStr.Contains(TEXT("work")) || NameStr.Contains(TEXT("device")) || NameStr.Contains(TEXT("brew")) || NameStr.Contains(TEXT("craft")))
	{
		AnimPath = TEXT("/Game/Combat/Animations/Gestures/MM_Working_On_Device.MM_Working_On_Device");
		bDefaultFullBody = true;
	}
	else if (NameStr.Contains(TEXT("kneel")) || NameStr.Contains(TEXT("inspect")) || NameStr.Contains(TEXT("examine")))
	{
		AnimPath = TEXT("/Game/Combat/Animations/Gestures/MM_Kneeling_Inspecting.MM_Kneeling_Inspecting");
		bDefaultFullBody = true;
	}
	else if (NameStr.Contains(TEXT("pray")))
	{
		AnimPath = TEXT("/Game/Combat/Animations/Gestures/MM_Praying.MM_Praying");
		bDefaultFullBody = true;
	}
	else if (NameStr.Contains(TEXT("think")) || NameStr.Contains(TEXT("study")))
	{
		AnimPath = TEXT("/Game/Combat/Animations/Gestures/MM_Thinking.MM_Thinking");
	}
	else if (NameStr.Contains(TEXT("look")) || NameStr.Contains(TEXT("search")))
	{
		AnimPath = TEXT("/Game/Combat/Animations/Gestures/MM_Looking_Around.MM_Looking_Around");
	}
	else if (NameStr.Contains(TEXT("argu")) || NameStr.Contains(TEXT("warn")))
	{
		AnimPath = TEXT("/Game/Combat/Animations/Gestures/MM_Standing_Arguing.MM_Standing_Arguing");
	}
	else if (NameStr.Contains(TEXT("place")) || NameStr.Contains(TEXT("tend")) || NameStr.Contains(TEXT("warm")))
	{
		AnimPath = TEXT("/Game/Combat/Animations/Gestures/MM_Tender_Placement.MM_Tender_Placement");
		bDefaultFullBody = true;
	}
	else
	{
		AnimPath = TEXT("/Game/Combat/Animations/Gestures/MM_Talking.MM_Talking");
	}

	if (UAnimSequence* AnimSeq = LoadObject<UAnimSequence>(nullptr, *AnimPath))
	{
		const FName TargetSlot = (bUpperBodyOnly && !bDefaultFullBody) ? FName(TEXT("UpperBody")) : FName(TEXT("DefaultSlot"));
		GetMesh()->GetAnimInstance()->PlaySlotAnimationAsDynamicMontage(
			AnimSeq, TargetSlot, 0.15f, 0.20f, PlayRate);
		UE_LOG(LogCW, Log, TEXT("[NPC Gesture] %s 播放动作 %s (Slot=%s, Rate=%.2f)"),
			*NPCID.ToString(), *AnimPath, *TargetSlot.ToString(), PlayRate);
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

UCWNPCPerceptionComponent* ACWNPCCharacter::GetPerceptionComponent() const
{
	if (PerceptionComponent)
	{
		return PerceptionComponent;
	}
	return FindComponentByClass<UCWNPCPerceptionComponent>();
}

UCWNPCCognitiveComponent* ACWNPCCharacter::GetCognitiveComponent() const
{
	if (CognitiveComponent)
	{
		return CognitiveComponent;
	}
	return FindComponentByClass<UCWNPCCognitiveComponent>();
}

// ==========================================
// 感知组件转发（由 UCWNPCPerceptionComponent 承载）
// ==========================================

bool ACWNPCCharacter::CanSeeLocation(const FVector& TargetLocation, float MaxSightDistance, float FieldOfViewDegrees, const AActor* ExtraIgnoreActor) const
{
	const UCWNPCPerceptionComponent* Perc = GetPerceptionComponent();
	return Perc ? Perc->CanSeeLocation(TargetLocation, MaxSightDistance, FieldOfViewDegrees, ExtraIgnoreActor) : false;
}

bool ACWNPCCharacter::CanSeeActor(const AActor* TargetActor, float MaxSightDistance, float FieldOfViewDegrees) const
{
	const UCWNPCPerceptionComponent* Perc = GetPerceptionComponent();
	return Perc ? Perc->CanSeeActor(TargetActor, MaxSightDistance, FieldOfViewDegrees) : false;
}

void ACWNPCCharacter::NotifyNearbyAlliesOfAttack(AActor* Attacker)
{
	if (UCWNPCPerceptionComponent* Perc = GetPerceptionComponent())
	{
		Perc->NotifyNearbyAlliesOfAttack(Attacker);
	}
}

void ACWNPCCharacter::DrawPerceptionDebug(float DeltaTime)
{
	if (UCWNPCPerceptionComponent* Perc = GetPerceptionComponent())
	{
		Perc->DrawPerceptionDebug(DeltaTime);
	}
}

// ==========================================
// 战斗与生命周期接口及工具库转发
// ==========================================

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

FName ACWNPCCharacter::GetPocketContainerID() const
{
	return FName(*FString::Printf(TEXT("Pocket_%s"), *NPCID.ToString()));
}

void ACWNPCCharacter::ReceiveDamage(float DamageAmount, AActor* Attacker, float PoiseDamageOverride)
{
	UCWNPCCombatLibrary::ReceiveDamage(this, DamageAmount, Attacker, PoiseDamageOverride);
}

bool ACWNPCCharacter::TriggerMeleeAttack(AActor* TargetActor)
{
	return UCWNPCCombatLibrary::TriggerMeleeAttack(this, TargetActor);
}

void ACWNPCCharacter::Die()
{
	if (ACWAIController* AI = GetCWAIController())
	{
		AI->ReleaseActiveSmartObjectSlot();
	}
	UCWNPCCombatLibrary::Die(this);
}

void ACWNPCCharacter::InitializePocketContainer()
{
	UCWNPCCombatLibrary::InitializePocketContainer(this);
}

void ACWNPCCharacter::Revive()
{
	UCWNPCCombatLibrary::Revive(this);
}

void ACWNPCCharacter::EquipWeapon(UCWWeaponDataAsset* WeaponData)
{
	UCWNPCCombatLibrary::EquipWeapon(this, WeaponData);
}

void ACWNPCCharacter::HandleWeaponEquipped(UCWWeaponDataAsset* WeaponData)
{
	UCWNPCCombatLibrary::HandleWeaponEquipped(this, WeaponData);
}
