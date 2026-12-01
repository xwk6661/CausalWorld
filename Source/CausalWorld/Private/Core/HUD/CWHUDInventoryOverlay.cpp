// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/CWHUD.h"
#include "UI/CWInventoryWidget.h"
#include "Blueprint/UserWidget.h"
#include "Character/CWCharacter.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWTargetingComponent.h"
#include "Core/CWLog.h"
#include "Inventory/CWItemActor.h"
#include "Character/CWNPCCharacter.h"
#include "AI/CWAIController.h"
#include "Interaction/CWInteractionComponent.h"
#include "Core/CWGameModeBase.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameplayTagContainer.h"

#include "Core/HUD/CWHUDInventoryOverlay.h"

void UCWHUDInventoryOverlay::ToggleInventory(ACWHUD* HUD)
{
	if (!HUD) { return; }

	if (HUD->bIsInventoryActive)
	{
		HUD->CloseInventory();
	}
	else
	{
		OpenInventory(HUD);
	}
}


void UCWHUDInventoryOverlay::OpenInventory(ACWHUD* HUD)
{
	if (!HUD) { return; }

	if (HUD->bIsDialogueActive)
	{
		return;
	}

	HUD->CloseAllModalStates();
	HUD->bIsInventoryActive = true;
	HUD->bCloseButtonHovered = false;

	// Seamless inventory modal - world ticks smoothly without pause stutter

	if (APlayerController* PC = HUD->GetOwningPlayerController())
	{
		PC->bShowMouseCursor = true;
		PC->bEnableClickEvents = true;
		PC->bEnableMouseOverEvents = true;

		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(InputMode);

		// 现代化 UMG 控件托管与装配
		if (HUD->InventoryWidgetClass)
		{
			if (!HUD->ActiveInventoryWidget)
			{
				HUD->ActiveInventoryWidget = CreateWidget<UCWInventoryWidget>(PC, HUD->InventoryWidgetClass);
			}
			if (HUD->ActiveInventoryWidget)
			{
				if (!HUD->ActiveInventoryWidget->IsInViewport())
				{
					HUD->ActiveInventoryWidget->AddToViewport(10);
				}
				HUD->ActiveInventoryWidget->OnModalOpened();
			}
		}
	}
}


void UCWHUDInventoryOverlay::DropInventoryItem(ACWHUD* HUD, int32 ItemIndex)
{
	if (!HUD) { return; }

	UWorld* World = HUD->GetWorld();
	if (!World)
	{
		return;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM || !GM->WorldState || !GM->WorldSimulation)
	{
		return;
	}

	const FName PlayerInvID(TEXT("Player_Inventory"));
	FCWItemStackContainer* Inv = GM->WorldState->Containers.Find(PlayerInvID);
	if (!Inv || !Inv->Stacks.IsValidIndex(ItemIndex))
	{
		return;
	}

	const FCWItemStack DroppedStack = Inv->Stacks[ItemIndex];
	const FName ItemID = DroppedStack.ItemID;
	const bool bStolen = DroppedStack.bIsStolen;
	const FName OriginalOwner = DroppedStack.OriginalOwnerID;

	APlayerController* PC = HUD->GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}

	// 1. Perform transaction via single-writer WorldSimulation
	const FName GroundContainerID(TEXT("Ground"));
	const bool bTransferred = GM->WorldSimulation->MoveItem(PlayerInvID, GroundContainerID, ItemID, 1, false, FName(TEXT("Player")));
	if (!bTransferred)
	{
		UE_LOG(LogCW, Warning, TEXT("[Inventory] MoveItem rejected dropping %s"), *ItemID.ToString());
		return;
	}

	// 2. Spawn physical item actor into world with physics launch
	const FVector Forward = Pawn->GetActorForwardVector();
	const FVector SpawnLoc = Pawn->GetActorLocation() + (Forward * 85.0f) + FVector(0.f, 0.f, 25.0f);
	const FVector LaunchVel = (Forward * 260.0f) + FVector(0.f, 0.f, 160.0f);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ACWItemActor* DroppedActor = World->SpawnActor<ACWItemActor>(ACWItemActor::StaticClass(), SpawnLoc, FRotator::ZeroRotator, SpawnParams);
	if (DroppedActor)
	{
		DroppedActor->ItemUniqueId = ItemID;
		DroppedActor->Count = 1;
		DroppedActor->bIsStolen = bStolen;
		DroppedActor->OriginalOwnerID = OriginalOwner;

		DroppedActor->DisplayName = FCWItemUtils::GetItemDisplayName(ItemID);

		DroppedActor->DropFrom(SpawnLoc, LaunchVel);
	}

	// 3. Recalculate carry weight & update movement constraints
	UCWSpecialStatsComponent* Stats = Pawn->FindComponentByClass<UCWSpecialStatsComponent>();
	if (Stats && Inv)
	{
		Stats->RecalculateCarryWeight(Inv->Stacks);
	}

	ACWCharacter* AIChar = Cast<ACWCharacter>(Pawn);
	if (AIChar)
	{
		AIChar->UpdateMovementConstraints();
	}

	UE_LOG(LogCW, Log, TEXT("[Inventory] Player dropped 1x %s into world at %s. New carry weight: %.1f kg"),
		*ItemID.ToString(), *SpawnLoc.ToString(), Stats ? Stats->CurrentCarryWeight : 0.f);
}


