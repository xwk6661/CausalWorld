// Copyright AIWorld Project. All Rights Reserved.

#include "AIWorldItemActor.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "AIWorldLog.h"

AAIWorldItemActor::AAIWorldItemActor()
{
	PrimaryActorTick.bCanEverTick = true;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	RootComponent = MeshComponent;

	// Load default prototype cube
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMeshFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMeshFinder.Succeeded())
	{
		MeshComponent->SetStaticMesh(CubeMeshFinder.Object);
	}

	MeshComponent->SetWorldScale3D(FVector(0.35f, 0.35f, 0.35f));
	MeshComponent->SetCollisionObjectType(ECC_WorldDynamic);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MeshComponent->SetCollisionResponseToAllChannels(ECR_Block);
	MeshComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	MeshComponent->SetNotifyRigidBodyCollision(true);
	MeshComponent->SetSimulatePhysics(false);

	bIsAsleep = true;
	bSimulatingPhysics = false;
	DisplayName = FText::FromString(TEXT("伐木斧 (Woodcutter's Axe)"));
}

void AAIWorldItemActor::BeginPlay()
{
	Super::BeginPlay();

	MeshComponent->OnComponentHit.AddDynamic(this, &AAIWorldItemActor::OnComponentHit);
	ApplyStyle();

	if (bSimulatingPhysics)
	{
		WakePhysicalItem();
	}
	else
	{
		PutPhysicalItemToSleep();
	}
}

void AAIWorldItemActor::ApplyStyle()
{
	if (bHasAppliedStyle || !MeshComponent)
	{
		return;
	}
	bHasAppliedStyle = true;

	UMaterialInterface* BaseMat = MeshComponent->GetMaterial(0);
	if (BaseMat)
	{
		UMaterialInstanceDynamic* DynMat = UMaterialInstanceDynamic::Create(BaseMat, this);
		if (DynMat)
		{
			FLinearColor Color = bIsStolen ? FLinearColor(0.85f, 0.15f, 0.15f) : FLinearColor(0.2f, 0.7f, 0.9f);
			DynMat->SetVectorParameterValue(FName(TEXT("BaseColor")), Color);
			DynMat->SetVectorParameterValue(FName(TEXT("Color")), Color);
			MeshComponent->SetMaterial(0, DynMat);
		}
	}
}

void AAIWorldItemActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bSimulatingPhysics && !bIsAsleep)
	{
		const float CurrentSpeed = MeshComponent ? MeshComponent->GetComponentVelocity().Size() : 0.0f;
		if (CurrentSpeed < 15.0f)
		{
			RestAccumulatedTime += DeltaSeconds;
			if (RestAccumulatedTime >= SleepDelaySeconds)
			{
				PutPhysicalItemToSleep();
			}
		}
		else
		{
			RestAccumulatedTime = 0.0f;
		}
	}
}

void AAIWorldItemActor::OnComponentHit(
	UPrimitiveComponent* HitComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	FVector NormalImpulse,
	const FHitResult& Hit)
{
	if (bSimulatingPhysics && !bIsAsleep)
	{
		const float Speed = MeshComponent ? MeshComponent->GetComponentVelocity().Size() : 0.0f;
		if (Speed < 30.0f)
		{
			if (GetWorld() && !GetWorldTimerManager().IsTimerActive(SleepTimerHandle))
			{
				GetWorldTimerManager().SetTimer(SleepTimerHandle, this, &AAIWorldItemActor::PutPhysicalItemToSleep, SleepDelaySeconds, false);
			}
		}
	}
}

void AAIWorldItemActor::DropFrom(const FVector& SpawnLocation, const FVector& InitialVelocity)
{
	SetActorLocation(SpawnLocation, false, nullptr, ETeleportType::TeleportPhysics);
	WakePhysicalItem();

	if (MeshComponent)
	{
		MeshComponent->SetPhysicsLinearVelocity(InitialVelocity);
		MeshComponent->SetPhysicsAngularVelocityInDegrees(FVector(
			FMath::RandRange(-60.f, 60.f),
			FMath::RandRange(-60.f, 60.f),
			FMath::RandRange(-60.f, 60.f)));
	}
}

void AAIWorldItemActor::PutPhysicalItemToSleep()
{
	if (bIsAsleep)
	{
		return;
	}

	bIsAsleep = true;
	bSimulatingPhysics = false;
	RestAccumulatedTime = 0.0f;

	if (GetWorld() && GetWorldTimerManager().IsTimerActive(SleepTimerHandle))
	{
		GetWorldTimerManager().ClearTimer(SleepTimerHandle);
	}

	if (MeshComponent)
	{
		MeshComponent->PutRigidBodyToSleep();
		MeshComponent->SetSimulatePhysics(false);
		MeshComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	}

	UE_LOG(LogAIWorld, Verbose, TEXT("[AIWorldItemActor] Item %s put to sleep safely (0.6s rest window)."), *GetName());
}

void AAIWorldItemActor::WakePhysicalItem()
{
	bIsAsleep = false;
	bSimulatingPhysics = true;
	RestAccumulatedTime = 0.0f;

	if (GetWorld() && GetWorldTimerManager().IsTimerActive(SleepTimerHandle))
	{
		GetWorldTimerManager().ClearTimer(SleepTimerHandle);
	}

	if (MeshComponent)
	{
		MeshComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		MeshComponent->SetSimulatePhysics(true);
		MeshComponent->WakeRigidBody();
	}

	UE_LOG(LogAIWorld, Verbose, TEXT("[AIWorldItemActor] Item %s awakened into Chaos physics simulation."), *GetName());
}
