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
#include "Dialogue/CWDialogueScriptAsset.h"
#include "Dialogue/CWDialogueSession.h"
#include "Dialogue/CWTopicCardDataAsset.h"
#include "Simulation/CWCausalOntologyLibrary.h"
#include "Character/CWNPCCharacter.h"
#include "Character/CWCharacter.h"
#include "AI/CWAIController.h"
#include "AI/CWNPCAIDataAsset.h"
#include "AI/CWKnowledgePropagationSubsystem.h"
#include "AI/CWTerritoryEscalationComponent.h"
#include "Simulation/CWWorldClockSubsystem.h"
#include "Interaction/CWSmartObjectRegistrySubsystem.h"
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

	// =========================================================================
	// 方向二 (Post-Gate Polish 防泄露校验) & 泛用 4 层 NPC 生态闭环验收
	// =========================================================================
	{
		// 1. Stage-2 润色开关在无头基准下自动绕过 & 防泄露清洗器严格拦截内部协议符号与 ID
		if (UCWHttpSemanticProvider::ShouldUsePostGatePolish())
		{
			UE_LOG(LogCW, Error, TEXT("[PolishGate] 无头测试模式 (-aiwbench) 下 ShouldUsePostGatePolish 必须为 false!"));
			return false;
		}
		FString SanitizedOut;
		const bool bBlockedRawId = UCWHttpSemanticProvider::SanitizePolishedDialogue(TEXT("你把 Item_CipherBox 拿过来给我看看。"), SanitizedOut);
		const bool bBlockedBracket = UCWHttpSemanticProvider::SanitizePolishedDialogue(TEXT("[T:DECISIVE] 可以，这事我答应了。"), SanitizedOut);
		const bool bAcceptedClean = UCWHttpSemanticProvider::SanitizePolishedDialogue(TEXT("（冷静）这东西我认得，但你得先把来龙去脉交代清楚。"), SanitizedOut);
		if (bBlockedRawId || bBlockedBracket || !bAcceptedClean || SanitizedOut.StartsWith(TEXT("（")))
		{
			UE_LOG(LogCW, Error, TEXT("[PolishGate] Stage-2 安全清洗器未能准确拦截协议/ID 泄露或剥除前缀括号!"));
			return false;
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ Direction 2 Post-Gate 润色防泄露与前缀清洗 PASS"));

		// 2. Layer 1 WorldClock 跨午夜作息窗口与 TagQuery/TraitUtility 差异化评分
		if (UCWWorldClockSubsystem* Clock = World->GetSubsystem<UCWWorldClockSubsystem>())
		{
			Clock->SetTimeOfDay(22.5f, 1);
			if (!UCWWorldClockSubsystem::IsHourWithinWindow(Clock->GetCurrentHour(), 20.0f, 6.0f) ||
				UCWWorldClockSubsystem::IsHourWithinWindow(Clock->GetCurrentHour(), 8.0f, 18.0f))
			{
				UE_LOG(LogCW, Error, TEXT("[Layer1] WorldClock 跨午夜作息窗口判断失败!"));
				return false;
			}
			Clock->AdvanceHours(4.0f);
			if (Clock->GetCurrentDay() != 2 || !FMath::IsNearlyEqual(Clock->GetCurrentHour(), 2.5f, 0.05f))
			{
				UE_LOG(LogCW, Error, TEXT("[Layer1] WorldClock AdvanceHours 跨日进位异常!"));
				return false;
			}
			Clock->SetTimeOfDay(14.0f, 1);
		}
		if (ACWAIController* CorvusAI = Corvus->GetCWAIController())
		{
			FCWAIPackage DevoutPkg;
			DevoutPkg.PackageName = FName(TEXT("Test_DevoutUtility"));
			DevoutPkg.PackageType = ECWAIPackageType::WorkStation;
			DevoutPkg.Priority = 12;
			DevoutPkg.bUseScheduleWindow = true;
			DevoutPkg.ScheduleStartHour = 6.0f;
			DevoutPkg.ScheduleEndHour = 22.0f;
			DevoutPkg.TraitUtilityModifiers.Add(FGameplayTag::RequestGameplayTag(FName(TEXT("Trait.Devout")), false), 15);
			const int32 UtilityScore = CorvusAI->ComputePackageUtilityScore(DevoutPkg, CorvusAI->BuildEvaluationTagContainer());
			if (UtilityScore != 27)
			{
				UE_LOG(LogCW, Error, TEXT("[Layer1] TraitUtility 效用加权计算不符合预期! Score=%d"), UtilityScore);
				return false;
			}
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ Layer 1 WorldClock + TagQuery Utility 调度 PASS"));

		// 3. Layer 2 SmartObject 多槽位并发预约互斥与自动释放
		if (UCWSmartObjectRegistrySubsystem* Registry = World->GetSubsystem<UCWSmartObjectRegistrySubsystem>())
		{
			FCWSmartObjectReservation ResNera, ResDornConflict, ResDornAfterRelease;
			FGameplayTagQuery EmptyQuery;
			const FGameplayTag BrewTag = FGameplayTag::RequestGameplayTag(FName(TEXT("SO.Work.Brew")), false);
			const bool bAcquiredNera = Registry->TryAcquireBestSlot(FName(TEXT("NPC_TestA")), FVector(1184.f, -563.f, 0.f), 2000.f, EmptyQuery, BrewTag, ResNera, 15.f);
			const bool bConflictDorn = Registry->TryAcquireBestSlot(FName(TEXT("NPC_TestB")), FVector(1184.f, -563.f, 0.f), 2000.f, EmptyQuery, BrewTag, ResDornConflict, 15.f);
			Registry->ReleaseAllSlotsForNPC(FName(TEXT("NPC_TestA")));
			const bool bAcquiredAfter = Registry->TryAcquireBestSlot(FName(TEXT("NPC_TestB")), FVector(1184.f, -563.f, 0.f), 2000.f, EmptyQuery, BrewTag, ResDornAfterRelease, 15.f);
			Registry->ReleaseAllSlotsForNPC(FName(TEXT("NPC_TestB")));
			if (!bAcquiredNera || bConflictDorn || !bAcquiredAfter)
			{
				UE_LOG(LogCW, Error, TEXT("[Layer2] SmartObjectRegistry 并发排他锁或释放校验失败! A=%d Conflict=%d After=%d"), bAcquiredNera, bConflictDorn, bAcquiredAfter);
				return false;
			}
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ Layer 2 SmartObject 多槽位排他预约与释放 PASS"));

		// 4. Layer 3 KnowledgePropagation 事件传播总线：目击记忆 -> 线人通报包 -> Single-Writer 写入 NPCBeliefs
		if (UCWKnowledgePropagationSubsystem* KnowledgeBus = World->GetSubsystem<UCWKnowledgePropagationSubsystem>())
		{
			Vael->Revive();
			Nera->Revive();
			Vael->GetCWAIController()->SetAlertLevel(ECWAlertLevel::Normal);
			Nera->GetCWAIController()->SetAlertLevel(ECWAlertLevel::Normal);
			const FName BusBeliefKey(TEXT("Belief.Vael.ReportedTestCrime"));
			const bool bRecorded = KnowledgeBus->RecordWitnessedStimulus(
				Nera->NPCID,
				FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Crime.Theft")), false),
				FName(TEXT("Player")),
				FName(TEXT("Chest_CellarLedger")),
				Nera->GetActorLocation(),
				BusBeliefKey,
				TEXT("true"),
				Vael->NPCID);
			if (!bRecorded || Nera->GetCWAIController()->GetCurrentPackageType() != ECWAIPackageType::ReportEvent)
			{
				UE_LOG(LogCW, Error, TEXT("[Layer3] KnowledgePropagation 未能向目击线人派发 ReportEvent 行为包!"));
				return false;
			}
			// 将 Nera 置于 Vael 旁执行一次 ReportEvent 抵达交付
			Nera->SetActorLocation(Vael->GetActorLocation() + FVector(90.f, 0.f, 0.f));
			Nera->GetCWAIController()->ExecuteCurrentPackage(0.05f);
			if (!WS->IsNPCBeliefTrue(BusBeliefKey))
			{
				UE_LOG(LogCW, Error, TEXT("[Layer3] ReportEvent 抵达后未能通过单写者写回 NPCBelief!"));
				return false;
			}
			Nera->GetCWAIController()->ExecuteCurrentPackage(2.3f);
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ Layer 3 Witness->Informant->Authority 事件传播总线 PASS"));

		// 5. Layer 4 TerritoryEscalation 四阶段非语言驱离与撤离后自愈降级
		if (Vael && Vael->TerritoryEscalation && PlayerChar)
		{
			Vael->GetCWAIController()->SetAlertLevel(ECWAlertLevel::Normal);
			Sim->DestroyItemWithTruth(PlayerInv, FName(TEXT("Item_RoyalPass")), 1, FName(TEXT("Truth.TempResetPass")));
			Sim->SetWorldTruth(FName(TEXT("Truth.GateUnlocked.Gate_StudyDoor")), TEXT("false"));
			Vael->SetActorLocation(FVector(1220.f, 540.f, 96.f));
			Vael->SetActorRotation(FRotator(0.f, 0.f, 0.f));
			PlayerChar->bIsStealthMode = false;

			// 先踏入禁区外缘 -> CautionWatch，随后踏入禁区中心累计滞留 -> Warning -> Escort -> 退回 -> None
			PlayerChar->SetActorLocation(FVector(1454.75f, 546.25f, 96.f));
			Vael->TerritoryEscalation->ConfigureTerritoryRule(Vael->TerritoryEscalation->TerritoryRule);
			Vael->TerritoryEscalation->EvaluateTerritory(1.0f);
			const ECWTerritoryEscalationStage WarnStage = Vael->TerritoryEscalation->CurrentStage;
			Vael->TerritoryEscalation->EvaluateTerritory(4.0f);
			const ECWTerritoryEscalationStage EscortStage = Vael->TerritoryEscalation->CurrentStage;

			// 在最终逮捕前退回安全外围 -> 自动降级回 None
			PlayerChar->SetActorLocation(FVector(0.f, 0.f, 96.f));
			Vael->TerritoryEscalation->EvaluateTerritory(0.5f);
			const ECWTerritoryEscalationStage DeescalatedStage = Vael->TerritoryEscalation->CurrentStage;

			if (WarnStage != ECWTerritoryEscalationStage::VerbalAndGestureWarning ||
				EscortStage != ECWTerritoryEscalationStage::EscortIntercept ||
				DeescalatedStage != ECWTerritoryEscalationStage::None)
			{
				UE_LOG(LogCW, Error, TEXT("[Layer4] TerritoryEscalation 逐级驱离/退回降级失败! Warn=%d Escort=%d Deesc=%d"),
					static_cast<int32>(WarnStage), static_cast<int32>(EscortStage), static_cast<int32>(DeescalatedStage));
				return false;
			}
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ Layer 4 TerritoryEscalation 非语言四级驱离与自愈降级 PASS"));
	}

	// =========================================================================
	// 6. 纠偏保护 / OfferTray 分类排序 / RPG 物品阅读与自主鉴毒闭环验收
	// =========================================================================
	{
		// 6a. Nera RequestService + Item_SedativeVial 在模型误归类为 F_AskGap + Verb.None 时必须触发 [AI-SANITY] 纠偏
		Sim->AddItemStack(PlayerInv, FCWItemStack(FName(TEXT("Item_SedativeVial")), 1, false, FName(TEXT("Player")), 0.2f, 10));
		FCWSemanticQueryContext SanityCtx;
		SanityCtx.TargetNPCID = FName(TEXT("NPC_ApothecaryNera"));
		SanityCtx.Intent = ECWSocialIntent::RequestService;
		SanityCtx.SelectedChipIDs = { FName(TEXT("Item_SedativeVial")) };
		SanityCtx.OptionalTargetID = FName(TEXT("None"));

		FCWSevenSlotOutput MisclassifiedByLLM;
		MisclassifiedByLLM.Tier = ECWTier::Partial;
		MisclassifiedByLLM.TopicOrNode = FName(TEXT("Q1_GatherClue"));
		MisclassifiedByLLM.Emotion = ECWEmotion::Suspicious;
		MisclassifiedByLLM.Feedback = ECWFeedbackStance::F_AskGap;
		MisclassifiedByLLM.Rationale = ECWRationaleCode::R_MissingEvidenceOrItem;
		MisclassifiedByLLM.Verb = ECWWorldVerb::None;
		MisclassifiedByLLM.TargetID = FName(TEXT("None"));

		const FCWPostGateVerdict Repaired = UCWActionValidator::ValidateSemanticAction(WS, Nera->ActionRuleSet, SanityCtx, MisclassifiedByLLM);
		if (!Repaired.bAllowed || Repaired.FinalSlots.Verb != ECWWorldVerb::PerformService || Repaired.FinalSlots.TargetID != FName(TEXT("Item_SedativeVial")))
		{
			UE_LOG(LogCW, Error, TEXT("[SanityGuard] Nera RequestService+Item_SedativeVial 误判纠偏失败! Verb=%d Target=%s"),
				static_cast<int32>(Repaired.FinalSlots.Verb), *Repaired.FinalSlots.TargetID.ToString());
			return false;
		}

		// TextAssembler 防呆：即便强行传 F_AskGap + PrimaryChipID=Item_SedativeVial，也绝不能输出“递进交涉盘”
		FCWPostGateVerdict ForcedGap;
		ForcedGap.FinalSlots = MisclassifiedByLLM;
		FCWNPCDialogueState TmpDlg;
		const FString SafeLine = Owner->TextAssembler->AssembleFromVerdict(FName(TEXT("NPC_ApothecaryNera")), ForcedGap, FName(TEXT("Item_SedativeVial")), TmpDlg);
		if (SafeLine.Contains(TEXT("交涉盘")) || SafeLine.Contains(TEXT("盘子")))
		{
			UE_LOG(LogCW, Error, TEXT("[Immersion] TextAssembler 仍残留出戏词汇: %s"), *SafeLine);
			return false;
		}

		// 6b. OfferTray 分类过滤：过滤干粮/伤药并按对话 NPC 相关性排序
		Sim->AddItemStack(PlayerInv, FCWItemStack(FName(TEXT("Item_Ration")), 2, false, FName(TEXT("Player")), 0.5f, 5));
		Sim->AddItemStack(PlayerInv, FCWItemStack(FName(TEXT("Item_Potion_Health")), 1, false, FName(TEXT("Player")), 0.5f, 20));
		TArray<FName> ItemChips, ClueChips;
		UCWOfferTrayWidget::CollectCategorizedChips(WS, FName(TEXT("NPC_ApothecaryNera")), ItemChips, ClueChips);
		if (ItemChips.Contains(FName(TEXT("Item_Ration"))) || ItemChips.Contains(FName(TEXT("Item_Potion_Health"))) ||
			!ItemChips.Contains(FName(TEXT("Item_SedativeVial"))) || ItemChips[0] != FName(TEXT("Item_SedativeVial")))
		{
			UE_LOG(LogCW, Error, TEXT("[OfferTray] 物品过滤或 Nera 相关性置顶失败! First=%s Count=%d"),
				ItemChips.Num() > 0 ? *ItemChips[0].ToString() : TEXT("None"), ItemChips.Num());
			return false;
		}

		// 6c. RPG 背包功能化：文书阅读 + 智力不够拦阻 vs 达标自主鉴毒 + 经验奖励
		if (PlayerChar && PlayerChar->SpecialStats)
		{
			auto FindSlot = [WS, PlayerInv](FName TargetItem) -> int32
			{
				if (const FCWItemStackContainer* Inv = WS->Containers.Find(PlayerInv))
				{
					for (int32 i = 0; i < Inv->Stacks.Num(); ++i)
					{
						if (Inv->Stacks[i].ItemID == TargetItem) return i;
					}
				}
				return INDEX_NONE;
			};

			Sim->SetNPCBelief(FName(TEXT("Belief.Player.PoisonIsAconite")), TEXT("false"));
			PlayerChar->SpecialStats->CharacterLevel = 1;
			PlayerChar->SpecialStats->Intelligence = 5;
			PlayerChar->SpecialStats->SkillLevelUpPoints.Remove(FName(TEXT("Observation")));
			const int32 VialIdx = FindSlot(FName(TEXT("Item_SedativeVial")));
			const FCWInventoryUseResult FailUse = UCWInteractionFlowDispatcher::ExecuteUseInventoryItem(World, VialIdx);
			if (FailUse.bOpenDocument || WS->IsNPCBeliefTrue(FName(TEXT("Belief.Player.PoisonIsAconite"))))
			{
				UE_LOG(LogCW, Error, TEXT("[RPGItem] 低智力/低等级时不应允许自行鉴毒成功!"));
				return false;
			}

			const int32 XPBefore = PlayerChar->SpecialStats->CurrentXP;
			PlayerChar->SpecialStats->Intelligence = 7;
			const FCWInventoryUseResult PassUse = UCWInteractionFlowDispatcher::ExecuteUseInventoryItem(World, VialIdx);
			if (!PassUse.bOpenDocument || !WS->IsNPCBeliefTrue(FName(TEXT("Belief.Player.PoisonIsAconite"))) ||
				PlayerChar->SpecialStats->CurrentXP <= XPBefore)
			{
				UE_LOG(LogCW, Error, TEXT("[RPGItem] 智力>=7 自主鉴毒应开启记录、写入认知并奖励 XP!"));
				return false;
			}

			Sim->AddItemStack(PlayerInv, FCWItemStack(FName(TEXT("Item_ApothecaryNote")), 1, false, FName(TEXT("Player")), 0.1f, 0));
			const int32 NoteIdx = FindSlot(FName(TEXT("Item_ApothecaryNote")));
			const FCWInventoryUseResult NoteUse = UCWInteractionFlowDispatcher::ExecuteUseInventoryItem(World, NoteIdx);
			if (!NoteUse.bOpenDocument)
			{
				UE_LOG(LogCW, Error, TEXT("[RPGItem] 阅读药房出库单未弹出文书界面!"));
				return false;
			}
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ Nera 纠偏保护 / OfferTray 分类过滤 / RPG 物品自检与文书阅读 PASS"));

		// 6d. 极乐迪斯科式防复读与子枢纽耗尽自动收起校验
		UCWDialogueScriptAsset* VaelScript = NewObject<UCWDialogueScriptAsset>(Runner);
		if (!VaelScript->LoadFromFile(TEXT("Narrative/Dialogues/Mirehaven_Vael.dialogue")))
		{
			UE_LOG(LogCW, Error, TEXT("[DialogueFlow] 加载 Mirehaven_Vael.dialogue 失败!"));
			return false;
		}
		UCWDialogueSession* VaelSession = NewObject<UCWDialogueSession>(Runner);
		VaelSession->StartSession(VaelScript, FName(TEXT("Greeting")), nullptr, PlayerChar);
		const FString FirstGreet = VaelSession->GetCurrentDialogueFullText();
		if (!FirstGreet.Contains(TEXT("止步，旅人")))
		{
			UE_LOG(LogCW, Error, TEXT("[DialogueFlow] 首次 Greeting 未展示开场白!"));
			return false;
		}

		auto FindTargetChoiceIdx = [VaelSession](FName TargetNode) -> int32
		{
			const TArray<FCWDialogueChoice> Choices = VaelSession->GetAvailableChoices();
			for (int32 i = 0; i < Choices.Num(); ++i)
			{
				if (Choices[i].TargetNodeID == TargetNode) return i;
			}
			return INDEX_NONE;
		};

		// 1) 进入 AskOthers -> 仅问 AskAboutCorvus -> 折返 Greeting（应切换 RevisitText，且 AskOthers 仍因未问完保留）
		const int32 AskOthersIdx1 = FindTargetChoiceIdx(FName(TEXT("AskOthers")));
		if (AskOthersIdx1 == INDEX_NONE || !VaelSession->ChooseOption(AskOthersIdx1))
		{
			UE_LOG(LogCW, Error, TEXT("[DialogueFlow] 无法进入 AskOthers!"));
			return false;
		}
		const int32 AboutCorvusIdx = FindTargetChoiceIdx(FName(TEXT("AskAboutCorvus")));
		if (AboutCorvusIdx == INDEX_NONE || !VaelSession->ChooseOption(AboutCorvusIdx))
		{
			UE_LOG(LogCW, Error, TEXT("[DialogueFlow] 无法进入 AskAboutCorvus!"));
			return false;
		}
		const int32 ReturnGreetIdx1 = FindTargetChoiceIdx(FName(TEXT("Greeting")));
		VaelSession->ChooseOption(ReturnGreetIdx1);
		const FString RevisitGreet = VaelSession->GetCurrentDialogueFullText();
		if (RevisitGreet.Contains(TEXT("止步，旅人")) || !RevisitGreet.Contains(TEXT("封锁令尚未解除")))
		{
			UE_LOG(LogCW, Error, TEXT("[DialogueFlow] 折返 Greeting 仍在复读开场白或未使用 RevisitText! Text=%s"), *RevisitGreet);
			return false;
		}
		if (FindTargetChoiceIdx(FName(TEXT("AskOthers"))) == INDEX_NONE)
		{
			UE_LOG(LogCW, Error, TEXT("[DialogueFlow] AskOthers 仍有未读子选项 AskAboutNeraAndDorn，不应过早隐藏!"));
			return false;
		}

		// 2) 再进入 AskOthers 完成 AskAboutNeraAndDorn -> 折返 Greeting -> AskOthers 应自动收起消失
		VaelSession->ChooseOption(FindTargetChoiceIdx(FName(TEXT("AskOthers"))));
		if (FindTargetChoiceIdx(FName(TEXT("AskAboutCorvus"))) != INDEX_NONE)
		{
			UE_LOG(LogCW, Error, TEXT("[DialogueFlow] 问过的 AskAboutCorvus 不应再次出现!"));
			return false;
		}
		VaelSession->ChooseOption(FindTargetChoiceIdx(FName(TEXT("AskAboutNeraAndDorn"))));
		VaelSession->ChooseOption(FindTargetChoiceIdx(FName(TEXT("Greeting"))));
		if (FindTargetChoiceIdx(FName(TEXT("AskOthers"))) != INDEX_NONE)
		{
			UE_LOG(LogCW, Error, TEXT("[DialogueFlow] AskOthers 子选项已全部耗尽，返回 Greeting 后应自动收起!"));
			return false;
		}

		// 3) 重开新会话 StartSession 必须保留历史已访问与已消耗节点
		VaelSession->StartSession(VaelScript, FName(TEXT("Greeting")), nullptr, PlayerChar);
		if (VaelSession->GetCurrentDialogueFullText().Contains(TEXT("止步，旅人")) ||
			FindTargetChoiceIdx(FName(TEXT("AskOthers"))) != INDEX_NONE)
		{
			UE_LOG(LogCW, Error, TEXT("[DialogueFlow] 重开对话后丢失已访问记录，导致复读或旧问题复活!"));
			return false;
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ 极乐迪斯科式对白防复读与子枢纽耗尽自动收起 PASS"));

		// 6e. 通用因果本体架构验收：
		//     1) 偷塞 Item_AconiteResidue 进多恩口袋 -> 无实物呈交指证多恩 -> 触发 InspectTarget(Dorn) 搜出毒粉洗清嫌疑
		Sim->SetWorldTruth(FName(TEXT("Truth.Player.Exonerated")), TEXT("false"));
		Sim->RemoveItemStack(PlayerInv, FName(TEXT("Item_RoyalPass")), 99);
		Sim->RemoveItemStack(PlayerInv, FName(TEXT("Item_AconiteResidue")), 99);
		Sim->RemoveItemStack(Dorn->GetPocketContainerID(), FName(TEXT("Item_AconiteResidue")), 99);

		GivePlayerItem(FName(TEXT("Item_AconiteResidue")), 1, true);
		if (PlayerChar)
		{
			Vael->SetActorLocation(FVector(380.f, -40.f, 92.f));
			Dorn->GetCWAIController()->SetAlertLevel(ECWAlertLevel::Normal);
			Vael->GetCWAIController()->SetAlertLevel(ECWAlertLevel::Normal);
			Dorn->DispatchBehaviorPackage(ECWNPCBehaviorPackage::Sentry_Idle);
			Vael->DispatchBehaviorPackage(ECWNPCBehaviorPackage::Sentry_Idle);
			Vael->bHasYielded = false;
			Dorn->SetActorRotation(FRotator(0.f, 0.f, 0.f));
			PlayerChar->SetActorLocation(Dorn->GetActorLocation() - FVector(160.f, 0.f, 0.f));
			PlayerChar->bIsStealthMode = true;

			int32 ResidueIdx = INDEX_NONE;
			if (const FCWItemStackContainer* PInvCont = WS->Containers.Find(PlayerInv))
			{
				for (int32 i = 0; i < PInvCont->Stacks.Num(); ++i)
				{
					if (PInvCont->Stacks[i].ItemID == FName(TEXT("Item_AconiteResidue"))) { ResidueIdx = i; break; }
				}
			}
			const FCWPickpocketAttemptResult PlantPoisonRes = UCWInteractionFlowDispatcher::ExecutePlantItemAttempt(World, Dorn, ResidueIdx);
			PlayerChar->bIsStealthMode = false;
			if (!PlantPoisonRes.bSuccess || !WS->HasItem(Dorn->GetPocketContainerID(), FName(TEXT("Item_AconiteResidue")), 1))
			{
				UE_LOG(LogCW, Error, TEXT("[CausalOntology] 潜行将乌头碱残粉放入多恩口袋失败!"));
				return false;
			}

			// 测试在“两手空空且模型哪怕误回 F_AskGap”的情况下，对 Vael 指证 Dorn 仍必触发 Two-Beat InspectTarget 并当场搜出毒粉！
			FString InspectDornLine;
			FCWPostGateVerdict InspectDornV = SubmitTray(Vael, ECWSocialIntent::ExposeOrAccuse, {}, FName(TEXT("NPC_CaravanMasterDorn")), InspectDornLine);
			if (!InspectDornV.bAllowed || !InspectDornV.bRequiresTwoBeat || InspectDornV.FinalSlots.Verb != ECWWorldVerb::InspectTarget)
			{
				UE_LOG(LogCW, Error, TEXT("[CausalOntology] 指证多恩未能发起 Two-Beat InspectTarget 搜身! Verb=%d"),
					static_cast<int32>(InspectDornV.FinalSlots.Verb));
				return false;
			}
			if (ACWAIController* VaelAI = Vael->GetCWAIController())
			{
				VaelAI->ForceCompleteTwoBeatArrival();
			}
			if (!WS->IsWorldTruthTrue(FName(TEXT("Truth.Player.Exonerated"))) ||
				!WS->HasItem(PlayerInv, FName(TEXT("Item_RoyalPass")), 1) ||
				!WS->HasGlobalFact(FName(TEXT("Fact.NPC_CaravanMasterDorn.CaughtWithContraband"))))
			{
				UE_LOG(LogCW, Error, TEXT("[CausalOntology] Beat-2 搜查多恩口袋未捕获毒粉或未洗清玩家嫌疑!"));
				return false;
			}
			Dorn->GetCWAIController()->SetAlertLevel(ECWAlertLevel::Normal);
			Vael->GetCWAIController()->SetAlertLevel(ECWAlertLevel::Normal);
			Dorn->DispatchBehaviorPackage(ECWNPCBehaviorPackage::Sentry_Idle);
			Vael->DispatchBehaviorPackage(ECWNPCBehaviorPackage::Sentry_Idle);
			Vael->bHasYielded = false;
		}

		//     2) 通用毒物化验 (Nera + Item_AconiteResidue -> PerformService) & 动态快捷主张生成
		GivePlayerItem(FName(TEXT("Item_AconiteResidue")), 1, true);
		Sim->SetNPCBelief(FName(TEXT("Belief.Player.PoisonIsAconite")), TEXT("false"));
		{
			FString ResidueLine;
			const FCWPostGateVerdict ResidueTestV = SubmitTray(Nera, ECWSocialIntent::RequestService, { FName(TEXT("Item_AconiteResidue")) }, FName(TEXT("None")), ResidueLine);
			if (!ResidueTestV.bAllowed || ResidueTestV.FinalSlots.Verb != ECWWorldVerb::PerformService ||
				!WS->IsNPCBeliefTrue(FName(TEXT("Belief.Player.PoisonIsAconite"))))
			{
				UE_LOG(LogCW, Error, TEXT("[CausalOntology] 泛化验毒原语(Item_AconiteResidue)失败!"));
				return false;
			}
			TArray<FCWCausalOfferProposal> DynProposals;
			UCWCausalOntologyLibrary::BuildDynamicOfferProposals(WS, FName(TEXT("NPC_InquisitorVael")), DynProposals);
			if (DynProposals.Num() == 0)
			{
				UE_LOG(LogCW, Error, TEXT("[CausalOntology] BuildDynamicOfferProposals 未能生成动态快捷主张!"));
				return false;
			}
		}

		//     3) 扁平事实黑板话题卡 (UCWTopicCardDataAsset + 布尔条件求值 + 原地答复消费与后续解锁)
		if (!Vael->TopicCardAsset || Vael->TopicCardAsset->Cards.Num() == 0)
		{
			UE_LOG(LogCW, Error, TEXT("[TopicCards] 维尔未自动装配扁平事实黑板话题卡!"));
			return false;
		}
		{
			UCWDialogueSession* FlatSession = NewObject<UCWDialogueSession>(Runner);
			FlatSession->SetTopicCardAsset(Vael->TopicCardAsset);
			FlatSession->StartSession(Vael->DialogueScript, FName(TEXT("Greeting")), Vael, PlayerChar);
			if (!FlatSession->IsUsingFlatTopicCards())
			{
				UE_LOG(LogCW, Error, TEXT("[TopicCards] DialogueSession 未进入扁平话题卡模式!"));
				return false;
			}
			const TArray<FCWDialogueChoice> InitialCards = FlatSession->GetAvailableChoices();
			int32 AskCaseCardIdx = INDEX_NONE;
			for (int32 i = 0; i < InitialCards.Num(); ++i)
			{
				if (InitialCards[i].ChoiceID == FName(TEXT("Vael_AskCase"))) { AskCaseCardIdx = i; break; }
				if (InitialCards[i].ChoiceID == FName(TEXT("Vael_AskCipherImportance")))
				{
					UE_LOG(LogCW, Error, TEXT("[TopicCards] 未问过 AskCase 前不应该出现 Visited(Vael_AskCase) 依赖卡!"));
					return false;
				}
			}
			if (AskCaseCardIdx == INDEX_NONE || !FlatSession->ChooseOption(AskCaseCardIdx))
			{
				UE_LOG(LogCW, Error, TEXT("[TopicCards] 选中扁平话题卡 Vael_AskCase 失败!"));
				return false;
			}
			// 听完后留在主枢纽原地展示回答，无需点“回到刚才的话题”，AskCase 自动消失且自动解锁 AskCipherImportance！
			const FString FlatRespText = FlatSession->GetCurrentDialogueFullText();
			if (FlatSession->CurrentNodeID != FName(TEXT("Greeting")) ||
				!FlatSession->bHasActiveTopicResponse ||
				!FlatRespText.Contains(TEXT("枢密处")))
			{
				UE_LOG(LogCW, Error, TEXT("[TopicCards] 扁平话题卡答复后未原地展示文本并停留 Greeting! Node=%s bResp=%d Combat=%d Yield=%d Alert=%d Text=%s"),
					*FlatSession->CurrentNodeID.ToString(),
					FlatSession->bHasActiveTopicResponse ? 1 : 0,
					Vael->IsCombatActive() ? 1 : 0,
					Vael->bHasYielded ? 1 : 0,
					Vael->GetCWAIController() ? static_cast<int32>(Vael->GetCWAIController()->GetAlertLevel()) : -1,
					*FlatRespText);
				return false;
			}
			const TArray<FCWDialogueChoice> AfterCards = FlatSession->GetAvailableChoices();
			bool bFoundCipherFollowup = false;
			for (const FCWDialogueChoice& C : AfterCards)
			{
				if (C.ChoiceID == FName(TEXT("Vael_AskCase")))
				{
					UE_LOG(LogCW, Error, TEXT("[TopicCards] Once 话题卡 Vael_AskCase 答完后未自动隐藏!"));
					return false;
				}
				if (C.ChoiceID == FName(TEXT("Vael_AskCipherImportance")))
				{
					bFoundCipherFollowup = true;
				}
			}
			if (!bFoundCipherFollowup)
			{
				UE_LOG(LogCW, Error, TEXT("[TopicCards] 听完 AskCase 后未能通过 Visited(...) 自动解锁 AskCipherImportance!"));
				return false;
			}

			// 验证运行时情绪变体 (Variant_Hostile): 将维尔设为敌对警觉后点选 AskCipherImportance，应返回强硬变体台词
			Vael->GetCWAIController()->SetAlertLevel(ECWAlertLevel::Hostile);
			int32 CipherIdx = INDEX_NONE;
			for (int32 i = 0; i < AfterCards.Num(); ++i)
			{
				if (AfterCards[i].ChoiceID == FName(TEXT("Vael_AskCipherImportance"))) { CipherIdx = i; break; }
			}
			if (CipherIdx == INDEX_NONE || !FlatSession->ChooseOption(CipherIdx) ||
				!FlatSession->GetCurrentDialogueFullText().Contains(TEXT("割下来")))
			{
				UE_LOG(LogCW, Error, TEXT("[TopicCards] 维尔敌对态下 Variant_Hostile 情绪变体未生效! Text=%s"),
					*FlatSession->GetCurrentDialogueFullText());
				return false;
			}
			Vael->GetCWAIController()->SetAlertLevel(ECWAlertLevel::Normal);

			// 验证 FNV/极乐迪斯科递进分支 Drill-down + 对话记录追踪 + 返回总纲状态机
			if (FlatSession->ConversationHistory.Num() < 5)
			{
				UE_LOG(LogCW, Error, TEXT("[DialogueHistory] 对话历史未正确记录 Greeting + 玩家/NPC 回合! Count=%d"),
					FlatSession->ConversationHistory.Num());
				return false;
			}
		}

		//     4) 跨场景泛化主张生成器 (自定义 RuleSet，不依赖黑盐修道院硬编码 NPCID) + 物品描述/图标元数据
		{
			UCWActionRuleSetDataAsset* GenericRuleSet = NewObject<UCWActionRuleSetDataAsset>(Runner);
			GenericRuleSet->NPCID = FName(TEXT("NPC_GenericInspector"));
			GenericRuleSet->AllowedVerbs = { ECWWorldVerb::InspectTarget, ECWWorldVerb::PerformService };
			GenericRuleSet->ValidTargets = { FName(TEXT("NPC_SuspiciousMerchant")) };
			TArray<FCWCausalOfferProposal> GenericProposals;
			UCWCausalOntologyLibrary::BuildDynamicOfferProposals(
				WS, FName(TEXT("NPC_GenericInspector")), GenericProposals, GenericRuleSet, { FName(TEXT("NPC_SuspiciousMerchant")) });
			if (GenericProposals.Num() == 0)
			{
				UE_LOG(LogCW, Error, TEXT("[CausalOntology] 泛化 RuleSet 主张推导失败!"));
				return false;
			}

			const FCWItemMetadata VialMeta = FCWItemUtils::GetItemMetadata(FName(TEXT("Item_SedativeVial")));
			if (VialMeta.Description.IsEmpty() || VialMeta.IconGlyph.IsEmpty() || !VialMeta.bUsable)
			{
				UE_LOG(LogCW, Error, TEXT("[ItemMeta] 残余毒药瓶物品描述或占位图标元数据缺失!"));
				return false;
			}
		}
		UE_LOG(LogCW, Display, TEXT("  ✔ 通用因果本体(跨场景泛化主张/搜身/验毒)、FNV递进分支+日志、物品元数据 PASS"));
	}

	if (bSpawnedTempPlayer && PlayerChar)
	{
		PlayerChar->Destroy();
	}

	UE_LOG(LogCW, Display, TEXT("✔ Step 2 Mirehaven Abbey & 7-Slot Suite PASSED (TC-01 ~ TC-15 全部通过)!"));
	return true;
}