void UCWHUDInventoryOverlay::UseInventoryItem(ACWHUD* HUD, int32 ItemIndex)
{
	if (!HUD) { return; }

	const FCWInventoryUseResult Result = UCWInteractionFlowDispatcher::ExecuteUseInventoryItem(HUD->GetWorld(), ItemIndex);
	if (!Result.bHandled)
	{
		return;
	}

	if (Result.bOpenDocument)
	{
		OpenDocumentReader(HUD, Result.DocumentTitle, Result.DocumentContent);
	}
	if (Result.bShowFloatingHeal)
	{
		HUD->AddFloatingDamage(Result.HealAmount, true, Result.FloatingLocation);
	}
	if (!Result.NotificationMsg.IsEmpty())
	{
		HUD->ShowNotification(Result.NotificationMsg, Result.NotificationColor, Result.NotificationDuration);
	}
}


void UCWHUDInventoryOverlay::CloseInventory(ACWHUD* HUD)
{
	if (!HUD) { return; }

	HUD->bIsInventoryActive = false;
	HUD->bCloseButtonHovered = false;

	if (HUD->ActiveInventoryWidget && HUD->ActiveInventoryWidget->IsInViewport())
	{
		HUD->ActiveInventoryWidget->OnModalClosed();
		HUD->ActiveInventoryWidget->RemoveFromParent();
	}

	HUD->LastUIClosedTime = FPlatformTime::Seconds();
	if (APlayerController* MyPC = HUD->GetOwningPlayerController())
	{
		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(MyPC->GetPawn()))
		{
			PlayerChar->NotifyUIClosed();
		}
	}

	if (APlayerController* PC = HUD->GetOwningPlayerController())
	{
		PC->bShowMouseCursor = false;
		FInputModeGameOnly InputMode;
		PC->SetInputMode(InputMode);
	}
}


