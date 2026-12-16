# 09_世界内容包 Schema 规约

> **文档性质**：B 类工程规约 — CausalWorld v4.1 R2 世界内容包（Content Pack）JSON 与 `UCWSceneDefinitionDataAsset` 的**唯一权威数据结构定义**。
> **适用对象**：UE C++ 工程师、系统与叙事策划、内容包校验工具。
> **核心原则**：**场景资产唯一来源（Single Source of Scene Truth）**——所有具体关卡的实体名、坐标、派系、物品本体、交互规则、AI 行为包、工位、领地规则、HTN 方法表与任务框架，仅允许存在于 `Content/ContentPacks/*.json`（或对应 `.uasset`），活跃核心 `Source/CausalWorld/` 源码（除 `Benchmark/`）禁止出现具体关卡实体硬编码。
> **关联文档**：[10_封闭谓词与三层记忆Schema.md](10_封闭谓词与三层记忆Schema.md)｜[11_动态任务提案协议.md](11_动态任务提案协议.md)｜[01_研发状态与交接看板.md](01_研发状态与交接看板.md)

---

## 1. 顶层结构（SchemaVersion = 2）

内容包存放于 `Content/ContentPacks/<PackID>.json`（兼容早期 `Content/SceneDefs/*.json`）。顶层字段定义如下：

```json
{
  "SchemaVersion": 2,
  "PackID": "BlackRiverTrade",
  "SceneName": "黑河商路：十字河湾",
  "PlayerStart": { "Location": [40, -1050, 100], "Yaw": 80.0 },
  "Ground": { "Center": [0, 100, -25], "Extent": [3600, 3600] },
  "StartingCoins": 80,
  "CrisisSeconds": 0.0,
  "WorldTruth": {},
  "Factions": [],
  "FactionMatrixSeeds": [],
  "Zones": [],
  "ItemOntologies": [],
  "EntityDisplayNames": {},
  "PropagatableEventTags": [],
  "NPCs": [],
  "Props": [],
  "InteractionRules": [],
  "DialogueRules": [],
  "QuestFrames": [],
  "LLMSystemPrompts": {}
}
```

---

## 2. 派系、关系矩阵与区域定义

### 2.1 `Factions[]` 与 `FactionMatrixSeeds[]`

| 字段 | 类型 | 说明 |
| :--- | :--- | :--- |
| `FactionID` | string (`FName`) | 如 `Faction.Lord`、`Faction.Caravan`、`Faction.Gang` |
| `DisplayName` | string | 玩家可见派系名称 |
| `InitialPlayerReputation` | int | 初始玩家声望 `[-100, +100]`，默认 `0` |
| `AuthorityCapabilityTags` | string[] | 具备执法/受理报案职能的标签（取代按 NPC 名字猜权威） |

`FactionMatrixSeeds[]` 每项为 `{ "FactionA": "Faction.Lord", "FactionB": "Faction.Gang", "Relation": -40 }`，单写者写入 `FCWFactionLedger::FactionMatrix`（范围 `[-100, +100]`）。

### 2.2 `Zones[]`（区域账本与触发范围）

| 字段 | 类型 | 说明 |
| :--- | :--- | :--- |
| `ZoneID` | string (`FName`) | 如 `Zone_CaravanCamp`、`Zone_DockWarehouse` |
| `DisplayName` | string | 罗盘与任务摘要可见地标名 |
| `Center` | float[3] | 区域中心世界坐标 `[x, y, z]` |
| `Extent` | float[3] | 包围盒半尺寸 `[hx, hy, hz]` |
| `ControllingFactionID` | string (`FName`) | 初始控制派系 |
| `AlertStateTag` | string (`FName`) | `Zone.Normal` / `Zone.Lockdown` / `Zone.Hostile` |
| `ZoneFlags` | object | 初始区域标志（键名必须在白名单内：`SupplyStatus`、`PriceMultiplier`、`GateAccess`、`PatrolLevel`） |
| `EnterEventTag` | string (`FName`) | 玩家进入该区域时广播的标准事件标签（取代坐标硬编码轮询） |
| `EnterFactID` | string (`FName`) | 可选：进入即写入单写者的全局事实 |

