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
#include "SpecialStatsComponent.h"
#include "InteractionFlowDispatcher.h"
#include "WorldSimulation.h"
#include "WorldState.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameplayTagContainer.h"

void ACWHUD::ToggleInventory()
{
	if (bIsInventoryActive)
	{
		CloseInventory();
	}
	else
	{
		OpenInventory();
	}
}

void ACWHUD::OpenInventory()
{
	if (bIsDialogueActive)
	{
		return;
	}

	CloseAllModalStates();
	bIsInventoryActive = true;
	bCloseButtonHovered = false;

	// Seamless inventory modal - world ticks smoothly without pause stutter

	if (APlayerController* PC = GetOwningPlayerController())
	{
		PC->bShowMouseCursor = true;
		PC->bEnableClickEvents = true;
		PC->bEnableMouseOverEvents = true;

		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(InputMode);

		// 现代化 UMG 控件托管与装配
		if (InventoryWidgetClass)
		{
			if (!ActiveInventoryWidget)
			{
				ActiveInventoryWidget = CreateWidget<UCWInventoryWidget>(PC, InventoryWidgetClass);
			}
			if (ActiveInventoryWidget)
			{
				if (!ActiveInventoryWidget->IsInViewport())
				{
					ActiveInventoryWidget->AddToViewport(10);
				}
				ActiveInventoryWidget->OnModalOpened();
			}
		}
	}
}

