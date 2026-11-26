// Copyright CausalWorld Project. All Rights Reserved.

#include "Interaction/CWInteractableActor.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Character/CWCharacter.h"
#include "Character/CWNPCCharacter.h"
#include "SpecialStatsComponent.h"
#include "Simulation/WorldSimulation.h"
#include "Simulation/WorldState.h"
#include "Simulation/Quest/PreemptiveFactTracker.h"
#include "Interaction/InteractionFlowDispatcher.h"
#include "Core/CWGameModeBase.h"
#include "EngineUtils.h"
#include "Core/CWHUD.h"
#include "Core/CWLog.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

static UMaterialInstanceDynamic* CreateInteractableMaterial(UObject* Outer, const FLinearColor& Color, float Roughness = 0.6f, float Metallic = 0.0f)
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

ACWInteractableActor::ACWInteractableActor()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	MeshComponent->SetupAttachment(RootComponent);

	// 加载引擎原型网格体兜底
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CubeFinder.Succeeded())
	{
		MeshComponent->SetStaticMesh(CubeFinder.Object);
	}

	MeshComponent->SetCollisionObjectType(ECC_WorldDynamic);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MeshComponent->SetCollisionResponseToAllChannels(ECR_Block);
	MeshComponent->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	MeshComponent->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
	MeshComponent->SetSimulatePhysics(false);

	GateDoorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GateDoorMesh"));
	GateDoorMesh->SetupAttachment(RootComponent);
	GateDoorMesh->SetCollisionObjectType(ECC_WorldDynamic);
	GateDoorMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GateDoorMesh->SetCollisionResponseToAllChannels(ECR_Block);
	GateDoorMesh->SetVisibility(false);
	if (CubeFinder.Succeeded())
	{
		GateDoorMesh->SetStaticMesh(CubeFinder.Object);
	}

	VisualLidOrRoofMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualLidOrRoofMesh"));
	VisualLidOrRoofMesh->SetupAttachment(RootComponent);
	VisualLidOrRoofMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (CubeFinder.Succeeded())
	{
		VisualLidOrRoofMesh->SetStaticMesh(CubeFinder.Object);
	}

	VisualLeftPostOrPillar = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualLeftPostOrPillar"));
	VisualLeftPostOrPillar->SetupAttachment(RootComponent);
	VisualLeftPostOrPillar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (CylinderFinder.Succeeded())
	{
		VisualLeftPostOrPillar->SetStaticMesh(CylinderFinder.Object);
	}

	VisualRightPostOrPillar = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualRightPostOrPillar"));
	VisualRightPostOrPillar->SetupAttachment(RootComponent);
	VisualRightPostOrPillar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (CylinderFinder.Succeeded())
	{
		VisualRightPostOrPillar->SetStaticMesh(CylinderFinder.Object);
	}

	VisualTrimOrLock = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualTrimOrLock"));
	VisualTrimOrLock->SetupAttachment(RootComponent);
	VisualTrimOrLock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (CubeFinder.Succeeded())
	{
		VisualTrimOrLock->SetStaticMesh(CubeFinder.Object);
	}

	VisualDetailPlacard = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualDetailPlacard"));
	VisualDetailPlacard->SetupAttachment(RootComponent);
	VisualDetailPlacard->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (CubeFinder.Succeeded())
	{
		VisualDetailPlacard->SetStaticMesh(CubeFinder.Object);
	}

	DisplayName = FText::FromString(TEXT("交互实体"));
	InteractVerb = FText::FromString(TEXT("交互"));
	ContainedItemDisplayName = FText::FromString(TEXT("失窃的纯银烛台"));
	DocumentContent = FText::FromString(TEXT("【北门防卫军戒严通告】\n近日领主官邸遭窃，重要证物【纯银烛台】下落不明。\n全城实施一级宵禁，北门无手谕严禁出入！\n——守卫队长 格雷格"));
}

