# CausalWorld：开放世界因果模拟与语义交互通用运行时

> **项目定位**：基于 **Unreal Engine 5.6 C++** 的开放世界因果模拟与语义交互通用运行时。核心目标是解决智能 NPC 在商业游戏落地中的三大工程痛点：**防 AI 幻觉破坏游戏规则、非线性乱序任务自愈、以及高低频算力隔离**。

---

## 一、当前阶段与进展总览

| 阶段 | 核心内容 | 当前状态 |
| :--- | :--- | :--- |
| **M1 城镇沙盒与战斗基座** | `L_Town` 6 大 NPC 生态、守卫视线联防、潜行背身扒窃、尸体搜刮、过肩特写运镜、多槽位存档、以及 `L_CombatArena` 纯徒手类魂格斗引擎 | ✅ 已完成 |
| **Step 1 基座清偿与实机接线** | 单写者血量权威同步、HUD/对白业务下沉 `UCWInteractionFlowDispatcher`、AI 行为树与 `Tick` 互斥、北门钥匙解锁与拒马碰撞收起、双设备编译隔离 | ✅ 已完成并双闭环验真（14/14 无头测试 + 9 机位视口截图） |
| **Step 2 通用 7-Slot 与《黑盐修道院》** | 通用筹码组合盘（禁自由打字）、通用 7-Slot 协议 `[T][M][E][F][R][A][X]`、二段式门禁后置润色（`Direction 2` 主用 / `Direction 1` 本地确定性兜底）、两拍演出制、双层认知隔离及 4 NPC《黑盐修道院》（`L_MirehavenAbbey`） | ✅ 已完成并双闭环验真（`step2_mirehaven` PASS + 9 张视口探针） |
| **UE C++ 架构重构与泛用 4 层 NPC 生态** | 严格一类一对同名 `.h/.cpp`、纯 PascalCase + `CW` 前缀；原生无缝蹲伏分层动画（`UCWCharacterAnimInstance` + `UpperBody`）；4 层泛用 NPC 生态与动态 NavMesh 两拍寻路；FNV/极乐迪斯科递进话题卡、打字机+对话记录、跨场景泛化主张及独立商业化 `[K]`/`[I]` 界面 | ✅ 已完成并双闭环验真 |
| **Step 3 v3.0 异步事件驱动认知与三层门禁架构重构** | 编译期 Single-Writer `UCWWorldState`（`IsolatedNPCBeliefs` 零上帝视角隔离）；`UCWCognitiveScheduler`（Salience 显著性、8s 冷却、承诺期迟滞、Per-NPC Single-Flight、3.5s 硬超时、熔断器 `Closed/Open/HalfOpen`、`CognitiveEpoch + SeqID` 时序仲裁）与三层安全门禁（L1 白名单钳位 / L2 职能硬门禁与 `REJECT_EPISTEMIC_LEAK` / L3 出戏清洗）；修道院 5 分钟危机倒计时 + 扁平规则库 `CWDialogueRuleDB.csv` + 0ms 统一动态对话；`F8` / `cw.Telemetry.Toggle` 0-Tick `UCWCausalTelemetryWidget`（`UInvalidationBox`）；全模块共 **186 `.h/.cpp` + 3 `.cs`** | ✅ 已完成并双闭环验真（`tes_features` 14/14 + `step2_mirehaven` PASS + `step3_cognitive` Suites A/B/C PASS + 双关卡视觉探针） |
| **离线 0.5B 语义路由器 POC** | Qwen2.5-0.5B 蒸馏、22,489 条教师标注与 W0~W6 门禁评测 | 🔒 已永久封存（不集成进客户端） |

---

## 二、快速上手与可玩切片

