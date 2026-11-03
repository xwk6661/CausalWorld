#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "EngineUtils.h"
#include "Simulation/WorldSimulation.h"
// Copyright AIWorld Project. All Rights Reserved.

#include "AIWorldCharacter.h"
#include "AIWorldNPCCharacter.h"
#include "AIWorldInteractionComponent.h"
#include "AIWorldItemActor.h"
#include "AIWorldHUD.h"
#include "AIWorldGameModeBase.h"
#include "WorldState.h"
#include "AIWorldLog.h"
#include "SpecialStatsComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Animation/AnimMontage.h"

AAIWorldCharacter::AAIWorldCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);
	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	GetCharacterMovement()->JumpZVelocity = 500.0f;
	GetCharacterMovement()->AirControl = 0.2f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 350.0f;
	CameraBoom->SocketOffset = FVector(0.f, 45.f, 55.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = false;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	InteractionComponent = CreateDefaultSubobject<UAIWorldInteractionComponent>(TEXT("InteractionComponent"));
	InteractionComponent->TraceDistance = 400.0f;
	InteractionComponent->MagneticSnapRadius = 50.0f;
	InteractionComponent->MagneticSnapMaxAngle = 15.0f;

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
	SpecialStats->SkillLevelUpPoints.Add(FName(TEXT("Speech")), 15); // Derived speech = 2 + 12 + 3 + 15 = 32 -> ~50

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
	MeleeWeaponMesh->SetRelativeScale3D(FVector(0.12f, 0.12f, 0.95f));
}

void AAIWorldCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (AvatarMesh)
	{
		UMaterialInstanceDynamic* DynMat = AvatarMesh->CreateAndSetMaterialInstanceDynamic(0);
		if (DynMat)
		{
			DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.5f, 0.85f));
		}
	}

	if (MeleeWeaponMesh)
	{
		UMaterialInstanceDynamic* WepMat = MeleeWeaponMesh->CreateAndSetMaterialInstanceDynamic(0);
		if (WepMat)
		{
			WepMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.85f, 0.92f, 1.0f));
		}
	}
}

void AAIWorldCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AAIWorldCharacter::MoveForward);
	PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AAIWorldCharacter::MoveRight);
	PlayerInputComponent->BindAxis(TEXT("Turn"), this, &AAIWorldCharacter::Turn);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &AAIWorldCharacter::LookUp);

	PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &AAIWorldCharacter::OnInteract).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::R, IE_Pressed, this, &AAIWorldCharacter::OnDropItem).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::I, IE_Pressed, this, &AAIWorldCharacter::OnToggleInventory).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &AAIWorldCharacter::OnToggleInventory).bExecuteWhenPaused = true;

	PlayerInputComponent->BindKey(EKeys::One, IE_Pressed, this, &AAIWorldCharacter::OnKeyOne).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AAIWorldCharacter::OnKeyTwo).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &AAIWorldCharacter::OnKeyThree).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::Four, IE_Pressed, this, &AAIWorldCharacter::OnKeyFour).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AAIWorldCharacter::OnKeyEscape).bExecuteWhenPaused = true;

	PlayerInputComponent->BindAction(TEXT("Attack"), IE_Pressed, this, &AAIWorldCharacter::OnLeftClick);
}

void AAIWorldCharacter::MoveForward(float Value)
{
	if (IsInputBlockedForUI()) return;
	if ((Controller != nullptr) && (Value != 0.0f))
	{
		const FRotator Rotation = Controller->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);
		const FVector Direction = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		AddMovementInput(Direction, Value);
	}
}

void AAIWorldCharacter::MoveRight(float Value)
{
	if (IsInputBlockedForUI()) return;
	if ((Controller != nullptr) && (Value != 0.0f))
	{
		const FRotator Rotation = Controller->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);
		const FVector Direction = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
		AddMovementInput(Direction, Value);
	}
}

void AAIWorldCharacter::Turn(float Value)
{
	if (IsInputBlockedForUI()) return;
	AddControllerYawInput(Value);
}

void AAIWorldCharacter::LookUp(float Value)
{
	if (IsInputBlockedForUI()) return;
	AddControllerPitchInput(Value);
}