---

## 3. 物品本体与交互实体（`ItemOntologies[]` / `Props[]`）

### 3.1 `ItemOntologies[]`（数据驱动本体，取代 `CWCausalOntologyLibrary` 硬编码）

| 字段 | 类型 | 说明 |
| :--- | :--- | :--- |
| `ItemID` | string (`FName`) | 唯一物品标识 |
| `DisplayName` | string | 玩家可见名称 |
| `Description` | string | 背包检视详述 |
| `Category` | string | `Consumable` / `Document` / `Evidence` / `Misc` |
| `Rarity` | string | `Common` / `Uncommon` / `Rare` / `KeyItem` |
| `CausalTags` | string[] | 语义标签（如 `Cat.Doc.Ledger`、`Prop.Burnable`、`Prop.Contraband`、`Tool.Pry`） |
| `bCanPlant` | bool | 是否允许背身栽赃塞入他人（取代代码白名单硬编码） |
| `bUsable` / `bReadable` | bool | 是否可在背包使用/阅读 |
| `HealAmount` | float | 消耗品回血值 |
| `UnitWeight` / `UnitValue` | float / int | 基准单重与单价 |

### 3.2 `Props[]`（场景交互实体与 SmartObject 工位）

在既有 `FCWScenePropSpec` 基础上扩容以下字段：

* `PropTags` (`string[]`)：属性标签驱动行为（如 `Prop.Burnable`、`Prop.ExitGate`、`Prop.ContrabandContainer`），取代 `CWInteractableActor` 对具体道具名/门名的特判。
* `OnInteractFactID` / `OnDestroyTruthTemplate` (`string`)：交互或焚毁后写入的事实/真值模板（如 `Truth.Destroyed.{ItemID}`），禁止在 C++ 中写死具体关卡事实名。
* `SmartObjectSlots[]`：挂接工位站位数组，每项含：
  * `SlotID` (`string`)、`ActionTag` (`string`，如 `SO.Work.Forge`、`SO.Work.Guard`)、`LocalOffset` (`float[3]`)、`LocalRotation` (`float[3]`)、`GestureName` (`string`)、`bUseUpperBodySlot` (`bool`)、`UtilityWeight` (`float`)。

---

## 4. NPC 规格扩容（`NPCs[]` — R2 必含字段）

每个 NPC 条目在原有基础字段（`NPCID`, `DisplayName`, `Faction`, `Location`, `Yaw`, `AllowedVerbs`, `ValidTargets`, `InitialBeliefs`, `PocketItems`）上，**必须**支持以下扩容字段：

