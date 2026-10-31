// Copyright AIWorld Project. All Rights Reserved.

#include "AIWorldCharacter.h"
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
}

void AAIWorldCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AAIWorldCharacter::MoveForward);
	PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AAIWorldCharacter::MoveRight);
	PlayerInputComponent->BindAxis(TEXT("Turn"), this, &AAIWorldCharacter::Turn);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &AAIWorldCharacter::LookUp);

	PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &AAIWorldCharacter::OnInteract).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::R, IE_Pressed, this, &AAIWorldCharacter::OnDropItem);
	PlayerInputComponent->BindKey(EKeys::I, IE_Pressed, this, &AAIWorldCharacter::OnToggleInventory).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &AAIWorldCharacter::OnToggleInventory).bExecuteWhenPaused = true;

	PlayerInputComponent->BindKey(EKeys::One, IE_Pressed, this, &AAIWorldCharacter::OnKeyOne).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AAIWorldCharacter::OnKeyTwo).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &AAIWorldCharacter::OnKeyThree).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::Four, IE_Pressed, this, &AAIWorldCharacter::OnKeyFour).bExecuteWhenPaused = true;
	PlayerInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AAIWorldCharacter::OnKeyEscape).bExecuteWhenPaused = true;

	PlayerInputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AAIWorldCharacter::OnLeftClick).bExecuteWhenPaused = true;
}

void AAIWorldCharacter::MoveForward(float Value)
{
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
	AddControllerYawInput(Value);
}

void AAIWorldCharacter::LookUp(float Value)
{
	AddControllerPitchInput(Value);
}

void AAIWorldCharacter::OnInteract()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	AAIWorldHUD* AIHUD = PC ? Cast<AAIWorldHUD>(PC->GetHUD()) : nullptr;

	if (AIHUD && AIHUD->IsDialogueOpen())
	{
		AIHUD->CloseDialogue();
		UE_LOG(LogAIWorld, Log, TEXT("[Player] Key [E] closed dialogue modal."));
		return;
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
		if (AIHUD->IsDialogueOpen())
		{
			AIHUD->CloseDialogue();
			UE_LOG(LogAIWorld, Log, TEXT("[Player] Key [Escape] closed dialogue modal."));
		}
		else if (AIHUD->IsInventoryOpen())
		{
			AIHUD->CloseInventory();
			UE_LOG(LogAIWorld, Log, TEXT("[Player] Key [Escape] closed inventory modal."));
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
	if (AIHUD && (AIHUD->IsDialogueOpen() || AIHUD->IsInventoryOpen()))
	{
		AIHUD->HandleMouseClick();
	}
}

void AAIWorldCharacter::OnDropItem()
{
	UWorld* World = GetWorld();
	AAIWorldGameModeBase* GM = World ? World->GetAuthGameMode<AAIWorldGameModeBase>() : nullptr;
	if (GM && GM->WorldState)
	{
		if (FItemStackContainer* Inv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
		{
			if (Inv->Stacks.Num() > 0)
			{
				APlayerController* PC = Cast<APlayerController>(GetController());
				AAIWorldHUD* AIHUD = PC ? Cast<AAIWorldHUD>(PC->GetHUD()) : nullptr;
				if (AIHUD)
				{
					AIHUD->DropInventoryItem(0);
					return;
				}
			}
		}
	}

	DropTestItem();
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