void UCWHUDInventoryOverlay::DrawCharacterInventoryModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	// 若存在处于视口中的现代 UMG 控件，直接旁路穿透，彻底消除过时 HUD->Canvas 绘制消耗与冲突
	if (HUD->ActiveInventoryWidget && HUD->ActiveInventoryWidget->IsInViewport())
	{
		return;
	}

	const float ModalW = 940.0f;
	const float ModalH = 520.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	// Backdrop shadow & body (Unified Obsidian + Warm Gold)
	HUD->DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.78f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	HUD->DrawRect(FLinearColor(0.025f, 0.032f, 0.048f, 0.96f), ModalX, ModalY, ModalW, ModalH);

	const FLinearColor GoldBorder(0.85f, 0.68f, 0.28f, 0.92f);
	const FLinearColor GoldTitle(1.0f, 0.88f, 0.42f, 1.0f);
	HUD->DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, GoldBorder, 2.0f);
	HUD->DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, GoldBorder, 2.0f);

	// 1. Header Banner
	const float HeaderH = 44.0f;
	HUD->DrawRect(FLinearColor(0.045f, 0.062f, 0.095f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	HUD->DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, GoldBorder, 1.5f);

	HUD->DrawText(TEXT("角色属性与随身行囊"),
		GoldTitle, ModalX + 20.0f, ModalY + 11.0f, nullptr, 1.18f);

	// Close Button [✕ 关闭]
	const float CloseW = 104.0f;
	const float CloseH = 28.0f;
	const float CloseX = ModalX + ModalW - CloseW - 14.0f;
	const float CloseY = ModalY + 8.0f;
	HUD->CloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FLinearColor CloseBgCol = HUD->bCloseButtonHovered ? FLinearColor(0.75f, 0.18f, 0.18f, 0.95f) : FLinearColor(0.10f, 0.13f, 0.18f, 0.90f);
	HUD->DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	HUD->DrawText(TEXT("✕ 关闭 [Esc]"), FLinearColor::White, CloseX + 12.0f, CloseY + 5.0f, nullptr, 0.90f);

	// Fetch Player Stats & Inventory
	APlayerController* PC = HUD->GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	UCWSpecialStatsComponent* Stats = Pawn ? Pawn->FindComponentByClass<UCWSpecialStatsComponent>() : nullptr;

	UWorld* World = HUD->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	FCWItemStackContainer* Inv = (GM && GM->WorldState) ? GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))) : nullptr;

	if (Stats && Inv)
	{
		Stats->RecalculateCarryWeight(Inv->Stacks);
	}

	// 2. Left Column: SPECIAL Attributes & Survival Derived Stats (Width: 420px)
	const float LeftX = ModalX + 18.0f;
	const float LeftW = 420.0f;
	const float BodyY = ModalY + 52.0f;

	HUD->DrawRect(FLinearColor(0.015f, 0.020f, 0.032f, 0.92f), LeftX, BodyY, LeftW, 420.0f);
	HUD->DrawLine(LeftX, BodyY, LeftX + LeftW, BodyY, GoldBorder, 1.2f);

	float CurY = BodyY + 10.0f;
	HUD->DrawText(TEXT("基础属性与衍生能力"), GoldTitle, LeftX + 12.0f, CurY, nullptr, 1.02f);
	CurY += 24.0f;

	if (Stats)
	{
		HUD->StatPlusButtonRects.Empty();
		HUD->SkillPlusButtonRects.Empty();

		HUD->DrawText(FString::Printf(TEXT("• 角色等级: Lv.%d  |  经验: %d/%d  |  属性点: %d  |  技能点: %d"),
			Stats->CharacterLevel, Stats->CurrentXP, Stats->CharacterLevel * 100,
			Stats->UnassignedStatPoints, Stats->UnassignedSkillPoints),
			FLinearColor(1.0f, 0.9f, 0.45f), LeftX + 12.0f, CurY, nullptr, 0.82f);
		CurY += 20.0f;

		// Attribute rows with interactive [+] buttons
		const FName AttrKeys[] = {
			FName(TEXT("Strength")), FName(TEXT("Perception")), FName(TEXT("Endurance")),
			FName(TEXT("Charisma")), FName(TEXT("Intelligence")), FName(TEXT("Agility")), FName(TEXT("Luck"))
		};
		const int32 AttrVals[] = {
			Stats->Strength, Stats->Perception, Stats->Endurance,
			Stats->Charisma, Stats->Intelligence, Stats->Agility, Stats->Luck
		};
		const FString AttrDescs[] = {
			FString::Printf(TEXT("[S] 力量: %2d (伤害+%.0f | 负重+%.0f)"), Stats->Strength, Stats->GetMeleeDamage(), Stats->GetMaxCarryWeight()),
			FString::Printf(TEXT("[P] 感知: %2d (视听精度 & 识破伪证)"), Stats->Perception),
			FString::Printf(TEXT("[E] 耐力: %2d (生命上限: %.0f HP)"), Stats->Endurance, Stats->GetMaxHealth()),
			FString::Printf(TEXT("[C] 魅力: %2d (口才: %d | 议价: %d)"), Stats->Charisma, Stats->GetSpeech(), Stats->GetBarter()),
			FString::Printf(TEXT("[I] 智力: %2d (战术推演 & 线索研判)"), Stats->Intelligence),
			FString::Printf(TEXT("[A] 敏捷: %2d (行动AP: %.0f | 潜行: %d)"), Stats->Agility, Stats->GetMaxActionPoints(), Stats->GetSneak()),
			FString::Printf(TEXT("[L] 幸运: %2d (暴击率: %.1f%% | 投骰加成)"), Stats->Luck, Stats->GetCriticalChance())
		};

		for (int32 i = 0; i < 7; ++i)
		{
			HUD->DrawText(AttrDescs[i], FLinearColor(0.85f, 0.9f, 0.95f), LeftX + 12.0f, CurY, nullptr, 0.74f);

			if (Stats->UnassignedStatPoints > 0 && AttrVals[i] < 10)
			{
				const float BtnW = 46.0f;
				const float BtnH = 15.0f;
				const float BtnX = LeftX + LeftW - BtnW - 14.0f;
				const float BtnY = CurY + 1.0f;
				const FBox2D BtnBox(FVector2D(BtnX, BtnY), FVector2D(BtnX + BtnW, BtnY + BtnH));
				HUD->StatPlusButtonRects.Add(AttrKeys[i], BtnBox);

				const bool bHov = (HUD->HoveredStatPlusName == AttrKeys[i]);
				HUD->DrawRect(bHov ? FLinearColor(0.95f, 0.75f, 0.15f, 0.95f) : FLinearColor(0.28f, 0.38f, 0.15f, 0.85f), BtnX, BtnY, BtnW, BtnH);
				HUD->DrawText(TEXT("+加点"), FLinearColor::White, BtnX + 6.0f, BtnY + 1.0f, nullptr, 0.68f);
			}
			CurY += 17.0f;
		}

		CurY += 4.0f;
		HUD->DrawLine(LeftX + 12.0f, CurY, LeftX + LeftW - 12.0f, CurY, FLinearColor(0.2f, 0.4f, 0.6f, 0.4f), 1.0f);
		CurY += 6.0f;

		// Skills Section (7 Derived RPG Skills)
		HUD->DrawText(TEXT("◆ 核心派生技能 (7大博弈与探索技能)"), FLinearColor(0.35f, 0.85f, 1.0f), LeftX + 12.0f, CurY, nullptr, 0.80f);
		CurY += 18.0f;

		const FName SkillKeys[] = {
			FName(TEXT("Speech")), FName(TEXT("Barter")), FName(TEXT("Sneak")),
			FName(TEXT("Lockpick")), FName(TEXT("Sleight")), FName(TEXT("Melee")), FName(TEXT("Observation"))
		};
		const TCHAR* SkillChinese[] = {
			TEXT("口才"), TEXT("议价"), TEXT("潜行"), TEXT("开锁"), TEXT("妙手"), TEXT("近战"), TEXT("侦测")
		};

		for (int32 s = 0; s < 7; ++s)
		{
			const int32 SkVal = Stats->GetDerivedSkill(SkillKeys[s]);
			const FString SkStr = FString::Printf(TEXT("• %s (%s): %2d"), SkillChinese[s], *SkillKeys[s].ToString(), SkVal);
			HUD->DrawText(SkStr, FLinearColor(0.80f, 0.90f, 0.85f), LeftX + 12.0f, CurY, nullptr, 0.73f);

			if (Stats->UnassignedSkillPoints > 0 && SkVal < 100)
			{
				const float BtnW = 46.0f;
				const float BtnH = 15.0f;
				const float BtnX = LeftX + LeftW - BtnW - 14.0f;
				const float BtnY = CurY + 1.0f;
				const FBox2D BtnBox(FVector2D(BtnX, BtnY), FVector2D(BtnX + BtnW, BtnY + BtnH));
				HUD->SkillPlusButtonRects.Add(SkillKeys[s], BtnBox);

				const bool bHov = (HUD->HoveredSkillPlusName == SkillKeys[s]);
				HUD->DrawRect(bHov ? FLinearColor(0.2f, 0.85f, 0.45f, 0.95f) : FLinearColor(0.12f, 0.35f, 0.25f, 0.85f), BtnX, BtnY, BtnW, BtnH);
				HUD->DrawText(TEXT("+提升"), FLinearColor::White, BtnX + 6.0f, BtnY + 1.0f, nullptr, 0.68f);
			}
			CurY += 16.0f;
		}

		CurY += 4.0f;
		HUD->DrawLine(LeftX + 12.0f, CurY, LeftX + LeftW - 12.0f, CurY, FLinearColor(0.2f, 0.4f, 0.6f, 0.4f), 1.0f);
		CurY += 6.0f;

		// Carry Weight Meter
		const float MaxW = Stats->GetMaxCarryWeight();
		const float CurW = Stats->CurrentCarryWeight;
		const bool bOver = Stats->IsOverencumbered();

		HUD->DrawText(TEXT("◆ 角色负重状态 (Carry Weight)"), FLinearColor(0.35f, 0.85f, 1.0f), LeftX + 12.0f, CurY, nullptr, 0.88f);
		CurY += 20.0f;

		const float BarX = LeftX + 12.0f;
		const float BarW = 280.0f;
		const float BarH = 14.0f;
		const float Ratio = FMath::Clamp(CurW / FMath::Max(1.0f, MaxW), 0.0f, 1.0f);

		HUD->DrawRect(FLinearColor(0.08f, 0.1f, 0.15f), BarX, CurY, BarW, BarH);
		HUD->DrawRect(bOver ? FLinearColor(1.0f, 0.25f, 0.25f) : FLinearColor(0.3f, 0.85f, 0.45f), BarX, CurY, BarW * Ratio, BarH);
		HUD->DrawLine(BarX, CurY, BarX + BarW, CurY, FLinearColor(0.3f, 0.6f, 0.9f), 1.0f);
		HUD->DrawLine(BarX, CurY + BarH, BarX + BarW, CurY + BarH, FLinearColor(0.3f, 0.6f, 0.9f), 1.0f);

		const FString WeightStr = FString::Printf(TEXT("%.1f / %.1f kg"), CurW, MaxW);
		HUD->DrawText(WeightStr, FLinearColor::White, BarX + BarW + 10.0f, CurY - 1.0f, nullptr, 0.82f);
		CurY += 22.0f;

		if (bOver)
		{
			HUD->DrawText(TEXT("【已超重！移动降为步行 · 禁止起跳 (按[R]可丢弃)】"), FLinearColor(1.0f, 0.35f, 0.35f), LeftX + 12.0f, CurY, nullptr, 0.78f);
		}
		else
		{
			HUD->DrawText(TEXT("【负重健康 · 动作自如 · 全速奔跑】"), FLinearColor(0.4f, 1.0f, 0.55f), LeftX + 12.0f, CurY, nullptr, 0.78f);
		}
		CurY += 24.0f;

		// Bounty Status
		int32 GuardBounty = 0;
		if (GM && GM->WorldState)
		{
			if (int32* BVal = GM->WorldState->BountyLedger.Find(FName(TEXT("Player"))))
			{
				GuardBounty = *BVal;
			}
		}

		if (GuardBounty > 0)
		{
			HUD->DrawText(FString::Printf(TEXT("【通缉状态 · 守卫悬赏: %d 金币 (遇哨卫盘查)】"), GuardBounty),
				FLinearColor(1.0f, 0.3f, 0.3f), LeftX + 12.0f, CurY, nullptr, 0.85f);
		}
		else
		{
			HUD->DrawText(TEXT("【全城清白之身 · 无犯罪悬赏登记】"), FLinearColor(0.45f, 0.9f, 1.0f), LeftX + 12.0f, CurY, nullptr, 0.82f);
		}
	}

	// 3. Right Column: Inventory Items List (Width: 460px)
	const float RightX = LeftX + LeftW + 18.0f;
	const float RightW = ModalW - LeftW - 54.0f;

	HUD->DrawRect(FLinearColor(0.015f, 0.020f, 0.032f, 0.92f), RightX, BodyY, RightW, 420.0f);
	HUD->DrawLine(RightX, BodyY, RightX + RightW, BodyY, GoldBorder, 1.2f);

	float ItemY = BodyY + 10.0f;
	HUD->DrawText(TEXT("随身物品清单"), GoldTitle, RightX + 12.0f, ItemY, nullptr, 1.02f);
	ItemY += 24.0f;

	HUD->InventoryDropButtonRects.Empty();
	HUD->InventoryUseButtonRects.Empty();

	if (Inv && Inv->Stacks.Num() > 0)
	{
		HUD->InventoryUseButtonRects.Init(FBox2D(), Inv->Stacks.Num());

		for (int32 i = 0; i < Inv->Stacks.Num(); ++i)
		{
			const FCWItemStack& Stack = Inv->Stacks[i];
			const float RowH = 36.0f;
			const float RowX = RightX + 8.0f;
			const float RowW = RightW - 16.0f;

			const bool bItemHovered = (HUD->HoveredDropItemIndex == i || HUD->HoveredUseItemIndex == i);
			const FLinearColor RowBgCol = bItemHovered ? FLinearColor(0.06f, 0.11f, 0.18f, 0.95f) : FLinearColor(0.04f, 0.07f, 0.12f, 0.85f);
			HUD->DrawRect(RowBgCol, RowX, ItemY, RowW, RowH);

			if (bItemHovered)
			{
				HUD->DrawLine(RowX, ItemY, RowX + RowW, ItemY, FLinearColor(0.35f, 0.7f, 1.0f, 0.5f), 1.0f);
				HUD->DrawLine(RowX, ItemY + RowH, RowX + RowW, ItemY + RowH, FLinearColor(0.35f, 0.7f, 1.0f, 0.5f), 1.0f);
			}

			const FString ItemNameStr = FCWItemUtils::GetItemDisplayName(Stack.ItemID).ToString();

			const FString NameLabel = FString::Printf(TEXT("• %s  x%d"), *ItemNameStr, Stack.Count);
			HUD->DrawText(NameLabel, FLinearColor::White, RowX + 8.0f, ItemY + 9.0f, nullptr, 0.85f);

			const FString DetailLabel = FString::Printf(TEXT("%.1f kg | %d 金币"), Stack.UnitWeight * Stack.Count, Stack.UnitValue * Stack.Count);
			HUD->DrawText(DetailLabel, FLinearColor(0.7f, 0.8f, 0.9f), RowX + 175.0f, ItemY + 10.0f, nullptr, 0.78f);

			// Interactive Drop Button [丢弃] on the far right
			const float DropBtnW = 56.0f;
			const float DropBtnH = 24.0f;
			const float DropBtnX = RowX + RowW - DropBtnW - 8.0f;
			const float DropBtnY = ItemY + 6.0f;

			HUD->InventoryDropButtonRects.Add(FBox2D(FVector2D(DropBtnX, DropBtnY), FVector2D(DropBtnX + DropBtnW, DropBtnY + DropBtnH)));

			const bool bDropHovered = (HUD->HoveredDropItemIndex == i);
			const FLinearColor DropBtnBgCol = bDropHovered ? FLinearColor(0.85f, 0.32f, 0.18f, 0.95f) : FLinearColor(0.18f, 0.28f, 0.42f, 0.85f);
			HUD->DrawRect(DropBtnBgCol, DropBtnX, DropBtnY, DropBtnW, DropBtnH);
			HUD->DrawLine(DropBtnX, DropBtnY, DropBtnX + DropBtnW, DropBtnY, FLinearColor(0.4f, 0.7f, 1.0f, 0.5f), 1.0f);
			HUD->DrawLine(DropBtnX, DropBtnY + DropBtnH, DropBtnX + DropBtnW, DropBtnY + DropBtnH, FLinearColor(0.4f, 0.7f, 1.0f, 0.5f), 1.0f);
			HUD->DrawText(TEXT("丢弃"), FLinearColor::White, DropBtnX + 14.0f, DropBtnY + 5.0f, nullptr, 0.78f);

			float LeftAnchorX = DropBtnX;

			// Interactive Use Button [使用] for consumables OR [阅读] for readable documents
			const bool bIsConsumable = (Stack.ItemID == FName(TEXT("Item_Potion_Health")) ||
				Stack.ItemID == FName(TEXT("item_potion_health")) ||
				Stack.ItemID == FName(TEXT("Item_Ration")) ||
				Stack.ItemID == FName(TEXT("item_ration")));

			const bool bIsReadable = (Stack.ItemID == FName(TEXT("Item_KunishLedger")) ||
				Stack.ItemID == FName(TEXT("Clue_Secret_Ledger")) ||
				Stack.ItemID == FName(TEXT("Item_DebtContract")) ||
				Stack.ItemID == FName(TEXT("Item_TownClearance")) ||
				Stack.ItemID == FName(TEXT("Item_PassagePermit")));

			if (bIsConsumable || bIsReadable)
			{
				const float UseBtnW = 56.0f;
				const float UseBtnH = 24.0f;
				const float UseBtnX = DropBtnX - UseBtnW - 6.0f;
				const float UseBtnY = ItemY + 6.0f;

				HUD->InventoryUseButtonRects[i] = FBox2D(FVector2D(UseBtnX, UseBtnY), FVector2D(UseBtnX + UseBtnW, UseBtnY + UseBtnH));

				const bool bUseHovered = (HUD->HoveredUseItemIndex == i);
				const FLinearColor UseBtnBgCol = bIsReadable ?
					(bUseHovered ? FLinearColor(0.95f, 0.75f, 0.2f, 0.95f) : FLinearColor(0.48f, 0.35f, 0.12f, 0.85f)) :
					(bUseHovered ? FLinearColor(0.2f, 0.75f, 0.35f, 0.95f) : FLinearColor(0.12f, 0.45f, 0.22f, 0.85f));
				HUD->DrawRect(UseBtnBgCol, UseBtnX, UseBtnY, UseBtnW, UseBtnH);
				HUD->DrawLine(UseBtnX, UseBtnY, UseBtnX + UseBtnW, UseBtnY, FLinearColor(0.4f, 0.7f, 1.0f, 0.5f), 1.0f);
				HUD->DrawLine(UseBtnX, UseBtnY + UseBtnH, UseBtnX + UseBtnW, UseBtnY + UseBtnH, FLinearColor(0.4f, 0.7f, 1.0f, 0.5f), 1.0f);
				HUD->DrawText(bIsReadable ? TEXT("阅读") : TEXT("使用"), FLinearColor::White, UseBtnX + 14.0f, UseBtnY + 5.0f, nullptr, 0.78f);

				LeftAnchorX = UseBtnX;
			}

			// Stolen Badge (to the left of the use/drop buttons)
			if (Stack.bIsStolen)
			{
				const float BadgeW = 76.0f;
				const float BadgeH = 22.0f;
				const float BadgeX = LeftAnchorX - BadgeW - 8.0f;
				const float BadgeY = ItemY + 7.0f;

				HUD->DrawRect(FLinearColor(0.7f, 0.15f, 0.15f, 0.9f), BadgeX, BadgeY, BadgeW, BadgeH);
				HUD->DrawText(TEXT("[红标赃物]"), FLinearColor::White, BadgeX + 6.0f, BadgeY + 4.0f, nullptr, 0.72f);
			}

			ItemY += RowH + 6.0f;
		}
	}
	else
	{
		HUD->DrawText(TEXT("(行囊中空空如也，可在场景中准心对准物品按 [E] 拾取)"),
			FLinearColor(0.6f, 0.65f, 0.7f), RightX + 16.0f, ItemY + 20.0f, nullptr, 0.8f);
	}

	// 4. Footer Hint
	HUD->DrawText(TEXT("• 提示: 点击物品右侧 [丢弃] 可将其掷回现实场景 | 移动时按 [R] 快捷抛掷 | 点击右上角 [✕ 关闭] 或按 [I/Esc] 恢复自由移动"),
		FLinearColor(0.45f, 0.75f, 1.0f, 0.9f), ModalX + 20.0f, ModalY + ModalH - 18.0f, nullptr, 0.75f);
}


