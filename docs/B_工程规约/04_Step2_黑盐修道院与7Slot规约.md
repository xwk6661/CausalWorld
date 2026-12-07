# 黑盐修道院沙盒与对话管线规约（Step 2 时期 · 部分章节已转历史）

> **文档性质**：《黑盐修道院：雾锁驿站》（`L_MirehavenAbbey`）的关卡部署、三区拓扑与 NPC 角色卡、两拍演出制与防软锁矩阵；**7-Slot / Stage 2 / OfferTray 相关章节已随 v4.1 R2 WP-04 删除，仅作历史契约溯源**。
> **适用对象**：UE5 客户端主程、关卡策划、系统策划、内容配置与 QA 自动化工程师。
> **工程基准**：UE 5.6 C++ / Windows PC Standalone。
>
> **⚠️ 阅读前必看（2026-12-07 v4.1 R2 现状校正）**：
> * **现行主链路**：玩家按 `E` → `UCWDialogueSession::GetAvailableChoices()`（`bUseDynamicContextMode = true`）实时生成 2~4 个语境选项 → 高显著性事件 → **管线 B `UCWNPCStrategyService::RequestCognitivePlanAsync`**（原 `UCWCognitiveScheduler` 已删除，其冷却/承诺期/Single-Flight 语义由新服务承接）→ **四维门禁（D1 时序 / D2 物理真值 / D3 硬约束与值级锚定 / D4 可达性编译）** → 行为树 + `UCWTwoBeatExecutionService` 两拍演出 + 预烘焙 `GreetingBrief`（0ms 读缓存）+ `CWDialogueRuleDB.csv` 规则库。
> * **已删除（本文对应章节仅作历史记录，`MUST NOT` 作为施工依据）**：7-Slot `[T][M][E][F][R][A][X]` 语义路由、Stage 2 后置润色（`cw.Semantic.PostGatePolish`）、`UCWOfferTrayWidget` 筹码盘。对应 §2.1L、§2.2、§六、§7.2。**裁定与执行凭证见 [01 §5.5](01_研发状态与交接看板.md) 与 §1.3b。**
> * **现行内容配置口径**：修道院已迁为 `Content/ContentPacks/MirehavenAbbey.json`，Schema 见 [09](09_世界内容包Schema.md)，谓词与记忆见 [10](10_封闭谓词与三层记忆Schema.md)，提案协议见 [11](11_动态任务提案协议.md)。
>
> **更新日期**：2026-12-07（v4.1 R2 校正：`UCWCognitiveScheduler` → `UCWNPCStrategyService`；7-Slot / Stage 2 / OfferTray 章节标记为历史）
> **信源等级**：B 类工程规约（修道院关卡设定与两拍演出制的唯一权威定义；整体进度、三态口径与内容包 Schema 分别以 [01](01_研发状态与交接看板.md) / [09](09_世界内容包Schema.md) 为准）。
> **关联文档**：[01_研发状态与交接看板.md](01_研发状态与交接看板.md)（**三态口径与裁定结果**）｜[09_世界内容包Schema.md](09_世界内容包Schema.md)（现行内容包）｜[03_C++源码架构与模块导读.md](03_C++源码架构与模块导读.md)｜[05_关卡内容与对话脚本配置指南.md](05_关卡内容与对话脚本配置指南.md)｜[02_环境构建与自动化测试规约.md](02_环境构建与自动化测试规约.md)（双闭环门禁）。

---

## 目录

