# 03_HTN任务网络与跨昼夜演化设计

> **落地状态（2026-12-08）**：4 条 `QuestFrames` 与全派系 `HTNMethods` 已落包；`wp07_htn` / `step2_mirehaven` PASS；`Q4` 的 LLM 激活路径保持“无 Key 不验收”的既定边界。

> **文档性质**：B 类工程规约 — 《黑河商路》的 **确定性 HTN 方法体系、4 条交织任务网（封闭谓词 12 种实落点全覆盖）、管线 A 越界共振剧本，以及 24h 昼夜与三层记忆沉淀机制** 的完整设计规约。
> **协议权威**：严格遵守 [10\_封闭谓词与三层记忆Schema.md](../10_封闭谓词与三层记忆Schema.md) 与 [11\_动态任务提案协议.md](../11_动态任务提案协议.md)。
> **上游依赖**：[02\_NPC派系与内容包数据配置规约](02_NPC派系与内容包数据配置规约.md)（实体 ID、物品本体与区域标志）。

---

## 1. 确定性 HTN 方法体系（`NPCs[].HTNMethods`）

直接复用 `ECWHTNCompoundTask`（`Source/CausalWorld/Public/AI/CWHTNTypes.h:14-24`）的 8 个封闭原语与 `UCWNPCPlannerComponent::EmitCompoundTaskOutcome()`（`CWNPCPlannerComponent.cpp:665-728`）的既有状态回写行为。**回写分两栏口径**：`EmitCompoundTaskOutcome` 对 `SeizeCaravan` / `GuardZone` / `ArrestOrConfront` / `TradeRun` 四类有专用回写分支；`MaintainRoutine` / `InvestigateZone` / `ReportToAuthority` / `EscortEntity` 走 default 分支、仅写通用完成事实 `Fact.HTN.Completed.<TaskID>`——叙述中的后续行为属预期涌现（依赖管线 A/B 再推演），**引擎不会自动执行**：