bool AAIWorldCharacter::IsInputBlockedForUI() const
{
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AAIWorldHUD* AIHUD = Cast<AAIWorldHUD>(PC->GetHUD()))
		{
			if (AIHUD->IsAnyModalOpen())
			{
				return true;
			}
		}
	}
	return false;
}

void AAIWorldCharacter::NotifyUIClosed()
{
	LastUIClosedTimestamp = FPlatformTime::Seconds();
}

void AAIWorldCharacter::OnInteract()
{
	if (FPlatformTime::Seconds() - LastUIClosedTimestamp < 0.25)
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(GetController());
	AAIWorldHUD* AIHUD = PC ? Cast<AAIWorldHUD>(PC->GetHUD()) : nullptr;

	if (AIHUD)
	{
		if (AIHUD->IsLootingOpen())
		{
			AIHUD->CloseLooting();
			UE_LOG(LogAIWorld, Log, TEXT("[Player] Key [E] closed looting modal."));
			return;
		}
		if (AIHUD->IsPauseMenuOpen())
		{
			AIHUD->ClosePauseMenu();
			UE_LOG(LogAIWorld, Log, TEXT("[Player] Key [E] closed pause menu."));
			return;
		}
		if (AIHUD->IsDialogueOpen())
		{
			AIHUD->CloseDialogue();
			UE_LOG(LogAIWorld, Log, TEXT("[Player] Key [E] closed dialogue modal."));
			return;
		}
		if (AIHUD->IsInventoryOpen())
		{
			AIHUD->CloseInventory();
			UE_LOG(LogAIWorld, Log, TEXT("[Player] Key [E] closed inventory modal."));
			return;
		}
	}

	if (InteractionComponent)
	{
		bool bSuccess = InteractionComponent->TryInteract();
		UE_LOG(LogAIWorld, Log, TEXT("[Player] Key [E] pressed -> Interaction result: %s"), bSuccess ? TEXT("SUCCESS") : TEXT("NONE"));
	}
}

void AAIWorldCharacter::OnKeyOne()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	AAIWorldHUD* AIHUD = PC ? Cast<AAIWorldHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD && AIHUD->IsDialogueOpen())
	{
		AIHUD->ExecuteChannelOption(1);
		UE_LOG(LogAIWorld, Log, TEXT("[Player] Selected Channel 1 in dialogue."));
	}
}

void AAIWorldCharacter::OnKeyTwo()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	AAIWorldHUD* AIHUD = PC ? Cast<AAIWorldHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD && AIHUD->IsDialogueOpen())
	{
		AIHUD->ExecuteChannelOption(2);
		UE_LOG(LogAIWorld, Log, TEXT("[Player] Selected Channel 2 in dialogue."));
	}
}

void AAIWorldCharacter::OnKeyThree()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	AAIWorldHUD* AIHUD = PC ? Cast<AAIWorldHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD && AIHUD->IsDialogueOpen())
	{
		AIHUD->ExecuteChannelOption(3);
		UE_LOG(LogAIWorld, Log, TEXT("[Player] Selected Channel 3 in dialogue."));
	}
}

void AAIWorldCharacter::OnKeyFour()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	AAIWorldHUD* AIHUD = PC ? Cast<AAIWorldHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD && AIHUD->IsDialogueOpen())
	{
		AIHUD->ExecuteChannelOption(4);
		UE_LOG(LogAIWorld, Log, TEXT("[Player] Selected Option 4 in dialogue."));
	}
}

void AAIWorldCharacter::OnKeyEscape()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	AAIWorldHUD* AIHUD = PC ? Cast<AAIWorldHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD)
	{
		if (AIHUD->IsLootingOpen())
		{
			AIHUD->CloseLooting();
			UE_LOG(LogAIWorld, Log, TEXT("[Player] Key [Escape] closed looting modal."));
		}
		else if (AIHUD->IsInventoryOpen())
		{
			AIHUD->CloseInventory();
			UE_LOG(LogAIWorld, Log, TEXT("[Player] Key [Escape] closed inventory modal."));
		}
		else if (AIHUD->IsDialogueOpen())
		{
			AIHUD->CloseDialogue();
			UE_LOG(LogAIWorld, Log, TEXT("[Player] Key [Escape] closed dialogue modal."));
		}
		else if (AIHUD->IsPauseMenuOpen())
		{
			AIHUD->ClosePauseMenu();
			UE_LOG(LogAIWorld, Log, TEXT("[Player] Key [Escape] closed pause menu."));
		}
		else
		{
			AIHUD->OpenPauseMenu();
			UE_LOG(LogAIWorld, Log, TEXT("[Player] Key [Escape] opened pause menu."));
		}
	}
}

