// Copyright AIWorld Project. All Rights Reserved.

#include "AIWorldCharacter.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "AIWorldInteractionComponent.h"
#include "AIWorldItemActor.h"
#include "AIWorldLog.h"

AAIWorldCharacter::AAIWorldCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.2f;

	// Over-the-shoulder third-person camera boom
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 350.0f;
	CameraBoom->SocketOffset = FVector(0.0f, 45.0f, 65.0f);
	CameraBoom->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Interaction Component
	InteractionComponent = CreateDefaultSubobject<UAIWorldInteractionComponent>(TEXT("InteractionComponent"));

	// Visible Avatar Mesh
	AvatarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AvatarMesh"));
	AvatarMesh->SetupAttachment(RootComponent);
	AvatarMesh->SetRelativeLocation(FVector(0.f, 0.f, -90.f));
	AvatarMesh->SetWorldScale3D(FVector(0.6f, 0.6f, 1.8f));
	AvatarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderFinder.Succeeded())
	{
		AvatarMesh->SetStaticMesh(CylinderFinder.Object);
	}
}

void AAIWorldCharacter::BeginPlay()
{
	Super::BeginPlay();
}

void AAIWorldCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (!PlayerInputComponent)
	{
		return;
	}

	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AAIWorldCharacter::MoveForward);
	PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AAIWorldCharacter::MoveRight);
	PlayerInputComponent->BindAxis(TEXT("Turn"), this, &AAIWorldCharacter::Turn);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &AAIWorldCharacter::LookUp);

	// Action Mappings
	PlayerInputComponent->BindAction(TEXT("Interact"), IE_Pressed, this, &AAIWorldCharacter::OnInteract);
	PlayerInputComponent->BindAction(TEXT("DropItem"), IE_Pressed, this, &AAIWorldCharacter::OnDropItem);

	// Direct Key fallback bindings to guarantee 100% responsiveness
	PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &AAIWorldCharacter::OnInteract);
	PlayerInputComponent->BindKey(EKeys::R, IE_Pressed, this, &AAIWorldCharacter::OnDropItem);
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
	if (InteractionComponent)
	{
		bool bSuccess = InteractionComponent->TryInteract();
		UE_LOG(LogAIWorld, Log, TEXT("[Player] Key [E] pressed -> Interaction result: %s"), bSuccess ? TEXT("SUCCESS") : TEXT("NONE"));
	}
}

void AAIWorldCharacter::OnDropItem()
{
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

	AAIWorldItemActor* Item = World->SpawnActor<AAIWorldItemActor>(AAIWorldItemActor::StaticClass(), SpawnLoc, GetActorRotation(), SpawnParams);
	if (Item)
	{
		Item->ItemUniqueId = FName(TEXT("Item_Woodcutter_Axe"));
		Item->DisplayName = FText::FromString(TEXT("木工伐木斧 (Woodcutter's Axe)"));
		Item->DropFrom(SpawnLoc, LaunchVel);
		UE_LOG(LogAIWorld, Log, TEXT("[Gameplay] Player dropped test item %s with launch velocity."), *Item->ItemUniqueId.ToString());
	}
}