void ACWHUD::DropInventoryItem(int32 ItemIndex)
{
	UWorld* World = GetWorld();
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
	FItemStackContainer* Inv = GM->WorldState->Containers.Find(PlayerInvID);
	if (!Inv || !Inv->Stacks.IsValidIndex(ItemIndex))
	{
		return;
	}

	const FItemStack DroppedStack = Inv->Stacks[ItemIndex];
	const FName ItemID = DroppedStack.ItemID;
	const bool bStolen = DroppedStack.bIsStolen;
	const FName OriginalOwner = DroppedStack.OriginalOwnerID;

	APlayerController* PC = GetOwningPlayerController();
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
	USpecialStatsComponent* Stats = Pawn->FindComponentByClass<USpecialStatsComponent>();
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

void ACWHUD::UseInventoryItem(int32 ItemIndex)
{
	UWorld* World = GetWorld();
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
	FItemStackContainer* Inv = GM->WorldState->Containers.Find(PlayerInvID);
	if (!Inv || !Inv->Stacks.IsValidIndex(ItemIndex))
	{
		return;
	}

	const FItemStack StackToUse = Inv->Stacks[ItemIndex];
	const FName ItemID = StackToUse.ItemID;

	APlayerController* PC = GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}

	USpecialStatsComponent* Stats = Pawn->FindComponentByClass<USpecialStatsComponent>();
	if (!Stats)
	{
		return;
	}

	// 1. Check consumable type and apply status effect
	bool bConsumed = false;
	FString ConsumedMsg;

	if (ItemID == FName(TEXT("Item_Potion_Health")) || ItemID == FName(TEXT("item_potion_health")))
	{
		const float MaxHP = Stats->GetMaxHealth();
		if (Stats->CurrentHealth >= MaxHP)
		{
			ShowNotification(TEXT("【使用提示】生命值已处于满值状态，无需饮用药水。"), FLinearColor(1.0f, 0.85f, 0.3f), 3.0f);
			return;
		}

		const float HealAmount = 50.0f;
		Stats->CurrentHealth = FMath::Clamp(Stats->CurrentHealth + HealAmount, 0.0f, MaxHP);
		bConsumed = true;
		ConsumedMsg = FString::Printf(TEXT("【药剂使用】饮用了金创药水，恢复了 %.0f 点生命值！(当前 HP: %.0f/%.0f)"), HealAmount, Stats->CurrentHealth, MaxHP);

		AddFloatingDamage(HealAmount, true, Pawn->GetActorLocation() + FVector(0.f, 0.f, 40.0f));
	}
	else if (ItemID == FName(TEXT("Item_Ration")) || ItemID == FName(TEXT("item_ration")))
	{
		const float MaxAP = Stats->GetMaxActionPoints();
		if (Stats->CurrentActionPoints >= MaxAP)
		{
			ShowNotification(TEXT("【使用提示】行动力处于充沛状态，无需进食。"), FLinearColor(1.0f, 0.85f, 0.3f), 3.0f);
			return;
		}

		const float RestoreAmount = 40.0f;
		Stats->CurrentActionPoints = FMath::Clamp(Stats->CurrentActionPoints + RestoreAmount, 0.0f, MaxAP);
		bConsumed = true;
		ConsumedMsg = FString::Printf(TEXT("【补给食用】食用了干粮便当，补充了 %.0f 点行动力！(当前 AP: %.0f/%.0f)"), RestoreAmount, Stats->CurrentActionPoints, MaxAP);
	}
	else if (ItemID == FName(TEXT("Item_KunishLedger")) || ItemID == FName(TEXT("Clue_Secret_Ledger")) || ItemID == FName(TEXT("Item_DebtContract")))
	{
		OpenDocumentReader(
			FText::FromString(TEXT("【库尼什的隐秘欠据账本】")),
			FText::FromString(TEXT(
				"【债务凭据与抵押契约】\n\n"
				"立字据人：木工 库尼什\n"
				"兹欠东市行会商人哈根白银二十两，约定麦收之月归还本息。\n"
				"因手头紧迫逾期未付，特以工坊全套刨锯铁具、北门哨卡备用锁匙一枚作为抵押押于哈根处……\n\n"
				"附言密记：『北门哨卫马库斯喜饮黑麦烧酒，入夜第二巡查时常打瞌睡，持有铜匙者轻推门闩即可出入……』\n\n"
				"证人画押：斯卡利茨木匠 库尼什\n"
				"（物证评定：具有极高交涉把柄价值，可令木工恐慌求饶或向治安官告发）"
			))
		);
		if (GM->WorldSimulation)
		{
			GM->WorldSimulation->AddGlobalFact(FSemanticEntry::MakeClue(
				FName(TEXT("Clue_Secret_Ledger")), FText::FromString(TEXT("库尼什的隐秘欠据账本")),
				FGameplayTag::RequestGameplayTag(TEXT("Clue.Theft"), false),
				FName(TEXT("NPC_Kunesh")), FGameplayTag::RequestGameplayTag(TEXT("Act.Debt.Overdue"), false),
				FName(TEXT("Item_DebtContract")), FGameplayTag::RequestGameplayTag(TEXT("Mod.Confidential"), false), 25));
		}
		ShowNotification(TEXT("【阅读线索】你仔细研读了秘密账本，获得了关于木工债务与北门铜匙的因果把柄！"), FLinearColor(0.2f, 0.9f, 0.4f), 3.5f);
		return;
	}
	else if (ItemID == FName(TEXT("Item_TownClearance")) || ItemID == FName(TEXT("Item_PassagePermit")))
	{
		OpenDocumentReader(
			FText::FromString(TEXT("【城镇公堂特别通行手谕】")),
			FText::FromString(TEXT(
				"【斯卡利茨城镇执政司 通行教谕】\n\n"
				"奉城镇治安官拉迪姆·冯·斯卡利茨阁下之命：\n\n"
				"兹证明手谕持有者受命执行城镇特别公务。城镇四方守卫队、北门哨卡及巡逻哨兵，"
				"凡遇执此手谕者，应予立即放行，免受通缉搜检，并提供一切必要便利。\n\n"
				"阻挠此手谕者，按公堂抗令罪严惩不贷！\n\n"
				"签发人：城镇治安官 拉迪姆·冯·斯卡利茨（公堂火漆金印）\n"
				"（官方凭证：出示给北门守卫马库斯即可依法直接放行通行）"
			))
		);
		if (GM->WorldSimulation)
		{
			GM->WorldSimulation->AddGlobalFact(FSemanticEntry::MakeItem(
				FName(TEXT("Item_PassagePermit")), FText::FromString(TEXT("治安官公堂通行手谕")),
				FGameplayTag::RequestGameplayTag(TEXT("Item.Official"), false),
				FName(TEXT("NPC_Radim")), FGameplayTag::RequestGameplayTag(TEXT("Act.Permit.Issued"), false),
				FName(TEXT("Item_PassagePermit")), FGameplayTag::RequestGameplayTag(TEXT("Mod.Official"), false), 30));
		}
		ShowNotification(TEXT("【阅读手谕】你阅读了治安官公堂通行手谕，确信凭借此物可通行全城！"), FLinearColor(0.2f, 0.85f, 1.0f), 3.5f);
		return;
	}
	else
	{
		ShowNotification(FString::Printf(TEXT("【使用提示】%s 不是可直接消耗或阅读的物品。"), *ItemID.ToString()), FLinearColor(0.8f, 0.8f, 0.8f), 3.0f);
		return;
	}

	if (bConsumed)
	{
		// Deduct 1 item stack from single-writer simulation
		GM->WorldSimulation->RemoveItemStack(PlayerInvID, ItemID, 1);

		// Recalculate carry weight
		if (FItemStackContainer* UpdatedInv = GM->WorldState->Containers.Find(PlayerInvID))
		{
			Stats->RecalculateCarryWeight(UpdatedInv->Stacks);
		}

		if (ACWCharacter* AIChar = Cast<ACWCharacter>(Pawn))
		{
			AIChar->UpdateMovementConstraints();
		}

		ShowNotification(ConsumedMsg, FLinearColor(0.25f, 1.0f, 0.45f), 4.5f);
		UE_LOG(LogCW, Log, TEXT("[Inventory] Player consumed 1x %s. %s"), *ItemID.ToString(), *ConsumedMsg);
	}
}

