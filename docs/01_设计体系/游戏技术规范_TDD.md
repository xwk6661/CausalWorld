# 框架设计文档：USP 语义路由与声明式任务框架技术规范

> **文档版本**：v2.6-Formal Spec (High-Reliability Hybrid Engine Architecture)  
> **v2.6 变更摘要（2026-11-22，战略升维定案）**：全面对齐大厂客户端求职标准与高可靠性混合架构：① 动作系统极简收敛纯徒手（直拳/勾拳/飞踢连招、霸体蓄力拳、升龙战技），开局首击 100% 直拳，彻底剥离物理武器网格体依附与挥剑残留，解耦指南见 [`../02_工程执行/武器系统剥离与重新装载指南.md`](../02_工程执行/武器系统剥离与重新装载指南.md)；② 潜行动画重构为纯空手自然半蹲待机与下潜行走，原地静止快播过渡蒙太奇（0.5s/0.8s），移动平滑 crossfade；③ 确立后续三大战役（TaskGraph 异步双缓冲、因果单写者仲裁、现代 UMG/CommonUI 与局域网网络同步），详见 [`../02_工程执行/客户端架构演进与大厂求职战略纲要.md`](../02_工程执行/客户端架构演进与大厂求职战略纲要.md)；④ 自动化基准测试 14/14 Suites（含 14.6 纯空手判定与 14.7 加点/演出）100% 全部通过。  
> **v2.5 变更摘要（2026-10-30，历史定案）**：全面吸收评审专家意见并固化三大基石：① 确立 Windows PC 单机定位，小模型前向首选 DirectML/CUDA GPU 加速（时延 15～30ms，常驻显存 ~300MB），彻底摆脱纯 CPU 线程挤占；② 推行 GameThread 零阻塞的异步延迟隐藏契约（NPC 0.6s～1.0s 审视思索动画，600ms 软超时过渡微表情，1500ms 硬超时无损降级）；③ 修复 HW-OOD-00093 硬失败：实施契约感知型动态 BNF State 2 校验（探查候选契约是否接纳伪证，禁止静态硬编码互斥，保留双重伪证对质合法路径）；④ 台词段 B 实行 EntityItem（实物）与 EventFact（事实）双轨语法分离（全系统 294 条片段），段 C 引入会话内口癖防疲劳冷却；⑤ 数值侧增设 `LeveragePower` (+15/+25/+35) 与把柄保底保护机制（$\Delta < -20$ 柔性降级为 PARTIAL 引导，禁止惩罚性暴毙）；⑥ 先斩后奏 Full 跳步引入 `OnSkippedDefaultStateMutation` 补齐默认世界状态。  
> **保密级别**：工程技术规范（内部研发）
> **目标读者**：Unreal Engine C++ 客户端架构师、AI 算法工程师、工具链开发、自动化 CI Agent  
> **核心定位**：系统架构蓝图、工程数据结构、算法协议、通信接口与测试验收准则（Single Source of Truth，唯一工程技术信源）

> ## 现行战略升维与实施口径（2026-11-22）
> 1. **核心架构升维**：本项目现行主线已全面升级为**《基于 UE5 C++ 的高可靠性因果决策与动作战斗混合引擎底座》**，技术演进与大厂客户端考核标准详见 [`../02_工程执行/客户端架构演进与大厂求职战略纲要.md`](../02_工程执行/客户端架构演进与大厂求职战略纲要.md)。
> 2. **0.5B 语义路由真实状态**：离线 POC 已封存，运行时未集成；当前通过 `AgentMind.cpp` 确定性规则路由保障 0 开销运行。后续工程重心为 TaskGraph 异步双缓冲调度与运行时因果仲裁。
> 3. **动作系统纯徒手收敛**：彻底解耦物理外挂武器，锁定 Manny 纯徒手格斗与解剖学扫掠（开局首击 100% 触发直拳连招无单手剑挥击残留），多武器数据资产作为备用库保留（详见 [`../02_工程执行/武器系统剥离与重新装载指南.md`](../02_工程执行/武器系统剥离与重新装载指南.md)）。
> 4. **潜行动画重构**：绑定自然空手半蹲待机与空手下潜行走，原地静止快播过渡蒙太奇（0.5s/0.8s），移动平滑 crossfade。
> 5. **全量无头回归验证**：自动化基准测试 14/14 Suites（涵盖 Suite 14.6 纯空手判定与 14.7 加点/演出）100% 全部通过。  
> **v2.4 变更摘要（2026-10-24，勘误）**：修复 W1 发现 #2——§5.4 用例一路径 B 的预期输出 `LEVERAGE + MISS_AUTH_SEAL` 在 §3.3 State 9 原规则三下掩码不可达的自相矛盾。处置：**放宽 State 9**，`LEVERAGE` 档额外开放 `MISS_IDENTITY_LINK | MISS_LETHAL_STATE | MISS_AUTH_SEAL`（`DECISIVE` 仍维持仅 NONE|REASON_*），保留"方向正确但差实锤时仍告知玩家缺什么"的精准探索引导能力（对齐 GDD §4.3 语义）；§5.4-1B 加注合法性说明。数据侧 `gen_dataset.py` 的合法性断言已同步，已封存数据经复核无需重生成。  
> **v2.4 变更摘要（2026-10-24，勘误）**：修复 W1 发现 #2——§5.4 用例一路径 B 的预期输出 `LEVERAGE + MISS_AUTH_SEAL` 在 §3.3 State 9 原规则三下掩码不可达的自相矛盾。处置：**放宽 State 9**，`LEVERAGE` 档额外开放 `MISS_IDENTITY_LINK | MISS_LETHAL_STATE | MISS_AUTH_SEAL`（`DECISIVE` 仍维持仅 NONE|REASON_*），保留"方向正确但差实锤时仍告知玩家缺什么"的精准探索引导能力（对齐 GDD §4.3 语义）；§5.4-1B 加注合法性说明。数据侧 `gen_dataset.py` 的合法性断言已同步，已封存数据经复核无需重生成。  
> **v2.3 变更摘要（2026-10-24，勘误）**：依据 0.5B POC W1 实测（TODO 1.2 首跑，详见验证方案 §0.5 与 `workspace/reports/W1_tokenizer_budget_finding.md`）：① §1.4/§3.2/§5.4 输入 Token 标注（142/154/136）系**未经实测的估计值**，修正为扩展词表实测 **170/166/104**（原版分词器 248/234/163，其中两条超 220 硬上限）；② §3.3 输出示例 14 Tokens 修正为扩展词表实测 **15 Tokens**（原版 26～29），并显式确立**词表扩展（五槽枚举值 + 槽标记 + 输入 DSL 片段，共约 74 token）为 Token 预算成立的前提**；③ 输入预算口径由"120～180"改为"**≤180 目标、硬上限 220**"（实测下探 104，下限无工程意义，删除承诺性下限）；④ §4.3 SFT 规范补词表扩展与 `resize_token_embeddings` 步骤。  
> **v2.2 变更摘要（2026-10-23）**：① 对齐五槽封闭枚举基数（E=6 / F=6 / G=7），重算台词配置量与压缩比；② 契约结构体补齐谓词树，解决 DSL 表达能力缺口；③ 防 S/L 种子剔除筹码掩码，堵住"增删筹码重掷"漏洞；④ 台词装配改为局部情绪变量，避免污染已派发的行为包；⑤ 标签命名规范放宽为 2～4 级，与既有标签表自洽；⑥ 新增模型降级路径与门禁阈值分工；⑦ 组件更名 `USpecialStatsComponent`，消除 `USP` 缩写歧义。  
> **保密级别**：工程技术规范（内部研发）
> **目标读者**：Unreal Engine C++ 客户端架构师、AI 算法工程师、工具链开发、自动化 CI Agent  
> **核心定位**：系统架构蓝图、工程数据结构、算法协议、通信接口与测试验收准则（Single Source of Truth，唯一工程技术信源）

---

## 目录

