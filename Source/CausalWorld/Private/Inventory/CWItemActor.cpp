// Copyright CausalWorld Project. All Rights Reserved.

#include "Inventory/CWItemActor.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "Core/CWLog.h"

ACWItemActor::ACWItemActor()
{
	PrimaryActorTick.bCanEverTick = true;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	RootComponent = MeshComponent;

	// 加载引擎内置原型网格体
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMeshFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMeshFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMeshFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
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

	SubMeshComponent1 = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SubMeshComponent1"));
	SubMeshComponent1->SetupAttachment(RootComponent);
	SubMeshComponent1->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	SubMeshComponent2 = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SubMeshComponent2"));
	SubMeshComponent2->SetupAttachment(RootComponent);
	SubMeshComponent2->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	SubMeshComponent3 = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SubMeshComponent3"));
	SubMeshComponent3->SetupAttachment(RootComponent);
	SubMeshComponent3->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	bIsAsleep = true;
	bSimulatingPhysics = false;
	DisplayName = FText::GetEmpty();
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

static UMaterialInstanceDynamic* CreateItemMaterial(UObject* Outer, const FLinearColor& Color, float Roughness = 0.5f, float Metallic = 0.0f)
{
	UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!BaseMat)
	{
		BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Environments/Materials/M_FlatCol.M_FlatCol"));
	}
	if (!BaseMat)
	{
		BaseMat = UMaterial::GetDefaultMaterial(MD_Surface);
	}
	if (!BaseMat)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* DynMat = UMaterialInstanceDynamic::Create(BaseMat, Outer);
	if (DynMat)
	{
		DynMat->SetVectorParameterValue(FName(TEXT("Color")), Color);
		DynMat->SetVectorParameterValue(FName(TEXT("BaseColor")), Color);
		DynMat->SetScalarParameterValue(FName(TEXT("Roughness")), Roughness);
		DynMat->SetScalarParameterValue(FName(TEXT("Metallic")), Metallic);
	}
	return DynMat;
}