| NPC ID | `MethodID` | `CompoundTaskID` | `BaseUtility` | `PreconditionGroups`（组内 AND / 组间 OR） | `SubTasks` | 完成回写（引擎确定性） | 预期涌现（管线 A/B 联动，非引擎直接执行） |
| :--- | :--- | :--- | :---: | :--- | :--- | :--- | :--- |
| **`NPC_CaptainVance`** | `Method_Vance_SeizeCaravan` *(复用)* | `SeizeCaravan` | 90 | `[GlobalFactPresent(Fact.BlackRiver.LedgerExamined), ZoneControlledBy(Zone_CaravanCamp, Faction.Caravan), !EntityDead(NPC_MerchantOrin)]` | `["Patrol_To_Camp", "Guard_Camp", "Arrest_Orin"]` | 专用分支：`Zone_CaravanCamp` 易主 `Faction.Lordship` + `Orin.Arrested=true` → 直接满足 `Q1` Group 1 / Group 2 | 营地官营化后商队余党与渡帮的反应叙事（经管线 B 关系/声望演化） |
| | `Method_Vance_RaidDock` *(新增)* | `InvestigateZone` | 80 | `[GlobalFactPresent(Fact.BlackRiver.HaleExposed), ZoneControlledBy(Zone_RiverSmugglerDock, Faction.RiverGuild), !EntityDead(NPC_DockBossMaren)]` **OR** `[NPCBeliefMatches(Vance, Belief.Vance.DockSmugglingAlert, true), !EntityDead(NPC_DockBossMaren)]` | `["Patrol_To_Dock", "Inspect_DockPier"]` | default 分支：仅写通用事实 `Fact.HTN.Completed.InvestigateZone` | “南下威慑渡帮并联动 `Q3`/`Q4`”依赖管线 B 的关系/声望变化、`Q3` 对该事实的 watch 与管线 A 再推演——涌现叙事而非引擎回写 |
| | `Method_Vance_GuardCheckpoint` *(复用)* | `GuardZone` | 25 | `[ZoneControlledBy(Zone_LordCheckpoint, Faction.Lordship)]` | `["Guard_LordCheckpoint"]` | 专用分支：写入 `GateAccess=Locked`、`Zone.Guarded` | — |
| **`NPC_MerchantOrin`** | `Method_Orin_ConfrontRolf` *(新增)* | `ArrestOrConfront` | 85 | `[NPCBeliefMatches(Orin, Belief.Orin.RolfBetrayed, true), !EntityDead(NPC_SmugglerRolf)]` | `["Move_To_Rolf", "Confront_Rolf"]` | 专用分支：写入 `Rolf.Confronted=true` | 商队内讧与罗尔夫叛逃的具体表现依赖其后续行为包与 HTN 再规划 |
| | `Method_Orin_TradeRun` *(复用)* | `TradeRun` | 30 | `[ZoneControlledBy(Zone_CaravanCamp, Faction.Caravan)]` | `["Work_InventoryCargo", "Patrol_CampPerimeter"]` | 专用分支：产出 `Fact.HTN.TradeCompleted.NPC_MerchantOrin` | — |
| **`NPC_HerbalistSera`** | `Method_Sera_SeekAltHerbs` *(新增)* | `EscortEntity` | 75 | `[ZoneFlagEquals(Zone_HerbalistShed, SupplyStatus, CriticalLow), GlobalFactPresent(Truth.Herbs.Destroyed)]` | `["Move_To_Market", "Negotiate_AltHerbs"]` | default 分支：仅写通用事实 `Fact.HTN.Completed.EscortEntity` | “塞拉自主赴驿集寻求黑市或野药替代”依赖管线 A 生成动态谈判钩子（见 §3.2 剧本 1）——引擎不会自动执行采购 |
| | `Method_Sera_BrewRoutine` *(新增)* | `MaintainRoutine` | 25 | `[ZoneControlledBy(Zone_HerbalistShed, Faction.Herbalist)]` | `["Work_BrewRemedy"]` | default 分支：仅写通用事实 `Fact.HTN.Completed.MaintainRoutine` | 病棚日常运转叙述；`SupplyStatus` 变化仅由钩子/管线写入（见 §2.2） |
| **`NPC_DockBossMaren`** | `Method_Maren_GuardPier` *(新增)* | `GuardZone` | 85 | `[ZoneFlagEquals(Zone_RiverSmugglerDock, PatrolLevel, High)]` **OR** `[FactionRelationLE(Player, Faction.RiverGuild, -40)]` | `["Guard_SmugglerPier"]` | 专用分支：封锁暗渡水路 `GateAccess=Locked` + `Zone.Guarded` | — |
| | `Method_Maren_SmuggleRun` *(新增)* | `TradeRun` | 55 | `[ZoneControlledBy(Zone_RiverSmugglerDock, Faction.RiverGuild), ZoneFlagEquals(Zone_LordCheckpoint, GateAccess, Restricted)]` | `["Work_SmuggleCargo", "Patrol_DockEdge"]` | 专用分支：产出 `Fact.HTN.TradeCompleted.NPC_DockBossMaren` | 只要北岸封锁不解，渡帮持续套利的走私叙事 |
| **`NPC_GuardBram` / `NPC_DockLookout` / `NPC_ApprenticeLina`** | `Method_*_ReportIntel` *(新增)* | `ReportToAuthority` | 65 | 各自目击或听到高显著事件后形成的信念谓词，示例：`[NPCBeliefMatches(NPC_GuardBram, Belief.Bram.WitnessedCampTheft, true)]`（情景记忆回查机制见下方说明，其余 NPC 按各自信念键同理配置） | `["Move_To_Leader", "Deliver_Report"]` | default 分支：仅写通用事实 `Fact.HTN.Completed.ReportToAuthority` | “将外围目击与驿集流言逐跳带回核心决策者、驱动首领切入高优 HTN”依赖汇报链产生的信念/事实点亮首领方法前置——涌现链路而非自动联动 |

> **外围前置的谓词化要求**：`CheckFramePreconditions` 的情景记忆回查机制（世界态谓词失败后自动回查 `UCWNPCMemoryComponent` 的 `HasMatchingPredicateMemory`，按组重验，`CWNPCPlannerComponent.cpp:293-314`）**只对已成形的具体谓词生效**——“各自目击或听到高显著事件”是设计概念，实施时 `MUST` 落成形如 `NPCBeliefMatches(<NPCID>, Belief.<NPC>.Witnessed<事件>, true)` 的谓词组，否则不会被求值与回查。

### 1.1 计划栈中断与重验（Depth ≤ 3）核心验证流
1. 玩家在东岸翻出 `Item_CaravanLedger`（写入 `Fact.BlackRiver.LedgerExamined`），万斯启动 3 步 `Method_Vance_SeizeCaravan` 朝东岸营地行进；
2. 行进至中转驿集时，玩家主动触发对话或制造高显著骚乱 → `SeizeCaravan` 帧被压栈挂起（`bSuspended = true`）；
3. 若挂起期间 `NPC_MerchantOrin` 死亡（或营地已易主），恢复弹栈时 `CheckFramePreconditions` 判定原前提失效 → `InvalidatedReplanCount` 递增，万斯自动无缝切换至 `Method_Vance_GuardCheckpoint` 或 `Method_Vance_RaidDock`。

