# 02_NPC派系与内容包数据配置规约（`BlackRiverTrade.json`）

> **落地状态（2026-12-08）**：`BlackRiverTrade.json` 已实现 12 NPC / 5 区域 / 4 派系 / 4 任务 / 10 Props / 11 ItemOntologies / 41 MetadataStrings；`validate_v4_schemas.py` 为 `[PASS]`。

> **文档性质**：B 类工程规约 — `Content/ContentPacks/BlackRiverTrade.json` 从 4 NPC 骨架扩容至 **4 派系 / 5 区域 / 12 NPC / 10+ 物品 / 12+ 交互实体** 的权威配置规格。
> **Schema 权威**：所有字段名与类型必须严格符合 [09\_世界内容包Schema.md](../09_世界内容包Schema.md)（`SchemaVersion = 2`），并通过 `python docs/C_工具脚本/validate_v4_schemas.py` 离线校验。
> **上游依赖**：[01\_世界生态与空间关卡搭建指南](01_世界生态与空间关卡搭建指南.md)（区域坐标与门禁位置）。
> **下游联动**：[03\_HTN任务网络与跨昼夜演化设计](03_HTN任务网络与跨昼夜演化设计.md)（HTN 方法表与 4 条任务网定义）。

---

## 1. 派系配置与关系矩阵（`Factions` & `FactionMatrixSeeds`）

在保留原有 3 个派系的基础上，新增第 4 派系 **`Faction.RiverGuild`（黑水渡帮）**，形成“官府执法 / 合法商盟 / 民生药师 / 灰市水匪”四方博弈结构：

| `FactionID` | `DisplayName` | `InitialPlayerReputation` | `AuthorityCapabilityTags` | `ProtectedClass` | `AssaultBounty` |
| :--- | :--- | :---: | :--- | :---: | :---: |
| **`Faction.Lordship`** *(复用)* | 领主商站守备队 | `0` | `["EnforceLaw"]` | `true` | `40` |
| **`Faction.Caravan`** *(复用)* | 黑河行商盟 | `0` | `[]` | `false` | `0` |
| **`Faction.Herbalist`** *(复用，2 项调整)* | 河湾药师会 | `10` | `[]` | `true`（现状为 `false`） | `25`（现状为 `0`） |
| **`Faction.RiverGuild`** *(新增)* | 黑水渡帮 | `-5` | `[]` | `false` | `0` |

> **`Faction.Herbalist` 调整项说明（非静默变更）**：当前 `BlackRiverTrade.json:47-53` 中该派系为 `ProtectedClass = false`、`AssaultBounty = 0`；本方案将其调整为 `true / 25` 属**有意的设计变更**——玩法意图为“药师会受官府庇护阶级保护、袭击药师将招致 25 赏金通缉”，与“病棚急症”民生危机轴呼应。经核 `wp10_i18n` 对 BRT 无该两项的断言（赏金断言位于 TownSandbox 段），回归不受影响；若决定不引入该玩法意图，则保持现状 `false / 0` 亦可。

**`FactionMatrixSeeds`（6 组双向初始关系）**：
- `Faction.Lordship` ↔ `Faction.Caravan`：`-25`
- `Faction.Lordship` ↔ `Faction.Herbalist`：`+20`
- `Faction.Lordship` ↔ `Faction.RiverGuild`：`-55`
- `Faction.Caravan` ↔ `Faction.Herbalist`：`+10`
- `Faction.Caravan` ↔ `Faction.RiverGuild`：`+15`
- `Faction.Herbalist` ↔ `Faction.RiverGuild`：`-15`

**`PropagatableEventTags`（扩展可传播事件）**：
保留并补全为 `["Act.Crime", "Act.Combat.Eliminated", "Act.Item.Planted", "Act.Item.Destroyed", "Act.Gate.Open", "Act.Faction.Reputation", "Act.Zone.ControlChanged"]`，确保区域易主与物证焚毁均能被周边目击者写入情景记忆并进入多跳流言链。

---

## 2. 12 名阶梯式 NPC 完整配置表（`NPCs[]`）