| 字段 | 类型 | 说明 |
| :--- | :--- | :--- |
| `RoleTags` | string[] | 职能与性格标签（如 `Trait.Brave`、`Role.Authority`、`Role.Merchant`） |
| `Capabilities` | string[] | 能力白名单（如 `CanArrest`、`CanUnlock`、`CanInspect`、`CanHeal`） |
| `DefaultPackages` | `FCWAIPackageSpec[]` | **R2 必含**：行为包数组（含 `PackageName`、`PackageType`、`Priority`、`AnchorLocation`、`WanderRadius`、`PatrolWaypoints`、`bUseScheduleWindow`、`ScheduleStartHour`、`ScheduleEndHour`、`DesiredSlotActionTag`、`InterruptPolicy`、`TraitUtilityModifiers`），消除默认硬编码 Sentry 包 |
| `TerritoryRule` | object (可选) | **R2 必含**：直接映射 `FCWTerritoryZoneRule`（`ZoneID`、`ZoneCenter`、`ZoneRadius`、`GuardHomeAnchor`、`LeashDistance`、`RequiredPassFactTag`、`RequiredTruthOrBeliefKey`、`RequiredInventoryPassItemID`、`WarningGraceSeconds`） |
| `HTNMethodTableID` | string (`FName`) | **R2 必含**：引用的 HTN 复合任务方法表（或直接内嵌 `HTNMethods[]`） |
| `HTNMethods` | `FCWHTNMethodSpec[]` | 内嵌方法表：`CompoundTaskID`（枚举原语）、`PreconditionGroups`（`FCWPredicateGroup[]`）、`SubTasks[]`（复合任务或 `PackageName` 叶任务） |
| `InitialRelations` | `map<FName, int>` | 对其他 NPC / 玩家的初始关系值 `[-100, +100]` |
| `SpecialStats` | object (可选) | 7 维 SPECIAL 属性覆盖（如 `Endurance` 派生最大 HP） |
| `KeyAnchors` | `FCWDialogueAnchorSpec[]` | 策划手写的关键叙事锚点（含 `AnchorID`、`ConditionGroups`、`PlayerOptionLabel`、`RequiredSkillName`、`SkillCheckDC`、`NPCLine`、`OnSelectPredicates`） |

---

## 5. 交互规则、对白规则与任务框架

### 5.1 `InteractionRules[]` 与 `DialogueRules[]`

* `InteractionRules[]`：替代 C++ 硬编码的交易/栽赃/出示/职能动作规则，包含 `RuleID`、`TriggerEventOrAction`、`ActorNPCID`、`RequiredItemOrTag`、`ConditionGroups`（`FCWPredicateGroup[]`）、`Effects[]`（单写者原子操作列表：`TransferItem`、`AddGlobalFact`、`SetWorldTruth`、`ModifyRelation`、`ModifyFactionReputation`、`SetEntityStateFlag`、`GrantZoneAccess`）、`TwoBeatActionType`、`FeedbackRuleKey`。
* `DialogueRules[]`：纯数据驱动规则库（替代 `CWTextAssembler.cpp` 内置修道院台词），按 `RuleKey`、`SpeakerRoleTag`、`Emotion`、`Text`、`CooldownTurns` 匹配。

### 5.2 `QuestFrames[]`（第三层任务中枢数据契约）

| 字段 | 类型 | 说明 |
| :--- | :--- | :--- |
| `QuestID` | string (`FName`) | 任务唯一标识（如 `Q1_TradeDispute`） |
| `Title` / `Summary` | string | 任务日志标题与背景矛盾简述 |
| `InitialLifecycle` | string | `Latent` / `Active` |
| `InvolvedNPCs` / `InvolvedFactions` / `KeyItemTags` / `KeyZones` / `WatchedFacts` | string[] | 自动构建反向索引 `EntityToQuestIndex` |
| `HardInvariants` | string[] | 不可违反的硬约束描述与谓词规则（如某派系绝不与杀首领者结盟） |
| `ResolutionPredicateGroups` | `FCWPredicateGroup[]` | 终局语义完成条件（组内 AND、组间 OR） |
| `Objectives[]` | `FCWQuestObjectiveSpec[]` | 初始目标清单：含 `ObjectiveID`、`LogSummary`、`JumpablePolicy`（`Full`/`Partial`/`Forbidden`）、`CompletionPredicateGroups`、`InvalidationPredicateGroups`、`InteractionHooks[]`、`OnSkippedDefaultFacts[]` |

### 5.3 `LLMSystemPrompts` & `PropagatableEventTags`

* `PropagatableEventTags` (`string[]`)：定义允许通过 `UCWKnowledgePropagationSubsystem` 广播的目击事件标签清单，取代 C++ 写死 3 类事件。
* `LLMSystemPrompts`：包含 `QuestArbiterRoleBrief` 与 `NPCStrategyRoleBrief`（仅背景世界观语境与规则约束，不含硬编码调试词），供 `CWLLMTransportClient` 注入。
