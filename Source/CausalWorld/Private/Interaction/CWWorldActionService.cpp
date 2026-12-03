// Copyright CausalWorld Project. All Rights Reserved.

#include "Interaction/CWWorldActionService.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Interaction/CWSemanticNegotiationService.h"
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
	else if (ItemID == FName(TEXT("Item_ApothecaryNote")))
	{
		OutResult.bOpenDocument = true;
		OutResult.DocumentTitle = FText::FromString(TEXT("【草药房出库单】"));
		OutResult.DocumentContent = FText::FromString(TEXT(
			"【黑盐草药房 · 近期药料流向单】\n\n"
			"经手人：草药商 涅拉\n"
			"1. 初七：向王室驿站信使常规配售【无色安神水】三支。\n"
			"2. 初八（注记涂改）：『商队头目多恩派伙计再三打探，如何用粗盐遮掩生乌头苦味……已被我敷衍推拒。』\n"
			"3. 附言：若有人敢拿这页出库单向宗教裁判所举报，圣座刑讯室定会先拿我这小药房顶罪！"
		));
		return OutResult;
	}
	else if (ItemID == FName(TEXT("Item_FakePlagueNote")))
	{
		OutResult.bOpenDocument = true;
		OutResult.DocumentTitle = FText::FromString(TEXT("【伪造疫病诊断书】"));
		OutResult.DocumentContent = FText::FromString(TEXT(
			"【黑盐修道院草药房 · 急症诊断书】\n\n"
			"诊断结论：『昨夜过境信使确系寒雾诱发急性瘴疠猝死，胸腔积痰、口唇发绀，并无外力投毒之兆。』\n"
			"署名：草药商 涅拉（盖草药房干草火漆）\n\n"
			"（暗忖：只要裁判官维尔尚未查明下毒实情，这份文书便足以迫使圣座撤除封锁、签发路条；若维尔早已怀疑谋杀，贸然呈上只会被当场拆穿！）"
		));
		return OutResult;
	}
	else if (ItemID == FName(TEXT("Item_RoyalPass")))
	{
		OutResult.bOpenDocument = true;
		OutResult.DocumentTitle = FText::FromString(TEXT("【王室特许路条】"));
		OutResult.DocumentContent = FText::FromString(TEXT(
			"【圣座宗教裁判所 · 特别通行令】\n\n"
			"奉裁判官 维尔 阁下亲笔签署：\n"
			"兹准许持令者即时通行黑盐修道院正门及马厩撤离大门，沿黑盐山谷关卡一概放行，任何守哨不得留难。\n\n"
			"签押：宗教裁判所驻黑盐山谷特使 维尔（双绶火漆印）"
		));
		return OutResult;
	}
	else if (ItemID == FName(TEXT("Item_SedativeVial")))
	{
		const int32 CurInt = Stats->Intelligence;
		const int32 CurObs = Stats->GetObservation();
		const int32 CurLvl = Stats->CharacterLevel;
		const bool bAlreadyKnown = GM->WorldState->IsNPCBeliefTrue(FName(TEXT("Belief.Player.PoisonIsAconite")));

		if (bAlreadyKnown || CurInt >= 7 || CurObs >= 45 || CurLvl >= 2)
		{
			if (!bAlreadyKnown)
			{
				GM->WorldSimulation->SetNPCBelief(FName(TEXT("Belief.Player.PoisonIsAconite")), TEXT("true"));

				FCWSemanticEntry PoisonFact;
				PoisonFact.EntryID = FName(TEXT("Belief.Player.PoisonIsAconite"));
				PoisonFact.PayloadType = ECWPayloadType::Clue;
				PoisonFact.DisplayName = FText::FromString(TEXT("鉴毒结论：安神药水实为致命乌头碱"));
				PoisonFact.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Cat.Clue")), false);
				PoisonFact.AtomicTuple.SubjectEntityID = FName(TEXT("Player"));
				PoisonFact.AtomicTuple.ActionOrEffectTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Act.Service.Performed")), false);
				PoisonFact.AtomicTuple.ObjectEntityID = FName(TEXT("Item_SedativeVial"));
				GM->WorldSimulation->AddGlobalFact(PoisonFact);

				Stats->AddXP(35);
				Stats->OnSpecialStatsChanged.Broadcast();
			}

			OutResult.bOpenDocument = true;
			OutResult.DocumentTitle = FText::FromString(TEXT("【随身药理自检：残余毒药瓶】"));
			OutResult.DocumentContent = FText::FromString(FString::Printf(TEXT(
				"【自行鉴毒成功】（智力 %d / 观察 %d / 等级 %d）\n\n"
				"你拔开软木塞迎着烛光细察瓶底沉积的灰白细晶，以指腹轻蘸一丝在舌尖外缘试探——半息之间舌面微麻，紧跟着一股苦杏仁辛辣苦韵直冲鼻腔。\n\n"
				"结论：这并非普通镇静安神药水，而是被人暗中掺入了高浓度【乌头碱】结晶！信使确系蓄意投毒致死。\n%s"),
				CurInt, CurObs, CurLvl,
				bAlreadyKnown ? TEXT("（你已确知此项毒理实据，可直接向裁判官·维尔当面汇报！）")
				              : TEXT("（已记录关键线索【鉴毒结论：乌头碱】，经验 +35 XP！现在可直接去向裁判官·维尔指证毒杀！）")));
			OutResult.NotificationMsg = bAlreadyKnown
				? TEXT("【复检药瓶】瓶底灰白结晶确系致命乌头碱。")
				: TEXT("【药理鉴识成功】自主查明乌头碱剧毒！获得关键线索与 35 XP！");
			OutResult.NotificationColor = FLinearColor(0.28f, 0.96f, 0.65f);
			OutResult.NotificationDuration = 4.5f;
			return OutResult;
		}
		else
		{
			OutResult.NotificationMsg = FString::Printf(
				TEXT("【药理鉴识不足】瓶底泛着苦杏仁异味（当前智力 %d / 观察 %d / 等级 %d，需 智力≥7 或 观察≥45 或 等级≥2 才可自行定性，也可请药商【涅拉】检验）。"),
				CurInt, CurObs, CurLvl);
			OutResult.NotificationColor = FLinearColor(1.0f, 0.78f, 0.25f);
			OutResult.NotificationDuration = 5.0f;
			return OutResult;
		}
	}
	else if (ItemID == FName(TEXT("Item_AconiteResidue")))
	{
		const int32 CurInt = Stats->Intelligence;
		const int32 CurObs = Stats->GetObservation();
		const int32 CurLvl = Stats->CharacterLevel;
		if (CurInt >= 6 || CurObs >= 40 || CurLvl >= 2)
		{
			const bool bFirstInspect = !GM->WorldState->IsWorldTruthTrue(FName(TEXT("Truth.Player.ExaminedAconiteResidue")));
			if (bFirstInspect)
			{
				GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.Player.ExaminedAconiteResidue")), TEXT("true"));
				Stats->AddXP(25);
				Stats->OnSpecialStatsChanged.Broadcast();
			}
			OutResult.bOpenDocument = true;
			OutResult.DocumentTitle = FText::FromString(TEXT("【物证勘察：乌头碱残粉】"));
			OutResult.DocumentContent = FText::FromString(FString::Printf(TEXT(
				"【物证细查】（智力 %d / 观察 %d）\n\n"
				"你在纸包折痕里拨开细碎毒粉，发现浅褐色结晶颗粒之间竟然均匀混杂着少量【粗盐晶粒】。\n"
				"普通药房研磨绝不会往剧毒草乌里掺入粗盐——分明有人试图借助粗盐压制乌头碱入水后的苦涩味道，这与商队运盐货箱的特征完全吻合！%s"),
				CurInt, CurObs,
				bFirstInspect ? TEXT("\n\n（经验 +25 XP！）") : TEXT("")));
			OutResult.NotificationMsg = bFirstInspect
				? TEXT("【物证勘察】发现毒粉中混有粗盐晶粒！获得 25 XP！")
				: TEXT("【物证勘察】细晶中确混有商队粗盐颗粒。");
			OutResult.NotificationColor = FLinearColor(0.35f, 0.92f, 0.75f);
			OutResult.NotificationDuration = 4.5f;
			return OutResult;
		}
		OutResult.NotificationMsg = FString::Printf(
			TEXT("【勘察受限】这包深色粉末气味刺鼻（需 智力≥6 或 观察≥40 或 等级≥2 才可辨明其中掺盐手法，当前 智力 %d / 观察 %d）。"),
			CurInt, CurObs);
		OutResult.NotificationColor = FLinearColor(1.0f, 0.78f, 0.25f);
		OutResult.NotificationDuration = 4.5f;
		return OutResult;
	}
	else if (ItemID == FName(TEXT("Item_CipherBox")))
	{
		const bool bHasLockpick = GM->WorldState->HasItem(PlayerInvID, FName(TEXT("Item_LockpickSet")), 1);
		const int32 CurAgi = Stats->Agility;
		const int32 CurLock = Stats->GetLockpick();
		const int32 CurSleight = Stats->GetSleight();

		if (bHasLockpick && (CurAgi >= 6 || CurLock >= 40 || CurSleight >= 40))
		{
			const bool bFirstPeek = !GM->WorldState->IsWorldTruthTrue(FName(TEXT("Truth.Player.PeekedCipherBox")));
			if (bFirstPeek)
			{
				GM->WorldSimulation->SetWorldTruth(FName(TEXT("Truth.Player.PeekedCipherBox")), TEXT("true"));
				Stats->AddXP(30);
				Stats->OnSpecialStatsChanged.Broadcast();
			}
			OutResult.bOpenDocument = true;
			OutResult.DocumentTitle = FText::FromString(TEXT("【加密密匣 · 夹层暗窥记录】"));
			OutResult.DocumentContent = FText::FromString(FString::Printf(TEXT(
				"【未毁火漆 · 技巧探视成功】（敏捷 %d / 开锁 %d）\n\n"
				"你用万能开锁器的细针抵住铁匣底部侧簧，在不惊动正面王室双火漆的前提下，借着缝隙看清了内夹羊皮纸摘要：\n"
				"1. 【黑盐山隘冬防调防表】——标注了王室驻军北撤时限与关防口令。\n"
				"2. 【边境税吏清查密单】——点名核查黑盐修道院过去三年的免税车队往来。\n\n"
				"怪不得科沃斯害怕、多恩不惜下毒拦截、维尔又拼死要追回！如何处置此匣（归还维尔、交易科沃斯/多恩，或投入壁炉销毁），全在你一念之间。%s"),
				CurAgi, CurLock,
				bFirstPeek ? TEXT("\n\n（经验 +30 XP！）") : TEXT("")));
			OutResult.NotificationMsg = bFirstPeek
				? TEXT("【暗簧探秘】不毁火漆看清密匣内容！获得 30 XP！")
				: TEXT("【暗簧探秘】你已掌握这只加密铁匣内的军事与查税密单。");
			OutResult.NotificationColor = FLinearColor(0.32f, 0.90f, 1.0f);
			OutResult.NotificationDuration = 4.5f;
			return OutResult;
		}

		OutResult.bOpenDocument = true;
		OutResult.DocumentTitle = FText::FromString(TEXT("【王室加密铁匣】"));
		OutResult.DocumentContent = FText::FromString(FString::Printf(TEXT(
			"一只沉甸甸的黑铁秘匣，正面死死压着王室与圣座双火漆印。\n\n"
			"%s"),
			bHasLockpick
				? *FString::Printf(TEXT("你尝试用开锁工具探查底部暗簧，但机括极紧（需 敏捷≥6 或 开锁≥40 方可在不损毁火漆的情况下窥见内文，当前 敏捷 %d / 开锁 %d）。你亦可直接将其呈交维尔、与科沃斯/多恩做交易，或投入大堂炽热壁炉烧毁。"), CurAgi, CurLock)
				: TEXT("严丝合缝的乌铁暗锁寻常力道打不开（若备有【万能开锁工具】或可窥探其中夹层）。你可直接将它呈交维尔换取路条、用来换取暗道或马厩放行，或靠近大堂炽热壁炉销毁。") ));
		return OutResult;
	}
	else if (ItemID == FName(TEXT("Item_BlankDecoyBox")))
	{
		OutResult.NotificationMsg = TEXT("【检视同款空木匣】外观雕扣几乎足以乱真，但掂起来比真铁匣轻了不少——趁夜色或许能骗过急着撤离的多恩，但一旦开盒验货就会穿帮！");
		OutResult.NotificationColor = FLinearColor(0.92f, 0.80f, 0.35f);
		OutResult.NotificationDuration = 4.5f;
		return OutResult;
	}
	else if (ItemID == FName(TEXT("Item_LockpickSet")))
	{
		OutResult.NotificationMsg = FString::Printf(
			TEXT("【精工开锁工具】（当前开锁 %d / 潜行 %d）靠近带锁房门或地窖铁栅，蹲伏 [C] 避开守卫视线后按 [E] 即可尝试撬锁。"),
			Stats->GetLockpick(), Stats->GetSneak());
		OutResult.NotificationColor = FLinearColor(0.55f, 0.88f, 1.0f);
		OutResult.NotificationDuration = 4.0f;
		return OutResult;
	}
	else if (ItemID == FName(TEXT("Item_BellTowerKey")) || ItemID == FName(TEXT("Item_StudyKey")) ||
		ItemID == FName(TEXT("Item_StableKey")) || ItemID == FName(TEXT("Item_GateKey")))
	{
		OutResult.NotificationMsg = FString::Printf(TEXT("【随身钥匙】%s 齿纹规整，走近对应的锁闭房门按 [E] 即可直接开启。"), *FCWItemUtils::GetItemDisplayName(ItemID).ToString());
		OutResult.NotificationColor = FLinearColor(0.95f, 0.82f, 0.35f);
		OutResult.NotificationDuration = 3.5f;
		return OutResult;
	}
	else if (ItemID == FName(TEXT("Item_PlayerCoins")) || ItemID == FName(TEXT("Item_GoldCoin")))
	{
		OutResult.NotificationMsg = FString::Printf(TEXT("【行囊钱币】共计 %d 枚，可用于向草药商购买道具、打点暗道或与商贩交易。"), Inv->Stacks[ItemIndex].Count);
		OutResult.NotificationColor = FLinearColor(1.0f, 0.85f, 0.25f);
		OutResult.NotificationDuration = 3.5f;
		return OutResult;
	}
	else
	{
		OutResult.NotificationMsg = FString::Printf(TEXT("【物品端详】你仔细查看了【%s】，暂未发现可独立开启或服用的机关，可随身携带以作凭证或线索。"), *FCWItemUtils::GetItemDisplayName(ItemID).ToString());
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

	// Step 2 黑盐修道院：从传统对白直达因果行动的统一收口 (与 OfferTray 走完全相同的 7-Slot 因果执行器)
	auto DispatchMirehavenDirectAction = [&](ECWSocialIntent Intent, const TArray<FName>& Chips, FName OptTarget, const FString& SuccessMsg, const FLinearColor& SuccessCol) -> bool
	{
		if (!SourceNPC)
		{
			return false;
		}
		FCWSemanticQueryContext Ctx;
		Ctx.TargetNPCID = SourceNPC->NPCID;
		Ctx.Intent = Intent;
		Ctx.SelectedChipIDs = Chips;
		Ctx.OptionalTargetID = OptTarget;

		FString ControlledLine;
		const FCWPostGateVerdict Verdict = UCWSemanticNegotiationService::ExecuteOfferTraySync(World, SourceNPC, Ctx, ControlledLine);
		if (Verdict.bAllowed)
		{
			OutNotificationMsg = SuccessMsg;
			OutNotificationColor = SuccessCol;
			OutNotificationDuration = 5.0f;
			return true;
		}
		OutNotificationMsg = ControlledLine.IsEmpty() ? TEXT("当前条件尚不满足，无法敲定此事。") : ControlledLine;
		OutNotificationColor = FLinearColor(1.0f, 0.45f, 0.28f);
		OutNotificationDuration = 4.0f;
		return false;
	};

	if (EventTag == FName(TEXT("Act.Mirehaven.TestVial")))
	{
		return DispatchMirehavenDirectAction(ECWSocialIntent::RequestService, { FName(TEXT("Item_SedativeVial")) }, FName(TEXT("Item_SedativeVial")),
			TEXT("【毒理确证】涅拉已辨明残液为致命乌头碱！维尔对凶案下毒起疑。"), FLinearColor(0.25f, 0.95f, 0.72f));
	}
	else if (EventTag == FName(TEXT("Act.Mirehaven.BuyLockpick")))
	{
		return DispatchMirehavenDirectAction(ECWSocialIntent::TradeOrOffer, { FName(TEXT("Item_PlayerCoins")) }, FName(TEXT("Item_LockpickSet")),
			TEXT("【交易达成】支付 25 枚银币，购得【万能开锁工具】！"), FLinearColor(0.3f, 0.95f, 0.48f));
	}
	else if (EventTag == FName(TEXT("Act.Mirehaven.OpenVent")))
	{
		return DispatchMirehavenDirectAction(ECWSocialIntent::RequestAccess, { FName(TEXT("Item_PlayerCoins")) }, FName(TEXT("Gate_CellarVent")),
			TEXT("【暗道松锁】支付 15 枚银币，地窖东角潜行铁栅暗栓已解开！"), FLinearColor(0.3f, 0.95f, 0.75f));
	}
	else if (EventTag == FName(TEXT("Act.Mirehaven.InspectCellar")))
	{
		return DispatchMirehavenDirectAction(ECWSocialIntent::ExposeOrAccuse, { FName(TEXT("Item_CellarLedger")) }, FName(TEXT("Zone_ApothecaryCellar")),
			TEXT("【行动触发】裁判官·维尔正前往南侧药房地窖核查私酒！"), FLinearColor(0.95f, 0.80f, 0.25f));
	}
	else if (EventTag == FName(TEXT("Act.Mirehaven.DeliverBoxVael")))
	{
		return DispatchMirehavenDirectAction(ECWSocialIntent::RequestAccess, { FName(TEXT("Item_CipherBox")) }, FName(TEXT("Item_RoyalPass")),
			TEXT("【交割完成】王室密匣已归还裁判所，获签【王室特许路条】！"), FLinearColor(0.3f, 0.92f, 1.0f));
	}
	else if (EventTag == FName(TEXT("Act.Mirehaven.DeliverBoxCorvus")))
	{
		return DispatchMirehavenDirectAction(ECWSocialIntent::RequestAccess, { FName(TEXT("Item_CipherBox")) }, FName(TEXT("Gate_BellTowerSecret")),
			TEXT("【交易达成】科沃斯院长已解开礼拜堂【钟楼暗道木门】！"), FLinearColor(0.35f, 0.95f, 0.6f));
	}
	else if (EventTag == FName(TEXT("Act.Mirehaven.ExtortCorvusKey")))
	{
		return DispatchMirehavenDirectAction(ECWSocialIntent::IntimidateOrExtort, { FName(TEXT("Item_CellarLedger")) }, FName(TEXT("Item_BellTowerKey")),
			TEXT("【勒索得手】获得【钟楼暗道铜匙】，可自行开启礼拜堂东门！"), FLinearColor(0.95f, 0.78f, 0.28f));
	}
	else if (EventTag == FName(TEXT("Act.Mirehaven.DeliverBoxDorn")))
	{
		return DispatchMirehavenDirectAction(ECWSocialIntent::TradeOrOffer, { FName(TEXT("Item_CipherBox")) }, FName(TEXT("Gate_StableExit")),
			TEXT("【交易达成】交付王室密匣，【马厩后院木门】已为你抽栓放行！"), FLinearColor(0.35f, 0.95f, 0.55f));
	}
	else if (EventTag == FName(TEXT("Act.Mirehaven.DeliverDecoyDorn")))
	{
		return DispatchMirehavenDirectAction(ECWSocialIntent::TradeOrOffer, { FName(TEXT("Item_BlankDecoyBox")) }, FName(TEXT("Gate_StableExit")),
			TEXT("【诱饵脱身】多恩收下空木匣并打开马厩后门，趁他未开箱验货前尽快离开！"), FLinearColor(1.0f, 0.75f, 0.25f));
	}
	else if (EventTag == FName(TEXT("Act.Mirehaven.ReportPoisonVael")))
	{
		GM->WorldSimulation->SetNPCBelief(FName(TEXT("Belief.Vael.SuspectsPoison")), TEXT("true"));
		OutNotificationMsg = TEXT("【当堂禀报】维尔已确信信使遭乌头碱毒杀，正严查院内嫌犯！");
		OutNotificationColor = FLinearColor(1.0f, 0.82f, 0.25f);
		OutNotificationDuration = 4.5f;
		return true;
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
