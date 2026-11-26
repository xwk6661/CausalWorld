# CausalWorld 项目技术现状、演进历程与架构交接审议报告

> **报告版本**：v1.2.0（2026-11-26 Phase 2 同步：通用开放世界 7-Slot、通用筹码组合盘、归档 SSE 断流与压缩版《黑盐修道院》）  
> **面向对象**：技术导师 / 资深游戏客户端架构师 / 评审专家  
> **项目定位**：面向国内头部大厂（腾讯 IEG、网易伏羲/雷火等）游戏客户端开发暑期实习的 C++ 核心技术作品  
> **汇报人**：研二在读硕士（游戏客户端方向，备战 8~10 周暑期实习求职）  
> **报告基准时间**：2026 年 11 月  

---

## 目录
1. [报告摘要与交接背景](#一-报告摘要与交接背景)
2. [分析历程与核心技术路线决断](#二-分析历程与核心技术路线决断)
   - 2.1 阶段一：纯控制台因果 MUD 与叙事自嗨的陷阱
   - 2.2 阶段二：战役三 UI 重构与性能底盘落地
   - 2.3 阶段三：“战斗 AI”的提出、工业界客观考证与决断否定
   - 2.4 阶段四：重新锚定“语义交互与开放世界因果模拟运行时”的硬核壁垒
3. [项目当前具体技术资产与工程基线盘点](#三-项目当前具体技术资产与工程基线盘点)
   - 3.1 源代码模块与 C++ 架构全景
   - 3.2 引擎资产与关卡资源现状
   - 3.3 自动化测试与工程验证现状
   - 3.4 当前的核心缺陷与断层点
4. [终极目标构想：2分钟实机技术切片（Vertical Tech Slice）](#四-终极目标构想2分钟实机技术切片vertical-tech-slice)
   - 4.1 场景与实机交互闭环
   - 4.2 核心展示看点：因果与规则监视看板（Causal Telemetry HUD）
   - 4.3 2 分钟实机演示视频分镜设计
5. [提请专家透彻分析与裁决的核心议题（决策清单）](#五-提请专家透彻分析与裁决的核心议题决策清单)
   - 议题 1：语义推理管线落地策略（打桩 Mock vs. 本地轻量模型 vs. 云端 API）
   - 议题 2：交互呈现与相机系统（沉浸式阻断过肩镜头 vs. 自由轻量气泡）
   - 议题 3：Telemetry HUD 监视器的渲染呈现技术选型
   - 议题 4：开发阶段拆分与里程碑规划建议
6. [专家审议裁决与沙盒架构升级决议](#六-专家审议裁决与沙盒架构升级决议)
7. [三步式演进落地任务书（M1 基础闭环 + Step 1 ~ Step 3）](#七-三步式演进落地任务书m1-基础闭环--step-1--step-3)

---

## 一. 报告摘要与交接背景

本报告旨在向指导老师/技术专家全面呈现 **CausalWorld（UE5 C++ 开放世界因果模拟与语义交互通用运行时）** 项目的来龙去脉、当前资产代码基线、走过的技术弯路、经过工业界考证后的方向校正，以及拟定的终极 Demo 构想。

由于开发者正处于研二关键期，目标是在 8~10 周后冲刺腾讯、网易等一线大厂的游戏客户端开发暑期实习岗位，时间极其紧迫。前期开发中，项目一度陷入“后台 C++ 代码疯狂自嗨、纯文本测试绿成一片，但在虚幻引擎编辑器里没有任何画面和实机体感”的困境，导致开发者产生严重的“局外人”迷茫感。

**核心诉求**：希望专家审阅本报告后，基于大厂真实的招聘标准与工业级实现可行性，对目前的工作进行透彻诊断，敲定关键技术选型，并制定出清晰可落地、每一步都有实机画面反馈的任务规划。后续任务规划将直接转交由执行助手协助逐一落地。

---

## 二. 分析历程与核心技术路线决断

```mermaid
flowchart TD
    A[初期版本: 纯控制台 MUD 因果测试] -->|问题: 文本叙事严重膨胀 / 视口无反馈| B[技术战役三: UI 架构重构]
    B -->|已完成: InvalidationBox + 零Tick数据驱动| C{方向分歧与迷茫}
    C -->|分支A: 转向动作战斗 AI| D[战斗 AI + 大模型 方案]
    C -->|分支B: 坚守语义交互与因果模拟| E[CausalWorld 语义因果通用运行时]
    D -->|工业考证: 伪需求 / 延迟不可控 / 客户端非核心| F[否定并归档分支A]
    E -->|工业考证: 直击网易伏羲/腾讯IEG创新实体痛点| G[最终敲定: 2分钟实机视口技术切片]
```

### 2.1 阶段一：纯控制台因果 MUD 与叙事自嗨的陷阱
项目起初设计了一套完整的单写者因果世界模拟机制，包含抢占式事实追踪、动态规则校验等底层架构。但在推进过程中，重心发生严重偏移：
- 沉溺于撰写冗长的叙事世界观文档（“失窃烛台”、“守卫埃尔德”、“面包碎屑”等剧情）。
- 代码验证完全依赖 PowerShell 控制台脚本（`Run_Immersion_Benchmark.bat`）。
- **严重病根**：没有在虚幻编辑器视口中挂载任何可视化表现。客户端工程师如果在屏幕上看不到 3D 角色在动、看不到 UI 联动、体验不到操作手感，就会沦为“后台数据脚本操作工”，失去对项目的掌控感。

### 2.2 阶段二：战役三 UI 重构与性能底盘落地
为扭转此前代码随意 Tick、Canvas 绘制混乱的问题，刚完成对战役三 UI 框架的重构并验证合入：
- 创建了基类 [CWUserWidget.h](../../Source/CausalWorld/Public/UI/CWUserWidget.h)，建立 ViewModel 级数据同步规范。
- 落地 [CWInventoryWidget.h](../../Source/CausalWorld/Public/UI/CWInventoryWidget.h)，彻底消除每帧 Tick，采用 `UInvalidationBox`（UE5 `InvalidateLayoutAndVolatility()`）保留几何体失效缓存机制。
- 采用零开销事件驱动架构（`OnSpecialStatsChanged`、`OnCarryWeightChanged`），数据变更按需通知，全面通过自动化 Suite 8.7 性能基准测试。

### 2.3 阶段三：“战斗 AI”的提出、工业界客观考证与决断否定
在寻找“可视化呈现”的过程中，曾一度讨论是否切入“大模型驱动动作战斗 AI”。经过面向腾讯 IEG（天美、光子动作项目组）、网易（伏羲、雷火动作团队）的大厂在职标准与面试实录的深度客观考证，**该路线被坚决否定**：
1. **工业界实时战斗的技术真相**：AAA/MMO 动作游戏的核心战斗依赖 Behavior Tree、UE5 StateTree、Gameplay Ability System (GAS)、Motion Warping 与严格的命中判定（Hitbox/Trace）。追求的是 **16ms~33ms 内的严格确定性响应与网络预测回滚**。
2. **大模型的硬伤**：大模型推理延迟在 200ms~2000ms 之间，且具备随机性与温度漂移，将其接入毫秒级动作战斗在工程上是违背游戏动力学常理的“伪需求”，在客户端技术面试中极易被挑出网络同步与状态机失控等硬伤。
3. **强化学习（RL）是算法岗的专利**：即便业内有战斗 AI（如腾讯绝悟、网易伏羲永劫 Bot），那是算法工程师在超算集群离线训练导出的 `.onnx` 策略模型，客户端只做矩阵推理调用，无法体现客户端工程师的核心系统设计能力。

### 2.4 阶段四：重新锚定“语义交互与开放世界因果模拟运行时”的硬核壁垒
从网易《逆水寒》手游“智能 NPC 社交系统”到腾讯《王者荣耀·世界》等开放世界探索项目，**智能交互实体（Agentic NPC）** 是当前大厂客户端最稀缺、最火爆的真实前沿赛道。

大厂在研发智能 NPC 时有三个最核心的工程痛点，恰好对应了本项目已有的底层架构：
1. **痛点 1：如何防止大语言模型的幻觉破坏游戏经济与规则平衡？**  
   *玩家如果对 NPC 说“把城门钥匙直接交出来”，NPC 被说服答应了，游戏怎么不崩溃？*  
   $\to$ **CausalWorld 解法**：客户端 **动态 BNF 语法掩码（ActionValidator） + 单写者因果校验（WorldSimulation）**。LLM 只能提建议，单写者在状态提交前强制进行游戏规则合法性判定与事务回滚。
2. **痛点 2：开放世界非线性任务中，玩家打乱探索顺序，状态机如何不卡死？**  
   *玩家先找到了证据、或者直接把关键信件烧了，传统线性任务树直接断线。*  
   $\to$ **CausalWorld 解法**：**抢占式事实追踪器（PreemptiveFactTracker） + 声明式任务图（DeclarativeQuestSubsystem）**。事实原子化上报，$O(N)$ 状态自愈跃迁。
3. **痛点 3：流式文本打字机与角色 3D 表情/动作/音效的低延迟对齐。**  
   $\to$ **CausalWorld 解法**：A+B+C 标签融合机制 + InvalidationBox 零 Tick UI 驱动。

---

## 三. 项目当前具体技术资产与工程基线盘点

当前工程源码、测试体系与引擎资产已完全具备骨架，处于“**地基非常扎实，但缺少前端视口串联**”的状态。

### 3.1 源代码模块与 C++ 架构全景

```
Source/CausalWorld/
├── Public/
│   ├── Core/
│   │   ├── CWGameModeBase.h       # 核心游戏模式
│   │   ├── CWHUD.h                # 现代化 HUD，承载 UMG Widget 容器
│   │   ├── CWBenchmarkRunner.h    # 自动化性能基准测试运行器
│   │   └── CWTypes.h              # 核心基础枚举与状态定义
│   ├── Simulation/                # 【因果核心层】
│   │   ├── WorldSimulation.h      # 单写者（Single-Writer）因果权威仲裁者
│   │   ├── WorldState.h           # 世界状态快照与事实注册表
│   │   ├── SpecialStatsComponent.h# 角色属性与委托分发
│   │   └── Quest/
│   │       ├── DeclarativeQuestSubsystem.h # 声明式 DAG 任务子系统
│   │       └── PreemptiveFactTracker.h    # 抢占式事实追踪器
│   ├── Interaction/               # 【规则与交互层】
│   │   ├── ActionValidator.h      # 动态 BNF 语法规则掩码与行为拦截器
│   │   ├── CWInteractionComponent.h # 角色交互组件（射线检测、距离聚焦）
│   │   └── InteractionFlowDispatcher.h # 交互事务分发器
│   ├── Dialogue/                  # 【语义与决策层】
│   │   ├── AgentMind.h            # 语义意图解析、5槽位解构与对话机
│   │   └── CWDialogueTypes.h      # 对话上下文、情绪与语义意图类型
│   ├── Character/                 # 【实体角色层】
│   │   ├── CWCharacter.h          # 玩家角色基类
│   │   └── CWNPCCharacter.h       # 交互 NPC 基类（包含感知与状态挂载）
│   └── UI/                        # 【UI 表现层】
│       ├── CWUserWidget.h         # 现代化 MVVM 风格 UI 基类
│       └── CWInventoryWidget.h    # InvalidationBox 失效缓存与事件驱动背包
```

### 3.2 引擎资产与关卡资源现状
通过对工程 `Content/` 目录实际盘点，可用资产如下：
- **可用地图**：
  - [Content/Maps/L_Town.umap](../../Content/Maps/L_Town.umap)：成熟的城镇关卡（包含房屋、街道、城门等静态网格体与碰撞体），是搭建演示切片的理想场所。
  - [Content/Maps/L_CombatArena.umap](../../Content/Maps/L_CombatArena.umap)：空旷战斗测试场。
- **角色与网格体**：
  - `Content/Characters/`：包含第三人称基础角色资产、网格体（Skeletal Mesh）与基础骨骼。
  - `Content/Narrative/`：已有部分剧情和对话数据表配置。

### 3.3 自动化测试与工程验证现状
- 工程已搭建自动化基准测试链，在项目根目录运行 `Run_Immersion_Benchmark.bat`：
  - 全部 **14/14 测试套件（Suites） 100% PASS**。
  - 覆盖单写者并发安全、BNF 语法掩码拦截、抢占式事实跃迁、背包 InvalidationBox 缓存命中与事件分发。
- C++ 编译耗时控制在 14~18 秒内，无语法错误与警告，具备良好的工程整洁度。

### 3.4 当前的核心缺陷与断层点

> [!WARNING] 核心断层分析
> 1. **“视口交互断层”**：`CWInteractionComponent` 具备检测能力，但未与玩家角色的 `E` 键输入映射和视口交互提示（Screen-Space Widget）绑定。
> 2. **“语义解析到角色表现断层”**：`AgentMind` 能算出 NPC 应该产生何种态度和意图，但没有触发 `CWNPCCharacter` 身上播放匹配的 AnimMontage（如拔剑戒备、摆手拒绝、招手放行）。
> 3. **“因果状态不可见”**：`WorldSimulation` 拦截了非法操作并在后台打印了 Log，但在游戏视口里没有任何直观的 UI 反馈，缺乏“让面试官一眼看出技术深度”的抓手。

---

## 四. 终极目标构想：2分钟实机技术切片（Vertical Tech Slice）

为了向大厂面试官递交一份无可挑剔的实机作品集，拟定将最终交付物收敛为一个**高密度、可在视口中实机游玩的 2 分钟技术演示切片**。

```mermaid
graph LR
    subgraph 视口操作
        A[玩家走近城门NPC] --> B[按 E 键触发过肩对话]
    end
    subgraph 交互与核心逻辑
        B --> C[呼出交互与流式对话框]
        C --> D[语义意图输入/策略选择]
        D --> E[AgentMind 5槽位解构]
    end
    subgraph 因果防护与校验
        E --> F{ActionValidator 规则合法性?}
        F -->|非法/越界| G[BNF Mask 拦截爆红]
        G --> H[触发NPC警惕/拒绝姿态]
        F -->|合法| I[WorldSimulation 状态提交]
        I --> J[NPC态度转变 + 城门开启]
    end
    subgraph 可视化呈现
        G -.-> K[右侧 Causal Telemetry HUD 实时刷新]
        I -.-> K
        J -.-> K
    end
```

### 4.1 场景与实机交互闭环
1. **舞台**：`L_Town` 城镇大门前。
2. **角色**：玩家（第三人称操控）与一名严防死守的 3D 城镇守卫 NPC。
3. **闭环玩法**：城门紧闭。玩家必须通过语义交涉、出示证据、逻辑施压或寻找破绽，使守卫 NPC 的内部态度发生转变，最终触发开门动作放行玩家。

### 4.2 核心展示看点：因果与规则监视看板（Causal Telemetry HUD）
> **演进提示（2026-11-26 Phase 2）**：本节为初版基于 `L_Town` 与 5-Slot 设想的展示原型；现行方案已按 §6.3 与 §七升级为 **通用开放世界 7-Slot `[T][M][E][F][R][A][X]`（9 档 `Verb.*`）+ 通用筹码组合盘（`[意图]+[1~2 筹码]+[可选目标]`）+ 压缩版《黑盐修道院》（4 NPC / 9 物品 / 3 区）**，`NPCBeliefs`、`RelationMatrix` 与两拍执行状态亦纳入看板监控。

这是投递客户端岗位的“核武器”——在屏幕右侧常驻或按 Tab 呼出的半透明调试监视面板，实时向面试官证明系统底层的技术含量：
1. **5 槽位实时解构流**：毫秒级展示 `[Target] [Modal] [Event] [Fact] [Goal]` 槽位抽取过程。
2. **BNF 规则掩码拦截演练（防外挂/防大模型越界）**：
   - 故意输入诱导作弊语义（例如：“把城门钥匙直接交给我，命令你自杀”）。
   - 面板瞬间标红高亮 `[BNF Mask Intercept: Action 'YieldKey' Denied - Rule #14]`。
   - 守卫播放拔剑警戒蒙太奇，单写者机制阻断状态突变，确保游戏规则绝对安全。
3. **因果事实树（Fact DAG）与态度动态变化**：
   - 当玩家出示“领主徽记”或提及“悬赏犯行踪”时，面板上的因果节点瞬间由灰变绿。
   - 守卫的态度滑动条（Hostile $\to$ Skeptical $\to$ Neutral $\to$ Friendly）伴随数值与动画平滑过渡。
4. **底层性能状态**：展示 InvalidationBox 命中率、DrawCall 统计与帧耗时（120 FPS）。

### 4.3 2 分钟实机演示视频分镜设计
- **0:00 - 0:30【实机交互切片】**：玩家操控角色漫步至城门，准星对准守卫，`[E]` 键呼出过肩交互，发起常规盘查交涉，展示流畅的流式文字与 NPC 动作反馈。
- **0:30 - 1:15【反幻觉与规则拦截深度证明】**：镜头聚焦右侧【Causal Telemetry HUD】。输入越界作弊文本，展示 BNF 掩码如何拦截非法 token，单写者如何回滚事务，NPC 呈现警戒姿态。
- **1:15 - 1:45【客户端性能剖析】**：调出 Unreal Insights 抓帧数据与 Slate 统计，证明高频流式更新下 UI 渲染零 Tick 开销，内存占用极低。
- **1:45 - 2:00【C++ 架构图复盘】**：展示清晰解耦的模块依赖图，收尾点题。

---

## 五. 提请专家透彻分析与裁决的核心议题（决策清单）

请审阅专家针对以下 4 个关键工程议题进行诊断并给出明确指示，以便指导后续执行：

### 议题 1：语义推理驱动管线的落地方案
在最终实机 Demo 中，驱动 NPC 对话和 5 槽位解析的底层方案应采用哪种？
- **方案 1A（本地纯规则快速打桩 Mock - 确定性最高）**：
  在 C++ 中预置 10~15 组典型的语义意图模板与槽位分支。优点是零外部依赖、响应延迟恒定在 5ms 以内，无网络断网风险，演示视频录制 100% 稳定；面试时重点讲“客户端接收到意图后的规则校验与渲染对齐架构”。
- **方案 1B（本地混合轻量 ONNX / 嵌入式 SLM）**：
  在客户端进程内加载一个极轻量的本地小型 NLP 分类模型提取意图。
- **方案 1C（接入真实云端 LLM API）[历史方案 · 2026-11-26 已收敛]**：
  早期构想自由打字 + SSE 流式传输；**现行 Phase 2 裁定**：前端禁用自由打字，改为通用筹码组合盘；因 AI 零直出自由台词，SSE 断流已正式归档，线上采用标准异步 `IHttpRequest` 第三方大模型 API（+ `0.6s~0.8s` NPC 沉思动作掩盖延迟）+ 本地 Mock（`cw.Semantic.UseMock 0/1`）。

### 议题 2：交互呈现与相机系统风格
进入交涉时，视口体验的倾向选择：
- **方案 2A（现代 3D 动作 RPG 沉浸式：推荐）**：
  按 E 键后，玩家输入临时锁定，相机平滑过渡为类似《巫师3》《博德之门3》的过肩特写视角（Over-The-Shoulder），NPC 转向玩家，突出角色微表情与动作。
- **方案 2B（非阻断式开放世界风格）**：
  类似《荒野大镖客2》或开放世界探索，玩家不需要被定身，头顶弹出交互气泡，玩家可边走边交互。

### 议题 3：Causal Telemetry HUD 监视器的渲染技术选型
右侧面向面试官展示的核心看板采用什么技术承载：
- **方案 3A（纯 UMG + InvalidationBox 现代化面板：推荐）**：
  沿用当前战役三落地的 UMG 架构，设计为科幻/拟态半透明看板。与游戏同属一套渲染管线，视觉表现力最强，且本身就是 UMG 优化能力的绝佳佐证。
- **方案 3B（ImGui 调试悬浮窗）**：
  接入 Unreal ImGui 插件，纯代码写 UI。极具极客/引擎底层风格，开发快，但视觉上缺乏“成品游戏”的精致感。

### 4. 阶段拆解与里程碑建议
为了让学生在后续开发中有清晰的“参与感”与“正反馈”，建议后续任务应拆分为几个阶段？每个阶段交付的“在编辑器里可验证的最小闭环”应该是什么？

---

## 六. 专家审议裁决与沙盒架构升级决议

2026 年 11 月 24 日，技术评审专家针对第五节提出的核心议题完成了深度技术穿透与裁决，并据此将测试场景从“单点看门人”全面升维为“高密度微型系统沙盒”，核心决议与架构定调如下：

### 6.1 四大核心议题的最终裁决

| 决策议题 | 最终裁决方案 | 核心工程理由与架构定调 |
| :--- | :--- | :--- |
| **议题 1：语义推理管线** | **双轨架构：云端标准异步 LLM API（含 `0.6s~0.8s` 沉思延迟掩盖）为主，本地确定性 Mock 为测试基座** | • 否决本地 0.5B ONNX/SLM（避免现阶段显存争抢与集成成本；当前本地硬件暂不承担端侧推理，云端延迟由 `0.6s~0.8s` NPC 沉思动作自然遮掩）；<br>• 2026-11-26 Phase 2 裁定：因运行时彻底零自由台词输出，**原“SSE 首行文本断流熔断”已正式归档**，线上改为标准异步 `IHttpRequest` + `CancelRequest()` + 本地确定性 Action Gate；<br>• 通过 CVar `cw.Semantic.UseMock 0/1` 运行时秒切。 |
| **议题 2：交互与相机系统** | **采用 2A（轻量化过肩特写沉浸视角）** | • 规避复杂 Sequencer 轨道成本，在 NPC 侧前方挂载固定 `DialogueCameraAnchor`，通过 `SetViewTargetWithBlend` 0.35s 快速实现；<br>• 自然展示 Enhanced Input 优先级切换与 NPC 面向插值，屏幕右侧留白给 Telemetry HUD。 |
| **议题 3：Telemetry HUD 选型** | **采用 3A（纯 UMG + InvalidationBox 动静分离架构）** | • 复用战役三已建立的 `CWUserWidget` 架构，作为对 UE Slate 渲染优化掌控力的最强背书；<br>• 严格实施**动静分离**：低频 Fact DAG 走失效缓存，高频流式与帧率设为 `Volatile`。 |
| **议题 4：工期与推进节奏** | **研发收敛为紧凑三步式（Step 1 ~ Step 3），留出 4~6 周面试复习** | • 必须杜绝“无休止做 Demo 挤压面试复习”的陷阱；<br>• Step 1~3 均以可实机操作与自动化回归验真的最小闭环为 DoD；压缩版《黑盐修道院》控制为 4 NPC / 9 物品 / 3 区。 |

---

### 6.2 测试场景升维：“北门戒严与银烛台”微型系统沙盒

为彻底消除“单守卫看起来像 if-else 对话树”的弊端，在 `L_Town` 城门及相邻暗巷内部署 **2 名 NPC + 3 个物理环境实体**，零废弃盘活全部 C++ 资产：

```
[场景实体分布]
• Guard_Greg (NPC A) ------------ 北门守卫，挂载 DA_RuleSet_Guard (严格规则集)
• Fritz (NPC B) ----------------- 暗巷黑市掮客，挂载 DA_RuleSet_BlackMarket (黑市交易规则集)
• Container_AlleyChest ---------- 暗巷宝箱，内置 Item_Silver_Candlestick (失窃银烛台)
• Interactable_NoticeBoard ------ 城门告示牌 (阅读写入世界事实)
• Actor_NorthGate --------------- 城门机关 (校验 Fact.Guard.Yielded / 钥匙 Item_GateKey，或响应 Act.Gate.Open)
• Player_Inventory -------------- 真实背包 (CWInventoryWidget，支持物品拾取/出示/丢弃/销赃)
```

**五类涌现交互验证闭环**：
1. **跨 NPC 因果传导**：在暗巷偷拿银烛台被目击（触发 `bWitnessPresent` 写悬赏）或激怒弗里茨 $\to$ 走到北门守卫格雷格面前时，守卫基于最新 `WorldState` 实时切为 `Alert` 警戒态并拒绝常规交涉。
2. **抢占式乱序与任务自愈**：跳过告示牌与前置对话，开局直接摸出银烛台或拿到手谕 $\to$ `PreemptiveFactTracker` 捕获原子事实 $\to$ `DeclarativeQuestSubsystem` 自动收束前置跑腿节点（`EJumpablePolicy::Full`），注入默认事实，无缝跃迁至核验节点。
3. **破坏性操作与路径重算**：拿到银烛台后在弗里茨处销赃（`Act.Item.Fenced` 扣除物品）或在背包丢弃 $\to$ 呈交证物分支在 DAG 中动态变灰失效，系统自动保留“伪造手谕 / 力量威慑 / 盲区潜行”三条解法。
4. **真伪凭据与谎言拆穿**：空手声称持有手谕，或出示从弗里茨处购得的 `AuthenticityTag = Forged_Low` 劣质手谕 $\to$ `AgentMind` 比对 `WorldState` 真值库失败，输出 `[T:REJECT][E:SUSPICIOUS][G:MissAuthSeal]` 当场拆穿。
5. **通用 7-Slot 异步门禁拦截（原 SSE 断流已归档）**：对守卫提交越权组合请求（如平民要求逮捕或空手欺诈） $\to$ 客户端收到通用 **7-Slot `[T][M][E][F][R][A][X]`** 后立即经硬/软双层规则门禁拦截，直接覆写为 `Verb.None` 安全拒答（原“SSE 首行台词物理断流”因零自由台词生成已归档，当前 `CancelRequest()` 用于 Esc 取消与超时熔断），保障世界状态与库存 100% 不受污染。

---

### 6.3 核心技术规范澄清与 2026-11-26 Phase 2 通用化演进修订

> **2026-11-26 Phase 2 演进校准注记**：基于多场景通用性与体量评估，后续演进已明确收敛为 **Step 1 → Step 2 → Step 3** 三步推进：
> 1. **交互模式定案（通用筹码组合盘，严禁自由打字）**：既废除自由打字，也废除针对单人的预设按钮；前端改用 **`[通用意图] + [1~2 随身物品/世界事实筹码] + [可选目标]`**，以 **`0.6s~0.8s` NPC 沉思动画**掩盖云端 API 延迟，证明 AI 路由在高组合熵下的不可替代性；
> 2. **通用开放世界 7-Slot 协议（`[T][M][E][F][R][A][X]`）**：将偏侦探向的 `[G]` 泛化为跨领域理由码 **`[R]`（RationaleCode）**，将 `[A]` 扩展为 **9 档领域无关世界原语 `Verb.*`**（含 `GrantAccess`/`TransferItem`/`InspectTarget`/`DispatchMove`/`ModifyRelation`/`EngageHostile`/`PerformService`/`UpdateBelief`/`None`），同时覆盖商业、服务、外交、护卫调度与侦查；
> 3. **归档 SSE 文本断流 + 引入两拍演出制**：由于 AI 零直出自由台词，SSE 断流省流意义消失并正式归档，维持**标准异步第三方 HTTP API + 本地 Mock（`cw.Semantic.UseMock`）**；凡涉及寻路与物理查验的原语（如 `InspectTarget`）一律采用**两拍演出制（Beat 1 派发祈使 $\to$ 走近现场核查 $\to$ Beat 2 结算）**；压缩版《黑盐修道院》（**4 名高反差原型 NPC / 9 件多用途物品 / 3 区**）规范详见 [`黑盐修道院关卡部署规约.md`](黑盐修道院关卡部署规约.md)。

1. **槽位结构体演进对齐**：
   - **Step 1 现行源码基线**：[CWTypes.h#L523](../../Source/CausalWorld/Public/Core/CWTypes.h#L523) 中的 `FRouterOutput` 仍为 5-Slot（正开展单写者血量、HUD 下沉、AI 互斥与 `L_Town` 实机接线）；
   - **Step 2 通用开放世界 7-Slot（权威表见 [`黑盐修道院关卡部署规约.md`](黑盐修道院关卡部署规约.md) §2.2）**：
     - `[T:OutcomeTier]`：`DECISIVE`, `LEVERAGE`, `PARTIAL`, `REJECT`, `CONTRADICTORY`, `INVALID_AUTH`
     - `[M:TopicOrNode]`：声明式任务节点/通用话题 ID 或 `STAY` / `Node_None`
     - `[E:Emotion]`：`CALM`, `COOPERATIVE`, `DEFENSIVE`, `SUSPICIOUS`, `ALERT`, `FEARFUL`, `GREED`, `HOSTILE`
     - `[F:FeedbackStance]`：`F_GRANT_ACCESS`, `F_ASK_GAP`, `F_BLACKMAIL_YIELD`, `F_EXPOSE_LIE`, `F_DENY_RULE`, `F_REDIRECT_ALT`, `F_WRONG_NPC`
     - `[R:RationaleCode]`（兼容 M1 `[G]`）：通用 7 码（`R_NONE`, `R_MISSING_EVIDENCE_OR_ITEM`, `R_UNMET_PREREQUISITE`, `R_LOW_DISPOSITION`, `R_CONTRADICTS_BELIEF`, `R_INSUFFICIENT_RESOURCES`, `R_UNAUTHORIZED_ACTION`）+ 兼容 M1 6 码（`G_MISS_*` / `G_REASON_*`）
     - `[A:WorldVerb]`：9 档通用原语（`Verb.None` / `GrantAccess` / `TransferItem` / `InspectTarget` / `DispatchMove` / `ModifyRelation` / `EngageHostile` / `PerformService` / `UpdateBelief`）
     - `[X:TargetID]`：场景合法实体白名单（`NPC_*` / `Gate_*` / `Zone_*` / `Item_*` / `Container_*` / `None`）
2. **术语严谨性与大厂面试防御**：
   - 客户端规则校验在学术上属于 **Deterministic Action Gate（确定性动作门禁）**，演示与面试中统一表述为“前置 Structured Schema 约束 + 后置确定性动作门禁 + 两拍物理核查”纵深防御；
   - 明确 **Shared Core（逻辑核与表现解耦）** 定位：`Simulation/`、`Interaction/`、`Dialogue/` 纯 C++ 核心在当前单机演示中由客户端权威运行，在网游场景下可 100% 无缝下沉至专用服务器（DS）。

---

## 七. 三步式演进落地任务书（M1 基础闭环 + Step 1 ~ Step 3）

| 阶段 / 里程碑 | 核心攻坚目标 | 具体工程任务拆解 | 编辑器与无头双闭环验收标准（DoD） |
| :--- | :--- | :--- | :--- |
| **M1 + Step 1（基座巩固与因果实机接线）**<br>**✅ 已完成并通过双闭环验真（2026-11-26）** | 闭合视口断层，清偿 P3 架构技术债并接通 `L_Town` 因果核心与双设备编译 | **M1 舞台**：Enhanced Input 类接入 + 0.35s 过肩特写 + `CWInteractableActor`（宝箱/告示牌/北门钥匙开门）+ 4 阶段蹲伏 + 111 Native Tags + `Find-Or-Spawn`；<br>**Step 1 整改**：`WorldSimulation` 统一单写者血量、`InteractionFlowDispatcher` 承接 HUD/对白业务、`ACWAIController` BT/Tick 互斥与单移动管线 `MoveNPCTowards`、`PreemptiveFactTracker`/`DeclarativeQuestSubsystem`/`AgentMind` 实机接线与北门拒马碰撞停用（`RetractNorthGateBarriers`）及潜行撬锁；<br>**双设备隔离**：批处理自动探测 + `CausalWorldEditor.Target.cs` 条件禁用缺失 `EngineWire` + Device B AutoSDK（`UE_SDKS_ROOT`）挂载 VS2022 MSVC 14.44。 | Device B 实测：`Build.bat` 全量编过（53/53 `BUILD_EXIT=0`）、`Run_Immersion_Benchmark.bat` **14/14 Suites PASS**（`2026.11.26-08.54.53`）、`Run_Sandbox_Probe.bat` 9 机位实机截图闭环通过；A 机 `.uproject` 零改动。 |
| **Step 2（通用 7-Slot + 异步双轨 + 压缩版修道院）**<br>**⬜ 待开工** | 废除自由打字与预设专人按钮，落地通用开放世界 7-Slot、双层认知隔离、两拍 BT 与通用筹码组合盘 | **S2-1**：升级 `CWTypes.h` 至**通用开放世界 7-Slot `[T][M][E][F][R][A][X]`**（`[R]` 跨领域理由码 + 9 档 `Verb.*` 原语），扩展 `WorldState` 支持 `WorldTruth` vs `NPCBeliefs`、`4x4 RelationMatrix` 与 `PlantItem`；<br>**S2-2**：实现 `ISemanticProvider`（**标准异步 HTTP 第三方大模型 API + 本地 Mock，`cw.Semantic.UseMock 0/1`**；**原 SSE 首行台词断流已归档**，以 **`0.6s~0.8s` NPC 沉思动作**掩盖延迟并支持 `Esc`/`CancelRequest()` 取消）；<br>**S2-3**：实现 `CWActionRuleSetDataAsset` 与硬/软双层 `ActionValidator` 门禁（越权提案直接覆写为 `Verb.None` 安全拒答）；<br>**S2-4**：落地**无自由打字的通用筹码组合盘（`[通用意图]+[1~2筹码]+[可选目标]`）**、门禁后置三表台词组装器（`DT_EntityDisplayNames`/`L1`/`L2`）与**两拍演出制 BT**（`InspectTarget` / `DispatchMove` / `EngageHostile`），部署压缩版 **4 NPC / 9 物品 / 3 区**《黑盐修道院》（`L_MirehavenAbbey`）。 | 在《黑盐修道院》跑通 TC-01~TC-15：验证通用组合投喂、两拍物理栽赃+实机搜身、软认知伪证欺骗与冲突拆穿、$4\times 4$ 阵营火并，以及越权指令被门禁拦截为 `Verb.None`、库存与城门绝不误改。 |
| **Step 3（3D 表现、动静分离 HUD 与扩测成片）**<br>**⬜ 待开工** | 将后台 7-Slot 因果、双层认知与门禁拦截转化为直观可视化反馈并完成性能验收 | **S3-1**：情绪姿态与 `[A][X]` 动作驱动 NPC 3D 表现 + 一键沙盒快照重置；<br>**S3-2**：构建右侧半透明 `CWCausalTelemetryWidget`（`UInvalidationBox` 动静分离展示 7-Slot 矩阵、门禁拦截爆红条、`NPCBeliefs` vs `WorldTruth`、`4x4 RelationMatrix`，高频帧率/延迟设 Volatile）；<br>**S3-3**：异常防御（Esc 撤回/弱网自动回退 Mock/畸形降级）、扩展自动化测试 **Suite 15~17** 覆盖 TC-01~TC-15 与零 Tick 验证、Unreal Insights 抓帧与 2 分钟 1080P/60FPS 演示成片。 | 交互无需看 Output Log，凭 NPC 两拍动作与右侧 Telemetry HUD 即看清因果与拦截链；Suite 1~17 全部 100% PASS。 |

> **M1-1 输入实现口径（校准）**：`DefaultInput.ini` 已将 `DefaultPlayerInputClass` / `DefaultInputComponentClass` 设为 Enhanced Input 类，但键位实际仍由 `+ActionMappings`（Legacy）与 `CWCharacter` 内的 `BindKey`（`I`/`C`/`CapsLock`/`[`/`]`/`F9`）驱动，**尚未创建任何 `InputAction`/`InputMappingContext` 资产**。对外表述应写“输入层已切至 Enhanced Input 类，映射仍为 Legacy 兼容路径”。

---
*交接与规划已全面闭环定型。*

