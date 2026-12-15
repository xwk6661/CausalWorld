# CausalWorld

> **项目定位**：基于 **Unreal Engine 5.9 C++** 的**v4.1 R2 动态任务网络驱动的开放世界网状叙事框架**——以 `UCWQuestWebSubsystem`（组内 AND / 组间 OR 封闭谓词图谱）为核心中枢，结合**数据驱动世界内容包**（`MirehavenAbbey.json` / `BlackRiverTrade.json`）、**双核硬隔离异步 LLM 管线**（管线 A 任务分支推演 `UCWQuestArbiterService` + 管线 B 零上帝视角社交策略 `UCWNPCStrategyService`）与四维确定性门禁（D1 时序 / D2 物理真值 / D3 硬约束与值级认识论锚定 `REJECT_EPISTEMIC_UNANCHORED` / D4 可达性编译）、**三层记忆 + 确定性 HTN 与有界计划栈**及 **空间分区与距离 Tick 降频**。
>
> **工程基准**：UE 5.9 C++ ／ Windows PC Standalone ／ 单机（含独立 `CausalWorldEditor` 编辑器模块）。**规模**：`126 .h + 126 .cpp + 4 .cs + 1 .inl`（共 257 文件，73,607 行，其中非空 64,670 行）。
>
> **定位边界（重要）**：**未实装**网络同步层（0 行 `Replication`/`RPC`），**无**自建音频资产，仍无独立打包产物与构建 CI（现有 GitHub Actions 仅做 Git 双端同步，不执行 UE 构建；验收通过 `-nullrhi` 无头回归 + 探针脚本）。详见 [八、明确没做什么](#八明确没做什么)。

---

## 一、当前状态总览

| 模块 | 内容 | 状态 |
| :--- | :--- | :--- |
| **世界权威核** | `UCWWorldState` 编译期单写者（`private` + `friend UCWWorldSimulation`）、派系/区域/任务/三层记忆账本、`MaxEventLogCapacity=2048` 环形窗 + `bOutWindowEvicted`、`UCWWorldStateSerializer` | ✅ 已实装 |
| **内容包与场景零硬编码** | `UCWContentRegistrySubsystem`、`UCWSceneDefinitionDataAsset`、双主内容包 `MirehavenAbbey.json` + `BlackRiverTrade.json`（核心源码硬编码词表 0 命中） | ✅ 已实装 |
| **五区域静态关卡 & 视觉探针** | `L_BlackRiverTrade`（哨卡/营地/药棚/码头/驿集，12 NPC / 10 交互物，5531 静态构件）；中央交易台地三面环河、石砌堤岸、码头/吊桥/门楼/棚屋围栏，人字坡屋顶统一、三类乔木 + 草丛/蕨类/灌木分层植被；`Scripts/bake_blackriver_trade.py` 幂等重建 + `Run_BlackRiver_Probe.bat` 8 机位自动截图 + 屋顶/布局/地表三项审计脚本 | ✅ 已实装 |
| **多跳知识传播 & 动态条款** | `UCWKnowledgePropagationSubsystem`（450cm 同派系/中立转述，12s 冷却，Withhold/Distort 计数）+ `UCWDialogueSession` 条款接受（区域乘数、原子扣费/发物/写事实） | ✅ 已实装 |
| **动态任务网络中枢** | `UCWQuestWebSubsystem`（O(1) 反向索引、AND-within-OR 封闭谓词求值、动态 `FCWDynamicInteractionHook`、SPECIAL 检定、`CWHUDQuestLogOverlay`） | ✅ 已实装 |
| **四维门禁 & 值级锚定** | `UCWActionValidator`：D1 时序漂移 → D2 物理真值 → D3 硬约束与值级锚定（`REJECT_EPISTEMIC_UNANCHORED`）→ D4 谓词与钩子可达性编译（至多 1 次纠偏重试） | ✅ 已实装 |
| **双核异步 LLM 管线** | 管线 A `UCWQuestArbiterService`（分支推演/禁用写 NPC 信念，10s/768tok）+ 管线 B `UCWNPCStrategyService`（严禁 `WorldTruth`，4s/320tok，流言策略/HTN 动机权重/交易条款），统一 `cw.Cognitive.Mode` + 软预算优先弃策降级 | ✅ 已实装 |
| **三层记忆 & 自主 HTN** | `UCWNPCMemoryComponent`（工作 16 / 情景 64 相关性检索 / 语义记忆 + 无损存档）+ `UCWNPCPlannerComponent`（五维统一动机打分 + HTN 分解 + 深度≤3 计划栈中断重验续行） | ✅ 已实装 |
| **空间分区 & Tick 降频** | `UCWSpatialRegistrySubsystem`（均匀 2D 网格 + Zone 查询，核心 AI/感知/事件/UI 路径 `TActorIterator` 实际调用 0 处）+ 玩家距离 Tick 降频（近景 1x / 中景 0.2s / 远景 0.5s） | ✅ 已实装 |
| **统一动态对话与双拍** | `UCWDialogueSession`（叙述锚点 + `QuestWeb` 动态钩子 + 物品/情报/SPECIAL 检定）+ `UCWTwoBeatExecutionService`（7-Slot/OfferTray/`.dialogue`/TopicCard 双轨已彻底清除） | ✅ 已实装 |
| **遥测看板** | `UCWCausalTelemetryWidget`：`F8` / `cw.Telemetry.Toggle`，0-Tick + `UInvalidationBox`，含管线 A/B 状态、软预算消耗与 4D 门禁流水 | ✅ 已实装 |
| **网络同步层** | Replication / RPC | ❌ **未实装**（0 行代码，仅架构预留） |
| **离线 0.5B 语义路由 POC** | Qwen2.5-0.5B 蒸馏与 W0~W6 评测 | 🔒 已永久封存，不集成进客户端 |

---

## 二、AI 在这套框架里的真实位置

**一句话**：AI 不在玩家输入通道上，而在 NPC 的幕后认知回路里。

```
玩家物理行为 / 对话 / 任务选择        ← 0 AI，纯确定性 C++ & ContentPack
        ↓ 0ms
单写者世界状态 + 广播 FCWWorldEvent     ← 2048 环形事件流 + UCWSpatialRegistrySubsystem
        ↓ O(1) 反向索引                   ↓ 网格邻域传播 & 三层记忆
UCWQuestWebSubsystem (封闭谓词 0ms推进)    UCWNPCPlannerComponent (五维效用+HTN栈)
        ↓ 非预设破坏 / 跨任务共振                 ↓ 高显著局部刺激
管线 A: UCWQuestArbiterService (10s)      管线 B: UCWNPCStrategyService (4s, 零WorldTruth)
        └─────────────── 四维门禁 (D1~D4 + 值级锚定) + 软预算管理 ───────────────┘
                                        ↓
                 WorldSimulation 单写者原子提交 + 动态交互钩子 / 社交条款 / 两拍演出
```

**LLM 的职责边界（这是本项目的核心技术主张）**：

| 管线 | 它能做 | 它不能做 |
| :--- | :--- | :--- |
| **管线 A (`QuestArbiter`)** | 在跨任务共振/条件破坏时提出 `AddDynamicObjective`、封闭谓词、`FCWDynamicInteractionHook` 与事实级 `VisibilityHook` | **严禁直接写入任何 NPC 私有信念 (`EpistemicLeak`)**；严禁跳过 `Forbidden` 锚点与违反 `HardInvariants` |
| **管线 B (`NPCStrategy`)** | 基于三层记忆与可见诉求更新局部 `BeliefUpdates`、`RelationDeltas`、流言策略 (`Truthful/Withhold/Distort`)、HTN 动机权重与交易条款 | **严格零 `WorldTruth` 输入**；引用未锚定标识符/伪造 `AnchorMemoryID` 即被 `REJECT_EPISTEMIC_UNANCHORED` 拦截 |

**默认运行模式**：`cw.Cognitive.Mode = 0`（LiveLLM，需 API Key）／`1`（DeterministicUtility，0ms 兜底）／`2`（RecordedReplay）。无 Key 或连续 3 次失败即自动降级，**全流程仍可完整通关**。

---

## 三、快速上手

五个启动脚本，均为 `1280×720` 独立窗口：

```bat
Run_BlackRiver_Trade.bat     :: 主测试舞台《黑河商路》（L_BlackRiverTrade）
Run_Mirehaven_Abbey.bat      :: 第二内容包《黑盐修道院》
Run_Playable_Demo.bat        :: L_Town 城镇沙盒（基线冻结）
Run_Combat_Arena.bat         :: L_CombatArena 徒手战斗（基线冻结）
Run_Minimal_Sandbox.bat      :: L_MinimalSandbox 数据驱动最小接入示例
```

> 编辑器默认入口已切换到 `L_BlackRiverTrade`；打开 `CausalWorld.uproject` 后可直接 PIE，无需先手动打开关卡。

### 《黑河商路》（`L_BlackRiverTrade`）

**目标**：穿越领主哨卡、商队营地、药棚、河码头与驿集 5 个区域，在 Vance / Orin / Sera / Rolf 之间完成条款、情报与走私交易。`Run_BlackRiver_Probe.bat` 会依次采集 8 张机位截图至 `Saved/Screenshots/WindowsEditor/BlackRiver_*.png`。

**场景构成**：中央交易台地（约 6850×5600cm）在北、东、南三面切出环形河道（水面 `Z ≈ -122`），以石砌堤岸、阶梯土坡、北岸吊桥、南岸码头栈桥与东岸水门形成清晰河港断面；建筑人字坡屋顶统一由烘焙脚本 `spawn_roof()` 生成，阔叶/针叶/柳树与草丛/蕨类/灌木分层布点，共约 5531 个静态构件；`Scripts/audit_blackriver_roofs.py`（屋顶坡向）、`Scripts/audit_blackriver_layout.py`（NPC 与静态实体穿模）、`Scripts/inspect_blackriver_surfaces.py`（地表共面）复核均为 0 违规。

### 《黑盐修道院：雾锁驿站》（`L_MirehavenAbbey`）

**目标**：修道院因"疑似瘟疫致死"全面封锁，天亮（5 分钟倒计时）前离开北门。

* **4 名高反差 NPC**：裁判官维尔（`Authority`/`CanLock`）、院长科沃斯（`Steward`/`HasCellarKey`）、草药商涅拉（`Medical`）、商队领队多恩（`Guard`/`Patrol`），各持有互不重叠的认知盲区。
* **对话形态**：按 `E` 后由 C++ 实时扫描世界状态生成 2~4 个自然语境选项——`试探近况`／`[出示：<物证>]`／`[告知：<线索>]`／职能动作。**零分支树、零填表、零打字**。
* **AI 的可见产出**：NPC 头顶 `BarkLine` 气泡、再次对话时 0ms 弹出的、与它此刻正在做的事严格一致的开场白、以及自主走向目标执行两拍搜查。
* **多路径博弈**：毒酒谜案、王室密匣、栽赃违禁物、壁炉焚毁、跨 NPC 火并、背身扒窃 / 反向栽赃。

### 核心按键

| 类别 | 按键 | 功能 |
| :--- | :--- | :--- |
| 移动与潜行 | `W/A/S/D` · `CapsLock` · `C`/`Ctrl` | 移动 · 步行/慢跑切换 · 潜行半蹲（听觉半径降至 75cm） |
| 交互 | `E` | 通用交互（对话 / 拾取 / 开箱 / 读告示 / 焚毁 / 开门 / 尸体勘验） |
| | `Ctrl + E` | 背身扒窃，面板内切换 **[扒窃 / 栽赃塞入]** |
| | `1~4` | 对话分支选择 |
| | `K` / `I` / `Tab` | 角色档案与加点 / 随身行囊 / 关闭行囊 |
| | `J` | 打开完整因果任务图谱（生命周期 / Epoch / 动态目标） |
| | `F5` / `F9` | 快速存档 / 快速读档 |
| | `Esc` | 取消在途异步请求 / 关闭当前模态 / 打开暂停菜单 |
| 调试 | `F8` 或 `cw.Telemetry.Toggle` | 实时因果遥测看板 |
| | `cw.Cognitive.Mode 0/1/2` | LiveLLM / DeterministicUtility / RecordedReplay |
| | `cw.SetHour 20 1` · `cw.AdvanceHours 6` | 跳转到指定昼夜时刻 / 推进游戏小时（跨昼夜 HTN 验证） |
| | `N` / `B` / `G` | NPC 视锥与听觉圈 / 战斗扫掠盒 / 全局慢放 |
| 战斗 | `鼠标左键` · `X` · `V` · `鼠标右键` · `空格` · `Q` | 三连招 · 蓄力重拳 · 升龙踢 · 防御/弹反 · 滑步闪避 · 锁定 |

> 本工程已完成 WP-04 双轨清零，`cw.Semantic.UseMock` / `cw.Semantic.PostGatePolish` 遗留开关已随 7-Slot 链路一并废除；全链路统一受 `cw.Cognitive.Mode 0/1/2` 管辖。

---

## 四、自动化验收

| 脚本 / 场景 | 内容 | 产物口径 |
| :--- | :--- | :--- |
| `Scripts/audit_scene_assets.py` | 场景资产唯一来源三合一审查门（蓝图词表 / 玩家文案抽样 / 每帧热路径迭代器），`--strict` 时命中即返回码 1 | 三门 0 命中（退出码 0） |
| `Run_Immersion_Benchmark.bat` | `-nullrhi` 全量无头回归：`tes_features`（14 套基座）+ `step2_mirehaven` + `step3_cognitive` + `wp05_questweb` + `wp06_memory` + `wp07_htn` + `wp08_strategy_ab` + `wp09_stress` + `wp10_i18n` | `Saved/CausalWorld/Regression_Summary*.json` 全 `PASS`；⚠️ `wp08_strategy_ab` 的 Group B 走真实 LiveLLM（`Mode=0`），需先提供 `Config/aiworld_llm.json` 或设置环境变量 `CW_LLM_API_KEY`，未配置时会明确 `FAIL`（不再静默使用合成数据） |
| `Run_Minimal_Test.bat` | `-aiwscenario=minimal_sandbox`（数据驱动 + Schema 自检） | PASS |
| `Run_BlackRiver_Probe.bat` | 标准 RHI 窗口化加载 `L_BlackRiverTrade`，自动 8 机位截图并退出 | `BlackRiver_01~08*.png`（8 张） |
| `python docs/C_工具脚本/validate_v4_schemas.py` | 内容包与动态提案/谓词组 Schema 离线校验 | `[PASS]` |

**测试有效性说明**：除全功能基准外，WP-05~09 均包含**负例与对抗断言**——验证未携带 `NPCID` 的信念读取拒绝、合法键+幻觉值（`REJECT_EPISTEMIC_UNANCHORED`）、死亡目标钩子撤下（`HookUnreachable`）、`Forbidden` 越权阻断、管线 B 零 `WorldTruth` 泄露、A/B 对照增量与 36-NPC 72 小时压测预算优策降级。

---

## 五、文档导航

严格分为 **A 类（人类导读）** 与 **B 类（Agent / 工程师实操）**，总索引见 [docs/README.md](docs/README.md)。

* **想了解架构与求职定位**：
  * [项目架构与技术路线](docs/A_人类导读/项目架构与技术路线.md) — 设计哲学、四层状态模型、演进路线
  * [客户端求职战略与面试指南](docs/A_人类导读/客户端求职战略与面试指南.md) — 大厂考核映射与防穿透问答
* **要接手编码 / 排坑**：
  * [01 研发状态与交接看板](docs/B_工程规约/01_研发状态与交接看板.md) — **唯一进度信源**，含待裁定事项
  * [02 环境构建与自动化测试规约](docs/B_工程规约/02_环境构建与自动化测试规约.md) — 构建隔离、长任务铁律、验收门禁
  * [03 C++ 源码架构与模块导读](docs/B_工程规约/03_C++源码架构与模块导读.md) — 渐进式代码阅读路线
  * [04 黑盐修道院与对话管线规约](docs/B_工程规约/04_Step2_黑盐修道院与7Slot规约.md) — 修道院关卡设定与两拍演出（7-Slot 章节已转历史）
  * [07 UE5 工程避坑手册](docs/B_工程规约/07_UE5工程避坑手册.md) — 42 项事故根因与修法
  * [黑河商路扩容实施专项](docs/B_工程规约/专项_黑河商路扩容实施/README.md) — 5 份实施/验收文档与落地对照表（内容包、HTN、关卡、终验）

---

## 六、已知遗留与工程边界（v4.1 R2 清偿结果）

原 `v3.0` §5.5 中的 **D1~D4、D6 已全部清偿关闭**（7-Slot / Stage 2 / OfferTray / `.dialogue` / TopicCard 已删除；内容包去硬编码清零；`EvaluateDeterministicUtilityPlan` 演进为能力+HTN 效用模型；`EventLog` 已升级为 2048 有界环形缓冲）；**D5** 已完成轻量 Canvas 任务日志拆出（`CWHUDQuestLogOverlay`）。当前仍保持边界的事项仅余：

| # | 事项 | 说明 |
| :--- | :--- | :--- |
| D7 | 打包产物与 CI | 当前验收以无头回归 + 探针实机脚本为准，尚无自动化 CI 打包流水线；GitHub Actions 仅承担 Git 双端同步 |
| D8 | 音频资产 | 保持无自有音频资产定位（0 `.wav`/`.cue`） |
| — | 全量 UMG 化与 Canvas 清零 | Phase 3 UMG 常驻 HUD 与全模态已收口（`UCWHUDRootWidget` 按界面域拆分），旧 Canvas 立即模式绘制已清零（架构护栏第 7 门 578 → 0） |

---

## 七、证据与可复现性

| 项 | 位置 |
| :--- | :--- |
| 无头回归结果 | `Saved/CausalWorld/Regression_Summary*.json`、`SEAL_BENCHMARK_CERT.txt` |
| 实机截图（29 张） | `Saved/Screenshots/WindowsEditor/`（Sandbox_01~09 / Mirehaven_01~08（含 06b）/ Minimal_01~03 / BlackRiver_01~08） |
| 黑河关卡审计（屋顶/布局/地表） | `Saved/blackriver_roof_report.txt`、`Saved/blackriver_layout_report.txt`、`Saved/blackriver_surface_report.txt`、`Saved/bake_blackriver_vegetation_final.log` |
| AI 全链路请求/响应日志 | `Saved/Logs/AI_Interactions.log` |
| 历史归档（只读溯源） | `docs/Z_历史归档/` |

**复现前置**：LiveLLM 需要 `Config/aiworld_llm.json`（已在 `.gitignore`，不入库；模板见 `Config/aiworld_llm.json.example`）或环境变量 `CW_LLM_API_KEY`。无 Key 时自动走 `DeterministicUtility`，全部玩法仍可通关，但看不到 AI 自主行为差异。

### 版本控制与双端同步

本仓库采用「腾讯工蜂主开发 + GitHub 只读镜像」双远端：本地日常只推 `origin`（工蜂），GitHub 由 Actions 工作流 `Sync TGit and GitHub` 手动或事件驱动同步。未部署 SCF Webhook 时，每次推完工蜂后需在 GitHub Actions 页面手动运行一次，方向选 `tgit_to_github`。

完整的手动触发、方向参数、SHA 校验与故障排查见 [12_Git双端同步与手动发布](docs/B_工程规约/12_Git双端同步与手动发布.md)。

---

## 八、明确没做什么

写在这里，免得被误读或被面试官当作漏洞突袭：

* **无网络同步层**：0 行 `Replication` / RPC。单写者核在设计上不依赖渲染，但**未做**任何 DS 下沉验证。
* **无后台推理工作线程**：AI 异步性来自 `IHttpRequest` 后台 I/O 线程，回调、JSON 解析与状态写入均严格在 GameThread（仅 `AI_Interactions.log` 追踪落盘使用独立串行后台队列并在退出前同步刷盘）。**不宣称"推理跑在 TaskGraph"**。
* **无因果推断**：项目名中的"因果"指事件因果链（事件流 + 事实库 + 信念切片），**不含**因果图、do-calculus、反事实查询。
* **美术仅限 2D 层**：《黑河商路》2D 素材（16 张 2D 合图 → 184 件切图：149 件 UI + 35 张无缝材质）已切图、导入并接入画布 HUD 与 35 个白盒材质实例
  （见 [06_2D素材切图与HUD接入](docs/B_工程规约/专项_黑河商路扩容实施/06_2D素材切图与HUD接入.md)）；**3D 仍为白盒 + 官方 Manny 素体**，
  0 个音频文件。
* **无打包流水线**：验收靠 `.bat` 脚本与无头套件在本机执行；GitHub Actions 仅用于 Git 双端同步，不执行 UE 构建。
* **已清理历史双轨**：原 7-Slot / OfferTray / `.dialogue` / TopicCard / `CWCognitiveScheduler` 已全部下线清零。
