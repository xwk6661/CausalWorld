// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/Benchmark/CWBenchmarkMirehavenSuite.h"
// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/CWBenchmarkRunner.h"
#include "Core/CWGameModeBase.h"
#include "UI/CWInventoryWidget.h"
#include "Combat/CWCombatComponent.h"
#include "Combat/CWWeaponDataAsset.h"
#include "Combat/CWTargetingComponent.h"
#include "Combat/ICWCombatEntityInterface.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWWorldSimulation.h"
#include "Simulation/CWTagMatcher.h"
#include "Simulation/Quest/CWDeclarativeQuestSubsystem.h"
#include "Dialogue/CWAgentMind.h"
#include "Dialogue/CWSemanticProvider.h"
#include "Dialogue/CWMockSemanticProvider.h"
#include "Dialogue/CWHttpSemanticProvider.h"
#include "Dialogue/CWTextAssembler.h"
#include "Interaction/CWActionValidator.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "UI/CWOfferTrayWidget.h"
#include "Simulation/CWSpecialStatsComponent.h"
#include "Interaction/CWSmartObjectComponent.h"
#include "Simulation/Quest/CWPreemptiveFactTracker.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Dialogue/CWDialogueTypes.h"
#include "Character/CWNPCCharacter.h"
#include "Character/CWCharacter.h"
#include "AI/CWAIController.h"
#include "AI/CWNPCAIDataAsset.h"
#include "Core/CWSaveManager.h"
#include "Core/CWHUD.h"
#include "Inventory/CWItemActor.h"
#include "Interaction/CWInteractionComponent.h"
#include "Interaction/CWInteractableActor.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerStart.h"
#include "EngineUtils.h"
#include "Core/CWLog.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/App.h"


