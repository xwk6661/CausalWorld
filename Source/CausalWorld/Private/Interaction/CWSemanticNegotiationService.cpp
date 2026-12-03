// Copyright CausalWorld Project. All Rights Reserved.

#include "Interaction/CWSemanticNegotiationService.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Interaction/CWSmartObjectComponent.h"
#include "Simulation/CWTagMatcher.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWCausalOntologyLibrary.h"
#include "Simulation/Quest/CWPreemptiveFactTracker.h"
#include "Simulation/Quest/CWDeclarativeQuestSubsystem.h"
#include "Dialogue/CWAgentMind.h"
#include "Dialogue/CWTextAssembler.h"
#include "Interaction/CWActionValidator.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "Interaction/CWInteractableActor.h"
#include "AI/CWAIController.h"
#include "AI/CWCognitiveScheduler.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWHUD.h"
#include "Character/CWCharacter.h"
#include "Character/CWNPCCharacter.h"
#include "TimerManager.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Core/CWLog.h"

#include "Dialogue/CWSemanticProvider.h"
#include "Dialogue/CWMockSemanticProvider.h"
#include "Dialogue/CWHttpSemanticProvider.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/DateTime.h"
#include "Core/CWTypes.h"
#include "Engine/EngineTypes.h"


// Step 2 双向反扒窃 PlantItem、7-Slot 异步请求调度、门禁后置落盘与 Two-Beat 结算

#include "Interaction/CWWorldActionService.h"
namespace
{
	ACWNPCCharacter* FindNPCByID(UWorld* World, FName NPCID)
	{
		if (!World || NPCID.IsNone())
		{
			return nullptr;
		}
		for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
		{
			if (ACWNPCCharacter* Candidate = *It)
			{
				if (Candidate->NPCID == NPCID)
				{
					return Candidate;
				}
			}
		}
		return nullptr;
	}

	ACWInteractableActor* FindInteractableByID(UWorld* World, FName InteractableID)
	{
		if (!World || InteractableID.IsNone())
		{
			return nullptr;
		}
		for (TActorIterator<ACWInteractableActor> It(World); It; ++It)
		{
			if (ACWInteractableActor* Actor = *It)
			{
				if (Actor->InteractableID == InteractableID)
				{
					return Actor;
				}
			}
		}
		return nullptr;
	}

	FVector ResolveZoneOrTargetDestination(UWorld* World, FName TargetID, const FVector& FallbackOrigin)
	{
		if (ACWNPCCharacter* TargetNPC = FindNPCByID(World, TargetID))
		{
			return TargetNPC->GetActorLocation();
		}
		if (ACWInteractableActor* TargetProp = FindInteractableByID(World, TargetID))
		{
			return TargetProp->GetActorLocation();
		}
		if (TargetID == FName(TEXT("Zone_ApothecaryCellar")))
		{
			return FVector(880.0f, -350.0f, 96.0f);
		}
		if (TargetID == FName(TEXT("Zone_StableAndStudyYard")))
		{
			return FVector(980.0f, 240.0f, 96.0f);
		}
		if (TargetID == FName(TEXT("Zone_GreatHall")))
		{
			return FVector(280.0f, 0.0f, 96.0f);
		}
		return FallbackOrigin + FVector(300.0f, 0.0f, 0.0f);
	}

	FCWSemanticQueryContext BuildFullContext(UWorld* World, ACWNPCCharacter* TargetNPC, const FCWSemanticQueryContext& RawContext)
	{
		FCWSemanticQueryContext Ctx = RawContext;
		Ctx.TargetNPCID = TargetNPC ? TargetNPC->NPCID : RawContext.TargetNPCID;
		if (Ctx.OptionalTargetID.IsNone())
		{
			Ctx.OptionalTargetID = FName(TEXT("None"));
		}

		ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
		if (GM && GM->WorldState)
		{
			Ctx.PlayerCoins = GM->WorldState->GetItemCount(FName(TEXT("Player_Inventory")), FName(TEXT("Item_PlayerCoins")));

			// 仅向语义层暴露非涉密公开认知（NPCBeliefs + 已公开真相关闭键），严禁全量泄漏秘密 WorldTruth
			for (const auto& Kvp : GM->WorldState->GetNPCBeliefsMap())
			{
				Ctx.VisibleNPCBeliefs.Add(Kvp.Key, Kvp.Value);
			}
			if (GM->WorldState->IsWorldTruthTrue(FName(TEXT("Truth.CipherBox.Destroyed"))))
			{
				Ctx.VisibleNPCBeliefs.Add(FName(TEXT("Truth.CipherBox.Destroyed")), TEXT("true"));
			}
			if (GM->WorldState->IsWorldTruthTrue(FName(TEXT("Truth.Vael.InCellar"))))
			{
				Ctx.VisibleNPCBeliefs.Add(FName(TEXT("Truth.Vael.InCellar")), TEXT("true"));
			}

			// 组装玩家已掌握的事实与背包持有摘要（过滤内部 TopicFact_ 避免稀释 AI 注意力）
			TArray<FString> KnownParts;
			for (const auto& FP : GM->WorldState->GetGlobalFacts())
			{
				const FString KeyStr = FP.Key.ToString();
				if (KeyStr.StartsWith(TEXT("TopicFact_")))
				{
					continue;
				}
				KnownParts.Add(FString::Printf(TEXT("Fact:%s(%s)"), *KeyStr, *FCWItemUtils::GetItemDisplayName(FP.Key).ToString()));
			}
			if (const FCWItemStackContainer* PlayerInv = GM->WorldState->FindContainer(FName(TEXT("Player_Inventory"))))
			{
				TArray<FString> InvNames;
				for (const FCWItemStack& Stk : PlayerInv->Stacks)
				{
					if (Stk.Count > 0 && Stk.ItemID != FName(TEXT("Item_PlayerCoins")))
					{
						InvNames.Add(FString::Printf(TEXT("%s x%d"), *Stk.ItemID.ToString(), Stk.Count));
					}
				}
				if (InvNames.Num() > 0)
				{
					KnownParts.Add(FString::Printf(TEXT("HeldItems:[%s]"), *FString::Join(InvNames, TEXT(", "))));
				}
			}
			const int32 PlayerBounty = GM->WorldState->GetBounty(FName(TEXT("Player")));
			if (PlayerBounty > 0)
			{
				KnownParts.Add(FString::Printf(TEXT("PlayerBounty:%d"), PlayerBounty));
			}
			Ctx.PlayerKnownSummary = KnownParts.Num() > 0 ? FString::Join(KnownParts, TEXT(" | ")) : TEXT("None");
		}

		if (TargetNPC)
		{
			FString AlertStr = TEXT("Normal");
			if (ACWAIController* AI = TargetNPC->GetCWAIController())
			{
				if (AI->GetAlertLevel() == ECWAlertLevel::Hostile) AlertStr = TEXT("Hostile");
				else if (AI->GetAlertLevel() == ECWAlertLevel::Suspicious) AlertStr = TEXT("Suspicious");
			}
			const FName RoleName = TargetNPC->SpecialStats ? TargetNPC->SpecialStats->RoleName : NAME_None;
			TArray<FString> CapStrs;
			for (ECWNPCCapability Cap : UCWCausalOntologyLibrary::GetNPCCapabilities(TargetNPC->NPCID))
			{
				CapStrs.Add(UCWCausalOntologyLibrary::CapabilityToTagString(Cap));
			}
			Ctx.NPCSituationSummary = FString::Printf(TEXT("DisplayName=%s; Role=%s; Alert=%s; Caps=[%s]"),
				*TargetNPC->DisplayName.ToString(), *RoleName.ToString(), *AlertStr, *FString::Join(CapStrs, TEXT(",")));

			if (TargetNPC->ActionRuleSet)
			{
				Ctx.AllowedVerbs = TargetNPC->ActionRuleSet->AllowedVerbs;
			}
		}
		if (GM && GM->QuestSubsystem)
		{
			for (const auto& Pair : GM->QuestSubsystem->RegisteredNodes)
			{
				if (GM->QuestSubsystem->NodeStates.FindRef(Pair.Key) == ECWQuestNodeState::Active)
				{
					Ctx.ActiveQuestNodes.Add(Pair.Key);
				}
			}
		}
		return Ctx;
	}
}

