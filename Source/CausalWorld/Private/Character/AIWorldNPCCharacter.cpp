// Copyright AIWorld Project. All Rights Reserved.

#include "AIWorldNPCCharacter.h"
#include "EngineUtils.h"
#include "AIWorldCharacter.h"
#include "AIWorldGameModeBase.h"
#include "AIWorldHUD.h"
#include "WorldSimulation.h"
#include "WorldState.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SpecialStatsComponent.h"
#include "Components/AIWorldSmartObjectComponent.h"
#include "Dialogue/AIWorldDialogueTypes.h"

AAIWorldNPCCharacter::AAIWorldNPCCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);
	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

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

	SpecialStats = CreateDefaultSubobject<USpecialStatsComponent>(TEXT("SpecialStats"));
	SpecialStats->NPCGuid = FGuid::NewGuid();
	SpecialStats->RoleName = FName(TEXT("Faction.Guard"));
	SpecialStats->Strength = 7;
	SpecialStats->Endurance = 6;
	SpecialStats->Charisma = 4;
	SpecialStats->Intelligence = 4;
	SpecialStats->Agility = 5;
	SpecialStats->Luck = 4;
	SpecialStats->Traits.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Craven")), false));

	SmartObject = CreateDefaultSubobject<UAIWorldSmartObjectComponent>(TEXT("SmartObject"));
	SmartObject->SmartObjectID = FName(TEXT("SmartObject_Guard_Greg"));
	SmartObject->SupportedActionTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("SmartObject.Talk.Routine")), false));
	SmartObject->SupportedActionTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("SmartObject.Guard.Bribe")), false));

	DisplayName = FText::FromString(TEXT("北门哨卡守卫·格雷格"));
	BaseNegotiationDifficulty = 60;
}

void AAIWorldNPCCharacter::BeginPlay()
{
	Super::BeginPlay();
	InitialSpawnLocation = GetActorLocation();

	InitializeDialogue();

	// Guard color / NPC default color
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
}

void AAIWorldNPCCharacter::SetAvatarColor(FLinearColor NewColor)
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

bool AAIWorldNPCCharacter::CanSeeLocation(const FVector& TargetLocation, float MaxSightDistance, float FieldOfViewDegrees, const AActor* ExtraIgnoreActor) const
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

	// 1. Proximity / Close Hearing Exception:
	// Within 350 units (~3.5m), weapon clashes and combat commotion are heard regardless of facing angle,
	// provided there isn't a solid blocking wall.
	if (Dist <= 350.0f)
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

	// 2. Vision Cone Check:
	const FVector Forward = GetActorForwardVector();
	const FVector ToTarget = (TargetLocation - EyeLoc).GetSafeNormal();
	const float Dot = FVector::DotProduct(Forward, ToTarget);
	const float HalfFovCos = FMath::Cos(FMath::DegreesToRadians(FieldOfViewDegrees * 0.5f));

	if (Dot < HalfFovCos)
	{
		// Target is outside vision FOV cone
		return false;
	}

	// 3. Line-of-sight Raycast (Raytrace against WorldStatic geometry)
	FHitResult VisionHit;
	FCollisionQueryParams VisionParams(TEXT("NPCVisionTrace"), true, this);
	if (ExtraIgnoreActor)
	{
		VisionParams.AddIgnoredActor(ExtraIgnoreActor);
	}
	if (World->LineTraceSingleByChannel(VisionHit, EyeLoc, TargetLocation, ECC_WorldStatic, VisionParams))
	{
		// Sight blocked by physical wall/barrier
		return false;
	}

	return true;
}

bool AAIWorldNPCCharacter::CanSeeActor(const AActor* TargetActor, float MaxSightDistance, float FieldOfViewDegrees) const
{
	if (!TargetActor || bIsDead)
	{
		return false;
	}

	// Check sight to chest location
	const FVector TargetChest = TargetActor->GetActorLocation() + FVector(0.f, 0.f, 50.f);
	if (CanSeeLocation(TargetChest, MaxSightDistance, FieldOfViewDegrees, TargetActor))
	{
		return true;
	}

	// Check sight to head location
	const FVector TargetHead = TargetActor->GetActorLocation() + FVector(0.f, 0.f, 85.f);
	if (CanSeeLocation(TargetHead, MaxSightDistance, FieldOfViewDegrees, TargetActor))
	{
		return true;
	}

	return false;
}