> **强制兼容要求**：原有 4 名 NPC（`NPC_CaptainVance`、`NPC_MerchantOrin`、`NPC_HerbalistSera`、`NPC_SmugglerRolf`）的 `NPCID`、`Faction`、`Capabilities` 与核心口袋物品保持兼容；坐标随 5 区域拓扑同步更新至新区域中心，并由 `bake_blackriver_trade.py` 同步静态入图。
> **外观辨识**：为每派系配置独立 `AvatarColor` 与 `VisualRolePieces`（参考 `MirehavenAbbey.json:318-323` 的 `RoleTabard` / `RoleCloak` / `RoleCollar` / `RoleSatchel` / `RolePauldron`），实现白盒阶段肉眼秒分阵营（领主=深蓝金领、商队=琥珀棕肩甲、药师=翠绿药囊、渡帮=暗炭灰斗篷、掌柜=暖褐围裙）。
> **速记映射说明（`MUST` 展开，不存在字符串 DSL 解析器）**：本文为书写紧凑，行为包以速记表示（如 `Sentry_Checkpoint(P10)`、`WorkStation(SO.Work.Inspect, 07:00-19:00)`、`Patrol_CampToDock(18:00-06:00)`）。引擎对 `DefaultPackages[]` 只认结构化字段（`FCWContentAIPackageSpec`，`Source/CausalWorld/Public/Core/CWContentPackTypes.h:276-330`）：`PackageType`（`ECWAIPackageType` 十二类，含 `Sentry` / `Patrol` / `Wander` / `WorkStation` / `ReportEvent` / `GuardZone`，`Source/CausalWorld/Public/AI/CWAIPackageTypes.h:17-54`）、`Priority`、`PatrolWaypoints`、`bUseScheduleWindow` / `ScheduleStartHour` / `ScheduleEndHour`、`DesiredSlotActionTag` 等。展开示例：`Sentry_Checkpoint(P10)` ≙ `{ PackageType: "Sentry", Priority: 10, AnchorLocation: 哨卡坐标 }`；`WorkStation(SO.Work.Inspect, 07:00-19:00)` ≙ `{ PackageType: "WorkStation", DesiredSlotActionTag: "SO.Work.Inspect", bUseScheduleWindow: true, ScheduleStartHour: 7, ScheduleEndHour: 19 }`。

### 2.1 五名核心决策者（主导 HTN、任务钩子与派系走向）

| `NPCID` & 名称 | 派系 & 初始坐标 `[X,Y,Z]` | `RoleTags` & `Capabilities` | `AllowedVerbs` | 初始信念 (`InitialBeliefs`) & 口袋物品 (`PocketItems`) | `DefaultPackages` & `TerritoryRule` |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **`NPC_CaptainVance`** 守备队长·万斯 *(复用)* | `Faction.Lordship`<br>`[0, 2240, 96]` | `Role.Authority`, `Trait.Brave`<br>`EnforceLaw`, `UnlockAccess` | `GrantAccess`, `InspectTarget`, `DispatchMove`, `EngageHostile`, `UpdateBelief`, `TransferItem` | 信念：`Belief.Vance.SuspiciousOfCaravan=true`<br>口袋：`Item_TradeCharter`(1)、银币(50) | `Sentry_Checkpoint`(P10) + `GuardZone`(P12)；`TerritoryRule` 守卫北岸桥头禁区（半径 360cm，通行证 `Item_TradeCharter`） |
| **`NPC_MerchantOrin`** 行商执事·奥林 *(复用)* | `Faction.Caravan`<br>`[2120, 320, 96]` | `Role.Merchant`, `Trait.Greedy`<br>`HostileRival`, `TradeTools` | `GrantAccess`, `TransferItem`, `UpdateBelief`, `ModifyRelation` | 信念：`Belief.Orin.ProtectsSmuggling=true`<br>口袋：银币(80)、`Item_CaravanManifest`(1) | `Sentry_Camp`(P10) + `WorkStation(SO.Work.Inspect, 07:00-19:00)` |
| **`NPC_HerbalistSera`** 草药师·塞拉 *(复用)* | `Faction.Herbalist`<br>`[-2100, 300, 96]` | `Role.Healer`, `Trait.Devout`<br>`AnalyzeSubstance`, `TradeTools` | `PerformService`, `TransferItem`, `UpdateBelief` | 信念：`Belief.Sera.NeedsHerbs=true`<br>口袋：`Item_FeverRemedy`(1)、银币(30) | `Sentry_Herbalist`(P10) + `WorkStation(SO.Work.Brew, 06:00-21:00)` |
| **`NPC_SmugglerRolf`** 渡口暗桩·罗尔夫 *(复用)* | `Faction.Caravan`<br>`[2260, 40, 96]` | `Role.Outlaw`, `Trait.Craven`<br>`BlackmailTarget`, `UnlockAccess` | `GrantAccess`, `TransferItem`, `UpdateBelief` | 信念：`Belief.Rolf.FearsLordship=true`, `Belief.Rolf.KnowsDockRoute=true`<br>口袋：银币(35)、`Item_SmuggleToken`(1) | 白昼 `Sentry_CampSouth(06:00-18:00)`；黄昏至深夜 `Patrol_CampToDock(18:00-06:00)` 往返营地与南岸码头 |
| **`NPC_DockBossMaren`** 渡帮头目·玛伦 *(新增)* | `Faction.RiverGuild`<br>`[620, -2140, 96]` | `Role.Outlaw`, `Trait.Greedy`<br>`UnlockAccess`, `HostileRival`, `TradeTools` | `GrantAccess`, `TransferItem`, `UpdateBelief`, `ModifyRelation`, `EngageHostile` | 信念：`Belief.Maren.BribedClerkHale=true`, `Belief.Maren.ControlsPier=true`<br>口袋：`Item_BlackMarketHerbs`(1)、`Item_SmuggleToken`(1)、银币(120) | `Sentry_Dock`(P10) + 夜间 `WorkStation(SO.Work.Smuggle, 20:00-05:00)`；`TerritoryRule` 守卫暗渡闸门（半径 320cm，通行证 `Item_SmuggleToken`） |