void ACWInteractableActor::ApplyVisualStyling()
{
	UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* CylinderMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	switch (InteractableType)
	{
	case ECWInteractableType::Chest:
		{
			// 1. 暗巷宝箱主体箱身 (深色老橡木)
			if (CubeMesh) MeshComponent->SetStaticMesh(CubeMesh);
			MeshComponent->SetVisibility(true);
			MeshComponent->SetRelativeLocation(FVector(0.f, 0.f, 25.f));
			MeshComponent->SetRelativeRotation(FRotator::ZeroRotator);
			MeshComponent->SetRelativeScale3D(FVector(0.70f, 1.05f, 0.50f));
			MeshComponent->SetMaterial(0, CreateInteractableMaterial(this, FLinearColor(0.22f, 0.12f, 0.06f), 0.7f, 0.0f));

			// 2. 宝箱圆弧顶盖 (温润胡桃木色)
			if (VisualLidOrRoofMesh)
			{
				if (CubeMesh) VisualLidOrRoofMesh->SetStaticMesh(CubeMesh);
				VisualLidOrRoofMesh->SetVisibility(true);
				VisualLidOrRoofMesh->SetRelativeLocation(FVector(0.f, 0.f, 52.f));
				VisualLidOrRoofMesh->SetRelativeRotation(FRotator::ZeroRotator);
				VisualLidOrRoofMesh->SetRelativeScale3D(FVector(0.74f, 1.10f, 0.14f));
				VisualLidOrRoofMesh->SetMaterial(0, CreateInteractableMaterial(this, FLinearColor(0.26f, 0.15f, 0.08f), 0.65f, 0.0f));
			}

			// 3. 宝箱左侧黄铜加固包边
			if (VisualLeftPostOrPillar)
			{
				if (CubeMesh) VisualLeftPostOrPillar->SetStaticMesh(CubeMesh);
				VisualLeftPostOrPillar->SetVisibility(true);
				VisualLeftPostOrPillar->SetRelativeLocation(FVector(0.f, -38.f, 25.f));
				VisualLeftPostOrPillar->SetRelativeRotation(FRotator::ZeroRotator);
				VisualLeftPostOrPillar->SetRelativeScale3D(FVector(0.72f, 0.08f, 0.52f));
				VisualLeftPostOrPillar->SetMaterial(0, CreateInteractableMaterial(this, FLinearColor(0.75f, 0.58f, 0.20f), 0.35f, 0.85f));
			}

			// 4. 宝箱右侧黄铜加固包边
			if (VisualRightPostOrPillar)
			{
				if (CubeMesh) VisualRightPostOrPillar->SetStaticMesh(CubeMesh);
				VisualRightPostOrPillar->SetVisibility(true);
				VisualRightPostOrPillar->SetRelativeLocation(FVector(0.f, 38.f, 25.f));
				VisualRightPostOrPillar->SetRelativeRotation(FRotator::ZeroRotator);
				VisualRightPostOrPillar->SetRelativeScale3D(FVector(0.72f, 0.08f, 0.52f));
				VisualRightPostOrPillar->SetMaterial(0, CreateInteractableMaterial(this, FLinearColor(0.75f, 0.58f, 0.20f), 0.35f, 0.85f));
			}

			// 5. 正面金黄色贵金属金属锁扣
			if (VisualTrimOrLock)
			{
				if (CubeMesh) VisualTrimOrLock->SetStaticMesh(CubeMesh);
				VisualTrimOrLock->SetVisibility(true);
				VisualTrimOrLock->SetRelativeLocation(FVector(37.f, 0.f, 32.f));
				VisualTrimOrLock->SetRelativeRotation(FRotator::ZeroRotator);
				VisualTrimOrLock->SetRelativeScale3D(FVector(0.08f, 0.18f, 0.24f));
				VisualTrimOrLock->SetMaterial(0, CreateInteractableMaterial(this, FLinearColor(0.92f, 0.76f, 0.20f), 0.25f, 0.95f));
			}

			if (GateDoorMesh) GateDoorMesh->SetVisibility(false);
			if (VisualDetailPlacard) VisualDetailPlacard->SetVisibility(false);
		}
		break;

	case ECWInteractableType::NoticeBoard:
		{
			// 1. 告示牌左侧深色老木立柱 (圆柱支架)
			if (VisualLeftPostOrPillar)
			{
				if (CylinderMesh) VisualLeftPostOrPillar->SetStaticMesh(CylinderMesh);
				VisualLeftPostOrPillar->SetVisibility(true);
				VisualLeftPostOrPillar->SetRelativeLocation(FVector(0.f, -80.f, 110.f));
				VisualLeftPostOrPillar->SetRelativeRotation(FRotator::ZeroRotator);
				VisualLeftPostOrPillar->SetRelativeScale3D(FVector(0.16f, 0.16f, 2.20f));
				VisualLeftPostOrPillar->SetMaterial(0, CreateInteractableMaterial(this, FLinearColor(0.24f, 0.15f, 0.08f), 0.8f, 0.0f));
			}

			// 2. 告示牌右侧深色老木立柱
			if (VisualRightPostOrPillar)
			{
				if (CylinderMesh) VisualRightPostOrPillar->SetStaticMesh(CylinderMesh);
				VisualRightPostOrPillar->SetVisibility(true);
				VisualRightPostOrPillar->SetRelativeLocation(FVector(0.f, 80.f, 110.f));
				VisualRightPostOrPillar->SetRelativeRotation(FRotator::ZeroRotator);
				VisualRightPostOrPillar->SetRelativeScale3D(FVector(0.16f, 0.16f, 2.20f));
				VisualRightPostOrPillar->SetMaterial(0, CreateInteractableMaterial(this, FLinearColor(0.24f, 0.15f, 0.08f), 0.8f, 0.0f));
			}

			// 3. 告示牌主展示横板 (松木底板)
			if (CubeMesh) MeshComponent->SetStaticMesh(CubeMesh);
			MeshComponent->SetVisibility(true);
			MeshComponent->SetRelativeLocation(FVector(0.f, 0.f, 145.f));
			MeshComponent->SetRelativeRotation(FRotator::ZeroRotator);
			MeshComponent->SetRelativeScale3D(FVector(0.10f, 1.70f, 1.15f));
			MeshComponent->SetMaterial(0, CreateInteractableMaterial(this, FLinearColor(0.38f, 0.26f, 0.15f), 0.7f, 0.0f));

			// 4. 告示牌顶部倾斜遮雨棚 (青石/深色木板瓦顶)
			if (VisualLidOrRoofMesh)
			{
				if (CubeMesh) VisualLidOrRoofMesh->SetStaticMesh(CubeMesh);
				VisualLidOrRoofMesh->SetVisibility(true);
				VisualLidOrRoofMesh->SetRelativeLocation(FVector(0.f, 0.f, 208.f));
				VisualLidOrRoofMesh->SetRelativeRotation(FRotator(18.f, 0.f, 0.f));
				VisualLidOrRoofMesh->SetRelativeScale3D(FVector(0.50f, 1.95f, 0.08f));
				VisualLidOrRoofMesh->SetMaterial(0, CreateInteractableMaterial(this, FLinearColor(0.18f, 0.14f, 0.12f), 0.85f, 0.0f));
			}

			// 5. 正面泛黄复古羊皮纸公文通告贴纸
			if (VisualTrimOrLock)
			{
				if (CubeMesh) VisualTrimOrLock->SetStaticMesh(CubeMesh);
				VisualTrimOrLock->SetVisibility(true);
				VisualTrimOrLock->SetRelativeLocation(FVector(7.f, 0.f, 145.f));
				VisualTrimOrLock->SetRelativeRotation(FRotator::ZeroRotator);
				VisualTrimOrLock->SetRelativeScale3D(FVector(0.02f, 1.15f, 0.85f));
				VisualTrimOrLock->SetMaterial(0, CreateInteractableMaterial(this, FLinearColor(0.92f, 0.88f, 0.76f), 0.95f, 0.0f));
			}

			// 6. 羊皮纸右下角官方鲜红火漆印章印记
			if (VisualDetailPlacard)
			{
				if (CylinderMesh) VisualDetailPlacard->SetStaticMesh(CylinderMesh);
				VisualDetailPlacard->SetVisibility(true);
				VisualDetailPlacard->SetRelativeLocation(FVector(9.f, 38.f, 118.f));
				VisualDetailPlacard->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
				VisualDetailPlacard->SetRelativeScale3D(FVector(0.12f, 0.12f, 0.03f));
				VisualDetailPlacard->SetMaterial(0, CreateInteractableMaterial(this, FLinearColor(0.85f, 0.12f, 0.12f), 0.35f, 0.0f));
			}

			if (GateDoorMesh) GateDoorMesh->SetVisibility(false);
		}
		break;

	case ECWInteractableType::Gate:
		{
			// 1. 北门要塞左侧重型石砌城楼立柱
			if (VisualLeftPostOrPillar)
			{
				if (CubeMesh) VisualLeftPostOrPillar->SetStaticMesh(CubeMesh);
				VisualLeftPostOrPillar->SetVisibility(true);
				VisualLeftPostOrPillar->SetRelativeLocation(FVector(0.f, -220.f, 210.f));
				VisualLeftPostOrPillar->SetRelativeRotation(FRotator::ZeroRotator);
				VisualLeftPostOrPillar->SetRelativeScale3D(FVector(0.90f, 0.90f, 4.20f));
				VisualLeftPostOrPillar->SetMaterial(0, CreateInteractableMaterial(this, FLinearColor(0.34f, 0.34f, 0.36f), 0.85f, 0.0f));
			}

			// 2. 北门要塞右侧重型石砌城楼立柱
			if (VisualRightPostOrPillar)
			{
				if (CubeMesh) VisualRightPostOrPillar->SetStaticMesh(CubeMesh);
				VisualRightPostOrPillar->SetVisibility(true);
				VisualRightPostOrPillar->SetRelativeLocation(FVector(0.f, 220.f, 210.f));
				VisualRightPostOrPillar->SetRelativeRotation(FRotator::ZeroRotator);
				VisualRightPostOrPillar->SetRelativeScale3D(FVector(0.90f, 0.90f, 4.20f));
				VisualRightPostOrPillar->SetMaterial(0, CreateInteractableMaterial(this, FLinearColor(0.34f, 0.34f, 0.36f), 0.85f, 0.0f));
			}

			// 3. 门洞上方石质拱梁门楣
			if (VisualLidOrRoofMesh)
			{
				if (CubeMesh) VisualLidOrRoofMesh->SetStaticMesh(CubeMesh);
				VisualLidOrRoofMesh->SetVisibility(true);
				VisualLidOrRoofMesh->SetRelativeLocation(FVector(0.f, 0.f, 435.f));
				VisualLidOrRoofMesh->SetRelativeRotation(FRotator::ZeroRotator);
				VisualLidOrRoofMesh->SetRelativeScale3D(FVector(1.10f, 4.80f, 0.70f));
				VisualLidOrRoofMesh->SetMaterial(0, CreateInteractableMaterial(this, FLinearColor(0.30f, 0.30f, 0.32f), 0.85f, 0.0f));
			}

			// 4. 左扇重型铁皮包边橡木大门
			if (VisualDetailPlacard)
			{
				if (CubeMesh) VisualDetailPlacard->SetStaticMesh(CubeMesh);
				VisualDetailPlacard->SetVisibility(true);
				VisualDetailPlacard->SetRelativeLocation(FVector(0.f, -90.f, 180.f));
				VisualDetailPlacard->SetRelativeRotation(FRotator::ZeroRotator);
				VisualDetailPlacard->SetRelativeScale3D(FVector(0.20f, 1.65f, 3.40f));
				VisualDetailPlacard->SetMaterial(0, CreateInteractableMaterial(this, FLinearColor(0.16f, 0.12f, 0.08f), 0.65f, 0.1f));
			}

			// 5. 右扇重型铁皮包边橡木大门
			if (GateDoorMesh)
			{
				if (CubeMesh) GateDoorMesh->SetStaticMesh(CubeMesh);
				GateDoorMesh->SetVisibility(true);
				GateDoorMesh->SetRelativeLocation(FVector(0.f, 90.f, 180.f));
				GateDoorMesh->SetRelativeRotation(FRotator::ZeroRotator);
				GateDoorMesh->SetRelativeScale3D(FVector(0.20f, 1.65f, 3.40f));
				GateDoorMesh->SetMaterial(0, CreateInteractableMaterial(this, FLinearColor(0.16f, 0.12f, 0.08f), 0.65f, 0.1f));
			}

			// 6. 防卫锁定铸铁横梁大门横闩
			if (VisualTrimOrLock)
			{
				if (CubeMesh) VisualTrimOrLock->SetStaticMesh(CubeMesh);
				VisualTrimOrLock->SetVisibility(true);
				VisualTrimOrLock->SetRelativeLocation(FVector(14.f, 0.f, 180.f));
				VisualTrimOrLock->SetRelativeRotation(FRotator::ZeroRotator);
				VisualTrimOrLock->SetRelativeScale3D(FVector(0.12f, 3.20f, 0.22f));
				VisualTrimOrLock->SetMaterial(0, CreateInteractableMaterial(this, FLinearColor(0.10f, 0.10f, 0.12f), 0.4f, 0.85f));
			}

			// 门洞底座透明碰撞保持
			if (CubeMesh) MeshComponent->SetStaticMesh(CubeMesh);
			MeshComponent->SetRelativeLocation(FVector(0.f, 0.f, 180.f));
			MeshComponent->SetRelativeRotation(FRotator::ZeroRotator);
			MeshComponent->SetRelativeScale3D(FVector(0.30f, 3.60f, 3.50f));
			MeshComponent->SetVisibility(false); // 隐藏抽象框，由双扇大门真实呈现
		}
		break;

	default:
		break;
	}
}