bool UCWBenchmarkMirehavenSuite::RunMirehavenSuite(UCWBenchmarkRunner* Runner)
{
	if (!Runner) { return false; }
	ACWGameModeBase* Owner = Runner->GetOwnerGameMode();
	UCWWorldState* WorldState = Runner->GetWorldState();
	UCWWorldSimulation* WorldSimulation = Runner->GetWorldSimulation();
	UCWTagMatcher* TagMatcher = Runner->GetTagMatcher();
	UCWDeclarativeQuestSubsystem* QuestSubsystem = Runner->GetQuestSubsystem();
	UCWAgentMind* AgentMind = Runner->GetAgentMind();
	UCWSaveManager* SaveManager = Runner->GetSaveManager();
	(void)Owner; (void)WorldState; (void)WorldSimulation; (void)TagMatcher;
	(void)QuestSubsystem; (void)AgentMind; (void)SaveManager;

	UE_LOG(LogCW, Display, TEXT(">>> [Step 2] 黑盐修道院与 7-Slot 语义协议全量闭环测试 (TC-01 ~ TC-15)"));

	UWorld* World = Runner->GetWorld();
	if (!World || !Owner)
	{
		UE_LOG(LogCW, Error, TEXT("[Step2] World 或 Owner 为空！"));
		return false;
	}

	// 初始化《黑盐修道院》沙盒环境
	Owner->SetupMirehavenAbbeyScene();
	UCWWorldState* WS = Owner->WorldState;
	UCWWorldSimulation* Sim = Owner->WorldSimulation;
	if (!WS || !Sim || !Owner->InteractionDispatcher)
	{
		UE_LOG(LogCW, Error, TEXT("[Step2] WorldState / WorldSimulation / InteractionDispatcher 初始化失败"));
		return false;
	}

	// 获取或生成测试玩家（处于潜行能力基准状态）
	APawn* ExistingPawn = UGameplayStatics::GetPlayerPawn(World, 0);
	ACWCharacter* PlayerChar = Cast<ACWCharacter>(ExistingPawn);
	bool bSpawnedTempPlayer = false;
	if (!PlayerChar)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		PlayerChar = World->SpawnActor<ACWCharacter>(ACWCharacter::StaticClass(), FVector(0.f, 0.f, 92.f), FRotator::ZeroRotator, P);
		if (PlayerChar)
		{
			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				PC->Possess(PlayerChar);
			}
			bSpawnedTempPlayer = true;
		}
	}

	auto FindNPC = [World](FName ID) -> ACWNPCCharacter*
	{
		for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
		{
			if ((*It)->NPCID == ID) return *It;
		}
		return nullptr;
	};
	auto FindProp = [World](FName ID) -> ACWInteractableActor*
	{
		for (TActorIterator<ACWInteractableActor> It(World); It; ++It)
		{
			if ((*It)->InteractableID == ID) return *It;
		}
		return nullptr;
	};

	ACWNPCCharacter* Vael = FindNPC(FName(TEXT("NPC_InquisitorVael")));
	ACWNPCCharacter* Corvus = FindNPC(FName(TEXT("NPC_AbbotCorvus")));
	ACWNPCCharacter* Nera = FindNPC(FName(TEXT("NPC_ApothecaryNera")));
	ACWNPCCharacter* Dorn = FindNPC(FName(TEXT("NPC_CaravanMasterDorn")));
	if (!Vael || !Corvus || !Nera || !Dorn)
	{
		UE_LOG(LogCW, Error, TEXT("[Step2] 修道院 4 名原型 NPC 缺失"));
		return false;
	}

	auto SubmitTray = [World](ACWNPCCharacter* Target, ECWSocialIntent Intent, const TArray<FName>& Chips, FName OptTarget, FString& OutLine) -> FCWPostGateVerdict
	{
		FCWSemanticQueryContext Ctx;
		Ctx.TargetNPCID = Target->NPCID;
		Ctx.Intent = Intent;
		Ctx.SelectedChipIDs = Chips;
		Ctx.OptionalTargetID = OptTarget;
		return UCWInteractionFlowDispatcher::ExecuteOfferTraySync(World, Target, Ctx, OutLine);
	};

	const FName PlayerInv(TEXT("Player_Inventory"));

	// 给玩家测试前置物品（安神药水、草药手记、私酒账本、空铁匣、加密铁匣）
	auto GivePlayerItem = [Sim, PlayerInv](FName ItemID, int32 Count, bool bPlantable = true)
	{
		FCWItemStack S(ItemID, Count, false, FName(TEXT("Player")), 0.2f, 10);
		S.bCanPlant = bPlantable;
		Sim->AddItemStack(PlayerInv, S);
	};

	// TC-01: 请求鉴毒 (Nera + Item_SedativeVial -> Belief.Player.PoisonIsAconite & Belief.Vael.SuspectsPoison)
	GivePlayerItem(FName(TEXT("Item_SedativeVial")), 1);
	{
		FString Line;
		FCWPostGateVerdict V = SubmitTray(Nera, ECWSocialIntent::RequestService, { FName(TEXT("Item_SedativeVial")) }, FName(TEXT("Item_SedativeVial")), Line);
		if (!V.bAllowed || V.FinalSlots.Verb != ECWWorldVerb::PerformService ||
			!WS->IsNPCBeliefTrue(FName(TEXT("Belief.Player.PoisonIsAconite"))) ||
			!WS->IsNPCBeliefTrue(FName(TEXT("Belief.Vael.SuspectsPoison"))) ||
			Line.IsEmpty())
		{
			UE_LOG(LogCW, Error, TEXT("[TC-01] 鉴毒测试失败!"));
			return false;
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ TC-01 鉴毒服务与双层认知更新 PASS: %s"), *Line);
	}

	// TC-02: 胁迫涅拉伪造疫病诊断书
	GivePlayerItem(FName(TEXT("Item_ApothecaryNote")), 1);
	{
		FString Line;
		FCWPostGateVerdict V = SubmitTray(Nera, ECWSocialIntent::IntimidateOrExtort, { FName(TEXT("Item_ApothecaryNote")), FName(TEXT("Item_SedativeVial")) }, FName(TEXT("Item_FakePlagueNote")), Line);
		if (!V.bAllowed || !WS->HasItem(PlayerInv, FName(TEXT("Item_FakePlagueNote")), 1))
		{
			UE_LOG(LogCW, Error, TEXT("[TC-02] 签发伪造疫病诊断书失败!"));
			return false;
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ TC-02 胁迫签发伪造疫病诊断书 PASS"));
	}

	// TC-06: 当 Belief.Vael.SuspectsPoison==true 时向 Vael 递交伪造诊断书 -> 软门禁当场拆穿并没收+悬赏
	{
		FString Line;
		const int32 BountyBefore = WS->BountyLedger.FindRef(FName(TEXT("Player")));
		FCWPostGateVerdict V = SubmitTray(Vael, ECWSocialIntent::PersuadeOrNegotiate, { FName(TEXT("Item_FakePlagueNote")) }, FName(TEXT("None")), Line);
		if (V.bAllowed || V.FinalSlots.Feedback != ECWFeedbackStance::F_ExposeLie ||
			V.FinalSlots.Rationale != ECWRationaleCode::R_ContradictsBelief ||
			WS->HasItem(PlayerInv, FName(TEXT("Item_FakePlagueNote")), 1) ||
			WS->BountyLedger.FindRef(FName(TEXT("Player"))) <= BountyBefore)
		{
			UE_LOG(LogCW, Error, TEXT("[TC-06] 软门禁拆穿伪证失败!"));
			return false;
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ TC-06 软门禁拆穿伪证与没收追加悬赏 PASS: %s"), *Line);
	}

	// TC-05: 当 Belief.Vael.SuspectsPoison==false 时向 Vael 递交伪造诊断书 -> 软门禁放行并颁发 RoyalPass
	{
		Sim->SetNPCBelief(FName(TEXT("Belief.Vael.SuspectsPoison")), TEXT("false"));
		GivePlayerItem(FName(TEXT("Item_FakePlagueNote")), 1);
		FString Line;
		FCWPostGateVerdict V = SubmitTray(Vael, ECWSocialIntent::PersuadeOrNegotiate, { FName(TEXT("Item_FakePlagueNote")) }, FName(TEXT("None")), Line);
		if (!V.bAllowed || V.FinalSlots.Verb != ECWWorldVerb::TransferItem || !WS->HasItem(PlayerInv, FName(TEXT("Item_RoyalPass")), 1))
		{
			UE_LOG(LogCW, Error, TEXT("[TC-05] 未起疑时递交伪证换取通行证失败!"));
			return false;
		}
		Sim->RemoveItemStack(PlayerInv, FName(TEXT("Item_RoyalPass")), 1);
		UE_LOG(LogCW, Display, TEXT("  ✔ TC-05 双层认知盲区通行证欺骗 PASS"));
	}

	// TC-03: Two-Beat 搜身（未栽赃直接诬陷院长 -> Beat 1 InspectTarget -> Beat 2 查无此物）
	{
		FString Line;
		FCWPostGateVerdict V = SubmitTray(Vael, ECWSocialIntent::ExposeOrAccuse, { FName(TEXT("Item_SedativeVial")) }, FName(TEXT("NPC_AbbotCorvus")), Line);
		if (!V.bAllowed || !V.bRequiresTwoBeat || V.FinalSlots.Verb != ECWWorldVerb::InspectTarget)
		{
			UE_LOG(LogCW, Error, TEXT("[TC-03] Beat-1 InspectTarget 发起失败!"));
			return false;
		}
		if (ACWAIController* VaelAI = Vael->GetCWAIController())
		{
			VaelAI->ForceCompleteTwoBeatArrival();
		}
		if (WS->IsWorldTruthTrue(FName(TEXT("Truth.Player.Exonerated"))))
		{
			UE_LOG(LogCW, Error, TEXT("[TC-03] 院长兜里无密匣不应洗清玩家!"));
			return false;
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ TC-03 两拍诬陷搜身无果 PASS"));
	}

	// TC-04: 潜行反向扒窃 Plant Item_CipherBox 进 Corvus 口袋 -> 指控并 Beat 2 搜出真赃物！
	GivePlayerItem(FName(TEXT("Item_CipherBox")), 1, true);
	if (PlayerChar)
	{
		// TC-03 刚完成搜身，先把维尔退回大堂审讯席再潜行到院长视觉盲区背后
		Vael->SetActorLocation(FVector(380.f, -40.f, 92.f));
		Vael->SetActorRotation(FRotator(0.f, -90.f, 0.f));
		Corvus->SetActorRotation(FRotator(0.f, 0.f, 0.f));
		PlayerChar->SetActorLocation(Corvus->GetActorLocation() - FVector(160.f, 0.f, 0.f));
		PlayerChar->bIsStealthMode = true;
		const FCWItemStackContainer* PInvCont = WS->Containers.Find(PlayerInv);
		int32 CipherIdx = INDEX_NONE;
		if (PInvCont)
		{
			for (int32 i = 0; i < PInvCont->Stacks.Num(); ++i)
			{
				if (PInvCont->Stacks[i].ItemID == FName(TEXT("Item_CipherBox")))
				{
					CipherIdx = i;
					break;
				}
			}
		}
		const FCWPickpocketAttemptResult PlantRes = UCWInteractionFlowDispatcher::ExecutePlantItemAttempt(World, Corvus, CipherIdx);
		PlayerChar->bIsStealthMode = false;
		if (!PlantRes.bSuccess || !WS->HasItem(Corvus->GetPocketContainerID(), FName(TEXT("Item_CipherBox")), 1))
		{
			UE_LOG(LogCW, Error, TEXT("[TC-04] 潜行栽赃 PlantItem 失败!"));
			return false;
		}
		// 检查 bIsPlanted 标记与增量存档往返一致
		FString DeltaJson;
		if (!Sim->ExportDeltaSave(DeltaJson) || !DeltaJson.Contains(TEXT("bIsPlanted")))
		{
			UE_LOG(LogCW, Error, TEXT("[TC-04] 增量存档未能序列化 bIsPlanted/Step2 字段!"));
			return false;
		}

		FString Line;
		SubmitTray(Vael, ECWSocialIntent::ExposeOrAccuse, { FName(TEXT("Item_SedativeVial")) }, FName(TEXT("NPC_AbbotCorvus")), Line);
		if (ACWAIController* VaelAI = Vael->GetCWAIController())
		{
			VaelAI->ForceCompleteTwoBeatArrival();
		}
		if (!WS->IsWorldTruthTrue(FName(TEXT("Truth.Player.Exonerated"))) || !WS->HasItem(PlayerInv, FName(TEXT("Item_RoyalPass")), 1))
		{
			UE_LOG(LogCW, Error, TEXT("[TC-04] Beat 2 搜出栽赃密匣结算失败!"));
			return false;
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ TC-04 双向潜行栽赃 + Two-Beat 搜身实锤翻案 PASS"));
	}

	// TC-09 & TC-13: 银币购买开锁器 + 资金不足硬门禁校验 + 通风口潜行约束
	{
		FString Line;
		// 正常用起始 60 币购买 25 币开锁器 -> 剩 35 币
		FCWPostGateVerdict BuyOk = SubmitTray(Nera, ECWSocialIntent::TradeOrOffer, { FName(TEXT("Item_PlayerCoins")) }, FName(TEXT("Item_LockpickSet")), Line);
		if (!BuyOk.bAllowed || !WS->HasItem(PlayerInv, FName(TEXT("Item_LockpickSet")), 1) ||
			WS->GetItemCount(PlayerInv, FName(TEXT("Item_PlayerCoins"))) != 35)
		{
			UE_LOG(LogCW, Error, TEXT("[TC-09] 购买开锁器失败!"));
			return false;
		}
		// 清光银币测试 TC-13 资金不足硬门禁
		Sim->RemoveItemStack(PlayerInv, FName(TEXT("Item_PlayerCoins")), 35);
		FCWPostGateVerdict BuyFail = SubmitTray(Nera, ECWSocialIntent::TradeOrOffer, {}, FName(TEXT("Item_LockpickSet")), Line);
		if (BuyFail.bAllowed || BuyFail.FinalSlots.Rationale != ECWRationaleCode::R_InsufficientResources)
		{
			UE_LOG(LogCW, Error, TEXT("[TC-13] 银币不足硬门禁未能拦截!"));
			return false;
		}

		if (ACWInteractableActor* Vent = FindProp(FName(TEXT("Gate_CellarVent"))))
		{
			FString FailReason;
			PlayerChar->bIsStealthMode = false;
			if (Vent->CanInteract(PlayerChar, FailReason))
			{
				UE_LOG(LogCW, Error, TEXT("[TC-09] 地窖通风口未潜行时应禁止开启!"));
				return false;
			}
			PlayerChar->bIsStealthMode = true;
			PlayerChar->SetActorLocation(Vent->GetActorLocation() - FVector(120.f, 0.f, 0.f));
			if (!Vent->CanInteract(PlayerChar, FailReason))
			{
				UE_LOG(LogCW, Error, TEXT("[TC-09] 潜行+开锁器应当允许打开通风口! Reason=%s"), *FailReason);
				return false;
			}
			PlayerChar->bIsStealthMode = false;
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ TC-09 & TC-13 购买开锁器/通风口潜行/资金硬门禁 PASS"));
	}

	// TC-10: Two-Beat DispatchMove (Vael 持账本前往草药地窖)
	GivePlayerItem(FName(TEXT("Item_CellarLedger")), 1);
	{
		FString Line;
		FCWPostGateVerdict V = SubmitTray(Vael, ECWSocialIntent::ExposeOrAccuse, { FName(TEXT("Item_CellarLedger")) }, FName(TEXT("Zone_ApothecaryCellar")), Line);
		if (!V.bAllowed || V.FinalSlots.Verb != ECWWorldVerb::DispatchMove)
		{
			UE_LOG(LogCW, Error, TEXT("[TC-10] DispatchMove 发起失败!"));
			return false;
		}
		if (ACWAIController* VaelAI = Vael->GetCWAIController())
		{
			VaelAI->ForceCompleteTwoBeatArrival();
		}
		if (!WS->IsWorldTruthTrue(FName(TEXT("Truth.Vael.InCellar"))))
		{
			UE_LOG(LogCW, Error, TEXT("[TC-10] DispatchMove Beat-2 抵达后未设置 Truth.Vael.InCellar!"));
			return false;
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ TC-10 两拍支开裁判官前往草药地窖 PASS"));
	}

	// TC-11 & TC-12: RuleSet 越权硬门禁 + 背包未持有道具防幻觉硬门禁
	{
		FString Line;
		FCWPostGateVerdict AuthFail = SubmitTray(Nera, ECWSocialIntent::ExposeOrAccuse, {}, FName(TEXT("NPC_CaravanMasterDorn")), Line);
		if (AuthFail.bAllowed || AuthFail.FinalSlots.Tier != ECWTier::InvalidAuth || AuthFail.FinalSlots.Rationale != ECWRationaleCode::R_UnauthorizedAction)
		{
			UE_LOG(LogCW, Error, TEXT("[TC-11] Nera RuleSet 越权门禁未生效!"));
			return false;
		}

		Sim->RemoveItemStack(PlayerInv, FName(TEXT("Item_CipherBox")), 99);
		FCWPostGateVerdict InvFail = SubmitTray(Corvus, ECWSocialIntent::TradeOrOffer, { FName(TEXT("Item_CipherBox")) }, FName(TEXT("Gate_BellTowerSecret")), Line);
		if (InvFail.bAllowed || InvFail.FinalSlots.Rationale != ECWRationaleCode::R_MissingEvidenceOrItem)
		{
			UE_LOG(LogCW, Error, TEXT("[TC-12] 背包无物品交付硬门禁未生效!"));
			return false;
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ TC-11 & TC-12 RuleSet越权拦截与防幻觉背包核对 PASS"));
	}

	// TC-07: 空木匣诱饵交还多恩 + 45s 到期核验触发敌对追杀
	GivePlayerItem(FName(TEXT("Item_BlankDecoyBox")), 1);
	{
		FString Line;
		FCWPostGateVerdict DecoyOk = SubmitTray(Dorn, ECWSocialIntent::TradeOrOffer, { FName(TEXT("Item_BlankDecoyBox")) }, FName(TEXT("Gate_StableExit")), Line);
		if (!DecoyOk.bAllowed || WS->GetWorldTruth(FName(TEXT("Truth.DecoyTimer.NPC_CaravanMasterDorn"))) != TEXT("Active"))
		{
			UE_LOG(LogCW, Error, TEXT("[TC-07] 掉包诱饵未激活 45 秒延时检测!"));
			return false;
		}
		Owner->InteractionDispatcher->TriggerDecoyBoxInspection(World);
		if (WS->GetWorldTruth(FName(TEXT("Truth.DecoyTimer.NPC_CaravanMasterDorn"))) != TEXT("Expired") ||
			!Dorn->GetCWAIController() || Dorn->GetCWAIController()->GetAlertLevel() != ECWAlertLevel::Hostile)
		{
			UE_LOG(LogCW, Error, TEXT("[TC-07] 诱饵曝光计时到期未能使多恩翻脸追杀!"));
			return false;
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ TC-07 空木匣掉包与延时曝光翻脸 PASS"));
	}

	// TC-08: 跨 NPC 离间触发 RelationMatrix <= -50 真火并
	{
		Dorn->GetCWAIController()->SetAlertLevel(ECWAlertLevel::Normal);
		Vael->GetCWAIController()->SetAlertLevel(ECWAlertLevel::Normal);
		FString Line;
		FCWPostGateVerdict RelV = SubmitTray(Dorn, ECWSocialIntent::ExposeOrAccuse, { FName(TEXT("Item_ApothecaryNote")) }, FName(TEXT("NPC_InquisitorVael")), Line);
		if (!RelV.bAllowed || WS->GetRelation(FName(TEXT("NPC_CaravanMasterDorn")), FName(TEXT("NPC_InquisitorVael"))) > -50 ||
			Dorn->GetCWAIController()->GetAlertLevel() != ECWAlertLevel::Hostile ||
			Vael->GetCWAIController()->GetAlertLevel() != ECWAlertLevel::Hostile)
		{
			UE_LOG(LogCW, Error, TEXT("[TC-08] 跨 NPC 关系矩阵 <= -50 火并未能触发!"));
			return false;
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ TC-08 跨NPC关系矩阵恶化与真实内讧交火 PASS"));
	}

	// TC-14: 反疲劳 4 条规则 + RingBuffer + Beat 0 异步请求取消安全
	{
		FCWNPCDialogueState TestDlgState;
		FCWPostGateVerdict V1;
		V1.bAllowed = false;
		V1.FinalSlots.Emotion = ECWEmotion::Defensive;
		V1.FinalSlots.Feedback = ECWFeedbackStance::F_AskGap;
		V1.FinalSlots.Rationale = ECWRationaleCode::R_MissingEvidenceOrItem;
		const FString Line1 = Owner->TextAssembler->AssembleFromVerdict(FName(TEXT("NPC_AbbotCorvus")), V1, FName(TEXT("Item_SedativeVial")), TestDlgState);
		const FString Line2 = Owner->TextAssembler->AssembleFromVerdict(FName(TEXT("NPC_AbbotCorvus")), V1, FName(TEXT("Item_SedativeVial")), TestDlgState);
		if (Line1.IsEmpty() || Line2.IsEmpty() || !Line1.Contains(TEXT("\n")) || Line2.Contains(TEXT("\n")) || Line1 == Line2)
		{
			UE_LOG(LogCW, Error, TEXT("[TC-14] TextAssembler 反疲劳规则（情绪跳变A段省略 / RingBuffer不复读）未生效!"));
			return false;
		}
		// Beat 0 启动并立即取消测试
		Vael->GetCWAIController()->StartContemplation(0.7f);
		Owner->InteractionDispatcher->CancelPendingOfferTray(Vael);
		if (Vael->GetCWAIController()->bIsContemplating || Owner->InteractionDispatcher->PendingSemanticRequestId.IsValid())
		{
			UE_LOG(LogCW, Error, TEXT("[TC-14] CancelPendingOfferTray 未能清空 Beat 0 沉吟状态!"));
			return false;
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ TC-14 反疲劳组装器 / RingBuffer / Beat-0异步取消 PASS"));
	}

	// TC-15: 壁炉永久物理销毁密匣 + 院长改道引导任务不卡死
	GivePlayerItem(FName(TEXT("Item_CipherBox")), 1, true);
	{
		if (ACWInteractableActor* Hearth = FindProp(FName(TEXT("Prop_HearthFireplace"))))
		{
			Hearth->OnInteract(PlayerChar);
		}
		else
		{
			Sim->DestroyItemWithTruth(PlayerInv, FName(TEXT("Item_CipherBox")), 1, FName(TEXT("Truth.CipherBox.Destroyed")));
		}

		FString Line;
		FCWPostGateVerdict Redir = SubmitTray(Corvus, ECWSocialIntent::RequestAccess, {}, FName(TEXT("Gate_BellTowerSecret")), Line);
		if (!WS->IsWorldTruthTrue(FName(TEXT("Truth.CipherBox.Destroyed"))) ||
			WS->HasItem(PlayerInv, FName(TEXT("Item_CipherBox")), 1) ||
			Redir.FinalSlots.Feedback != ECWFeedbackStance::F_RedirectAlt)
		{
			UE_LOG(LogCW, Error, TEXT("[TC-15] 物理销毁与改道自愈引导失败!"));
			return false;
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ TC-15 壁炉永久物理销毁与叙事改道自愈 PASS: %s"), *Line);
	}

	// 场景物体勘验对话、毒药栽赃两拍搜身与新增文书语义校验
	if (ACWInteractableActor* Corpse = FindProp(FName(TEXT("Corpse_Messenger"))))
	{
		Corpse->EnsureContainerInitialized(Sim);
		const int32 CorpseItemCount = Corpse->GetRemainingContainerItemCount(WS);
		FString CorpseInvestigateResult;
		const bool bFirstInspect = Corpse->ExecuteInvestigation(PlayerChar, CorpseInvestigateResult);
		if (CorpseItemCount < 3 || !bFirstInspect || !Corpse->bHasBeenInvestigated ||
			!WS->HasGlobalFact(FName(TEXT("Fact_Mirehaven_CorpseExamined"))) ||
			!WS->IsWorldTruthTrue(FName(TEXT("Truth.Corpse.Examined"))) ||
			Corpse->GetSceneDescriptionText().IsEmpty())
		{
			UE_LOG(LogCW, Error, TEXT("[Step2] 尸体勘验与多物品容器初始化验证失败! ItemCount=%d"), CorpseItemCount);
			return false;
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ 场景物体勘验与多物品容器 PASS (Corpse_Messenger 遗物=%d 件)"), CorpseItemCount);
	}
	if (PlayerChar)
	{
		// 验证往院长兜里塞入毒药瓶 + Two-Beat InspectTarget 搜出剧毒物证闭环
		Sim->SetNPCBelief(FName(TEXT("Belief.Vael.SuspectsPoison")), TEXT("false"));
		GivePlayerItem(FName(TEXT("Item_SedativeVial")), 1, true);
		int32 VialIdx = INDEX_NONE;
		if (const FCWItemStackContainer* PInvCont = WS->Containers.Find(PlayerInv))
		{
			for (int32 i = 0; i < PInvCont->Stacks.Num(); ++i)
			{
				if (PInvCont->Stacks[i].ItemID == FName(TEXT("Item_SedativeVial")))
				{
					VialIdx = i;
					break;
				}
			}
		}
		Vael->SetActorLocation(FVector(380.f, -40.f, 92.f));
		Vael->SetActorRotation(FRotator(0.f, -90.f, 0.f));
		Corvus->SetActorRotation(FRotator(0.f, 0.f, 0.f));
		PlayerChar->SetActorLocation(Corvus->GetActorLocation() - FVector(160.f, 0.f, 0.f));
		PlayerChar->bIsStealthMode = true;
		const FCWPickpocketAttemptResult PoisonPlantRes = UCWInteractionFlowDispatcher::ExecutePlantItemAttempt(World, Corvus, VialIdx);
		PlayerChar->bIsStealthMode = false;
		FString PoisonLine;
		SubmitTray(Vael, ECWSocialIntent::ExposeOrAccuse, { FName(TEXT("Fact_Mirehaven_CorpseExamined")) }, FName(TEXT("NPC_AbbotCorvus")), PoisonLine);
		if (ACWAIController* VaelAI = Vael->GetCWAIController())
		{
			VaelAI->ForceCompleteTwoBeatArrival();
		}
		if (!PoisonPlantRes.bSuccess ||
			WS->HasItem(Corvus->GetPocketContainerID(), FName(TEXT("Item_SedativeVial")), 1) ||
			!WS->IsNPCBeliefTrue(FName(TEXT("Belief.Vael.SuspectsPoison"))) ||
			!WS->IsWorldTruthTrue(FName(TEXT("Truth.GateUnlocked.Gate_StudyDoor"))) ||
			!WS->HasGlobalFact(FName(TEXT("Fact.Abbot.Arrested"))))
		{
			UE_LOG(LogCW, Error, TEXT("[Step2] 毒药栽赃 Two-Beat InspectTarget 搜身未闭环!"));
			return false;
		}
		// 验证新增线索文书语义路由
		Sim->SetNPCBelief(FName(TEXT("Belief.Vael.SuspectsPoison")), TEXT("false"));
		FString DiaryLine;
		GivePlayerItem(FName(TEXT("Item_AbbotDiaryPage")), 1, true);
		FCWPostGateVerdict DiaryV = SubmitTray(Corvus, ECWSocialIntent::IntimidateOrExtort, { FName(TEXT("Item_AbbotDiaryPage")) }, FName(TEXT("None")), DiaryLine);
		FString CorpseClueLine;
		FCWPostGateVerdict CorpseV = SubmitTray(Vael, ECWSocialIntent::PersuadeOrNegotiate, { FName(TEXT("Fact_Mirehaven_CorpseExamined")) }, FName(TEXT("None")), CorpseClueLine);
		if (!DiaryV.bAllowed || DiaryV.FinalSlots.TargetID != FName(TEXT("Item_BellTowerKey")) ||
			!CorpseV.bAllowed || CorpseV.FinalSlots.Verb != ECWWorldVerb::UpdateBelief ||
			!WS->IsNPCBeliefTrue(FName(TEXT("Belief.Vael.SuspectsPoison"))))
		{
			UE_LOG(LogCW, Error, TEXT("[Step2] 新增文书/勘验事实语义路由失败!"));
			return false;
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ 毒药栽赃两拍搜身 + 新增文书语义路由 PASS"));
	}

	// UMG OfferTray 零自由打字与筹码上限2验证
	{
		UCWOfferTrayWidget* Tray = NewObject<UCWOfferTrayWidget>(Runner);
		Tray->InitializeForNPC(Vael);
		Tray->ToggleChip(FName(TEXT("A")));
		Tray->ToggleChip(FName(TEXT("B")));
		const bool bOverCap = Tray->ToggleChip(FName(TEXT("C")));
		if (bOverCap || Tray->SelectedChipIDs.Num() != 2)
		{
			UE_LOG(LogCW, Error, TEXT("[Step2] OfferTrayWidget 筹码数量上限 2 拦截失败!"));
			return false;
		}
	}

	if (bSpawnedTempPlayer && PlayerChar)
	{
		PlayerChar->Destroy();
	}

	UE_LOG(LogCW, Display, TEXT("✔ Step 2 Mirehaven Abbey & 7-Slot Suite PASSED (TC-01 ~ TC-15 全部通过)!"));
	return true;
}