### 2.2 七名外围执行与多跳传播者（支撑空间降频、昼夜人流与流言网）

| `NPCID` & 名称 | 派系 & 初始坐标 `[X,Y,Z]` | `RoleTags` & `Capabilities` | 昼夜作息与巡逻路由 (`DefaultPackages`) | 生态职责与信息链路角色 |
| :--- | :--- | :--- | :--- | :--- |
| **`NPC_GuardBram`** 哨卡巡兵·布拉姆 *(新增)* | `Faction.Lordship`<br>`[-140, 1400, 96]` | `Role.Authority`, `Trait.Diligent`<br>`EnforceLaw` | 白昼 `Patrol(06:00-20:00)`：`[0, 1900]` ↔ `[0, 350]`（哨卡↔驿集）；夜间 `Sentry` 守桥头 | **官方耳目**：把驿集听来的异常/流言上报万斯，形成北线多跳传播 |
| **`NPC_ClerkHale`** 税关书吏·黑尔 *(新增)* | `Faction.Lordship`<br>`[220, 2080, 96]` | `Role.Official`, `Trait.Craven`<br>`AnalyzeSubstance`, `BlackmailTarget` | 白昼 `WorkStation(SO.Work.Desk, 07:00-18:00)` 驻哨卡；傍晚 `Wander(18:00-23:00)` 赴驿集酒桌 | **制度漏洞**：口袋持 `Item_TaxSealCopy`；既可被揭发受贿（`Q3`），也可被玩家贿赂绕开万斯签发特许状（`Q1` 替代路线） |
| **`NPC_CaravanPorter`** 商队脚夫·托比 *(新增)* | `Faction.Caravan`<br>`[1780, 280, 96]` | `Role.Merchant`, `Trait.Craven`<br>`TradeTools` | 白昼 `Patrol(07:00-19:00)`：`[1980, 300]` ↔ `[350, 120]`（营地↔驿集）；夜间 `Sentry` 回营地 | **东线传声筒**：目击营地偷窃/焚毁后往返驿集扩散风声，受 `ActiveRumorStrategy` 调控 |
| **`NPC_CaravanGuard`** 商队护卫·加雷斯 *(新增)* | `Faction.Caravan`<br>`[1980, 470, 96]` | `Role.Outlaw`, `Trait.Brave`<br>`HostileRival` | `Patrol` 巡逻营地货箱周边（`[1980,470]` ↔ `[2350,470]` ↔ `[2350,390]` ↔ `[1980,390]`）；配置 `TerritoryRule` 保护货箱区（半径 300cm） | **营地武装阻力**：为潜行偷取 `Item_SmuggledHerbs` / `Item_CaravanLedger` 提供视野压迫；守备队查封时参与阵营对抗 |
| **`NPC_ApprenticeLina`** 药棚学徒·莉娜 *(新增)* | `Faction.Herbalist`<br>`[-1720, 240, 96]` | `Role.Healer`, `Trait.Diligent`<br>`TradeTools` | 白昼 `Patrol(07:00-18:00)`：`[-1950, 260]` ↔ `[-320, 80]`（药棚↔驿集）；夜间回药棚照料病患 | **西线信使**：向驿集打听草药消息并带回塞拉，将外界物价与货源变动传入药师会 |
| **`NPC_DockLookout`** 码头望风·克鲁 *(新增)* | `Faction.RiverGuild`<br>`[380, -1350, 96]` | `Role.Outlaw`, `Trait.Craven`<br>`BlackmailTarget` | 白昼 `Sentry` 蹲守驿集南口暗处；夜间 `Patrol(20:00-05:00)` 往返南口与暗渡码头 | **南线暗哨**：监视官兵动向并向玛伦通风报信；可被威吓/贿赂套出 `Belief.Lookout.HaleBribed` |
| **`NPC_InnkeeperToma`** 驿栈掌柜·托马 *(新增)* | `Faction.Caravan`（或中立商籍）<br>`[-80, 120, 96]` | `Role.Merchant`, `Trait.Greedy`<br>`TradeTools` | 全天 `WorkStation(SO.Work.Counter)` 驻守 `Zone_CrossroadMarket` 中心驿栈 | **全域流言中转站**：汇聚四方外围 NPC 的二手情报，按管线 B 策略对外 `Truthful / Withhold / Distort` 转发，并向玩家提供情报交易 |