void ACWItemActor::ApplyStyle()
{
	if (!MeshComponent)
	{
		return;
	}
	bHasAppliedStyle = true;

	UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* CylinderMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	const FString ItemIdStr = ItemUniqueId.ToString();

	if (ItemIdStr.Contains(TEXT("Candlestick")))
	{
		// 1. 领主纯银烛台：圆形底盘 + 细长烛台杆 + 白蜡烛 + 烛光火焰
		if (CylinderMesh) MeshComponent->SetStaticMesh(CylinderMesh);
		MeshComponent->SetWorldScale3D(FVector(0.20f, 0.20f, 0.05f));
		MeshComponent->SetMaterial(0, CreateItemMaterial(this, FLinearColor(0.88f, 0.90f, 0.95f), 0.18f, 0.95f));

		if (SubMeshComponent1)
		{
			if (CylinderMesh) SubMeshComponent1->SetStaticMesh(CylinderMesh);
			SubMeshComponent1->SetVisibility(true);
			SubMeshComponent1->SetRelativeLocation(FVector(0.f, 0.f, 12.f));
			SubMeshComponent1->SetRelativeScale3D(FVector(0.06f, 0.06f, 0.22f));
			SubMeshComponent1->SetMaterial(0, CreateItemMaterial(this, FLinearColor(0.88f, 0.90f, 0.95f), 0.18f, 0.95f));
		}
		if (SubMeshComponent2)
		{
			if (CylinderMesh) SubMeshComponent2->SetStaticMesh(CylinderMesh);
			SubMeshComponent2->SetVisibility(true);
			SubMeshComponent2->SetRelativeLocation(FVector(0.f, 0.f, 26.f));
			SubMeshComponent2->SetRelativeScale3D(FVector(0.05f, 0.05f, 0.10f));
			SubMeshComponent2->SetMaterial(0, CreateItemMaterial(this, FLinearColor(0.96f, 0.95f, 0.90f), 0.9f, 0.0f));
		}
		if (SubMeshComponent3)
		{
			if (SphereMesh) SubMeshComponent3->SetStaticMesh(SphereMesh);
			SubMeshComponent3->SetVisibility(true);
			SubMeshComponent3->SetRelativeLocation(FVector(0.f, 0.f, 33.f));
			SubMeshComponent3->SetRelativeScale3D(FVector(0.04f, 0.04f, 0.06f));
			SubMeshComponent3->SetMaterial(0, CreateItemMaterial(this, FLinearColor(1.0f, 0.65f, 0.15f), 0.1f, 0.0f));
		}
	}
	else if (ItemIdStr.Contains(TEXT("Dagger")))
	{
		// 2. 青铜短剑：青铜剑刃 + 护手 + 皮革柄 + 剑首
		if (CubeMesh) MeshComponent->SetStaticMesh(CubeMesh);
		MeshComponent->SetWorldScale3D(FVector(0.04f, 0.10f, 0.26f));
		MeshComponent->SetMaterial(0, CreateItemMaterial(this, FLinearColor(0.70f, 0.48f, 0.22f), 0.3f, 0.9f));

		if (SubMeshComponent1)
		{
			if (CubeMesh) SubMeshComponent1->SetStaticMesh(CubeMesh);
			SubMeshComponent1->SetVisibility(true);
			SubMeshComponent1->SetRelativeLocation(FVector(0.f, 0.f, 0.f));
			SubMeshComponent1->SetRelativeScale3D(FVector(0.06f, 0.22f, 0.05f));
			SubMeshComponent1->SetMaterial(0, CreateItemMaterial(this, FLinearColor(0.80f, 0.65f, 0.25f), 0.25f, 0.95f));
		}
		if (SubMeshComponent2)
		{
			if (CylinderMesh) SubMeshComponent2->SetStaticMesh(CylinderMesh);
			SubMeshComponent2->SetVisibility(true);
			SubMeshComponent2->SetRelativeLocation(FVector(0.f, 0.f, -8.f));
			SubMeshComponent2->SetRelativeScale3D(FVector(0.05f, 0.05f, 0.14f));
			SubMeshComponent2->SetMaterial(0, CreateItemMaterial(this, FLinearColor(0.20f, 0.12f, 0.08f), 0.8f, 0.0f));
		}
		if (SubMeshComponent3)
		{
			if (SphereMesh) SubMeshComponent3->SetStaticMesh(SphereMesh);
			SubMeshComponent3->SetVisibility(true);
			SubMeshComponent3->SetRelativeLocation(FVector(0.f, 0.f, -16.f));
			SubMeshComponent3->SetRelativeScale3D(FVector(0.07f, 0.07f, 0.07f));
			SubMeshComponent3->SetMaterial(0, CreateItemMaterial(this, FLinearColor(0.80f, 0.65f, 0.25f), 0.25f, 0.95f));
		}
	}
	else if (ItemIdStr.Contains(TEXT("Axe")))
	{
		// 3. 伐木斧：长木柄 + 铁斧头 + 锋刃
		if (CylinderMesh) MeshComponent->SetStaticMesh(CylinderMesh);
		MeshComponent->SetWorldScale3D(FVector(0.05f, 0.05f, 0.50f));
		MeshComponent->SetMaterial(0, CreateItemMaterial(this, FLinearColor(0.35f, 0.22f, 0.12f), 0.75f, 0.0f));

		if (SubMeshComponent1)
		{
			if (CubeMesh) SubMeshComponent1->SetStaticMesh(CubeMesh);
			SubMeshComponent1->SetVisibility(true);
			SubMeshComponent1->SetRelativeLocation(FVector(8.f, 0.f, 20.f));
			SubMeshComponent1->SetRelativeScale3D(FVector(0.18f, 0.06f, 0.18f));
			SubMeshComponent1->SetMaterial(0, CreateItemMaterial(this, FLinearColor(0.28f, 0.28f, 0.30f), 0.35f, 0.85f));
		}
		if (SubMeshComponent2)
		{
			if (CubeMesh) SubMeshComponent2->SetStaticMesh(CubeMesh);
			SubMeshComponent2->SetVisibility(true);
			SubMeshComponent2->SetRelativeLocation(FVector(16.f, 0.f, 20.f));
			SubMeshComponent2->SetRelativeScale3D(FVector(0.04f, 0.03f, 0.22f));
			SubMeshComponent2->SetMaterial(0, CreateItemMaterial(this, FLinearColor(0.75f, 0.75f, 0.78f), 0.2f, 0.95f));
		}
		if (SubMeshComponent3) SubMeshComponent3->SetVisibility(false);
	}
	else if (ItemIdStr.Contains(TEXT("Permit")) || ItemIdStr.Contains(TEXT("Contract")) || ItemIdStr.Contains(TEXT("Ledger")))
	{
		// 4. 文书/公堂手谕：泛黄卷轴 + 火漆印封
		if (CylinderMesh) MeshComponent->SetStaticMesh(CylinderMesh);
		MeshComponent->SetWorldScale3D(FVector(0.08f, 0.08f, 0.30f));
		MeshComponent->SetMaterial(0, CreateItemMaterial(this, FLinearColor(0.92f, 0.88f, 0.76f), 0.9f, 0.0f));

		if (SubMeshComponent1)
		{
			if (CylinderMesh) SubMeshComponent1->SetStaticMesh(CylinderMesh);
			SubMeshComponent1->SetVisibility(true);
			SubMeshComponent1->SetRelativeLocation(FVector::ZeroVector);
			SubMeshComponent1->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));
			SubMeshComponent1->SetWorldScale3D(FVector(0.09f, 0.09f, 0.06f));
			SubMeshComponent1->SetMaterial(0, CreateItemMaterial(this, FLinearColor(0.85f, 0.12f, 0.12f), 0.3f, 0.0f));
		}
		if (SubMeshComponent2) SubMeshComponent2->SetVisibility(false);
		if (SubMeshComponent3) SubMeshComponent3->SetVisibility(false);
	}
	else
	{
		// 默认通用物品外观 (标准原型立方体)
		if (CubeMesh) MeshComponent->SetStaticMesh(CubeMesh);
		MeshComponent->SetWorldScale3D(FVector(0.35f, 0.35f, 0.35f));

		FLinearColor Color = bIsStolen ? FLinearColor(0.95f, 0.15f, 0.15f) : FLinearColor(0.2f, 0.75f, 1.0f);
		MeshComponent->SetMaterial(0, CreateItemMaterial(this, Color, 0.5f, 0.1f));
		if (SubMeshComponent1) SubMeshComponent1->SetVisibility(false);
		if (SubMeshComponent2) SubMeshComponent2->SetVisibility(false);
		if (SubMeshComponent3) SubMeshComponent3->SetVisibility(false);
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