void UCWHUDInventoryOverlay::OpenDocumentReader(ACWHUD* HUD, const FText& InTitle, const FText& InBody)
{
	if (!HUD) { return; }

	HUD->bIsReadingDocument = true;
	HUD->ActiveDocumentTitle = InTitle;
	HUD->ActiveDocumentBody = InBody;

	if (APlayerController* PC = HUD->GetOwningPlayerController())
	{
		PC->bShowMouseCursor = true;
		PC->bEnableClickEvents = true;
		PC->bEnableMouseOverEvents = true;
		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(InputMode);
	}
}


void UCWHUDInventoryOverlay::CloseDocumentReader(ACWHUD* HUD)
{
	if (!HUD) { return; }

	HUD->bIsReadingDocument = false;
	HUD->bDocumentCloseHovered = false;
	HUD->LastUIClosedTime = FPlatformTime::Seconds();

	if (APlayerController* PC = HUD->GetOwningPlayerController())
	{
		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PC->GetPawn()))
		{
			PlayerChar->NotifyUIClosed();
		}

		if (HUD->bIsInventoryActive)
		{
			PC->bShowMouseCursor = true;
			PC->bEnableClickEvents = true;
			PC->bEnableMouseOverEvents = true;
			FInputModeGameAndUI InputMode;
			InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			InputMode.SetHideCursorDuringCapture(false);
			PC->SetInputMode(InputMode);
		}
		else
		{
			PC->bShowMouseCursor = false;
			FInputModeGameOnly InputMode;
			PC->SetInputMode(InputMode);
		}
	}
}