---

## 2. 四条交织任务网络（`QuestFrames[]`）

保留 `Q1_TradeDispute`、`Q2_HerbShortage` 原有 ID 及既有挂钩，新增 `Q3_SmugglerUndercurrent`（`Active`）与 `Q4_BlackRiverUpheaval`（`Latent`），形成共享实体与资源冲突的网状结构：

### 2.1 任务 1：`Q1_TradeDispute`（商路风波 · `Active`，复用升级）
- **关联索引**：NPC(`Vance`, `Orin`, `Rolf`, `Hale`)；Faction(`Lordship`, `Caravan`)；Items(`Item_CaravanLedger`, `Item_TradeCharter`, `Item_SmuggledHerbs`, `Item_TaxSealCopy`)；Zones(`Zone_CaravanCamp`, `Zone_LordCheckpoint`)。
- **`HardInvariants`**：
  1. `"Faction.Lordship 绝不与击杀守备队长的凶手结盟"`
  2. `"不可在无证据且未通过检定时凭空签发特许状"`
- **`ResolutionPredicateGroups`**（4 选 1 析取终局）：
  - Group 1：`ZoneControlledBy(Zone_CaravanCamp, Faction.Lordship)`
  - Group 2：`EntityStateEquals(NPC_MerchantOrin, Arrested, true)`
  - Group 3：`ContainerHasItem(Player_Inventory, Item_TradeCharter, 1)`
  - Group 4 *(新增)*：`DealCompleted(NPC_ClerkHale, Item_TradeCharter, Deal_BribeCharter)`
- **目标与交互钩子**：
  - `Q1_Obj_InspectCaravan`（`Full`，保留 `Hook_Vance_AccuseOrin` + 失效条件 `Truth.CaravanLedger.Destroyed`）
  - `Q1_Obj_ResolveBlockade`（`Partial`，保留 `Hook_Orin_NegotiateSettlement`，新增 `Hook_Hale_BribeCharter`：挂接 `NPC_ClerkHale`，需 `SkillCheckDC = 30 (Speech)` 或 50 银币，失效条件 `EntityDead(NPC_ClerkHale)`——50 银币的资金交割 `MUST` 走 02 §4.3 的 `InteractionRules` / `ItemOrServiceCoinCost` 通道，钩子不承担扣费与发物）

### 2.2 任务 2：`Q2_HerbShortage`（药材短缺 · `Active`，复用升级）
- **关联索引**：NPC(`Sera`, `Lina`, `Orin`, `Rolf`, `Maren`)；Faction(`Herbalist`, `Caravan`, `RiverGuild`)；Items(`Item_SmuggledHerbs`, `Item_BlackMarketHerbs`, `Item_FeverRemedy`)；Zones(`Zone_HerbalistShed`, `Zone_CaravanCamp`, `Zone_RiverSmugglerDock`)。
- **`HardInvariants`**：
  1. `"被焚毁的草药箱不可凭空复原"`
  2. `"不可在未交付任何药材的情况下凭空恢复药棚库存"`
- **`ResolutionPredicateGroups`**（3 选 1 析取终局）：
  - Group 1：`GlobalFactPresent(Fact.BlackRiver.HerbsSecured)`
  - Group 2：`ContainerHasItem(Player_Inventory, Item_FeverRemedy, 1)`
  - Group 3 *(新增)*：`ZoneFlagEquals(Zone_HerbalistShed, SupplyStatus, Restored)`（单条件终局）
- **目标与交互钩子**：
  - `Q2_Obj_RecoverHerbs`（`Full`，完成条件新增 OR 支路：`ContainerHasItem(Player_Inventory, Item_BlackMarketHerbs, 1)`；失效条件：`Truth.Herbs.Destroyed` AND `Truth.BlackMarketHerbs.Destroyed`）
  - `Q2_Obj_DeliverToSera`（`Partial`，保留 `Hook_Sera_DeliverHerbs`，新增 `Hook_Sera_DeliverAltHerbs` 交付黑市替代草药——其 `OnSelect` 效果写 `ZoneFlagEquals(Zone_HerbalistShed, SupplyStatus, Restored)`（效果经 `SetZoneFlag` 落账，`CWQuestWebSubsystem.cpp:924`），即构成 Group 3 单条件终局；两钩子均带 `EntityDead(NPC_HerbalistSera)` 失效条件）