---

## 3. 物品本体扩容（`ItemOntologies[]`）

保留现有 5 件物品，新增 5 件一物多用道具，强化跨任务耦合与多解路径：

| `ItemID` | 名称 | 状态 | `CausalProperties` | `bCanPlant` / `OnDestroyTruthKey` | 多线用途 |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `Item_PlayerCoins` | 行省银币 | 复用 | `["Currency"]` | `false` / — | 初始 80 枚；用于贿赂书吏、买黑市草药、付水路渡资 |
| `Item_TradeCharter` | 领主商路特许状 | 复用 | `["OfficialSeal", "HighValue"]` | `false` / — | 开启 `Gate_RiverBridge`；可通过万斯正统签发、偷窃/击杀万斯、或贿赂黑尔伪造取得 |
| `Item_SmuggledHerbs` | 走私清热草药箱 | 复用 | `["Contraband", "MedicalRecord", "HighValue"]` | `true` / `Truth.Herbs.Destroyed` | 交塞拉救疫情（`Q2`）、交万斯作走私物证（`Q1`）、或投入火盆销毁引发 `Q2+Q3` 跨任务共振 |
| `Item_CaravanLedger` | 黑河税关暗账 | 复用 | `["SmugglingRecord", "IncriminatingEvidence", "BlackmailLeverage"]` | `true` / `Truth.CaravanLedger.Destroyed` | 交万斯触发查封（`Q1`）、勒索奥林/罗尔夫、卖给玛伦、或焚毁破坏前提 |
| `Item_FeverRemedy` | 急症退热合剂 | 复用 | `["MedicalRecord", "HighValue"]` | `false` / — | 塞拉制药产物；可用于换取领主/商队好感或自用回血 |
| **`Item_BlackMarketHerbs`** | 灰市替代草药包 | **新增** | `["Contraband", "MedicalRecord"]` | `true` / `Truth.BlackMarketHerbs.Destroyed` | 玛伦持有的替代药源；当 `Item_SmuggledHerbs` 被烧毁或充公时，成为 `Q2` 的天然自愈补救解 |
| **`Item_TaxSealCopy`** | 税关副印鉴 | **新增** | `["OfficialSeal", "BlackmailLeverage", "IncriminatingEvidence"]` | `true` / — | 书吏黑尔贴身携带；既可证明其收受渡帮贿赂（`Q3` 揭发线），也可迫使其签发特许状（`Q1` 灰市线） |
| **`Item_SmuggleToken`** | 黑水暗渡铜牌 | **新增** | `["Key", "Contraband"]` | `true` / — | 开启南岸 `Gate_SmugglerPier` 暗渡水路的凭证（可交易、偷窃或搜尸取得） |
| **`Item_DockBribeNote`** | 渡帮行贿密信 | **新增** | `["IncriminatingEvidence", "SmugglingRecord", "BlackmailLeverage"]` | `true` / `Truth.BribeNote.Destroyed` | 藏于南岸码头暗箱，写明玛伦每月向税关书吏黑尔行贿以延长吊桥封锁；可交万斯触发查封码头 |
| **`Item_LockpickSet`** | 精钢开锁工具 | **新增** | `["LockpickTool", "Contraband"]` | `false` / — | 驿栈掌柜托马处可购（30 银币）或码头偷取；可撬开码头暗箱与营地锁箱（不可撬主出口 `Gate_RiverBridge`） |