FCWPickpocketAttemptResult UCWSemanticNegotiationService::ExecutePlantItemAttempt(UWorld* World,
	ACWNPCCharacter* TargetNPC,
	int32 PlayerInvIndex)
{
	FCWPickpocketAttemptResult Result;
	if (!World || !TargetNPC)
	{
		return Result;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0);
	ACWCharacter* PlayerChar = Cast<ACWCharacter>(PlayerPawn);
	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		return Result;
	}

	if (!PlayerChar || !PlayerChar->IsInStealthMode())
	{
		Result.bValidAttempt = true;
		Result.NotificationMsg = TEXT("【潜行塞入失败】必须处于潜行蹲伏 [Ctrl/C] 且避开视线盲区才能暗中塞入物品！");
		Result.NotificationColor = FLinearColor(1.0f, 0.35f, 0.25f);
		return Result;
	}

	const FName PlayerInv(TEXT("Player_Inventory"));
	const FCWItemStackContainer* PlayerCont = GM->WorldState->FindContainer(PlayerInv);
	if (!PlayerCont || !PlayerCont->Stacks.IsValidIndex(PlayerInvIndex))
	{
		Result.bValidAttempt = true;
		Result.NotificationMsg = TEXT("无效的背包道具槽位。");
		Result.NotificationColor = FLinearColor(1.0f, 0.4f, 0.2f);
		return Result;
	}

	const FCWItemStack SelectedStack = PlayerCont->Stacks[PlayerInvIndex];
	if (SelectedStack.Count <= 0 || !SelectedStack.bCanPlant)
	{
		Result.bValidAttempt = true;
		Result.NotificationMsg = TEXT("该物品体积或性质不允许暗中塞入他人随身口袋！");
		Result.NotificationColor = FLinearColor(1.0f, 0.4f, 0.2f);
		return Result;
	}

	// 检查目击视线
	bool bWitnessed = TargetNPC->CanSeeActor(PlayerChar);
	if (!bWitnessed)
	{
		for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
		{
			if (ACWNPCCharacter* Other = *It)
			{
				if (Other != TargetNPC && !Other->IsDead() && Other->CanSeeActor(PlayerChar))
				{
					bWitnessed = true;
					break;
				}
			}
		}
	}

	Result.bValidAttempt = true;
	if (bWitnessed)
	{
		Result.bSuccess = false;
		Result.bShouldCloseModal = true;
		GM->WorldSimulation->AddBounty(FName(TEXT("Player")), 25);
		if (ACWAIController* AI = TargetNPC->GetCWAIController())
		{
			AI->EmitBark(FText::FromString(TEXT("喂！你的手往我兜里塞什么东西？！")));
			AI->TriggerHostileCombat(PlayerChar);
		}
		Result.NotificationMsg = TEXT("【潜行暴露！】你在众目睽睽之下试图往NPC口袋塞物被当场抓获！");
		Result.NotificationColor = FLinearColor(1.0f, 0.15f, 0.15f);
		return Result;
	}

	if (GM->WorldSimulation->PlantItem(PlayerInv, TargetNPC->NPCID, SelectedStack.ItemID, 1))
	{
		Result.bSuccess = true;
		const FText DisplayName = FCWItemUtils::GetItemDisplayName(SelectedStack.ItemID);
		UCWWorldActionService::RefreshPlayerInventoryStats(GM->WorldState, PlayerPawn);
		Result.NotificationMsg = FString::Printf(
			TEXT("【暗中栽赃成功】已将【%s】悄无声息塞入 %s 的随身口袋！"),
			*DisplayName.ToString(),
			*TargetNPC->DisplayName.ToString());
		Result.NotificationColor = FLinearColor(0.35f, 0.95f, 0.55f);
	}
	return Result;
}