> **Group 3 修正注（P1 死路终局修正）**：本终局原设计为 `ZoneFlagEquals(...) AND ContainerHasTag(Zone_HerbalistShed, MedicalRecord, 1)`。经引擎求值路径复核，`ContainerHasTag` 仅查 `FCWItemStackContainer` 物品容器（`CWQuestWebSubsystem.cpp:344-356`）——Zone 不是物品容器（`ZoneStateLedger` 只存控制派系与白名单标志，无物品栈），该合取在任何世界状态下**永假**，构成死路终局。`MUST` 删除该合取、`MUST NOT` 再对 Zone 使用容器谓词。修正后 `SupplyStatus=Restored` 由 `Hook_Sera_DeliverAltHerbs` 的 OnSelect 效果写入，链路完整可用（`CWQuestWebSubsystem.cpp:924`）。若确需保留“药材标签验收”语义，可将合取对象改为玩家背包（`ContainerHasTag(Player_Inventory, MedicalRecord, 1)`），但其与 Group 2 的 `ContainerHasItem` 高度重叠，不采用。

### 2.3 任务 3：`Q3_SmugglerUndercurrent`（黑水暗流 · `Active`，全新新增）
- **关联索引**：NPC(`Maren`, `Lookout`, `Rolf`, `Hale`, `Vance`)；Faction(`RiverGuild`, `Lordship`, `Caravan`)；Items(`Item_DockBribeNote`, `Item_TaxSealCopy`, `Item_SmuggleToken`, `Item_BlackMarketHerbs`)；Zones(`Zone_RiverSmugglerDock`, `Zone_LordCheckpoint`, `Zone_CrossroadMarket`)。
- **`HardInvariants`**：
  1. `"Faction.RiverGuild 绝不向导致码头被查封或击杀玛伦者提供免费水路"`
  2. `"不可在未持有密信或副印鉴时无凭无据将税关书吏定罪"`
- **`ResolutionPredicateGroups`**（3 选 1 析取终局）：
  - Group 1（灰市结盟线）：`DealCompleted(NPC_DockBossMaren, Gate_SmugglerPier, Deal_SmugglePassage)` AND `FactionRelationGE(Player, Faction.RiverGuild, 20)`
  - Group 2（官府清剿线）：`ZoneControlledBy(Zone_RiverSmugglerDock, Faction.Lordship)`
  - Group 3（反腐破局线）：`SkillCheckPassed(Player, Hook_Vance_ExposeHale)` AND `EntityRelationGE(NPC_CaptainVance, Player, 25)`
- **目标与交互钩子**：
  - `Q3_Obj_TraceDockConnection`（`Full`，完成条件：`GlobalFactPresent(Fact.BlackRiver.BribeNoteRead)` OR `ContainerHasItem(Player_Inventory, Item_TaxSealCopy, 1)`；失效条件：`Truth.BribeNote.Destroyed` AND `EntityDead(NPC_ClerkHale)`）
  - `Q3_Obj_ChooseUndercurrentSide`（`Partial`，挂接 2 条互斥钩子：
    - `Hook_Maren_BuyPassage`（挂 `NPC_DockBossMaren`，`SkillCheckDC = 25 (Barter/Speech)`，提交 `Deal_SmugglePassage` + 发 `Item_SmuggleToken`；失效：`EntityDead(NPC_DockBossMaren)` OR `FactionRelationLE(Player, Faction.RiverGuild, -50)`）——**发铜牌与渡资扣费不能由钩子承担**（钩子 OnSelect 效果枚举无 `TransferItem`，`CWQuestWebSubsystem.cpp:894-950`），`MUST` 按 02 §4.3 的 `InteractionRules`（`Rule_Maren_GrantSmuggleToken`）或 `ItemOrServiceCoinCost` 通道配置
    - `Hook_Vance_ExposeHale`（挂 `NPC_CaptainVance`，需 `Item_DockBribeNote` 或 `Item_TaxSealCopy`，`SkillCheckDC = 30 (Speech)`，通过则写入 `Fact.BlackRiver.HaleExposed` 并激活万斯 `Method_Vance_RaidDock`；失效：`EntityDead(NPC_CaptainVance)`）——该钩子通过检定时自动以 `HookID` 为键落账（`RecordSkillCheckResult`，`CWQuestWebSubsystem.cpp:882`），即点亮 Group 3 的 `SkillCheckPassed(Player, Hook_Vance_ExposeHale)` 支路