---

## 4. 场景交互物、工位与地标配置（`Props[]` / `SaveLandmarks` / `MetadataStrings`）

### 4.1 关键 `Props[]` 与 `SmartObjectSlots` 清单
- **保留并更新坐标**：
  - `Chest_SmugglerCrate`（东岸营地 `[2240, 460, 0]`，含 `Item_SmuggledHerbs`，附 `SO.Work.Inspect` 槽位）
  - `Desk_CheckLedger`（东岸营地 `[2360, 200, 0]`，含 `Item_CaravanLedger`，`OwnerID = NPC_SmugglerRolf`）
  - `Prop_CampBrazier`（东岸营地 `[1950, 160, 0]`，`Prop.Burnable`，支持焚毁 `Item_CaravanLedger`、`Item_SmuggledHerbs`、`Item_DockBribeNote`）
  - `Gate_RiverBridge`（北岸 `[0, 2750, 0]`，`Prop.ExitGate`，`bAllowLockpickItem = false`，`RequiredItemID = Item_TradeCharter`）
- **新增交互物与工位**：
  - `Board_BlackRiverDecree`（中心驿集 `[-120, -220, 0]`，`NoticeBoard`）：开局世界态势告示，写入 `Fact.BlackRiver.NoticeRead`。
  - `Station_MarketCounter`（中心驿集 `[-80, 20, 0]`）：挂载 `SO.Work.Counter`（工作槽位在桌后 `[0,120]`，Browse 槽位分列左右）供掌柜托马驻守，并供东西南北外围 NPC 驻留交换情报。
  - `Station_HerbalistTable`（西岸药棚 `[-2100, 200, 0]`）：挂载 `SO.Work.Brew`（工作槽位在桌后 `[0,120]`）供塞拉制药；同时支持交互查看病棚库存状态。
  - `Desk_TaxOffice`（北岸哨卡 `[220, 1980, 0]`）：挂载 `SO.Work.Desk`（工作槽位在桌后 `[0,-120]`）供书吏黑尔白昼办公。
  - `Chest_DockBribeBox`（南岸码头 `[760, -2240, 0]`，`Chest`，上锁，可撬锁）：内置 `Item_DockBribeNote`（`OwnerID = NPC_DockBossMaren`），附 `SO.Work.Smuggle` 槽位。
  - `Gate_SmugglerPier`（南岸码头 `[600, -2620, 0]`，`WoodDoor`，`Prop.ExitGate`，`bAllowLockpickItem = false`，`RequiredItemID = Item_SmuggleToken`）：第二条撤离出口，开启同样写入 `Fact.Milestone.BlackRiverCleared`。

### 4.2 `SaveLandmarks` 与 `MetadataStrings` 校验要求
- **`SaveLandmarks`（由 4 处扩为 6 处）**：北岸领主哨卡 `[0, 2200]`、黑河商队营地 `[2100, 300]`、河湾药师棚 `[-2100, 300]`、黑水暗渡码头 `[600, -2100]`、河湾中转驿集 `[0, 0]`、南岸入站渡口 `[40, -1050]`。
  - **同步提醒**：扩为 6 处后，`MUST` 按 [04 §2.1](04_引擎消费闭环与测试验收规约.md) 同步更新 `CWBenchmarkI18nSuite.cpp:140` 的地标数量断言（`!= 4` → `!= 6`），并同步修改 `:146-151` 的哨卡地名断言坐标期望（`[0,800,100]` → `[0,2200,100]`，与本表哨卡地标新坐标一致）——漏改任一处，`wp10_i18n` 必失败。
- **`MetadataStrings`**：保留现有全部 38 个文案键（`wp10_i18n` 的必备键清单为 19 键，见 `Source/CausalWorld/Private/Core/Benchmark/CWBenchmarkI18nSuite.cpp:18-39` 的 `RequiredMetadataKeys`；现包 38 键全量见 `BlackRiverTrade.json:490-529`），全数保留并随扩容增量，确保 `wp10_i18n` 套件全键齐备断言 100% 通过。
- **`CompassPOIs`**：为 5 大区域 + 北岸吊桥补充彩色罗盘地标，便于中尺度 60m+ 地图中的方向感与跑图引导。

