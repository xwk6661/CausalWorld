# CausalWorld

> **项目定位**：基于 **Unreal Engine 5.6 C++** 的**封闭危机场景 NPC 认知交互垂直切片**——玩家以沉浸模拟方式（潜行、偷窃、栽赃、撬锁、出示物证）在《黑盐修道院》中行动；NPC 基于与客观真值严格隔离的局部认知，在关键异常事件触发时于后台异步推演局势并重规划行为树；所有非确定性 AI 提案均须通过 C++ 单写者状态机、三层门禁与时序一致性校验。
>
> **工程基准**：UE 5.6 C++ ／ Windows PC Standalone ／ 单机。**规模**：`96 .h + 90 .cpp + 3 .cs`，共 58,583 行。
>
> **定位边界（重要）**：本项目**不是**"开放世界通用运行时"，**不是** B2B 商业 SDK，**未实装**网络同步层，**无**音频与美术资产。详见 [八、明确没做什么](#八明确没做什么)。

---

## 一、当前状态总览

| 模块 | 内容 | 状态 |
| :--- | :--- | :--- |
| **世界权威核** | `UCWWorldState` 编译期单写者（`private` + `friend UCWWorldSimulation`）、`WorldSeqID` 单调事件流、双层认知（`WorldTruth` / `IsolatedNPCBeliefs`） | ✅ 已实装 |
| **三层门禁** | `UCWActionValidator`：L1 白名单与 `[-40,+40]` 钳位 → L2 职能硬门禁 + `REJECT_EPISTEMIC_LEAK` → L3 台词清洗 | ✅ 已实装 |
| **异步认知调度** | `UCWCognitiveScheduler`：显著性触发、8s Per-NPC 冷却、承诺期迟滞、Single-Flight、3.5s 硬超时、三态熔断、`CognitiveEpoch → SeqID 漂移 → 门禁` 三步仲裁 | ✅ 已实装 |
| **对话主链路** | 动态语境选项生成器（`SetDynamicContextMode`）+ 认知规划器预烘焙 `GreetingBrief`（0ms 读缓存）+ `CWDialogueRuleDB.csv` 扁平规则库 | ✅ 已实装（仅 `L_MirehavenAbbey` 4 NPC） |
| **7-Slot 语义路由 + Stage 2 润色** | `RequestSemanticRouteAsync` / `RequestPostGatePolishAsync` + `UCWOfferTrayWidget` 筹码盘 | ⚠️ **遗留路径，仍编译在线**：`L_Town` 与回归测试可达，修道院对话顶栏仍保留入口；**已列入待裁定的减法清单** |
| **4 层 NPC 生态** | `WorldClock` 昼夜与 300s 危机倒计时、`SmartObject` 多槽位工位租约、`KnowledgePropagation` 目击通报、`TerritoryEscalation` 四级驱离 | ✅ 已实装 |
| **类魂徒手战斗** | 骨骼扫掠判定、卡肉顿帧、弹反、锁定 | ✅ 已实装（`L_CombatArena`，冻结不再迭代） |
| **遥测看板** | `UCWCausalTelemetryWidget`：`F8` / `cw.Telemetry.Toggle`，0-Tick + `UInvalidationBox`，四诊断视图 | ✅ 已实装 |
| **网络同步层** | Replication / RPC | ❌ **未实装**（0 行代码，仅架构预留） |
| **离线 0.5B 语义路由 POC** | Qwen2.5-0.5B 蒸馏与 W0~W6 评测 | 🔒 已永久封存，不集成进客户端 |

---

## 二、AI 在这套框架里的真实位置

**一句话**：AI 不在玩家输入通道上，而在 NPC 的幕后认知回路里。

```
玩家物理行为（潜行/偷窃/栽赃/出示物证）   ← 0 AI，纯确定性 C++
        ↓ 0ms
单写者世界状态 + 广播 FCWWorldEvent        ← 确定性
        ↓ 显著性评分
UCWCognitiveScheduler（冷却 / 承诺期 / Single-Flight）
        ↓ 高显著性才触发
异步 LLM 规划（3.5s 超时）→ 只返回 goal / target / beliefs / bark / greeting
        ↓ 回调回 GameThread
Epoch 校验 → SeqID 漂移重验 → L1/L2/L3 门禁 → 单写者原子提交
        ↓
行为树注入 + 两拍演出 + 0ms 预烘焙台词
```

**LLM 的职责边界（这是本项目的核心技术主张）**：

| 它能做 | 它不能做 |
| :--- | :--- |
| 在残缺局部信念下选择 7 个 `ECWCognitiveGoal` 之一 | 输出自由动作描述或坐标 |
| 写入带前缀白名单的 `belief_updates` / 钳位后的 `relation_deltas` | 改写 `WorldTruth`、物品归属、生命值 |
| 生成 ≤32 字 `bark_line` 与 ≤50 字 `greeting_brief` | 引用该 NPC 不知道的证据（`EPISTEMIC_LEAK` 拦） |
| — | 在目标死亡 / 世界漂移后继续执行旧计划（`STALE_*` 丢弃） |

**默认运行模式**：`cw.Cognitive.Mode = 0`（LiveLLM，需 API Key）／`1`（DeterministicUtility，0ms 兜底）／`2`（RecordedReplay）。无 Key 或连续 3 次失败即自动降级，**全流程仍可完整通关**。

---

## 三、快速上手

四个启动脚本，均为 `1280×720` 独立窗口：

```bat
Run_Mirehaven_Abbey.bat      :: 主测试舞台《黑盐修道院》
Run_Playable_Demo.bat        :: L_Town 城镇沙盒（基线冻结）
Run_Combat_Arena.bat         :: L_CombatArena 徒手战斗（基线冻结）
Run_Minimal_Sandbox.bat      :: L_MinimalSandbox 数据驱动最小接入示例
```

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
| | `Esc` / `F9` | 取消在途异步请求 / 暂停菜单 · 快捷读档 |
| 调试 | `F8` 或 `cw.Telemetry.Toggle` | 实时因果遥测看板 |
| | `cw.Cognitive.Mode 0/1/2` | LiveLLM / DeterministicUtility / RecordedReplay |
| | `N` / `B` / `G` | NPC 视锥与听觉圈 / 战斗扫掠盒 / 全局慢放 |
| 战斗 | `鼠标左键` · `X` · `V` · `鼠标右键` · `空格` · `Q` | 三连招 · 蓄力重拳 · 升龙踢 · 防御/弹反 · 滑步闪避 · 锁定 |

> 遗留路径专用：`cw.Semantic.UseMock 0/1` 与 `cw.Semantic.PostGatePolish 0/1` **仅作用于 7-Slot 遗留链路**，不影响认知规划器。

---

## 四、自动化验收

| 脚本 | 内容 | 最近产物 |
| :--- | :--- | :--- |
| `Run_Immersion_Benchmark.bat` | `-nullrhi` 全量无头回归：`tes_features`（14 套基座）+ `step2_mirehaven` + `step3_cognitive`（Suites A/B/C） | `Saved/CausalWorld/Regression_Summary*.json` 全部 `PASS` |
| `Run_Minimal_Test.bat` | `-aiwscenario=minimal_sandbox`（TC-M01~M09） | `Regression_Summary_Minimal.json` |
| `Run_Mirehaven_Probe.bat` | 9 机位实机截图 | `Saved/Screenshots/WindowsEditor/Mirehaven_01~08*.png` |
| `Run_Sandbox_Probe.bat` | 9 机位城镇探针 | `Sandbox_01~09*.png` |
| `Run_Minimal_Probe.bat` | 3 机位最小示例探针 | `Minimal_01~03*.png` |
| `python Scripts/probe_cognitive_planner.py` | Stage 0 离线 Prompt 探针（20 组，Token ≤700） | 20/20 PASS，357~424 tokens |

**测试有效性说明**：`CWBenchmarkCognitiveSuite` 使用**负例断言**——先制造"NPC 在途死亡 / 目标被清空 / 连续超时"的对抗条件，再验证提案被 `StaleEpochDropped` / `EpistemicLeak` 精确拦截，而非打印 PASS。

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
  * [04 黑盐修道院与对话管线规约](docs/B_工程规约/04_Step2_黑盐修道院与7Slot规约.md) — 现行主链路 + 7-Slot 遗留路径
  * [07 UE5 工程避坑手册](docs/B_工程规约/07_UE5工程避坑手册.md) — 42 项事故根因与修法

---

## 六、已知技术债（待裁定，不在本轮修复）

完整清单与判据见 [01 看板 §5.5](docs/B_工程规约/01_研发状态与交接看板.md)。

| # | 事项 | 影响 |
| :--- | :--- | :--- |
| D1 | 7-Slot 链路 + Stage 2 润色 + 筹码盘与动态语境主链路**双轨并存** | 维护面积翻倍，两套 AI 语义入口 |
| D2 | `.dialogue` 分支树 + `Mirehaven_Topics.csv` 仍参与运行期 | 与"零分支树"目标冲突 |
| D3 | `CWDialogueSession` 内 4 条 claim 与 `Truth.ItemPlanted.*` 全名硬编码 | 换关卡即失效 |
| D4 | `EvaluateDeterministicUtilityPlan` 用 `Contains("Dorn")` 字符串匹配兜底 | 兜底不跨关卡通用 |
| D5 | 核心对话 UI 仍为 Canvas 立即模式（`CWHUDDialogueOverlay.cpp` 1,749 行），仅背包/角色页走 UMG | 美术无法介入 |
| D6 | `EventLog` 无上限增长，`GetEventsSinceSeqID` 全表拷贝 | 长会话内存与 O(N) 开销 |
| D7 | 无打包产物、无 CI，验收为"无头 PASS + 人眼截图" | 无法直接分发演示 |
| D8 | 全程无音频资产 | 沉浸感缺口 |

---

## 七、证据与可复现性

| 项 | 位置 |
| :--- | :--- |
| 无头回归结果 | `Saved/CausalWorld/Regression_Summary*.json`、`SEAL_BENCHMARK_CERT.txt` |
| 实机截图（22 张） | `Saved/Screenshots/WindowsEditor/` |
| AI 全链路请求/响应日志 | `Saved/Logs/AI_Interactions.log` |
| 历史归档（只读溯源） | `docs/Z_历史归档/` |

**复现前置**：LiveLLM 需要 `Config/aiworld_llm.json`（已在 `.gitignore`，不入库）或环境变量 `CW_LLM_API_KEY`。无 Key 时自动走 `DeterministicUtility`，全部玩法仍可通关，但看不到 AI 自主行为差异。

---

## 八、明确没做什么

写在这里，免得被误读或被面试官当作漏洞突袭：

* **无网络同步层**：0 行 `Replication` / RPC。单写者核在设计上不依赖渲染，但**未做**任何 DS 下沉验证。
* **无后台工作线程**：0 处 `AsyncTask` / `FRunnable` / `ParallelFor`。异步性来自 `IHttpRequest` 自身的后台 I/O 线程，回调与 JSON 解析均在 GameThread。**不宣称"推理跑在 TaskGraph"**。
* **无因果推断**：项目名中的"因果"指事件因果链（事件流 + 事实库 + 信念切片），**不含**因果图、do-calculus、反事实查询。
* **无美术与音频**：场景为白盒，角色为官方 Manny 素体，0 个音频文件。
* **无打包与 CI**：验收靠 `.bat` 脚本在本机双设备手动执行。
* **未做减法**：见 §六，双轨并存是当前**已知状态**而非遗漏。