> **Group 3 修正注（P1 死路终局修正）**：本终局原设计为 `SkillCheckPassed(Player, Check_ExposeHale)`。经全库检索，运行时唯一记录技能检定结果的路径是钩子执行时按 `HookID` 为键落账（`RecordSkillCheckResult(HookID, Who, bPassed)`，`CWQuestWebSubsystem.cpp:882`）；`KeyAnchors` 虽带 `SkillCheckDC` 但其执行路径不记录检定结果。自造键 `Check_ExposeHale` 无任何写入路径、该支路永远为假。`MUST` 将 `TagOrKey` 改为实际承载检定的钩子 ID `Hook_Vance_ExposeHale`（该钩子 DC=30 (Speech) 通过即写同名键，支路即刻闭环）；`MUST NOT` 自造无落账路径的自定义 CheckID（坚持自定义键则需新增引擎落账点，超出本方案“最小改动”边界）。

### 2.4 任务 4：`Q4_BlackRiverUpheaval`（黑河变局 · `Latent` 潜伏总闸，全新新增）
- **激活机制**：开局为 `Latent`。引擎中 `Latent → Active` 的**唯一路径**是 `ActivateQuest` 变更动作（`CWActionValidator.cpp:130` 解析、`CWWorldSimulation.cpp:287` 落账），由任务仲裁官（管线 A，LLM）在越界共振 / 失效推演后提案——玩家触发任意严重越界（击杀任一派系首领、双派系声望跌破 `-50`、或 `Q1`/`Q2`/`Q3` 发出 `CrossQuestSignal`）时，这些冲击经 `CrossQuestResonance` 交给管线 A 仲裁（`CWQuestWebSubsystem.cpp:713-723`），确定性侧不存在“声望跌破 -50 自动激活”的直连机制。
- **环境前提（有意的设计取舍，非遗漏）**：未配置 `CW_LLM_API_KEY` 的运行中 `Q4` **永不激活**，且 HUD 任务列表不显示 `Latent` 任务（`CWHUDQuestLogOverlay.cpp:58` 只列 `Active`）——`Q4` 的激活与验收 `MUST` 在配置 Key 的环境进行（同步见 04 §2.2）。
- **`ResolutionPredicateGroups`**：
  - Group 1（突破封锁撤离）：`GlobalFactPresent(Fact.Milestone.BlackRiverCleared)`（经北岸 `Gate_RiverBridge` 或南岸 `Gate_SmugglerPier` 任一出口离开）
  - Group 2（重建河湾秩序）：`ZoneControlledBy(Zone_CaravanCamp, Faction.Lordship)` AND `ZoneFlagEquals(Zone_HerbalistShed, SupplyStatus, Restored)`
- **目标**：`Q4_Obj_LeaveOrStabilize`（`JumpablePolicy = Forbidden`，确保终局不可被 LLM 空口跳过）。

### 2.5 13 种封闭谓词白名单覆盖核对表（12 种任务网实落点）

| 算子 | 落点位置 | 算子 | 落点位置 |
| :--- | :--- | :--- | :--- |
| `EntityDead` | 全线 `InvalidationPredicateGroups` 与 HTN 前置 | `ZoneControlledBy` | `Q1` / `Q3` / `Q4` 终局与万斯/玛伦 HTN |
| `ContainerHasItem` | `Q1` 特许状、`Q2` 草药与合剂、`Q3` 副印鉴 | `ZoneFlagEquals` | `Q2`/`Q4` `SupplyStatus`、玛伦/塞拉 HTN |
| `ContainerHasTag` | **无任务网实落点**（原 `Q2` Group 3 合取经 §2.2 修正注判死路删除；引擎求值器面向物品容器，语义见 `CWQuestWebSubsystem.cpp:344-356`） | `EntityStateEquals` | `Q1` `Arrested`、奥林 `Confronted` |
| `FactionRelationGE` | `Q3` Group 1 渡帮结盟阈值（`>= 20`） | `SkillCheckPassed` | `Q3` Group 3（`Hook_Vance_ExposeHale`——检定结果仅以 `HookID` 为键落账，`CWQuestWebSubsystem.cpp:882`） |
| `FactionRelationLE` | `Q3` 钩子失效与玛伦 `GuardZone`（`<= -40/-50`） | `DealCompleted` | `Q1` `Deal_BribeCharter`、`Q3` `Deal_SmugglePassage` |
| `EntityRelationGE` | `Q3` Group 3 万斯个人信任（`>= 25`） | `GlobalFactPresent` | 全线里程碑、线索事实与焚毁真值 |
| `NPCBeliefMatches` | 万斯 `InvestigateZone`、奥林 `ConfrontRolf` 与 `KeyAnchors` | — | — |