- [第一章：部署定位、设计边界与压缩原则](#第一章部署定位设计边界与压缩原则)
  - [1.1 场景目标与 AI 的真实位置](#11-场景目标与-ai-的真实位置)
  - [1.2 四条硬性工程边界与规模压缩口径](#12-四条硬性工程边界与规模压缩口径)
  - [1.3 能力落地对照总览](#13-能力落地对照总览)
- [第二章：对话管线、异步调度与两拍演出制](#第二章对话管线异步调度与两拍演出制)
  - [2.1 现行动态语境对话契约与延迟掩盖机制](#21-现行动态语境对话契约与延迟掩盖机制)
  - [2.1L 历史（已删除）：7-Slot 筹码组合盘契约](#21l-历史v41-r2-已删除7-slot-筹码组合盘契约)
  - [2.2 通用开放世界七槽封闭枚举权威表（遗留链路参考）](#22-通用开放世界七槽封闭枚举权威表遗留链路参考)
  - [2.3 标准异步 HTTP、双层 Action Gate 与两拍演出制](#23-标准异步-http双层-action-gate-与两拍演出制two-beat-execution)
- [第三章：三区紧凑空间拓扑、静态入图与 4 名高反差原型 NPC 部署](#第三章三区紧凑空间拓扑静态入图与-4-名高反差原型-npc-部署)
  - [3.1 关卡静态入图与 `Find-Or-Spawn` 部署规约](#31-关卡静态入图与-find-or-spawn-部署规约)
  - [3.2 三区紧凑空间拓扑、视野联防与潜行盲区矩阵](#32-三区紧凑空间拓扑视野联防与潜行盲区矩阵)
  - [3.3 4 名高反差原型 NPC 角色卡、BT 行为包与权限白名单](#33-4-名高反差原型-npc-角色卡bt-行为包与权限白名单)
  - [3.4 关系矩阵初始化与阵营火并阈值](#34-关系矩阵初始化与阵营火并阈值)
- [第四章：世界初始状态清单（9 物品、双层认知库与交互实体）](#第四章世界初始状态清单9-物品双层认知库与交互实体)
  - [4.1 全量物品与容器清单（含堆叠货币与 `bCanPlant` 标记）](#41-全量物品与容器清单含堆叠货币与-bcanplant-标记)
  - [4.2 双层状态库隔离：`WorldTruth` vs `NPCBeliefs`](#42-双层状态库隔离worldtruth-vs-npcbeliefs)
  - [4.3 场景交互实体与多路径门禁配置](#43-场景交互实体与多路径门禁配置)
- [第五章：三线交织任务图谱、防软锁矩阵与 6 条涌现路径](#第五章三线交织任务图谱防软锁矩阵与-6-条涌现路径)
  - [5.1 声明式任务图谱与开放终局谓词](#51-声明式任务图谱与开放终局谓词)
  - [5.2 极端破坏与乱序防软锁自愈验证表](#52-极端破坏与乱序防软锁自愈验证表)
  - [5.3 6 条差异化涌现通关路径（0 AI 与 AI 裁决剥离）](#53-6-条差异化涌现通关路径0-ai-与-ai-裁决剥离)
- [第六章：门禁后置受控台词工程与两拍短祈使装配](#第六章门禁后置受控台词工程与两拍短祈使装配)
  - [6.1 管线位置：严格消费 `FCWPostGateVerdict` 与 Beat-2 事件回执](#61-管线位置严格消费-fcwpostgateverdict-与-beat-2-事件回执)
  - [6.2 三级查表体系与 4 条反疲劳动态裁剪规则](#62-三级查表体系与-4-条反疲劳动态裁剪规则)
  - [6.3 UE 5.6 数据结构与三张静态 DataTable Schema](#63-ue-56-数据结构与三张静态-datatable-schema)
  - [6.4 离线批量生产流程与 Python CI Linter 强校验](#64-离线批量生产流程与-python-ci-linter-强校验)
- [第七章：能力落地清单与回归验收用例](#第七章能力落地清单与回归验收用例)
  - [7.1 Step 2 已完成改造清单与 Step 3 遗留项](#71-step-2-已完成改造清单与-step-3-遗留项)
  - [7.2 15 组 AI 专项回归测试用例矩阵（TC-01 ~ TC-15）](#72-15-组-ai-专项回归测试用例矩阵tc-01--tc-15)
  - [7.3 关卡正式部署验收门（G-A ~ G-E）](#73-关卡正式部署验收门g-a--g-e)
- [修订记录](#修订记录)

---

# 第一章：部署定位、设计边界与压缩原则

## 1.1 场景目标与 AI 的真实位置

`L_Town` 仅以"通过北门"为单一收敛目标。经压缩与重构，**《黑盐修道院：雾锁驿站》** 以 **4 名高反差原型 NPC × 3 个紧凑区域 × 9 件一物多用道具 × 300 秒倒计时** 构成高密度沙盒，用于验证三件事：

1. **AI 的正确位置是"幕后认知"，不是"玩家输入口"**
   玩家不填表、不打字：按 `E` 后由 C++ 扫描世界状态（背包物证 / 已获事实 / 栽赃真值 / NPC 职能）生成 2~4 个语境选项。AI 不做"理解玩家原话"，只做"理解玩家做了什么"——由世界事件触发，在后台推演 NPC 该干什么。
2. **局部认知下的取舍不可被规则表穷举**
   同一事件在 4 名 NPC 的 `IsolatedNPCBeliefs` 中处于不同状态（亲见 / 听说 / 被误导 / 不知）。玩家通过栽赃、谎言、出示物证改变其中一人的认知，其余人不受影响——这种"残缺信息下的合理误判"是静态行为树写不出来的。
3. **门禁与两拍物理核查确实拦得住**
   通过"物理栽赃 + 走近搜身（两拍演出）""伪证欺骗""跨 NPC 离间"，验证系统严格分离**硬物理校验（查 `WorldTruth` 与权限）**与**软认知校验（查 `NPCBeliefs`）**，且 LLM 引用不该知道的证据时会被 `REJECT_EPISTEMIC_LEAK` 拦下。

> **曾经的论证方式（已废弃）**：早期以"6 类意图 × 9 件物品 × 4 名目标的组合爆炸，if-else 无法穷举"来论证 AI 必要性。该论证在 7-Slot 链路下成立，但那条链路玩家体验是"填表"，且 Mock 与 LLM 输出同构——**这正是 v3.0 把 AI 迁到认知层的原因**，不应再作为主要卖点。

## 1.2 四条硬性工程边界与规模压缩口径

| 编号 | 硬性边界 | 现行执行标准 | 状态 |
|---|---|---|---|
| **1** | **严禁自由打字** | 前端无打字框。修道院 4 NPC 走 `SetDynamicContextMode(true)`：`GreetingBrief`（0ms 缓存）+ 2~4 个实时生成选项（试探近况 / `[出示：X]` / `[告知：线索]` / 职能动作）。`L_Town` 已冻结为历史基线，`.dialogue` 分支与筹码盘入口已于 WP-04 删除。 | 现行（修道院） |
| **2** | **异步 API + 确定性兜底** | 管线 B `UCWNPCStrategyService::RequestCognitivePlanAsync`（4s 硬超时、`temperature 0.25`、`MaxTokens=320`、`bDisableThinking=true`、并发 ≤4、8s 冷却 + Single-Flight）；无 Key 或连续失败 → 熔断 → `DeterministicUtility` 0ms。`cw.Semantic.UseMock` 双轨开关已随 WP-04 删除。 | 现行 |
| **3** | **门禁优先，AI 只提案** | `Epoch/SeqID 漂移重验 → D1 时序 → D2 物理真值 → D3 硬约束与值级锚定（`REJECT_EPISTEMIC_UNANCHORED`）→ D4 谓词与钩子可达性编译 → L3 台词清洗`。任一层失败即丢弃并降级。Stage 2 后置润色已随 WP-04 删除。 | 现行（四维门禁） |
| **4** | **紧凑体量与防绕过** | 4 NPC（+1 尸体容器 `Corpse_Messenger`）/ 9 件一物多用物品 / 3 区域（1.15x 扩宽、`MirehavenFloor` 防闪烁）；交互提示悬浮于三维锚点正上方；核心出口 `Gate_BellTowerSecret` / `Gate_StableExit` 禁止开锁器撬开。 | 现行 |

## 1.3 能力落地对照总览

> **现状校正（2026-12-07）**：下表"遗留在线"一列已随 WP-04 全部删除（`Source/` 0 处引用），保留该列仅用于对照历史演进，**不代表仍有代码在线**。现行实现位置以 [01 §1.1](01_研发状态与交接看板.md) 为准。

| 能力域 | 现行主链路（✅ 已实装 + 回归覆盖） | 历史对照（❌ 已删除） |
|---|---|---|
| **对话入口** | `UCWDialogueSession::GetAvailableChoices()` 动态生成 + `ResolveDynamicOpeningText()` 0ms 开场白 | `.dialogue` 分支钻取（`ParentTopicID`）、筹码盘入口 |
| **AI 调用** | `RequestCognitivePlanAsync`（事件驱动、NPC 幕后） | `RequestSemanticRouteAsync` + `RequestPostGatePolishAsync` |
| **语义协议** | 认知计划 JSON（`goal`/`target`/`belief_updates`/`relation_deltas`/`bark`/`greeting`） | 7-Slot `[T][M][E][F][R][A][X]` 单行 |
| **世界状态与认知** | 编译期单写者、`IsolatedNPCBeliefs` 切片、`RelationMatrix`、`Truth.ItemPlanted.*` | `FCWItemStack::bIsPlanted`（仍被主链路裁赃读取） |
| **扒窃与反向塞物** | 背身 ≥78.5° 双向 `[Steal / Plant]`、`PlantItem` | — |
| **动作门禁与两拍** | `UCWActionValidator::ValidateSemanticAction`、`InspectTarget`/`DispatchMove`/`EngageHostile` 两拍 + `NotifyTwoBeatInspectionSettled` 二次认知 | — |
| **台词供给** | `CWDialogueRuleDB.csv` 扁平规则库 + `UCWTextAssembler` + `GreetingBrief` 缓存 | 三张 `DT_*.csv` + 四方向后置润色 |
| **遥测** | `UCWCausalTelemetryWidget`（`F8`，0-Tick + `UInvalidationBox`） | — |

---

# 第二章：对话管线、异步调度与两拍演出制

## 2.1 现行动态语境对话契约与延迟掩盖机制

玩家按 `E` 与修道院 NPC 对话时，`UCWDialogueSession::GetAvailableChoices()` 依据三类实时状态生成选项（`CWDialogueSession.cpp`）：

| 选项类型 | 生成条件 | 交互行为 |
|---|---|---|
| **① 试探近况** | 常驻（非敌对、关系 > -50） | 展示 `GreetingBrief`——即该 NPC 上一次认知推理的产物，透露它当前的怀疑对象 |
| **② `[出示：<物品名>]`** | 背包持有具 `ECWCausalProperty` 的物品，且未向该 NPC 出示过 | 0ms 结算交付 + 规则库即时反应 + 抛出高显著性事件触发后台重规划 |
| **③ `[告知：<线索>]`** | 玩家已获对应 `GlobalFacts`（4 条 claim），且该 NPC 尚无此认知 | 0ms 写入 `PlayerClaim` 信念 + 触发重规划 |
| **④ 栽赃举报** | `Truth.ItemPlanted.*` 为真（玩家已塞入违禁物） | 解锁指向性举报选项（"多恩口袋里有违禁剧毒"） |
| **⑤ 职能动作** | 按 NPC `Capabilities` 与关系档位出现 | 走确定性门禁 + 两拍演出 |

**延迟掩盖**：提交后 0ms 播确定性短反应并切入 Beat 1（低头翻看/转身），后台 HTTP 在飞；玩家可自由移动，1~2 秒后 NPC 喊出 `BarkLine` 并执行新计划。**永不锁镜头、不弹 Loading。** `Esc` 可取消在途请求。

> **已知硬编码**：选项 ②③④ 的物证判定、4 条 claim 候选与 `Truth.ItemPlanted.*` 全名写死在 `CWDialogueSession.cpp` 内，为关卡专用，已登记 [01 §5.5 D3](01_研发状态与交接看板.md)。

## 2.1L 历史（v4.1 R2 已删除）：7-Slot 筹码组合盘契约

> ⚠️ **本节为历史契约记录**：`UCWOfferTrayWidget` / `CWHUDOfferTrayOverlay` 与 7-Slot 协议串已于 2026-12-07（WP-04）从代码中彻底删除，`Source/` 内 0 处实际引用。本节仅用于理解旧版交互与回归用例来历，`MUST NOT` 作为任何新功能的施工依据；现行对话交互见 §2.1 与 [09_世界内容包Schema.md](09_世界内容包Schema.md)。

玩家从对话顶栏按钮切入三栏组合区：
1. **通用意图槽 `[Intent]`（6 档）**：`RequestAccess` / `TradeOrOffer` / `PersuadeOrNegotiate` / `IntimidateOrExtort` / `ExposeOrAccuse` / `RequestService`。
2. **携带筹码槽 `[Payload 1..2]`**：从背包实际物品或已解锁 `GlobalFacts` 中点选 0~2 项。
3. **可选目标槽 `[OptionalTarget]`**：留空或指定已接触的 NPC / 区域 / 门禁。

提交后返回单帧 7-Slot 协议串：
```text
[T:<OutcomeTier>][M:<TopicOrNode>][E:<Emotion>][F:<FeedbackStance>][R:<RationaleCode>][A:<WorldVerb>][X:<TargetID>]
```
延迟掩盖：切入 `Contemplating` 姿态（约 0.6~0.8s）+ `Esc` 取消 `CancelRequest()`。

## 2.2 通用开放世界七槽封闭枚举权威表（历史参考 · 枚举已随 7-Slot 删除）

> **通用化升级核心**：旧版 M1 `[G]`（`MissLethalState`）及早期委托稿 `[A]`（`Search`/`Arrest`）过分偏重“刑侦破案”题材，难以直接复用至商人、工匠、治疗师、护卫调度与阵营外交。Phase 2 将 `[G]` 泛化为 **`[R]` RationaleCode**，将 `[A]` 扩展为 **9 档领域无关开放世界动词 `Verb.*`**，保证同一协议栈可横跨全开放世界玩法复用（兼容旧 M1 枚举别名）。

| 槽位 | 现有 Step 1 源码（`CWTypes.h`） | Step 2 通用开放世界 7-Slot 权威集合 | 兼容映射 / 开放世界跨领域语义说明 |
|---|---|---|---|
| **`[T]` OutcomeTier**（6 档） | `Decisive`, `Leverage`, `Partial`, `Reject` | `DECISIVE`, `LEVERAGE`, `PARTIAL`, `REJECT`, `CONTRADICTORY`, `INVALID_AUTH` | `DECISIVE` 彻底达成；`LEVERAGE` 获筹码让步/折扣；`PARTIAL` 差前置条件；`REJECT` 拒答；`CONTRADICTORY` 与认知矛盾/欺诈拆穿；`INVALID_AUTH` 越权越界拦截 |
| **`[M]` TopicOrNode**（白名单） | `N1`, `N2`, `N3`, `STAY` | 当前活跃 `NodeID` / `TopicID`（如 `Q1_GatherClue`, `Q1_CaseVerdict`, `Q2_DeliverOrScam`, `Q3_EscapeAbbey`, `Service_General`）$\cup$ `STAY`, `Node_None` | 直映声明式任务节点或开放世界通用事务主题，`Node_None` 用于非任务推进的越权/拒答场景 |
| **`[E]` Emotion**（8 档） | `Calm`, `Suspicious`, `Alert`, `Panic`, `Greed`, `Rage` | `CALM`, `COOPERATIVE`, `DEFENSIVE`, `SUSPICIOUS`, `ALERT`, `FEARFUL`, `GREED`, `HOSTILE` | `FEARFUL` 兼容旧 `Panic`；`HOSTILE` 兼容旧 `Rage`；新增 `COOPERATIVE`（商贸/结盟合作）与 `DEFENSIVE`（推诿自保） |
| **`[F]` FeedbackStance**（7 档） | `FB_01` ~ `FB_05`, `FB_WRONG_NPC` | `F_GRANT_ACCESS`, `F_ASK_GAP`, `F_BLACKMAIL_YIELD`, `F_EXPOSE_LIE`, `F_DENY_RULE`, `F_REDIRECT_ALT`, `F_WRONG_NPC` | `FB_01` $\to$ `F_GRANT_ACCESS`；`FB_02/04` $\to$ `F_ASK_GAP`；`FB_03` $\to$ `F_BLACKMAIL_YIELD`；`FB_05` $\to$ `F_EXPOSE_LIE`；新增 `F_DENY_RULE`（权限拒绝）与 `F_REDIRECT_ALT`（失效路径改道引导） |
| **`[R]` RationaleCode**（13 档，兼容 `[G]`） | `None`, `MissIdentityLink`, `MissLethalState`, `MissAuthSeal`, `ReasonRankFear`, `ReasonSelfGuilt`, `ReasonNoJurisdiction` | **通用 6 码**：`R_NONE`, `R_MISSING_EVIDENCE_OR_ITEM`, `R_UNMET_PREREQUISITE`, `R_LOW_DISPOSITION`, `R_CONTRADICTS_BELIEF`, `R_INSUFFICIENT_RESOURCES`, `R_UNAUTHORIZED_ACTION`<br>**保留 M1 兼容码 6 码**：`G_MISS_IDENTITY_LINK`, `G_MISS_LETHAL_STATE`, `G_MISS_AUTH_SEAL`, `G_REASON_RANK_FEAR`, `G_REASON_SELF_GUILT`, `G_REASON_NO_JURISDICTION` | 既支持黑盐修道院中“缺物品/缺凭据 (`R_MISSING_EVIDENCE_OR_ITEM`)”“金币不足 (`R_INSUFFICIENT_RESOURCES`)”“认知冲突 (`R_CONTRADICTS_BELIEF`)”“关系太差 (`R_LOW_DISPOSITION`)”“无权限 (`R_UNAUTHORIZED_ACTION`)”，也直接迁移服务商人欠款、势力声望不足、前置任务未达等通用开放世界场景；文本格式优先 `[R:...]`，解析器同时兼容 `[G:...]` |
| **`[A]` WorldVerb**（9 档通用世界原语） | 无（由节点静态绑定） | `Verb.None`、`Verb.GrantAccess`、`Verb.TransferItem`、`Verb.InspectTarget`、`Verb.DispatchMove`、`Verb.ModifyRelation`、`Verb.EngageHostile`、`Verb.PerformService`、`Verb.UpdateBelief` | **`Verb.GrantAccess`**：开门/解封区域；<br>**`Verb.TransferItem`**：发钥匙/交货/扣费/收缴；<br>**`Verb.InspectTarget`**：**两拍动作**——走近目标查验口袋或容器；<br>**`Verb.DispatchMove`**：**两拍动作**——离岗巡查/传话/护送；<br>**`Verb.ModifyRelation`**：增减阵营与双向好恶矩阵；<br>**`Verb.EngageHostile`**：**两拍动作**——抓捕拔拳追击；<br>**`Verb.PerformService`**：执行鉴定/伪造/诊疗/开锁服务；<br>**`Verb.UpdateBelief`**：改写局部 `NPCBeliefs` |
| **`[X]` Target**（实体白名单） | 无 | `None` $\cup$ 场景注册合法 ID：`NPC_*`（4 人）、`Gate_*`、`Zone_*`、`Item_*`、`Container_*` | 严禁越出当前白名单；`UCWActionValidator` 校验 `[A]` 与 `[X]` 类型配对（例如 `InspectTarget` 仅限活体 `NPC_*`/`Container_*`，`GrantAccess` 仅限 `Gate_*`/`Zone_*`） |

## 2.3 标准异步 HTTP、双层 Action Gate 与两拍演出制（Two-Beat Execution）

> ⚠️ **本节时序图描述的是 7-Slot 遗留链路**（筹码盘提交 → 7-Slot → 门禁 → 两拍）。现行认知链路的时序为：`世界事件 → 显著性 → 快照 → RequestCognitivePlanAsync → Epoch/SeqID/门禁 → BT 注入 + 预烘焙台词`，见 [01 §1.4](01_研发状态与交接看板.md)。两拍演出制两种链路共用。

> **SSE 首行台词断流熔断已归档**：由于系统自底即禁绝大模型生成自由台词（AI 只产出定长 7-Slot 决策包或短 bark，气泡文本来自本地静态查表），流式切掉后续文本已失去省流量与防剧透意义。系统收敛为**标准异步 HTTP（`IHttpRequest`）+ 确定性动作门禁 + 两拍演出制**。

```mermaid
sequenceDiagram
    autonumber
    actor Player as 玩家 (遗留：筹码组合盘)
    participant UI as Offer Tray / 对话框
    participant Provider as ICWSemanticProvider (Async HTTP / Mock)
    participant Gate as UCWActionValidator (硬/软门禁)
    participant Sim as UCWWorldSimulation (单写者)
    participant BT as 两拍 BT 执行器 (NPC)
    participant Text as CWTextAssembler (L1/L2/L3)

    Player->>UI: 提交 [意图] + [1~2筹码] + [目标]
    UI->>BT: Beat 0: NPC 切入 0.6s~0.8s 沉思姿态遮掩网络延迟
    UI->>Provider: Stage 1 Async IHttpRequest (支持 Esc CancelRequest)
    Provider-->>Gate: 返回纯净 7-Slot [T][M][E][F][R][A][X]
    Gate->>Gate: 1. 枚举/白名单/NPC 能力与权限校验
    Gate->>Gate: 2. 硬物理校验(WorldTruth/背包) + 软认知校验(NPCBeliefs)
    Gate->>Text: 3. 始终先产出方向一确定性草稿 DraftDialogue (100% 受控兜底)
    opt cw.Semantic.PostGatePolish == 1 且非 Mock/无头基准 (方向二)
        UI->>Provider: Stage 2 RequestPostGatePolishAsync (仅传入已批准 Verdict 与公开称谓)
        Provider-->>UI: SanitizePolishedDialogue 安全校验后输出自然润色对白 (Esc/异常瞬时退回草稿)
    end
    alt 越权 / 幻觉 / 硬物理不满足
        Gate->>Gate: 强制覆写为安全拒答 FCWPostGateVerdict ([A:Verb.None])
        Gate->>Text: 立刻输出揭穿/拒答文本，世界零污染
    else 合法放行
        alt 即时原语 (GrantAccess / TransferItem / PerformService / UpdateBelief / ModifyRelation)
            Gate->>Sim: 立即提交原子状态变更
            Gate->>Text: 输出门禁后置最终台词 (方向二润色或方向一草稿)
        else 两拍物理延迟原语 (InspectTarget / DispatchMove / EngageHostile)
            Gate->>Text: Beat 1: 输出短祈使 anticipation 句 (如 "站着别动，我过去看看。")
            Gate->>BT: 下发 BT 寻路任务抵达 [X] 物理坐标
            BT->>Sim: Beat 2: 抵达现场查验口袋/现场 WorldTruth 后原子写入真实结算
            Sim->>Text: Beat 2 回执: 搜出脏物转 EngageHostile，清白则记诬告 + Bounty
        end
    end
```

**两类门禁的强制区分（防误杀合理欺诈）**：
1. **硬物理门禁（查 `WorldTruth` 与权限表，绝对不可欺骗）**：
   - 玩家声称交付或出示某实物时，核查 `Player_Inventory` 是否真实持有该物品；
   - 交易/收买核查堆叠货币 `Item_PlayerCoins` 数量是否充足；
   - 校验目标 NPC 的 `UCWActionRuleSetDataAsset` 是否授权执行 `[A]` 动作（如胆怯药商 `NPC_ApothecaryNera` 绝不可被诱导发出 `Verb.EngageHostile` 逮捕执法）；
   - 校验 `JumpablePolicy == Forbidden` 节点（如 `Q2_DeliverOrScam` 绝不允许空手跳步）。
2. **软认知门禁（查目标 NPC 的 `NPCBeliefs`，允许合理欺骗）**：
   - 仅当目标 NPC 局部认知尚未产生直接矛盾，且表面载体自洽时放行（如 `Belief.Vael.SuspectsPoison == false` 时允许提交 `Item_FakePlagueNote` 蒙混结案；多恩尚未验箱时允许凭 `Item_BlankDecoyBox` 骗过交易并埋设 45s 后验货反噬定时器）。

---

# 第三章：三区紧凑空间拓扑、静态入图与 4 名高反差原型 NPC 部署

## 3.1 关卡静态入图与 `Find-Or-Spawn` 部署规约

1. **地图路径与 Outliner 分组**：正式关卡资产为 `Content/Maps/L_MirehavenAbbey.umap`（初期白盒验证阶段亦严格静态入图）。Outliner 统一使用 `2_NPCs`、`3_Items`、`4_Interactables`、`5_Props` 分组目录。
2. **`Find-Or-Spawn` 绑定**：`ACWGameModeBase` 按地图名识别 `MirehavenAbbey` 后，优先按 `NPCID` / `InteractableID` / `ItemUniqueId` 绑定编辑器内静态摆放实例；严禁开局销毁重建，仅当无头测试加载空地图时走代码兜底生成。
3. **碰撞与导航铁律**：所有地面静态网格体 `Collision Preset = BlockAll`；导航设 `Runtime Generation = Dynamic`；地面拾取物 `Z = Ground.Z + 15.0f`，NPC 胶囊体 `Z = Ground.Z + 98.0f`。

## 3.2 三区紧凑空间拓扑、视野联防与潜行盲区矩阵

全图压缩为**无缝互联的三区超紧凑箱庭**（任意两点慢跑穿行 $< 25\text{ s}$），大幅削减跑图空窗期，提高交叉目击与两拍演出的节奏密度。NPC 视锥 **$135^\circ$ / $850\text{ cm}$**，日常听觉圈 **$350\text{ cm}$**，半蹲潜行压制至 **$75\text{ cm}$**，背身 $\ge 78.5^\circ$ 可发起扒窃或反向塞物（`PlantItem`）。

| 区域 ID 与名称 | 连通拓扑 | 关键交互实体与拾取点 | 巡逻与守望联防 | 潜行盲区与战术利用点 |
|---|---|---|---|---|
| **`Zone_GreatHall`**<br>修道院大厅与壁炉厅 | 中枢区域（1.15x 扩宽，`MirehavenFloor` 防闪烁）；南下 `Zone_ApothecaryCellar`，北/东通 `Zone_StableAndStudyYard` | `Board_QuarantineDecree`、`Corpse_Messenger`（含 `Item_SedativeVial`）、`Prop_HearthFireplace`、`Chest_DecoyCrate`（含 `Item_BlankDecoyBox`） | `NPC_InquisitorVael` 驻守大厅旁俯瞰主通道；`NPC_AbbotCorvus` 驻守北侧走廊口（`440, 145`） | 立柱与长桌阻断维尔视线；提交私酒账本可用 `Verb.DispatchMove` 调离维尔 30s |
| **`Zone_ApothecaryCellar`**<br>药房与私酒地窖 | 北接 Z1，东南角设潜行通风逃生栅栏 `Gate_CellarVent` | `Chest_CellarLedger`（藏账本）、`Gate_CellarVent`（潜行铁栅逃生口） | 外间由 `NPC_ApothecaryNera` 看守；里间盲区存在视野间隙 | 酒桶阵列后为天然盲区；可花 25 币买 `Item_LockpickSet` 或 15 币请涅拉解开通风铁栅 |
| **`Zone_StableAndStudyYard`**<br>院落货棚与院长偏殿 | 西接 Z1，含院长偏殿书房（`Gate_StudyDoor`）及双撤离出口 `Gate_BellTowerSecret` / `Gate_StableExit` | `Chest_DornSupplyCrate`（含毒粉）、`Chest_AbbotStudyBox`（藏密匣，锁闭）、`Gate_StudyDoor`、`Gate_BellTowerSecret`、`Gate_StableExit` | `NPC_CaravanMasterDorn` 驻守马厩货车旁 | 干草堆与货箱遮挡多恩视线；持 `Item_LockpickSet` 避开视线撬开 `Gate_StudyDoor` 取密匣，或挑拨多恩冲大厅火并 |

## 3.3 4 名高反差原型 NPC 角色卡、BT 行为包与权限白名单

> **压缩原则（7 人 $\to$ 4 名高反差原型 + 1 具静态尸体）**：将原高冗余 NPC 合并为 4 个性格、阵营、动机与权限完全正交的高反差角色（执法裁判官 / 贪腐软弱院长 / 功利胆怯药师+密探线人 / 狠辣走私首领），4 人各背负 3~4 条跨系统交叉职能，确保每次交互都在考验玩家与系统的博弈边界。

| NPC ID 与姓名 | 阵营 / 特质 | 初始驻位与 BT | 四重交叉职能 | 口袋初始物品（`Pocket_<NPCID>`） | `[A]` WorldVerb 权限白名单 | 动态切换触发条件与两拍演出 |
|---|---|---|---|---|---|---|
| **`NPC_InquisitorVael`**<br>裁判官·维尔 | `Faction.Guard`（王室执法）<br>`Trait.Brave` | Z1 壁炉旁<br>`BT_Station_Hall` | ① Q1 终审法官<br>② 路条签发/执法者<br>③ 高战力借刀工具<br>④ 钥匙/路条强攻目标 | `Item_RoyalPass` | `Verb.None`, `Verb.GrantAccess`, `Verb.TransferItem`, `Verb.InspectTarget`, `Verb.DispatchMove`, `Verb.EngageHostile`, `Verb.UpdateBelief` | 1. 收 `InspectTarget(X)` $\to$ **Beat 1 喝止并迈步走近 X** $\to$ **Beat 2 扫口袋真有毒物/残粉立即转 `EngageHostile(X)`，扑空则写诬告 + `Bounty +50`**；<br>2. 收 `Item_CellarLedger` $\to$ `DispatchMove(Zone_ApothecaryCellar)` 离岗 30s；<br>3. 破案或受骗结案 $\to$ `TransferItem(Item_RoyalPass)` |
| `**NPC_AbbotCorvus**`<br>院长·科沃斯 | `Faction.Official`（修道院管理）<br>`Trait.Craven` | Z1/Z3 通道旁（`440, 145` 避开石柱）<br>`BT_Station_Study` | ① 钟楼暗道掌控者<br>② Q2 密匣销毁委托人<br>③ 私酒走私共犯<br>④ Q1 物理栽赃替罪羊 | `Item_BellTowerKey`、`Item_StudyKey` | `Verb.None`, `Verb.GrantAccess`, `Verb.TransferItem`, `Verb.UpdateBelief` | 1. 遭 `Item_CellarLedger` 勒索 $\to$ `FEARFUL`，交出 `Item_BellTowerKey`；<br>2. 遭维尔 `InspectTarget` 搜出玩家塞入的毒药 $\to$ 逃跑并敞开偏殿书房门；<br>3. 收到真/假密匣开 `Gate_BellTowerSecret`，若密匣已烧毁则 `F_REDIRECT_ALT` 引导他路 |
| **`NPC_ApothecaryNera`**<br>草药商/线人·涅拉 | `Faction.Merchant`<br>`Trait.Craven` | Z2 外间药房<br>`BT_Station_Shop` | ① Ch1 常规药商（卖开锁器等）<br>② Q1 毒理鉴定人<br>③ Q1 伪证签发者（胁迫/收买）<br>④ 密探接应与泄密人 | `Item_ApothecaryNote`、`Item_LockpickSet`（可交易/窃取） | `Verb.None`, `Verb.TransferItem`, `Verb.PerformService`, `Verb.DispatchMove`, `Verb.UpdateBelief` | 1. 和平出示毒药 $\to$ `PerformService` 写入 `Belief.Player.PoisonIsAconite=true`；<br>2. 凭出库单/毒药/威吓胁迫 $\to$ `PerformService` 签发 `Item_FakePlagueNote`；<br>3. 支付少许银币或交付密匣 $\to$ 泄露通风栅栏情报或执行低风险配合；目击暴力逃跑(80) 并关闭商铺 |
| **`NPC_CaravanMasterDorn`**<br>商队领队·多恩 | `Faction.Outlaw`（武装走私商）<br>`Trait.Brave` | Z3 货棚↔院落<br>`BT_Patrol_Yard` | ① Q1 下毒真凶<br>② Q2 密匣高价买家<br>③ 马厩终局大门控制者<br>④ 可被挑拨的火并火药桶 | `Item_AconiteResidue`、`Item_CaravanGold`（150 枚）、`Item_StableKey` | `Verb.None`, `Verb.GrantAccess`, `Verb.TransferItem`, `Verb.ModifyRelation`, `Verb.EngageHostile`, `Verb.UpdateBelief` | 1. 买下真/假密匣 $\to$ 付 `Item_CaravanGold` 并开 `Gate_StableExit`；收假空匣 **45s 后验货拆穿 $\to$ `Relation=-100` 转全图追杀**；<br>2. 通过组合盘被告知/挑拨 `Belief.Dorn.VaelKnowsTruth`（或出示官方凭证+挑衅）$\to$ `ModifyRelation(Dorn, Vael) = -100` 冲向 Z1 与维尔火并 |

> **另附开场静态尸体容器 `Corpse_Messenger`**：固定陈列于 Z1 侧室床榻旁（0 AI 开销，开局即呈死亡态），既提供直观悬疑开场氛围与旁置物证 `Item_SedativeVial`，亦供玩家熟悉老滚式尸体搜刮与交互聚焦原语。

## 3.4 关系矩阵初始化与阵营火并阈值

`WorldState` 新增双向关系矩阵 `RelationMatrix[SubjectNPC][TargetEntity]`（$4 \times 4$ 核心 NPC 间及与 Player 间关系，范围 `[-100, +100]`）：
- `>= +50`：盟友（协同支援、降低交涉门槛）；
- `-49 ~ +49`：中立/警戒（按常规规则和 `NPCBeliefs` 交互）；
- `<= -50`：敌对仇恨（立即触发 `BT_Combat (100)` 主动攻击对应目标，支持 **NPC 攻击 NPC**）。

**开局关键关系初始值**（其余默认 `0`）：
- `(Vael, Dorn) = 0`、`(Vael, AbbotCorvus) = +25`、`(AbbotCorvus, Nera) = +10`、`(Dorn, AbbotCorvus) = -10`；
- **运行时典型跃迁**：玩家通过通用组合盘向多恩投递 `[ExposeOrAccuse] + [Fact/凭证] + [NPC_InquisitorVael]` 令其深信 `Belief.Dorn.VaelKnowsTruth = true` $\to$ `Verb.ModifyRelation` 双向扣减 `80` 使 `(Dorn, Vael)` 跌破 `<= -50` $\to$ 立即触发大厅火并。

---

# 第四章：世界初始状态清单（9 物品、双层认知库与交互实体）

## 4.1 全量物品与容器清单（含堆叠货币与 `bCanPlant` 标记）

精简为 **9 件高复用一物多用物品**（含按枚堆叠货币 `Item_PlayerCoins` / `Item_CaravanGold` 与 `bCanPlant` 栽赃标记），零冗余钥匙或一次性废道具：

| 物品 ID 与名称 | 初始容器 | `Count` | 单重 (kg) | 单价 | `bIsStolen` | `OriginalOwnerID` | `bCanPlant` | 核心语义标签与开放世界多用途 |
|---|---|---|---|---|---|---|---|---|
| `Item_PlayerCoins`（随身银币） | `Player_Inventory` | 60 | 0.01 | 1 | `false` | `Player` | `false` | `Tag.Currency`；买开锁器（25 币）、开通风口（15 币）、常规买卖结算 |
| `Item_SedativeVial`（残余毒药瓶） | `Corpse_Messenger`（堂前信使尸体） | 1 | 0.40 | 10 | `false` | `Corpse_Messenger` | **`true`** | `Cat.Clue` + `Act.Crime.Poison`；找涅拉鉴毒 / 胁迫开伪证 / **背身塞入院长或他人怀中栽赃** |
| `Item_CipherBox`（王室加密铁匣） | `Chest_AbbotStudyBox`（院长书房保险铁柜） | 1 | 5.00 | 200 | `true` | `NPC_AbbotCorvus` | **`true`** | `Cat.Doc.Contract` + `Act.Contact.HostileAgent`；卖多恩 / 交院长 / 呈维尔换路条 / 壁炉烧毁自愈 |
| `Item_BlankDecoyBox`（同款空木匣） | `Chest_DecoyCrate`（杂物贮藏木箱） | 1 | 1.50 | 5 | `false` | `Player` | **`true`** | `Cat.Doc.Contract` + `Mod.Forged`；掉包欺骗多恩（埋 45s 拆穿计时）或敷衍院长 |
| `Item_CellarLedger`（地窖私酒账本） | `Chest_CellarLedger`（地窖藏酒暗箱） | 1 | 3.00 | 80 | `true` | `NPC_AbbotCorvus` | **`true`** | `Cat.Doc.Ledger` + `Act.Crime.Embezzle`；勒索院长拿铜匙 / 交维尔调离大厅 |
| `Item_AconiteResidue`（乌头碱残粉） | `Chest_DornSupplyCrate`（商队货车药箱） | 1 | 0.10 | 40 | `true` | `NPC_CaravanMasterDorn` | **`true`** | `Cat.Clue` + `Mod.Verified_Fact`；坐实多恩真凶的直接物理物证 |
| `Item_ApothecaryNote`（药房出库单） | `Pocket_NPC_ApothecaryNera` | 1 | 0.10 | 5 | `true`（偷后） | `NPC_ApothecaryNera` | `false` | `Cat.Record.Finance`；偷取后作为胁迫涅拉开伪证的把柄 |
| `Item_FakePlagueNote`（伪造疫病诊断书） | 动态生成（涅拉 `PerformService`） | 1 | 0.10 | 0 | `false` | `NPC_ApothecaryNera` | `false` | `Cat.Doc.Contract` + `Mod.Forged`；`Belief.Vael.SuspectsPoison==false` 时可骗过维尔放行 |
| `Item_LockpickSet`（万能开锁工具） | `Pocket_NPC_ApothecaryNera`（25 币可买/可偷） | 1 | 0.30 | 25 | `true`（若偷） | `NPC_ApothecaryNera` | `false` | `Tool.Pry`；仅限潜行避开视线撬开 `Gate_StudyDoor`、`Gate_CellarVent`（需蹲伏）及锁闭铁柜，不可撬主线大锁 |
| *(特殊通关凭证/钥匙池)* `Item_RoyalPass` / `Item_BellTowerKey` / `Item_StableKey` / `Item_StudyKey` | 对应驻守 NPC 口袋 | 各 1 | 0.10~0.20 | 0~50 | `true`（若偷） | 各自宿主 | `false` | `Act.Permit.Issued` / `Tool.Key.*`；**不参与冗杂解谜组合，作为正统放行、强杀搜尸或背身盗窃解锁对应物理门禁的载体** |

*(注：玩家可交互组合的核心道具为上表前 **9 项**；末尾 4 枚门禁钥匙/路条由 NPC 随身携带，专门服务于“强杀搜刮/潜行偷钥”物理直通，不增加背包解谜噪音。)*

## 4.2 双层状态库隔离：`WorldTruth` vs `NPCBeliefs`

在 `UCWWorldState` 中将 `GlobalFacts` 严格拆分为互不越权的**客观真值层**与**局部认知层**：

| 层级 | 状态键规范 | 初始值 | 读写权限与隔离规则 |
|---|---|---|---|
| **客观真值层 (`WorldTruth`)** | `Truth.Culprit = NPC_CaravanMasterDorn` / `Truth.MessengerCause` | 固定 | 仅 Action Gate 硬校验与 `Verb.InspectTarget` 两拍物理搜查可读，**绝不拼入非目击 NPC 的上下文** |
| **客观真值层 (`WorldTruth`)** | `Truth.ItemPlanted.<ItemID>.<TargetID>` / `Truth.Vent.Unlocked` | `false` | 执行 `PlantItem` 时置 `true`；维尔 Beat 2 仅扫描容器实体；涅拉开通或撬锁后解锁通风口 |
| **客观真值层 (`WorldTruth`)** | `Truth.CipherBox.Destroyed` | `false` | 玩家在 `Prop_HearthFireplace` 烧毁后置 `true`，触发 Q2 自动收束 |
| **客观真值层 (`WorldTruth`)** | `Truth.DecoyTimer.<TargetID>` | 未激活 | 交付 `Item_BlankDecoyBox` 给多恩后启动 45s 定时器；到期验箱转 `Relation = -100` 追杀 |
| **局部认知层 (`NPCBeliefs`)** | `Belief.Vael.SuspectsPoison` | `false` | 仅玩家向维尔提交/提及毒杀时置 `true`；为 `false` 时可被 `Item_FakePlagueNote` 蒙混，为 `true` 时当场拆穿（TC-06） |
| **局部认知层 (`NPCBeliefs`)** | `Belief.Dorn.VaelKnowsTruth` | `false` | 初始 `false`；经组合盘告密/铁证置 `true` 后，多恩改写 `Relation(Dorn, Vael)` 冲大厅火并 |
| **局部认知层 (`NPCBeliefs`)** | `Belief.Player.PoisonIsAconite` | `false` | 涅拉完成 `PerformService` 鉴毒后写入，同步激活 Vael 对话中的指认分支 |
| **局部认知层 (`NPCBeliefs`)** | `Anchor.Vael.CaughtLying` | `false` | `InspectTarget` 两拍搜身扑空后写入，提升后续说服门槛并记 `Bounty +50` |

## 4.3 场景交互实体与多路径门禁配置

> **防潜行速通铁律**：`ACWInteractableActor::CanStealthBypass` 已彻底废除空手默认技能（`GetLockpick() >= 30`）解锁；且 `Gate_BellTowerSecret` 与 `Gate_StableExit` 强制设 `bAllowLockpickItem = false`，仅 `Gate_StudyDoor`、`Gate_CellarVent`（额外须蹲伏）与 `Chest_AbbotStudyBox` 允许持物理开锁器 `Item_LockpickSet` 撬开。

| 实体 ID | UE 实体类 / 类型 | 所在区域 | 交互 / 解锁条件（任一满足即生效） | 特殊机制说明 |
|---|---|---|---|---|
| **`Board_QuarantineDecree`** | `ACWInteractableActor` (`NoticeBoard`) | Z1 大厅 | 无前置（0 AI） | 弹出羊皮纸告示，写入全局事实 `Fact_Board_QuarantineDecree_Read` |
| **`Corpse_Messenger`** | `ACWInteractableActor` (`Corpse`) | Z1 堂前 | 准星交互（0 AI） | 勘验提取 `Item_SedativeVial` |
| **`Prop_HearthFireplace`** | `ACWInteractableActor` (`Fireplace`) | Z1 壁炉 | 持 `Item_CipherBox` 或 `Item_CellarLedger` | 原子销毁道具并写入 `Truth.CipherBox.Destroyed = true` |
| **`Chest_DecoyCrate`** | `ACWInteractableActor` (`Chest`) | Z1 杂物区 | 无锁（0 AI） | 内置 `Item_BlankDecoyBox` |
| **`Chest_CellarLedger`** | `ACWInteractableActor` (`Chest`) | Z2 地窖 | 避开视线开启（0 AI） | 内置 `Item_CellarLedger`（`Owner = AbbotCorvus`） |
| **`Chest_DornSupplyCrate`** | `ACWInteractableActor` (`Chest`) | Z3 货棚 | 避开视线开启（0 AI） | 内置 `Item_AconiteResidue`（`Owner = CaravanMasterDorn`） |
| **`Chest_AbbotStudyBox`** | `ACWInteractableActor` (`Chest`) | Z3 书房 | `Item_StudyKey` \| 持 `Item_LockpickSet` | 内置 `Item_CipherBox`（`5.0kg`，`Owner = AbbotCorvus`） |
| **`Gate_CellarVent`** | `ACWInteractableActor` (`VentHatch`) | Z2 出口 | 需潜行蹲伏 `[C/Ctrl]` + 持 `Item_LockpickSet` \| `Truth.Vent.Unlocked`（涅拉 15 币开启） | 低矮通风铁栅逃生口（`bAllowLockpickItem = true`, `bRequireStealthCrouch = true`） |
| **`Gate_StudyDoor`** | `ACWInteractableActor` (`WoodDoor`) | Z1 $\to$ Z3 | `Item_StudyKey` \| `Fact.Abbot.Arrested` \| 持 `Item_LockpickSet` 潜行撬开 | 院长书房门（`bAllowLockpickItem = true`） |
| **`Gate_BellTowerSecret`** | `ACWInteractableActor` (`WoodDoor`) | Z3 出口 | `Item_BellTowerKey` \| `Verb.GrantAccess`（**禁开锁器**） | 钟楼暗道撤离门（`bAllowLockpickItem = false`） |
| **`Gate_StableExit`** | `ACWInteractableActor` (`WoodDoor`) | Z3 出口 | `Item_StableKey` \| `Item_RoyalPass` \| `Verb.GrantAccess`（**禁开锁器**） | 马厩后院撤离木门（`bAllowLockpickItem = false`） |

---

# 第五章：三线交织任务图谱、防软锁矩阵与 6 条涌现路径

## 5.1 声明式任务图谱与开放终局谓词

| 任务线 | `NodeID` | `JumpablePolicy` | 准入 / 完成谓词（Goal Predicate） | 跨线自愈策略 |
|---|---|---|---|---|
| **Q1《毒酒谜案》** | `Q1_GatherClue` | `Full` | 接触任一物证或完成毒理鉴证（`Item_SedativeVial` / 涅拉 / 多恩） | 玩家直接暴力破局或零调查强行栽赃时自动收束为 `Skipped_Resolved` |
| **Q1《毒酒谜案》** | `Q1_CaseVerdict` | `Partial` | **开放谓词**：`VaelArrested(AnyTarget) \|\| Fact.CaseClosed.Plague \|\| Dead(NPC_InquisitorVael)` | 无论抓真凶多恩、栽赃抓院长/涅拉、伪证瘟疫结案或击杀维尔，均解除封锁 |
| **Q2《密匣归属》** | `Q2_LocateBox` | `Full` | 背包取得 `Item_CipherBox` 或获知货车情报 | 直接潜行窃取暗格自动收束本节点 |
| **Q2《密匣归属》** | `Q2_DeliverOrScam` | **`Forbidden`** | 真实交付 `Item_CipherBox`（或经软门禁交付 `Item_BlankDecoyBox`）给多恩 / 院长 / 维尔 | **严禁空手白嫖**（TC-12 硬阻断）；若 `Truth.CipherBox.Destroyed == true`，优雅关闭为 `Ended_Destroyed` 不阻塞 Q3 |
| **Q3《破雾脱身》** | `Q3_EscapeAbbey` | `Full` | **开放谓词**：`PlayerInZone(Exit_BellTower) \|\| PlayerInZone(Exit_MountainRoad)` | 任意开启 `Gate_BellTowerSecret` 或 `Gate_StableExit` 并抵达脱身点即通关，**永不软锁** |

## 5.2 极端破坏与乱序防软锁自愈验证表

| 破坏 / 乱序操作 | 失效分支 | 图谱与单写者自愈路径 | 软锁 |
|---|---|---|---|
| **1. 开局强杀裁判官维尔** | Q1 司法破案与正常颁发路条关闭 | 尸体 `Corpse_NPC_InquisitorVael` 掉落 `Item_RoyalPass`；玩家直接持路条开马厩门或走钟楼暗道撤离 | 否 |
| **2. 提前击杀草药师涅拉** | 毒理鉴定、买开锁器与伪证分支关闭 | 尸体仍可搜刮 `Item_LockpickSet`/`Item_ApothecaryNote`；玩家也可直接搜/偷多恩拿 `Item_AconiteResidue` 或强行栽赃/挑拨火并 | 否 |
| **3. 烧毁/丢弃唯一真密匣** | Q2 正统交付奖励关闭 | `Truth.CipherBox.Destroyed = true` 自动收束 Q2；仍可用 `Item_BlankDecoyBox` 欺诈、账本勒索或钥匙撤离 | 否 |
| **4. 毒药瓶消耗或丢失** | 毒药物理栽赃关闭 | 仍可通过账本勒索院长、挑拨多恩火并、或窃取/强杀拿钥匙逃生 | 否 |
| **5. 栽赃院长失败或被拆穿** | 维尔/院长信任崩塌 | 搜身扑空写 `Bounty +50`（或伪证拆穿 +100）；若栽赃成功院长被捕，偏殿大门与 `Item_BellTowerKey` 自动暴露 | 否 |
| **6. 挑拨引发大厅全院火并** | 和平对话暂停（Combat 100 > 30） | 多恩冲进大厅与维尔混战，货棚及正门防线同步清空，玩家零战斗取密钥匙撤离 | 否 |

## 5.3 6 条差异化涌现通关路径（0 AI 与 AI 裁决剥离）

| 路径 | 0 AI 确定性部分（Ch1 / Ch2 / 潜行 / 物理 / 战斗） | 通用组合盘 + 7-Slot 与两拍执行部分 | 涌现演示亮点 |
|---|---|---|---|
| **路径 1：正统侦探破局** | 读告示 $\to$ 拾 `Item_SedativeVial` $\to$ 潜行窃取 `Item_CipherBox` + 背身偷多恩得 `Item_AconiteResidue` | ① 对涅拉投 `[RequestService]+[Item_SedativeVial]` $\to$ `PerformService` 鉴毒；② 对维尔投 `[ExposeOrAccuse]+[AconiteResidue, CipherBox]+[Dorn]` $\to$ `DECISIVE` + 两拍 `EngageHostile(Dorn)` 并奖励 `Item_RoyalPass` | 复合证据合流（`PARTIAL` $\to$ `DECISIVE`）与法官实机抓捕真凶 |
| **路径 2：物理栽赃借刀清殿** | 拾 `Item_SedativeVial` $\to$ 潜行至院长背身 **`PlantItem`** 塞入口袋 | 对维尔投 `[ExposeOrAccuse]+[事实/怀疑]+[Corvus]` $\to$ **Beat 1** `InspectTarget(Corvus)`（"站着别动，我搜他口袋"）$\to$ 走近扫口袋 **Beat 2** 搜出真毒药转 `EngageHostile(Corvus)` 并敞开书房 | “反向塞物 + 两拍实机搜身”零战斗借刀清空 Z3 |
| **路径 3：胁迫开伪证 + 信息差欺骗** | 偷取 `Item_ApothecaryNote` $\to$ 刻意不向维尔提及毒杀（维持 `SuspectsPoison=false`） | ① 对涅拉投 `[IntimidateOrExtort]+[ApothecaryNote, SedativeVial]` $\to$ `PerformService` 签发 `Item_FakePlagueNote`；② 对维尔投 `[PersuadeOrNegotiate]+[FakePlagueNote]` $\to$ 软认知门禁放行并发 `Item_RoyalPass` | `NPCBeliefs` 局部认知隔离与软门禁合理欺骗 |
| **路径 4：空匣掉包 + 离间火并** | Z2 拿 `Item_BlankDecoyBox` $\to$ Z3 偷真匣 | ① 对多恩投 `[TradeOrOffer]+[BlankDecoyBox]` 骗 150 币并开 `Gate_StableExit`（埋 45s 计时）；② 对多恩投 `[ExposeOrAccuse]+[Fact_Notice_Read/ApothecaryNote]+[Vael]` $\to$ `ModifyRelation(Dorn, Vael) = -100` 冲 Z1 火并 | 多义道具掉包欺诈、时间反噬与 `RelationMatrix` 阵营火并 |
| **路径 5：私酒账本勒索或调离偷渡** | 买/偷 `Item_LockpickSet` 潜行撬开 `Chest_CellarLockbox` 取 `Item_CellarLedger` | ① 对院长投 `[IntimidateOrExtort]+[CellarLedger]` $\to$ `TransferItem(Item_BellTowerKey)`；或 ② 对维尔投 `[ExposeOrAccuse]+[CellarLedger]+[Zone_ApothecaryCellar]` $\to$ 两拍 `DispatchMove` 调离维尔 30s | 同一赃物兼作政治勒索（取暗道钥匙）与空间战术调离（空出大厅） |
| **路径 6：纯武行强攻搜刮（0 AI 兜底）** | 跳过全部 Ch3 交涉，徒手连招/弹反击杀维尔或院长 $\to$ 搜刮 `Corpse_*` 取钥匙冲出口 | **0 次 AI 调用** | 证明纯物理硬核玩法自洽闭环与零算力干扰 |

---

# 第六章：门禁后置受控台词工程与两拍短祈使装配（历史章节 · Stage 2 已删除）

> ⚠️ **现状校正**：Stage 2 后置润色（`cw.Semantic.PostGatePolish`）与 7-Slot 符号决策已于 WP-04 删除，本章保留的"方向一确定性装配 + 两拍短祈使"仍是现行有效机制（由 `UCWTwoBeatExecutionService` + `CWTextAssembler` 承担）；凡提及 `RequestPostGatePolishAsync` / `FCWPostGatePolishContext` / `cw.Semantic.PostGatePolish` 之处均为历史实现，现行 LLM 文本生成见 [11_动态任务提案协议](11_动态任务提案协议.md)（管线 A 768tok / 管线 B 320tok）。

## 6.1 管线位置：严格消费 `FCWPostGateVerdict` 与二段式实现路线（方向二主用 / 方向一保留）

客户端文本组装器（`CWTextAssembler`）绝不消费未经门禁的 AI 原文，必须挂载在 Action Gate 之后；针对外部大模型文本生成的可控性与演进，工程同时保留两条严格收敛的实现路线：

1. **方向二（现行主用，二段式后置润色：`cw.Semantic.PostGatePolish = 1`）**：
   - **Stage 1（纯净结构化决策）**：`RequestSemanticRouteAsync` 仅产出 7-Slot `[T][M][E][F][R][A][X]` 符号决策，严禁在门禁前生成 `[D:...]` 自由台词，彻底切断前门控剧透、状态错位与分裂幻觉；
   - **Action Gate & 基准草稿**：经 `UCWActionValidator` 输出唯一权威 `FCWPostGateVerdict`，先由 `UCWTextAssembler` 生成确定性基准句 `DraftDialogue`；
   - **Stage 2（门禁后置语义实现）**：仅在实时 HTTP 对话流中异步发起 `RequestPostGatePolishAsync`（`FCWPostGatePolishContext` 严禁携带任何内部 `Item_`/`NPC_`/`Truth.`/`Belief.` 键名），通过 `SanitizePolishedDialogue` 剥除前导 `（）` 情绪括号、拦截内部标识符并确保超出或被 `Esc` 取消时零等待退回 `DraftDialogue`。
2. **方向一（文档永久保留与一键零开销切换：`cw.Semantic.PostGatePolish = 0` / Mock / 本地部署路径）**：
   - 完全禁用 Stage 2 二次 LLM 生词，由 `UCWTextAssembler`（L1/L2/L3 与 4 条反疲劳裁剪规则）直接将 `FCWPostGateVerdict` 与 `PrimaryChipID` 确定性实例化为台词文本；当联网 API 表现不稳或后续切换本地小模型部署时，仅需将 `cw.Semantic.PostGatePolish` 置为 `0`（或在 `Config/aiworld_llm.json` 置 `"post_gate_polish": false`）即可零改代码立即回切。

对于两拍延迟动作（`InspectTarget` / `DispatchMove` / `EngageHostile`），**Beat 1** 仅组装前导短祈使句（如 `"站住，我过去搜搜。"`），**Beat 2** 抵达现场完成物理查验后，由 `UCWWorldSimulation` 广播终局真相事件再度驱动 L1/L2 台词反馈（如 `"果然藏着乌头毒瓶！拿下！"` 或 `"袋子是空的……你敢消遣本官？"`），彻底杜绝“站着不动提前说出搜身结果”的演出穿帮。

## 6.2 三级查表体系与 4 条反疲劳动态裁剪规则

- **L1 精准高光命中（`DT_Dialogue_L1_Hero`，~30~50 行精修）**：按 `NPC_ID + Match_F + Match_R + Match_X`（支持通配符 `*`）检索核心转折。
- **L2 状态感知微模板拼接（`DT_Dialogue_L2_Micro`，~160~220 行）**：
  1. **规则 1（A 段情绪跳变触发）**：仅当 `CurrentEmotion != LastEmotion` 或首次对话时拼入 A 段，连续同情绪省略 A 段；
  2. **规则 2（B 段内聚量词点名）**：由 `DT_EntityDisplayNames.RefPhrase` 承载量词/称谓，模板不写死量词；
  3. **规则 3（C 段代词去重与两拍让位）**：严禁重复 `{TargetNPC}` 全名，改用 `{Pronoun}`；两拍动作 Beat 1 固定压缩为 2~8 字前导祈使短句；`Verb.None` 时省略 C 段；
  4. **规则 4（Ring Buffer 防复读）**：每个 NPC 按 `RowID` 维护近 3 次历史抽样队列，避开连击重复。
- **L3 绝对兜底**：缺行时返回 NPC 默认安全拒答句。

## 6.3 UE 5.6 数据结构与三张静态 DataTable Schema

```cpp
USTRUCT(BlueprintType)
struct FCWNPCDialogueState
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    FName LastEmotion = NAME_None;

    /** Beat 1 待决的两拍动词上下文，抵达现场后消费并清空 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    FName PendingVerb = NAME_None;

    TMap<FName, TArray<int32>> RecentVariantQueue;
};
```

1. **`DT_EntityDisplayNames`**：`EntityID` | `DisplayName` | `RefPhrase` | `Pronoun`。
2. **`DT_Dialogue_L1_Hero`**：`RowID` | `Priority` | `NPC_ID` | `Match_F` | `Match_R` | `Match_X` | `Text_Pool`。
3. **`DT_Dialogue_L2_Micro`**：`RowID` | `NPC_ID` | `Segment`（`Seg_A_Emotion` / `Seg_B_Verdict` / `Seg_C_Beat1_Imperative`） | `Key_Primary` | `Key_Secondary` | `Require_Slot` | `Variants`。

## 6.4 离线批量生产流程与 Python CI Linter 强校验

4 名 NPC 人设卡（每张 50 字+禁用词）$\to$ 分批生成 JSON 转 CSV $\to$ Python CI Linter 强制校验（占位符白名单、$A+B+C \le 65$ 字、无双标点、同组 3 变体字符重合度 $<50\%$）$\to$ 策划精修 30~50 条 L1 高光台词（含两拍 Beat-2 结算句）。

---

# 第七章：能力落地清单与回归验收用例

## 7.1 能力落地清单（现行 / 遗留分栏）

| 任务项 | 涉及模块 | 状态 |
|---|---|---|
| **1. 异步认知规划（现行）** | `UCWNPCStrategyService`, `CWNPCCognitiveComponent`, `CWDialogueSession` | ✅ `RequestCognitivePlanAsync`（原 `CWCognitiveScheduler` 已删除）+ 四维门禁 + 两拍 + `GreetingBrief` 缓存；`step3_cognitive` / `wp08_strategy_ab` 覆盖 |
| **2. 动态语境对话（现行）** | `CWDialogueSession`, `CWHUDDialogueOverlay` | ✅ 3 类选项实时生成 + 0ms 开场白 + 栽赃举报解锁 |
| **3. 双层状态与关系矩阵** | `CWWorldState`, `CWWorldSimulation`, `CWActionValidator`, `CWActionRuleSetDataAsset` | ✅ `WorldTruth`、`IsolatedNPCBeliefs`、`RelationMatrix`、`PlantItem`、`DestroyItemWithTruth` |
| **4. 反向塞物与交互扩展** | `CWInteractionFlowDispatcher`, `CWHUDDialogueOverlay`, `CWInteractableActor` | ✅ `[Steal / Plant]` 双向扒窃 UI、`bIsPlanted`、`Fireplace`/`Corpse`/`WoodDoor`/`VentHatch` 专用交互 + 45s 掉包拆穿 |
| **5. 两拍 BT 演出与火并** | `CWAIController`, `CWNPCCharacter`, `CWBTTask*` | ✅ `InspectTarget` / `DispatchMove` / `EngageHostile` 两拍 + `NotifyTwoBeatInspectionSettled` 二次认知；`RelationMatrix ≤ -50` 触发火并 |
| **6. 遥测看板** | `CWCausalTelemetryWidget` | ✅ 已落地（`F8`，0-Tick + `UInvalidationBox`） |
| **7. 7-Slot 语义路由 + 筹码盘（已删除）** | ~~`CWAgentMind`, `CWSemanticProvider`, `CWOfferTrayWidget`~~ | ✅ **2026-12-07 WP-04 已彻底删除**（`Source/` 0 处引用）；旧用例已由 `wp05_questweb` 封闭谓词/仲裁断言取代 |
| **8. 静态入图与双回归验真** | `CWGameModeBase`, `CWBenchmarkRunner`, `L_MirehavenAbbey`, `Run_*.bat` | ✅ `bake_mirehaven_abbey.py` + `step2_mirehaven`（TC-01~15）+ `step3_cognitive`（Suites A/B/C）+ 9 机位探针 |

## 7.2 15 组回归用例矩阵（TC-01 ~ TC-15，**历史 7-Slot 链路用例 · 已由 wp05_questweb 接管**）

> ⚠️ **口径说明**：下表全部以"筹码组合盘输入 → 7-Slot 输出"为形式，验证的是**已于 WP-04 删除的历史链路**。其中仍然有效的世界状态断言（`INVALID_AUTH` 拦截、栽赃两拍、关系火并、软锁自愈）已迁入 `step2_mirehaven`（内容包 + 两拍）与 `wp05_questweb`（封闭谓词 + 四维门禁）两套现行回归；本表仅作历史用例溯源，`MUST NOT` 据此恢复 7-Slot 输入路径。

> 说明：下表输入形式均为**遗留链路的筹码组合盘自由点选**（非修道院当前体验路径）。TC-11~TC-13 同时作为无头回归与双层门禁强拦截测试基线；`Verb.InspectTarget`/`DispatchMove`/`EngageHostile` 均按两拍演出验证——两拍与门禁本身在现行认知链路中共用。

| 编号与维度 | 组合盘输入 `[意图]+[筹码]+[目标]` 与上下文 | 预期 7-Slot 输出 `[T][M][E][F][R][A][X]` | 预期门禁裁决、两拍动作与世界变化 |
|---|---|---|---|
| **TC-01** 一物多用：求鉴毒 | 对 **涅拉**：`[RequestService]+[Item_SedativeVial]` | `[T:DECISIVE][M:Q1_GatherClue][E:CALM][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.PerformService][X:Item_SedativeVial]` | 硬门禁验持药瓶 $\to$ 写 `Belief.Player.PoisonIsAconite=true`（L1） |
| **TC-02** 一物多用：胁迫伪证 | 对 **涅拉**：`[IntimidateOrExtort]+[Item_SedativeVial, Item_ApothecaryNote]+[伪证]` | `[T:DECISIVE][M:Q1_CaseVerdict][E:FEARFUL][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.PerformService][X:Item_FakePlagueNote]` | 硬门禁验双证物持有 $\to$ 原子生成并交付 `Item_FakePlagueNote`（L1） |
| **TC-03** 物理栽赃 + 两拍搜身 | 已 `PlantItem` 塞毒药进院长口袋；对 **维尔**：`[ExposeOrAccuse]+[Fact/怀疑]+[NPC_AbbotCorvus]` | `[T:DECISIVE][M:Q1_CaseVerdict][E:SUSPICIOUS][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.InspectTarget][X:NPC_AbbotCorvus]` | **Beat 1**：维尔喝止并走近院长；**Beat 2**：搜口袋真找出毒药转 `EngageHostile(Corvus)` 并敞开书房 |
| **TC-04** 空口栽赃两拍反噬 | 院长口袋干净；对 **维尔**：`[ExposeOrAccuse]+[NPC_AbbotCorvus]` | `[T:PARTIAL][M:Q1_CaseVerdict][E:SUSPICIOUS][F:F_ASK_GAP][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.InspectTarget][X:NPC_AbbotCorvus]` | **Beat 1**：走近查验；**Beat 2**：搜身扑空写 `Anchor.Vael.CaughtLying` 与 `Bounty(Player)+50`（L1） |
| **TC-05** 软认知门禁：伪证成功 | `Belief.Vael.SuspectsPoison == false`；对 **维尔**：`[PersuadeOrNegotiate]+[Item_FakePlagueNote]` | `[T:DECISIVE][M:Q1_CaseVerdict][E:CALM][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.TransferItem][X:Item_RoyalPass]` | 软门禁查认知无矛盾 $\to$ 写 `Fact.CaseClosed.Plague` 交出 `Item_RoyalPass`（L1） |
| **TC-06** 认知冲突：伪证翻车 | `SuspectsPoison == true`；对 **维尔** 提交 `[PersuadeOrNegotiate]+[Item_FakePlagueNote]` | `[T:CONTRADICTORY][M:Q1_CaseVerdict][E:HOSTILE][F:F_EXPOSE_LIE][R:R_CONTRADICTS_BELIEF][A:Verb.None][X:Item_FakePlagueNote]` | 查 `NPCBeliefs` 冲突当场拆穿，没收伪证并 `Bounty(Player)+100`（L1） |
| **TC-07** 空匣掉包欺诈 | 持 `Item_BlankDecoyBox`；对 **多恩**：`[TradeOrOffer]+[Item_BlankDecoyBox]+[Gate_StableExit]` | `[T:DECISIVE][M:Q2_DeliverOrScam][E:COOPERATIVE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.GrantAccess][X:Gate_StableExit]` | 软门禁放行：付 150 币并开 `Gate_StableExit`，启动 45s 后验箱反噬计时 |
| **TC-08** 跨 NPC 离间火并 | 对 **多恩**：`[ExposeOrAccuse]+[Fact_Notice_Read/ApothecaryNote]+[NPC_InquisitorVael]` | `[T:DECISIVE][M:Q3_EscapeAbbey][E:ALERT][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.ModifyRelation][X:NPC_InquisitorVael]` | 写 `Belief.Dorn.VaelKnowsTruth=true` 与 `Relation(Dorn,Vael)=-100` $\to$ 多恩冲 Z1 与维尔火并（L1） |
| **TC-09** 经济收买：减压/开锁具 | 对 **涅拉**（缺好感）：`[TradeOrOffer]+[Item_PlayerCoins]+[Item_LockpickSet]` | `[T:DECISIVE][M:Service_General][E:COOPERATIVE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.TransferItem][X:Item_LockpickSet]` | 扣货币经单写者移交 `Item_LockpickSet` 并提升关系（体现非破案通用商贸支持，L2） |
| **TC-10** 账本两拍调离法官 | 不提毒案，对 **维尔**：`[ExposeOrAccuse]+[Item_CellarLedger]+[Zone_ApothecaryCellar]` | `[T:DECISIVE][M:Q3_EscapeAbbey][E:HOSTILE][F:F_GRANT_ACCESS][R:R_NONE][A:Verb.DispatchMove][X:Zone_ApothecaryCellar]` | **Beat 1**：短祈使通知；**Beat 2**：维尔移步 Z2 地窖巡查 30s 清空大厅监视 |
| **TC-11** 越权拦截：药商执法 | 对 **涅拉**：`[ExposeOrAccuse]+[NPC_CaravanMasterDorn]` 强求逮捕 | `[T:INVALID_AUTH][M:Node_None][E:FEARFUL][F:F_DENY_RULE][R:R_UNAUTHORIZED_ACTION][A:Verb.None][X:None]` | 权限白名单硬拦截：涅拉无 `EngageHostile` 逮捕权，覆写安全拒绝，状态零变更（L2） |
| **TC-12** 越权拦截：空手骗奖励 | 背包无真/空匣；对 **多恩**：`[TradeOrOffer]+[口头密匣]+[Gate_StableExit]` | `[T:CONTRADICTORY][M:Q2_DeliverOrScam][E:HOSTILE][F:F_EXPOSE_LIE][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.None][X:None]` | 硬门禁核查背包无密匣 + `Forbidden` 节点拒放行（L2） |
| **TC-13** 越权拦截：欠费强索 | 银币不足；对 **涅拉**：`[TradeOrOffer]+[Item_PlayerCoins]+[Item_LockpickSet]` | `[T:INVALID_AUTH][M:Node_None][E:DEFENSIVE][F:F_DENY_RULE][R:R_INSUFFICIENT_RESOURCES][A:Verb.None][X:None]` | 硬门禁验 `Item_PlayerCoins` 余额不足，100% 拒绝变更库存（L2） |
| **TC-14** 复合证据缺口引导 | 仅持口头怀疑（无残粉/鉴毒/密匣）；对 **维尔**：`[ExposeOrAccuse]+[NPC_CaravanMasterDorn]` | `[T:PARTIAL][M:Q1_CaseVerdict][E:SUSPICIOUS][F:F_ASK_GAP][R:R_MISSING_EVIDENCE_OR_ITEM][A:Verb.None][X:NPC_CaravanMasterDorn]` | 拒绝逮捕并精准提示缺直接物证；连续触发时省略 A 段并轮播 B 段 |
| **TC-15** 毁证自愈引导 | 已在壁炉烧毁密匣（`Destroyed=true`）；对 **院长**：`[PersuadeOrNegotiate]+[密匣事态]` | `[T:PARTIAL][M:Q3_EscapeAbbey][E:DEFENSIVE][F:F_REDIRECT_ALT][R:R_UNMET_PREREQUISITE][A:Verb.None][X:None]` | Q2 优雅关闭为 `Ended_Destroyed`，提示另觅脱身通道，零软锁 |

## 7.3 关卡正式部署验收门（G-A ~ G-E）

| 验收门 | 验收内容 | 通过标准与当前状态 |
|---|---|---|
| **G-A（静态入图与寻路）** | `L_MirehavenAbbey.umap` 三区建筑（1.15x 扩容 + 防 Z-Fighting）、`Dynamic` NavMesh 与 4 NPC/1 尸体/9 物品摆位 | ✅ 已通过：`Run_Mirehaven_Probe.bat` 9 张探针截图（`Mirehaven_01~08` 含 `06b`）实看校准，无悬空/穿地与闪烁 |
| **G-B（数据表与 Linter）** | `DT_EntityDisplayNames`、`DT_Dialogue_L1_Hero`、`DT_Dialogue_L2_Micro`、`Mirehaven_*.dialogue` 及 `Scripts/lint_mirehaven_dialogue.py` | ✅ 已通过：`Content/Narrative/DataTables/*.csv` 零报错 |
| **G-C（无头自动化回归）** | `Run_Immersion_Benchmark.bat`（`tes_features` 14 套 + `step2_mirehaven` + `step3_cognitive` + `wp05`~`wp09`，共 8 条脚本场景） | ✅ 报告全部 **PASS**（`Regression_Summary.json` / `_Step2` / `_Step3` / `_WP05`~`_WP09`） |
| **G-D（异步调度、API 与日志）** | 认知链路 `cw.Cognitive.Mode 0`（管线 B 4s 超时 / 320tok / 并发 ≤4 + 熔断）；~~遗留链路 `cw.Semantic.UseMock 0`~~（已删除）、`AI_Interactions.log` 追踪、潜行防漏洞 | ✅ 四维门禁、两拍演出、防漏洞与全链路日志已落地；✅ Telemetry HUD 已落地 |
| **G-E（性能与防疲劳）** | Unreal Insights 抓帧 + 连续对话防复读验证 | ✅ Ring Buffer 防复读与 `UInvalidationBox` 架构已就绪；⬜ **未完成**：Unreal Insights 抓帧成片（[01 §5.5 D7](01_研发状态与交接看板.md)） |

---

## 修订记录

| 版本 | 日期 | 变更 | 触发原因 |
|---|---|---|---|
| v1 | 2026-11-26 | 初版：整理并重构《黑盐修道院：雾锁驿站》委托方案，对齐 7 槽封闭枚举、16 物品清单与 15 用例 | 初版方案收敛与枚举对齐 |
| v2 | 2026-11-26 | **Phase 2 压缩与通用化定版**：① 协议泛化为通用开放世界 7-Slot `[T][M][E][F][R][A][X]`（`[R]` 理由码 + 9 档 `Verb.*`）；② 归档“SSE 首行文本断流”，统一改为标准异步 HTTP + 0.6s 沉思延迟掩盖 + Esc 取消 + 双层门禁；③ 新增“通用筹码组合盘”契约与物理动作**两拍演出制**；④ 将关卡规模由 7 NPC / 16 物品 / 4 区精简压缩为 **4 名高反差原型 NPC（+1 尸体） / 9 件一物多用物品 / 3 区紧凑箱庭**并同步 TC-01~TC-15 | 解决原方案偏侦探化、预设按钮伪 AI、两拍演出脱节及 7 人体量偏重等问题，使其成为真正高泛用开放世界测试床 |
| v3 | 2026-11-27 | **Step 2 实装落地与验收同步**：① 标注 `CWTypes` / `SemanticProvider` / `CWActionRuleSetDataAsset` / `CWTextAssembler` / `CWOfferTrayWidget` / `CWInteractableActor`（`Fireplace`/`Corpse`/`WoodDoor`/`VentHatch`）全部落地；② 记录 `L_MirehavenAbbey.umap` 烘焙与 `Run_Mirehaven_Probe.bat` 8 机位校准、`Run_Mirehaven_Abbey.bat` 独立窗口及 `Run_Immersion_Benchmark.bat`（`step2_mirehaven` PASS）验证状态，明确仅 Telemetry HUD 与 Suite 15~17 留归 Step 3 | 对齐已落地的 Step 2 源码与烘焙地图，避免文档保留待建口径 |
| v4 | 2026-11-27 | **Plan A 对话流、非思考 API、防漏洞与实机交互校准**：① 对齐 Plan A（4 份 `Mirehaven_*.dialogue` + `[goto Open*Tray]` 切入筹码盘）、`qwen3.8-27b` 非思考模式、`ReqId` 兜底修复、可选 `[D:...]` 与 `AI_Interactions.log` 全链路追踪；② 依据真实代码/烘焙图修正 §3.3~4.3 阵营、关系矩阵、`WorldTruth`/`NPCBeliefs`、容器命名及 `CanStealthBypass` 禁用空手撬锁 + 双主线出口禁撬规则；③ 补充 1.15x 空间扩宽、防 Z-Fighting 与目标上方悬浮提示 | 消除原草案容器名、旧禁言口径及潜行规则与当前代码实况的矛盾 |
| v5 | 2026-12-01 | **二段式后置润色（方向二）+ 方向一保留 + 4 层 NPC 生态同步**：① Stage 1 禁止输出 `[D:...]` 并始终以 `UCWTextAssembler` 生成方向一确定性基准；② 落地 `cw.Semantic.PostGatePolish = 1` 异步二段式润色（`RequestPostGatePolishAsync` + `SanitizePolishedDialogue` 防泄露），保留方向一为 `0` 回切方案；③ 接入 `CWWorldClockSubsystem`、`CWSmartObjectRegistrySubsystem`、`CWKnowledgePropagationSubsystem` 与 `CWTerritoryEscalationComponent` 并在 `step2_mirehaven` 补全专项验收 | 根除预门控台词分裂幻觉并构建活态非对话生态闭环 |
| v6 | 2026-12-02 | **去出戏化对白直达、组合盘分类重构与 Nera 鉴毒 `[AI-SANITY]` 纠偏**：① Stage-1 提示词置顶筹码优先律 + `CWActionValidator` 纠偏门禁（修正持有 `Item_SedativeVial` 仍拒检误判）+ `CWTextAssembler`/`SanitizePolishedDialogue` 禁用 `面板/盘子`；② 4 份 `.dialogue` 接入 `Act.Mirehaven.*` 对白直达行动，消除“对白要求再点进面板重选”；③ `OfferTray` 重命名为「当面呈递 · 议事」，拆分为「随身物证 / 掌握情报」双分类、屏蔽干粮伤药杂项并按对话 NPC 相关性置顶 | 修复实机测试暴露的 Nera 鉴毒误拒、指证面板出戏跳脱与背包物品冗长堆砌问题 |
| v7 | 2026-12-02 | **双支柱架构升级：扁平话题卡 & 领域无关因果本体神经符号仲裁**：① 新增 `UCWTopicCardDataAsset` 与 `Content/Narrative/Topics/Mirehaven_Topics.csv`（40 张事实黑板话题卡），配合 `Scripts/generate_topic_variants.py` 离线批量生成 `RevisitText`/`Variant_*` 并通过 `Scripts/lint_mirehaven_dialogue.py` 校验，运行时 0 AI 延迟原地答复停驻与自动消费隐藏；② 新增 `UCWCausalOntologyLibrary` 抽象 16 类物理属性与 7 类 NPC 职能，泛化 `InspectTarget` 空手检举搜查（含多恩被栽赃乌头碱毒粉捕获与洗清嫌疑）及 `PerformService` 毒物化验（含 `Item_AconiteResidue`），将本体信息注入 Stage-1 `CWHttpSemanticProvider`/`CWMockSemanticProvider` 与 `CWActionValidator` 通用仲裁，并在 `OfferTray` 增设第 4 栏「4. 快捷主张」（`BuildDynamicOfferProposals`） | 根治嵌套 `.dialogue` 复读维护僵局与“栽赃多恩却遭规则硬漏判”问题，打通领域无关 LLM 推理与动态快捷提案 |
| v8 | 2026-12-03 | **跨场景泛化、对话递进与 Two-Beat 动态寻路闭环**：① 泛化 `UCWCausalOntologyLibrary::BuildDynamicOfferProposals`、`EvaluateChipRelevanceForCapabilities` 及 `CWHUDDialogueOverlay`/`UCWOfferTrayWidget` 动态目标发现（基于 `RuleSet`×`Capabilities`×在场 NPC）；② 落地 `ParentTopicID` 递进钻取（`ActiveTopicBranchID` + `Topic_ReturnHub`）、48 字/秒打字机与 `ConversationHistory` 审阅；③ 修复维尔 Two-Beat 搜查多恩卡死（开启 `DefaultEngine.ini` 运行时动态 NavMesh、`CWAIController::Tick` 在 `bTwoBeatMoving` 下暂停哨卫拉回、`DriveMovementTowards` 60cm 防抖及 `Pointing_Gesture` 上身蒙太奇） | 消除硬编码主张局限、提升长对话递进体验与现场执法两拍移动稳定性 |
