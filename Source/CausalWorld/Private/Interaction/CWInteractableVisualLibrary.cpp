// Copyright CausalWorld Project. All Rights Reserved.

#include "Interaction/CWInteractableVisualLibrary.h"
#include "Interaction/CWInteractableActor.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Character/CWCharacter.h"
#include "Character/CWNPCCharacter.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/Quest/CWPreemptiveFactTracker.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Core/CWGameModeBase.h"
#include "EngineUtils.h"
#include "Core/CWHUD.h"
#include "Core/CWLog.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"


// 场景交互实体各类型（宝箱/告示/大门/壁炉/尸体/木门/铁栅）的材质与几何外观拼装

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


void UCWInteractableVisualLibrary::ApplyVisualStyling(ACWInteractableActor* Target)
{
	if (!Target || !Target->MeshComponent) { return; }

	UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* CylinderMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	switch (Target->InteractableType)
	{
	case ECWInteractableType::Chest:
		{
			// 1. 暗巷宝箱主体箱身 (深色老橡木)
			if (CubeMesh) Target->MeshComponent->SetStaticMesh(CubeMesh);
			Target->MeshComponent->SetVisibility(true);
			Target->MeshComponent->SetRelativeLocation(FVector(0.f, 0.f, 25.f));
			Target->MeshComponent->SetRelativeRotation(FRotator::ZeroRotator);
			Target->MeshComponent->SetRelativeScale3D(FVector(0.70f, 1.05f, 0.50f));
			Target->MeshComponent->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.22f, 0.12f, 0.06f), 0.7f, 0.0f));

			// 2. 宝箱圆弧顶盖 (温润胡桃木色)
			if (Target->VisualLidOrRoofMesh)
			{
				if (CubeMesh) Target->VisualLidOrRoofMesh->SetStaticMesh(CubeMesh);
				Target->VisualLidOrRoofMesh->SetVisibility(true);
				Target->VisualLidOrRoofMesh->SetRelativeLocation(FVector(0.f, 0.f, 52.f));
				Target->VisualLidOrRoofMesh->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualLidOrRoofMesh->SetRelativeScale3D(FVector(0.74f, 1.10f, 0.14f));
				Target->VisualLidOrRoofMesh->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.26f, 0.15f, 0.08f), 0.65f, 0.0f));
			}

			// 3. 宝箱左侧黄铜加固包边
			if (Target->VisualLeftPostOrPillar)
			{
				if (CubeMesh) Target->VisualLeftPostOrPillar->SetStaticMesh(CubeMesh);
				Target->VisualLeftPostOrPillar->SetVisibility(true);
				Target->VisualLeftPostOrPillar->SetRelativeLocation(FVector(0.f, -38.f, 25.f));
				Target->VisualLeftPostOrPillar->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualLeftPostOrPillar->SetRelativeScale3D(FVector(0.72f, 0.08f, 0.52f));
				Target->VisualLeftPostOrPillar->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.75f, 0.58f, 0.20f), 0.35f, 0.85f));
			}

			// 4. 宝箱右侧黄铜加固包边
			if (Target->VisualRightPostOrPillar)
			{
				if (CubeMesh) Target->VisualRightPostOrPillar->SetStaticMesh(CubeMesh);
				Target->VisualRightPostOrPillar->SetVisibility(true);
				Target->VisualRightPostOrPillar->SetRelativeLocation(FVector(0.f, 38.f, 25.f));
				Target->VisualRightPostOrPillar->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualRightPostOrPillar->SetRelativeScale3D(FVector(0.72f, 0.08f, 0.52f));
				Target->VisualRightPostOrPillar->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.75f, 0.58f, 0.20f), 0.35f, 0.85f));
			}

			// 5. 正面金黄色贵金属金属锁扣
			if (Target->VisualTrimOrLock)
			{
				if (CubeMesh) Target->VisualTrimOrLock->SetStaticMesh(CubeMesh);
				Target->VisualTrimOrLock->SetVisibility(true);
				Target->VisualTrimOrLock->SetRelativeLocation(FVector(37.f, 0.f, 32.f));
				Target->VisualTrimOrLock->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualTrimOrLock->SetRelativeScale3D(FVector(0.08f, 0.18f, 0.24f));
				Target->VisualTrimOrLock->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.92f, 0.76f, 0.20f), 0.25f, 0.95f));
			}

			if (Target->GateDoorMesh) Target->GateDoorMesh->SetVisibility(false);
			if (Target->VisualDetailPlacard) Target->VisualDetailPlacard->SetVisibility(false);
		}
		break;

	case ECWInteractableType::NoticeBoard:
		{
			// 1. 告示牌左侧深色老木立柱 (圆柱支架)
			if (Target->VisualLeftPostOrPillar)
			{
				if (CylinderMesh) Target->VisualLeftPostOrPillar->SetStaticMesh(CylinderMesh);
				Target->VisualLeftPostOrPillar->SetVisibility(true);
				Target->VisualLeftPostOrPillar->SetRelativeLocation(FVector(0.f, -80.f, 110.f));
				Target->VisualLeftPostOrPillar->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualLeftPostOrPillar->SetRelativeScale3D(FVector(0.16f, 0.16f, 2.20f));
				Target->VisualLeftPostOrPillar->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.24f, 0.15f, 0.08f), 0.8f, 0.0f));
			}

			// 2. 告示牌右侧深色老木立柱
			if (Target->VisualRightPostOrPillar)
			{
				if (CylinderMesh) Target->VisualRightPostOrPillar->SetStaticMesh(CylinderMesh);
				Target->VisualRightPostOrPillar->SetVisibility(true);
				Target->VisualRightPostOrPillar->SetRelativeLocation(FVector(0.f, 80.f, 110.f));
				Target->VisualRightPostOrPillar->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualRightPostOrPillar->SetRelativeScale3D(FVector(0.16f, 0.16f, 2.20f));
				Target->VisualRightPostOrPillar->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.24f, 0.15f, 0.08f), 0.8f, 0.0f));
			}

			// 3. 告示牌主展示横板 (松木底板)
			if (CubeMesh) Target->MeshComponent->SetStaticMesh(CubeMesh);
			Target->MeshComponent->SetVisibility(true);
			Target->MeshComponent->SetRelativeLocation(FVector(0.f, 0.f, 145.f));
			Target->MeshComponent->SetRelativeRotation(FRotator::ZeroRotator);
			Target->MeshComponent->SetRelativeScale3D(FVector(0.10f, 1.70f, 1.15f));
			Target->MeshComponent->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.38f, 0.26f, 0.15f), 0.7f, 0.0f));

			// 4. 告示牌顶部倾斜遮雨棚 (青石/深色木板瓦顶)
			if (Target->VisualLidOrRoofMesh)
			{
				if (CubeMesh) Target->VisualLidOrRoofMesh->SetStaticMesh(CubeMesh);
				Target->VisualLidOrRoofMesh->SetVisibility(true);
				Target->VisualLidOrRoofMesh->SetRelativeLocation(FVector(0.f, 0.f, 208.f));
				Target->VisualLidOrRoofMesh->SetRelativeRotation(FRotator(18.f, 0.f, 0.f));
				Target->VisualLidOrRoofMesh->SetRelativeScale3D(FVector(0.50f, 1.95f, 0.08f));
				Target->VisualLidOrRoofMesh->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.18f, 0.14f, 0.12f), 0.85f, 0.0f));
			}

			// 5. 正面泛黄复古羊皮纸公文通告贴纸
			if (Target->VisualTrimOrLock)
			{
				if (CubeMesh) Target->VisualTrimOrLock->SetStaticMesh(CubeMesh);
				Target->VisualTrimOrLock->SetVisibility(true);
				Target->VisualTrimOrLock->SetRelativeLocation(FVector(7.f, 0.f, 145.f));
				Target->VisualTrimOrLock->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualTrimOrLock->SetRelativeScale3D(FVector(0.02f, 1.15f, 0.85f));
				Target->VisualTrimOrLock->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.92f, 0.88f, 0.76f), 0.95f, 0.0f));
			}

			// 6. 羊皮纸右下角官方鲜红火漆印章印记
			if (Target->VisualDetailPlacard)
			{
				if (CylinderMesh) Target->VisualDetailPlacard->SetStaticMesh(CylinderMesh);
				Target->VisualDetailPlacard->SetVisibility(true);
				Target->VisualDetailPlacard->SetRelativeLocation(FVector(9.f, 38.f, 118.f));
				Target->VisualDetailPlacard->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
				Target->VisualDetailPlacard->SetRelativeScale3D(FVector(0.12f, 0.12f, 0.03f));
				Target->VisualDetailPlacard->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.85f, 0.12f, 0.12f), 0.35f, 0.0f));
			}

			if (Target->GateDoorMesh) Target->GateDoorMesh->SetVisibility(false);
		}
		break;

	case ECWInteractableType::Gate:
		{
			// 1. 北门要塞左侧重型石砌城楼立柱
			if (Target->VisualLeftPostOrPillar)
			{
				if (CubeMesh) Target->VisualLeftPostOrPillar->SetStaticMesh(CubeMesh);
				Target->VisualLeftPostOrPillar->SetVisibility(true);
				Target->VisualLeftPostOrPillar->SetRelativeLocation(FVector(0.f, -220.f, 210.f));
				Target->VisualLeftPostOrPillar->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualLeftPostOrPillar->SetRelativeScale3D(FVector(0.90f, 0.90f, 4.20f));
				Target->VisualLeftPostOrPillar->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.34f, 0.34f, 0.36f), 0.85f, 0.0f));
			}

			// 2. 北门要塞右侧重型石砌城楼立柱
			if (Target->VisualRightPostOrPillar)
			{
				if (CubeMesh) Target->VisualRightPostOrPillar->SetStaticMesh(CubeMesh);
				Target->VisualRightPostOrPillar->SetVisibility(true);
				Target->VisualRightPostOrPillar->SetRelativeLocation(FVector(0.f, 220.f, 210.f));
				Target->VisualRightPostOrPillar->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualRightPostOrPillar->SetRelativeScale3D(FVector(0.90f, 0.90f, 4.20f));
				Target->VisualRightPostOrPillar->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.34f, 0.34f, 0.36f), 0.85f, 0.0f));
			}

			// 3. 门洞上方石质拱梁门楣
			if (Target->VisualLidOrRoofMesh)
			{
				if (CubeMesh) Target->VisualLidOrRoofMesh->SetStaticMesh(CubeMesh);
				Target->VisualLidOrRoofMesh->SetVisibility(true);
				Target->VisualLidOrRoofMesh->SetRelativeLocation(FVector(0.f, 0.f, 435.f));
				Target->VisualLidOrRoofMesh->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualLidOrRoofMesh->SetRelativeScale3D(FVector(1.10f, 4.80f, 0.70f));
				Target->VisualLidOrRoofMesh->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.30f, 0.30f, 0.32f), 0.85f, 0.0f));
			}

			// 4. 左扇重型铁皮包边橡木大门
			if (Target->VisualDetailPlacard)
			{
				if (CubeMesh) Target->VisualDetailPlacard->SetStaticMesh(CubeMesh);
				Target->VisualDetailPlacard->SetVisibility(true);
				Target->VisualDetailPlacard->SetRelativeLocation(FVector(0.f, -90.f, 180.f));
				Target->VisualDetailPlacard->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualDetailPlacard->SetRelativeScale3D(FVector(0.20f, 1.65f, 3.40f));
				Target->VisualDetailPlacard->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.16f, 0.12f, 0.08f), 0.65f, 0.1f));
			}

			// 5. 右扇重型铁皮包边橡木大门
			if (Target->GateDoorMesh)
			{
				if (CubeMesh) Target->GateDoorMesh->SetStaticMesh(CubeMesh);
				Target->GateDoorMesh->SetVisibility(true);
				Target->GateDoorMesh->SetRelativeLocation(FVector(0.f, 90.f, 180.f));
				Target->GateDoorMesh->SetRelativeRotation(FRotator::ZeroRotator);
				Target->GateDoorMesh->SetRelativeScale3D(FVector(0.20f, 1.65f, 3.40f));
				Target->GateDoorMesh->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.16f, 0.12f, 0.08f), 0.65f, 0.1f));
			}

			// 6. 防卫锁定铸铁横梁大门横闩
			if (Target->VisualTrimOrLock)
			{
				if (CubeMesh) Target->VisualTrimOrLock->SetStaticMesh(CubeMesh);
				Target->VisualTrimOrLock->SetVisibility(true);
				Target->VisualTrimOrLock->SetRelativeLocation(FVector(14.f, 0.f, 180.f));
				Target->VisualTrimOrLock->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualTrimOrLock->SetRelativeScale3D(FVector(0.12f, 3.20f, 0.22f));
				Target->VisualTrimOrLock->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.10f, 0.10f, 0.12f), 0.4f, 0.85f));
			}

		// 门洞底座透明碰撞保持
			if (CubeMesh) Target->MeshComponent->SetStaticMesh(CubeMesh);
			Target->MeshComponent->SetRelativeLocation(FVector(0.f, 0.f, 180.f));
			Target->MeshComponent->SetRelativeRotation(FRotator::ZeroRotator);
			Target->MeshComponent->SetRelativeScale3D(FVector(0.30f, 3.60f, 3.50f));
			Target->MeshComponent->SetVisibility(false); // 隐藏抽象框，由双扇大门真实呈现
		}
		break;

	case ECWInteractableType::Fireplace:
		{
			// 修道院石砌大壁炉（炉膛、侧柱、上方烟道罩与炽热火炭）
			if (CubeMesh) Target->MeshComponent->SetStaticMesh(CubeMesh);
			Target->MeshComponent->SetVisibility(true);
			Target->MeshComponent->SetRelativeLocation(FVector(0.f, 0.f, 45.f));
			Target->MeshComponent->SetRelativeRotation(FRotator::ZeroRotator);
			Target->MeshComponent->SetRelativeScale3D(FVector(1.05f, 1.75f, 0.90f));
			Target->MeshComponent->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.22f, 0.21f, 0.22f), 0.88f, 0.0f));

			if (Target->VisualTrimOrLock)
			{
				if (CylinderMesh) Target->VisualTrimOrLock->SetStaticMesh(CylinderMesh);
				Target->VisualTrimOrLock->SetVisibility(true);
				Target->VisualTrimOrLock->SetRelativeLocation(FVector(32.f, 0.f, 34.f));
				Target->VisualTrimOrLock->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualTrimOrLock->SetRelativeScale3D(FVector(0.68f, 0.90f, 0.28f));
				Target->VisualTrimOrLock->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(1.0f, 0.32f, 0.04f), 0.2f, 0.0f));
			}
			if (Target->VisualLeftPostOrPillar)
			{
				if (CubeMesh) Target->VisualLeftPostOrPillar->SetStaticMesh(CubeMesh);
				Target->VisualLeftPostOrPillar->SetVisibility(true);
				Target->VisualLeftPostOrPillar->SetRelativeLocation(FVector(0.f, -82.f, 115.f));
				Target->VisualLeftPostOrPillar->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualLeftPostOrPillar->SetRelativeScale3D(FVector(1.00f, 0.32f, 2.30f));
				Target->VisualLeftPostOrPillar->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.26f, 0.25f, 0.26f), 0.85f, 0.0f));
			}
			if (Target->VisualRightPostOrPillar)
			{
				if (CubeMesh) Target->VisualRightPostOrPillar->SetStaticMesh(CubeMesh);
				Target->VisualRightPostOrPillar->SetVisibility(true);
				Target->VisualRightPostOrPillar->SetRelativeLocation(FVector(0.f, 82.f, 115.f));
				Target->VisualRightPostOrPillar->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualRightPostOrPillar->SetRelativeScale3D(FVector(1.00f, 0.32f, 2.30f));
				Target->VisualRightPostOrPillar->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.26f, 0.25f, 0.26f), 0.85f, 0.0f));
			}
			if (Target->VisualLidOrRoofMesh)
			{
				if (CubeMesh) Target->VisualLidOrRoofMesh->SetStaticMesh(CubeMesh);
				Target->VisualLidOrRoofMesh->SetVisibility(true);
				Target->VisualLidOrRoofMesh->SetRelativeLocation(FVector(-6.f, 0.f, 275.f));
				Target->VisualLidOrRoofMesh->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualLidOrRoofMesh->SetRelativeScale3D(FVector(0.90f, 1.95f, 1.25f));
				Target->VisualLidOrRoofMesh->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.24f, 0.23f, 0.24f), 0.85f, 0.0f));
			}
			if (Target->GateDoorMesh) Target->GateDoorMesh->SetVisibility(false);
			if (Target->VisualDetailPlacard) Target->VisualDetailPlacard->SetVisibility(false);
		}
		break;

	case ECWInteractableType::Corpse:
		{
			// 暴毙信使遗体造型：修长俯卧躯干 + 暗红血痕地面轮廓 + 头颅 + 牛皮信差包
			if (CubeMesh) Target->MeshComponent->SetStaticMesh(CubeMesh);
			Target->MeshComponent->SetVisibility(true);
			Target->MeshComponent->SetRelativeLocation(FVector(0.f, 0.f, 12.f));
			Target->MeshComponent->SetRelativeRotation(FRotator::ZeroRotator);
			Target->MeshComponent->SetRelativeScale3D(FVector(1.50f, 0.56f, 0.24f));
			Target->MeshComponent->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.18f, 0.14f, 0.15f), 0.85f, 0.0f));

			if (Target->VisualLidOrRoofMesh)
			{
				// 头颅
				if (CylinderMesh) Target->VisualLidOrRoofMesh->SetStaticMesh(CylinderMesh);
				Target->VisualLidOrRoofMesh->SetVisibility(true);
				Target->VisualLidOrRoofMesh->SetRelativeLocation(FVector(88.f, 0.f, 14.f));
				Target->VisualLidOrRoofMesh->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));
				Target->VisualLidOrRoofMesh->SetRelativeScale3D(FVector(0.25f, 0.25f, 0.24f));
				Target->VisualLidOrRoofMesh->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.75f, 0.64f, 0.56f), 0.70f, 0.0f));
			}
			if (Target->VisualDetailPlacard)
			{
				// 身下暗红毒发血迹轮廓
				if (CylinderMesh) Target->VisualDetailPlacard->SetStaticMesh(CylinderMesh);
				Target->VisualDetailPlacard->SetVisibility(true);
				Target->VisualDetailPlacard->SetRelativeLocation(FVector(25.f, 0.f, 1.5f));
				Target->VisualDetailPlacard->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualDetailPlacard->SetRelativeScale3D(FVector(1.25f, 0.95f, 0.02f));
				Target->VisualDetailPlacard->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.45f, 0.06f, 0.06f), 0.45f, 0.0f));
			}
			if (Target->VisualTrimOrLock)
			{
				// 紧靠身侧牛皮信差挎包
				if (CubeMesh) Target->VisualTrimOrLock->SetStaticMesh(CubeMesh);
				Target->VisualTrimOrLock->SetVisibility(true);
				Target->VisualTrimOrLock->SetRelativeLocation(FVector(-5.f, 36.f, 10.f));
				Target->VisualTrimOrLock->SetRelativeRotation(FRotator(0.f, 18.f, 0.f));
				Target->VisualTrimOrLock->SetRelativeScale3D(FVector(0.32f, 0.22f, 0.16f));
				Target->VisualTrimOrLock->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.42f, 0.24f, 0.10f), 0.72f, 0.0f));
			}
			if (Target->VisualLeftPostOrPillar) Target->VisualLeftPostOrPillar->SetVisibility(false);
			if (Target->VisualRightPostOrPillar) Target->VisualRightPostOrPillar->SetVisibility(false);
			if (Target->GateDoorMesh) Target->GateDoorMesh->SetVisibility(false);
		}
		break;

	case ECWInteractableType::WoodDoor:
		{
			// 室内/偏院标准尺寸橡木单扇门（宽 160cm x 高 240cm，匹配修道院隔墙洞口）
			if (Target->VisualLeftPostOrPillar)
			{
				if (CubeMesh) Target->VisualLeftPostOrPillar->SetStaticMesh(CubeMesh);
				Target->VisualLeftPostOrPillar->SetVisibility(true);
				Target->VisualLeftPostOrPillar->SetRelativeLocation(FVector(0.f, -82.f, 120.f));
				Target->VisualLeftPostOrPillar->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualLeftPostOrPillar->SetRelativeScale3D(FVector(0.28f, 0.18f, 2.40f));
				Target->VisualLeftPostOrPillar->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.28f, 0.27f, 0.28f), 0.85f, 0.0f));
			}
			if (Target->VisualRightPostOrPillar)
			{
				if (CubeMesh) Target->VisualRightPostOrPillar->SetStaticMesh(CubeMesh);
				Target->VisualRightPostOrPillar->SetVisibility(true);
				Target->VisualRightPostOrPillar->SetRelativeLocation(FVector(0.f, 82.f, 120.f));
				Target->VisualRightPostOrPillar->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualRightPostOrPillar->SetRelativeScale3D(FVector(0.28f, 0.18f, 2.40f));
				Target->VisualRightPostOrPillar->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.28f, 0.27f, 0.28f), 0.85f, 0.0f));
			}
			if (Target->VisualLidOrRoofMesh)
			{
				if (CubeMesh) Target->VisualLidOrRoofMesh->SetStaticMesh(CubeMesh);
				Target->VisualLidOrRoofMesh->SetVisibility(true);
				Target->VisualLidOrRoofMesh->SetRelativeLocation(FVector(0.f, 0.f, 245.f));
				Target->VisualLidOrRoofMesh->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualLidOrRoofMesh->SetRelativeScale3D(FVector(0.32f, 1.84f, 0.22f));
				Target->VisualLidOrRoofMesh->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.26f, 0.25f, 0.26f), 0.85f, 0.0f));
			}
			if (Target->GateDoorMesh)
			{
				if (CubeMesh) Target->GateDoorMesh->SetStaticMesh(CubeMesh);
				Target->GateDoorMesh->SetVisibility(true);
				Target->GateDoorMesh->SetRelativeLocation(FVector(0.f, 0.f, 118.f));
				Target->GateDoorMesh->SetRelativeRotation(FRotator::ZeroRotator);
				Target->GateDoorMesh->SetRelativeScale3D(FVector(0.12f, 1.44f, 2.32f));
				Target->GateDoorMesh->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.30f, 0.19f, 0.10f), 0.72f, 0.05f));
			}
			if (Target->VisualTrimOrLock)
			{
				// 黄铜门锁圆环扣
				if (CubeMesh) Target->VisualTrimOrLock->SetStaticMesh(CubeMesh);
				Target->VisualTrimOrLock->SetVisibility(true);
				Target->VisualTrimOrLock->SetRelativeLocation(FVector(9.f, 52.f, 108.f));
				Target->VisualTrimOrLock->SetRelativeRotation(FRotator::ZeroRotator);
				Target->VisualTrimOrLock->SetRelativeScale3D(FVector(0.06f, 0.12f, 0.14f));
				Target->VisualTrimOrLock->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.88f, 0.72f, 0.22f), 0.3f, 0.9f));
			}
			if (Target->VisualDetailPlacard) Target->VisualDetailPlacard->SetVisibility(false);
			if (CubeMesh) Target->MeshComponent->SetStaticMesh(CubeMesh);
			Target->MeshComponent->SetRelativeLocation(FVector(0.f, 0.f, 118.f));
			Target->MeshComponent->SetRelativeScale3D(FVector(0.22f, 1.50f, 2.32f));
			Target->MeshComponent->SetVisibility(false);
		}
		break;

	case ECWInteractableType::VentHatch:
		{
			// 蹲伏高度地窖铁栅栏暗门（宽 120cm x 高 110cm，契合潜行通道）
			if (Target->VisualLeftPostOrPillar)
			{
				if (CubeMesh) Target->VisualLeftPostOrPillar->SetStaticMesh(CubeMesh);
				Target->VisualLeftPostOrPillar->SetVisibility(true);
				Target->VisualLeftPostOrPillar->SetRelativeLocation(FVector(0.f, -64.f, 55.f));
				Target->VisualLeftPostOrPillar->SetRelativeScale3D(FVector(0.26f, 0.14f, 1.10f));
				Target->VisualLeftPostOrPillar->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.22f, 0.23f, 0.24f), 0.88f, 0.0f));
			}
			if (Target->VisualRightPostOrPillar)
			{
				if (CubeMesh) Target->VisualRightPostOrPillar->SetStaticMesh(CubeMesh);
				Target->VisualRightPostOrPillar->SetVisibility(true);
				Target->VisualRightPostOrPillar->SetRelativeLocation(FVector(0.f, 64.f, 55.f));
				Target->VisualRightPostOrPillar->SetRelativeScale3D(FVector(0.26f, 0.14f, 1.10f));
				Target->VisualRightPostOrPillar->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.22f, 0.23f, 0.24f), 0.88f, 0.0f));
			}
			if (Target->VisualLidOrRoofMesh)
			{
				if (CubeMesh) Target->VisualLidOrRoofMesh->SetStaticMesh(CubeMesh);
				Target->VisualLidOrRoofMesh->SetVisibility(true);
				Target->VisualLidOrRoofMesh->SetRelativeLocation(FVector(0.f, 0.f, 114.f));
				Target->VisualLidOrRoofMesh->SetRelativeScale3D(FVector(0.28f, 1.44f, 0.14f));
				Target->VisualLidOrRoofMesh->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.22f, 0.23f, 0.24f), 0.88f, 0.0f));
			}
			if (Target->GateDoorMesh)
			{
				if (CubeMesh) Target->GateDoorMesh->SetStaticMesh(CubeMesh);
				Target->GateDoorMesh->SetVisibility(true);
				Target->GateDoorMesh->SetRelativeLocation(FVector(0.f, 0.f, 54.f));
				Target->GateDoorMesh->SetRelativeRotation(FRotator::ZeroRotator);
				Target->GateDoorMesh->SetRelativeScale3D(FVector(0.08f, 1.16f, 1.06f));
				Target->GateDoorMesh->SetMaterial(0, CreateInteractableMaterial(Target, FLinearColor(0.15f, 0.16f, 0.18f), 0.40f, 0.85f));
			}
			if (Target->VisualTrimOrLock) Target->VisualTrimOrLock->SetVisibility(false);
			if (Target->VisualDetailPlacard) Target->VisualDetailPlacard->SetVisibility(false);
			if (CubeMesh) Target->MeshComponent->SetStaticMesh(CubeMesh);
			Target->MeshComponent->SetRelativeLocation(FVector(0.f, 0.f, 54.f));
			Target->MeshComponent->SetRelativeScale3D(FVector(0.22f, 1.20f, 1.06f));
			Target->MeshComponent->SetVisibility(false);
		}
		break;

	default:
		break;
	}
}