void UCWHUDInventoryOverlay::DrawDocumentReaderModal(ACWHUD* HUD, float ScreenWidth, float ScreenHeight)
{
	if (!HUD) { return; }

	if (!HUD->bIsReadingDocument) return;

	const float ModalW = 740.0f;
	const float ModalH = 500.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	// Backdrop shadow
	HUD->DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.80f), ModalX + 8.0f, ModalY + 8.0f, ModalW, ModalH);
	HUD->DrawRect(FLinearColor(0.10f, 0.08f, 0.06f, 0.98f), ModalX, ModalY, ModalW, ModalH);
	// Antique parchment texture background
	HUD->DrawRect(FLinearColor(0.92f, 0.87f, 0.74f, 0.95f), ModalX + 6.0f, ModalY + 6.0f, ModalW - 12.0f, ModalH - 12.0f);

	// Antique border
	HUD->DrawLine(ModalX + 6.0f, ModalY + 6.0f, ModalX + ModalW - 6.0f, ModalY + 6.0f, FLinearColor(0.55f, 0.38f, 0.18f, 0.95f), 3.0f);
	HUD->DrawLine(ModalX + 6.0f, ModalY + ModalH - 6.0f, ModalX + ModalW - 6.0f, ModalY + ModalH - 6.0f, FLinearColor(0.55f, 0.38f, 0.18f, 0.95f), 3.0f);
	HUD->DrawLine(ModalX + 6.0f, ModalY + 6.0f, ModalX + 6.0f, ModalY + ModalH - 6.0f, FLinearColor(0.55f, 0.38f, 0.18f, 0.95f), 3.0f);
	HUD->DrawLine(ModalX + ModalW - 6.0f, ModalY + 6.0f, ModalX + ModalW - 6.0f, ModalY + ModalH - 6.0f, FLinearColor(0.55f, 0.38f, 0.18f, 0.95f), 3.0f);

	// Header Seal Banner
	HUD->DrawText(HUD->ActiveDocumentTitle.ToString(), FLinearColor(0.28f, 0.12f, 0.05f), ModalX + 28.0f, ModalY + 22.0f, nullptr, 1.15f);
	if (UWorld* World = HUD->GetWorld())
	{
		for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
		{
			if (ACWNPCCharacter* NPC = *It)
			{
				if (!NPC->IsDead() && NPC->GetCWAIController() && NPC->GetCWAIController()->GetAlertLevel() == ECWAlertLevel::Hostile)
				{
					HUD->DrawText(TEXT("⚠ 附近存在敌对威胁，请留意自身安全"), FLinearColor(0.75f, 0.10f, 0.10f), ModalX + ModalW - 285.0f, ModalY + 26.0f, nullptr, 0.82f);
					break;
				}
			}
		}
	}
	HUD->DrawLine(ModalX + 28.0f, ModalY + 54.0f, ModalX + ModalW - 28.0f, ModalY + 54.0f, FLinearColor(0.55f, 0.38f, 0.18f, 0.8f), 1.5f);

	// Auto-measure wrapped lines so tall decrees/letters never clip or touch bottom Close button
	TArray<FString> BodyLines;
	HUD->ActiveDocumentBody.ToString().ParseIntoArrayLines(BodyLines);
	const float WrapWidth = ModalW - 64.0f;
	const float LineH = 22.0f;
	float TextY = ModalY + 68.0f;
	const float MaxBottomY = ModalY + ModalH - 68.0f;
	for (const FString& LineStr : BodyLines)
	{
		if (TextY > MaxBottomY)
		{
			break;
		}
		if (LineStr.IsEmpty())
		{
			TextY += 10.0f;
			continue;
		}
		const int32 WrappedCount = HUD->DrawWrappedText(LineStr, FLinearColor(0.18f, 0.12f, 0.07f), ModalX + 32.0f, TextY, WrapWidth, LineH, 0.88f);
		TextY += (FMath::Max(1, WrappedCount) * LineH) + 6.0f;
	}

	// Close Button [✕ 关闭阅读 (Esc)] / [✕ 放回行囊 (Esc)]
	const float CloseW = 180.0f;
	const float CloseH = 38.0f;
	const float CloseX = ModalX + (ModalW - CloseW) * 0.5f;
	const float CloseY = ModalY + ModalH - CloseH - 20.0f;
	HUD->DocumentCloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FLinearColor CloseBgCol = HUD->bDocumentCloseHovered ? FLinearColor(0.85f, 0.25f, 0.18f, 0.95f) : FLinearColor(0.38f, 0.24f, 0.12f, 0.9f);
	HUD->DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	HUD->DrawLine(CloseX, CloseY, CloseX + CloseW, CloseY, FLinearColor(0.55f, 0.38f, 0.18f, 0.8f), 1.5f);
	HUD->DrawLine(CloseX, CloseY + CloseH, CloseX + CloseW, CloseY + CloseH, FLinearColor(0.55f, 0.38f, 0.18f, 0.8f), 1.5f);
	HUD->DrawLine(CloseX, CloseY, CloseX, CloseY + CloseH, FLinearColor(0.55f, 0.38f, 0.18f, 0.8f), 1.5f);
	HUD->DrawLine(CloseX + CloseW, CloseY, CloseX + CloseW, CloseY + CloseH, FLinearColor(0.55f, 0.38f, 0.18f, 0.8f), 1.5f);

	const FString CloseLabel = HUD->bIsInventoryActive ? TEXT("✕ 放回行囊 [Esc]") : TEXT("✕ 关闭阅读 [Esc]");
	HUD->DrawText(CloseLabel, FLinearColor(0.96f, 0.94f, 0.88f), CloseX + 22.0f, CloseY + 10.0f, nullptr, 0.85f);
}