### 4.3 银币扣费与物品交割的配置路径（`InteractionRules` / `ItemOrServiceCoinCost`）

钩子（`InteractionHooks`）的 `OnSelectEffectPredicate` 效果枚举仅含事实/状态/关系类效果（`GlobalFactPresent` / `DealCompleted` / `EntityStateEquals` / `ZoneControlledBy` / `ZoneFlagEquals` / `FactionRelationGE` / `NPCBeliefMatches`，`Source/CausalWorld/Private/Simulation/Quest/CWQuestWebSubsystem.cpp:894-950`），**没有 `TransferItem`**——因此一切涉及银币扣费与物品发放的交互 `MUST` 走以下两条既有数据通道之一，`MUST NOT` 在钩子字段内寻找发物品/扣费能力：

- **通道 A：`InteractionRules` + `Effects`（`EffectType = TransferItem`）**。规则结构为 `FCWContentInteractionRule`（`Source/CausalWorld/Public/Core/CWContentPackTypes.h:470-510`：`RuleID` / `TriggerAction` / `ActorNPCID` / `TargetID` / `RequiredItemOrFactID` / `FeedbackRuleKey` / `NotificationMessage` / `Effects[]`），效果枚举含 `TransferItem / AddItem / RemoveItem / AddGlobalFact / SetWorldTruth / SetNPCBelief / ModifyRelation / ModifyFactionReputation / SetEntityStateFlag / AddBounty / EmitEvent / OpenGate`（`:440` 注释）。适用于：`Hook_Hale_BribeCharter` 的 50 银币行贿、`Hook_Maren_BuyPassage` 的渡资扣费 + 发放 `Item_SmuggleToken`、托马处 30 银币购 `Item_LockpickSet`。配置示例（先例：`MirehavenAbbey.json:772` 的 `Rule_BuyLockpick`）：

  ```json
  "InteractionRules": [
    {
      "RuleID": "Rule_Toma_BuyLockpick",
      "TriggerAction": "Act.BlackRiver.BuyLockpick",
      "ActorNPCID": "NPC_InnkeeperToma",
      "TargetID": "Item_LockpickSet",
      "RequiredItemOrFactID": "Item_PlayerCoins",
      "FeedbackRuleKey": "TradeOrOffer",
      "NotificationMessage": "【交易达成】支付 30 枚银币，购得【精钢开锁工具】！",
      "NotificationColor": [0.3, 0.95, 0.48, 1.0],
      "Effects": [ { "EffectType": "TransferItem", "TargetID": "Item_LockpickSet", "IntValue": 1 } ]
    },
    {
      "RuleID": "Rule_Maren_GrantSmuggleToken",
      "TriggerAction": "Act.BlackRiver.BuyPassage",
      "ActorNPCID": "NPC_DockBossMaren",
      "TargetID": "Item_SmuggleToken",
      "RequiredItemOrFactID": "Item_PlayerCoins",
      "FeedbackRuleKey": "TradeOrOffer",
      "NotificationMessage": "【暗渡成交】渡资两讫，玛伦递来一枚黑水暗渡铜牌。",
      "NotificationColor": [0.35, 0.9, 0.55, 1.0],
      "Effects": [ { "EffectType": "TransferItem", "TargetID": "Item_SmuggleToken", "IntValue": 1 } ]
    }
  ]
  ```

- **通道 B：NPC 的 `ItemOrServiceCoinCost` 计价表**（先例 `MirehavenAbbey.json:415`：`{ "Item_LockpickSet": 25, "Gate_CellarVent": 15 }`）——按物品/服务 ID 直接定价，交易经既有 `TradeOrOffer` 反馈链完成，无需 Effects。

---

## 5. 数据配置自检命令（阶段 1 必跑）

> **落地回填（2026-12-08）**：`validate_v4_schemas.py` 已 `[PASS]`；包内计数为 12 NPC / 5 区域 / 4 派系 / 4 任务 / 10 Props / 11 ItemOntologies / 41 MetadataStrings。

每次编辑 `Content/ContentPacks/BlackRiverTrade.json` 后，立即运行：
```bash
python docs/C_工具脚本/validate_v4_schemas.py
```
确认输出 `[PASS]` 且零 Schema 错误（重点核查 `ZoneFlags` 白名单键、`NPCBeliefMatches` 必带 `SubjectID`、`InteractionHooks` 必带非空 `InvalidationPredicateGroups`）。