FCWPostGateVerdict UCWSemanticNegotiationService::ApplyPostGateVerdict(UWorld* World,
	ACWNPCCharacter* TargetNPC,
	const FCWSemanticQueryContext& Context,
	const FCWPostGateVerdict& InVerdict,
	FString& OutControlledDialogue,
	const FString& InPolishedDialogueOverride)
{
	FCWPostGateVerdict Verdict = InVerdict;
	if (!World || !TargetNPC)
	{
		return Verdict;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		return Verdict;
	}

	// 1. 始终先由 TextAssembler 生成门禁后置确定性基准台词（方向一），再按需采纳二段式后置润色结果（方向二）
	// 严格忽略 Stage 1 任何未授权前门控 [D:...] 输出，彻底根绝预泄与分裂幻觉
	if (!GM->TextAssembler)
	{
		GM->TextAssembler = NewObject<UCWTextAssembler>(GM);
	}
	const FName PrimaryChip = Context.SelectedChipIDs.Num() > 0 ? Context.SelectedChipIDs[0] : NAME_None;
	const FString AssembledDialogue = GM->TextAssembler->AssembleFromVerdict(
		TargetNPC->NPCID,
		Verdict,
		PrimaryChip,
		TargetNPC->DialogueState);
	OutControlledDialogue = !InPolishedDialogueOverride.IsEmpty() ? InPolishedDialogueOverride : AssembledDialogue;

	// 记录门禁裁决与最终输出对白日志 (CausalWorld.log + AI_Interactions.log)
	{
		const FString GateLine = FString::Printf(
			TEXT("[AI-GATE] NPC=%s | Allowed=%s | Intercepted=%s(%s) | FinalVerb=%d Target=%s Tier=%d | Draft=%s | FinalDialogue=%s"),
			*TargetNPC->NPCID.ToString(),
			Verdict.bAllowed ? TEXT("true") : TEXT("false"),
			Verdict.bInterceptedByGate ? TEXT("true") : TEXT("false"),
			*Verdict.InterceptReason,
			static_cast<int32>(Verdict.FinalSlots.Verb),
			*Verdict.FinalSlots.TargetID.ToString(),
			static_cast<int32>(Verdict.FinalSlots.Tier),
			*AssembledDialogue,
			*OutControlledDialogue);
		UE_LOG(LogCW, Display, TEXT("%s"), *GateLine);
		const FString TracePath = FPaths::ProjectSavedDir() / TEXT("Logs/AI_Interactions.log");
		FFileHelper::SaveStringToFile(
			FString::Printf(TEXT("[%s] %s\n"), *FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M:%S")), *GateLine),
			*TracePath,
			FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
			&IFileManager::Get(),
			FILEWRITE_Append);
	}

	// 2. 写回局部认知更新 (NPCBeliefs)
	for (const auto& Pair : Verdict.BeliefUpdates)
	{
		GM->WorldSimulation->SetNPCBelief(Pair.Key, Pair.Value);
	}

	// 3. 软门禁没收伪证与追加悬赏 (TC-06)
	const FName PlayerInv(TEXT("Player_Inventory"));
	if (Verdict.bConfiscateForgedItem)
	{
		GM->WorldSimulation->DestroyItemWithTruth(
			PlayerInv,
			FName(TEXT("Item_FakePlagueNote")),
			1,
			FName(TEXT("Truth.FakePlagueNote.Confiscated")));
		if (Verdict.BountyDelta > 0)
		{
			GM->WorldSimulation->AddBounty(FName(TEXT("Player")), Verdict.BountyDelta);
		}
		GM->WorldSimulation->EmitEvent(
			FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Crime.Forgery")), false),
			FName(TEXT("Player")),
			TargetNPC->NPCID,
			TEXT("{\"Confiscated\":\"Item_FakePlagueNote\"}"));
		UCWWorldActionService::RefreshPlayerInventoryStats(GM->WorldState, UGameplayStatics::GetPlayerPawn(World, 0));
	}

	// 4. 货币与筹码消耗
	if (Verdict.CoinCost > 0)
	{
		GM->WorldSimulation->MoveItem(
			PlayerInv,
			TargetNPC->GetPocketContainerID(),
			FName(TEXT("Item_PlayerCoins")),
			Verdict.CoinCost);
		UCWWorldActionService::RefreshPlayerInventoryStats(GM->WorldState, UGameplayStatics::GetPlayerPawn(World, 0));
	}

	// 5. 若被门禁拦截或仅言语答复 (Verb.None)，直接结束
	if (!Verdict.bAllowed || Verdict.FinalSlots.Verb == ECWWorldVerb::None)
	{
		return Verdict;
	}

	// 6. Two-Beat 原语：InspectTarget / DispatchMove / EngageHostile 仅先发出 Beat-1 指令并驱动物理移动
	if (Verdict.bRequiresTwoBeat)
	{
		if (ACWAIController* AI = TargetNPC->GetCWAIController())
		{
			const FVector Dest = ResolveZoneOrTargetDestination(World, Verdict.FinalSlots.TargetID, TargetNPC->GetActorLocation());
			AI->StartTwoBeatAction(Verdict.FinalSlots.Verb, Verdict.FinalSlots.TargetID, Dest, 30.0f);
		}
		return Verdict;
	}

	// 7. 即时原语执行：PerformService / TransferItem / GrantAccess / ModifyRelation / UpdateBelief
	const ECWWorldVerb Verb = Verdict.FinalSlots.Verb;
	const FName TargetID = Verdict.FinalSlots.TargetID;
	const FName PocketID = TargetNPC->GetPocketContainerID();

	if (Verb == ECWWorldVerb::PerformService)
	{
		if (UCWCausalOntologyLibrary::HasCausalProperty(TargetID, ECWCausalProperty::Toxic) ||
			TargetID == FName(TEXT("Item_SedativeVial")) || TargetID == FName(TEXT("Item_AconiteResidue")))
		{
			// 通用毒理分析原语：无论检验残余毒药瓶还是乌头碱残粉，均揭示剧毒真相并推动执法者起疑
			GM->WorldSimulation->SetNPCBelief(FName(TEXT("Belief.Player.PoisonIsAconite")), TEXT("true"));
			GM->WorldSimulation->SetNPCBelief(FName(TEXT("Belief.Vael.SuspectsPoison")), TEXT("true"));
			FCWSemanticEntry PoisonFact;
			PoisonFact.EntryID = FName(TEXT("Belief.Player.PoisonIsAconite"));
			PoisonFact.PayloadType = ECWPayloadType::Clue;
			PoisonFact.DisplayName = FText::FromString(TEXT("鉴毒结论：物证确含致命乌头碱"));
			PoisonFact.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Cat.Clue")), false);
			PoisonFact.AtomicTuple.SubjectEntityID = FName(TEXT("NPC_CaravanMasterDorn"));
			PoisonFact.AtomicTuple.ActionOrEffectTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Service.Performed")), false);
			PoisonFact.AtomicTuple.ObjectEntityID = TargetID;
			GM->WorldSimulation->AddGlobalFact(PoisonFact);
			if (GM->QuestSubsystem)
			{
				GM->QuestSubsystem->NodeStates.Add(FName(TEXT("Q1_GatherClue")), ECWQuestNodeState::Completed);
			}
		}
		else if (TargetID == FName(TEXT("Item_FakePlagueNote")))
		{
			// TC-02: 涅拉签发伪造疫病诊断书
			if (!GM->WorldState->HasItem(PlayerInv, FName(TEXT("Item_FakePlagueNote"))))
			{
				FCWItemStack ForgedNote(FName(TEXT("Item_FakePlagueNote")), 1, false, TargetNPC->NPCID, 0.1f, 0);
				ForgedNote.bCanPlant = true;
				GM->WorldSimulation->AddItemStack(PlayerInv, ForgedNote);
				UCWWorldActionService::RefreshPlayerInventoryStats(GM->WorldState, UGameplayStatics::GetPlayerPawn(World, 0));
			}
		}
		GM->WorldSimulation->EmitEvent(
			FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Service.Performed")), false),
			TargetNPC->NPCID,
			TargetID,
			TEXT("{\"Source\":\"PostGateVerdict\"}"));
	}
	else if (Verb == ECWWorldVerb::TransferItem)
	{
		if (GM->WorldState->HasItem(PocketID, TargetID, 1))
		{
			GM->WorldSimulation->MoveItem(PocketID, PlayerInv, TargetID, 1);
		}
		else
		{
			FCWItemStack GrantedItem(TargetID, 1, false, TargetNPC->NPCID, 0.2f, 50);
			GrantedItem.bCanPlant = true;
			GM->WorldSimulation->AddItemStack(PlayerInv, GrantedItem);
		}
		UCWWorldActionService::RefreshPlayerInventoryStats(GM->WorldState, UGameplayStatics::GetPlayerPawn(World, 0));

		// 若交付真密匣换取皇家通行证，完成 Q2 与 Q3
		if (TargetID == FName(TEXT("Item_RoyalPass")) && GM->QuestSubsystem)
		{
			if (Context.SelectedChipIDs.Contains(FName(TEXT("Item_CipherBox"))))
			{
				GM->WorldSimulation->MoveItem(PlayerInv, PocketID, FName(TEXT("Item_CipherBox")), 1);
				GM->QuestSubsystem->NodeStates.Add(FName(TEXT("Q2_DeliverOrScam")), ECWQuestNodeState::Completed);
			}
			else
			{
				GM->QuestSubsystem->NodeStates.Add(FName(TEXT("Q1_CaseVerdict")), ECWQuestNodeState::Completed);
			}
		}
	}
	else if (Verb == ECWWorldVerb::GrantAccess)
	{
		// 若支付真/假密匣，转移给收货 NPC
		if (Context.SelectedChipIDs.Contains(FName(TEXT("Item_BlankDecoyBox"))))
		{
			GM->WorldSimulation->MoveItem(PlayerInv, PocketID, FName(TEXT("Item_BlankDecoyBox")), 1);
			UCWWorldActionService::RefreshPlayerInventoryStats(GM->WorldState, UGameplayStatics::GetPlayerPawn(World, 0));
			// TC-07: 启动 45 秒诱饵匣核验延迟计时器，并给出清晰伏笔提示
			if (TargetNPC->NPCID == FName(TEXT("NPC_CaravanMasterDorn")) && GM->InteractionDispatcher)
			{
				GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.DecoyTimer.NPC_CaravanMasterDorn")), TEXT("Active"));
				if (ACWAIController* DornAI = TargetNPC->GetCWAIController())
				{
					DornAI->EmitBark(FText::FromString(TEXT("哼，份量倒是有点轻……先让你出院门，回头我立刻撬开验货，别跟我耍花招！")));
				}
				TWeakObjectPtr<UCWInteractionFlowDispatcher> WeakDisp(GM->InteractionDispatcher);
				TWeakObjectPtr<UWorld> WeakWorld(World);
				FTimerHandle WarningTimerHandle;
				World->GetTimerManager().SetTimer(
					WarningTimerHandle,
					[WeakWorld]()
					{
						if (!WeakWorld.IsValid()) { return; }
						if (ACWGameModeBase* InnerGM = WeakWorld->GetAuthGameMode<ACWGameModeBase>())
						{
							if (InnerGM->WorldState &&
								InnerGM->WorldState->GetWorldTruth(FName(TEXT("Truth.DecoyTimer.NPC_CaravanMasterDorn"))) == TEXT("Active"))
							{
								if (ACWNPCCharacter* Dorn = FindNPCByID(WeakWorld.Get(), FName(TEXT("NPC_CaravanMasterDorn"))))
								{
									if (!Dorn->IsDead())
									{
										if (ACWAIController* AI = Dorn->GetCWAIController())
										{
											AI->EmitBark(FText::FromString(TEXT("多恩在货车旁停住脚步，掏出铁钎正打算撬开那只木匣验货……")));
										}
									}
								}
							}
						}
					},
					22.0f,
					false);
				World->GetTimerManager().SetTimer(
					GM->InteractionDispatcher->DecoyInspectTimerHandle,
					[WeakDisp, WeakWorld]()
					{
						if (WeakDisp.IsValid() && WeakWorld.IsValid())
						{
							WeakDisp->TriggerDecoyBoxInspection(WeakWorld.Get());
						}
					},
					45.0f,
					false);
			}
		}
		else if (Context.SelectedChipIDs.Contains(FName(TEXT("Item_CipherBox"))))
		{
			GM->WorldSimulation->MoveItem(PlayerInv, PocketID, FName(TEXT("Item_CipherBox")), 1);
			UCWWorldActionService::RefreshPlayerInventoryStats(GM->WorldState, UGameplayStatics::GetPlayerPawn(World, 0));
		}

		if (TargetID == FName(TEXT("Gate_CellarVent")))
		{
			GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.Vent.Unlocked")), TEXT("true"));
		}
		else
		{
			GM->WorldSimulation->SetWorldTruth(FName(*FString::Printf(TEXT("Truth.GateUnlocked.%s"), *TargetID.ToString())), TEXT("true"));
		}

		GM->WorldSimulation->EmitEvent(
			FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Gate.Open")), false),
			TargetNPC->NPCID,
			TargetID,
			TEXT("{\"Reason\":\"Verb.GrantAccess\"}"));

		if (GM->QuestSubsystem)
		{
			if (TargetID == FName(TEXT("Gate_BellTowerSecret")) || TargetID == FName(TEXT("Gate_StableExit")))
			{
				GM->QuestSubsystem->NodeStates.Add(FName(TEXT("Q2_DeliverOrScam")), ECWQuestNodeState::Completed);
				GM->QuestSubsystem->NodeStates.Add(FName(TEXT("Q3_EscapeAbbey")), ECWQuestNodeState::Completed);
			}
		}
	}
	else if (Verb == ECWWorldVerb::UpdateBelief)
	{
		if (TargetNPC->NPCID == FName(TEXT("NPC_InquisitorVael")))
		{
			GM->WorldSimulation->SetNPCBelief(FName(TEXT("Belief.Vael.SuspectsPoison")), TEXT("true"));
		}
		if (GM->QuestSubsystem)
		{
			GM->QuestSubsystem->NodeStates.Add(FName(TEXT("Q1_GatherClue")), ECWQuestNodeState::Completed);
		}
	}
	else if (Verb == ECWWorldVerb::ModifyRelation)
	{
		// TC-08: 离间商队领队多恩与裁判官维尔，Relation <= -50 触发真 NPC 火并
		const FName OtherNPC = TargetID;
		const int32 NewRelation = GM->WorldSimulation->ModifyRelation(TargetNPC->NPCID, OtherNPC, -80);
		if (NewRelation <= -50)
		{
			ACWNPCCharacter* Dorn = FindNPCByID(World, TargetNPC->NPCID);
			ACWNPCCharacter* Vael = FindNPCByID(World, OtherNPC);
			if (Dorn && Vael)
			{
				if (ACWAIController* DornAI = Dorn->GetCWAIController())
				{
					DornAI->EmitBark(FText::FromString(TEXT("什么？！那条老狗竟想吞掉我们的货？弟兄们，先下手为强！")));
					DornAI->TriggerHostileCombat(Vael);
				}
				if (ACWAIController* VaelAI = Vael->GetCWAIController())
				{
					VaelAI->EmitBark(FText::FromString(TEXT("大胆走私犯竟敢当堂行凶！格杀勿论！")));
					VaelAI->TriggerHostileCombat(Dorn);
				}
			}
		}
	}

	return Verdict;
}

FCWPostGateVerdict UCWSemanticNegotiationService::ExecuteOfferTraySync(UWorld* World,
	ACWNPCCharacter* TargetNPC,
	const FCWSemanticQueryContext& RawContext,
	FString& OutControlledDialogue)
{
	FCWPostGateVerdict Verdict;
	if (!World || !TargetNPC)
	{
		return Verdict;
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM)
	{
		return Verdict;
	}

	const FCWSemanticQueryContext FullCtx = BuildFullContext(World, TargetNPC, RawContext);
	const FCWSevenSlotOutput Proposed = UCWMockSemanticProvider::EvaluateDeterministic7Slot(FullCtx);
	Verdict = UCWActionValidator::ValidateSemanticAction(GM->WorldState, TargetNPC->ActionRuleSet, FullCtx, Proposed);
	return ApplyPostGateVerdict(World, TargetNPC, FullCtx, Verdict, OutControlledDialogue);
}

FGuid UCWSemanticNegotiationService::SubmitOfferTrayAsync(
	UCWInteractionFlowDispatcher* Dispatcher,
	UWorld* World,
	ACWNPCCharacter* TargetNPC,
	const FCWSemanticQueryContext& RawContext,
	TFunction<void(const FCWPostGateVerdict&, const FString&)> OnResolved)
{
	if (!Dispatcher || !World || !TargetNPC)
	{
		return FGuid();
	}

	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM)
	{
		return FGuid();
	}

	if (!GM->SemanticProvider)
	{
		GM->SemanticProvider = NewObject<UCWHttpSemanticProvider>(GM);
	}

	// 取消同一对话中的挂起请求，确保无竞态幽灵执行
	if (Dispatcher->PendingSemanticRequestId.IsValid())
	{
		Dispatcher->CancelPendingOfferTray(Dispatcher->PendingTargetNPC.Get());
	}

	Dispatcher->PendingTargetNPC = TargetNPC;
	const FCWSemanticQueryContext FullCtx = BuildFullContext(World, TargetNPC, RawContext);

	// Beat 0: 通知 AI 进入 0.7s 思索沉吟
	if (ACWAIController* AI = TargetNPC->GetCWAIController())
	{
		AI->StartContemplation(0.7f);
	}

	TWeakObjectPtr<UCWInteractionFlowDispatcher> WeakSelf(Dispatcher);
	TWeakObjectPtr<UWorld> WeakWorld(World);
	TWeakObjectPtr<ACWNPCCharacter> WeakNPC(TargetNPC);

	Dispatcher->PendingSemanticRequestId = GM->SemanticProvider->RequestSemanticRouteAsync(
		FullCtx,
		FOnSemanticRouteCompleted::CreateLambda(
		[WeakSelf, WeakWorld, WeakNPC, FullCtx, OnResolved](const FGuid& ReqId, bool /*bSuccess*/, const FCWSevenSlotOutput& Proposed)
		{
			if (!WeakSelf.IsValid() || !WeakWorld.IsValid() || !WeakNPC.IsValid())
			{
				return;
			}
			// 若已被 Esc 取消，严格丢弃延迟到达回调
			if (WeakSelf->PendingSemanticRequestId != ReqId)
			{
				return;
			}

			ACWNPCCharacter* NPC = WeakNPC.Get();
			ACWGameModeBase* InnerGM = WeakWorld->GetAuthGameMode<ACWGameModeBase>();
			if (!InnerGM)
			{
				WeakSelf->PendingSemanticRequestId.Invalidate();
				if (ACWAIController* AI = NPC->GetCWAIController())
				{
					AI->StopContemplation();
				}
				return;
			}

			FCWPostGateVerdict Verdict = UCWActionValidator::ValidateSemanticAction(
				InnerGM->WorldState,
				NPC->ActionRuleSet,
				FullCtx,
				Proposed);

			if (!InnerGM->TextAssembler)
			{
				InnerGM->TextAssembler = NewObject<UCWTextAssembler>(InnerGM);
			}
			const FName PrimaryChip = FullCtx.SelectedChipIDs.Num() > 0 ? FullCtx.SelectedChipIDs[0] : NAME_None;
			const FString DraftDialogue = InnerGM->TextAssembler->AssembleFromVerdict(
				NPC->NPCID,
				Verdict,
				PrimaryChip,
				NPC->DialogueState);

			const bool bRunStage2Polish = InnerGM->SemanticProvider && UCWHttpSemanticProvider::ShouldUsePostGatePolish();
			if (!bRunStage2Polish)
			{
				WeakSelf->PendingSemanticRequestId.Invalidate();
				if (ACWAIController* AI = NPC->GetCWAIController())
				{
					AI->StopContemplation();
				}
				FString FinalDialogue;
				Verdict = ApplyPostGateVerdict(WeakWorld.Get(), NPC, FullCtx, Verdict, FinalDialogue, DraftDialogue);
				if (OnResolved)
				{
					OnResolved(Verdict, FinalDialogue);
				}
				return;
			}

			// Stage 2: 二段式门禁后置润色（保持 Beat-0 思索沉吟，且允许玩家随时 Esc 取消）
			if (ACWAIController* AI = NPC->GetCWAIController())
			{
				AI->StartContemplation(1.8f);
			}

			FCWPostGatePolishContext PolishCtx;
			PolishCtx.TargetNPCID = NPC->NPCID;
			PolishCtx.SpeakerDisplayName = NPC->DisplayName.IsEmpty()
				? InnerGM->TextAssembler->ResolveEntityDisplayName(NPC->NPCID)
				: NPC->DisplayName.ToString();
			PolishCtx.NPCPersonaSummary = FString::Printf(
				TEXT("身份=%s; 性格倾向=%s"),
				NPC->SpecialStats ? *NPC->SpecialStats->RoleName.ToString() : TEXT("Civilian"),
				NPC->SpecialStats ? *NPC->SpecialStats->Traits.ToStringSimple() : TEXT("Default"));
			PolishCtx.Intent = FullCtx.Intent;
			PolishCtx.AuthoritativeVerdict = Verdict;
			PolishCtx.DraftDialogue = DraftDialogue;
			PolishCtx.ScenarioTag = FullCtx.ScenarioTag;
			PolishCtx.TargetDisplayName = InnerGM->TextAssembler->ResolveEntityDisplayName(Verdict.FinalSlots.TargetID);
			for (const FName& ChipID : FullCtx.SelectedChipIDs)
			{
				FString ChipLabel = InnerGM->TextAssembler->ResolveEntityDisplayName(ChipID);
				if (ChipLabel.IsEmpty())
				{
					ChipLabel = FCWItemUtils::GetItemDisplayName(ChipID).ToString();
				}
				if (!ChipLabel.IsEmpty() && !ChipLabel.StartsWith(TEXT("Item_")) && !ChipLabel.StartsWith(TEXT("Fact_")))
				{
					PolishCtx.AllowedChipDisplayNames.Add(ChipLabel);
				}
			}

			WeakSelf->PendingSemanticRequestId = InnerGM->SemanticProvider->RequestPostGatePolishAsync(
				PolishCtx,
				FOnPostGatePolishCompleted::CreateLambda(
				[WeakSelf, WeakWorld, WeakNPC, FullCtx, Verdict, DraftDialogue, OnResolved](const FGuid& Stage2Id, bool /*bPolishOk*/, const FString& PolishedLine)
				{
					if (!WeakSelf.IsValid() || !WeakWorld.IsValid() || !WeakNPC.IsValid())
					{
						return;
					}
					if (WeakSelf->PendingSemanticRequestId != Stage2Id)
					{
						return;
					}
					WeakSelf->PendingSemanticRequestId.Invalidate();

					ACWNPCCharacter* Stage2NPC = WeakNPC.Get();
					if (ACWAIController* AI = Stage2NPC->GetCWAIController())
					{
						AI->StopContemplation();
					}

					FString FinalDialogue;
					const FString EffectiveOverride = PolishedLine.IsEmpty() ? DraftDialogue : PolishedLine;
					const FCWPostGateVerdict SettledVerdict = ApplyPostGateVerdict(
						WeakWorld.Get(),
						Stage2NPC,
						FullCtx,
						Verdict,
						FinalDialogue,
						EffectiveOverride);

					if (OnResolved)
					{
						OnResolved(SettledVerdict, FinalDialogue);
					}
				}));
		}));

	return Dispatcher->PendingSemanticRequestId;
}