void ACWInteractableActor::SetInteractableType(ECWInteractableType NewType)
{
	if (InteractableType == ECWInteractableType::Gate && NewType != ECWInteractableType::Gate)
	{
		if (UWorldSimulation* Sim = ResolveWorldSimulation())
		{
			Sim->OnWorldEventEmitted.RemoveDynamic(this, &ACWInteractableActor::OnWorldEventReceived);
		}
	}
	else if (InteractableType != ECWInteractableType::Gate && NewType == ECWInteractableType::Gate)
	{
		if (UWorldSimulation* Sim = ResolveWorldSimulation())
		{
			Sim->OnWorldEventEmitted.AddUniqueDynamic(this, &ACWInteractableActor::OnWorldEventReceived);
		}
	}

	InteractableType = NewType;
	ApplyVisualStyling();
}

void ACWInteractableActor::BeginPlay()
{
	Super::BeginPlay();

	// 依据类别配置初始化外观与文字
	switch (InteractableType)
	{
	case ECWInteractableType::Chest:
		if (DisplayName.IsEmpty() || DisplayName.ToString() == TEXT("交互实体"))
		{
			DisplayName = FText::FromString(TEXT("暗巷宝箱"));
		}
		if (InteractVerb.IsEmpty() || InteractVerb.ToString() == TEXT("交互"))
		{
			InteractVerb = FText::FromString(TEXT("开启"));
		}
		break;

	case ECWInteractableType::NoticeBoard:
		if (DisplayName.IsEmpty() || DisplayName.ToString() == TEXT("交互实体"))
		{
			DisplayName = FText::FromString(TEXT("北门戒严告示牌"));
		}
		if (InteractVerb.IsEmpty() || InteractVerb.ToString() == TEXT("交互"))
		{
			InteractVerb = FText::FromString(TEXT("阅读"));
		}
		break;

	case ECWInteractableType::Gate:
		if (DisplayName.IsEmpty() || DisplayName.ToString() == TEXT("交互实体"))
		{
			DisplayName = FText::FromString(TEXT("北门防卫大门"));
		}
		if (InteractVerb.IsEmpty() || InteractVerb.ToString() == TEXT("交互"))
		{
			InteractVerb = FText::FromString(TEXT("推开"));
		}
		break;

	default:
		break;
	}

	ApplyVisualStyling();

	// 仅大门机关需要监听单写者全局世界事件广播 (针对大门放行事件)
	// 避免宝箱或告示牌在生命周期销毁后留下悬垂委托引发 ProcessMulticastDelegate 崩溃
	if (InteractableType == ECWInteractableType::Gate)
	{
		if (UWorldSimulation* Sim = ResolveWorldSimulation())
		{
			Sim->OnWorldEventEmitted.AddUniqueDynamic(this, &ACWInteractableActor::OnWorldEventReceived);
		}
	}
}

void ACWInteractableActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 彻底解绑单写者世界全局事件广播，防止被销毁的残留 Actor 引发广播断言与卡死
	if (UWorldSimulation* Sim = ResolveWorldSimulation())
	{
		Sim->OnWorldEventEmitted.RemoveDynamic(this, &ACWInteractableActor::OnWorldEventReceived);
	}

	Super::EndPlay(EndPlayReason);
}

void ACWInteractableActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 大门开启平滑偏航旋转插值 (左右双扇对称绕要塞石柱铰链向外旋转展开)
	if (bIsOpeningGateAnimation && GateDoorMesh)
	{
		CurrentGateYaw = FMath::FInterpTo(CurrentGateYaw, GateOpenTargetYaw, DeltaSeconds, GateOpenInterpSpeed);
		
		float Rad = FMath::DegreesToRadians(CurrentGateYaw);

		// 右扇门: 铰链位于 Y = +180.f, 门身半宽 90.f
		// 闭合时中心位于 (0, 90), 开启 90 度时中心滑移至 (90, 180) 贴靠右侧石柱
		FVector RightLoc(90.f * FMath::Sin(Rad), 180.f - 90.f * FMath::Cos(Rad), 180.f);
		FRotator RightRot(0.f, CurrentGateYaw, 0.f);
		GateDoorMesh->SetRelativeLocationAndRotation(RightLoc, RightRot);

		// 左扇门: 铰链位于 Y = -180.f, 门身半宽 90.f
		// 闭合时中心位于 (0, -90), 开启 90 度时中心滑移至 (90, -180) 贴靠左侧石柱
		if (VisualDetailPlacard)
		{
			FVector LeftLoc(90.f * FMath::Sin(Rad), -180.f + 90.f * FMath::Cos(Rad), 180.f);
			FRotator LeftRot(0.f, -CurrentGateYaw, 0.f);
			VisualDetailPlacard->SetRelativeLocationAndRotation(LeftLoc, LeftRot);
		}

		if (VisualTrimOrLock)
		{
			VisualTrimOrLock->SetVisibility(false);
		}

		// 达到开启角度后，解除门体碰撞通道以供通行
		if (FMath::Abs(CurrentGateYaw - GateOpenTargetYaw) < 1.0f)
		{
			bIsOpeningGateAnimation = false;
			GateDoorMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
			if (VisualDetailPlacard)
			{
				VisualDetailPlacard->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
			}
			MeshComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
		}
	}
}