void ACWHUD::CloseInventory()
{
	bIsInventoryActive = false;
	bCloseButtonHovered = false;

	if (ActiveInventoryWidget && ActiveInventoryWidget->IsInViewport())
	{
		ActiveInventoryWidget->OnModalClosed();
		ActiveInventoryWidget->RemoveFromParent();
	}

	LastUIClosedTime = FPlatformTime::Seconds();
	if (APlayerController* MyPC = GetOwningPlayerController())
	{
		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(MyPC->GetPawn()))
		{
			PlayerChar->NotifyUIClosed();
		}
	}

	if (APlayerController* PC = GetOwningPlayerController())
	{
		PC->bShowMouseCursor = false;
		FInputModeGameOnly InputMode;
		PC->SetInputMode(InputMode);
	}
}

void ACWHUD::DrawCharacterInventoryModal(float ScreenWidth, float ScreenHeight)
{
	// 若存在处于视口中的现代 UMG 控件，直接旁路穿透，彻底消除过时 Canvas 绘制消耗与冲突
	if (ActiveInventoryWidget && ActiveInventoryWidget->IsInViewport())
	{
		return;
	}

	const float ModalW = 940.0f;
	const float ModalH = 520.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	// Backdrop shadow & body
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.70f), ModalX + 6.0f, ModalY + 6.0f, ModalW, ModalH);
	DrawRect(FLinearColor(0.03f, 0.05f, 0.085f, 0.98f), ModalX, ModalY, ModalW, ModalH);

	// Outer borders
	DrawLine(ModalX, ModalY, ModalX + ModalW, ModalY, FLinearColor(0.2f, 0.65f, 0.95f, 0.9f), 2.0f);
	DrawLine(ModalX, ModalY + ModalH, ModalX + ModalW, ModalY + ModalH, FLinearColor(0.2f, 0.65f, 0.95f, 0.9f), 2.0f);
	DrawLine(ModalX, ModalY, ModalX, ModalY + ModalH, FLinearColor(0.2f, 0.65f, 0.95f, 0.9f), 2.0f);
	DrawLine(ModalX + ModalW, ModalY, ModalX + ModalW, ModalY + ModalH, FLinearColor(0.2f, 0.65f, 0.95f, 0.9f), 2.0f);

	// 1. Header Banner
	const float HeaderH = 40.0f;
	DrawRect(FLinearColor(0.06f, 0.10f, 0.18f, 0.98f), ModalX, ModalY, ModalW, HeaderH);
	DrawLine(ModalX, ModalY + HeaderH, ModalX + ModalW, ModalY + HeaderH, FLinearColor(0.25f, 0.6f, 0.9f, 0.8f), 1.5f);

	DrawText(TEXT("【角色属性档案与行囊清单】 (SPECIAL System & Carry Weight)"),
		FLinearColor(1.0f, 0.88f, 0.35f), ModalX + 18.0f, ModalY + 10.0f, nullptr, 1.05f);

	// Close Button [✕ 关闭]
	const float CloseW = 84.0f;
	const float CloseH = 26.0f;
	const float CloseX = ModalX + ModalW - CloseW - 14.0f;
	const float CloseY = ModalY + 7.0f;
	CloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FLinearColor CloseBgCol = bCloseButtonHovered ? FLinearColor(0.85f, 0.2f, 0.2f, 0.9f) : FLinearColor(0.15f, 0.22f, 0.32f, 0.8f);
	DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	DrawText(TEXT("✕ 关闭 [I/Esc]"), FLinearColor::White, CloseX + 8.0f, CloseY + 5.0f, nullptr, 0.75f);

	// Fetch Player Stats & Inventory
	APlayerController* PC = GetOwningPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	USpecialStatsComponent* Stats = Pawn ? Pawn->FindComponentByClass<USpecialStatsComponent>() : nullptr;

	UWorld* World = GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	FItemStackContainer* Inv = (GM && GM->WorldState) ? GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))) : nullptr;

	if (Stats && Inv)
	{
		Stats->RecalculateCarryWeight(Inv->Stacks);
	}

	// 2. Left Column: SPECIAL Attributes & Survival Derived Stats (Width: 420px)
	const float LeftX = ModalX + 18.0f;
	const float LeftW = 420.0f;
	const float BodyY = ModalY + 52.0f;

	DrawRect(FLinearColor(0.02f, 0.035f, 0.065f, 0.92f), LeftX, BodyY, LeftW, 420.0f);
	DrawLine(LeftX, BodyY, LeftX + LeftW, BodyY, FLinearColor(0.2f, 0.45f, 0.7f, 0.5f), 1.0f);

	float CurY = BodyY + 10.0f;
	DrawText(TEXT("◆ SPECIAL 核心属性与生存衍生"), FLinearColor(0.35f, 0.85f, 1.0f), LeftX + 12.0f, CurY, nullptr, 0.95f);
	CurY += 24.0f;

	if (Stats)
	{
		StatPlusButtonRects.Empty();
		SkillPlusButtonRects.Empty();

		DrawText(FString::Printf(TEXT("• 角色等级: Lv.%d  |  经验: %d/%d  |  属性点: %d  |  技能点: %d"),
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
			DrawText(AttrDescs[i], FLinearColor(0.85f, 0.9f, 0.95f), LeftX + 12.0f, CurY, nullptr, 0.74f);

			if (Stats->UnassignedStatPoints > 0 && AttrVals[i] < 10)
			{
				const float BtnW = 46.0f;
				const float BtnH = 15.0f;
				const float BtnX = LeftX + LeftW - BtnW - 14.0f;
				const float BtnY = CurY + 1.0f;
				const FBox2D BtnBox(FVector2D(BtnX, BtnY), FVector2D(BtnX + BtnW, BtnY + BtnH));
				StatPlusButtonRects.Add(AttrKeys[i], BtnBox);

				const bool bHov = (HoveredStatPlusName == AttrKeys[i]);
				DrawRect(bHov ? FLinearColor(0.95f, 0.75f, 0.15f, 0.95f) : FLinearColor(0.28f, 0.38f, 0.15f, 0.85f), BtnX, BtnY, BtnW, BtnH);
				DrawText(TEXT("+加点"), FLinearColor::White, BtnX + 6.0f, BtnY + 1.0f, nullptr, 0.68f);
			}
			CurY += 17.0f;
		}

		CurY += 4.0f;
		DrawLine(LeftX + 12.0f, CurY, LeftX + LeftW - 12.0f, CurY, FLinearColor(0.2f, 0.4f, 0.6f, 0.4f), 1.0f);
		CurY += 6.0f;

		// Skills Section (7 Derived RPG Skills)
		DrawText(TEXT("◆ 核心派生技能 (7大博弈与探索技能)"), FLinearColor(0.35f, 0.85f, 1.0f), LeftX + 12.0f, CurY, nullptr, 0.80f);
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
			DrawText(SkStr, FLinearColor(0.80f, 0.90f, 0.85f), LeftX + 12.0f, CurY, nullptr, 0.73f);

			if (Stats->UnassignedSkillPoints > 0 && SkVal < 100)
			{
				const float BtnW = 46.0f;
				const float BtnH = 15.0f;
				const float BtnX = LeftX + LeftW - BtnW - 14.0f;
				const float BtnY = CurY + 1.0f;
				const FBox2D BtnBox(FVector2D(BtnX, BtnY), FVector2D(BtnX + BtnW, BtnY + BtnH));
				SkillPlusButtonRects.Add(SkillKeys[s], BtnBox);

				const bool bHov = (HoveredSkillPlusName == SkillKeys[s]);
				DrawRect(bHov ? FLinearColor(0.2f, 0.85f, 0.45f, 0.95f) : FLinearColor(0.12f, 0.35f, 0.25f, 0.85f), BtnX, BtnY, BtnW, BtnH);
				DrawText(TEXT("+提升"), FLinearColor::White, BtnX + 6.0f, BtnY + 1.0f, nullptr, 0.68f);
			}
			CurY += 16.0f;
		}

		CurY += 4.0f;
		DrawLine(LeftX + 12.0f, CurY, LeftX + LeftW - 12.0f, CurY, FLinearColor(0.2f, 0.4f, 0.6f, 0.4f), 1.0f);
		CurY += 6.0f;

		// Carry Weight Meter
		const float MaxW = Stats->GetMaxCarryWeight();
		const float CurW = Stats->CurrentCarryWeight;
		const bool bOver = Stats->IsOverencumbered();

		DrawText(TEXT("◆ 角色负重状态 (Carry Weight)"), FLinearColor(0.35f, 0.85f, 1.0f), LeftX + 12.0f, CurY, nullptr, 0.88f);
		CurY += 20.0f;

		const float BarX = LeftX + 12.0f;
		const float BarW = 280.0f;
		const float BarH = 14.0f;
		const float Ratio = FMath::Clamp(CurW / FMath::Max(1.0f, MaxW), 0.0f, 1.0f);

		DrawRect(FLinearColor(0.08f, 0.1f, 0.15f), BarX, CurY, BarW, BarH);
		DrawRect(bOver ? FLinearColor(1.0f, 0.25f, 0.25f) : FLinearColor(0.3f, 0.85f, 0.45f), BarX, CurY, BarW * Ratio, BarH);
		DrawLine(BarX, CurY, BarX + BarW, CurY, FLinearColor(0.3f, 0.6f, 0.9f), 1.0f);
		DrawLine(BarX, CurY + BarH, BarX + BarW, CurY + BarH, FLinearColor(0.3f, 0.6f, 0.9f), 1.0f);

		const FString WeightStr = FString::Printf(TEXT("%.1f / %.1f kg"), CurW, MaxW);
		DrawText(WeightStr, FLinearColor::White, BarX + BarW + 10.0f, CurY - 1.0f, nullptr, 0.82f);
		CurY += 22.0f;

		if (bOver)
		{
			DrawText(TEXT("【已超重！移动降为步行 · 禁止起跳 (按[R]可丢弃)】"), FLinearColor(1.0f, 0.35f, 0.35f), LeftX + 12.0f, CurY, nullptr, 0.78f);
		}
		else
		{
			DrawText(TEXT("【负重健康 · 动作自如 · 全速奔跑】"), FLinearColor(0.4f, 1.0f, 0.55f), LeftX + 12.0f, CurY, nullptr, 0.78f);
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
			DrawText(FString::Printf(TEXT("【通缉状态 · 守卫悬赏: %d 金币 (遇哨卫盘查)】"), GuardBounty),
				FLinearColor(1.0f, 0.3f, 0.3f), LeftX + 12.0f, CurY, nullptr, 0.85f);
		}
		else
		{
			DrawText(TEXT("【全城清白之身 · 无犯罪悬赏登记】"), FLinearColor(0.45f, 0.9f, 1.0f), LeftX + 12.0f, CurY, nullptr, 0.82f);
		}
	}

	// 3. Right Column: Inventory Items List (Width: 460px)
	const float RightX = LeftX + LeftW + 18.0f;
	const float RightW = ModalW - LeftW - 54.0f;

	DrawRect(FLinearColor(0.02f, 0.035f, 0.065f, 0.92f), RightX, BodyY, RightW, 420.0f);
	DrawLine(RightX, BodyY, RightX + RightW, BodyY, FLinearColor(0.2f, 0.45f, 0.7f, 0.5f), 1.0f);

	float ItemY = BodyY + 10.0f;
	DrawText(TEXT("◆ 随身物品清单 (Player_Inventory)"), FLinearColor(0.35f, 0.85f, 1.0f), RightX + 12.0f, ItemY, nullptr, 0.95f);
	ItemY += 24.0f;

	InventoryDropButtonRects.Empty();
	InventoryUseButtonRects.Empty();

	if (Inv && Inv->Stacks.Num() > 0)
	{
		InventoryUseButtonRects.Init(FBox2D(), Inv->Stacks.Num());

		for (int32 i = 0; i < Inv->Stacks.Num(); ++i)
		{
			const FItemStack& Stack = Inv->Stacks[i];
			const float RowH = 36.0f;
			const float RowX = RightX + 8.0f;
			const float RowW = RightW - 16.0f;

			const bool bItemHovered = (HoveredDropItemIndex == i || HoveredUseItemIndex == i);
			const FLinearColor RowBgCol = bItemHovered ? FLinearColor(0.06f, 0.11f, 0.18f, 0.95f) : FLinearColor(0.04f, 0.07f, 0.12f, 0.85f);
			DrawRect(RowBgCol, RowX, ItemY, RowW, RowH);

			if (bItemHovered)
			{
				DrawLine(RowX, ItemY, RowX + RowW, ItemY, FLinearColor(0.35f, 0.7f, 1.0f, 0.5f), 1.0f);
				DrawLine(RowX, ItemY + RowH, RowX + RowW, ItemY + RowH, FLinearColor(0.35f, 0.7f, 1.0f, 0.5f), 1.0f);
			}

			const FString ItemNameStr = FCWItemUtils::GetItemDisplayName(Stack.ItemID).ToString();

			const FString NameLabel = FString::Printf(TEXT("• %s  x%d"), *ItemNameStr, Stack.Count);
			DrawText(NameLabel, FLinearColor::White, RowX + 8.0f, ItemY + 9.0f, nullptr, 0.85f);

			const FString DetailLabel = FString::Printf(TEXT("%.1f kg | %d 金币"), Stack.UnitWeight * Stack.Count, Stack.UnitValue * Stack.Count);
			DrawText(DetailLabel, FLinearColor(0.7f, 0.8f, 0.9f), RowX + 175.0f, ItemY + 10.0f, nullptr, 0.78f);

			// Interactive Drop Button [丢弃] on the far right
			const float DropBtnW = 56.0f;
			const float DropBtnH = 24.0f;
			const float DropBtnX = RowX + RowW - DropBtnW - 8.0f;
			const float DropBtnY = ItemY + 6.0f;

			InventoryDropButtonRects.Add(FBox2D(FVector2D(DropBtnX, DropBtnY), FVector2D(DropBtnX + DropBtnW, DropBtnY + DropBtnH)));

			const bool bDropHovered = (HoveredDropItemIndex == i);
			const FLinearColor DropBtnBgCol = bDropHovered ? FLinearColor(0.85f, 0.32f, 0.18f, 0.95f) : FLinearColor(0.18f, 0.28f, 0.42f, 0.85f);
			DrawRect(DropBtnBgCol, DropBtnX, DropBtnY, DropBtnW, DropBtnH);
			DrawLine(DropBtnX, DropBtnY, DropBtnX + DropBtnW, DropBtnY, FLinearColor(0.4f, 0.7f, 1.0f, 0.5f), 1.0f);
			DrawLine(DropBtnX, DropBtnY + DropBtnH, DropBtnX + DropBtnW, DropBtnY + DropBtnH, FLinearColor(0.4f, 0.7f, 1.0f, 0.5f), 1.0f);
			DrawText(TEXT("丢弃"), FLinearColor::White, DropBtnX + 14.0f, DropBtnY + 5.0f, nullptr, 0.78f);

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

				InventoryUseButtonRects[i] = FBox2D(FVector2D(UseBtnX, UseBtnY), FVector2D(UseBtnX + UseBtnW, UseBtnY + UseBtnH));

				const bool bUseHovered = (HoveredUseItemIndex == i);
				const FLinearColor UseBtnBgCol = bIsReadable ?
					(bUseHovered ? FLinearColor(0.95f, 0.75f, 0.2f, 0.95f) : FLinearColor(0.48f, 0.35f, 0.12f, 0.85f)) :
					(bUseHovered ? FLinearColor(0.2f, 0.75f, 0.35f, 0.95f) : FLinearColor(0.12f, 0.45f, 0.22f, 0.85f));
				DrawRect(UseBtnBgCol, UseBtnX, UseBtnY, UseBtnW, UseBtnH);
				DrawLine(UseBtnX, UseBtnY, UseBtnX + UseBtnW, UseBtnY, FLinearColor(0.4f, 0.7f, 1.0f, 0.5f), 1.0f);
				DrawLine(UseBtnX, UseBtnY + UseBtnH, UseBtnX + UseBtnW, UseBtnY + UseBtnH, FLinearColor(0.4f, 0.7f, 1.0f, 0.5f), 1.0f);
				DrawText(bIsReadable ? TEXT("阅读") : TEXT("使用"), FLinearColor::White, UseBtnX + 14.0f, UseBtnY + 5.0f, nullptr, 0.78f);

				LeftAnchorX = UseBtnX;
			}

			// Stolen Badge (to the left of the use/drop buttons)
			if (Stack.bIsStolen)
			{
				const float BadgeW = 76.0f;
				const float BadgeH = 22.0f;
				const float BadgeX = LeftAnchorX - BadgeW - 8.0f;
				const float BadgeY = ItemY + 7.0f;

				DrawRect(FLinearColor(0.7f, 0.15f, 0.15f, 0.9f), BadgeX, BadgeY, BadgeW, BadgeH);
				DrawText(TEXT("[红标赃物]"), FLinearColor::White, BadgeX + 6.0f, BadgeY + 4.0f, nullptr, 0.72f);
			}

			ItemY += RowH + 6.0f;
		}
	}
	else
	{
		DrawText(TEXT("(行囊中空空如也，可在场景中准心对准物品按 [E] 拾取)"),
			FLinearColor(0.6f, 0.65f, 0.7f), RightX + 16.0f, ItemY + 20.0f, nullptr, 0.8f);
	}

	// 4. Footer Hint
	DrawText(TEXT("• 提示: 点击物品右侧 [丢弃] 可将其掷回现实场景 | 移动时按 [R] 快捷抛掷 | 点击右上角 [✕ 关闭] 或按 [I/Esc] 恢复自由移动"),
		FLinearColor(0.45f, 0.75f, 1.0f, 0.9f), ModalX + 20.0f, ModalY + ModalH - 18.0f, nullptr, 0.75f);
}