### 1. 黑盐修道院：雾锁驿站（`L_MirehavenAbbey`，Step 2 主测试舞台）
双击根目录脚本启动 `1280×720` 独立游戏窗口：
```bat
Run_Mirehaven_Abbey.bat
```
* **紧凑三区沙盒**：围绕“毒酒谜案、王室密匣与破雾脱身”展开 4 名高反差原型 NPC（裁判官维尔、院长科沃斯、草药商涅拉、商队领队多恩）、1 具开场信使遗体 `Corpse_Messenger`、9 件一物多用道具与 10 处交互实体的多路径博弈。
* **核心体验亮点**：
  * **Plan A 单一 RPG 对话流 + 通用筹码组合盘（禁自由打字）**：面向 NPC 按 `[E]` 优先进入无括号情绪描述、情景感知的传统 RPG 问询对白（依据所持物证与已查明毒理/真相动态呈现话题，0 AI 延迟），场景宝箱/尸体同样先进入状态描写与勘验对话并可展开多物品容器面板；由选项或顶部按钮切入 `[通用意图] + [0~2 物品/事实筹码] + [可选目标]` 筹码盘后，Stage 1 仅输出 7-Slot `[T][M][E][F][R][A][X]`，经 `UCWActionValidator` 硬/软门禁与 `UCWTextAssembler` 生成确定性基准句后，再由可开关的 Stage 2（`cw.Semantic.PostGatePolish 0/1`）经安全清洗后置润色（超时/Mock/测试瞬时退回方向一），全链路记入 `Saved/Logs/AI_Interactions.log`。
  * **活态 4 层 NPC 生态、两拍演出与双层认知**：NPC 搭载昼夜作息时钟、多槽位工位预约（Praying / Working_On_Device / Kneeling_Inspecting 等）、目击证人 $\to$ 线人通报 $\to$ 权威节点写入事件总线与非语言四级领地驱离；支持背身 `[Ctrl+E]` 切换 **扒窃 / 反向栽赃（`Plant`）**、壁炉焚毁与跨 NPC 火并；物体提示悬浮于三维锚点正上方，主线出口禁止空手潜行撬锁。

### 2. 城镇因果探索沙盒（`L_Town`，Step 1 基座切片）
双击根目录脚本启动 `1280×720` 独立游戏窗口：
```bat
Run_Playable_Demo.bat
```
* **沙盒舞台**：在 `L_Town` 中围绕“突破北门戒严哨卡”展开 6 名 NPC（守卫格雷格/汉斯、治安官拉迪姆、木匠库尼什、杂货商阿廖娜、黑市掮客弗里茨）与 3 个核心交互实体（暗巷宝箱、戒严告示牌、北门防卫大门）的多路径博弈。
* **已实装的 4 条破局路径**：
  1. **魅力陈情**：向治安官拉迪姆申请【北门通行手谕】合法放行；
  2. **武力威慑**：高力量直接震慑北门守卫放行；
  3. **把柄施压 / 黑市销赃**：窃取暗巷宝箱内的【失窃的纯银烛台】试探守卫，或去暗巷找弗里茨销赃换金消悬赏；
  4. **强攻 / 扒窃钥匙**：击倒或潜行扒窃守卫获取【北门哨卡钥匙】（`Item_GateKey`），直接开启北门并收起拒马路障。

### 3. 类魂纯徒手战斗竞技场（`L_CombatArena`）
双击根目录脚本启动专属战斗测试场：
```bat
Run_Combat_Arena.bat
```
* **纯徒手解耦格斗**：当前版本已解耦外挂物理武器模型（开局 100% 徒手直拳连招，按 `Z` 仅提示纯净格斗模式），基于手掌/脚尖骨骼进行解剖学扫掠判定，具备局部卡肉顿帧、击退与受击震屏。
* **类魂博弈 AI**：陪练守卫（`Endurance = 46`，派生 `1000 HP`）具备前摇蓄势提示、举盾防御、受创打断与挥空大破绽；也可在关卡属性中勾选 `bIsTrainingDummy = true` 切为静止木桩。

### 4. 核心操作按键速查