UWorldSimulation* ACWInteractableActor::ResolveWorldSimulation() const
{
	if (WorldSimulationOverride)
	{
		return WorldSimulationOverride;
	}
	if (UWorld* World = GetWorld())
	{
		if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
		{
			return GM->WorldSimulation;
		}
	}
	return nullptr;
}

bool ACWInteractableActor::HasRequiredFact(const UWorldSimulation* Sim) const
{
	if (!RequiredFactTag.IsValid() || !Sim || !Sim->AuthoritativeState)
	{
		return false;
	}

	for (const auto& Kvp : Sim->AuthoritativeState->GlobalFacts)
	{
		if (Kvp.Value.AtomicTuple.ActionOrEffectTag == RequiredFactTag ||
			Kvp.Value.NativeFuncTags.HasTag(RequiredFactTag))
		{
			return true;
		}
	}
	return false;
}

bool ACWInteractableActor::HasRequiredKey(const UWorldSimulation* Sim) const
{
	if (RequiredKeyID.IsNone() || !Sim || !Sim->AuthoritativeState)
	{
		return false;
	}

	if (const FItemStackContainer* PlayerInv = Sim->AuthoritativeState->Containers.Find(FName(TEXT("Player_Inventory"))))
	{
		for (const FItemStack& Stack : PlayerInv->Stacks)
		{
			if (Stack.ItemID == RequiredKeyID && Stack.Count > 0)
			{
				return true;
			}
		}
	}
	return false;
}

