// Copyright AIWorld Project. All Rights Reserved.

#include "AIWorldNPCCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SpecialStatsComponent.h"
#include "SmartObjectComponent.h"

AAIWorldNPCCharacter::AAIWorldNPCCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);
	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));

	AvatarMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AvatarMesh"));
	AvatarMesh->SetupAttachment(RootComponent);
	AvatarMesh->SetRelativeLocation(FVector(0.f, 0.f, -90.f));
	AvatarMesh->SetRelativeScale3D(FVector(0.85f, 0.85f, 1.8f));
	AvatarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(
		TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderFinder.Succeeded())
	{
		AvatarMesh->SetStaticMesh(CylinderFinder.Object);
	}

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

	SmartObject = CreateDefaultSubobject<USmartObjectComponent>(TEXT("SmartObject"));
	SmartObject->SmartObjectID = FName(TEXT("SmartObject_Guard_Greg"));
	SmartObject->SupportedActionTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("SmartObject.Talk.Routine")), false));
	SmartObject->SupportedActionTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("SmartObject.Guard.Bribe")), false));

	DisplayName = FText::FromString(TEXT("北门哨卡守卫·格雷格"));
	BaseNegotiationDifficulty = 60;
}

void AAIWorldNPCCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Guard color: Deep navy / steel blue
	if (AvatarMesh)
	{
		UMaterialInstanceDynamic* DynMat = AvatarMesh->CreateAndSetMaterialInstanceDynamic(0);
		if (DynMat)
		{
			DynMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.12f, 0.28f, 0.65f));
		}
	}
}

FVector AAIWorldNPCCharacter::GetOverheadPromptLocation() const
{
	return GetActorLocation() + FVector(0.f, 0.f, 110.f);
}
