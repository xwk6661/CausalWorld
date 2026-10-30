# 对话记录: Project Documentation Review And Status

> - **会话 ID**: `588efecf-fa3b-456f-8337-f4aab6320bea`
> - **关联工作区**: `file:///e%3A/llmUsage/AIWorld`
> - **最后活动时间**: `2026-10-14 22:04:03 (UTC+8)`
> - **交互统计**: 共 1 轮交互 / 1 次提问 / 1 条助手输出

---

## 💬 交互轮次 01

### 👤 用户 (User)
> ⏰ *2026-10-14 22:02:24*

阅读当前项目下文档和具体内容 了解项目具体情况和进展

---

### 🤖 助手 (Assistant)
> ⏰ *2026-10-14 22:03:27*

阅读了当前项目的所有文档（[`STATUS.md`](file:///e:/llmUsage/AIWorld/STATUS.md)、[`PLAN.md`](file:///e:/llmUsage/AIWorld/PLAN.md)、[`TECH_SPEC.md`](file:///e:/llmUsage/AIWorld/TECH_SPEC.md)、[`GUIDE.md`](file:///e:/llmUsage/AIWorld/GUIDE.md)、[`DECISIONS.md`](file:///e:/llmUsage/AIWorld/DECISIONS.md)、[`skyrim_ue5_architecture_guide.md`](file:///e:/llmUsage/AIWorld/skyrim_ue5_architecture_guide.md)）以及核心源代码与数据配置，以下为您系统梳理 **AIWorld** 项目的具体情况、架构设计与最新进展。

---

### 一、 项目定位与核心设计哲学

**AIWorld** 是一套基于 **虚幻引擎 5 (UE 5.6.1)** 的**神经驱动系统化沉浸式模拟器架构（Neural-Driven Immersive Sim Architecture）**。

#### 核心破局点与四大铁律：
1. **打破状态爆炸，追求系统化涌现**：
   - 摒弃传统 RPG（如《辐射：新维加斯》、《博德之门 3》、《天际》）依赖策划穷举的数千条硬编码 `if-else` 分支与标志位；
   - 策划仅需在世界中放置实体、定义**可供性（Affordance）**与角色性格/动机，具体的局部状态转移由决策模型（神经小模型 / 规则策略）在通用物理与社会法则下自洽求解涌现。
2. **“慢认知、快执行”双环分层解耦**：
   - **慢系统（认知决策层）**：运行在独立的异步/低频逻辑周期（0.5s~1.0s），负责情境理解、主观记忆评估、心理博弈推演与正交动作生成；
   - **快系统（引擎执行层）**：由动画蓝图、移动组件、物理引擎负责毫秒级动画混合、实时寻路避障与物理交互，杜绝停顿和僵直。
3. **引擎绝对主导的“提案-裁决”（Proposal-Arbitration）机制**：
   - 决策模型输出仅为**动作提案（Action Proposal）**，绝无直接修改游戏世界状态的权限；
   - 引擎掌握**唯一事实来源（SSOT）**，对几何连通性、物理距离、前置道具做严格三级仲裁；非法指令直接驳回并触发确定性保底（Fallback），回滚认知，从架构根源杜绝逻辑幻觉与坏档。
4. **双轨可热切换与 A/B 验证评估**：
   - 原生支持同一场景 NPC 在**模式 A（传统固定行为树/状态机对照组）**与**模式 B（神经 DSL 决策实验组）**之间平滑切换（运行时按 `[F1]` 热切换），用客观数据验证 AI 是否超越传统脚本。

---

### 二、 核心测试切片原型：《农家院落催债案（The Yard Shakedown）》

灵感取材自《天国：拯救》斯卡利茨库尼什借债任务与 FNV 阵营博弈。

#### 1. 场景布局与关卡静态烘焙（`/Game/Maps/L_Town.umap`）
场景采用 `+Y` 为正北的统一坐标系，划分 **6 大无重叠逻辑区域**，关卡内 **90 个场景 Actor** 全部完成静态烘焙放置并规范组织：
- **紧锁农舍 (Cottage)**：藏有木箱（内含锻铁钉）、西侧床头柜（家传红玉戒指）、东侧木桌（木箱钥匙、烈性草药膏）。
- **农家露天小院 (Yard)**：包含劈柴木桩（产生 0.8 分贝环境噪音遮掩脚步）、东侧木桌（空酒瓶）。
- **街角路口 (Street)**：玩家初始出生点（`PlayerStart`）、治安官巡逻岗亭、混混闲逛点、邻居住宅前。
- **破烂酒肆 (Tavern)**、**城门警亭 (Town Gate)**、**镇外荒野 (Outside)**。

#### 2. 核心角色（4 名 NPC）
- **老赖库尼什 (`npc_debtor_kunesh`)**：随身携带主线物品【伐木斧】，暴躁贪婪。白天在小院劈柴、下午农舍打盹、傍晚酒馆喝酒。
- **治安官拉迪姆 (`npc_guard_radim`)**：刚正严厉，守卫路口；收到报案或目击街头斗殴会强行制服（`Restrain`）收缴武器。
- **街头混混弗里茨 (`npc_thug_friz`)**：随身带【细铁开锁器】，知晓钥匙位置；可被 15 金币收买去小院外砸酒瓶声东击西。
- **邻居阿廖娜 (`npc_neighbor_alena`)**：警觉热心；目击偷窃或打架会立即向治安官报警。

#### 3. 四大自然涌现通关路径
无需任何专用剧情脚本，依托系统规则自然达成：
1. **纯社交嘴遁**：出示【领主催债借据】，结合玩家魅力检定击穿库尼什心理防线（`FearBreakthrough`），迫使其交出伐木斧；
2. **潜行行窃与认知失调**：趁库尼什劈柴噪音掩盖潜入农舍开箱取铁钉；库尼什回屋核查箱子（`Inspect`）发现失窃，主观信念与客观事实冲突触发**认知失调**冲出院子大喊报警；
3. **声东击西**：贿赂混混在院外投掷酒瓶制造 0.9 分贝噪音，老赖离岗探查，玩家趁机取走财物；
4. **借刀杀人**：在院内激怒老赖让其先挥斧动手，引来邻居目击与治安官依法逮捕制服。

---

### 三、 底层技术架构与实现细则

```
[玩家/环境物理交互] 
        │
        ▼
[引擎感知事件总线 (Perception LOD)] ── 视锥夹角(FOV 110°) + 听觉衰减 + 门墙阻隔
        │
        ▼
[上下文编译器 (Context Compiler)] ── 序列化为紧凑 DSL (<C><B><P><A>)
        │
        ▼
[推理决策运行时 (Inference Runtime)] ── 规则策略 / 端侧小模型生成正交动作
        │
        ▼
[规则仲裁器 (Gameplay Arbiter)] ── 几何、存活、可供性三级校验 (SSOT)
   ├── 校验通过 ──> 事务性应用至 WorldState，驱动动画与物理 (Fast System)
   └── 校验失败 ──> 触发 Fallback 确定性保底逻辑并回滚认知
```

1. **紧凑输入 DSL（`<C><B><P><A>`）**（[TECH_SPEC.md §1](file:///e:/llmUsage/AIWorld/TECH_SPEC.md#L9-L35)）：
   - `<C>` (**Context**)：区域、世界时钟、警报等级；
   - `<B>` (**Belief**)：NPC 心理数值（Fear/Greed）、各槽位装备、离散主观事实库；
   - `<P>` (**Perception**)：听觉分贝与方向、视锥内锁定目标相对几何特征；
   - `<A>` (**Action Prompt**)：单步决策引导符。
2. **六维正交可供性动作空间（Output DSL）**（[TECH_SPEC.md §2](file:///e:/llmUsage/AIWorld/TECH_SPEC.md#L37-L93)）：
   - `Epistemic`（认知核验：`Inspect`, `ProbeArea`）；
   - `Affordance`（实体可供性：`Manipulate`, `Transfer`, `Restrain`, `ApplyTool`）；
   - `Locomotion`（位移姿态：`MoveTo`, `OrientToward`, `SetBodyStance`）；
   - `Perception`（感官控制：`FocusSensor`, `ScanSector`）；
   - `Communication`（社会交往：`BroadcastAlert`, `Interrogate`）；
   - `Somatic`（日常生态：`EngageActivity` 智能对象劈柴/休憩）。
3. **社交出牌博弈（Social Card Play）**（[TECH_SPEC.md §4](file:///e:/llmUsage/AIWorld/TECH_SPEC.md#L118-L146)）：
   - 玩家交涉不打字，通过选择交涉手段（威慑/说服/利诱/套话）+ 出示论据道具（借条/金币）+ 态度倾角；
   - 底层计算对抗公式 $\text{BreakthroughScore} \ge \text{DefenseThreshold}$ 决定是否服软，并经槽位填充动态拼装台词，杜绝幻觉。
4. **Creation Engine 体系融合特性**（[skyrim_ue5_architecture_guide.md](file:///e:/llmUsage/AIWorld/skyrim_ue5_architecture_guide.md)）：
   - **物品模板与真实刚体休眠**（`Sleep On Rest`，静止 0.6s 关闭物理减少 CPU 损耗）；
   - **射线交互与 Skyrim 过肩第三人称视角**（视线锁定、准星吸附）；
   - **顶部全向滚动罗盘 HUD** 与动态任务标记投影。

---

### 四、 项目代码与工程结构

- **`Config/`**：[`DefaultEngine.ini`](file:///e:/llmUsage/AIWorld/Config/DefaultEngine.ini)、[`DefaultInput.ini`](file:///e:/llmUsage/AIWorld/Config/DefaultInput.ini)（锁定动态导航生成与完整键鼠映射）。
- **`Content/Data/world_content.json`**：单一数据源定义地图区域、连接连通图、NPC 性格/日程/属性、8 件物品、智能对象与主线任务。
- **`Content/Maps/L_Town.umap`**：1:1 静态烘焙关卡，90 个场景 Actor。
- **`Source/AIWorld/Runtime/`**（核心逻辑与世界模拟）：
  - [`WorldSimulation.h/.cpp`](file:///e:/llmUsage/AIWorld/Source/AIWorld/Runtime/WorldSimulation.h) & [`WorldSimulation_Actions.cpp`](file:///e:/llmUsage/AIWorld/Source/AIWorld/Runtime/WorldSimulation_Actions.cpp)：仿真器与唯一状态写入者；
  - [`ActionValidator.h/.cpp`](file:///e:/llmUsage/AIWorld/Source/AIWorld/Runtime/ActionValidator.h)：规则仲裁器；
  - [`AIWorldDSL.h/.cpp`](file:///e:/llmUsage/AIWorld/Source/AIWorld/Runtime/AIWorldDSL.h) & [`AIFactExtractor.h/.cpp`](file:///e:/llmUsage/AIWorld/Source/AIWorld/Runtime/AIFactExtractor.h)：输入 `<C,B,P,A>` 编译器与输出 DSL 解析器；
  - [`PolicyInterface.h`](file:///e:/llmUsage/AIWorld/Source/AIWorld/Runtime/PolicyInterface.h)、[`RulePolicy.h/.cpp`](file:///e:/llmUsage/AIWorld/Source/AIWorld/Runtime/RulePolicy.h)、[`LLMPolicy.h/.cpp`](file:///e:/llmUsage/AIWorld/Source/AIWorld/Runtime/LLMPolicy.h)：双轨大脑决策实现；
  - [`DialogueSystem.h/.cpp`](file:///e:/llmUsage/AIWorld/Source/AIWorld/Runtime/DialogueSystem.h)：出牌博弈与心理突破判定。
- **`Source/AIWorld/Game/`**（表现层与交互）：
  - [`AIWorldPlayerController.h/.cpp`](file:///e:/llmUsage/AIWorld/Source/AIWorld/Game/AIWorldPlayerController.h)：射线交互、对话出牌交互、`[F1]` 测试面板热键；
  - [`AIWorldHUD.h/.cpp`](file:///e:/llmUsage/AIWorld/Source/AIWorld/Game/AIWorldHUD.h)：罗盘、行囊/交易/开箱 UI、双轨 AI 看板；
  - [`AIWorldPawn.h/.cpp`](file:///e:/llmUsage/AIWorld/Source/AIWorld/Game/AIWorldPawn.h) & [`AIWorldNPCActor.h/.cpp`](file:///e:/llmUsage/AIWorld/Source/AIWorld/Game/AIWorldNPCActor.h)：骨骼动画、移动对齐。

---

### 五、 当前最新进展与验证状态（截至 2026-10-14）

1. **里程碑验收状态**：
   - **Phase 0（文档与架构宪章）**：100% 完成并对齐；
   - **Phase 1（核心数据模型与 DSL 引擎）**：100% 编译通过；
   - **Phase 2（规则仲裁器与双轨执行器）**：100% 落地，支持 `[F1]` 热切换；
   - **Phase 3（场景静态烘焙）**：`L_Town.umap` 90 个 Actor 静态固化完成；
   - **Phase 4（自动化验证）**：无头模式运行 `shakedown` 自动化测试全绿通过。
2. **最新自动化测试证据**（[`Saved/AIWorld/shakedown_result.txt`](file:///e:/llmUsage/AIWorld/Saved/AIWorld/shakedown_result.txt)）：
   ```text
   scenario=shakedown tick=16 hour=10.5
   SHAKEDOWN_GATE SMART_OBJECT_CHOP=PASS LOOT_NAILS=PASS COGNITIVE_CONFLICT=PASS SOCIAL_CARD_AXE=PASS VERDICT=PASS
   ```
   劈柴智能对象、潜行开箱拿钉、失主认知冲突、社交出牌交斧全链路 100% 验证通过。

项目当前处于**架构完整落地、自动化测试通过、随时可在 UE 编辑器视口中运行体验**的高质量稳定状态。如果后续需要进一步扩展端侧小模型真实推理（本地轻量 LLM 接入）、新增其他涌现案例或打包单机 Demo，均可在当前架构上平滑推进。

---