void UCWSemanticNegotiationService::CancelPendingOfferTray(UCWInteractionFlowDispatcher* Dispatcher, ACWNPCCharacter* TargetNPC)
{
	if (!Dispatcher) { return; }
	if (Dispatcher->PendingSemanticRequestId.IsValid())
	{
		if (UWorld* World = TargetNPC ? TargetNPC->GetWorld() : Dispatcher->GetWorld())
		{
			if (ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>())
			{
				if (GM->SemanticProvider)
				{
					GM->SemanticProvider->CancelRequest(Dispatcher->PendingSemanticRequestId);
				}
			}
		}
		Dispatcher->PendingSemanticRequestId.Invalidate();
	}

	ACWNPCCharacter* NPC = TargetNPC ? TargetNPC : Dispatcher->PendingTargetNPC.Get();
	if (NPC)
	{
		if (ACWAIController* AI = NPC->GetCWAIController())
		{
			AI->StopContemplation();
		}
	}
	Dispatcher->PendingTargetNPC.Reset();
}

void UCWSemanticNegotiationService::SettleTwoBeatAction(UCWInteractionFlowDispatcher* Dispatcher, ACWNPCCharacter* ActingNPC, ECWWorldVerb Verb, FName TargetID)
{
	if (!Dispatcher) { return; }
	if (!ActingNPC)
	{
		return;
	}
	UWorld* World = ActingNPC->GetWorld();
	ACWGameModeBase* GM = World ? World->GetAuthGameMode<ACWGameModeBase>() : nullptr;
	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		return;
	}
	if (!GM->TextAssembler)
	{
		GM->TextAssembler = NewObject<UCWTextAssembler>(GM);
	}

	if (Verb == ECWWorldVerb::InspectTarget)
	{
		// 通用 Beat-2 现场搜查：无论搜查科沃斯、多恩或任何嫌疑人，基于因果本体扫描一切违禁/毒物/赃物/栽赃物
		ACWNPCCharacter* TargetNPC = FindNPCByID(World, TargetID);
		ActingNPC->PlayGesture(FName(TEXT("Bow")), 1.35f);
		const FName TargetPocket = TargetNPC ? TargetNPC->GetPocketContainerID() : FName(*FString::Printf(TEXT("Pocket_%s"), *TargetID.ToString()));

		TArray<TPair<FName, int32>> ContrabandStacks;
		bool bFoundCipher = false;
		bool bFoundPoison = false;
		if (const FCWItemStackContainer* PocketCont = GM->WorldState->FindContainer(TargetPocket))
		{
			for (const FCWItemStack& Stk : PocketCont->Stacks)
			{
				if (Stk.Count > 0 && UCWCausalOntologyLibrary::IsContrabandOrIncriminating(Stk.ItemID, Stk.bIsPlanted))
				{
					ContrabandStacks.Emplace(Stk.ItemID, Stk.Count);
					if (Stk.ItemID == FName(TEXT("Item_CipherBox")))
					{
						bFoundCipher = true;
					}
					if (UCWCausalOntologyLibrary::HasCausalProperty(Stk.ItemID, ECWCausalProperty::Toxic))
					{
						bFoundPoison = true;
					}
				}
			}
		}

		if (ContrabandStacks.Num() > 0)
		{
			// 搜出任何违禁品、毒物或栽赃赃物：当场没收、洗脱玩家嫌疑并记录嫌疑人定罪事实
			for (const TPair<FName, int32>& Pair : ContrabandStacks)
			{
				GM->WorldSimulation->MoveItem(TargetPocket, ActingNPC->GetPocketContainerID(), Pair.Key, Pair.Value);
			}
			if (bFoundPoison)
			{
				GM->WorldSimulation->SetIsolatedNPCBelief(
					ActingNPC->NPCID, FName(TEXT("Belief.Vael.SuspectsPoison")), TEXT("true"),
					1.0f, ECWBeliefSource::PhysicalInspection, TargetID);
			}
			GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.Player.Exonerated")), TEXT("true"));
			GM->WorldSimulation->EmitEvent(
				FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Inspection.AnomalyFound")), false),
				ActingNPC->NPCID, TargetID, TEXT("{\"FoundContraband\":true}"));
			if (UCWCognitiveScheduler* CogScheduler = World->GetSubsystem<UCWCognitiveScheduler>())
			{
				CogScheduler->NotifyTwoBeatInspectionSettled(
					ActingNPC, TargetID, true,
					FString::Printf(TEXT("Inspection on %s found contraband"), *TargetID.ToString()));
			}
			if (TargetNPC && !TargetNPC->IsDead())
			{
				TargetNPC->PlayGesture(FName(TEXT("Pain")), 1.15f);
			}
			if (TargetID == FName(TEXT("NPC_AbbotCorvus")))
			{
				GM->WorldSimulation->SetNPCBelief(FName(TEXT("Belief.Vael.SuspectsCorvus")), TEXT("true"));
				GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.GateUnlocked.Gate_StudyDoor")), TEXT("true"));
				FCWSemanticEntry ArrestFact;
				ArrestFact.EntryID = FName(TEXT("Fact.Abbot.Arrested"));
				ArrestFact.PayloadType = ECWPayloadType::WorldFact;
				ArrestFact.DisplayName = FText::FromString(TEXT("修道院长科沃斯因藏匿赃物被当场拿下"));
				GM->WorldSimulation->AddGlobalFact(ArrestFact);
			}
			else
			{
				FCWSemanticEntry CaughtFact;
				CaughtFact.EntryID = FName(*FString::Printf(TEXT("Fact.%s.CaughtWithContraband"), *TargetID.ToString()));
				CaughtFact.PayloadType = ECWPayloadType::WorldFact;
				CaughtFact.DisplayName = FText::FromString(FString::Printf(TEXT("%s因口袋查获违禁赃物被当场拿获"),
					TargetNPC ? *TargetNPC->DisplayName.ToString() : *TargetID.ToString()));
				GM->WorldSimulation->AddGlobalFact(CaughtFact);
			}
			if (!GM->WorldState->HasItem(FName(TEXT("Player_Inventory")), FName(TEXT("Item_RoyalPass")), 1))
			{
				FCWItemStack RoyalPass(FName(TEXT("Item_RoyalPass")), 1, false, ActingNPC->NPCID, 0.1f, 150);
				GM->WorldSimulation->AddItemStack(FName(TEXT("Player_Inventory")), RoyalPass);
			}
			UCWWorldActionService::RefreshPlayerInventoryStats(GM->WorldState, UGameplayStatics::GetPlayerPawn(World, 0));

			if (GM->QuestSubsystem)
			{
				GM->QuestSubsystem->NodeStates.Add(FName(TEXT("Q1_CaseVerdict")), ECWQuestNodeState::Completed);
				if (bFoundCipher)
				{
					GM->QuestSubsystem->NodeStates.Add(FName(TEXT("Q2_DeliverOrScam")), ECWQuestNodeState::Completed);
				}
			}

			FString ReceiptLine;
			if (bFoundCipher)
			{
				ReceiptLine = GM->TextAssembler->AssembleBeat2Receipt(
					ActingNPC->NPCID, FName(TEXT("Beat2_Inspect_FoundCipher")), TargetID, ActingNPC->DialogueState);
			}
			else
			{
				const FString TargetLabel = TargetNPC ? TargetNPC->DisplayName.ToString() : TargetID.ToString();
				ReceiptLine = FString::Printf(TEXT("停下，%s！你贴身口袋里搜出的剧毒与违禁物证作何解释？这位旅人嫌疑已清——卫兵，将人押下！"), *TargetLabel);
			}
			if (ACWAIController* AI = ActingNPC->GetCWAIController())
			{
				AI->EmitBark(FText::FromString(ReceiptLine));
				// 若被搜出真凶级违禁品（且非已降服目标），触发执法抓捕敌对姿态
				if (bFoundPoison && TargetNPC && !TargetNPC->IsDead() && TargetID == FName(TEXT("NPC_CaravanMasterDorn")))
				{
					AI->TriggerHostileCombat(TargetNPC);
					if (ACWAIController* SuspectAI = TargetNPC->GetCWAIController())
					{
						SuspectAI->TriggerHostileCombat(ActingNPC);
					}
				}
			}
		}
		else
		{
			// 搜查无果：并未在兜里发现赃物，洗清或驳回指控
			GM->WorldSimulation->SetIsolatedNPCBelief(
				ActingNPC->NPCID, FName(TEXT("Belief.Vael.CorvusCleared")), TEXT("true"),
				1.0f, ECWBeliefSource::PhysicalInspection, TargetID);
			GM->WorldSimulation->EmitEvent(
				FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Inspection.Completed")), false),
				ActingNPC->NPCID, TargetID, TEXT("{\"FoundContraband\":false}"));
			if (UCWCognitiveScheduler* CogScheduler = World->GetSubsystem<UCWCognitiveScheduler>())
			{
				CogScheduler->NotifyTwoBeatInspectionSettled(ActingNPC, TargetID, false, TEXT(""));
			}
			const FString ReceiptLine = GM->TextAssembler->AssembleBeat2Receipt(
				ActingNPC->NPCID, FName(TEXT("Beat2_Inspect_Clean")), TargetID, ActingNPC->DialogueState);
			if (ACWAIController* AI = ActingNPC->GetCWAIController())
			{
				AI->EmitBark(FText::FromString(ReceiptLine));
			}
		}
	}
	else if (Verb == ECWWorldVerb::DispatchMove)
	{
		if (TargetID == FName(TEXT("Zone_ApothecaryCellar")))
		{
			GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.Vael.InCellar")), TEXT("true"));
		}
		const FString ReceiptLine = GM->TextAssembler->AssembleBeat2Receipt(
			ActingNPC->NPCID, FName(TEXT("Beat2_Dispatch_InCellar")), TargetID, ActingNPC->DialogueState);
		if (ACWAIController* AI = ActingNPC->GetCWAIController())
		{
			AI->EmitBark(FText::FromString(ReceiptLine));
		}
	}
	else if (Verb == ECWWorldVerb::EngageHostile)
	{
		ACWNPCCharacter* Culprit = FindNPCByID(World, TargetID);
		const FString ReceiptLine = GM->TextAssembler->AssembleBeat2Receipt(
			ActingNPC->NPCID, FName(TEXT("Beat2_Engage_Arrest")), TargetID, ActingNPC->DialogueState);
		if (ACWAIController* AI = ActingNPC->GetCWAIController())
		{
			AI->EmitBark(FText::FromString(ReceiptLine));
			if (Culprit && !Culprit->IsDead())
			{
				AI->TriggerHostileCombat(Culprit);
			}
		}
		if (Culprit && !Culprit->IsDead())
		{
			if (ACWAIController* CulpritAI = Culprit->GetCWAIController())
			{
				CulpritAI->TriggerHostileCombat(ActingNPC);
			}
		}
		if (GM->QuestSubsystem)
		{
			GM->QuestSubsystem->NodeStates.Add(FName(TEXT("Q1_CaseVerdict")), ECWQuestNodeState::Completed);
		}
	}
}