void AAIWorldNPCCharacter::NotifyNearbyAlliesOfAttack(AActor* Attacker)
{
	if (!Attacker || !GetWorld())
	{
		return;
	}

	const FString MyRole = SpecialStats ? SpecialStats->RoleName.ToString() : FString();
	const bool bIsGuard = MyRole.Contains(TEXT("Guard"));

	// Non-guard civilians do not call for military guard assistance or initiate combat
	if (!bIsGuard)
	{
		return;
	}

	for (TActorIterator<AAIWorldNPCCharacter> It(GetWorld()); It; ++It)
	{
		AAIWorldNPCCharacter* Ally = *It;
		if (!Ally || Ally == this || Ally->IsDead())
		{
			continue;
		}

		// Ally must also belong to Guard / Law enforcement
		const FString AllyRole = Ally->SpecialStats ? Ally->SpecialStats->RoleName.ToString() : FString();
		if (!AllyRole.Contains(TEXT("Guard")))
		{
			continue;
		}

		// Don't re-trigger if ally is already in melee combat targeting this attacker
		if (Ally->CurrentBehaviorPackage == ENPCBehaviorPackage::Combat_Melee && Ally->CombatTarget.Get() == Attacker)
		{
			continue;
		}

		// Check if Ally can perceive the victim (this) or the attacker
		const bool bCanSeeVictim = Ally->CanSeeActor(this, 2500.0f, 135.0f);
		const bool bCanSeeAttacker = Ally->CanSeeActor(Attacker, 2500.0f, 135.0f);

		if (bCanSeeVictim || bCanSeeAttacker)
		{
			// Framework deterministic aggro response: Ally joins combat immediately!
			Ally->DispatchBehaviorPackage(ENPCBehaviorPackage::Combat_Melee);
			Ally->CombatTarget = Attacker;
			if (Ally->SpecialStats)
			{
				Ally->SpecialStats->Traits.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Emotion.Rage"), false));
			}

			// Flash ally alert color
			Ally->DamageFlashTimer = 0.35f;

			UE_LOG(LogAIWorld, Warning, TEXT("[Guard Group Aggro] %s spotted %s attacking %s! Joining combat to assist!"),
				*Ally->NPCID.ToString(), *Attacker->GetName(), *NPCID.ToString());

			// Broadcast event to single-writer WorldSimulation
			if (AAIWorldGameModeBase* GM = GetWorld()->GetAuthGameMode<AAIWorldGameModeBase>())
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

			// Show notification on player HUD
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			{
				if (AAIWorldHUD* HUD = Cast<AAIWorldHUD>(PC->GetHUD()))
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

void AAIWorldNPCCharacter::InitializeDialogue()
{
	DialogueScript = NewObject<UDialogueScriptAsset>(this);
	bool bLoaded = DialogueScript->LoadFromFile(DialogueScriptRelativePath);
	if (!bLoaded)
	{
		// Fallback in-memory script if external file is missing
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

FVector AAIWorldNPCCharacter::GetOverheadPromptLocation() const
{
	return GetActorLocation() + FVector(0.f, 0.f, 115.f);
}

void AAIWorldNPCCharacter::ReceiveDamage(float DamageAmount, AActor* Attacker)
{
	if (bIsDead)
	{
		return;
	}

	if (SpecialStats)
	{
		SpecialStats->TakeDamage(DamageAmount);
	}

	// Flash red with timer
	DamageFlashTimer = 0.20f;
	if (AvatarMesh)
	{
		UMaterialInstanceDynamic* DynMat = Cast<UMaterialInstanceDynamic>(AvatarMesh->GetMaterial(0));
		if (DynMat)
		{
			DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.12f, 0.12f));
		}
	}

	// Micro-knockback recoil from blow
	if (Attacker)
	{
		FVector BlowDir = (GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D();
		if (!BlowDir.IsNearlyZero())
		{
			AddActorWorldOffset(BlowDir * 20.f, true);
		}
	}

	// Framework deterministic group aggro: Alert all allied guards who have line-of-sight/hearing to this assault!
	NotifyNearbyAlliesOfAttack(Attacker);

	if (SpecialStats && SpecialStats->IsDead())
	{
		Die();
		return;
	}

	// Close dialogue if active
	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (AAIWorldHUD* HUD = Cast<AAIWorldHUD>(PC->GetHUD()))
			{
				if (HUD->CurrentDialogueNPC == this)
				{
					HUD->CloseDialogue();
				}
			}
		}
	}

	// Enter combat state via Action Package Dispatcher (P1-4)
	DispatchBehaviorPackage(ENPCBehaviorPackage::Combat_Melee);
	CombatTarget = Attacker;
	if (SpecialStats)
	{
		SpecialStats->Traits.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Emotion.Rage"), false));
	}

	UE_LOG(LogAIWorld, Warning, TEXT("[NPC Combat] %s entered combat against %s (Remaining HP: %.1f)"),
		*NPCID.ToString(), Attacker ? *Attacker->GetName() : TEXT("None"), SpecialStats ? SpecialStats->CurrentHealth : 0.f);
}

void AAIWorldNPCCharacter::Die()
{
	bIsDead = true;
	bIsCombatActive = false;
	bIsNPCAttacking = false;
	NPCAttackTimer = 0.0f;
	CurrentBehaviorPackage = ENPCBehaviorPackage::Dead_Ragdoll;
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);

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

	// Initialize loot container for dead NPC (Skyrim-style corpse looting)
	if (UWorld* World = GetWorld())
	{
		if (AAIWorldGameModeBase* GM = World->GetAuthGameMode<AAIWorldGameModeBase>())
		{
			if (GM->WorldState)
			{
				GM->WorldState->DeadEntities.Add(NPCID);
				FName CorpseContainerID = FName(*FString::Printf(TEXT("Corpse_%s"), *NPCID.ToString()));
				if (!GM->WorldState->Containers.Contains(CorpseContainerID))
				{
					FItemStackContainer CorpseContainer;

					// 1. Guard Iron Sword
					FItemStack SwordStack;
					SwordStack.ItemID = FName(TEXT("Item_IronSword"));
					SwordStack.Count = 1;
					SwordStack.UnitWeight = 4.5f;
					SwordStack.UnitValue = 45;
					SwordStack.bIsStolen = false;
					SwordStack.OriginalOwnerID = NPCID;
					CorpseContainer.Stacks.Add(SwordStack);

					// 2. North Gate Pass Key
					FItemStack KeyStack;
					KeyStack.ItemID = FName(TEXT("Item_GateKey"));
					KeyStack.Count = 1;
					KeyStack.UnitWeight = 0.2f;
					KeyStack.UnitValue = 100;
					KeyStack.bIsStolen = false;
					KeyStack.OriginalOwnerID = NPCID;
					CorpseContainer.Stacks.Add(KeyStack);

					// 3. Gold Coins
					FItemStack GoldStack;
					GoldStack.ItemID = FName(TEXT("Item_GoldCoin"));
					GoldStack.Count = 35;
					GoldStack.UnitWeight = 0.1f;
					GoldStack.UnitValue = 35;
					GoldStack.bIsStolen = false;
					GoldStack.OriginalOwnerID = NPCID;
					CorpseContainer.Stacks.Add(GoldStack);

					// 4. Soldier Field Ration
					FItemStack RationStack;
					RationStack.ItemID = FName(TEXT("Item_Ration"));
					RationStack.Count = 2;
					RationStack.UnitWeight = 0.8f;
					RationStack.UnitValue = 10;
					RationStack.bIsStolen = false;
					RationStack.OriginalOwnerID = NPCID;
					CorpseContainer.Stacks.Add(RationStack);

					GM->WorldState->Containers.Add(CorpseContainerID, CorpseContainer);
					UE_LOG(LogAIWorld, Log, TEXT("[NPC Combat] Initialized corpse loot container %s with 4 items"), *CorpseContainerID.ToString());
				}
			}
		}
	}

	UE_LOG(LogAIWorld, Warning, TEXT("[NPC Combat] %s died!"), *NPCID.ToString());
}

void AAIWorldNPCCharacter::Revive()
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
	}

	DispatchBehaviorPackage(ENPCBehaviorPackage::Sentry_Idle);
	UE_LOG(LogAIWorld, Display, TEXT("[NPC] %s has been revived to patrol state!"), *NPCID.ToString());
}

void AAIWorldNPCCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bIsDead)
	{
		return;
	}

	// 0. Manage Damage Flash Color reset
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

	// 1. Reactive Pursuit & Melee Combat AI
	if (CurrentBehaviorPackage == ENPCBehaviorPackage::Combat_Melee && CombatTarget.IsValid())
	{
		float Dist = FVector::Dist2D(GetActorLocation(), CombatTarget->GetActorLocation());
		FVector ToTarget = (CombatTarget->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (!ToTarget.IsNearlyZero())
		{
			FRotator TargetRot = ToTarget.Rotation();
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), TargetRot, DeltaTime, 10.0f));
		}

		// 1.1 Locomotion pursuit towards player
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
					bIsNPCAttacking = true;
					NPCAttackTimer = 0.0f;
					bDamageDeliveredThisSwing = false;
					MeleeAttackCooldown = 1.35f;
					UE_LOG(LogAIWorld, Log, TEXT("[NPC Combat] %s started melee slash swing!"), *NPCID.ToString());
				}
			}
		}

		// 1.2 Visual Melee Weapon Swing Animation
		if (bIsNPCAttacking)
		{
			const float AttackDuration = 0.42f;
			NPCAttackTimer += DeltaTime;
			float Progress = FMath::Clamp(NPCAttackTimer / AttackDuration, 0.0f, 1.0f);
			float SwingAlpha = FMath::Sin(Progress * PI);

			const FRotator RestRot(75.f, 20.f, 0.f);
			const FRotator SlashRot(-25.f, -40.f, 65.f);
			FRotator CurrentRot = FMath::Lerp(RestRot, SlashRot, SwingAlpha);

			const FVector RestLoc(30.f, 25.f, 20.f);
			const FVector SlashLoc(55.f, 10.f, -5.f);
			FVector CurrentLoc = FMath::Lerp(RestLoc, SlashLoc, SwingAlpha);

			if (MeleeWeaponMesh)
			{
				MeleeWeaponMesh->SetRelativeRotation(CurrentRot);
				MeleeWeaponMesh->SetRelativeLocation(CurrentLoc);
			}

			// Deliver damage at the peak of the swing (Progress >= 0.45)
			if (!bDamageDeliveredThisSwing && Progress >= 0.45f)
			{
				bDamageDeliveredThisSwing = true;
				if (Dist <= 175.0f)
				{
					if (AAIWorldCharacter* PlayerChar = Cast<AAIWorldCharacter>(CombatTarget.Get()))
					{
						if (AAIWorldGameModeBase* GM = GetWorld()->GetAuthGameMode<AAIWorldGameModeBase>())
						{
							bool bKilled = false;
							GM->WorldSimulation->ApplyDamage(NPCID, FName(TEXT("Player")), 12.0f, FGameplayTag::RequestGameplayTag(TEXT("Act.Combat.Hit"), false), bKilled);
							PlayerChar->ReceiveDamage(12.0f, this);
							UE_LOG(LogAIWorld, Log, TEXT("[NPC Combat] Guard struck player with melee slash!"));
						}
					}
				}
			}

			if (Progress >= 1.0f)
			{
				bIsNPCAttacking = false;
				if (MeleeWeaponMesh)
				{
					MeleeWeaponMesh->SetRelativeRotation(RestRot);
					MeleeWeaponMesh->SetRelativeLocation(RestLoc);
				}
			}
		}
	}
	// 2. Yield step-aside locomotion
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

