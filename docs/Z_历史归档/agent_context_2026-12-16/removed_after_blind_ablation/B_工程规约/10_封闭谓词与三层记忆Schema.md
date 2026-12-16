# 10_封闭谓词与三层记忆 Schema 规约

> **文档性质**：B 类工程规约 — 封闭结构化谓词（`ECWPredicateOp` / `FCWStructuredPredicate` / `FCWPredicateGroup`）、三层记忆（Working / Episodic / Semantic）及单写者账本扩展的**唯一权威数据结构定义**。
> **适用对象**：UE C++ 工程师、AI 管线与任务中枢开发者。
> **关联文档**：[09_世界内容包Schema.md](09_世界内容包Schema.md)｜[11_动态任务提案协议.md](11_动态任务提案协议.md)

---

## 1. 封闭谓词算子表（`ECWPredicateOp` v1）

所有任务目标完成/失效条件、交互钩子激活/失效条件、HTN 方法前置条件、与 NPC 结构化情景/语义记忆均统一使用封闭谓词表示。Schema 演进遵循**只增算子、不改既有算子语义**原则。

| 枚举值 (`ECWPredicateOp`) | `SubjectID` | `TargetID` | `TagOrKey` | `ExpectedValue` | `Threshold` | 确定性求值语义 |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `EntityDead` | 目标实体 ID | — | — | — | — | `WorldState->IsEntityDead(SubjectID)` |
| `ContainerHasItem` | 容器 ID | — | `ItemID` | — | 数量下限（默认 1） | `WorldState->GetItemCount(SubjectID, TagOrKey) >= max(1, Threshold)` |
| `ContainerHasTag` | 容器 ID | — | 物品/因果标签 | — | 数量下限（默认 1） | 容器内存在匹配 `TagOrKey` 的物品且总计数达标 |
| `FactionRelationGE` | `Player` 或派系 A | 派系 B（`SubjectID=="Player"` 时读 `PlayerReputation[TargetID]`） | — | — | 阈值 `[-100,100]` | 声望或派系间关系 `>= Threshold` |
| `FactionRelationLE` | `Player` 或派系 A | 派系 B | — | — | 阈值 `[-100,100]` | 声望或派系间关系 `<= Threshold` |
| `EntityRelationGE` | NPC ID | 目标实体 ID | — | — | 阈值 `[-100,100]` | `WorldState->GetEntityRelation(SubjectID, TargetID) >= Threshold` |
| `NPCBeliefMatches` | **必传** NPC ID | — | 信念/谓词键 | 期望值（空则判存在） | — | **严格 NPC 范围化读取**，禁止跨 NPC 遍历 |
| `ZoneControlledBy` | `ZoneID` | `FactionID` | — | — | — | `ZoneStateLedger[SubjectID].ControllingFactionID == TargetID` |
| `ZoneFlagEquals` | `ZoneID` | — | 白名单 Flag 键 | 期望值 | — | `ZoneStateLedger[SubjectID].ZoneFlags[TagOrKey] == ExpectedValue` |
| `EntityStateEquals` | 实体 ID | — | 状态键（如 `Arrested` / `Sabotaged`） | 期望值 | — | 实体状态标志匹配 `ExpectedValue` |
| `SkillCheckPassed` | 发起者 ID | — | `CheckID` | — | — | 已通过指定技能检定记录 |
| `DealCompleted` | 交互主体/NPC ID | 目标/物品 ID | 交易或服务 ID | — | — | 双方契约/交易/服务已由单写者提交完成 |
| `GlobalFactPresent` | — | — | `FactTag` | 期望值（空则判存在） | — | `WorldState->HasGlobalFact(TagOrKey)` |

* **取反语义**：`bNegate == true` 时对上述布尔求值结果取反（`!Result`）。

---

## 2. 谓词组析取范式（`FCWPredicateGroup`，R2 核心补强）

初版仅支持单一 AND 数组，无法表达“区域易主 **或** 目标被捕”等或然目标。R2 统一采用**组内 AND、组间 OR** 的析取范式（DNF）：

```text
EvaluatePredicateGroups(Groups):
  - 若 Groups 为空：按场景契约返回默认值（完成条件为空视为 false；失效条件为空视为 false；前置条件为空视为 true）
  - 否则：存在至少一个 Group ∈ Groups，使得 Group.Predicates 中所有 P 都满足 EvaluatePredicate(P) == true
```

### JSON 表示规范