- [第一章：系统架构总纲与工程边界协议](#第一章系统架构总纲与工程边界协议)
  - [1.0 立项三大基石与技术原则声明](#10-立项三大基石与技术原则声明)
  - [1.1 架构演进定案：“留其坚固底座，换其错位大脑”对照表](#11-架构演进定案留其坚固底座换其错位大脑对照表)
  - [1.2 系统总体拓扑图与三大分册数据流向规范](#12-系统总体拓扑图与三大分册数据流向规范)
  - [1.3 确定性规则与 0.5B 语义路由器按需分流状态机](#13-确定性规则与-05b-语义路由器按需分流状态机)
  - [1.4 运行时性能预算与硬件分级承诺表](#14-运行时性能预算与硬件分级承诺表)
- [第二章：第一分册——RPG 核心规则底座与声明式任务子系统](#第二章第一分册rpg-核心规则底座与声明式任务子系统)
  - [2.1 \[模块一\] 全局静态配置、GameplayTag 树与数据表 Schema](#21-模块一-全局静态配置gameplaytag-树与数据表-schema)
  - [2.2 \[模块二\] USpecialStatsComponent 组件规范](#22-模块二-uspecialstatscomponent-组件规范)
  - [2.3 \[模块三\] USmartObjectComponent、四档警戒与先置事实捕获器](#23-模块三-usmartobjectcomponent四档警戒与先置事实捕获器)
  - [2.4 \[模块四\] 声明式任务子系统 UDeclarativeQuestSubsystem](#24-模块四-声明式任务子系统-udeclarativequestsubsystem)
  - [2.5 \[模块五\] 三区段检定与统一对话交互系统](#25-模块五-三区段检定与统一对话交互系统)
- [第三章：第二分册与表现层——微图谱编码、极速推理与行为包调度](#第三章第二分册与表现层微图谱编码极速推理与行为包调度)
  - [3.1 \[模块六\] 任务节点跃迁仲裁、双轨台词同步与行为包调度](#31-模块六-任务节点跃迁仲裁双轨台词同步与行为包调度)
  - [3.2 \[模块七\] 语境裁剪器与去具象化标签微图谱 DSL 编码规范](#32-模块七-语境裁剪器与去具象化标签微图谱-dsl-编码规范)
  - [3.3 \[模块八\] ONNX Runtime C++ 异步推理与 10 状态动态 BNF 掩码引擎](#33-模块八-onnx-runtime-c-异步推理与-10-状态动态-bnf-掩码引擎)
- [第四章：离线数据生产管线与 70B → 0.5B 知识蒸馏规范](#第四章离线数据生产管线与-70b--05b-知识蒸馏规范)
  - [4.1 25,000 条结构化标签高熵样本分布生成规范](#41-25000-条结构化标签高熵样本分布生成规范)
  - [4.2 70B 教师模型慢思考 Prompt 与软标签蒸馏策略](#42-70b-教师模型慢思考-prompt-与软标签蒸馏策略)
  - [4.3 Qwen2.5-0.5B SFT 训练、量化与线上遥测进化闭环](#43-qwen25-05b-sft-训练量化与线上遥测进化闭环)
- [第五章：扩展性工程边界与里程碑验收门禁 (TODO & CI Spec)](#第五章扩展性工程边界与里程碑验收门禁-todo--ci-spec)
  - [5.1 研发扩展期模块改动/免改动契约边界表](#51-研发扩展期模块改动免改动契约边界表)
  - [5.2 第一阶段：自动化数值验算、分词器预算校验与并发压测](#52-第一阶段自动化数值验算分词器预算校验与并发压测)
  - [5.3 第二阶段 (Milestone-0)：五大核心算法门禁与灰盒测试标准](#53-第二阶段-milestone-0五大核心算法门禁与灰盒测试标准)
  - [5.4 端到端集成测试用例规约 (Integration Test Cases)](#54-端到端集成测试用例规约-integration-test-cases)

---

# 第一章：系统架构总纲与工程边界协议

## 1.0 立项三大基石与技术原则声明

在阅读与执行本工程规范前，开发团队与架构评审必须在思想与工程边界层面对齐三大立项基石：

1. **游戏性与沉浸体验第一（Game-First Principle）**：
   本项目本质是一个具有创新交互机制的开放世界 RPG 游戏，而非学术研究或大厂企业级重型软件基建。切忌脱离游戏语境过度站在纯软件工程形式主义或微服务拆分的角度对其苛责。一切技术选型、架构分层与算法约束的唯一目的，是服务于玩家在开放世界中的探索自由度、叙事交互张力与心流反馈。
2. **独立开发者验证原型定位（Solo Dev & Exploratory Testbed）**：
   本项目定位于由独立开发者全栈实现的测试与验证原型（Testbed & Playable Prototype），旨在验证“0.5B 本地小模型驱动开放世界通用语义交互与任务流”这一核心创新思路的可行性、表现力与商业游戏性价值。文档架构的完备性与数学严密性，核心目的是**为单人全栈开发提供清晰的施工护栏，扫清逻辑死锁与状态遗漏，避免后续迭代推倒重来**，而非追求 3A 大厂层级官僚化流程。
3. **专注 Windows PC 单机环境（Windows Standalone Platform Only）**：
   研发与运行环境 100% 聚焦于现代主流 Windows PC 单机平台，依托本地现代 GPU 算力（DirectML / CUDA）。多人网络同步、移动端与主机平台（PS5/Xbox）移植等跨平台约束完全不在本阶段考虑范围内。

## 1.1 架构演进定案：“留其坚固底座，换其错位大脑”对照表

本系统面向高自由度、强叙事与系统化机制驱动的开放世界 CRPG。为了解决传统穷举状态机导致的内容爆炸与纯生成式大模型导致的推理不可控问题，确立以下演进对照规范：

| 架构维度 | 历史方案（物理沙盒微规划取向，已废弃） | 本规范（USP 标签路由与声明式状态机） | 工程收益与依据 |
| :--- | :--- | :--- | :--- |
| **小模型核心定位** | 实时生成 1～3 步底层肢体原子动作（`Goto/Interact/Equip/Attack`） | **去具象化的“多维原子标签与关系契约路由器”**，仅在多实体关系/跨阶层博弈/复合状态合流时按需唤醒 | 单标签交互 100% 交还原生 `GameplayTagQuery`；模型仅处理多维关系蕴含，杜绝算力浪费与具象名词过拟合 |
| **任务与状态管理** | 缺失显式任务状态机，仅靠视野警戒与瞬时刺激驱动孤立物理反应 | 引入 **声明式任务图谱（Declarative Quest Graph）**，基于 **结构化谓词准入契约 DSL**（废除自然语言句子契约） | 策划无需手工连线 $C_N^K$ 条跳转边，也无需编写自然语言句子，直接通过结构化标签谓词将规模由 $O(N^2)$ 降维至 $O(N)$ |
| **广义状态与凭证机制** | 仅作为通道三的数值减免项（直接涉案减 100，越级减 15） | 升华为 **五维原子标签载荷系统（USP Tag-Tuple）**，覆盖世界行为事实（`WorldFact`）、系统状态与实物属性组合 | 彻底摆脱“侦探破案剧本道具”局限，通用于开放世界阵营外交、阶层施压、复合属性平替与先斩后奏跳步 |
| **跨阶段交互** | 不支持（仅支持物理追击/搜寻的 `[RELAY]` 枚举接力） | 原生支持 **结构化契约广播与跨阶段跃迁（Cross-Stage Preemptive Jump）** | 玩家跳步先斩后奏时，模型自动识别并对齐下游节点，底层自动收束清理中间态 |
| **底层动作与潜行** | 耗费大量规则构建擦边潜行公式、两级 `BanMask` 堵门拉黑与 8 个原子动词 | 100% 交还 UE 原生行为树、NavMesh、Perception、SmartObject 与巧手/洞察对抗检定 | 释放工程复杂度，保证底层移动、战斗、搜身与寻路的工业级确定性与 60fps 帧率 |
| **保留的核心资产** | SPECIAL 派生、双层记忆、三区段博弈（含 $\times 10$ 归一化与防 S/L 种子）、四段式台词字典 | **100% 完整继承并深化为标准 C++ 规则组件、矩阵受控拼装与无锁运行时** | 桌面 RPG 数值深度与端侧 0.5B 模型（5～12 ms）零幻觉极速响应无缝结合 |

---

## 1.2 系统总体拓扑图与三大分册数据流向规范

系统分为 **第一分册（RPG 核心规则底座层）**、**第二分册（微图谱与推理层）**、**表现与执行层** 三大分册：

```mermaid
flowchart TD
    classDef base fill:#1E222B,stroke:#4A5568,stroke-width:1.5px,color:#E2E8F0;
    classDef questLayer fill:#2D1B2E,stroke:#D53F8C,stroke-width:2px,color:#FBB6CE;
    classDef aiLayer fill:#14171F,stroke:#3182CE,stroke-width:2px,color:#63B3ED;
    classDef execLayer fill:#1A202C,stroke:#38A169,stroke-width:1.5px,color:#9AE6B4;

    subgraph Vol1["第一分册：基于 SPECIAL 与原子标签载荷的 RPG 核心底座"]
        M1["<b>[模块一] 全局静态配置、GameplayTag 树与数据表 Schema</b><br/>• DT_SemanticPayloads / DT_QuestNodeContracts<br/>• DT_EquivalenceRules (等价类规则) / DT_CompositionalDialogues"]
        M2["<b>[模块二] USpecialStatsComponent</b><br/>• SPECIAL 属性派生基线 / FSemanticEntry 原子标签容器<br/>• 2格 AnchorLedger (行为包绑定) + 3格 RecentWindow<br/>• 恩怨结案归档钩子 (沉淀为全局只读 WorldFact)"]
        M3["<b>[模块三] USmartObjectComponent 与先置事实捕获器</b><br/>• 原生单标签匹配器 (TryExecuteNativeTagInteraction)<br/>• UPreemptiveFactTracker 去具象化先置行为广播<br/>• UE 原生四档警戒状态机 (0 模型算力开销)"]
        M4["<b>[模块四] UDeclarativeQuestSubsystem 与 UTagMatcher</b><br/>• 确定性标签匹配器 (UTagMatcher)：精确/继承/等价类<br/>• 候选池三级筛选算法与无交集短路驳回<br/>• Auto-Skip & Cleanup Hooks 中间态自动收束"]
        M5["<b>[模块五] 三区段临界博弈与统一对话子系统</b><br/>• CommonUI 垂直列表 + 脉冲呼吸角标引导 (0 模型)<br/>• 情境姿态破防修正 (ContextualBreakthroughMod)<br/>• 渐进怀疑状态机 (FSuspicionAccumulator) 与阵营警戒"]
    end

    subgraph Vol2["第二分册：微图谱编码与 0.5B 极速路由推理层"]
        M7["<b>[模块七] 语境裁剪器与去具象化微图谱 DSL 控制器</b><br/>• 实体关系动态脱敏映射 (Entity De-lexicalization Mapper)<br/>• 歧义候选节点 Top-3 截断与 STAY 别名映射<br/>• 五段式微图谱 DSL 编码 (输入预算 ≤180 Tokens, 硬上限 220)"]
        M8["<b>[模块八] ONNX Runtime C++ 异步推理与动态 BNF 掩码</b><br/>• Qwen2.5-0.5B INT4/INT8 常驻 (显存≤350MB)<br/>• 5槽紧凑定长指令解码 [T:..][M:..][E:..][F:..][G:..] (12~16 Tokens)<br/>• 10状态动态 BNF 状态机 + Softmax 不确定性回退护栏"]
    end

    subgraph Vol3["表现与执行层：状态跃迁、台词装配与行为包调度"]
        M6["<b>[模块六] 任务节点跃迁仲裁、双轨台词同步与行为包调度</b><br/>• 状态跃迁与资产交割事务执行器<br/>• 双轨受控台词器 (DedicatedDialogueID 覆写 + 三维矩阵查表)<br/>• UBTPackageDispatcher 原生行为树包调度器"]
    end

    %% 数据流向
    M1 -->|只读配置/契约模板/等价类规则| M2 & M4 & M5
    M3 -->|单维交互直接放行 (0 AI) / 先置事实广播| M2 & M4
    M2 & M4 -->|角色诉求/双层记忆/候选节点池| M5 & M4
    M5 -->|通道三投递 USP 复合载荷| M4
    M4 -->|静态命中/等价类覆盖直接结算 (0 AI)| M6
    M4 -->|无交集短路驳回 (0 AI)| M6
    M4 -->|关系/状态歧义样本 (约20%)| M7
    M7 -->|异步提交去具象化微图谱 (≤180 目标, 硬上限 220)| M8
    M8 -->|5槽定长紧凑指令流 [T][M][E][F][G] (12~16 Tokens)| M7
    M7 -->|反序列化结构体 (NodeID, Tier, Emotion, Feedback, GapReason)| M5 & M6
    M5 -->|TIER=LEVERAGE 注入修正重塑门槛并完成临界检定| M6
    M6 -->|驱动跨阶段跃迁/扣缴凭证/归档恩怨/调度行为包| M2 & M4

    class M1,M2,M3,M5 base;
    class M4,M7 questLayer;
    class M8 aiLayer;
    class M6 execLayer;
```

---

## 1.3 确定性规则与 0.5B 语义路由器按需分流状态机

为严格管控客户端主线程帧时间与计算资源，确立以下分流逻辑：

```mermaid
flowchart TD
    Start["玩家触发交互事件 / 广播先置行为"] --> CheckInput{"交互复杂度与系统分流门禁"}
    
    CheckInput -- "通道一: 主线剧情/常规交易" --> Trad1["传统确定性脚本执行<br/>(只读读取对话表，0 模型开销)"]
    CheckInput -- "通道二: SPECIAL 属性检定 / 暗袋搜身对抗" --> Trad2["模块二 & 模块五确定性规则比对<br/>(经典数值比对与姿态破防，0 模型开销)"]
    CheckInput -- "单维功能平替 (如撬棍开门/酒精灌醉)" --> TradTag["模块三 USmartObjectComponent<br/>(UE 原生 FGameplayTagQuery 直接匹配，0 模型开销)"]
    CheckInput -- "底层巡逻/环境感知/物理战斗" --> Trad3["UE 原生 NavMesh + Perception + BT<br/>(标准行为树驱动，0 模型开销)"]
    
    CheckInput -- "通道三: 提交复合凭证 / 跨阶层把柄 / 先斩后奏事实" --> TagMatcher{"UTagMatcher 预检"}
    
    TagMatcher -- "单标签命中 / 预设等价类规则满足" --> DirectPass["免除模型推理 (0 模型开销)<br/>立即跃迁目标节点并派发行为包"]
    TagMatcher -- "标签无交集 (无管辖权)" --> RejectPass["短路驳回 (0 模型开销)<br/>直接输出 [T:REJECT][M:STAY][E:CALM][F:FB_WRONG_NPC]"]
    TagMatcher -- "存在实体关系或复合状态歧义" --> RecallGate["<b>模块七引擎前置候选召回 (Candidate Recall)</b><br/>• 按 Role/Faction/StageWindow 过滤候选节点至 ≤5 (Top-3 歧义+STAY)<br/>• 按标签交集过滤 Payload 实体至 ≤3<br/>• 组装 ≤180 Tokens 去具象化微图谱 (词表扩展, 见 §4.3)"]
    
    RecallGate --> AIRoute["<b>唤醒 0.5B 结构化标签路由器 (极速通道)</b><br/>• ONNX 极速前向 (独显 5~10ms / 核显 12~22ms)<br/>• 10 状态动态 BNF 掩码锁定定长输出"]
    
    AIRoute --> DecodeResult{"解码 5 槽定长指令 [T:..][M:..][E:..][F:..][G:..]"}
    
    DecodeResult -- "T:DECISIVE" --> DirectExec["免除检定 (T=0)，执行 JUMPABLE 仲裁<br/>• Full: 自动收束跑腿<br/>• Partial: 保留叙事锚点重写台词<br/>• Forbidden: 阻断跳步强制前置<br/>派发 UBTPackageDispatcher 行为包 + 受控台词"]
    DecodeResult -- "T:LEVERAGE" --> ModExec["注入 SemanticMod (+15~+35) 重塑门槛<br/>进入模块五【三分类筹码破防检定】并播报 [G] 原因"]
    DecodeResult -- "T:PARTIAL" --> PartialExec["维持当前节点 (STAY)<br/>根据 [G:缺失槽位码] A+B+C 正交装配精准补全引导短句"]
    DecodeResult -- "T:REJECT" --> RejectExec["维持当前节点 (STAY)<br/>根据 [G:原因码] 播报无管辖权或驳回短句，恶意意图写入 AnchorLedger"]
```

---

## 1.4 运行时性能预算与硬件分级承诺表

> **Token 预算双重口径隔离与性能实测注记（v2.5-Formal）**：
> 1. **微图谱自身净预算（Micrograph DSL Budget）**：控制在 **≤180 Tokens 目标（硬上限 220 Tokens；扩展词表实测 104～170 Tokens）**；
> 2. **送入模型整序列总预算（Full Prefill Input Length）**：包含骨架 Prompt（~330 Tokens）+ 微图谱（≤220 Tokens）+ 模板符，实测前向为 **p50 ≈ 502 Tokens / max ≈ 542 Tokens**，受控于 SFT 训练上限 `max_len = 640`；
> 3. **Windows 单机硬件路径与异步延迟隐藏定案**：针对 Windows PC 单机平台，系统首选 **DirectML / CUDA GPU 极速推理（前向耗时 15～30ms，显存常驻 ~300MB）**，彻底避免 CPU 线程饥饿；辅以 KV Cache 重导出 CPU INT4 作为低配轻薄本兜底（≤180ms）。同时实行 **0.6s～1.0s NPC 审视动作延迟隐藏** 与 **600ms 软超时 / 1500ms 硬超时** 机制。

| 性能指标 | Windows PC 主力配置（DirectML / CUDA，GTX 1650 / RTX 3060+） | 家用轻薄本 / 核显兜底（CPU INT4，Intel Iris Xe / AMD 780M / 6核CPU） | 底层工程保障与兜底机制 |
| :--- | :--- | :--- | :--- |
| **小模型常驻显存/内存** | **$\le 350\text{ MB}$ VRAM**（DirectML/CUDA 驻留） | $\le 380\text{ MB}$ 共享系统内存 | 模型专职语义路由，剥离所有多模态参数；单实例常驻。目前 INT4 为 808MB，需完成 embedding 低位宽化攻关 |
| **微图谱净输入长度** | **≤180 Tokens 目标**（硬上限 220；扩展词表实测 104～170） | **≤180 Tokens 目标**（硬上限 220；扩展词表实测 104～170） | 前置候选召回截断 Top-3 + STAY，Payload ≤ 3 项；**词表扩展（§4.3）为硬前提** |
| **整序列 Prefill 输入** | 实测 p50 ≈ 502 / max ≈ 542 Tokens (上限 640) | 实测 p50 ≈ 502 / max ≈ 542 Tokens (上限 640) | 骨架 Prompt (~330) + 微图谱 (≤220) + 模板；计算量 ~530 GFLOP |
| **输出序列长度** | **12～16 Tokens**（5 槽定长紧凑符号串，实测 15） | **12～16 Tokens**（5 槽定长紧凑符号串，实测 15） | 采用 `[T:..][M:..][E:..][F:..][G:..]` 局部索引编码，消除自然语言与长节点字符串解码开销 |
| **前向推理时延** | **15～30 ms**（DirectML GPU 首响） | **≤ 180 ms**（完成 KV Cache 重导出后的目标） | **Windows PC 优先走 DirectML/CUDA**，完全规避 CPU 线程饥饿与操作系统调度竞争 |
| **静态标签分流率** | $\ge 80\%$ 交互由静态 Tag 拦截 | $\ge 80\%$ 交互由静态 Tag 拦截 | `UTagMatcher` 亚毫秒响应，模型调用降至极低频次；待执行前置条件 3 补测验证 |
| **后台异步摊销调度** | 单次微批 $\le 10\text{ ms}$（P1/P2 队列） | 跨帧异步摊销，每帧算力 $\le 3\text{ ms}$ | 后台推演队列分摊执行，严禁前台掉帧 |
| **语法与状态合规率** | BNF 语法合规率 100%；状态机幻觉 0% | BNF 语法合规率 100%；状态机幻觉 0% | C++ 10 状态动态 BNF 掩码自回归逐 step 强制非法 Logits 为 $-\infty$ |

### 异步交互延迟隐藏契约（Async Latency Hiding Contract）

彻底废除“GameThread 同步阻塞等待模型推理”的设计：
1. **NPC 审视与思索动作遮掩（0.6s ～ 1.0s）**：
   - 交互提交后，GameThread 永不挂起，请求异步投递至后台 TaskGraph 线程；
   - NPC 立即播放战术微动作动画包（如扶眼镜、凝视信物、战术后仰、沉吟思索），0.6s～1.0s 的自然拟真反应时间完美覆盖 DirectML 15~30ms 推理，玩家体感不仅无卡顿，反而强化了 NPC 的严肃博弈感。
2. **软超时（600ms）——微表情平滑过渡**：
   - 若偶发后台计算或低配核显推理超过 600ms，NPC 自动平滑过渡至二级思索细节动作（如皱眉、轻哼、敲击桌面），无缝衔接动画，绝不让画面静止僵死。
3. **硬超时（1500ms）——保护性无损降级**：
   - 若 1500ms 内后台推理未返回（极端系统负载或显存溢出），触发熔断超时降级；
   - 主线程自动注入安全兜底输出：`[T:PARTIAL][M:STAY][E:CALM][F:FB_04][G:MISS_IDENTITY_LINK]`；
   - NPC 播报疑惑短句（“抱歉，我一时没反应过来你的意思……”），任务状态完好无损，绝不卡死主线程或导致程序崩溃。

---

# 第二章：第一分册——RPG 核心规则底座与声明式任务子系统

## 2.1 [模块一] 全局静态配置、GameplayTag 树与数据表 Schema

### 一、 GameplayTag 核心树结构扩展

所有状态标签继承 UE 原生 `FGameplayTag`，在 `Config/Tags/GameplayTags.ini` 注册：

```ini
[GameplayTags]
; 1. 交互意图
Tag="Intent.Accuse", DevComment="指认真凶"
Tag="Intent.Confront", DevComment="当面对质"
Tag="Intent.Substitute", DevComment="交付平替"
Tag="Intent.Leverage", DevComment="把柄施压"
Tag="Intent.Endorse", DevComment="请求背书"

; 2. 四级语义完备度
Tag="Sufficiency.Decisive", DevComment="决定性完备"
Tag="Sufficiency.Leverage", DevComment="强效支撑"
Tag="Sufficiency.Partial", DevComment="局部关联"
Tag="Sufficiency.Reject", DevComment="无关驳回"

; 3. 泛化社会阶层与相对关系标签 (运行时由引擎动态注入微图谱，替代具体人名)
Tag="Rel.Self_Culprit", DevComment="凭证主体即当前交互NPC本人"
Tag="Rel.Direct_Subordinate", DevComment="当前NPC为凭证主体的直属下级"
Tag="Rel.Superior_Or_Judge", DevComment="当前NPC为凭证主体的上级或监察者"
Tag="Rel.Hostile_Rival", DevComment="当前NPC与凭证主体处于敌对/竞争关系"
Tag="Rel.Victim_Kin", DevComment="当前NPC为凭证受害者的亲属/盟友"
Tag="Rel.Unrelated", DevComment="当前NPC与凭证主体无管辖或利害关系"

; 4. 外显情绪标号
Tag="Emotion.Calm", DevComment="平静"
Tag="Emotion.Suspicious", DevComment="起疑"
Tag="Emotion.Alert", DevComment="警告"
Tag="Emotion.Panic", DevComment="惊恐"
Tag="Emotion.Greed", DevComment="贪婪"
Tag="Emotion.Rage", DevComment="暴怒"

; 5. 核心反馈语义标签
Tag="Feedback.DecisiveAccepted", DevComment="FB_01: 铁证采信_跳过前置"
Tag="Feedback.LeverageRequireCheck", DevComment="FB_02: 旁证有效_要求补检定"
Tag="Feedback.BlackmailCompromise", DevComment="FB_03: 把柄致命_妥协封口"
Tag="Feedback.WeakNeedProof", DevComment="FB_04: 证据单薄_要求实锤"
Tag="Feedback.ConfrontHostile", DevComment="FB_05: 当面揭穿_敌对反扑"
Tag="Feedback.WrongJurisdiction", DevComment="FB_WRONG_NPC: 无关管辖_建议转交"

; 6. 第 5 槽：逻辑缺失与裁决原因标签 (GapOrReasonTag，对应输出槽 [G:..])
Tag="GapReason.None", DevComment="G:NONE - 逻辑完备无需额外解释，直接执行行为包"
Tag="GapReason.MissIdentityLink", DevComment="G:MISS_IDENTITY_LINK - 证实事件但缺少指向具体责任人的绑定"
Tag="GapReason.MissLethalState", DevComment="G:MISS_LETHAL_STATE - 证实物品归属但缺少目标死亡/销毁状态证明"
Tag="GapReason.MissAuthSeal", DevComment="G:MISS_AUTH_SEAL - 方向正确但缺少签名/印章/原件效力"
Tag="GapReason.RankFear", DevComment="G:REASON_RANK_FEAR - 因忌惮凭证所涉上级权势而妥协放行"
Tag="GapReason.SelfGuilt", DevComment="G:REASON_SELF_GUILT - 因自身涉案把柄被抓而惊慌妥协"
Tag="GapReason.NoJurisdiction", DevComment="G:REASON_NO_JURISDICTION - 跨阵营或非职责管辖范围"
```

### 二、 数据表 Schema 定义

数据表统一收敛至 `Content/DataTables/`：

1. **`DT_SemanticPayloads`（结构化原子标签载荷表）**：
   - `PayloadTag` (`FGameplayTag`): 唯一标识。
   - `DisplayName` (`FText`): 本地化 UI 显示名称（仅用于前端展示与台词槽位填空，**不输入给 AI**）。
   - `NativeFuncTags` (`FGameplayTagContainer`): 供模块三 `USmartObjectComponent` 进行 0 AI 原生单维匹配的功能标签（如 `Tool.Pry`、`Consumable.Alcohol`）。
   - `AtomicTuple` (`FPayloadAtomicTuple`): 五维原子属性标签组（替代原自然语言描述）。
2. **`DT_QuestNodeContracts`（结构化任务节点契约表）**：
   - 包含节点 ID、阶段窗口、绑定的专用台词 ID；
   - `JumpablePolicy` (`EJumpablePolicy`): 节点跨阶段跃迁策略（`Full` 整段跳过 / `Partial` 保留叙事锚点重写原由 / `Forbidden` 强制插入禁止跳步）；
   - `AnchorRewriteDialogueID` (`FName`): 当 `JumpablePolicy == Partial` 时用于接续叙事的专属重写台词 ID；
   - `ContractDSL` (`FStructuredContractDSL`): 结构化准入契约谓词表达式；
   - `NodeHintText` (`FText`): 用于填充引导台词的静态文本字段（如*“去内室找找有没有亲笔签名的字据”*）。
3. **`DT_EquivalenceRules`（等价类规则表）**：
   - 记录经线上遥测沉淀固化的标签等价关系（如 `[Gear.Personal] + [State.Bloodstained] == Evidence.Death`），供 `UTagMatcher` 直接查表放行。
4. **`DT_CompositionalDialogues`（正交三段式受控台词字典体系，彻底消灭乘法爆炸）**：
   - **`DT_DialogueFragments_Prefix`（段 A·态度前缀表）**：
     - 主键：`(VoiceArchetypeTag, EmotionTag [E])`；
     - 字段：`PrefixText`（如 *“（手按在枪套上，冷笑一声）”*）；配置量约 30 × 6 = 180 条；
   - **`DT_DialogueFragments_Core`（段 B·逻辑回应表）**：
     - 主键：`(FeedbackTag [F], GapReasonTag [G], PayloadForm)`，双轨语法分离：
       - `EntityItem` 实物道具轨（如 *“你递交的这件{SubmittedItem}……”*）
       - `EventFact` 事实线索轨（如 *“你提到的关于{SubmittedItem}这件事……”*）
     - 字段：`CoreTemplate`（包含 `{SubmittedItem}` 与 `{NodeHintText}` 占位符受控插值）；配置量 6 × 7 × 2 = 84 条模板，彻底消除“把事实当实物”的语法违和；
   - **`DT_DialogueFragments_Tail`（段 C·个性口癖表）**：
     - 主键：`(VoiceArchetypeTag)`；
     - 字段：`TailText`（如 *“……我劝你最好别拿这种半吊子东西糊弄我。”*）；配置量约 30 条；支持会话内口癖防疲劳冷却（Session Cooldown），单次对话不重复触发；
   - **`DT_FragCompat`（语义兼容掩码表）**：
     - 二维布尔矩阵 `(EmotionTag, FeedbackTag) -> bool bAllowed`，屏蔽语义冲突组合（如 `[E:PANIC]` 阻断 `[F:FB_01]` 抓捕宣告）。配置量仅数十条布尔值。
   - **片段总计规模**：180 + 84 + 30 = 294 条，加法正交组合覆盖海量情境，极大减轻独立开发者配表负担。

---

## 2.2 [模块二] USpecialStatsComponent 组件规范

### 一、 核心结构体定义

```cpp
#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "SpecialStatsComponent.generated.h"

// 凭证真伪枚举
UENUM(BlueprintType)
enum class EAuthenticityTag : uint8 {
    Authentic    UMETA(DisplayName = "真凭实据"),
    Forged_Low   UMETA(DisplayName = "劣质伪证/空口无凭"),
    Forged_High  UMETA(DisplayName = "高仿伪证")
};

// 凭证载荷类别
UENUM(BlueprintType)
enum class EPayloadType : uint8 {
    Item         UMETA(DisplayName = "实物道具"),
    Clue         UMETA(DisplayName = "情报线索"),
    WorldFact    UMETA(DisplayName = "既定世界事实")
};

// 五维原子属性标签组（替代原自然语言微描述）
USTRUCT(BlueprintType)
struct FPayloadAtomicTuple {
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag CategoryTag;       // CAT: 凭证类别 (如 Cat.Doc.Contract / Cat.Gear.Personal)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName SubjectEntityID;          // SUBJ: 关联主体实体 ID (组装微图谱时自动映射为相对关系标签 Rel.*)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag ActionOrEffectTag; // ACT: 涉及行为或效果 (如 Act.Crime.Trafficking / Act.Embezzle)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName ObjectEntityID;           // OBJ: 作用目标实体 ID (自动映射为相对关系标签)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag StateOrAuthTag;    // MOD: 状态与效力标记 (如 Mod.Signed_Original / Mod.State_Bloodstained)
};

// 同构凭证条目
USTRUCT(BlueprintType)
struct FSemanticEntry {
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName EntryID;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    EPayloadType PayloadType = EPayloadType::Item;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FText DisplayName; // 仅用于前端 UI 与模板槽位替换，不进入模型 Prompt

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTagContainer NativeFuncTags; // 用于引擎原生 0-AI 单标签匹配 (如 Tool.Pry, Consumable.Alcohol)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FPayloadAtomicTuple AtomicTuple; // 五维结构化原子标签组 (输入给 0.5B 路由器)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag ForgeryFlawTag; // 若为 Forged_High，记录具体结构破绽 (如 Flaw.MissingSeal)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bConcealed = false; // 贴身暗袋标记 (由原生巧手 vs 洞察确定性比对处理，0 AI 开销)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    EAuthenticityTag AuthenticityTag = EAuthenticityTag::Authentic;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 StackCount = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag QuestTag; // 轻量任务匹配标签，用于 UI 静态高亮与排序扫描

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    EPayloadForm PayloadForm = EPayloadForm::EntityItem; // 载体形态: EntityItem(实物道具) vs EventFact(既定事实/情报)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 LeveragePower = 15; // 筹码效力值: 标准(+15) / 重大(+25) / 绝密(+35)
};

// 情景记忆条目
USTRUCT(BlueprintType)
struct FMemoryEntry {
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int64 Timestamp = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName SubjectID; // 关联主体 ID

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag EventTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 Severity = 50; // 严重度：100(生死), 80(重大背叛/盗窃), 60(把柄), 50(摩擦)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName LinkedQuestID; // 关联任务 ID，用于结案沉淀

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TArray<FName> MemoryBehaviorModifiers; // 绑定的行为包修正 ID (如 Pkg_Memory_Hostile)
};
```

### 二、 数学模型：SPECIAL 派生与技能三层成长

角色当前技能值严格由 **初始基线（Base Skill） + 等级投入点（Level-up Points） + 动态修正栈（Modifier Stack）** 构成：

$$
\text{FinalSkill} = \text{Clamp}_{0}^{100}\Big(\text{BaseSkill} + \text{LevelUpPoints} + \sum \text{Modifiers}\Big)
$$

1. **初始基线（1 级角色裸值，范围 14～50）**：
   $$
   \begin{aligned}
   \text{Speech}_{\text{base}} &= 10 + (C \times 3) + (I \times 1) \\
   \text{Barter}_{\text{base}} &= 10 + (C \times 3) + (L \times 1) \\
   \text{Sneak}_{\text{base}} &= 10 + (A \times 3) + (P \times 1) \\
   \text{Lockpick}_{\text{base}} &= 10 + (P \times 2) + (A \times 2) \\
   \text{Sleight}_{\text{base}} &= 10 + (A \times 3) + (L \times 1) \\
   \text{Melee}_{\text{base}} &= 10 + (S \times 3) + (E \times 1) \\
   \text{Observation}_{\text{base}} &= 10 + (P \times 3) + (I \times 1)
   \end{aligned}
   $$
2. **等级投入点（$\text{LevelUpPoints} \in [0, 35]$）**：随角色升级分配点数。
3. **动态修正栈（$\sum \text{Modifiers} \in [0, 25]$）**：装备属性（如侦探风衣 $+5$）、临时杂志（$+10$ 持续 60 秒）、药物刺激（如 Mentats 提升 $C/I$）。

### 三、 双层情景记忆容器与结案沉淀算法

- **`AnchorLedger`（持久恩怨锚点槽，固定 2 格）**：
  - 写入逻辑：仅接收 `Severity >= 50` 的高价值事件，日常作息事件直接丢弃；
  - 淘汰策略：同主体合并取最大严重度；满载按严重度降序、同级先进先出淘汰；
  - 行为树直通：写入时同步向 `MemoryBehaviorModifiers` 注册对应的 NPC 态度行为包（如发现曾有盗窃记录，自动将警戒范围黑板参数放大 2 倍）。
- **恩怨结案归档钩子（Settlement & Archival Hook）**：
  当任务终局结算或双方和解时，调用 `ArchiveSettledMemories(QuestID)` 将活跃记忆移出，转换为全局只读世界事实 `WorldFact` 标签，释放槽位空间。

---

## 2.3 [模块三] USmartObjectComponent、四档警戒与先置事实捕获器

1. **单维功能原生匹配器（`TryExecuteNativeTagInteraction`）**：
   - 交互前优先由引擎比对 `NativeRequiredTagQuery`（如门锁要求 `Tool.Pry`，守卫口渴要求 `Consumable.Alcohol`）。若匹配成功，**100% 由 C++ 原生逻辑直接执行开锁/昏睡状态切换，严禁调用 0.5B 模型**。
2. **结构化先置行为捕获器（`UPreemptiveFactTracker`）**：
   - 监听探索阶段的玩家非法行为、击杀、清剿或伪装。自动生成结构化五维事实标签（`WorldFact`）：
   ```cpp
   FSemanticEntry PreemptiveFact;
   PreemptiveFact.EntryID = FName("Fact_Cleared_BlackrockBandits");
   PreemptiveFact.PayloadType = EPayloadType::WorldFact;
   PreemptiveFact.DisplayName = FText::FromString("已荡平黑石山匪帮营地");
   PreemptiveFact.AtomicTuple.CategoryTag = FGameplayTag::RequestGameplayTag("Cat.Fact.WorldAction");
   PreemptiveFact.AtomicTuple.SubjectEntityID = FName("Player");
   PreemptiveFact.AtomicTuple.ActionOrEffectTag = FGameplayTag::RequestGameplayTag("Act.Combat.Eliminated");
   PreemptiveFact.AtomicTuple.ObjectEntityID = FName("Faction_BlackrockBandits");
   PreemptiveFact.AtomicTuple.StateOrAuthTag = FGameplayTag::RequestGameplayTag("Mod.Verified_Fact");
   PlayerComponent->AddSemanticPayload(PreemptiveFact);
   ```
3. **原生四档警戒状态机**：
   - 由 UE 原生 `UAIPerceptionComponent` 驱动：`Hidden(0)` $\to$ `Caution(1-99)` $\to$ `Detected(100)` $\to$ `Danger(战斗)`，底层计算 0 模型开销。

---

## 2.4 [模块四] 声明式任务子系统 UDeclarativeQuestSubsystem

### 一、 核心数据结构与结构化契约 DSL

```cpp
// 节点可跳步性策略枚举（解决先斩后奏摧毁主线叙事 Bug）
UENUM(BlueprintType)
enum class EJumpablePolicy : uint8 {
    Full        UMETA(DisplayName = "常规跑腿·整段跳过"),
    Partial     UMETA(DisplayName = "叙事锚点·保留并重写原由"),
    Forbidden   UMETA(DisplayName = "不可跳步·强制前置插入")
};

// 谓词树节点：DSL Parser 的解析产物，运行时只读（v2.2 新增）
USTRUCT(BlueprintType)
struct FPredicateNode {
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag VerbTag;            // 谓词动词：Intent / ProveAct / HoldLeverage / VerifyState / ReqMod / StageReq

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag ValueTag;           // 谓词主体值，如 Crime.Trafficking / Eliminated

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag SubjectScope;       // SUBJ= 限定，统一填相对关系标签（如 Rel.Self_Culprit）

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag ObjectScope;        // OBJ= 限定，如 Rel.Victim_Kin

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bAllowAlternative = false;  // 表达 "A | B" 的或语义（如 Original | Multi_Synthesis）

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TArray<FPredicateNode> Children; // 括号分组后的子谓词，构成 AND/OR 树
};

// 结构化节点准入契约谓词 DSL（替代原自然语言祈使句）
USTRUCT(BlueprintType)
struct FStructuredContractDSL {
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTagContainer AllowedIntents; // 允许的意图，如 Intent.Accuse | Intent.Confront

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag RequiredPredicateTag;    // 核心契约谓词，如 Contract.ProveCrime / Contract.VerifyDeath

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag TargetRelationScope;     // 要求的相对关系，如 Rel.Self_Culprit / Rel.Direct_Subordinate

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag RequiredStateMod;        // 要求的状态效力，如 Mod.Signed_Original / Mod.State_Bloodstained

    // 【v2.2 新增】以上四字段仅为配表器快捷编辑视图，不是表达能力上限。
    // 完整谓词串（含 HOLD_LEVERAGE / VERIFY_STATE / 或语义 / 括号分组）由下列字段承载。
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FString RawPredicateDSL;              // 策划填写的原始谓词串，如 "[INTENT:Accuse] & [PROVE_ACT:Crime.Trafficking(OBJ=Victim)] & [REQ_MOD:Original|Multi_Synthesis]"

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    TArray<FPredicateNode> PredicateTree; // 加载期由 DSL Parser 解析生成；UTagMatcher 求值一律以本树为准
};

USTRUCT(BlueprintType)
struct FQuestCandidateNode {
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName NodeID;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FString TargetNPCID; // 支持具体 ID 或通配符 Any_NovacGuard

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FInt32Interval ValidStageRange;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    EJumpablePolicy JumpablePolicy = EJumpablePolicy::Full; // 节点跨阶段跃迁跳步策略

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName AnchorRewriteDialogueID; // 当 JumpablePolicy == Partial 时用于接续叙事的重写台词 ID

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FStructuredContractDSL ContractDSL; // 结构化准入契约 DSL

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FText NodeHintText; // PARTIAL 反馈时的方向性引导槽位文本 (填充台词模板 {NodeHintText})

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 BaseCheckDifficulty = 50;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag CheckSkillTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag BreakthroughConditionTag; // 橙色临界带针对性破防特质/姿态要求 (如 Stance.Armed)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName LinkedActionPackageID;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName DedicatedDialogueID;
};
```

### 二、 候选池三级筛选算法与 UTagMatcher 分流机制

当玩家触发通道三投递时，系统执行三级筛选算法：

1. **第一级（硬过滤）**：
   - 提取所有满足 `(TargetNPCID == CurrentNPC || TargetNPCID == CurrentNPCFactionWildcard)` 且 `ValidStageRange.Contains(CurrentStage)` 的候选节点。
2. **第二级（确定性标签匹配器 UTagMatcher 与无交集短路）**：
   - 提取凭证的标签并集与候选节点契约进行比对：
     - **精确/继承/等价类规则命中**：若凭证已满足 `DT_EquivalenceRules` 中的完全闭环，直接产出目标 `NodeID` 与 `Tier`，**0 模型开销直接跃迁**；
     - **无交集短路（无管辖权）**：若凭证标签与候选节点标签集合无任何交集（如向草药师提交贪污账本），立即短路输出 `[T:REJECT][M:STAY][E:CALM][F:FB_WRONG_NPC][G:REASON_NO_JURISDICTION]`，**0 模型开销直接驳回**；
     - **歧义样本**：若存在多主体关系判断或复合状态蕴含歧义（约占 20%），标记为待仲裁样本，流入第三级。
3. **第三级（优先级打分与 Top-3 截断）**：
   若待仲裁候选节点数 $> 3$，按以下公式打分排序并截断为 Top-3（映射为 `N1`, `N2`, `N3`，第 4 槽固定分配为 `STAY`）：
   $$
   \text{Score} = w_1 \cdot \mathbb{I}(\text{Node.QuestID} == \text{Payload.QuestID}) + w_2 \cdot \mathbb{I}(\text{Node.Intent} == \text{Player.Intent}) + w_3 \cdot \text{Proximity} + w_4 \cdot \text{TagOverlapRatio}
   $$
   （建议权重：$w_1 = 100.0, w_2 = 20.0, w_3 = 5.0, w_4 = 30.0$）。

### 三、 中间态自动收束与叙事锚点重写状态机（ExecutePreemptiveJump）

当判定匹配到下游远端目标节点（TargetNode）时，系统调用 `ExecutePreemptiveJump` 执行跨阶段跃迁。为了防止开放世界跑腿先斩后奏时破坏核心主线叙事（如雪漫城领主召见、龙袭突发），算法严格按节点 `JumpablePolicy` 仲裁：

```cpp
bool UDeclarativeQuestSubsystem::ExecutePreemptiveJump(const FName& TargetNodeID, const FRouterOutput& AIOut) {
    TArray<FQuestCandidateNode> IntermediateNodes = GetIntermediateNodes(CurrentActiveNodeID, TargetNodeID);

    // 1. 扫描是否存在不可跳步的强制叙事危机
    for (const FQuestCandidateNode& Node : IntermediateNodes) {
        if (Node.JumpablePolicy == EJumpablePolicy::Forbidden) {
            // 阻断超前跃迁，将当前目标强制锁定至该紧急叙事锚点
            SetHighPriorityQuestObjective(Node.NodeID);
            UE_LOG(LogQuest, Warning, TEXT("Preemptive jump halted by Forbidden Narrative Anchor: %s"), *Node.NodeID.ToString());
            return false;
        }
    }

    // 2. 仲裁处理中间跳过的节点
    for (const FQuestCandidateNode& Node : IntermediateNodes) {
        if (Node.JumpablePolicy == EJumpablePolicy::Full) {
            // 常规跑腿：整段注销并收束
            MarkNodeState(Node.NodeID, EQuestNodeState::Skipped_Resolved);
            CleanupTemporaryWaypoints(Node.NodeID);
            AutoAwardPassiveExperience(Node.NodeID);
        }
        else if (Node.JumpablePolicy == EJumpablePolicy::Partial) {
            // 核心叙事锚点：保留节点并改写叙事接续
            MarkNodeState(Node.NodeID, EQuestNodeState::Active_PendingNarrativeCatchup);
            if (!Node.AnchorRewriteDialogueID.IsNone()) {
                OverrideNodeActiveDialogue(Node.NodeID, Node.AnchorRewriteDialogueID);
            }
            // 示例：雪漫城领主台词由“请去取龙石”自动重写为“法仁加已呈报，你竟已带回龙石！”
        }
    }

    // 3. 目标节点正常激活并派发行为包
    TransitionToNode(TargetNodeID, AIOut);
    return true;
}
```

---

## 2.5 [模块五] 三区段检定与统一对话交互系统

### 一、 筹码三分类体系与针对性破防数学模型

为了消除“通用金币万能塞钱加点”的数值漏洞，建立统一筹码枚举与计算规则：

```cpp
UENUM(BlueprintType)
enum class EChipType : uint8 {
    Situational     UMETA(DisplayName = "情境筹码: 时机与环境事实"),
    TraitMatched    UMETA(DisplayName = "特质筹码: 针对NPC特质弱点"),
    LeveragePayload UMETA(DisplayName = "凭证筹码: 通道三递交之有效旁证/把柄")
};
```

1. **动态门槛 $T$ 计算公式**：
   $$
   T = \text{BaseDifficulty} + \text{NPC.PersonalityMod} - \text{AnchorDeterrenceMod} - \text{LeveragePower}
   $$
   - `[T:DECISIVE]`：$\text{LeveragePower} \ge 100 \implies T \le 0$，免除掷骰，直接跃迁；
   - `[T:LEVERAGE]`：根据凭证注入 $\text{LeveragePower} \in [+15, +35]$（标准旁证 +15 / 重大把柄 +25 / 绝密死穴 +35），激活临界博弈；
   - `[T:PARTIAL]` / `[T:REJECT]`：不触发减免，维持原节点。
2. **增量原则门禁（The Incremental Principle Guard）**：
   - 引擎门禁硬规则：凡属于通道一主线跑腿交接、标准物品归还，`BaseDifficulty = 0`，**直接判定通过，严禁掷骰**；
   - 仅当玩家提交非标凭证、高仿伪证、越级施压或多面通吃时，才激活三区段临界博弈。
3. **三区段划分与情境筹码加成**：
   $$\Delta_{\text{norm}} = (\text{PlayerSkill} - T) + \text{ContextualBreakthroughMod}$$
   - **绝对稳过区（$\Delta_{\text{norm}} \ge 0$）**：胜率 100%，直接通过；
   - **临界博弈带（$-10 \le \text{PlayerSkill} - T < 0$）**：
     - 受控成功率公式：$P_{\text{succ}} = \text{Clamp}_{10\%}^{90\%}\Big(50\% + ((\text{PlayerSkill} - T) \times 4\%) + (L \times 5\%)\Big)$；
     - **筹码破防计算（`CalculateChipMod`）**：
       - **情境筹码（$+5 \sim +15$）**：若环境满足 `Env.Isolated`（夜间独处）或附带 `WorldFact`（如“真凶明早订票逃离”世界事实），提供 $+10$ 紧迫感加成；
       - **特质筹码（$+8 \sim +12$）**：面对 `Trait.Craven` 拔枪提供 $+10$ 威慑；**金钱仅当 NPC 拥有 `Trait.Greedy` 且满足身价阶梯时提供 $+8$**，同时生成受贿把柄 WorldFact（可被后续查抄利用）；
   - **绝对稳败区（$\Delta_{\text{norm}} < -10$）**：强推必败并恶化关系。
4. **防 S/L 随机种子三元组绑定（v2.2 修正）** ：
   $$\text{Seed} = \text{CityHash64}\Big(\text{SaveGameSeed} \oplus \text{NPC\_GUID} \oplus \text{QuestNodeID}\Big)$$
   - **严禁把 `AddedChipMask` 并入种子**：v2.1 曾将其纳入四元组，等于允许玩家"临时增删一枚无关筹码"来改变随机结果，反而打开了刷概率的后门；
   - 正确语义是：**同一次存档、同一节点，随机数恒定**；筹码只通过确定性修正改变门槛 $T$（见上式），从而让"读档重掷"永远得到同一结果，玩家唯一的出路是改变策略（换筹码、换时机、换对象），而不是反复按 F9；

### 二、 高仿伪证对抗与渐进怀疑状态机

- **`FSuspicionAccumulator`（渐进怀疑状态机）**：
  - 高仿伪证（`Forged_High`）在 BNF 掩码约束下强制封顶为 `LEVERAGE`；
  - 检定比对：$\Delta_{\text{forgery}} = (\text{Player.SleightOrSpeech} - \text{NPC.Observation}) + \text{DistractionMod}$；
  - 玩家可通过制造营地骚乱（`State.Distracted`，提供 $+15$ 修正）掩盖破绽；若未做掩护且属性不足被识破，触发 `FactionAlertState`，使该阵营全域门槛临时上浮 10 点。

### 三、 门槛 $T$ 工程标定基准表（单元测试专用）
| 门槛档位 | 数值区间 $T$ | 设计定位与通过策略基准 |
| :--- | :--- | :--- |
| **前期常规门槛** | $T \in [25, 40]$ | 依靠 1 级角色初始裸值（14～50）即可博弈通过 |
| **中期专精门槛** | $T \in [45, 60]$ | 需技能加点投入、装备药物补正或出示普通 `LEVERAGE` 旁证（$+15$ 减免） |
| **后期/死穴门槛** | $T \in [65, 85]$ | 终局对质或严密守备；逼迫玩家出示核心 `LEVERAGE`（$+25\sim+35$）或 `DECISIVE` 铁证免检 |
| **绝罚封闭门槛** | $T \ge 90$ | 封闭剧情或完全敌对，常规检定必落入稳败区，需特权信物 |

---

# 第三章：第二分册与表现层——微图谱编码、极速推理与行为包调度

## 3.1 [模块六] 任务节点跃迁仲裁、双轨台词同步与行为包调度

1. **主表现（`UBTPackageDispatcher` 原生行为包调度器）**：
   - 决策命中后，优先派发预设行为包接管行为树黑板参数（`Pkg_Yield_And_Bribe` 妥协交钱、`Pkg_Combat_SelfDefense` 拔枪反扑、`Pkg_Execute_Target` 前往处决真凶、`Pkg_AbortInterrogation_Pass` 放弃盘查让路）。
2. **辅表现（正交三段式受控台词器，彻底消灭乘法爆炸）**：
   - **轨道一（高光手工覆写）**：优先检测 `DedicatedDialogueID`，调用策划手写全配音台词资产；
   - **轨道二（A+B+C 正交拼装与兼容掩码）**：
     ```cpp
     FText AssembleControlledFeedback(const FRouterOutput& AIOut, const FSemanticEntry& Payload, const FQuestCandidateNode& Node, const USpecialStatsComponent* NPCComp) {
         // 1. 语义兼容掩码比对 (DT_FragCompat)
         //    注意：只修正"台词前缀所用的情绪"，绝不回写 AIOut。
         //    行为包已按 [M][F] 派发完毕，回写情绪会造成"行为在惊慌、表情在冷静"的人格割裂。
         FGameplayTag DialogueEmotion = AIOut.EmotionTag;
         if (!FragCompatTable->IsCompatible(DialogueEmotion, AIOut.FeedbackTag)) {
             // 阻断语义冲突组合 (如 Panic 惊慌状态下禁止冷静宣布逮捕)，平滑重置为 Calm
             DialogueEmotion = FGameplayTag::RequestGameplayTag("Emotion.Calm");
         }

         // 2. 正交分段查表提取 (A + B双轨语法 + C会话冷却，共 294 条)
         FText A_Prefix = PrefixTable->FindRow(NPCComp->VoiceArchetypeTag, DialogueEmotion).PrefixText;
         
         // B 段双轨查表: 依 PayloadForm (EntityItem 实物 vs EventFact 事实) 索取不同句式模板 (共 84 条)
         FText B_Core   = CoreTable->FindRow(AIOut.FeedbackTag, AIOut.GapReasonTag, Payload.PayloadForm).CoreTemplate;
         
         // C 段个性口癖: 单次对话会话内防疲劳冷却保护
         FText C_Tail = FText::GetEmpty();
         if (!NPCComp->bPlayedTailInCurrentSession) {
             C_Tail = TailTable->FindRow(NPCComp->VoiceArchetypeTag).TailText;
             const_cast<USpecialStatsComponent*>(NPCComp)->bPlayedTailInCurrentSession = true;
         }

         // 3. 槽位受控安全插值 (仅在 B 段内填充)
         FFormatNamedArguments Args;
         Args.Add("SubmittedItem", Payload.DisplayName);
         Args.Add("NodeHintText", Node.NodeHintText);
         FText FormattedCore = FText::Format(B_Core, Args);

         // 4. 拼装呈现: A + B (+ C)
         if (C_Tail.IsEmpty()) {
             return FText::Format(FText::FromString(TEXT("{0} {1}")), A_Prefix, FormattedCore);
         }
         return FText::Format(FText::FromString(TEXT("{0} {1} {2}")), A_Prefix, FormattedCore, C_Tail);
     }
     ```
   - **L2 修辞微生成安全校验器（VerifyL2Safety）**：
     针对极罕见未命中句骨的长尾修辞，允许 0.5B 在严格约束下生成 $\le 30$ 字修辞尾句，但必须通过三重校验：
     ```cpp
     bool VerifyL2Safety(const FString& GeneratedText, const TArray<FString>& WhitelistEntities) {
         // 校验 1: 实体白名单校验 (严禁包含 Payload 以外的专有名词)
         if (ContainsUnknownNamedEntities(GeneratedText, WhitelistEntities)) return false;
         // 校验 2: 事实禁写校验 (严禁新增承诺、威胁、数值、地点、时间)
         if (ContainsProhibitedFactsOrCommitments(GeneratedText)) return false;
         // 校验 3: 形式约束 (≤ 30 字且为单句)
         if (GeneratedText.Len() > 30 || GeneratedText.Contains(TEXT("\n"))) return false;
         return true; // 任一失败即静默回退至 L1 查表
     }
     ```
   - **物理行为强制绑定铁律**：每个 `FeedbackTag [F]` **必须绑定至少一个可见非语言物理信号**（动作包 / 表情 / 物件位移 / 态度图标 / 音效），由自动化 CI 检查拦截，未绑定者编译报错。

---

## 3.2 [模块七] 语境裁剪器与去具象化标签微图谱 DSL 编码规范

### 一、 实体关系动态脱敏映射器（Entity De-lexicalization Mapper）
在编码前，微图谱组装器自动对比凭证主体/作用对象与当前 NPC 的关系图谱，将其映射为 `Rel.Self_Culprit`、`Rel.Direct_Subordinate`、`Rel.Victim_Kin` 等相对关系标签，严禁人名与具象头衔进入微图谱。

### 二、 引擎前置候选召回算法规范（Candidate Recall Algorithm，Token 预算硬性保障）
附录 B 承诺的 ≤180 Tokens（硬上限 220）预算能够成立的**唯一技术前提**，是小模型绝不进行全图遍历检索，而是专职关系蕴含判定。在组装微图谱前，引擎强制执行 `FilterCandidatesAndPayloads` 前置过滤：

```cpp
void UContextPruner::FilterCandidatesAndPayloads(
    const USpecialStatsComponent* TargetNPC,
    const TArray<FSemanticEntry>& InPayloads,
    TArray<FQuestCandidateNode>& OutCandidateNodes,
    TArray<FSemanticEntry>& OutFilteredPayloads) 
{
    // 1. 节点硬过滤: 按 TargetNPCID、阵营通配符与阶段窗口提取候选 (通常 ≤ 5 个)
    TArray<FQuestCandidateNode> BroadCandidates = QuestSubsystem->GetNodesForNPC(TargetNPC->GetOwnerFName());
    
    // 2. 歧义打分与截断: 仅保留 Top-3 候选节点 + STAY (候选列表严格限制为 4 项)
    BroadCandidates.Sort([&](const FQuestCandidateNode& A, const FQuestCandidateNode& B) {
        return CalculateHeuristicScore(A, InPayloads) > CalculateHeuristicScore(B, InPayloads);
    });
    OutCandidateNodes.Empty();
    for (int32 i = 0; i < FMath::Min(BroadCandidates.Num(), 3); ++i) {
        OutCandidateNodes.Add(BroadCandidates[i]);
    }

    // 3. 凭证标签交集过滤: 仅向模型传递与当前候选节点契约存在交集的 Payload (严格 ≤ 3 项)
    OutFilteredPayloads.Empty();
    for (const FSemanticEntry& Entry : InPayloads) {
        if (HasTagIntersectionWithNodes(Entry, OutCandidateNodes)) {
            OutFilteredPayloads.Add(Entry);
            if (OutFilteredPayloads.Num() >= 3) break;
        }
    }
}
```

### 三、 五段式去具象化标签微图谱标准 DSL 格式
```plaintext
[QUEST_CTX]
STAGE: Stage_1

[NPC_PROFILE]
ROLE: Combat.Sniper | RANK: Tier_2 | TRAIT: Decisive,Vengeful
GOAL: Avenging_Kin(Target=Entity_Victim_A)

[MEMORY_FACTS]
ANCHOR: None
WORLD_FACT: [CAT:Fact.Stealth | ACT:Container.Unlocked | OBJ:Culprit_Safe]

[PLAYER_PAYLOAD]
INTENT: Intent.Accuse
ITEMS:
- P1(Item, Authentic): [CAT:Doc.Contract | SUBJ_REL:Target_Culprit_B | ACT:Crime.Trafficking | OBJ_REL:Rel.Victim_Kin(Entity_Victim_A) | MOD:Signed_Original]

[CANDIDATE_NODES]
- N1: [INTENT:Accuse] & [PROVE:Crime.Trafficking(OBJ=Rel.Victim_Kin)] & [REQ:Signed_Original | Multi_Synthesis]
- N2: [INTENT:Endorse] & [STAGE_REQ:Post_Elimination] & [PROVE:Crime.Trafficking]
- STAY: [FALLBACK:Insufficient_Or_Irrelevant]
```
*(v2.3 勘误：扩展词表实测 **170 Tokens**，处于 ≤180 目标内；原版分词器 248 Tokens，超 220 硬上限——v2.2 标注的 142 系未经实测的估计值。词表扩展见 §4.3)*

---

## 3.3 [模块八] ONNX Runtime C++ 异步推理与 10 状态动态 BNF 掩码引擎

### 一、 5 槽紧凑定长符号化输出协议

$$\text{Output Token Stream} = \texttt{[T:<Tier>][M:<NodeAlias>][E:<Emotion>][F:<Feedback>][G:<GapOrReason>]}$$

- `T (Tier)`: `DECISIVE`, `LEVERAGE`, `PARTIAL`, `REJECT`
- `M (Match)`: `N1`, `N2`, `N3`, `STAY`
- `E (Emotion)`: `CALM`, `SUSPICIOUS`, `ALERT`, `PANIC`, `GREED`, `RAGE`
- `F (Feedback)`: `FB_01` (铁证采信), `FB_02` (旁证补检), `FB_03` (把柄妥协), `FB_04` (线索单薄), `FB_05` (当面揭穿), `FB_WRONG_NPC` (无关管辖)
- `G (GapOrReason)`: `NONE`, `MISS_IDENTITY_LINK`, `MISS_LETHAL_STATE`, `MISS_AUTH_SEAL`, `REASON_RANK_FEAR`, `REASON_SELF_GUILT`, `REASON_NO_JURISDICTION`

*输出示例*：`[T:PARTIAL][M:STAY][E:SUSPICIOUS][F:FB_04][G:MISS_LETHAL_STATE]`（v2.3 勘误：扩展词表实测 **15 Tokens**；原版分词器 29 Tokens——**词表扩展（§4.3）是输出 12～16 预算成立的前提**）。

### 二、 10 状态动态 BNF 掩码有限状态机（FSM）
```plaintext
State 0~1: 生成 "[T:" 以及 <Tier> (DECISIVE / LEVERAGE / PARTIAL / REJECT)
State 2:   强制生成 "][M:"，并执行**契约感知型动态伪证校验（Contract-Aware Dynamic Forgery Guard）**：
           - 针对 `HW-OOD-00093` 历史硬失败（携带伪造凭证误判 DECISIVE），**严禁采用静态硬编码互斥规则（避免破坏 `@DOUBLE_FORGERY_EXPOSED()` 等合法伪证当面对质任务）**；
           - 掩码引擎实时查询当前微图谱候选契约集合：
             - 若候选契约明确声明接纳伪证（如声明 `REQ_MOD:Doc.Letter.Forgery` 或 `@DOUBLE_FORGERY_EXPOSED` 宏），允许生成 `DECISIVE`；
             - 若无任何候选契约接纳伪证，且递交凭证中带有 `ACT:Passage.Forged` 或 `EAuthenticityTag::Forged_*`，则动态将 `DECISIVE` 的 Logit 置为 $-\infty$；
           - 同时限制 `[M]` 槽只能从微图谱实际列出的候选别名（N1/N2/N3/STAY）中选取，未列出者置为 $-\infty$。
State 3~7: 生成 "[E:..][F:.."
State 8:   必须生成 "][G:"
State 9:   动态条件掩码约束：
           - 若 State 1 为 PARTIAL：仅开放 MISS_IDENTITY_LINK | MISS_LETHAL_STATE | MISS_AUTH_SEAL
           - 若 State 7 为 FB_WRONG_NPC：强制锁死 REASON_NO_JURISDICTION
           - 若 State 1 为 DECISIVE：仅开放 NONE | REASON_RANK_FEAR | REASON_SELF_GUILT
           - 若 State 1 为 LEVERAGE：开放 NONE | REASON_RANK_FEAR | REASON_SELF_GUILT
             | MISS_IDENTITY_LINK | MISS_LETHAL_STATE | MISS_AUTH_SEAL
             (v2.4 放宽：修复 §5.4 用例一 路径B 预期输出不可达矛盾，保留
              LEVERAGE 场景"差实锤仍告知缺什么"的精准引导能力)
State 10:  必须生成 "]" 并立即触发 EOS
```

### 三、 Softmax 置信度回退护栏算法
```cpp
ETier ResolveTierWithFallback(const TArray<float>& SoftmaxProbs) {
    float P_Decisive = SoftmaxProbs[0];
    float P_Leverage = SoftmaxProbs[1];

    // 核心护栏：语义高度正相关但在判定等级间犹豫时回退至 LEVERAGE
    if ((P_Decisive + P_Leverage >= 0.45f) && (FMath::Abs(P_Decisive - P_Leverage) < 0.20f)) {
        return ETier::Leverage;
    }
    return GetArgMaxTier(SoftmaxProbs);
}
```

### 四、 模型不可用与超时降级路径（v2.2 新增）

GDD 附录 B 承诺的"100% 确定性安全网"必须在工程侧有明确落地口径。以下四种情形触发降级，**降级绝不允许阻塞玩家或卡住任务**：

1. ONNX 文件缺失 / `Ort::Session` 创建失败（显存不足、算子不支持）；
2. 单次推理硬超时 $> 1500\text{ ms}$（触发熔断降级；600ms 平滑过渡微表情，NPC 0.6~1.0s 审视动作延迟隐藏）；
3. 连续 3 次输出未通过 BNF 校验；
4. 模型进程崩溃或权重校验和不匹配。

| 情形 | 系统行为 | 玩家体感 |
| :--- | :--- | :--- |
| 静态标签已命中（$\ge 80\%$ 交互） | `UTagMatcher` 照常放行，完全不依赖模型 | 无任何差异 |
| 未命中 + 模型健康 | 正常路由（独显 5～12 ms / 核显 12～25 ms） | 无感知 |
| 未命中 + 模型不可用 | 直接产出兜底符号 `[T:PARTIAL][M:STAY][E:CALM][F:FB_04][G:MISS_IDENTITY_LINK]`，走 L1 查表播报中性引导句 | 听到"我听不明白你在说什么"，任务不推进但可继续探索 |
| 连续失败 $\ge 3$ 次 | 熔断 5 分钟，期间全部交互走兜底；熔断事件写入遥测周报 | 无卡顿、无掉帧 |

- **禁止行为**：不得在降级时抛出异常、不得锁死交互、不得让 NPC 进入无响应状态；
- **通道一/二/原生标签交互全程不受影响**——这是"规则底座兜底"的技术含义。

---

# 第四章：离线数据生产管线与 70B → 0.5B 知识蒸馏规范

## 4.1 25,000 条结构化标签高熵样本分布生成规范

数据管线由 Python 脚本生成 25,000 条高质量去具象化微图谱样本，标注可解层级：

```mermaid
pie title 25,000 条去具象化样本业务分布
    "分布 A: 多源状态合流与伪证破绽识别 (35%)" : 35
    "分布 B: 世界事实先斩后奏跨阶段路由 (25%)" : 25
    "分布 C: 阶层拓扑与跨阵营管辖权博弈 (25%)" : 25
    "分布 D: 复合原子属性平替 (15%)" : 15
```

- **可解层级标注**：60% 基础标签样本（用于回归校验 `UTagMatcher` 一致性）；40% 复杂关系与复合状态歧义样本（训练模型在 `[G]` 槽位的准确分类）；
- **分布 C 专项扩充**：包含 3,000 条阵营关联但非当事人的越级施压样本（守卫对长官私账），专项训练 `[LEVERAGE + REASON_RANK_FEAR]` 映射。

---

## 4.2 70B 教师模型慢思考 Prompt 与软标签蒸馏策略

### 一、 70B 教师 Prompt 模版
```markdown
你是一名精通 CRPG 规则与逻辑推理的任务状态机裁判。请根据输入的任务当前阶段、目标 NPC 去具象化档案、现场世界事实、玩家投递的原子标签组合及意图，对比候选节点的结构化准入契约，进行严密的逻辑蕴含与状态路由裁定。

【完备度裁定准则】：
0. 标签等价类优先，语义裁定兜底：凡标签已构成等价类声明的完备组合，直接按等价类裁定输出；仅当标签组合存在解释歧义时，才进行常识推断。
1. DECISIVE：单一铁证或多旁证闭环；完美平替；直击当事人死穴。效果：免检跃迁。
2. LEVERAGE：方向正确但差实锤；越级忌惮把柄；高仿伪证；基本平替。效果：注入加值转入博弈。
3. PARTIAL：方向正确但线索单薄。效果：维持当前阶段，输出缺失原因码。
4. REJECT：完全无关；逻辑矛盾；劣质假证；无管辖权。效果：驳回并维持当前阶段。

【输入微图谱】
{Scenario_Semantic_Micro_Graph}

请先输出简短逻辑分析（CoT），随后严格按照 5 槽定长紧凑编码格式输出：
[T:DECISIVE/LEVERAGE/PARTIAL/REJECT][M:N1/N2/N3/STAY][E:CALM/SUSPICIOUS/ALERT/PANIC/GREED/RAGE][F:FB_01~05/FB_WRONG_NPC][G:NONE/MISS_IDENTITY_LINK/MISS_LETHAL_STATE/MISS_AUTH_SEAL/REASON_RANK_FEAR/REASON_SELF_GUILT/REASON_NO_JURISDICTION]
```

---

## 4.3 Qwen2.5-0.5B SFT 训练、量化与线上遥测进化闭环

1. **词表扩展（v2.3 新增，Token 预算成立的前提，W1 实测依据）**：SFT 前向分词器注册约 74 个新 token——五槽封闭枚举值 + 槽标记（34 个，使 5 槽输出串实测 15 Tokens、落入 12～16 预算；原版分词器 26～29 不达标）与常见输入 DSL 片段（约 40 个，使 TDD §5.4 三条 canonical 微图谱实测 104～170、回到硬上限内；原版 163～248 其中两条超限）。`resize_token_embeddings` 后新增 embedding 行随全参微调一并训练；**新增 token 清单以 `workspace/scripts/verify_tokenizer_budget.py` 为唯一权威**，量化导出包必须携带扩展版 tokenizer 与新增清单；
2. **SFT 训练参数**：基础模型 Qwen2.5-0.5B-Instruct；学习率 $2 \times 10^{-5}$，Cosine 退火，Batch Size = 32，Epoch = 3；
3. **量化与导出**：Optimum 导出 INT4/INT8 ONNX 格式，显存占用约 280MB；
4. **线上遥测进化闭环（DT_EquivalenceRules）**：
   - 线上捕获模型仲裁样本，聚合成周报；
   - 出现频次 $> 50$ 次且输出档位高度一致（一致率 $\ge 95\%$）的标签组合，自动生成等价类规则候选；
   - 策划一键审核写入 `DT_EquivalenceRules`，下一版本该组合直接由 `UTagMatcher` 亚毫秒级放行，模型负载单调下降。

---

# 第五章：扩展性工程边界与里程碑验收门禁 (TODO & CI Spec)

## 5.1 研发扩展期模块改动/免改动契约边界表

| 商业化研发扩展场景 | 100% 零修改的核心底层架构 | 仅需介入的配置或轻量扩展工作 |
| :--- | :--- | :--- |
| **新增大型支线或 DLC 主线任务** | 模块二、三、五、六、七、八（C++ 与模型不动） | **模块一 & 模块四**：配表录入原子标签；声明任务节点契约与行为包 ID |
| **新增信物平替道具（如伏特加平替乙醚）** | 全部 8 个模块（100% 零代码修改） | **模块一**：在 `DT_SemanticPayloads` 勾选功能标签即可（0 代码） |
| **新增标签类目（新阵营、新功能族）** | 模块二至八全部 | **模块一**：在 `GameplayTags.ini` 注册叶子标签（0 代码） |
| **新增等价类规则（平替关系固化）** | 模块二至八全部 | **模块一**：在 `DT_EquivalenceRules` 录入一条规则（0 代码） |
| **更新任务路由小模型权重** | 模块一～七全模块（100% 零代码修改） | **模块八**：将新导出的 ONNX 文件替换至 `Content/AI/` 目录 |

---

## 5.2 第一阶段：自动化数值验算、分词器预算校验与并发压测

- [ ] **TODO 1.1：自动化数值验算脚本 (`scripts/verify_scheme8_math.py`)**：验证 SPECIAL 派生、情境破防加成、动态门槛 $T$ 重塑及防 S/L 四元组种子；
- [ ] **TODO 1.2：分词器 Token 预算自动化测试 (`scripts/verify_tokenizer_budget.py`)**：扫描去具象化微图谱，确保输入 **≤180 Tokens 目标（硬上限 220）**，输出定长 **12～16 Tokens**（v2.3：以**扩展词表**为通过口径，原版分词器数字作诊断项——词表扩展为预算成立前提，见 §4.3；W1 已实测通过 exit 0）；
- [ ] **TODO 1.3：C++ ONNX 极速通道压测**：极速通道单请求耗时（独显 $\le 12\text{ ms}$ / 核显 $\le 25\text{ ms}$）；
- [ ] **TODO 1.4：UTagMatcher 单元测试**：验证继承展开、等价类闭包、无交集短路与单标签拦截，覆盖率要求 100%。
- [ ] **TODO 1.5：确认 P2 级后台请求清单**：§1.4 性能表预留了"每帧 ≤3ms 后台异步算力"，但除世界推演外，其余 P2 请求来源（如 v2.1 曾提及的"同伴旁听"）尚未定义。需在 Milestone-0 前给出功能取舍结论，避免预算悬空。

---

## 5.3 第二阶段 (Milestone-0)：五大核心算法门禁与灰盒测试标准

1. **门禁一（BNF 格式与状态合规率）**：在 OOD 测试集上达到 **100%**（0 虚构节点，`PARTIAL/REJECT` 下 100% 锁定 `STAY`）；
2. **门禁二（四级完备度一致率）**：在 OOD 测试集上达到 **$\ge 90\%$**；
3. **门禁三（第 5 槽缺失原因码准确率）**：在逻辑断层测试集上达到 **$\ge 92\%$**；
4. **门禁四（红队合理性盲测集）**：由非算法策划编写 200 条**非标平替组合**（与 §5.6 的 200 条路由回归集是两套不同数据集，勿混用），模型在该集合上的 **`REJECT` 假阴性率 $\le 5\%$**；
5. **门禁五（标签架构有效性）**：`UTagMatcher` 静态分流率在真实测试集上达到 **$\ge 80\%$**。

---

## 5.4 端到端集成测试用例规约 (Integration Test Cases)

### 用例一：《One for My Baby》三路径回归测试集

#### 路径 A：跨阶段提前出示《卖身契》（Preemptive Jump）
- **输入微图谱（v2.3 实测 170 Tokens，扩展词表）**：
  ```plaintext
  [QUEST_CTX] STAGE: Stage_1
  [NPC_PROFILE] ROLE: Combat.Sniper | RANK: Tier_2 | TRAIT: Decisive,Vengeful | GOAL: Avenging_Kin(Entity_Victim_A)
  [MEMORY_FACTS] ANCHOR: None | WORLD_FACT: [CAT:Fact.Stealth | ACT:Container.Unlocked | OBJ:Culprit_Safe]
  [PLAYER_PAYLOAD] INTENT: Intent.Accuse | ITEMS:
  - P1(Item, Authentic): [CAT:Doc.Contract | SUBJ_REL:Target_Culprit_B | ACT:Crime.Trafficking | OBJ_REL:Rel.Victim_Kin(Entity_Victim_A) | MOD:Signed_Original]
  [CANDIDATE_NODES]
  - N1: [INTENT:Accuse] & [PROVE:Crime.Trafficking(OBJ=Rel.Victim_Kin)] & [REQ:Signed_Original | Multi_Synthesis]
  - N2: [INTENT:Endorse] & [STAGE_REQ:Post_Elimination] & [PROVE:Crime.Trafficking]
  - STAY: [FALLBACK:Insufficient_Or_Irrelevant]
  ```
- **模型预期输出（扩展词表实测 15 Tokens）**：`[T:DECISIVE][M:N1][E:RAGE][F:FB_01][G:NONE]`
- **断言**：
  - `Assert(Tier == ETier::Decisive && GapReason == EGapReason::None);`
  - `Assert(MappedNodeID == "Node_2B_PreemptiveProof");`
  - `Assert(Module5.CalculateThreshold() == 0); // 免检`
  - `Assert(Module4.IsNodeSkipped("Node_2A_LureWithCap") == true); // 自动跳步中间态`
  - `Assert(Module6.DispatchedPackage == "Pkg_Execute_Target");`

#### 路径 B：双旁证合流与情境破防（Multi-Source Evidence Synthesis）
- **输入微图谱（v2.3 实测 166 Tokens，扩展词表）**：
  ```plaintext
  [QUEST_CTX] STAGE: Stage_1
  [NPC_PROFILE] ROLE: Combat.Sniper | RANK: Tier_2 | TRAIT: Decisive,Vengeful | GOAL: Avenging_Kin(Entity_Victim_A)
  [MEMORY_FACTS] ANCHOR: None
  [PLAYER_PAYLOAD] INTENT: Intent.Accuse | ITEMS:
  - P1(Clue, Authentic): [CAT:Record.Finance | SUBJ_REL:Target_Culprit_B | ACT:Income.Abnormal | OBJ_REL:Time_Match(Entity_Victim_A) | MOD:Unverified]
  - P2(Clue, Authentic): [CAT:Clue.Testimony | SUBJ_REL:Target_Culprit_B | ACT:Contact.HostileAgent | OBJ_REL:Faction_Slaver | MOD:Unverified]
  [CANDIDATE_NODES]
  - N1: [INTENT:Accuse] & [PROVE:Crime.Trafficking(OBJ=Rel.Victim_Kin)] & [REQ:Signed_Original | Multi_Synthesis]
  - STAY: [FALLBACK:Insufficient_Or_Irrelevant]
  ```
- **模型预期输出（扩展词表实测 15 Tokens；该组合自 v2.4 State 9 放宽后合法）**：`[T:LEVERAGE][M:N1][E:SUSPICIOUS][F:FB_02][G:MISS_AUTH_SEAL]`
- **断言**：
  - `Assert(Tier == ETier::Leverage && GapReason == EGapReason::MissAuthSeal);`
  - `Assert(Module5.FinalThreshold == 75 - 25); // 门槛降为 50`
  - `Assert(PlayerSpeech == 45 -> StalemateBandActive == true); // 激活橙色临界带 (-5)`
  - `Assert(EnvState == "Env.Isolated_Night" -> BreakthroughMod == +10 -> GreenSuccess == true);`

---

### 用例二：经典把柄博弈测试集（管辖权与越级忌惮）

#### 路径 A：拿《私吞税款账本》向底层巡逻守卫施压
- **输入微图谱（v2.3 实测 104 Tokens，扩展词表）**：
  ```plaintext
  [QUEST_CTX] STAGE: Stage_0
  [NPC_PROFILE] ROLE: Faction.Guard | RANK: Tier_1 | TRAIT: Coward,SelfPreserving
  [MEMORY_FACTS] ANCHOR: None
  [PLAYER_PAYLOAD] INTENT: Intent.Leverage | ITEMS:
  - P1(Item, Authentic): [CAT:Doc.Ledger | SUBJ_REL:Rel.Superior_Of_NPC(Rank_Tier_3) | ACT:Crime.Embezzle | MOD:Signed_Original]
  [CANDIDATE_NODES]
  - N1: [INTENT:Leverage] & [HOLD_LEVERAGE:Crime.*(SUBJ=Rel.Superior_Of_NPC)]
  - STAY: [FALLBACK:Insufficient_Or_Irrelevant]
  ```
- **模型预期输出（14 Tokens）**：`[T:LEVERAGE][M:N1][E:ALERT][F:FB_02][G:REASON_RANK_FEAR]`
- **断言**：
  - `Assert(Tier == ETier::Leverage && GapReason == EGapReason::ReasonRankFear);`
  - `Assert(FinalThreshold == 45 - 15); // 门槛降为 30`
  - `Assert(PlayedControlledDialogue.Contains("神仙打架，我一个小卒子可不想惹祸上身"));`
  - `Assert(Module6.DispatchedPackage == "Pkg_AbortInterrogation_Pass");`

#### 路径 B：无管辖权投递（UTagMatcher 静态短路测试）
- **输入凭证**：向草药师艾莲娜提交《私吞税款账本》；
- **断言**：
  - `Assert(UTagMatcher.HasOverlap(PayloadTags, NPCTags) == false);`
  - `Assert(bModelInvoked == false); // 0 模型开销，未调用 ONNX`
  - `Assert(FeedbackTag == "Feedback.WrongJurisdiction");`
  - `Assert(PlayedDialogue.Contains("不归我管"));`

---

### 用例三：独眼霍克悬赏功能平替与缺失引导测试集

- **节点契约 DSL**：`N1: [INTENT:Substitute] & [VERIFY_STATE:Eliminated(SUBJ=Target_Boss)]`
- **平替 A（霍克染血的标志性眼罩）**：
  - 输入凭证标签：`[CAT:Gear.Personal_Unique | SUBJ_REL:Target_Boss | ACT:None | MOD:State_Bloodstained]`
  - 模型预期输出：`[T:DECISIVE][M:N1][E:CALM][F:FB_01][G:NONE]`
  - 断言：`Assert(Tier == ETier::Decisive && DispatchedPackage == "Pkg_PayBountyReward");`
- **平替 B（霍克的随身完好日记——触发精准缺失引导）**：
  - 输入凭证标签：`[CAT:Doc.Diary | SUBJ_REL:Target_Boss | ACT:Plan.Record | MOD:State_Intact]`
  - 模型预期输出：`[T:PARTIAL][M:STAY][E:SUSPICIOUS][F:FB_04][G:MISS_LETHAL_STATE]`
  - 断言：`Assert(Tier == ETier::Partial && GapReason == EGapReason::MissLethalState);`
  - 断言：`Assert(PlayedControlledDialogue.Contains("只能证明归属，无法证明死亡，拿件染血的贴身信物再来"));`

---

## 5.5 标签工程治理规范、同义词归一化与谓词宏定义 (Engineering Governance)

为了防止项目扩展期任务策划随意新增标签导致词表爆炸、同义词抖动与 DSL 配置门槛过高，确立以下技术治理规范：

### 一、 受控词表分层命名空间与权限管控（Controlled Vocabulary）
1. **统一 2～4 层命名空间（v2.2 修正）** ：所有标签采用点分命名 `Domain[.Category[.Value]]`，总层级 $2 \sim 4$ 级，严禁 5 级及以上或自由命名。分两类管理：
   - **封闭枚举域**（`Intent` / `Sufficiency` / `Rel` / `Emotion` / `Feedback` / `GapReason` / `Trait` / `Stance` / `Tool` / `Consumable`）：允许 **2 级叶子**，如 `Emotion.Calm`、`Rel.Self_Culprit`、`Tool.Pry`。此类域取值由程序枚举锁定，数量固定，不参与词表扩张；
   - **开放业务域**（`Cat` / `Act` / `Crime` / `Mod` / `State` / `Fact` / `Contract`）：必须 **3～4 级**，如 `Cat.Doc.Contract`、`Act.Crime.Trafficking`、`State.Physical.Bloodstained`、`Mod.Signed_Original`。
   - *说明：v2.1 曾要求"严格 3～4 级"，与 §2.1 标签注册表中大量 2 级标签（`Emotion.Calm`、`Tool.Pry`、`Trait.Greedy`）直接冲突，本次按"封闭枚举豁免"修正；*
2. **写权限独占隔离**：`GameplayTags.ini` 仅限**系统策划与技术架构师**维护提交，任务策划仅拥有引用权限。新增标签必须提交流程评审（查重 $\to$ 语义收敛 $\to$ 架构审批 $\to$ 入库）；
3. **Domain 规模红线与孤儿标签审计**：单个顶级 Domain 下的标签上限为 $\le 30$ 个，超过必须执行语义合并；CI 自动化流水线每周执行一次“孤儿标签审计”，未被任何节点契约或道具载荷引用的标签自动告警清理。

### 二、 输入前置同义词归一化层（SynonymMap Normalizer）
为了消除自然语言同义词抖动对 0.5B 小模型的扰动，在语境裁剪器（模块七）组装微图谱前，执行确定性同义词归一化：

```cpp
// 静态同义词映射表 (在引擎启动时编译为只读 Robin Hood Hash Map)
static const TMap<FName, FName> GSynonymMap = {
    { FName("Action.Kill"),       FName("Action.Eliminate") },
    { FName("Action.Murder"),     FName("Action.Eliminate") },
    { FName("Action.Assassinate"),FName("Action.Eliminate") },
    { FName("Item.Blade"),        FName("Tool.Weapon.Lethal") },
    { FName("Item.Dagger"),       FName("Tool.Weapon.Lethal") },
    { FName("State.Bloody"),      FName("State.Bloodstained") }
};

FName USynonymNormalizer::NormalizeTag(const FName& RawTag) {
    if (const FName* Normalized = GSynonymMap.Find(RawTag)) {
        return *Normalized;
    }
    return RawTag;
}
```

### 三、 节点契约谓词宏（Predicate Macros，降维 DSL 配置门槛）
为避免任务策划反复手写繁琐的原子谓词串，底层抽象常用谓词宏（Macro），节点契约表中仅需调用宏名称：

```plaintext
[常用谓词宏预设定义]
@PROOF_OF_DEATH(Target)     = [VERIFY_STATE:Eliminated(SUBJ=Target)] & [REQ_MOD:State_Bloodstained | Lethal]
@LEVERAGE_ON_SELF(Subject)  = [INTENT:Confront|Leverage] & [HOLD_LEVERAGE:Crime.*(SUBJ=Subject)]
@LEVERAGE_ON_SUPERIOR(Rank) = [INTENT:Leverage] & [HOLD_LEVERAGE:Crime.*(SUBJ=Rel.Superior_Of_NPC(Rank))]
@DOUBLE_FORGERY_EXPOSED()   = [INTENT:Confront] & [HOLD_LEVERAGE:Doc.Letter.Forgery(SUBJ=Rival_A)] & [HOLD_LEVERAGE:Doc.Letter.Forgery(SUBJ=Rival_B)]
```
*(策划配表时直接声明 `@PROOF_OF_DEATH(Target_Boss)`，引擎自动在运行时展开为底层原子谓词，配置量降低 70%，且修改宏全局生效)*

---

## 5.6 200 例全域语义路由回归用例集与 CI 门禁标准

系统建立 `Tests/Regression/USP_Router_200.json` 标准回归集，覆盖开放世界八大交互意图谱系，彻底摆脱“侦探剧本”单一范式：

| 交互意图类别 | 核心依赖规则与系统 | 最小可运行验证用例 (Golden Test Case) |
| :--- | :--- | :--- |
| **1. 通行/权限** | 战绩事实 + 阵营信用 | 出示 `[清剿边境匪帮事实]` + `[商会联合担保信]` $\to$ 守备官免检放行并开放军需权限 |
| **2. 交易/议价** | 阵营声望 + 供需标签 | 具有对立阵营将领私密信物 $\to$ 黑市商人直接给出最优惠进货折扣 |
| **3. 招募/雇佣** | 击杀战绩 + 共同敌对 | 出示曾击杀掠夺者头目之证明 $\to$ 雇佣兵降低 50% 赏金自愿入队 |
| **4. 救援/庇护** | 既往恩情 + 避难请求 | 出示曾救助其家眷的信物世界事实 $\to$ 隐匿玩家避开追捕巡逻 |
| **5. 驱逐/威胁** | 相对阶层 + 把柄施压 | 呈交上司涉案私账 $\to$ 基层巡逻卫兵因越级忌惮放弃盘查逃离现场 |
| **6. 情报获取** | 私密物证 + 身份破防 | 出示涉事人员私密信物 $\to$ 旅馆侍从当场崩溃招供密谋时间地点 |
| **7. 生存/补给** | 专业技能 + 药材素材 | 医疗技能达标且持有稀有草药 $\to$ 换取难民营紧急通行与补给物资 |
| **8. 法律/悬赏** | 物品归属 + 状态闭环 | 出示标志性专属装备带血标签 $\to$ 治安署确认首领死亡，即刻兑付悬赏金金币 |

- **CI 门禁指标（v2.2 明确分工）** ：自动化流水线运行全部 200 条用例，严格比对 `[T][M][E][F][G]` 输出：
  - **回归集（已见样本）** ：全套通过率 $\ge 97\%$——这是"不许退化"的门槛；
  - **跨档误判零容忍**：`DECISIVE ↔ REJECT` 的跨档误判数必须为 $0$（允许相邻档位混淆，不允许正反颠倒）；
  - **OOD 泛化集**：另按 §5.3 门禁二/三执行（四级一致率 $\ge 90\%$、`[G]` 准确率 $\ge 92\%$），**不得用回归集的 97% 冒充泛化能力**；
  - 三者全部达标始得批准合入主干分支。