void AAIWorldCharacter::OnToggleInventory()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	AAIWorldHUD* AIHUD = PC ? Cast<AAIWorldHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD)
	{
		AIHUD->ToggleInventory();
	}
}

void AAIWorldCharacter::UpdateMovementConstraints()
{
	if (!SpecialStats || !GetCharacterMovement())
	{
		return;
	}

	if (SpecialStats->IsOverencumbered())
	{
		GetCharacterMovement()->MaxWalkSpeed = 160.0f;
		GetCharacterMovement()->JumpZVelocity = 0.0f;
		UE_LOG(LogAIWorld, Warning, TEXT("[Player] OVERENCUMBERED! Current: %.1fkg / Max: %.1fkg (Walk Speed limited to 160, Jump disabled)"),
			SpecialStats->CurrentCarryWeight, SpecialStats->GetMaxCarryWeight());
	}
	else
	{
		GetCharacterMovement()->MaxWalkSpeed = 500.0f;
		GetCharacterMovement()->JumpZVelocity = 500.0f;
	}
}

void AAIWorldCharacter::OnLeftClick()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	AAIWorldHUD* AIHUD = PC ? Cast<AAIWorldHUD>(PC->GetHUD()) : nullptr;
	if (AIHUD && AIHUD->IsAnyModalOpen())
	{
		AIHUD->HandleMouseClick();
		return;
	}

	// Debounce: prevent click that closes UI modal from triggering attack in game
	if (FPlatformTime::Seconds() - LastUIClosedTimestamp < 0.25)
	{
		return;
	}

	StartMeleeAttack();
}

void AAIWorldCharacter::OnDropItem()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	AAIWorldHUD* AIHUD = PC ? Cast<AAIWorldHUD>(PC->GetHUD()) : nullptr;

	// In corpse looting mode, [R] serves as Skyrim-style "Take All" (Loot All)
	if (AIHUD && AIHUD->IsLootingOpen())
	{
		AIHUD->LootAllItems();
		return;
	}

	if (IsInputBlockedForUI()) return;
	UWorld* World = GetWorld();
	AAIWorldGameModeBase* GM = World ? World->GetAuthGameMode<AAIWorldGameModeBase>() : nullptr;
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

void AAIWorldCharacter::DropTestItem()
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

	AAIWorldItemActor* DroppedItem = World->SpawnActor<AAIWorldItemActor>(AAIWorldItemActor::StaticClass(), SpawnLoc, FRotator::ZeroRotator, SpawnParams);
	if (DroppedItem)
	{
		DroppedItem->ItemUniqueId = FName(TEXT("Item_Woodcutter_Axe"));
		DroppedItem->DisplayName = FText::FromString(TEXT("木工伐木斧"));
		DroppedItem->OriginalOwnerID = FName(TEXT("Town"));
		DroppedItem->bIsStolen = false;
		DroppedItem->DropFrom(SpawnLoc, LaunchVel);

		UE_LOG(LogAIWorld, Log, TEXT("[Player] Dropped physics item %s with velocity %s"),
			*DroppedItem->ItemUniqueId.ToString(), *LaunchVel.ToString());
	}
}

void AAIWorldCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 1. Regenerate AP
	if (SpecialStats)
	{
		SpecialStats->RegenerateActionPoints(DeltaTime, 12.0f);
	}

	// 1.1 Manage Damage Flash Color reset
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

	// 2. Melee slash arc interpolation (Moving Cylinder Attack)
	if (bIsAttacking)
	{
		AttackTimer += DeltaTime;
		float Alpha = FMath::Clamp(AttackTimer / AttackDuration, 0.0f, 1.0f);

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
			float SubAlpha = Alpha / 0.25f;
			CurrentLoc = FMath::Lerp(RestLoc, WindupLoc, SubAlpha);
			CurrentRot = FMath::Lerp(RestRot, WindupRot, SubAlpha);
		}
		else if (Alpha < 0.65f)
		{
			float SubAlpha = (Alpha - 0.25f) / 0.40f;
			CurrentLoc = FMath::Lerp(WindupLoc, SlashPeakLoc, SubAlpha);
			CurrentRot = FMath::Lerp(WindupRot, SlashPeakRot, SubAlpha);
			CurrentScale = FVector(0.16f, 0.16f, 1.25f); // Kinetic smear stretch

			// Perform sweep hit detection at peak slash
			if (!bHitAppliedThisSwing && Alpha >= 0.35f)
			{
				bHitAppliedThisSwing = true;

				UWorld* World = GetWorld();
				if (World)
				{
					FVector Start = GetActorLocation() + (GetActorForwardVector() * 30.0f) + FVector(0.f, 0.f, 20.0f);
					FVector End = Start + (GetActorForwardVector() * 160.0f);
					FCollisionShape SphereShape = FCollisionShape::MakeSphere(70.0f);

					TArray<FHitResult> Hits;
					FCollisionQueryParams TraceParams(TEXT("MeleeSlashSweep"), false, this);
					if (World->SweepMultiByChannel(Hits, Start, End, FQuat::Identity, ECC_Pawn, SphereShape, TraceParams))
					{
						for (const FHitResult& Hit : Hits)
						{
							if (AAIWorldNPCCharacter* TargetNPC = Cast<AAIWorldNPCCharacter>(Hit.GetActor()))
							{
								if (!TargetNPC->IsDead())
								{
									float BaseDMG = SpecialStats ? SpecialStats->GetMeleeDamage() : 18.0f;
									bool bCrit = SpecialStats && (FMath::FRandRange(0.f, 100.f) < SpecialStats->GetCriticalChance());
									float FinalDMG = bCrit ? (BaseDMG * 1.75f) : BaseDMG;

									AAIWorldGameModeBase* GM = World->GetAuthGameMode<AAIWorldGameModeBase>();
									bool bKilled = false;
									if (GM && GM->WorldSimulation)
									{
										GM->WorldSimulation->ApplyDamage(
											FName(TEXT("Player")),
											TargetNPC->NPCID,
											FinalDMG,
											FGameplayTag::RequestGameplayTag(TEXT("Act.Combat.Hit"), false),
											bKilled
										);
									}

									TargetNPC->ReceiveDamage(FinalDMG, this);

									// Knockback Impulse
									FVector KnockDir = (TargetNPC->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
									TargetNPC->LaunchCharacter(KnockDir * 320.0f + FVector(0.f, 0.f, 140.0f), true, true);

									// HUD Hit Feedback
									APlayerController* PC = Cast<APlayerController>(GetController());
									if (PC)
									{
										if (AAIWorldHUD* AIHUD = Cast<AAIWorldHUD>(PC->GetHUD()))
										{
											AIHUD->ShowHitMarker();
											AIHUD->AddFloatingDamage(FinalDMG, bCrit, TargetNPC->GetActorLocation() + FVector(0.f, 0.f, 80.f));
										}
									}

									UE_LOG(LogAIWorld, Log, TEXT("[Combat] Player cylinder slash hit %s for %.1f damage (Crit=%s, TargetDead=%s)"),
										*TargetNPC->NPCID.ToString(), FinalDMG, bCrit ? TEXT("True") : TEXT("False"), bKilled ? TEXT("True") : TEXT("False"));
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

void AAIWorldCharacter::StartMeleeAttack()
{
	if (bIsAttacking || (SpecialStats && SpecialStats->IsDead()))
	{
		return;
	}

	const float APCost = 15.0f;
	if (SpecialStats && !SpecialStats->ConsumeActionPoints(APCost))
	{
		UE_LOG(LogAIWorld, Log, TEXT("[Player] Melee swing failed: Not enough stamina (AP: %.1f < %.1f)"),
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
	UE_LOG(LogAIWorld, Log, TEXT("[Player] Started melee slash swing (Moving cylinder)"));
}

void AAIWorldCharacter::ReceiveDamage(float DamageAmount, AActor* Attacker)
{
	if (SpecialStats)
	{
		SpecialStats->TakeDamage(DamageAmount);
	}

	// Flash avatar red with auto-recovery timer
	DamageFlashTimer = 0.22f;
	if (AvatarMesh)
	{
		UMaterialInstanceDynamic* DynMat = Cast<UMaterialInstanceDynamic>(AvatarMesh->GetMaterial(0));
		if (DynMat)
		{
			DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.15f, 0.15f));
		}
	}

	// Visual knockback impulse away from attacker
	if (Attacker)
	{
		FVector KnockDir = (GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D();
		if (!KnockDir.IsNearlyZero())
		{
			LaunchCharacter(KnockDir * 200.f + FVector(0.f, 0.f, 80.f), false, false);
		}
	}

	// HUD damage notification
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AAIWorldHUD* HUD = Cast<AAIWorldHUD>(PC->GetHUD()))
		{
			HUD->ShowNotification(FString::Printf(TEXT("【受创】遭到敌意近战打击，损失 %.1f 点生命值！"), DamageAmount), FLinearColor(1.0f, 0.25f, 0.25f));
		}
	}

	if (SpecialStats && SpecialStats->IsDead())
	{
		UE_LOG(LogAIWorld, Warning, TEXT("[Player] Player died from combat damage!"));
		if (AvatarMesh)
		{
			AvatarMesh->SetRelativeLocation(FVector(0.f, 0.f, -75.f));
			AvatarMesh->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
		}
		GetCharacterMovement()->DisableMovement();
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (AAIWorldHUD* HUD = Cast<AAIWorldHUD>(PC->GetHUD()))
			{
				HUD->ShowNotification(TEXT("【阵亡】生命值已耗尽！请按 [F9] 快速读取存档。"), FLinearColor(1.0f, 0.15f, 0.15f));
			}
		}
	}
}

void AAIWorldCharacter::QuickSaveGame()
{
	UWorld* World = GetWorld();
	if (!World) return;

	AAIWorldGameModeBase* GM = World->GetAuthGameMode<AAIWorldGameModeBase>();
	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		UE_LOG(LogAIWorld, Warning, TEXT("[QuickSave] WorldSimulation not ready"));
		return;
	}

	// Record Player location & rotation in ActorDeltas
	FActorDeltaRecord PlayerRecord;
	PlayerRecord.ActorPersistentID = FName(TEXT("Player_Pawn"));
	PlayerRecord.bPositionModified = true;
	PlayerRecord.ModifiedLocation = GetActorLocation();
	PlayerRecord.ModifiedRotation = GetActorRotation();

	int32 FoundIdx = GM->WorldState->ActorDeltas.IndexOfByPredicate([](const FActorDeltaRecord& R) {
		return R.ActorPersistentID == FName(TEXT("Player_Pawn"));
	});
	if (FoundIdx != INDEX_NONE)
	{
		GM->WorldState->ActorDeltas[FoundIdx] = PlayerRecord;
	}
	else
	{
		GM->WorldState->ActorDeltas.Add(PlayerRecord);
	}

	FString DeltaJson;
	if (GM->WorldSimulation->ExportDeltaSave(DeltaJson))
	{
		FString SaveDir = FPaths::ProjectSavedDir() / TEXT("SaveGames");
		IFileManager::Get().MakeDirectory(*SaveDir, true);
		FString SaveFilePath = SaveDir / TEXT("QuickSave.json");

		if (FFileHelper::SaveStringToFile(DeltaJson, *SaveFilePath))
		{
			UE_LOG(LogAIWorld, Display, TEXT("[QuickSave] Successfully saved game delta to %s"), *SaveFilePath);
			if (APlayerController* PC = Cast<APlayerController>(GetController()))
			{
				if (AAIWorldHUD* HUD = Cast<AAIWorldHUD>(PC->GetHUD()))
				{
					HUD->ShowNotification(TEXT("【系统存档】游戏进度与世界状态已成功保存至本地文件！"), FLinearColor(0.2f, 1.0f, 0.45f));
				}
			}
		}
	}
}

void AAIWorldCharacter::QuickLoadGame()
{
	UWorld* World = GetWorld();
	if (!World) return;

	AAIWorldGameModeBase* GM = World->GetAuthGameMode<AAIWorldGameModeBase>();
	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		UE_LOG(LogAIWorld, Warning, TEXT("[QuickLoad] WorldSimulation not ready"));
		return;
	}

	FString SaveFilePath = FPaths::ProjectSavedDir() / TEXT("SaveGames/QuickSave.json");
	if (!FPaths::FileExists(SaveFilePath))
	{
		UE_LOG(LogAIWorld, Warning, TEXT("[QuickLoad] QuickSave file not found at %s"), *SaveFilePath);
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (AAIWorldHUD* HUD = Cast<AAIWorldHUD>(PC->GetHUD()))
			{
				HUD->ShowNotification(TEXT("【系统读取】未找到快速存档文件！请先在暂停菜单中保存"), FLinearColor(1.0f, 0.35f, 0.35f));
			}
		}
		return;
	}

	FString DeltaJson;
	if (FFileHelper::LoadFileToString(DeltaJson, *SaveFilePath))
	{
		if (GM->WorldSimulation->ImportDeltaSave(DeltaJson))
		{
			// Restore player location if present
			const FActorDeltaRecord* PlayerRec = GM->WorldState->ActorDeltas.FindByPredicate([](const FActorDeltaRecord& R) {
				return R.ActorPersistentID == FName(TEXT("Player_Pawn"));
			});
			if (PlayerRec && PlayerRec->bPositionModified)
			{
				SetActorLocationAndRotation(PlayerRec->ModifiedLocation, PlayerRec->ModifiedRotation, false, nullptr, ETeleportType::ResetPhysics);
			}

			// Restore player alive status and visual mesh if reviving
			if (SpecialStats)
			{
				SpecialStats->CurrentHealth = FMath::Max(SpecialStats->CurrentHealth, 50.0f);
			}
			if (AvatarMesh)
			{
				AvatarMesh->SetRelativeLocation(FVector(0.f, 0.f, 0.f));
				AvatarMesh->SetRelativeRotation(FRotator(0.f, 0.f, 0.f));
				if (UMaterialInstanceDynamic* DynMat = Cast<UMaterialInstanceDynamic>(AvatarMesh->GetMaterial(0)))
				{
					DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.5f, 0.85f));
				}
			}
			GetCharacterMovement()->SetMovementMode(MOVE_Walking);

			// Restore inventory & constraints
			if (SpecialStats)
			{
				const FItemStackContainer* PlayerInv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory")));
				if (PlayerInv)
				{
					SpecialStats->RecalculateCarryWeight(PlayerInv->Stacks);
				}
				else
				{
					SpecialStats->RecalculateCarryWeight(TArray<FItemStack>());
				}
				UpdateMovementConstraints();
			}

			// Synchronize ground items
			TArray<FItemStack> GroundStacks;
			if (const FItemStackContainer* GroundCont = GM->WorldState->Containers.Find(FName(TEXT("Ground"))))
			{
				GroundStacks = GroundCont->Stacks;
			}

			for (TActorIterator<AAIWorldItemActor> It(World); It; ++It)
			{
				AAIWorldItemActor* ItemActor = *It;
				if (ItemActor)
				{
					bool bStillOnGround = GroundStacks.ContainsByPredicate([ItemActor](const FItemStack& S) {
						return S.ItemID == ItemActor->ItemUniqueId && S.Count > 0;
					});
					ItemActor->SetActorHiddenInGame(!bStillOnGround);
					ItemActor->SetActorEnableCollision(bStillOnGround);
				}
			}

			// Synchronize NPC alive/dead states
			for (TActorIterator<AAIWorldNPCCharacter> It(World); It; ++It)
			{
				AAIWorldNPCCharacter* NPC = *It;
				if (NPC)
				{
					const bool bShouldBeDead = GM->WorldState->DeadEntities.Contains(NPC->NPCID);
					if (bShouldBeDead && !NPC->IsDead())
					{
						NPC->Die();
					}
					else if (!bShouldBeDead && NPC->IsDead())
					{
						NPC->Revive();
					}
				}
			}

			UE_LOG(LogAIWorld, Display, TEXT("[QuickLoad] Successfully loaded delta state from %s"), *SaveFilePath);
			if (APlayerController* PC = Cast<APlayerController>(GetController()))
			{
				if (AAIWorldHUD* HUD = Cast<AAIWorldHUD>(PC->GetHUD()))
				{
					HUD->ShowNotification(TEXT("【系统读取】世界状态、NPC生死与角色位置已完整恢复"), FLinearColor(1.0f, 0.85f, 0.2f));
				}
			}
		}
	}
}