```json
"CompletionPredicateGroups": [
  {
    "Predicates": [
      { "Op": "ZoneControlledBy", "SubjectID": "Zone_CaravanCamp", "TargetID": "Faction.Lord" }
    ]
  },
  {
    "Predicates": [
      { "Op": "EntityStateEquals", "SubjectID": "NPC_CaravanLead", "TagOrKey": "Arrested", "ExpectedValue": "true" }
    ]
  }
]
```

---

## 3. 单写者世界账本扩展（`UCWWorldState`）

1. **派系账本（`FCWFactionLedger`）**：
   * `PlayerReputation`: `TMap<FName, int32>`（`FactionID -> [-100, +100]`）
   * `FactionMatrix`: `TMap<FName, int32>`（`"FactionA->FactionB" -> [-100, +100]`）
2. **区域账本（`FCWZoneStateRecord`）**：
   * `ZoneID`、`ControllingFactionID`、`AlertStateTag`、`ZoneFlags`（**键名封闭化**，仅允许预定义白名单键：`SupplyStatus`、`PriceMultiplier`、`GateAccess`、`PatrolLevel`、`LockdownReason`）。
3. **实体状态标志（`EntityStateFlags`）**：
   * 存储开放世界实体运行时状态（如 `Arrested`、`Escorted`、`Sabotaged`、`GateUnlocked`）。
4. **有界环形事件流（`EventLog`）**：
   * 容量上限 `MaxEventLogCapacity = 2048`，维护 `EarliestRetainedSeqID` 与单调递增 `NextEventSeqID`（存档读档必须恢复 `NextEventSeqID`）。
   * 查询接口 `GetEventsSinceSeqID(int64 SinceSeqID, bool& bOutWindowEvicted)`：若 `SinceSeqID < EarliestRetainedSeqID - 1`，置 `bOutWindowEvicted = true`，仲裁器视为 `StaleWorldDrift`。
5. **NPC 范围化信念读接口（R2）**：
   * 所有读写接口**必须显式传入 `NPCID`**（如 `GetNPCBelief(FName NPCID, FName Key, FString& OutValue)`）；严禁保留跨 NPC 切片遍历兜底或按 Key 字符串猜测 NPC 归属的回填逻辑。

---

## 4. NPC 三层记忆 Schema（`UCWNPCMemoryComponent`）

废除仅截断最新 8 条自由字符串的临时记忆模型，改用结构化三层记忆：

| 层级 | 容量上限 | 存储结构 | 写入与淘汰策略 |
| :--- | :---: | :--- | :--- |
| **工作记忆（Working）** | 16 | `FCWStructuredPredicate` + 近期高显著性事件句柄 + 当前活跃任务栈上下文 | 即时感知/对话刺激写入；FIFO + 低显著性淘汰 |
| **情景记忆（Episodic）** | 64 | `MemoryID`、`Timestamp`、`WorldSeqID`、`Salience`（随时间衰减）、`Source`（`DirectWitness`/`InformedByNPC`/`PlayerClaim`/`Derived`）、`SourceEntityID`、`Predicate`（`FCWStructuredPredicate`）、`RelatedQuestID`、`RelatedFactionID` | 吸收原 `WitnessMemories` 与 `AnchorLedger`；淘汰时优先淘汰低显著性、无任务/派系关联的日常条目，**保护高显著性恩怨与任务关键条目** |
| **语义记忆（Semantic）** | 无硬性短窗截断（建议上限 64） | 沉淀后的长期立场、信任倾向、对派系/实体的总结谓词 | 由情景记忆多次强化或重大背叛/结盟事件沉淀生成；随 `UCWWorldStateSerializer` 持久化 |

### 相关性检索规则（用于构建管线 B 快照）

构建 `FCWNPCStrategySnapshot` 时，**禁止只取最近 N 条**，而是按当前焦点（`TriggerQuestID`、`TargetEntityID`、`TargetFactionID`）计算相关性得分：
$$\text{Score} = w_{\text{entity}} \cdot \mathbb{I}(\text{EntityMatch}) + w_{\text{quest}} \cdot \mathbb{I}(\text{QuestMatch}) + w_{\text{faction}} \cdot \mathbb{I}(\text{FactionMatch}) + w_{\text{salience}} \cdot \text{DecayedSalience}$$
取 Top-K（默认 ≤ 12 条）入快照，并附带每条的 `MemoryID` 供门禁 D3 值级锚定校验。
