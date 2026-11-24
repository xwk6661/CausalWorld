// Copyright CausalWorld Project. All Rights Reserved.

#include "Interaction/CWInteractableActor.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Character/CWCharacter.h"
#include "Character/CWNPCCharacter.h"
#include "SpecialStatsComponent.h"
#include "Simulation/WorldSimulation.h"
#include "Simulation/WorldState.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWHUD.h"
#include "Core/CWLog.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

ACWInteractableActor::ACWInteractableActor()
{
	PrimaryActorTick.bCanEverTick = true;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	RootComponent = MeshComponent;

	// 加载引擎原型网格体兜底
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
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
	GateDoorMesh->SetVisibility(false); // 默认非门时不启用

	DisplayName = FText::FromString(TEXT("交互实体"));
	InteractVerb = FText::FromString(TEXT("交互"));
	ContainedItemDisplayName = FText::FromString(TEXT("失窃的纯银烛台"));
	DocumentContent = FText::FromString(TEXT("【北门防卫军戒严通告】\n近日领主官邸遭窃，重要证物【纯银烛台】下落不明。\n全城实施一级宵禁，北门无手谕严禁出入！\n——守卫队长 格雷格"));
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
		MeshComponent->SetWorldScale3D(FVector(0.7f, 0.9f, 0.5f));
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
		MeshComponent->SetWorldScale3D(FVector(0.1f, 1.2f, 1.4f));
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
		GateDoorMesh->SetVisibility(true);
		MeshComponent->SetWorldScale3D(FVector(0.3f, 2.5f, 3.5f));
		InitialGateRelativeRotation = GateDoorMesh->GetRelativeRotation();
		break;

	default:
		break;
	}

	// 监听单写者世界全局事件广播 (针对大门放行事件)
	if (UWorldSimulation* Sim = ResolveWorldSimulation())
	{
		Sim->OnWorldEventEmitted.AddDynamic(this, &ACWInteractableActor::OnWorldEventReceived);
	}
}

void ACWInteractableActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 大门开启平滑偏航旋转插值
	if (bIsOpeningGateAnimation && GateDoorMesh)
	{
		CurrentGateYaw = FMath::FInterpTo(CurrentGateYaw, GateOpenTargetYaw, DeltaSeconds, GateOpenInterpSpeed);
		FRotator NewRot = InitialGateRelativeRotation;
		NewRot.Yaw += CurrentGateYaw;
		GateDoorMesh->SetRelativeRotation(NewRot);

		// 达到开启角度后，解除门体碰撞通道以供通行
		if (FMath::Abs(CurrentGateYaw - GateOpenTargetYaw) < 1.0f)
		{
			bIsOpeningGateAnimation = false;
			GateDoorMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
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
		// 检查世界事实是否已达成妥协放行
		if (RequiredFactTag.IsValid())
		{
			if (UWorldSimulation* Sim = ResolveWorldSimulation())
			{
				if (Sim->AuthoritativeState)
				{
					for (const auto& Kvp : Sim->AuthoritativeState->GlobalFacts)
					{
						if (Kvp.Value.AtomicTuple.ActionOrEffectTag == RequiredFactTag ||
							Kvp.Value.NativeFuncTags.HasTag(RequiredFactTag))
						{
							return true;
						}
					}
				}
			}
		}

		OutFailReason = TEXT("城门紧闭，需要北门守卫放行手谕或钥匙！");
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
				// 重新计算负重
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
			// 向世界事实库登记阅读事实
			FSemanticEntry NoticeFact;
			NoticeFact.EntryID = FName(TEXT("Fact_Notice_Read"));
			NoticeFact.PayloadType = EPayloadType::WorldFact;
			NoticeFact.DisplayName = FText::FromString(TEXT("已阅读北门戒严通告"));
			NoticeFact.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Cat.Fact.WorldAction")));
			NoticeFact.AtomicTuple.SubjectEntityID = FName(TEXT("Player"));
			NoticeFact.AtomicTuple.ActionOrEffectTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Item.Inspected")));
			NoticeFact.AtomicTuple.ObjectEntityID = InteractableID;
			NoticeFact.AtomicTuple.StateOrAuthTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Mod.Verified")));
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
		TriggerOpenGate();
		if (APlayerController* PC = Cast<APlayerController>(Interactor->GetController()))
		{
			if (ACWHUD* AIHUD = Cast<ACWHUD>(PC->GetHUD()))
			{
				AIHUD->ShowNotification(TEXT("【城门开启】厚重城门轰然开启，北门通道畅通！"), FLinearColor(0.4f, 1.0f, 0.5f), 3.0f);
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
		UE_LOG(LogCW, Display, TEXT("[Interactable] 机关大门触发开启: %s"), *InteractableID.ToString());
	}
}

void ACWInteractableActor::OnWorldEventReceived(const FWorldEvent& EmittedEvent)
{
	if (InteractableType == ECWInteractableType::Gate)
	{
		static const FGameplayTag GateOpenTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Gate.Open")));
		if (EmittedEvent.EventTag == GateOpenTag)
		{
			TriggerOpenGate();
		}
	}
}

FVector ACWInteractableActor::GetOverheadPromptLocation() const
{
	return GetActorLocation() + FVector(0.0f, 0.0f, 50.0f);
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