bool ACWInteractableActor::CanStealthBypass(const ACWCharacter* Interactor, const UWorldSimulation* Sim) const
{
	if (InteractableType != ECWInteractableType::Gate || !bIsLocked || !Interactor || !Interactor->IsInStealthMode())
	{
		return false;
	}

	const bool bHasLockpickSkill = Interactor->SpecialStats && Interactor->SpecialStats->GetLockpick() >= 30;
	const bool bHasGateBypassClue = Sim && Sim->AuthoritativeState &&
		(Sim->AuthoritativeState->HasGlobalFact(FName(TEXT("Clue_Secret_Ledger"))) ||
		 Sim->AuthoritativeState->HasItem(FName(TEXT("Player_Inventory")), FName(TEXT("Clue_Secret_Ledger"))) ||
		 Sim->AuthoritativeState->HasItem(FName(TEXT("Player_Inventory")), FName(TEXT("item_chest_key"))));
	if (!bHasLockpickSkill && !bHasGateBypassClue)
	{
		return false;
	}

	// 必须避开所有存活守卫视线才可悄然潜行撬锁
	if (const UWorld* World = GetWorld())
	{
		for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
		{
			const ACWNPCCharacter* NPC = *It;
			if (NPC && !NPC->IsDead() && NPC->SpecialStats &&
				NPC->SpecialStats->RoleName.ToString().Contains(TEXT("Guard")) &&
				NPC->CanSeeActor(Interactor))
			{
				return false;
			}
		}
	}

	return true;
}

bool ACWInteractableActor::CanInteract(ACWCharacter* Interactor, FString& OutFailReason) const
{
	if (!bIsActive)
	{
		OutFailReason = TEXT("当前对象不可交互");
		return false;
	}

	if (InteractableType == ECWInteractableType::Chest && bIsOpened)
	{
		OutFailReason = TEXT("宝箱已被搜刮一空");
		return false;
	}

	if (InteractableType == ECWInteractableType::Gate && bIsLocked)
	{
		if (const UWorldSimulation* Sim = ResolveWorldSimulation())
		{
			if (HasRequiredFact(Sim) || HasRequiredKey(Sim) || CanStealthBypass(Interactor, Sim))
			{
				return true;
			}
		}

		OutFailReason = TEXT("城门紧闭，需要北门守卫放行手谕、钥匙或隐蔽潜行撬锁！");
		return false;
	}

	return true;
}