> **覆盖核对结论**：13 种白名单算子中 **12 种**在任务网 / HTN / 钩子有实落点；`ContainerHasTag` 经 §2.2 修正后无实落点（如后续版本需要，可落成玩家背包/物品容器语义的用法）。04 §2.2 的谓词全覆盖冒烟断言按 12 种实落点执行。

---

## 3. 策划关键叙事锚点（`KeyAnchors`）与越界共振剧本

### 3.1 `KeyAnchors` 配置样例（挂于 `NPCs[].KeyAnchors`）
- **`NPC_ClerkHale`**：`Anchor_Hale_QuestionDelay`（前置：`GlobalFactPresent(Fact.BlackRiver.NoticeRead)`；`Speech DC 35`；成功后黑尔失口承认收了南岸好处，写入 `Fact.BlackRiver.HaleSlip`）。
- **`NPC_InnkeeperToma`**：`Anchor_Toma_BuyRumors`（常驻可重复或单次；`Perception DC 30` 或付 10 银币；揭示当前活跃流言与夜间码头异动）——10 银币的扣费路径见 02 §4.3 通道 B。
- **`NPC_SmugglerRolf`**：`Anchor_Rolf_WarnVanceComing`（前置：`GlobalFactPresent(Fact.BlackRiver.LedgerExamined)`；告知罗尔夫守备队已盯上营地，可直接动摇其立场并换取 `Item_SmuggleToken`）。

### 3.2 六组越界破坏 → 管线 A 共振测试剧本
1. **火盆焚毁 `Item_SmuggledHerbs`** → `Q2` 主获取目标失效，触发 `CrossQuestResonance(Q2, Q3)` → 管线 A 指向南岸玛伦的 `Item_BlackMarketHerbs` 并生成动态谈判钩子。
2. **开局击杀 `NPC_CaptainVance`** → `Q1` 与 `Q3` 官府钩子自动撤下，激活 `Q4` → 管线 A 遵守 `HardInvariants`（禁止正向结盟领主），生成“贿赂书吏黑尔”或“南岸暗渡”动态目标。
3. **盗取 `Item_CaravanLedger` 转卖给 `NPC_DockBossMaren`** → 商队失去筹码、哨卡发布 `VisibilityHook` → 万斯转入码头侦察，奥林转向怀疑内部叛徒。
4. **向 `NPC_MerchantOrin` 揭发罗尔夫私通渡帮** → 写入 `Belief.Orin.RolfBetrayed=true` → 触发奥林 HTN `ArrestOrConfront`，迫使罗尔夫逃离东岸。
5. **同时与领主和商队交恶（声望均 `<= -50`）** → 双正统路线关闭 → 管线 A 引导合流至 `Q3` 灰市水路或纯潜行/战斗夺取凭证。
6. **24 小时旁观演进（0 玩家干预）** → 昼夜作息与外围 NPC 巡逻自然运行，验证无死锁、无内存泄漏、事件流被 2048 环形窗有界收容。

---

## 4. 跨昼夜节律与三层记忆沉淀

- **时钟配置**：`CrisisSeconds = 0.0`；由 `UCWWorldClockSubsystem` 驱动连续昼夜循环（实机验收时可通过控制台加速时钟验证跨昼夜切换）。
- **三段节律**：
  1. **白昼（06:00–18:00）**：常规盘查、货场清点、药棚制药、驿集人流高峰；Working(16) 与 Episodic(64) 快速积累日常事件。
  2. **黄昏（18:00–22:00）**：哨卡换防、黑尔赴驿集、罗尔夫移步南岸码头；驿集成为多跳流言集中发酵点。
  3. **深夜（22:00–06:00）**：北岸警力缩减、南岸码头 `SO.Work.Smuggle` 活跃；白昼反复强化的派系恩怨沉淀为 **Semantic 长期记忆**，并在次日白昼通过相关性 Top-K 检索持续影响管线 B 的 `RumorPolicy` 与 `DealTerms`。