void AAIWorldNPCCharacter::DispatchBehaviorPackage(ENPCBehaviorPackage NewPackage)
{
	CurrentBehaviorPackage = NewPackage;

	switch (NewPackage)
	{
	case ENPCBehaviorPackage::Combat_Melee:
	{
		bIsCombatActive = true;
		if (MeleeWeaponMesh)
		{
			// Brandish weapon forward in offensive stance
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
		UE_LOG(LogAIWorld, Warning, TEXT("[NPC ActionPackage] %s entered Combat_Melee stance!"), *NPCID.ToString());
		break;
	}
	case ENPCBehaviorPackage::Yield_OpenGate:
	{
		bHasYielded = true;
		bIsCombatActive = false;
		if (MeleeWeaponMesh)
		{
			// Lower weapon to side peacefully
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

		// Retract / open North Gate Barrier if present
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				if (It->ActorHasTag(FName(TEXT("NorthGateBarrier"))))
				{
					It->SetActorEnableCollision(false);
					It->SetActorHiddenInGame(true);
					UE_LOG(LogAIWorld, Display, TEXT("[NPC ActionPackage] North Gate Barrier retracted!"));
				}
			}

			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				if (AAIWorldHUD* HUD = Cast<AAIWorldHUD>(PC->GetHUD()))
				{
					HUD->ShowNotification(TEXT("【哨卡放行】北门守卫移步至路旁，哨卡大门已开启！"), FLinearColor(0.2f, 0.9f, 0.4f));
				}
			}

			// If a gate guard yields, also instruct fellow gate sentries within 600 units to stand down and yield
			for (TActorIterator<AAIWorldNPCCharacter> AllyIt(World); AllyIt; ++AllyIt)
			{
				AAIWorldNPCCharacter* OtherGuard = *AllyIt;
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
		UE_LOG(LogAIWorld, Display, TEXT("[NPC ActionPackage] %s transitioned to Yield_OpenGate!"), *NPCID.ToString());
		break;
	}
	default:
		break;
	}
}