bool ACWInteractableActor::OnInteract(ACWCharacter* Interactor)
{
	if (!Interactor)
	{
		return false;
	}

	FString FailReason;
	if (!CanInteract(Interactor, FailReason))
	{
		if (APlayerController* PC = Cast<APlayerController>(Interactor->GetController()))
		{
			if (ACWHUD* AIHUD = Cast<ACWHUD>(PC->GetHUD()))
			{
				AIHUD->ShowNotification(FailReason, FLinearColor(1.0f, 0.4f, 0.4f), 2.5f);
			}
		}
		return false;
	}

	UWorldSimulation* Sim = ResolveWorldSimulation();

	switch (InteractableType)
	{
	case ECWInteractableType::Chest:
	{
		bIsOpened = true;

		if (Sim)
		{
			// 确保宝箱源容器在单写者中注册
			FName SourceChestID = InteractableID.IsNone() ? FName(TEXT("Container_AlleyChest")) : InteractableID;
			if (Sim->AuthoritativeState && !Sim->AuthoritativeState->Containers.Contains(SourceChestID))
			{
				FItemStack CandlestickStack;
				CandlestickStack.ItemID = ContainedItemID;
				CandlestickStack.Count = ContainedItemCount;
				CandlestickStack.UnitWeight = ContainedItemWeight;
				CandlestickStack.UnitValue = 85;
				CandlestickStack.bIsStolen = bContainedItemStolen;
				CandlestickStack.OriginalOwnerID = ContainedItemOwnerID;
				Sim->AddItemStack(SourceChestID, CandlestickStack);
			}

			// 经单写者将物品原子转移至玩家背包
			const bool bSuccess = Sim->MoveItem(
				SourceChestID,
				FName(TEXT("Player_Inventory")),
				ContainedItemID,
				ContainedItemCount,
				false,
				FName(TEXT("Player")));

			if (bSuccess)
			{
				// 实机搜刮宝箱：同步记录先置事实（赃物盗窃 / 破箱侵入）并重算负重
				if (Interactor->SpecialStats)
				{
					if (bContainedItemStolen || ContainedItemOwnerID != FName(TEXT("Player")))
					{
						UPreemptiveFactTracker::CaptureTheftFact(Interactor->SpecialStats, ContainedItemID, ContainedItemOwnerID);
					}
					if (bIsLocked)
					{
						UPreemptiveFactTracker::CaptureBreakInFact(Interactor->SpecialStats, InteractableID, DisplayName);
					}
				}
				if (Sim->AuthoritativeState)
				{
					if (FItemStackContainer* PlayerInv = Sim->AuthoritativeState->Containers.Find(FName(TEXT("Player_Inventory"))))
					{
						if (Interactor->SpecialStats)
						{
							Interactor->SpecialStats->RecalculateCarryWeight(PlayerInv->Stacks);
						}
						Interactor->UpdateMovementConstraints();
					}
				}
				if (Interactor->SpecialStats)
				{
					Interactor->SpecialStats->OnSpecialStatsChanged.Broadcast();
				}

				if (APlayerController* PC = Cast<APlayerController>(Interactor->GetController()))
				{
					if (ACWHUD* AIHUD = Cast<ACWHUD>(PC->GetHUD()))
					{
						FString Msg = FString::Printf(TEXT("【暗巷搜刮】获得【%s】(数量: %d, 重量: %.1fkg, 红标赃物)！"),
							*ContainedItemDisplayName.ToString(), ContainedItemCount, ContainedItemWeight);
						AIHUD->ShowNotification(Msg, FLinearColor(1.0f, 0.85f, 0.2f), 3.5f);
					}
				}

				UE_LOG(LogCW, Display, TEXT("[Interactable] 开启宝箱: %s, 获得: %s"), *InteractableID.ToString(), *ContainedItemID.ToString());
			}
		}

		OnInteractableTriggered.Broadcast(this, Interactor);
		return true;
	}

	case ECWInteractableType::NoticeBoard:
	{
		if (Sim)
		{
			// 向世界事实库登记阅读事实 (添加 false 防止未声明 tag 触发 ensure 停顿与报错卡顿)
			FSemanticEntry NoticeFact;
			NoticeFact.EntryID = FName(TEXT("Fact_Notice_Read"));
			NoticeFact.PayloadType = EPayloadType::WorldFact;
			NoticeFact.DisplayName = FText::FromString(TEXT("已阅读北门戒严通告"));
			NoticeFact.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Cat.Fact.WorldAction")), false);
			NoticeFact.AtomicTuple.SubjectEntityID = FName(TEXT("Player"));
			NoticeFact.AtomicTuple.ActionOrEffectTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Item.Inspected")), false);
			NoticeFact.AtomicTuple.ObjectEntityID = InteractableID;
			NoticeFact.AtomicTuple.StateOrAuthTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Mod.Verified")), false);
			Sim->AddGlobalFact(NoticeFact);

			if (APlayerController* PC = Cast<APlayerController>(Interactor->GetController()))
			{
				if (ACWHUD* AIHUD = Cast<ACWHUD>(PC->GetHUD()))
				{
					AIHUD->ShowNotification(TEXT("【阅读告示】已知晓银烛台失窃案与戒严通令，因果事实已沉淀！"), FLinearColor(0.3f, 0.95f, 1.0f), 3.5f);
					AIHUD->OpenDocumentReader(DisplayName, DocumentContent);
				}
			}
		}

		OnInteractableTriggered.Broadcast(this, Interactor);
		return true;
	}

	case ECWInteractableType::Gate:
	{
		bool bUnlockedByKey = false;
		bool bUnlockedByStealth = false;
		if (bIsLocked && Sim && !HasRequiredFact(Sim))
		{
			if (HasRequiredKey(Sim) && Sim->RemoveItemStack(FName(TEXT("Player_Inventory")), RequiredKeyID, 1))
			{
				bUnlockedByKey = true;
				if (Sim->AuthoritativeState)
				{
					if (const FItemStackContainer* PlayerInv = Sim->AuthoritativeState->Containers.Find(FName(TEXT("Player_Inventory"))))
					{
						if (Interactor->SpecialStats)
						{
							Interactor->SpecialStats->RecalculateCarryWeight(PlayerInv->Stacks);
						}
						Interactor->UpdateMovementConstraints();
					}
				}
			}
			else if (CanStealthBypass(Interactor, Sim))
			{
				bUnlockedByStealth = true;
				Sim->EmitEvent(
					FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Stealth.Unlocked")), false),
					FName(TEXT("Player")),
					InteractableID,
					TEXT("{\"Method\":\"StealthLockpick\"}"));
				if (Interactor->SpecialStats)
				{
					Interactor->SpecialStats->AddXP(30);
					UPreemptiveFactTracker::CaptureBreakInFact(Interactor->SpecialStats, InteractableID, DisplayName);
					Interactor->SpecialStats->OnSpecialStatsChanged.Broadcast();
				}
			}
		}

		TriggerOpenGate();
		if (APlayerController* PC = Cast<APlayerController>(Interactor->GetController()))
		{
			if (ACWHUD* AIHUD = Cast<ACWHUD>(PC->GetHUD()))
			{
				FString GateMsg = TEXT("【城门开启】厚重城门轰然开启，北门通道畅通！");
				if (bUnlockedByKey)
				{
					GateMsg = FString::Printf(TEXT("【钥匙解锁】消耗【%s】，厚重城门轰然开启！"), *FCWItemUtils::GetItemDisplayName(RequiredKeyID).ToString());
				}
				else if (bUnlockedByStealth)
				{
					GateMsg = TEXT("【潜行撬锁】趁守卫视线盲区悄然拔除门闩，北门已无声开启！（+30 经验）");
				}
				AIHUD->ShowNotification(GateMsg, FLinearColor(0.4f, 1.0f, 0.5f), 3.0f);
			}
		}

		OnInteractableTriggered.Broadcast(this, Interactor);
		return true;
	}

	default:
		OnInteractableTriggered.Broadcast(this, Interactor);
		return true;
	}
}