| 类别 | 按键 | 功能说明 |
| :--- | :--- | :--- |
| **移动与潜行** | `W / A / S / D` | 角色移动（锁定状态下为八向环绕平移） |
| | `CapsLock` / `[` `]` | 切换步行（200 cm/s）与慢跑（480 cm/s）；微调当前模式移速（±20 cm/s） |
| | `C` / `Ctrl` | 切换潜行半蹲（压低听觉察知半径至 75 cm，支持钻过地窖通风铁栅与背身动作） |
| **交互与界面** | `E` | 通用交互（拾取物品 / 对话或进入筹码组合盘 / 开箱 / 读告示 / 焚毁物品 / 开门 / 尸体勘验） |
| | `Ctrl + E` | 潜行背身接近 NPC 发起扒窃，并在面板内切换 **[扒窃 Steal / 栽赃塞入 Plant]** |
| | `1 / 2 / 3 / 4` | 对话界面选择分支方案 |
| | `K` | 打开或关闭独立【角色档案与属性加点】三栏面板（S.P.E.C.I.A.L.、7 大技能与声誉悬赏） |
| | `I` / `Tab` | 打开或关闭独立【随身行囊】商业化网格面板（分类筛选、矢量占位图标、物品详述、使用/研读与丢弃） |
| | `R` | 搜刮界面【全部拿走】/ 平时丢弃行囊物品为物理刚体 |
| | `Esc` / `F9` | 取消等待中的异步语义请求 / 打开系统暂停菜单（存读档、背包、退出）/ 快捷读取最新存档 |
| | `F8` / `cw.Telemetry.Toggle` | 开启/关闭 v3.0 实时因果遥测诊断面板（`UCWCausalTelemetryWidget`，0-Tick + `UInvalidationBox` 缓存） |
| | `cw.Cognitive.Mode 0/1/2` | 运行时切换异步认知模式：`0` LiveLLM / `1` DeterministicUtility（默认无 Key 兜底）/ `2` RecordedReplay |
| | `cw.Semantic.UseMock 0/1` | 控制台切换 Step 2 第三方异步 HTTP 大模型 API（`0`）与本地确定性 Mock（`1`） |
| **战斗动作** | `鼠标左键` / `X` / `V` | 徒手三连招（直拳 → 勾拳 → 飞踢）/ 蓄力重拳 / 升龙回旋踢战技 |
| | `鼠标右键(按住)` / `F` | 徒手防御减伤 / 极限弹反破防 |
| | `空格` / `Alt` | 战术滑步闪避（含无敌帧） |
| | `Q` / `鼠标中键` | 目标锁定（微滑鼠标切换目标） |
| **调试视图** | `N` / `B` / `G` | NPC 视锥与听觉圈可视化 / 战斗扫掠盒可视化 / 全局慢放切换 |

### 5. 自动化校验脚本（无需图形界面 / 多机位探针）
* **全量无头回归测试**：运行 `Run_Immersion_Benchmark.bat`（`-nullrhi` 下依次跑通 Step 1 的 14 套基准套件 `-aiwscenario=tes_features`、Step 2 的 15 组修道院对抗用例 `-aiwscenario=step2_mirehaven` 、Step 3 的 Suites A/B/C 认知隔离/时序竞态/熔断遥测回归 `-aiwscenario=step3_cognitive`，以及数据驱动最小示例 `-aiwscenario=minimal_sandbox`（单独脚本 `Run_Minimal_Test.bat`），产物落盘于 `Saved/CausalWorld/`）。
* **Stage 0 离线认知 Prompt 探针**：运行 `python Scripts/probe_cognitive_planner.py`（验证 20 组修道院推演与对抗场景及 `<= 700` Token 预算）。
* **修道院多机位视觉探针**：运行 `Run_Mirehaven_Probe.bat`（自动截取玩家视角、俯视角、侧向全景、三区道具、Plan A 传统对白、筹码组合盘与双向栽赃 UI 共 9 张图，保存于 `Saved/Screenshots/WindowsEditor/Mirehaven_01~08*.png`）。
* **城镇沙盒 9 机位视觉探针**：运行 `Run_Sandbox_Probe.bat`（自动拉起 `L_Town` 窗口截取出生、对话运镜、宝箱、背包、开门及蹲伏全周期 9 张图，保存于 `Saved/Screenshots/WindowsEditor/Sandbox_01~09*.png`）。
* **数据驱动最小示例**：`Run_Minimal_Sandbox.bat`（游玩）／`Run_Minimal_Probe.bat`（3 机位探针）／`Run_Minimal_Test.bat`（`-aiwscenario=minimal_sandbox`，TC-M01~M09）。整张关卡由 `Content/SceneDefs/MinimalSandbox.json` 装配，**不新增每关 C++ SceneBuilder**，详见 [08_最小接入示例](docs/B_工程规约/08_最小接入示例.md)。

---

## 三、文档导航

本项目文档严格分为 **面向人类（A 类）** 与 **面向 Agent 实操（B 类）**，总索引位于 [docs/README.md](docs/README.md)：

* **想快速了解项目架构、演进与求职定位（人类入口）**：
  * [项目架构与技术路线](docs/A_人类导读/项目架构与技术路线.md) — 顶层设计思想、核心模块分层、Step 1~3 路线图
  * [客户端求职战略与面试指南](docs/A_人类导读/客户端求职战略与面试指南.md) — 大厂考核标准映射与核心技术防穿透问答
* **需要接手编码、配置关卡/战斗、编译或排坑（Agent / 工程师入口）**：
  * [工程文档双入口总索引](docs/README.md) — 查看全部 B 类工程规约、C 类工具脚本与 Z 类历史归档