void ACWHUD::OpenDocumentReader(const FText& InTitle, const FText& InBody)
{
	bIsReadingDocument = true;
	ActiveDocumentTitle = InTitle;
	ActiveDocumentBody = InBody;

	if (APlayerController* PC = GetOwningPlayerController())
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

void ACWHUD::CloseDocumentReader()
{
	bIsReadingDocument = false;
	bDocumentCloseHovered = false;
	LastUIClosedTime = FPlatformTime::Seconds();

	if (APlayerController* PC = GetOwningPlayerController())
	{
		if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PC->GetPawn()))
		{
			PlayerChar->NotifyUIClosed();
		}

		if (bIsInventoryActive)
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

void ACWHUD::DrawDocumentReaderModal(float ScreenWidth, float ScreenHeight)
{
	if (!bIsReadingDocument) return;

	const float ModalW = 740.0f;
	const float ModalH = 500.0f;
	const float ModalX = (ScreenWidth - ModalW) * 0.5f;
	const float ModalY = (ScreenHeight - ModalH) * 0.5f;

	// Backdrop shadow
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.80f), ModalX + 8.0f, ModalY + 8.0f, ModalW, ModalH);
	DrawRect(FLinearColor(0.10f, 0.08f, 0.06f, 0.98f), ModalX, ModalY, ModalW, ModalH);
	// Antique parchment texture background
	DrawRect(FLinearColor(0.92f, 0.87f, 0.74f, 0.95f), ModalX + 6.0f, ModalY + 6.0f, ModalW - 12.0f, ModalH - 12.0f);

	// Antique border
	DrawLine(ModalX + 6.0f, ModalY + 6.0f, ModalX + ModalW - 6.0f, ModalY + 6.0f, FLinearColor(0.55f, 0.38f, 0.18f, 0.95f), 3.0f);
	DrawLine(ModalX + 6.0f, ModalY + ModalH - 6.0f, ModalX + ModalW - 6.0f, ModalY + ModalH - 6.0f, FLinearColor(0.55f, 0.38f, 0.18f, 0.95f), 3.0f);
	DrawLine(ModalX + 6.0f, ModalY + 6.0f, ModalX + 6.0f, ModalY + ModalH - 6.0f, FLinearColor(0.55f, 0.38f, 0.18f, 0.95f), 3.0f);
	DrawLine(ModalX + ModalW - 6.0f, ModalY + 6.0f, ModalX + ModalW - 6.0f, ModalY + ModalH - 6.0f, FLinearColor(0.55f, 0.38f, 0.18f, 0.95f), 3.0f);

	// Header Seal Banner
	DrawText(ActiveDocumentTitle.ToString(), FLinearColor(0.28f, 0.12f, 0.05f), ModalX + 28.0f, ModalY + 22.0f, nullptr, 1.15f);
	DrawLine(ModalX + 28.0f, ModalY + 54.0f, ModalX + ModalW - 28.0f, ModalY + 54.0f, FLinearColor(0.55f, 0.38f, 0.18f, 0.8f), 1.5f);

	// Body Paragraphs
	TArray<FString> BodyLines;
	ActiveDocumentBody.ToString().ParseIntoArrayLines(BodyLines);
	float TextY = ModalY + 70.0f;
	for (const FString& LineStr : BodyLines)
	{
		DrawText(LineStr, FLinearColor(0.18f, 0.12f, 0.07f), ModalX + 32.0f, TextY, nullptr, 0.88f);
		TextY += 24.0f;
	}

	// Close Button [✕ 关闭阅读 (Esc)] / [✕ 放回行囊 (Esc)]
	const float CloseW = 180.0f;
	const float CloseH = 38.0f;
	const float CloseX = ModalX + (ModalW - CloseW) * 0.5f;
	const float CloseY = ModalY + ModalH - CloseH - 20.0f;
	DocumentCloseButtonRect = FBox2D(FVector2D(CloseX, CloseY), FVector2D(CloseX + CloseW, CloseY + CloseH));

	const FLinearColor CloseBgCol = bDocumentCloseHovered ? FLinearColor(0.85f, 0.25f, 0.18f, 0.95f) : FLinearColor(0.38f, 0.24f, 0.12f, 0.9f);
	DrawRect(CloseBgCol, CloseX, CloseY, CloseW, CloseH);
	DrawLine(CloseX, CloseY, CloseX + CloseW, CloseY, FLinearColor(0.55f, 0.38f, 0.18f, 0.8f), 1.5f);
	DrawLine(CloseX, CloseY + CloseH, CloseX + CloseW, CloseY + CloseH, FLinearColor(0.55f, 0.38f, 0.18f, 0.8f), 1.5f);
	DrawLine(CloseX, CloseY, CloseX, CloseY + CloseH, FLinearColor(0.55f, 0.38f, 0.18f, 0.8f), 1.5f);
	DrawLine(CloseX + CloseW, CloseY, CloseX + CloseW, CloseY + CloseH, FLinearColor(0.55f, 0.38f, 0.18f, 0.8f), 1.5f);

	const FString CloseLabel = bIsInventoryActive ? TEXT("✕ 放回行囊 [Esc]") : TEXT("✕ 关闭阅读 [Esc]");
	DrawText(CloseLabel, FLinearColor(0.96f, 0.94f, 0.88f), CloseX + 22.0f, CloseY + 10.0f, nullptr, 0.85f);
}