void UCWSemanticNegotiationService::TriggerDecoyBoxInspection(UCWInteractionFlowDispatcher* Dispatcher, UWorld* World)
{
	if (!Dispatcher) { return; }
	if (!World)
	{
		return;
	}
	ACWGameModeBase* GM = World->GetAuthGameMode<ACWGameModeBase>();
	if (!GM || !GM->WorldSimulation || !GM->WorldState)
	{
		return;
	}

	const FName DornPocket(TEXT("Pocket_NPC_CaravanMasterDorn"));
	if (GM->WorldState->HasItem(DornPocket, FName(TEXT("Item_BlankDecoyBox")), 1))
	{
		GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.DecoyTimer.NPC_CaravanMasterDorn")), TEXT("Expired"));
		GM->WorldSimulation->SetNPCBelief(FName(TEXT("Belief.Dorn.DiscoveredScam")), TEXT("true"));
		GM->WorldSimulation->AddBounty(FName(TEXT("Player")), 40);

		if (ACWNPCCharacter* Dorn = FindNPCByID(World, FName(TEXT("NPC_CaravanMasterDorn"))))
		{
			if (ACWAIController* AI = Dorn->GetCWAIController())
			{
				AI->EmitBark(FText::FromString(TEXT("该死的骗子！这只铁匣里面全是废铁！给我追杀那个小子！")));
				AI->TriggerHostileCombat(UGameplayStatics::GetPlayerPawn(World, 0));
			}
		}
	}
}
