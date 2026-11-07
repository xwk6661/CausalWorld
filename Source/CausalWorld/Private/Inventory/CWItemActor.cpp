// Copyright CausalWorld Project. All Rights Reserved.

#include "Inventory/CWItemActor.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "Framework/CWLog.h"

ACWItemActor::ACWItemActor()
{
	PrimaryActorTick.bCanEverTick = true;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	RootComponent = MeshComponent;

	// 加载引擎内置原型立方体静态网格体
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
	MeshComponent->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	MeshComponent->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
	MeshComponent->SetNotifyRigidBodyCollision(true);
	MeshComponent->SetSimulatePhysics(false);

	bIsAsleep = true;
	bSimulatingPhysics = false;
	DisplayName = FText::FromString(TEXT("木工伐木斧"));
}

void ACWItemActor::BeginPlay()
{
	Super::BeginPlay();

	// 容灾检查：若静态网格体缺失则动态加载兜底资产
	if (MeshComponent && !MeshComponent->GetStaticMesh())
	{
		UStaticMesh* FallbackMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (FallbackMesh)
		{
			MeshComponent->SetStaticMesh(FallbackMesh);
		}
	}

	// 确保碰撞通道处于就绪状态
	if (MeshComponent)
	{
		MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		MeshComponent->SetCollisionObjectType(ECC_WorldDynamic);
		MeshComponent->SetCollisionResponseToAllChannels(ECR_Block);
		// 休眠状态下对 Pawn 设为 Overlap，避免阻挡绊脚
		MeshComponent->SetCollisionResponseToChannel(ECC_Pawn, bIsAsleep ? ECR_Overlap : ECR_Block);
		MeshComponent->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		MeshComponent->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
		MeshComponent->OnComponentHit.AddDynamic(this, &ACWItemActor::OnComponentHit);
	}

	// 显示名称兜底
	if (DisplayName.IsEmpty())
	{
		FString CleanName = ItemUniqueId.ToString();
		CleanName.RemoveFromStart(TEXT("Item_"));
		CleanName.RemoveFromStart(TEXT("item_"));
		DisplayName = FText::FromString(CleanName);
	}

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

void ACWItemActor::ApplyStyle()
{
	if (bHasAppliedStyle || !MeshComponent)
	{
		return;
	}
	bHasAppliedStyle = true;

	UMaterialInterface* BaseMat = MeshComponent->GetMaterial(0);
	if (!BaseMat)
	{
		BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}

	if (BaseMat)
	{
		UMaterialInstanceDynamic* DynMat = UMaterialInstanceDynamic::Create(BaseMat, this);
		if (DynMat)
		{
			// 红标赃物呈现刺目红色，合规道具呈现科技青蓝色
			FLinearColor Color = bIsStolen ? FLinearColor(0.95f, 0.15f, 0.15f) : FLinearColor(0.2f, 0.75f, 1.0f);
			DynMat->SetVectorParameterValue(FName(TEXT("BaseColor")), Color);
			DynMat->SetVectorParameterValue(FName(TEXT("Color")), Color);
			MeshComponent->SetMaterial(0, DynMat);
		}
	}
}

void ACWItemActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 物理模拟激活状态下，检测速度是否已低于静止阈值 (15 cm/s)
	if (bSimulatingPhysics && !bIsAsleep)
	{
		const float CurrentSpeed = MeshComponent ? MeshComponent->GetComponentVelocity().Size() : 0.0f;
		if (CurrentSpeed < 15.0f)
		{
			RestAccumulatedTime += DeltaSeconds;
			// 连续静止超过 0.6 秒，触发休眠，关闭物理模拟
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

void ACWItemActor::OnComponentHit(
	UPrimitiveComponent* HitComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	FVector NormalImpulse,
	const FHitResult& Hit)
{
	// 撞击发生时若速度较低，启动 0.6 秒着陆休眠定时器
	if (bSimulatingPhysics && !bIsAsleep)
	{
		const float Speed = MeshComponent ? MeshComponent->GetComponentVelocity().Size() : 0.0f;
		if (Speed < 30.0f)
		{
			if (GetWorld() && !GetWorldTimerManager().IsTimerActive(SleepTimerHandle))
			{
				GetWorldTimerManager().SetTimer(SleepTimerHandle, this, &ACWItemActor::PutPhysicalItemToSleep, SleepDelaySeconds, false);
			}
		}
	}
}

void ACWItemActor::DropFrom(const FVector& SpawnLocation, const FVector& InitialVelocity)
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

void ACWItemActor::PutPhysicalItemToSleep()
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
		// 切入 Chaos 刚体休眠，彻底清零物理模拟 CPU 开销
		MeshComponent->PutRigidBodyToSleep();
		MeshComponent->SetSimulatePhysics(false);
		MeshComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	}

	UE_LOG(LogCW, Verbose, TEXT("[CWItemActor] 道具 %s 成功转入物理休眠 (0.6s 静止判定达成)."), *GetName());
}

void ACWItemActor::WakePhysicalItem()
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
		// 重新唤醒刚体物理模拟并阻挡 Pawn
		MeshComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		MeshComponent->SetSimulatePhysics(true);
		MeshComponent->WakeRigidBody();
	}

	UE_LOG(LogCW, Verbose, TEXT("[CWItemActor] 道具 %s 被唤醒进入 Chaos 刚体碰撞模拟."), *GetName());
}