void ACWInteractableActor::TriggerOpenGate()
{
	if (InteractableType == ECWInteractableType::Gate && !bIsOpened)
	{
		bIsOpened = true;
		bIsOpeningGateAnimation = true;
		bIsLocked = false;
		UInteractionFlowDispatcher::RetractNorthGateBarriers(GetWorld());
		UE_LOG(LogCW, Display, TEXT("[Interactable] 机关大门触发开启并停用门前拒马阻挡: %s"), *InteractableID.ToString());
	}
}

void ACWInteractableActor::OnWorldEventReceived(const FWorldEvent& EmittedEvent)
{
	if (InteractableType == ECWInteractableType::Gate)
	{
		static const FGameplayTag GateOpenTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Gate.Open")), false);
		if (EmittedEvent.EventTag == GateOpenTag)
		{
			TriggerOpenGate();
		}
	}
}

FVector ACWInteractableActor::GetOverheadPromptLocation() const
{
	switch (InteractableType)
	{
	case ECWInteractableType::Chest:
		return GetActorLocation() + FVector(0.0f, 0.0f, 65.0f);
	case ECWInteractableType::NoticeBoard:
		return GetActorLocation() + FVector(0.0f, 0.0f, 220.0f);
	case ECWInteractableType::Gate:
		return GetActorLocation() + FVector(0.0f, 0.0f, 280.0f);
	default:
		return GetActorLocation() + FVector(0.0f, 0.0f, 50.0f);
	}
}

FString ACWInteractableActor::GetFormattedPromptText() const
{
	FString VerbStr = InteractVerb.IsEmpty() ? TEXT("交互") : InteractVerb.ToString();
	FString NameStr = DisplayName.IsEmpty() ? InteractableID.ToString() : DisplayName.ToString();

	if (InteractableType == ECWInteractableType::Chest && bIsOpened)
	{
		return FString::Printf(TEXT("【%s】 [已搜刮一空]"), *NameStr);
	}

	if (InteractableType == ECWInteractableType::Gate && bIsLocked)
	{
		return FString::Printf(TEXT("[E] 调查 【%s】 (锁闭)"), *NameStr);
	}

	return FString::Printf(TEXT("[E] %s 【%s】"), *VerbStr, *NameStr);
}
