// Copyright CausalWorld Project. All Rights Reserved.

#include "Core/Benchmark/CWBenchmarkMinimalSuite.h"
#include "Core/CWBenchmarkRunner.h"
#include "Core/CWGameModeBase.h"
#include "Core/CWSemanticTypes.h"
#include "Core/CWLog.h"
#include "Core/Scene/CWSceneDefinitionDataAsset.h"
#include "Core/Scene/CWSceneSetupSubsystem.h"
#include "Simulation/CWWorldState.h"
#include "Simulation/CWWorldSimulation.h"
#include "Character/CWNPCCharacter.h"
#include "Interaction/CWActionRuleSetDataAsset.h"
#include "Interaction/CWInteractionFlowDispatcher.h"
#include "Interaction/CWInteractableActor.h"
#include "EngineUtils.h"

namespace
{
	const FName MinPlayerInv(TEXT("Player_Inventory"));

	bool Fail(const TCHAR* CaseName, const FString& Detail)
	{
		UE_LOG(LogCW, Error, TEXT("[Minimal] %s 失败: %s"), CaseName, *Detail);
		return false;
	}
}

bool UCWBenchmarkMinimalSuite::RunMinimalSuite(UCWBenchmarkRunner* Runner)
{
	if (!Runner)
	{
		return false;
	}

	UWorld* World = Runner->GetWorld();
	ACWGameModeBase* GM = Runner->GetOwnerGameMode();
	UCWWorldState* WS = Runner->GetWorldState();
	UCWWorldSimulation* Sim = Runner->GetWorldSimulation();
	if (!World || !GM || !WS || !Sim)
	{
		return Fail(TEXT("TC-M00 环境"), TEXT("World / GameMode / WorldState / WorldSimulation 任一缺失"));
	}

	// ------------------------------------------------------------------
	// TC-M01 场景定义 JSON 解析（不依赖编辑器 .uasset）
	// ------------------------------------------------------------------
	FString LoadError;
	UCWSceneDefinitionDataAsset* Def = UCWSceneDefinitionDataAsset::LoadFromJsonFile(
		GM, TEXT("SceneDefs/MinimalSandbox.json"), LoadError);
	if (!Def)
	{
		return Fail(TEXT("TC-M01 JSON 解析"), LoadError);
	}
	if (Def->NPCs.Num() != 2 || Def->Props.Num() != 3)
	{
		return Fail(TEXT("TC-M01 JSON 解析"), FString::Printf(
			TEXT("条目数不符：NPC=%d (期望 2)，Props=%d (期望 3)"), Def->NPCs.Num(), Def->Props.Num()));
	}
	UE_LOG(LogCW, Display, TEXT("  [OK] TC-M01 场景定义 JSON 解析 PASS (NPC=%d, Props=%d, 起始银币=%d)"),
		Def->NPCs.Num(), Def->Props.Num(), Def->StartingCoins);

	// ------------------------------------------------------------------
	// TC-M02 通用装配器落地（无新增每关 SceneBuilder）
	// ------------------------------------------------------------------
	UCWSceneSetupSubsystem* SceneSub = World->GetSubsystem<UCWSceneSetupSubsystem>();
	if (!SceneSub || !SceneSub->SetupFromDefinition(GM, Def))
	{
		return Fail(TEXT("TC-M02 通用装配"), TEXT("SetupFromDefinition 返回失败"));
	}

	auto FindNPC = [World](FName ID) -> ACWNPCCharacter*
	{
		for (TActorIterator<ACWNPCCharacter> It(World); It; ++It)
		{
			if ((*It)->NPCID == ID) { return *It; }
		}
		return nullptr;
	};
	auto FindProp = [World](FName ID) -> ACWInteractableActor*
	{
		for (TActorIterator<ACWInteractableActor> It(World); It; ++It)
		{
			if ((*It)->InteractableID == ID) { return *It; }
		}
		return nullptr;
	};

	ACWNPCCharacter* Steward = FindNPC(FName(TEXT("NPC_Min_Steward")));
	ACWNPCCharacter* Broker = FindNPC(FName(TEXT("NPC_Min_Broker")));
	ACWInteractableActor* Crate = FindProp(FName(TEXT("Chest_Min_Crate")));
	ACWInteractableActor* Locked = FindProp(FName(TEXT("Chest_Min_Locked")));
	ACWInteractableActor* StoreGate = FindProp(FName(TEXT("Gate_Min_Storehouse")));

	if (!Steward || !Broker || !Crate || !Locked || !StoreGate)
	{
		return Fail(TEXT("TC-M02 通用装配"), FString::Printf(
			TEXT("实体缺失 Steward=%d Broker=%d Crate=%d Locked=%d Gate=%d"),
			Steward != nullptr, Broker != nullptr, Crate != nullptr, Locked != nullptr, StoreGate != nullptr));
	}
	UE_LOG(LogCW, Display, TEXT("  [OK] TC-M02 通用装配器按数据落位 PASS (2 NPC / 3 交互物)"));

	// ------------------------------------------------------------------
	// TC-M03 动作白名单：按 JSON 注入，未授权原语一律拒绝
	// ------------------------------------------------------------------
	if (!Steward->ActionRuleSet || !Steward->ActionRuleSet->IsVerbAllowed(ECWWorldVerb::GrantAccess))
	{
		return Fail(TEXT("TC-M03 动作白名单"), TEXT("Steward 应被授权 GrantAccess"));
	}
	if (Steward->ActionRuleSet->IsVerbAllowed(ECWWorldVerb::EngageHostile))
	{
		return Fail(TEXT("TC-M03 动作白名单"), TEXT("Steward 未被授权却被允许 EngageHostile"));
	}
	if (Broker->ActionRuleSet && Broker->ActionRuleSet->IsVerbAllowed(ECWWorldVerb::GrantAccess))
	{
		return Fail(TEXT("TC-M03 动作白名单"), TEXT("Broker 未被授权却被允许 GrantAccess"));
	}
	UE_LOG(LogCW, Display, TEXT("  [OK] TC-M03 动作白名单按数据注入且不可越权 PASS"));

	// ------------------------------------------------------------------
	// TC-M04 上锁与钥匙判定（门禁前置于交互）
	// ------------------------------------------------------------------
	if (!Locked->bIsLocked || Locked->RequiredKeyID != FName(TEXT("Item_Min_StoreKey")))
	{
		return Fail(TEXT("TC-M04 上锁判定"), TEXT("工具箱未按数据配置为上锁且需库房钥匙"));
	}
	if (WS->HasItem(MinPlayerInv, Locked->RequiredKeyID, 1))
	{
		return Fail(TEXT("TC-M04 上锁判定"), TEXT("玩家尚未持有钥匙，却被判定为可开启"));
	}
	{
		FCWItemStack Key(FName(TEXT("Item_Min_StoreKey")), 1, false, FName(TEXT("NPC_Min_Steward")), 0.2f, 80);
		Sim->AddItemStack(MinPlayerInv, Key);
	}
	if (!WS->HasItem(MinPlayerInv, Locked->RequiredKeyID, 1))
	{
		return Fail(TEXT("TC-M04 上锁判定"), TEXT("玩家已持有钥匙，仍被判定为不可开启"));
	}
	UE_LOG(LogCW, Display, TEXT("  [OK] TC-M04 上锁/钥匙判定随单写者状态实时生效 PASS"));

	// ------------------------------------------------------------------
	// TC-M05 7-Slot 门禁：空手请求通行必须被拒
	// ------------------------------------------------------------------
	{
		FCWSemanticQueryContext Ctx;
		Ctx.TargetNPCID = FName(TEXT("NPC_Min_Steward"));
		Ctx.Intent = ECWSocialIntent::RequestAccess;
		Ctx.SelectedChipIDs.Empty();
		Ctx.OptionalTargetID = FName(TEXT("Gate_Min_Storehouse"));

		FString Line;
		const FCWPostGateVerdict Verdict = UCWInteractionFlowDispatcher::ExecuteOfferTraySync(World, Steward, Ctx, Line);
		if (Verdict.bAllowed)
		{
			return Fail(TEXT("TC-M05 空手拒绝"), TEXT("未出示任何凭据却放行库房门"));
		}
	}
	UE_LOG(LogCW, Display, TEXT("  [OK] TC-M05 空手请求通行被门禁拒绝 PASS"));

	// ------------------------------------------------------------------
	// TC-M06 7-Slot 门禁：持火漆印请求通行必须放行并写入世界真值
	// ------------------------------------------------------------------
	{
		FCWItemStack Seal(FName(TEXT("Item_Min_Seal")), 1, false, FName(TEXT("Player")), 0.1f, 40);
		Sim->AddItemStack(MinPlayerInv, Seal);

		FCWSemanticQueryContext Ctx;
		Ctx.TargetNPCID = FName(TEXT("NPC_Min_Steward"));
		Ctx.Intent = ECWSocialIntent::RequestAccess;
		Ctx.SelectedChipIDs = { FName(TEXT("Item_Min_Seal")) };
		Ctx.OptionalTargetID = FName(TEXT("Gate_Min_Storehouse"));

		FString Line;
		const FCWPostGateVerdict Verdict = UCWInteractionFlowDispatcher::ExecuteOfferTraySync(World, Steward, Ctx, Line);
		if (!Verdict.bAllowed)
		{
			return Fail(TEXT("TC-M06 凭据放行"), TEXT("持凭据仍被拒绝"));
		}
		if (!WS->IsWorldTruthTrue(FName(TEXT("Truth.GateUnlocked.Gate_Min_Storehouse"))))
		{
			return Fail(TEXT("TC-M06 凭据放行"), TEXT("放行后未写入 Truth.GateUnlocked.Gate_Min_Storehouse"));
		}
		if (Line.IsEmpty())
		{
			return Fail(TEXT("TC-M06 凭据放行"), TEXT("门禁后置台词为空"));
		}
	}
	UE_LOG(LogCW, Display, TEXT("  [OK] TC-M06 凭据放行 + 世界真值写入 + 台词组装 PASS"));

	// ------------------------------------------------------------------
	// TC-M07 单写者原子性：超量扣除必须失败且不改变状态
	// ------------------------------------------------------------------
	{
		const int32 Before = WS->GetItemCount(MinPlayerInv, FName(TEXT("Item_Min_Seal")));
		if (Before < 1)
		{
			return Fail(TEXT("TC-M07 单写者原子性"), TEXT("前置火漆印不足"));
		}
		if (!Sim->RemoveItemStack(MinPlayerInv, FName(TEXT("Item_Min_Seal")), 1))
		{
			return Fail(TEXT("TC-M07 单写者原子性"), TEXT("合法扣除被拒绝"));
		}
		const int32 AfterLegal = WS->GetItemCount(MinPlayerInv, FName(TEXT("Item_Min_Seal")));
		if (AfterLegal != Before - 1)
		{
			return Fail(TEXT("TC-M07 单写者原子性"), FString::Printf(TEXT("扣除数量错误 %d -> %d"), Before, AfterLegal));
		}
		if (Sim->RemoveItemStack(MinPlayerInv, FName(TEXT("Item_Min_Seal")), 99))
		{
			return Fail(TEXT("TC-M07 单写者原子性"), TEXT("超量扣除竟然成功"));
		}
		if (WS->GetItemCount(MinPlayerInv, FName(TEXT("Item_Min_Seal"))) != AfterLegal)
		{
			return Fail(TEXT("TC-M07 单写者原子性"), TEXT("失败的扣除污染了库存"));
		}
	}
	UE_LOG(LogCW, Display, TEXT("  [OK] TC-M07 单写者原子增删与失败回滚 PASS"));

	// ------------------------------------------------------------------
	// TC-M08 局部认知隔离：每人只拥有自己那一片
	// ------------------------------------------------------------------
	if (WS->GetIsolatedBeliefValue(FName(TEXT("NPC_Min_Steward")), FName(TEXT("Belief.Min.Steward.OnDuty"))) != TEXT("true"))
	{
		return Fail(TEXT("TC-M08 认知隔离"), TEXT("Steward 缺失自身初始信念"));
	}
	if (!WS->GetIsolatedBeliefValue(FName(TEXT("NPC_Min_Steward")), FName(TEXT("Belief.Min.Broker.PaysForTrinkets"))).IsEmpty())
	{
		return Fail(TEXT("TC-M08 认知隔离"), TEXT("Broker 的私有信念泄漏进了 Steward 的切片"));
	}
	if (!WS->GetIsolatedBeliefValue(FName(TEXT("NPC_Min_Broker")), FName(TEXT("Belief.Min.Steward.OnDuty"))).IsEmpty())
	{
		return Fail(TEXT("TC-M08 认知隔离"), TEXT("Steward 的私有信念泄漏进了 Broker 的切片"));
	}
	UE_LOG(LogCW, Display, TEXT("  [OK] TC-M08 每 NPC 局部认知切片互不泄漏 PASS"));

	// ------------------------------------------------------------------
	// TC-M09 对话脚本与口袋物品同样由数据注入
	// ------------------------------------------------------------------
	if (!Steward->DialogueScriptRelativePath.Contains(TEXT("Minimal_Steward")))
	{
		return Fail(TEXT("TC-M09 数据注入"), TEXT("Steward 对话脚本路径未按数据注入"));
	}
	if (WS->GetItemCount(Steward->GetPocketContainerID(), FName(TEXT("Item_Min_StoreKey"))) < 1)
	{
		return Fail(TEXT("TC-M09 数据注入"), TEXT("Steward 口袋未按数据注入库房钥匙"));
	}
	UE_LOG(LogCW, Display, TEXT("  [OK] TC-M09 对话脚本与口袋货物均由数据注入 PASS"));

	UE_LOG(LogCW, Display, TEXT("================================================================"));
	UE_LOG(LogCW, Display, TEXT("   MINIMAL SANDBOX SUITE: ALL 9 CASES PASS (TC-M01 ~ TC-M09)"));
	UE_LOG(LogCW, Display, TEXT("================================================================"));
	return true;
}
