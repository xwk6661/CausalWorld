// Copyright CausalWorld Project. All Rights Reserved.

#include "Interaction/CWWorldActionService.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Interaction/CWSmartObjectComponent.h"
#include "Simulation/CWTagMatcher.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/Quest/CWPreemptiveFactTracker.h"
#include "Simulation/Quest/CWDeclarativeQuestSubsystem.h"
#include "Dialogue/CWAgentMind.h"
#include "Dialogue/CWTextAssembler.h"
#include "Interaction/CWActionValidator.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "Interaction/CWInteractableActor.h"
#include "AI/CWAIController.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWHUD.h"
#include "Character/CWCharacter.h"
#include "Character/CWNPCCharacter.h"
#include "TimerManager.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Core/CWLog.h"



// 背包消耗/阅读、单向扒窃、DSL 世界因果事件分发、北门拒马收起与 5-Slot 规则路由

void UCWWorldActionService::RefreshPlayerInventoryStats(UCWWorldState* WorldState, APawn* PlayerPawn)
{
	if (!WorldState || !PlayerPawn)
	{
		return;
	}

	UCWSpecialStatsComponent* Stats = PlayerPawn->FindComponentByClass<UCWSpecialStatsComponent>();
	if (!Stats)
	{
		return;
	}

	if (const FCWItemStackContainer* UpdatedInv = WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
	{
		Stats->RecalculateCarryWeight(UpdatedInv->Stacks);
	}
	if (ACWCharacter* PlayerChar = Cast<ACWCharacter>(PlayerPawn))
	{
		PlayerChar->UpdateMovementConstraints();
	}
	Stats->OnSpecialStatsChanged.Broadcast();
}

FCWInventoryUseResult UCWWorldActionService::ExecuteUseInventoryItem(UWorld* World, int32 ItemIndex)
{
	FCWInventoryUseResult OutResult;
	if (!World)
	{
		return OutResult;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM || !GM->WorldState || !GM->WorldSimulation)
	{
		return OutResult;
	}

	const FName PlayerInvID(TEXT("Player_Inventory"));
	FCWItemStackContainer* Inv = GM->WorldState->Containers.Find(PlayerInvID);
	if (!Inv || !Inv->Stacks.IsValidIndex(ItemIndex))
	{
		return OutResult;
	}

	const FName ItemID = Inv->Stacks[ItemIndex].ItemID;
	APlayerController* PC = World->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	UCWSpecialStatsComponent* Stats = Pawn ? Pawn->FindComponentByClass<UCWSpecialStatsComponent>() : nullptr;
	if (!Pawn || !Stats)
	{
		return OutResult;
	}

	OutResult.bHandled = true;
	const FName PlayerID(TEXT("Player"));

	if (ItemID == FName(TEXT("Item_Potion_Health")) || ItemID == FName(TEXT("item_potion_health")))
	{
		const float MaxHP = Stats->GetMaxHealth();
		if (!GM->WorldState->EntityHealth.Contains(PlayerID))
		{
			GM->WorldSimulation->SyncEntityHealth(PlayerID, Stats->CurrentHealth);
		}
		const float AuthHP = GM->WorldState->GetEntityHealth(PlayerID, Stats->CurrentHealth);
		if (AuthHP >= MaxHP)
		{
			Stats->CurrentHealth = AuthHP;
			OutResult.NotificationMsg = TEXT("【使用提示】生命值已处于满值状态，无需饮用药水。");
			OutResult.NotificationColor = FLinearColor(1.0f, 0.85f, 0.3f);
			OutResult.NotificationDuration = 3.0f;
			return OutResult;
		}

		const float HealAmount = 50.0f;
		float NewHP = AuthHP;
		if (GM->WorldSimulation->HealEntity(PlayerID, HealAmount, MaxHP, NewHP))
		{
			Stats->CurrentHealth = NewHP;
			OutResult.bConsumed = true;
			OutResult.bShowFloatingHeal = true;
			OutResult.HealAmount = HealAmount;
			OutResult.FloatingLocation = Pawn->GetActorLocation() + FVector(0.f, 0.f, 40.f);
			OutResult.NotificationMsg = FString::Printf(TEXT("【药剂使用】饮用了金创药水，恢复了 %.0f 点生命值！(当前 HP: %.0f/%.0f)"), HealAmount, NewHP, MaxHP);
			OutResult.NotificationColor = FLinearColor(0.25f, 1.0f, 0.45f);
			OutResult.NotificationDuration = 4.5f;
		}
	}
	else if (ItemID == FName(TEXT("Item_Ration")) || ItemID == FName(TEXT("item_ration")))
	{
		const float MaxAP = Stats->GetMaxActionPoints();
		if (Stats->CurrentActionPoints >= MaxAP)
		{
			OutResult.NotificationMsg = TEXT("【使用提示】行动力处于充沛状态，无需进食。");
			OutResult.NotificationColor = FLinearColor(1.0f, 0.85f, 0.3f);
			OutResult.NotificationDuration = 3.0f;
			return OutResult;
		}

		const float RestoreAmount = 40.0f;
		Stats->CurrentActionPoints = FMath::Clamp(Stats->CurrentActionPoints + RestoreAmount, 0.0f, MaxAP);
		OutResult.bConsumed = true;
		OutResult.NotificationMsg = FString::Printf(TEXT("【补给食用】食用了干粮便当，补充了 %.0f 点行动力！(当前 AP: %.0f/%.0f)"), RestoreAmount, Stats->CurrentActionPoints, MaxAP);
		OutResult.NotificationColor = FLinearColor(0.25f, 1.0f, 0.45f);
		OutResult.NotificationDuration = 4.5f;
	}
	else if (ItemID == FName(TEXT("Item_KunishLedger")) || ItemID == FName(TEXT("Clue_Secret_Ledger")) || ItemID == FName(TEXT("Item_DebtContract")))
	{
		OutResult.bOpenDocument = true;
		OutResult.DocumentTitle = FText::FromString(TEXT("【库尼什的隐秘欠据账本】"));
		OutResult.DocumentContent = FText::FromString(TEXT(
			"【债务凭据与抵押契约】\n\n"
			"立字据人：木工 库尼什\n"
			"兹欠东市行会商人哈根白银二十两，约定麦收之月归还本息。\n"
			"因手头紧迫逾期未付，特以工坊全套刨锯铁具、北门哨卡备用锁匙一枚作为抵押押于哈根处……\n\n"
			"附言密记：『北门哨卫马库斯喜饮黑麦烧酒，入夜第二巡查时常打瞌睡，持有铜匙者轻推门闩即可出入……』\n\n"
			"证人画押：斯卡利茨木匠 库尼什\n"
			"（物证评定：具有极高交涉把柄价值，可令木工恐慌求饶或向治安官告发）"
		));
		GM->WorldSimulation->AddGlobalFact(FCWSemanticEntry::MakeClue(
			FName(TEXT("Clue_Secret_Ledger")), FText::FromString(TEXT("库尼什的隐秘欠据账本")),
			FGameplayTag::RequestGameplayTag(TEXT("Clue.Theft"), false),
			FName(TEXT("NPC_Kunesh")), FGameplayTag::RequestGameplayTag(TEXT("Act.Debt.Overdue"), false),
			FName(TEXT("Item_DebtContract")), FGameplayTag::RequestGameplayTag(TEXT("Mod.Confidential"), false), 25));
		UCWPreemptiveFactTracker::CaptureBreakInFact(Stats, FName(TEXT("Chest_KunishLedger")), OutResult.DocumentTitle);
		Stats->OnSpecialStatsChanged.Broadcast();

		OutResult.NotificationMsg = TEXT("【阅读线索】你仔细研读了秘密账本，获得了关于木工债务与北门铜匙的因果把柄！");
		OutResult.NotificationColor = FLinearColor(0.2f, 0.9f, 0.4f);
		OutResult.NotificationDuration = 3.5f;
		return OutResult;
	}
	else if (ItemID == FName(TEXT("Item_TownClearance")) || ItemID == FName(TEXT("Item_PassagePermit")))
	{
		OutResult.bOpenDocument = true;
		OutResult.DocumentTitle = FText::FromString(TEXT("【城镇公堂特别通行手谕】"));
		OutResult.DocumentContent = FText::FromString(TEXT(
			"【斯卡利茨城镇执政司 通行教谕】\n\n"
			"奉城镇治安官拉迪姆·冯·斯卡利茨阁下之命：\n\n"
			"兹证明手谕持有者受命执行城镇特别公务。城镇四方守卫队、北门哨卡及巡逻哨兵，"
			"凡遇执此手谕者，应予立即放行，免受通缉搜检，并提供一切必要便利。\n\n"
			"阻挠此手谕者，按公堂抗令罪严惩不贷！\n\n"
			"签发人：城镇治安官 拉迪姆·冯·斯卡利茨（公堂火漆金印）\n"
			"（官方凭证：出示给北门守卫马库斯即可依法直接放行通行）"
		));
		GM->WorldSimulation->AddGlobalFact(FCWSemanticEntry::MakeItem(
			FName(TEXT("Item_PassagePermit")), FText::FromString(TEXT("治安官公堂通行手谕")),
			FGameplayTag::RequestGameplayTag(TEXT("Item.Official"), false),
			FName(TEXT("NPC_Radim")), FGameplayTag::RequestGameplayTag(TEXT("Act.Permit.Issued"), false),
			FName(TEXT("Item_PassagePermit")), FGameplayTag::RequestGameplayTag(TEXT("Mod.Official"), false), 30));
		Stats->OnSpecialStatsChanged.Broadcast();

		OutResult.NotificationMsg = TEXT("【阅读手谕】你阅读了治安官公堂通行手谕，确信凭借此物可通行全城！");
		OutResult.NotificationColor = FLinearColor(0.2f, 0.85f, 1.0f);
		OutResult.NotificationDuration = 3.5f;
		return OutResult;
	}
	else if (ItemID == FName(TEXT("Item_MessengerPouchNote")))
	{
		OutResult.bOpenDocument = true;
		OutResult.DocumentTitle = FText::FromString(TEXT("【沾染泥污的圣座驿站封条】"));
		OutResult.DocumentContent = FText::FromString(TEXT(
			"【圣座急递密令封条】\n\n"
			"发件：王室枢密处 · 驿站总署\n"
			"收件：圣座宗教裁判所 维尔阁下亲启\n\n"
			"内附：编号 VII 乌铁加密密匣一只。\n"
			"密令嘱咐：『雾锁黑盐道，切勿留宿外院，更不可让过境商队窥见匣中圣谕。若途中偶感惊悸，可少量饮用随行安神药水，切勿与不明草药同服。』"
		));
		return OutResult;
	}
	else if (ItemID == FName(TEXT("Item_CaravanManifest")))
	{
		OutResult.bOpenDocument = true;
		OutResult.DocumentTitle = FText::FromString(TEXT("【商队货单残页】"));
		OutResult.DocumentContent = FText::FromString(TEXT(
			"【黑盐山道行商货单（撕毁半页）】\n\n"
			"押运：商队领队 多恩\n"
			"货物清单：\n"
			"1. 粗盐麻袋二十石（常规遮掩货）\n"
			"2. 密封黑匣木箱一组（收货人：待定 / 圣座边境线人）\n"
			"3. 晒干乌头根茎与萃粉一罐（批注：『勿交药商涅拉经手，只留作紧急封口之用』）"
		));
		return OutResult;
	}
	else if (ItemID == FName(TEXT("Item_AbbotDiaryPage")))
	{
		OutResult.bOpenDocument = true;
		OutResult.DocumentTitle = FText::FromString(TEXT("【科沃斯的忏悔手札】"));
		OutResult.DocumentContent = FText::FromString(TEXT(
			"【修道院长私密手记】\n\n"
			"圣光宽恕我……昨夜王室信使倒在大堂时我本该立刻鸣钟报案，可维尔冷着脸封锁了整座院子。\n"
			"趁着混乱，我将那只染血的加密铁匣锁进了书房铁柜——如果匣中写着修道院这些年在地窖私酿避税的旧账，哪怕交出它，我也一样难逃宗教裁判所的火刑柱！\n"
			"或许……找个机会把这祸根烧进壁炉，或者悄悄塞给外面那个贪心的走私贩？"
		));
		return OutResult;
	}
	else if (ItemID == FName(TEXT("Item_CellarLedger")))
	{
		OutResult.bOpenDocument = true;
		OutResult.DocumentTitle = FText::FromString(TEXT("【修道院地窖私酒账本】"));
		OutResult.DocumentContent = FText::FromString(TEXT(
			"【黑盐修道院 · 地窖隐秘流水账】\n\n"
			"经手人：修道院长 科沃斯\n"
			"过去三年共私酿黑麦烈酒四百余桶，借圣座免税补给车队名义销往山谷外，获利银币逾两千枚。\n"
			"备注：『南侧地窖铁栅栏钥匙交由草药商涅拉看管；若裁判所清查，绝对不能让维尔亲赴地窖对账！』"
		));
		return OutResult;
	}
	else if (ItemID == FName(TEXT("Item_OldVintageWine")))
	{
		const float MaxAP = Stats->GetMaxActionPoints();
		Stats->CurrentActionPoints = FMath::Clamp(Stats->CurrentActionPoints + 25.0f, 0.0f, MaxAP);
		OutResult.bConsumed = true;
		OutResult.NotificationMsg = FString::Printf(TEXT("【豪饮陈酿】喝下一口私酿黑麦陈酿，浑身暖意升腾，恢复 25 点行动力！(AP: %.0f/%.0f)"), Stats->CurrentActionPoints, MaxAP);
		OutResult.NotificationColor = FLinearColor(0.95f, 0.78f, 0.28f);
		OutResult.NotificationDuration = 4.0f;
	}
	else
	{
		OutResult.NotificationMsg = FString::Printf(TEXT("【物品提示】%s 可在交涉筹码盘中作为凭证/物证使用，或留作潜行与解锁道具。"), *FCWItemUtils::GetItemDisplayName(ItemID).ToString());
		OutResult.NotificationColor = FLinearColor(0.8f, 0.8f, 0.8f);
		OutResult.NotificationDuration = 3.0f;
		return OutResult;
	}

	if (OutResult.bConsumed)
	{
		GM->WorldSimulation->RemoveItemStack(PlayerInvID, ItemID, 1);
		RefreshPlayerInventoryStats(GM->WorldState, Pawn);
		UE_LOG(LogCW, Log, TEXT("[Inventory] Player consumed 1x %s. %s"), *ItemID.ToString(), *OutResult.NotificationMsg);
	}

	return OutResult;
}

FCWPickpocketAttemptResult UCWWorldActionService::ExecutePickpocketAttempt(UWorld* World, ACWNPCCharacter* TargetNPC, int32 ItemIndex)
{
	FCWPickpocketAttemptResult OutResult;
	if (!World || !TargetNPC || TargetNPC->IsDead())
	{
		return OutResult;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	APlayerController* PC = World->GetFirstPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;
	if (!GM || !GM->WorldSimulation || !GM->WorldState || !PlayerChar)
	{
		return OutResult;
	}

	const FName PocketID = TargetNPC->GetPocketContainerID();
	FCWItemStackContainer* PocketCont = GM->WorldState->Containers.Find(PocketID);
	if (!PocketCont || !PocketCont->Stacks.IsValidIndex(ItemIndex))
	{
		return OutResult;
	}

	const FCWItemStack TargetStack = PocketCont->Stacks[ItemIndex];
	if (TargetStack.Count <= 0)
	{
		return OutResult;
	}

	OutResult.bValidAttempt = true;

	const int32 PlayerAGI = PlayerChar->SpecialStats ? PlayerChar->SpecialStats->Agility : 5;
	const int32 PlayerSleight = PlayerChar->SpecialStats ? PlayerChar->SpecialStats->GetSleight() : 15;
	const int32 TargetPER = TargetNPC->SpecialStats ? TargetNPC->SpecialStats->Perception : 5;
	const int32 TargetOBS = TargetNPC->SpecialStats ? TargetNPC->SpecialStats->GetObservation() : 10;
	const float ItemWeight = TargetStack.UnitWeight * TargetStack.Count;
	const int32 ItemValue = TargetStack.UnitValue * TargetStack.Count;

	const float SuccessChance = UCWSpecialStatsComponent::EvaluatePickpocketSuccessChance(
		PlayerSleight, PlayerAGI, TargetPER, TargetOBS, ItemWeight, ItemValue
	);

	const float Roll = FMath::FRandRange(0.0f, 100.0f);
	OutResult.bSuccess = (Roll <= SuccessChance);

	const FString ItemName = FCWItemUtils::GetItemDisplayName(TargetStack.ItemID).ToString();

	if (OutResult.bSuccess)
	{
		const bool bOk = GM->WorldSimulation->MoveItem(
			PocketID,
			FName(TEXT("Player_Inventory")),
			TargetStack.ItemID,
			TargetStack.Count,
			false,
			FName(TEXT("Player"))
		);

		if (bOk)
		{
			if (PlayerChar->SpecialStats)
			{
				PlayerChar->SpecialStats->AddXP(25);
				UCWPreemptiveFactTracker::CaptureTheftFact(PlayerChar->SpecialStats, TargetStack.ItemID, TargetNPC->NPCID);
			}
			RefreshPlayerInventoryStats(GM->WorldState, PlayerChar);

			OutResult.NotificationMsg = FString::Printf(
				TEXT("【顺手牵羊成功】神不知鬼不觉窃取 %s x%d！(成功率: %.0f%% | +25 潜行经验)"),
				*ItemName, TargetStack.Count, SuccessChance);
			OutResult.NotificationColor = FLinearColor(0.25f, 1.0f, 0.45f);

			int32 RemainingCount = 0;
			if (const FCWItemStackContainer* UpdatedPocket = GM->WorldState->Containers.Find(PocketID))
			{
				for (const FCWItemStack& Stk : UpdatedPocket->Stacks)
				{
					if (Stk.Count > 0) RemainingCount++;
				}
			}
			if (RemainingCount == 0)
			{
				OutResult.bShouldCloseModal = true;
				OutResult.SecondaryNotificationMsg = TEXT("【搜扒一空】目标衣兜与随身口袋已空！");
				OutResult.SecondaryNotificationColor = FLinearColor(0.35f, 0.95f, 1.0f);
			}
		}
	}
	else
	{
		OutResult.bShouldCloseModal = true;
		PlayerChar->SetStealthMode(false);

		FVector Dir = PlayerChar->GetActorLocation() - TargetNPC->GetActorLocation();
		Dir.Z = 0.0f;
		if (!Dir.IsNearlyZero())
		{
			TargetNPC->SetActorRotation(Dir.Rotation());
		}

		GM->WorldSimulation->AddBounty(FName(TEXT("Player")), 100);
		GM->WorldSimulation->EmitEvent(
			FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Pickpocket"), false),
			FName(TEXT("Player")),
			TargetNPC->NPCID
		);

		TargetNPC->DispatchBehaviorPackage(ECWNPCBehaviorPackage::Combat_Melee);
		TargetNPC->CombatTarget = PlayerChar;
		if (TargetNPC->SpecialStats)
		{
			TargetNPC->SpecialStats->Traits.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Emotion.Rage"), false));
		}
		TargetNPC->NotifyNearbyAlliesOfAttack(PlayerChar);

		OutResult.NotificationMsg = FString::Printf(
			TEXT("【扒窃失败 · 当场抓获】%s 察觉了你的偷窃企图！(悬赏 +100)"),
			*TargetNPC->DisplayName.ToString());
		OutResult.NotificationColor = FLinearColor(1.0f, 0.2f, 0.2f);
	}

	return OutResult;
}

bool UCWWorldActionService::HandleDialogueWorldEvent(UWorld* World,
	FName EventTag,
	ACWNPCCharacter* SourceNPC,
	APawn* PlayerPawn,
	FName CurrentDialogueNode,
	FString& OutNotificationMsg,
	FLinearColor& OutNotificationColor,
	float& OutNotificationDuration)
{
	OutNotificationMsg.Empty();
	OutNotificationColor = FLinearColor::White;
	OutNotificationDuration = 4.5f;

	if (!World || EventTag.IsNone())
	{
		return false;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	const FName PlayerInvID(TEXT("Player_Inventory"));

	if (EventTag == FName(TEXT("Act.Gate.Open")) || EventTag == FName(TEXT("Act.Door.Unlock")))
	{
		if (SourceNPC)
		{
			SourceNPC->BaseNegotiationDifficulty = 0;
			SourceNPC->SetCurrentDialogueNode(FName(TEXT("GateAlreadyOpen")));
			SourceNPC->DispatchBehaviorPackage(ECWNPCBehaviorPackage::Yield_OpenGate);
			UE_LOG(LogCW, Log, TEXT("[InteractionDispatcher] Act.Gate.Open 已派发，守卫妥协放行！"));
		}

		for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
		{
			ACWNPCCharacter* GuardNPC = *It;
			if (GuardNPC && (GuardNPC->NPCID == FName(TEXT("Guard_Greg")) || GuardNPC->NPCID == FName(TEXT("Guard_Hans"))))
			{
				GuardNPC->BaseNegotiationDifficulty = 0;
				GuardNPC->SetCurrentDialogueNode(FName(TEXT("GateAlreadyOpen")));
				if (GuardNPC->CurrentBehaviorPackage != ECWNPCBehaviorPackage::Yield_OpenGate)
				{
					GuardNPC->DispatchBehaviorPackage(ECWNPCBehaviorPackage::Yield_OpenGate);
				}
			}
		}
		return true;
	}

	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		return false;
	}

	if (EventTag == FName(TEXT("Act.Item.Fenced")))
	{
		GM->WorldSimulation->RemoveItemStack(PlayerInvID, FName(TEXT("Item_Silver_Candlestick")), 1);
		GM->WorldSimulation->AddItemStack(PlayerInvID, FCWItemStack(FName(TEXT("Item_GoldCoin")), 120, false, NAME_None, 0.01f, 1));

		const FName FritzContainerID = SourceNPC ? SourceNPC->NPCID : FName(TEXT("NPC_Fritz"));
		GM->WorldSimulation->AddItemStack(FritzContainerID, FCWItemStack(FName(TEXT("Item_Silver_Candlestick")), 1, false, FritzContainerID, 2.5f, 120));
		GM->WorldSimulation->ClearBounty(FName(TEXT("Player")));
		RefreshPlayerInventoryStats(GM->WorldState, PlayerPawn);

		OutNotificationMsg = TEXT("【黑市销赃成功】领主银烛台已兑换为 120 金币，通缉悬赏已撤销！");
		OutNotificationColor = FLinearColor(1.0f, 0.85f, 0.2f);
		OutNotificationDuration = 5.0f;
		return true;
	}
	else if (EventTag == FName(TEXT("Act.Debt.Settled")))
	{
		GM->WorldSimulation->AddItemStack(PlayerInvID, FCWItemStack(FName(TEXT("Item_GoldCoin")), 35, false, NAME_None, 0.01f, 1));
		GM->WorldSimulation->AddItemStack(PlayerInvID, FCWItemStack(FName(TEXT("item_chest_key")), 1, false, NAME_None, 0.2f, 15));
		RefreshPlayerInventoryStats(GM->WorldState, PlayerPawn);

		OutNotificationMsg = TEXT("【催债办结】获得木箱钥匙与 35 枚流通金币！");
		OutNotificationColor = FLinearColor(0.2f, 1.0f, 0.45f);
		OutNotificationDuration = 5.0f;
		return true;
	}
	else if (EventTag == FName(TEXT("Act.Item.BuyPotion")))
	{
		const int32 CurrentGold = GM->WorldState->GetItemCount(PlayerInvID, FName(TEXT("Item_GoldCoin")));
		if (CurrentGold >= 30)
		{
			GM->WorldSimulation->RemoveItemStack(PlayerInvID, FName(TEXT("Item_GoldCoin")), 30);
			GM->WorldSimulation->AddItemStack(PlayerInvID, FCWItemStack(FName(TEXT("Item_Potion_Health")), 1, false, NAME_None, 0.5f, 30));
			RefreshPlayerInventoryStats(GM->WorldState, PlayerPawn);

			OutNotificationMsg = TEXT("【交易达成】花费 30 金币购得金创药水 x1，已放入背包！");
			OutNotificationColor = FLinearColor(0.25f, 1.0f, 0.45f);
			OutNotificationDuration = 5.0f;
			return true;
		}
		else
		{
			OutNotificationMsg = FString::Printf(TEXT("【交易失败】金币不足！购买金创药水需要 30 金币 (当前持有: %d)"), CurrentGold);
			OutNotificationColor = FLinearColor(1.0f, 0.3f, 0.3f);
			OutNotificationDuration = 4.0f;
			return false;
		}
	}
	else if (EventTag == FName(TEXT("Act.Permit.Issued")))
	{
		GM->WorldSimulation->AddItemStack(PlayerInvID, FCWItemStack(FName(TEXT("Item_PassagePermit")), 1, false, NAME_None, 0.1f, 100));
		RefreshPlayerInventoryStats(GM->WorldState, PlayerPawn);

		for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
		{
			ACWNPCCharacter* GuardNPC = *It;
			if (GuardNPC && (GuardNPC->NPCID == FName(TEXT("Guard_Greg")) || GuardNPC->NPCID == FName(TEXT("Guard_Hans"))))
			{
				GuardNPC->BaseNegotiationDifficulty = 0;
				GuardNPC->SetCurrentDialogueNode(FName(TEXT("GateAlreadyOpen")));
				if (GuardNPC->CurrentBehaviorPackage != ECWNPCBehaviorPackage::Yield_OpenGate)
				{
					GuardNPC->DispatchBehaviorPackage(ECWNPCBehaviorPackage::Yield_OpenGate);
				}
			}
		}

		OutNotificationMsg = TEXT("【手谕签发】获得治安官亲笔签署的【北门通行手谕】，哨卡已准予放行！");
		OutNotificationColor = FLinearColor(0.3f, 0.9f, 1.0f);
		OutNotificationDuration = 5.0f;
		return true;
	}

	return false;
}

void UCWWorldActionService::RetractNorthGateBarriers(UWorld* World)
{
	if (!World)
	{
		return;
	}

	int32 RetractedCount = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Act = *It;
		if (!Act)
		{
			continue;
		}

		const bool bTaggedBarrier = Act->ActorHasTag(FName(TEXT("NorthGateBarrier")));
		const bool bBakedBarricade = Act->ActorHasTag(FName(TEXT("CWThematicProp"))) && Act->GetName().Contains(TEXT("Barricade"));
		if (bTaggedBarrier || bBakedBarricade)
		{
			Act->SetActorEnableCollision(false);
			Act->SetActorHiddenInGame(true);
			++RetractedCount;
		}
	}

	if (RetractedCount > 0)
	{
		UE_LOG(LogCW, Display, TEXT("[WorldGate] 已统一停用并收起 %d 处北门拒马物理阻挡。"), RetractedCount);
	}
}

FCWRouterOutput UCWWorldActionService::EvaluateLiveSemanticRoute(UWorld* World,
	ACWNPCCharacter* TargetNPC,
	const FGameplayTag& PlayerIntent,
	FName OfferedItemID,
	FString& OutControlledFeedback)
{
	FCWRouterOutput OutRouter;
	OutControlledFeedback.Empty();

	if (!World || !TargetNPC || !TargetNPC->SpecialStats)
	{
		return OutRouter;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM || !GM->AgentMind || !GM->WorldState)
	{
		return OutRouter;
	}

	TArray<FCWSemanticEntry> Payloads;
	APlayerController* PC = World->GetFirstPlayerController();
	ACWCharacter* PlayerChar = PC ? Cast<ACWCharacter>(PC->GetPawn()) : nullptr;

	// 1. 优先将显式出示道具包装为语义载荷；若未指定具体物品，则聚拢玩家已有核心事实与背囊凭据
	auto TryAppendItemPayload = [&](FName ItemID)
	{
		if (ItemID == FName(TEXT("Item_Silver_Candlestick")))
		{
			Payloads.Add(FCWSemanticEntry::MakeItem(
				ItemID, FText::FromString(TEXT("失窃的纯银烛台")),
				FGameplayTag::RequestGameplayTag(TEXT("Item.Valuable"), false),
				FName(TEXT("Lord_Manor")), FGameplayTag::RequestGameplayTag(TEXT("Act.Crime.Theft"), false),
				ItemID, FGameplayTag::RequestGameplayTag(TEXT("Mod.Stolen"), false), 35));
		}
		else if (ItemID == FName(TEXT("Item_PassagePermit")) || ItemID == FName(TEXT("Item_TownClearance")))
		{
			Payloads.Add(FCWSemanticEntry::MakeItem(
				ItemID, FText::FromString(TEXT("治安官公堂通行手谕")),
				FGameplayTag::RequestGameplayTag(TEXT("Item.Official"), false),
				FName(TEXT("NPC_Radim")), FGameplayTag::RequestGameplayTag(TEXT("Act.Permit.Issued"), false),
				ItemID, FGameplayTag::RequestGameplayTag(TEXT("Mod.Official"), false), 30));
		}
		else if (ItemID == FName(TEXT("Clue_Secret_Ledger")) || ItemID == FName(TEXT("Item_KunishLedger")) || ItemID == FName(TEXT("Item_DebtContract")))
		{
			Payloads.Add(FCWSemanticEntry::MakeClue(
				ItemID, FText::FromString(TEXT("库尼什的隐秘欠据账本")),
				FGameplayTag::RequestGameplayTag(TEXT("Clue.Theft"), false),
				FName(TEXT("NPC_Kunesh")), FGameplayTag::RequestGameplayTag(TEXT("Act.Debt.Overdue"), false),
				ItemID, FGameplayTag::RequestGameplayTag(TEXT("Mod.Confidential"), false), 25));
		}
		else if (!ItemID.IsNone())
		{
			Payloads.Add(FCWSemanticEntry::MakeItem(
				ItemID, FCWItemUtils::GetItemDisplayName(ItemID),
				FGameplayTag::RequestGameplayTag(TEXT("Item.Valuable"), false),
				FName(TEXT("Player")), FGameplayTag::RequestGameplayTag(TEXT("Act.Item.Possess"), false),
				ItemID, FGameplayTag::RequestGameplayTag(TEXT("Mod.Verified"), false), 15));
		}
	};

	if (!OfferedItemID.IsNone())
	{
		TryAppendItemPayload(OfferedItemID);
	}
	else if (const FCWItemStackContainer* PlayerInv = GM->WorldState->Containers.Find(FName(TEXT("Player_Inventory"))))
	{
		for (const FCWItemStack& Stk : PlayerInv->Stacks)
		{
			if (Stk.Count > 0 && (Stk.ItemID == FName(TEXT("Item_Silver_Candlestick")) || Stk.ItemID == FName(TEXT("Item_PassagePermit")) || Stk.ItemID == FName(TEXT("Clue_Secret_Ledger"))))
			{
				TryAppendItemPayload(Stk.ItemID);
			}
		}
	}

	if (PlayerChar && PlayerChar->SpecialStats)
	{
		for (const FCWSemanticEntry& Entry : PlayerChar->SpecialStats->SemanticEntries)
		{
			Payloads.Add(Entry);
		}
	}

	TArray<FCWQuestCandidateNode> Candidates;
	if (GM->QuestSubsystem)
	{
		Candidates = GM->QuestSubsystem->GetNodesForNPC(TargetNPC->NPCID);
		if (Candidates.Num() == 0 && GM->QuestSubsystem->RegisteredNodes.Num() > 0)
		{
			for (const auto& Pair : GM->QuestSubsystem->RegisteredNodes)
			{
				Candidates.Add(Pair.Value);
			}
		}
	}

	const FGameplayTag ResolvedIntent = PlayerIntent.IsValid()
		? PlayerIntent
		: FGameplayTag::RequestGameplayTag(FName(TEXT("Intent.Persuade")), false);

	OutRouter = GM->AgentMind->RouteInteraction(
		TargetNPC->SpecialStats,
		ResolvedIntent,
		Payloads,
		Candidates,
		GM->WorldState);

	FCWSemanticEntry PrimaryPayload = Payloads.Num() > 0 ? Payloads[0] : FCWSemanticEntry();
	FCWQuestCandidateNode MatchedNode;
	for (const FCWQuestCandidateNode& Cand : Candidates)
	{
		if (Cand.NodeID == OutRouter.MappedNodeAlias || Candidates.Num() == 1)
		{
			MatchedNode = Cand;
			break;
		}
	}
	if (MatchedNode.NodeID.IsNone() && Candidates.Num() > 0)
	{
		MatchedNode = Candidates[0];
	}

	OutControlledFeedback = UCWAgentMind::AssembleControlledFeedback(
		OutRouter, PrimaryPayload, MatchedNode, TargetNPC->SpecialStats);

	if (GM->QuestSubsystem && !MatchedNode.NodeID.IsNone() && OutRouter.Tier == ECWTier::Decisive)
	{
		const int32 CurIdx = GM->QuestSubsystem->LinearNodeOrder.IndexOfByKey(GM->QuestSubsystem->CurrentActiveNodeID);
		const int32 TargetIdx = GM->QuestSubsystem->LinearNodeOrder.IndexOfByKey(MatchedNode.NodeID);
		if (CurIdx == INDEX_NONE || TargetIdx > CurIdx)
		{
			GM->QuestSubsystem->ExecutePreemptiveJump(MatchedNode.NodeID, OutRouter);
		}
	}

	UE_LOG(LogCW, Log, TEXT("[LiveSemanticRoute] NPC=%s Tier=%d Emotion=%d Feedback=%d -> Node=%s"),
		*TargetNPC->NPCID.ToString(),
		static_cast<int32>(OutRouter.Tier),
		static_cast<int32>(OutRouter.Emotion),
		static_cast<int32>(OutRouter.Feedback),
		*MatchedNode.NodeID.ToString());

	return OutRouter;
}
