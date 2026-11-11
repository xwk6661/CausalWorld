# CausalWorld 开放世界通用语义交互与任务运行时系统架构与开发工程总纲

> **文档性质**：CausalWorld 项目唯一最高技术与开发工程总纲（Single Source of Truth, SSOT）  
> **文档基准**：严格以 `00_归档文档/new/` 体系最新演进（GDD v1.4、TDD v2.5、POC W0–W6 终结裁决）为准绳，全面吸收整合 `00_归档文档/old/` 体系中关于 Unreal Engine 5.6 底座、单写者世界模拟、GAS 与 GameplayTags 选型结论、上古卷轴式物理/潜行/增量存档等核心工程资产。  
> **真实实验数据与证据链信源**：`00_归档文档/0.5B语义路由器_POC_文档体系_2026-10-30.tar.gz` 封存了六周 POC 全部真实实验报告（W1–W6）、机器可读证据数据（SEAL rev5 封存台账、1,100 条教师仲裁金标 `score_arb.json`、五门禁双口径终表 `gate_summary.json`、ONNX 三档量化校验和 `checksums.json`）及 W5 性能压测完整原始数据，为本总纲之坚固实证根基。  
> **面向对象**：主架构师、UE C++ 客户端开发、AI 算法工程师、系统/数值/叙事策划、QA 自动化测试工程师。

---

## 目录

- [第一章：系统全景演进脉络与新旧冲突权威裁决](#第一章系统全景演进脉络与新旧冲突权威裁决)
  - [1.0 立项三大基石与原则声明](#10-立项三大基石与原则声明)
  - [1.1 项目全景发展与认知演进时间线](#11-项目全景发展与认知演进时间线)
  - [1.2 新旧体系（old vs new）关键冲突权威裁决总表](#12-新旧体系old-vs-new关键冲突权威裁决总表)
- [第二章：系统总体架构与三大分册数据流向总纲](#第二章系统总体架构与三大分册数据流向总纲)
  - [2.1 核心设计哲学：“留其坚固底座，换其错位大脑”](#21-核心设计哲学留其坚固底座换其错位大脑)
  - [2.2 系统全景拓扑图与三大分册交互架构](#22-系统全景拓扑图与三大分册交互架构)
  - [2.3 交互体验三通道与按需分流状态机](#23-交互体验三通道与按需分流状态机)
  - [2.4 客户端运行时性能与硬件分级预算体系](#24-客户端运行时性能与硬件分级预算体系)
- [第三章：第一分册——RPG 核心规则底座层技术规范](#第三章第一分册rpg-核心规则底座层技术规范)
  - [3.1 单写者世界模拟与权威因果模型（WorldSimulation）](#31-单写者世界模拟与权威因果模型worldsimulation)
  - [3.2 模块一：全局静态配置、GameplayTag 树与四大数据表 Schema](#32-模块一全局静态配置gameplaytag-树与四大数据表-schema)
  - [3.3 模块二：USpecialStatsComponent 组件规范与数学模型](#33-模块二uspecialstatscomponent-组件规范与数学模型)
  - [3.4 模块三：USmartObjectComponent、四档警戒与先置事实捕获器](#34-模块三usmartobjectcomponent四档警戒与先置事实捕获器)
  - [3.5 模块四：声明式任务子系统 UDeclarativeQuestSubsystem](#35-模块四声明式任务子系统-udeclarativequestsubsystem)
  - [3.6 模块五：三区段临界博弈、三分类筹码与统一对话子系统](#36-模块五三区段临界博弈三分类筹码与统一对话子系统)
  - [3.7 沉浸式开放世界基础底座（物理休眠、射线吸附、罗盘、多槽位持久化与守卫联防）](#37-沉浸式开放世界基础底座物理休眠射线吸附罗盘多槽位持久化与守卫联防)
- [第四章：第二分册——微图谱编码与 0.5B 极速路由推理层](#第四章第二分册微图谱编码与-05b-极速路由推理层)
  - [4.1 模块七：语境裁剪器与去具象化微图谱 DSL 控制器](#41-模块七语境裁剪器与去具象化微图谱-dsl-控制器)
  - [4.2 模块八：ONNX Runtime C++ 推理引擎与 10 状态动态 BNF 掩码](#42-模块八onnx-runtime-c-推理引擎与-10-状态动态-bnf-掩码)
  - [4.3 软硬件异常与超时无损降级路径](#43-软硬件异常与超时无损降级路径)
- [第五章：表现与执行层——双轨台词装配与行为包调度](#第五章表现与执行层双轨台词装配与行为包调度)
  - [5.1 模块六：UBTPackageDispatcher 原生行为树包调度器](#51-模块六ubtpackagedispatcher-原生行为树包调度器)
  - [5.2 A+B+C 正交三段式受控台词装配手册](#52-abc-正交三段式受控台词装配手册)
  - [5.3 L0–L2 三级台词权限阶梯与生成-沉淀闭环](#53-l0l2-三级台词权限阶梯与生成-沉淀闭环)
- [第六章：离线数据生产、知识蒸馏与 POC 实验验证全链](#第六章离线数据生产知识蒸馏与-poc-实验验证全链)
  - [6.1 25,000 条结构化高熵样本分布与 70B 教师蒸馏规范](#61-25000-条结构化高熵样本分布与-70b-教师蒸馏规范)
  - [6.2 词表扩展工程（~74 Token 预算基石）与 Qwen2.5-0.5B SFT 微调](#62-词表扩展工程74-token-预算基石与-qwen25-05b-sft-微调)
  - [6.3 W0–W6 六周 POC 评测证据链与五大门禁达成情况](#63-w0w6-六周-poc-评测证据链与五大门禁达成情况)
  - [6.4 W6 Go/No-Go 裁定与三大攻关前置条件](#64-w6-gono-go-裁定与三大攻关前置条件)
- [第七章：策划生产工作流、负面清单与工程开发落地指南](#第七章策划生产工作流负面清单与工程开发落地指南)
  - [7.1 策划内容生产四步法与谓词宏定义规范](#71-策划内容生产四步法与谓词宏定义规范)
  - [7.2 接入边界负面清单与配置成本红线（先说不做什么）](#72-接入边界负面清单与配置成本红线先说不做什么)
  - [7.3 研发扩展期模块改动/免改动契约边界表](#73-研发扩展期模块改动免改动契约边界表)
  - [7.4 工程接手环境搭建、工具链与自动化回归测试规范](#74-工程接手环境搭建工具链与自动化回归测试规范)

---

# 第一章：系统全景演进脉络与新旧冲突权威裁决

## 1.0 立项三大基石与原则声明

在进入具体架构与工程规约前，研发团队与评审人员必须在思想与目标层面对齐三大立项基石：

1. **游戏性与沉浸体验第一（Game-First Principle）**：
   本项目本质是一个具有创新玩法的开放世界 RPG 游戏，而非学术研究或大厂企业级重型软件基建。切忌脱离游戏语境过度站在纯软件工程形式主义或微服务拆分的角度对其苛责。一切技术选型、架构分层与算法约束的唯一目的，是服务于玩家在开放世界中的探索自由度、叙事交互张力与心流反馈。
2. **独立开发者验证原型定位（Solo Dev & Exploratory Prototype）**：
   本项目定位于由独立开发者全栈实现的测试与验证原型（Testbed & Playable Prototype），旨在验证“0.5B 本地小模型驱动开放世界通用语义交互与任务流”这一核心创新思路的可行性、表现力与商业游戏性价值。文档架构的完备性与数学严密性，核心目的是**为单人全栈开发提供清晰的施工护栏，扫清逻辑死锁与状态遗漏，避免后续迭代推倒重来**，而非追求 3A 大厂层级官僚化流程。
3. **专注 Windows PC 单机环境（Windows Standalone Platform Only）**：
   研发与运行环境 100% 聚焦于现代主流 Windows PC 单机平台，依托本地现代 GPU 算力（DirectML / CUDA）。多人网络同步、移动端与主机平台（PS5/Xbox）移植等跨平台约束完全不在本阶段考虑范围内。

## 1.1 项目全景发展与认知演进时间线

CausalWorld 项目的发展经历了从初期探索、遇到瓶颈，到彻底重构，再到工业级 POC 闭环验证的完整演化阶段：

```mermaid
timeline
    title CausalWorld 体系演化全景编年史
    2026-09-18 ~ 2026-09-24 : 阶段一 · 引擎底座搭建与机制探索 (old) : UE 5.6 C++ 骨架 M0-M5 闭环 : 单写者 WorldSimulation 确立 : 否定全套 GAS，吸纳 GameplayTags
    2026-09-29 ~ 2026-10-14 : 阶段二 · 沉浸机制与叙事悖论碰撞 (old/ara) : Skyrim 沉浸特性（Delta Save、刚体休眠、罗盘） : 提出“状态锚点+AI自由交互”雏形 : 早期尝试小模型生成原子动作受挫 (CMT 18条批注)
    2026-10-21 ~ 2026-10-24 : 阶段三 · 架构重构与施工蓝图收敛 (new 01) : 确立“留坚固底座，换错位大脑”定案 : 4 槽扩展为 5 槽 [T][M][E][F][G] : 诞生 GDD v1.4 与 TDD v2.5 终稿
    2026-10-24 ~ 2026-10-30 : 阶段四 · 0.5B POC 实验验证与攻关收口 (new 02-04) : 70B 教师标注 22,489 条 + SFT 训练 : 建立 1,100 条教师仲裁正式金标 : W6 判定有条件 No-Go 并明确三大工程前置
    2026-11-02 ~ 2026-11-05 : 阶段五 · 工业级底座重构、P1滑板切片与全系统闭环 : 源码 Public/Private 工业化分层 : 城镇 6 大 NPC 生态与守卫联防协同 : 老滚式多槽位 SaveManager 与原子防损写入 : 11/11 自动化基准套件 100% 全通
    2026-11-06 ~ 2026-11-10 : 阶段六 · 沉浸玩法深水区与类魂战斗引擎 : 潜行/顺手牵羊 + 通用行为树 AI 行为包 : 官方 Manny 原生运动与武器解耦招式表 : 14/14 自动化基准套件 100% 全通
```

1. **阶段一（2026-09，`old/` 探索）**：
   - 验证了纯 C++ 权威世界模拟运行时（`Source/CausalWorld/Runtime/`）与 UE 表现层（`Game/`）的完全解耦；
   - 确立了单写者（Single-Writer）状态机哲学与无头自动化回归测试（`-nullrhi -aiwbench`）；
   - 评估了 GAS（Gameplay Ability System），明确其“自下而上微观数值动作”与本项目“自上而下社会因果模拟”冲突，做出了**“不引入重型 GAS，仅吸纳 UE 原生 GameplayTags 体系”**的关键决策。
2. **阶段二（2026-09-29 ~ 2026-10-14，`old/` 与 `new/ara/` 碰撞）**：
   - 深入探讨《上古卷轴5：天际》沉浸机制，实现物品物理掉落与落地休眠保护、第三人称过肩射线拾取、全向水平罗盘 HUD、增量持久化（Delta Save）架构思路；
   - 撞上游戏叙事悖论（自由演化缺乏戏剧性 vs 强剧本约束退化回传统分支）；
   - 早期在 `ara/` 中尝试让 0.5B 小模型直接生成 1~3 步底层肢体原子动作（`Goto/Interact/Equip/Attack`）或自由对话，遭遇策划与技术评审 18 条严重质疑（CMT）：陷入侦探对暗号怪圈、模型与行为树争抢物理控制导致卡死、台词幻觉不可控、自然语言契约导致算力爆炸。
3. **阶段三（2026-10-21 ~ 2026-10-24，`new/01_设计稿件/` 体系化重构）**：
   - 历经 4 代修订方案收敛，正式确立**“留其坚固底座，换其错位大脑”**的顶层架构；
   - 将小模型彻底移出物理动作与对话生成，升华为专职的**“多维原子标签与关系契约路由器（USP 语义路由器）”**；
   - 锁定 5 槽紧凑输出协议 `[T][M][E][F][G]` 与 C++ 10 状态动态 BNF 掩码，确立 A+B+C 正交三段式台词装配与 L0–L2 权限阶梯；
   - 产生现行唯一的两个顶层交付物：`游戏设计文档.md`（GDD v1.4）与 `游戏技术文档.md`（TDD v2.5）。
4. **阶段四（2026-10-24 ~ 2026-10-30，`new/02-04` POC 验证收口）**：
   - 完成 0.5B 语义路由器全部 W0–W6 实验闭环：70B 教师盲标 22,489 条样本，SFT 蒸馏出 Qwen2.5-0.5B-Instruct 模型；
   - 导出 fp32/INT8/INT4 三档 ONNX 模型，建立 SEAL rev5（1,100 条）教师仲裁金标准；
   - 教师仲裁口径下五门禁 4 PASS，确认学生对教师保真度达 90%~93%，Plan B 规则降级不触发；
   - 揭露 CPU 延迟因缺少 KV Cache 导致超标、以及 1 条硬失败（`HW-OOD-00093`），W6 出具“有条件 No-Go”，锁定三项工程前置条件。
5. **阶段五（2026-11-02 ~ 2026-11-05，工业化底座与 P1 滑板切片）**：
   - 源码重构为标准 `Public/Private` 分层并统一 `CW` 前缀，终结编译假死（`Intermediate` NTFS Junction 挂载，增量编译降至秒级）；
   - 落地城镇 6 大 NPC 生态、确定性守卫视线联防、老滚式多槽位存档与四模态 HUD 互斥调度；
   - 自动化基准扩充至 11 套并达成 100% 全通。
6. **阶段六（2026-11-06 ~ 2026-11-10，沉浸玩法深水区与类魂战斗）**：
   - 潜行姿态、脚步消音、背身顺手牵羊与犯罪追捕闭环（Suite 12）；
   - 通用行为树 AI 框架与上古卷轴式行为包优先级抢占（Suite 13）；
   - 切换至 UE5 官方 Manny 纯净骨骼与原生运动管线，落地武器数据资产解耦的类魂战斗引擎（三段轻击连招 / 蓄力重击 / 战技 / 弹反 / 无敌帧翻滚 / 锁定）与专属竞技场 `L_CombatArena`（Suite 14）；
   - 自动化基准扩充至 **14 套并 100% 全通**（认证时间戳 2026-11-10）。

---

## 1.2 新旧体系（00_归档文档/old vs new）关键冲突权威裁决总表

根据最高指导原则：**当 `00_归档文档/old/` 历史文档与 `00_归档文档/new/` 体系存在设计、算法、协议或口径冲突时，100% 以 `00_归档文档/new/`（对应当前根目录现行规范）为最终基准。**

| 架构维度 | 历史方案（`old/` & 早期 `ara/`） | 现行权威方案（`new/` 终稿体系） | 冲突裁决与工程实施依据 |
| :--- | :--- | :--- | :--- |
| **小模型核心职责定位** | 实时生成底层肢体原子动作（`Goto/Interact/Equip/Attack`）或自由对话文本 | **去具象化的“多维原子标签与关系契约路由器”**，仅处理多实体关系与复合状态合流 | **以 new 为准**。0.5B 绝对不生成物理动作坐标与台词文本；100% 交还 UE 原生行为树调度（`UBTPackageDispatcher`） |
| **模型输出协议与格式** | 早期 4 槽 `[T][M][E][F]` 或自然语言 JSON 字符串输出 | **5 槽紧凑定长符号流**：`[T:..][M:..][E:..][F:..][G:..]`（12~16 tokens） | **以 new 为准**。引入第 5 槽 `[G]` 承载缺失与裁定原因码，是实现“零台词生成+精准引导”的核心支柱 |
| **输出合法性保障** | 纯提示词约束，或事后 JSON 解析重试 | **C++ 10 状态动态 BNF 掩码引擎**，每步解码强制非法 Token 的 Logits 为 $-\infty$ | **以 new 为准**。实现语法合规率 100%、状态机幻觉 0%、虚构节点 0%，根除大模型随机性 |
| **任务状态机与契约** | 手工连线 $C_N^K$ 状态转移边；策划编写自然语言准入契约 | **声明式任务图谱（Declarative Quest Graph）**，基于**结构化谓词准入契约 DSL** | **以 new 为准**。复杂度由 $O(N^2)$ 降维至 $O(N)$；支持无边广播与 JUMPABLE 三档跨阶段先斩后奏跃迁 |
| **广义凭证载荷机制** | 作为案件直接证据，进行固定数值减免（涉案减 100，越级减 15） | **五维原子标签载荷（USP Tag-Tuple）**：`[CAT][SUBJ][ACT][OBJ][MOD]` 覆盖世界事实与实物 | **以 new 为准**。跳出破案局限，通用于开放世界阵营外交、阶层施压、复合平替与先斩后奏 |
| **台词与呈现机制** | AI 实时生成动态台词，或笛卡尔积大矩阵查表（导致 7,560 条爆炸） | **AI 零生成原则** + **A+B+C 正交三段式受控装配** + **L0–L2 权限阶梯** | **以 new 为准**。将乘法爆炸转化为加法（252 条片段支撑 864 种呈现），物理行为强制绑定非语言信号 |
| **属性与组件命名** | `USPECIALCharacterComponent` 或 `USPComponent` | 统一规范命名为 **`USpecialStatsComponent`** | **以 new 为准**。消除“SPECIAL 角色属性”与“USP 语义载荷（Universal Semantic Payload）”缩写冲突 |
| **Token 预算与词表** | 早期预算 200~380 Tokens（硬上限 400）；使用原版 Qwen 分词器 | **微图谱输入 ≤180 Tokens 目标（硬上限 220）**；**必须扩展 ~74 个专属 Token** | **以 new 为准**。词表扩展将 5 槽输出压缩至实测 15 tokens，输入实测 104~170 tokens，是预算成立硬前提 |
| **检定与随机种子** | 随机种子绑定包含 `AddedChipMask`（导致增删筹码刷 S/L 漏洞） | **随机种子三元组绑定**：`CityHash64(SaveSeed ⊕ NPC_GUID ⊕ QuestNodeID)` | **以 new 为准**。种子剔除筹码掩码，同节点同存档随机数绝对恒定，堵死反复 S/L 漏洞 |
| **评测与金标体系** | 仅依赖基础无头测试用例与手写构造金标 | **五大算法门禁 + 1,100 条 70B 教师盲标仲裁正式金标**（SEAL rev5） | **以 new 为准**。证实构造金标缺陷，正式评测以教师仲裁为准；确立三项工程前置条件 |
| **UE 底座架构资产** | 单写者 WorldSimulation、刚体休眠、射线吸附、罗盘 HUD、Delta Save | 予以 **100% 继承并升级为第一分册核心底层** | **全面吸纳 old 资产**。作为 0 AI 开销的坚固 C++ 规则底座，支撑上层语义路由与任务跃迁 |

---

# 第二章：系统总体架构与三大分册数据流向总纲

## 2.1 核心设计哲学：“留其坚固底座，换其错位大脑”

为了兼顾开放世界的戏剧可玩性（叙事意图与规则确定性）与突现式自由度（海量系统涌现），系统严格贯彻以下工程分工哲学：

```mermaid
flowchart LR
    classDef rule fill:#1E222B,stroke:#4A5568,stroke-width:1.5px,color:#E2E8F0;
    classDef judge fill:#2D1B2E,stroke:#D53F8C,stroke-width:2px,color:#FBB6CE;
    classDef safe fill:#14171F,stroke:#3182CE,stroke-width:2px,color:#63B3ED;

    A["<b>确定性规则底座 (0 AI 开销)</b><br/>• 单写者权威 WorldSimulation<br/>• SPECIAL 数值与技能对抗公式<br/>• 单维 GameplayTag 道具交互<br/>• 原生 NavMesh/Perception/BT"] --> B["<b>0.5B 普适语义路由器 (按需介入)</b><br/>(仅处理多实体关系与复合属性蕴含)<br/>• 相对阶层压制与利害博弈<br/>• 复合事实对节点准入契约映射<br/>• 歧义样本 Top-3 仲裁"]
    B --> C["<b>100% 确定性安全网</b><br/>• 严禁 AI 实时生成自由台词或虚构剧情<br/>• 仅输出定长紧凑符号 [T][M][E][F][G]<br/>• 驱动预设行为包与受控模板查表<br/>• 超时/异常秒级熔断降级"]

    class A rule;
    class B judge;
    class C safe;
```

---

## 2.2 系统全景拓扑图与三大分册交互架构

系统在逻辑上划分为 **第一分册（RPG 核心规则底座层）**、**第二分册（微图谱与推理层）** 与 **表现与执行层**：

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
        M6["<b>[模块六] 任务节点跃迁仲裁、双轨台词同步与行为包调度</b><br/>• 状态跃迁与资产交割事务执行器<br/>• 双轨受控台词器 (DedicatedDialogueID 覆写 + 正交三段式 A+B+C 查表)<br/>• UBTPackageDispatcher 原生行为树包调度器"]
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

## 2.3 交互体验三通道与按需分流状态机

客户端主线程帧率红线为 **60 fps**（帧时间 ≤16.6ms）。为杜绝算力浪费，所有交互事件均由确定性分流状态机过滤：

```mermaid
flowchart TD
    Start["玩家触发交互事件 / 广播先置行为"] --> CheckInput{"交互复杂度与系统分流门禁"}
    
    CheckInput -- "通道一: 主线剧情/常规交易" --> Trad1["传统确定性脚本执行<br/>(只读读取对话表，0 模型开销)"]
    CheckInput -- "通道二: SPECIAL 属性检定 / 暗袋搜身对抗" --> Trad2["模块二 & 模块五确定性规则比对<br/>(经典数值比对与姿态破防，0 模型开销)"]
    CheckInput -- "单维功能平替 (如撬棍开门/酒精灌醉)" --> TradTag["模块三 USmartObjectComponent<br/>(UE 原生 FGameplayTagQuery 直接匹配，0 模型开销)"]
    CheckInput -- "底层巡逻/环境感知/物理战斗" --> Trad3["UE 原生 NavMesh + Perception + BT<br/>(标准行为树驱动，0 模型开销)"]
    
    CheckInput -- "通道三: 提交复合凭证 / 跨阶层把柄 / 先斩后奏事实" --> TagMatcher{"UTagMatcher 预检"}
    
    TagMatcher -- "单标签命中 / 预设等价类规则满足" --> DirectPass["免除模型推理 (0 模型开销)<br/>立即跃迁目标节点并派发行为包"]
    TagMatcher -- "标签无交集 (无管辖权)" --> RejectPass["短路驳回 (0 模型开销)<br/>直接输出 [T:REJECT][M:STAY][E:CALM][F:FB_WRONG_NPC][G:REASON_NO_JURISDICTION]"]
    TagMatcher -- "存在实体关系或复合状态歧义" --> RecallGate["<b>模块七引擎前置候选召回 (Candidate Recall)</b><br/>• 按 Role/Faction/StageWindow 过滤候选节点至 ≤5 (Top-3 歧义+STAY)<br/>• 按标签交集过滤 Payload 实体至 ≤3<br/>• 组装 ≤180 Tokens 去具象化微图谱 (扩展词表)"]
    
    RecallGate --> AIRoute["<b>唤醒 0.5B 结构化标签路由器 (极速通道)</b><br/>• ONNX 异步前向<br/>• 10 状态动态 BNF 掩码锁定定长输出"]
    
    AIRoute --> DecodeResult{"解码 5 槽定长指令 [T:..][M:..][E:..][F:..][G:..]"}
    
    DecodeResult -- "T:DECISIVE" --> DirectExec["免除检定 (T=0)，执行 JUMPABLE 仲裁<br/>• Full: 自动收束跑腿<br/>• Partial: 保留叙事锚点重写台词<br/>• Forbidden: 阻断跳步强制前置<br/>派发 UBTPackageDispatcher 行为包 + 受控台词"]
    DecodeResult -- "T:LEVERAGE" --> ModExec["注入 SemanticMod (+15~+35) 重塑门槛<br/>进入模块五【三分类筹码破防检定】并播报 [G] 原因"]
    DecodeResult -- "T:PARTIAL" --> PartialExec["维持当前节点 (STAY)<br/>根据 [G:缺失槽位码] A+B+C 正交装配精准补全引导短句"]
    DecodeResult -- "T:REJECT" --> RejectExec["维持当前节点 (STAY)<br/>根据 [G:原因码] 播报无管辖权或驳回短句，恶意意图写入 AnchorLedger"]
```

---

## 2.4 客户端运行时性能与硬件分级预算体系

> **Token 预算双口径严格隔离说明**：
> 1. **微图谱自身净预算（Micrograph DSL Budget）**：策划声明的去具象化微图谱本体，扩展词表下稳定控制在 **≤180 Tokens 目标（硬上限 220 Tokens；实测 104～170 Tokens）**；
> 2. **送入模型整序列总预算（Full Prefill Input Length）**：包含 `PROMPT_SPEC.md` 系统骨架（~330 Tokens）+ 聊天模板符号 + 微图谱（≤220 Tokens），真实前向实测为 **p50 ≈ 502 Tokens / max ≈ 542 Tokens**，严格受控于 SFT 训练上限 `max_len = 640`。严禁将二者混淆导致算力估算脱节！

### 一、 硬件分级运行时预算与执行路径

本项目专注于 **Windows PC 单机平台**，优先释放本地现代独立 GPU 算力：

| 性能指标 | Windows PC 主力配置（DirectML / CUDA，GTX 1650 / RTX 3060+） | 家用轻薄本 / 核显兜底（CPU INT4，Intel Iris Xe / AMD 780M / 6核CPU） | 底层工程保障与兜底机制 |
| :--- | :--- | :--- | :--- |
| **小模型常驻显存/内存** | **$\le 350\text{ MB}$ VRAM**（DirectML/CUDA 驻留） | $\le 380\text{ MB}$ 共享系统内存 | 专职语义路由，剥离所有多模态参数；单实例常驻。目前 INT4 为 808MB，需完成 embedding 低位宽化攻关 |
| **微图谱净输入长度** | **≤180 Tokens 目标**（硬上限 220；实测 104～170） | **≤180 Tokens 目标**（硬上限 220；实测 104～170） | 前置候选召回截断 Top-3 + STAY，Payload ≤ 3 项；**词表扩展为硬前提** |
| **整序列 Prefill 输入** | 实测 p50 ≈ 502 / max ≈ 542 Tokens (上限 640) | 实测 p50 ≈ 502 / max ≈ 542 Tokens (上限 640) | 骨架 Prompt (~330) + 微图谱 (≤220) + 模板；计算量 ~530 GFLOP |
| **输出序列长度** | **12～16 Tokens**（实测 15 Tokens） | **12～16 Tokens**（实测 15 Tokens） | 5 槽定长紧凑符号串，无自然语言解码开销 |
| **前向推理时延** | **15～30 ms**（DirectML GPU 首响） | **≤ 180 ms**（完成 KV Cache 重导出后的目标） | **Windows PC 优先走 DirectML/CUDA**，完全规避 CPU 线程饥饿与操作系统调度竞争 |
| **静态标签分流率** | $\ge 80\%$ 交互由静态 Tag 拦截 | $\ge 80\%$ 交互由静态 Tag 拦截 | `UTagMatcher` 亚毫秒响应，模型调用降至极低频次；待执行前置条件 3 补测验证 |
| **后台异步摊销调度** | 单次微批 $\le 10\text{ ms}$（P1/P2 队列） | 跨帧异步摊销，每帧算力 $\le 3\text{ ms}$ | 后台推演队列分摊执行，严禁前台掉帧 |
| **语法与状态合规率** | BNF 语法合规率 100%；状态机幻觉 0% | BNF 语法合规率 100%；状态机幻觉 0% | C++ 10 状态动态 BNF 掩码自回归逐 step 强制非法 Logits 为 $-\infty$ |

### 二、 异步交互延迟隐藏契约（Async Latency Hiding Contract）

彻底废除“GameThread 同步阻塞等待模型推理”的设计，推行基于 NPC 行为拟真与双阶段超时的无感交互协议：

1. **NPC 审视与思索动作遮掩（0.6s ～ 1.0s）**：
   - 当玩家提交多实体凭证触发通道三路由时，GameThread 永不挂起；
   - 对话请求通过 `FGraphEvent` 异步投递给后台 ONNX 推理线程；
   - NPC 立即播放战术微动作动画包（如扶眼镜、凝视信物、战术后仰、沉吟思索），0.6s～1.0s 的自然拟真反应时间完美覆盖 DirectML 15~30ms 推理，玩家体感不仅无卡顿，反而强化了 NPC 的严肃博弈感。
2. **软超时（600ms）——微表情平滑过渡**：
   - 若偶发后台计算或低配核显推理超过 600ms，NPC 自动平滑过渡至二级思索细节动作（如皱眉、轻哼、敲击桌面），无缝衔接动画，绝不让画面静止僵死。
3. **硬超时（1500ms）——保护性无损降级**：
   - 若 1500ms 内后台推理未返回（极端系统负载或显存溢出），触发熔断超时降级；
   - 主线程自动注入安全兜底输出：`[T:PARTIAL][M:STAY][E:CALM][F:FB_04][G:MISS_IDENTITY_LINK]`；
   - NPC 播报疑惑短句（“抱歉，我一时没反应过来你的意思……”），任务状态完好无损，绝不卡死主线程或导致程序崩溃。

### 三、 游戏性优先验证节奏：Milestone-0.5 灰盒垂直切片

为践行“独立开发者游戏性第一”原则，在投入大量精力进行底层 C++ 极速前向与蒸馏优化前，先期通过预设 5 槽 Mock 脚本回放，跑通包含《One for My Baby》在内的完整灰盒关卡垂直切片（Milestone-0.5）：
- 验证玩家收集多线索并向 NPC 摊牌的心理爽感与博弈趣味；
- 验证 A+B+C 动态台词与行为包调度是否足够生动自洽；
- 确保玩法核心乐趣得到实机验证后，再稳健推进底层工业级 ONNX 部署。

---

# 第三章：第一分册——RPG 核心规则底座层技术规范

## 3.1 单写者世界模拟与权威因果模型（WorldSimulation）

系统遵循纯 C++ 权威单写者架构（继承并巩固 `old/` 体系验证成果）：

```
[玩家动作 / 外部输入] ──> [ActionValidator 合法性校验] ──> [WorldSimulation 权威单写者]
                                                              │
                                            ┌─────────────────┴─────────────────┐
                                            ▼                                   ▼
                               [追加只读事件流 WorldEvent]             [变更权威世界状态 WorldState]
                                            │                                   │
                                            ▼                                   ▼
                               [广播 Observation 给各 Agent]          [驱动 UE 表现层 Actor/UI 渲染]
```

1. **逻辑层与表现层彻底解耦**：
   - 核心逻辑（`Source/CausalWorld/Runtime/`）纯 C++ 编写，不包含任何 Slate、渲染器或摄像机调用；
   - 表现层（`Source/CausalWorld/Game/`）仅作为被动订阅者，通过监听事件或读取快照播放动画与音频，**绝无反向写入权威状态的权限**。
2. **状态单向迁移与事件溯源**：
   - 实体创建、销毁、属性增减与物品转移（`MoveItem`）100% 由 `WorldSimulation` 执行并递增全局 Tick；
   - 每一笔变更必须发射不可篡改的 `WorldEvent`，支持在 `-nullrhi -aiwbench` 下进行 100% 确定性时间线回放。

---

## 3.2 模块一：全局静态配置、GameplayTag 树与四大数据表 Schema

### 一、 GameplayTag 受控分层命名空间

所有标签继承 UE 原生 `FGameplayTag`，在 `Config/Tags/GameplayTags.ini` 注册。严格遵守受控命名空间规则：

1. **封闭枚举域（2 级叶子节点，程序枚举锁定，禁止策划随意扩张）**：
   - `Intent.*`：`Intent.Accuse`（指认真凶）、`Intent.Confront`（当面对质）、`Intent.Substitute`（交付平替）、`Intent.Leverage`（把柄施压）、`Intent.Endorse`（请求背书）；
   - `Sufficiency.*`：`Sufficiency.Decisive`（铁证完备）、`Sufficiency.Leverage`（强效支撑）、`Sufficiency.Partial`（局部关联）、`Sufficiency.Reject`（无关驳回）；
   - `Rel.*`（动态脱敏注入）：`Rel.Self_Culprit`（本人当事）、`Rel.Direct_Subordinate`（直属下级）、`Rel.Superior_Or_Judge`（长官/法官）、`Rel.Hostile_Rival`（政敌/宿敌）、`Rel.Victim_Kin`（受害亲族）、`Rel.Unrelated`（无关人员）；
   - `Emotion.*`：`Emotion.Calm`、`Emotion.Suspicious`、`Emotion.Alert`、`Emotion.Panic`、`Emotion.Greed`、`Emotion.Rage`；
   - `Feedback.*`：`Feedback.DecisiveAccepted`（FB_01 铁证采信）、`Feedback.LeverageRequireCheck`（FB_02 旁证补检）、`Feedback.BlackmailCompromise`（FB_03 把柄妥协）、`Feedback.WeakNeedProof`（FB_04 证据单薄）、`Feedback.ConfrontHostile`（FB_05 敌对反扑）、`Feedback.WrongJurisdiction`（FB_WRONG_NPC 无管辖权）；
   - `GapReason.*`：`GapReason.None`（G:NONE）、`GapReason.MissIdentityLink`（G:MISS_IDENTITY_LINK）、`GapReason.MissLethalState`（G:MISS_LETHAL_STATE）、`GapReason.MissAuthSeal`（G:MISS_AUTH_SEAL）、`GapReason.RankFear`（G:REASON_RANK_FEAR）、`GapReason.SelfGuilt`（G:REASON_SELF_GUILT）、`GapReason.NoJurisdiction`（G:REASON_NO_JURISDICTION）。
2. **开放业务域（3～4 级节点，系统策划审批后入库）**：
   - `Cat.*`：`Cat.Doc.Contract`、`Cat.Gear.Personal_Unique`、`Cat.Record.Finance`；
   - `Act.*`：`Act.Crime.Trafficking`、`Act.Crime.Embezzle`、`Act.Combat.Eliminated`；
   - `Mod.*`：`Mod.Signed_Original`、`Mod.State_Bloodstained`、`Mod.State_Intact`、`Mod.Unverified`。

### 二、 四大数据表 Schema 定义

统一存放于 `Content/DataTables/`：

1. **`DT_SemanticPayloads`（结构化原子标签载荷表）**：
   - `PayloadTag` (`FGameplayTag`): 唯一主键；
   - `DisplayName` (`FText`): 本地化 UI 展示名（**严禁进入模型 Prompt**，仅供前端显示与台词插值）；
   - `PayloadForm` (`EPayloadForm`): 载荷载体形态（`EntityItem` 实物道具 / `EventFact` 既定事实与情报），用于驱动 A+B+C 段 B 语法分支；
   - `NativeFuncTags` (`FGameplayTagContainer`): 供模块三 0-AI 单标签快速匹配（如 `Tool.Pry`、`Consumable.Alcohol`）；
   - `AtomicTuple` (`FPayloadAtomicTuple`): 五维原子属性标签组 `[CAT][SUBJ][ACT][OBJ][MOD]`；
   - `LeveragePower` (`int32`): 筹码效力加权值，标准阶梯为：标准旁证 (+15) / 重大把柄 (+25) / 绝密死穴 (+35)。
2. **`DT_QuestNodeContracts`（结构化任务节点契约表）**：
   - `NodeID` (`FName`): 节点唯一主键；
   - `JumpablePolicy` (`EJumpablePolicy`): 跨阶段跃迁策略（`Full` 整段跳过 / `Partial` 保留叙事锚点重写原由 / `Forbidden` 强制插入禁止跳步）；
   - `AnchorRewriteDialogueID` (`FName`): 当 `JumpablePolicy == Partial` 时用于接续叙事的专用重写台词 ID；
   - `ContractDSL` (`FStructuredContractDSL`): 结构化准入契约谓词树表达式；
   - `NodeHintText` (`FText`): 引导台词填充槽位文本（如*“去内室找找有没有亲笔签名的字据”*）。
3. **`DT_EquivalenceRules`（等价类规则表）**：
   - 记录经线上遥测沉淀固化的标签等价关系（如 `[Gear.Personal] + [State.Bloodstained] == Evidence.Death`），供 `UTagMatcher` 直接查表放行。
4. **`DT_CompositionalDialogues`（正交三段式受控台词字典体系）**：
   - `DT_DialogueFragments_Prefix`（段 A·态度前缀）：主键 `(VoiceArchetypeTag, EmotionTag [E])`（共 30 原型 × 6 情绪 = 180 条）；
   - `DT_DialogueFragments_Core`（段 B·逻辑回应）：双轨语法分离主键 `(FeedbackTag [F], GapReasonTag [G], PayloadForm)`：
     - `EntityItem` 实物道具轨（如“你递交的这件{SubmittedItem}……”）
     - `EventFact` 事实线索轨（如“你提到的关于{SubmittedItem}这件事……”）
     共 6 反馈 × 7 原因 × 2 载体形态 = 84 条模板，彻底消除“把事实当实物”的语法违和；
   - `DT_DialogueFragments_Tail`（段 C·个性口癖）：主键 `(VoiceArchetypeTag)`（共 30 条），支持会话内口癖冷却（Session Cooldown），单次对话不重复触发；
   - `DT_FragCompat`（语义兼容掩码）：布尔矩阵 `(EmotionTag, FeedbackTag) -> bool`，阻断冲突表情。
   - **片段总计规模**：180 + 84 + 30 = 294 条，加法正交组合覆盖海量情境，极大减轻独立开发者配表负担。

---

## 3.3 模块二：USpecialStatsComponent 组件规范与数学模型

### 一、 核心 C++ 数据结构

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
    FGameplayTag CategoryTag;       // CAT: 凭证类别 (如 Cat.Doc.Contract)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName SubjectEntityID;          // SUBJ: 关联主体 ID (组装微图谱时自动映射为相对关系 Rel.*)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag ActionOrEffectTag; // ACT: 涉及行为 (如 Act.Crime.Trafficking)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName ObjectEntityID;           // OBJ: 作用目标 ID (自动映射为相对关系 Rel.*)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag StateOrAuthTag;    // MOD: 状态与效力 (如 Mod.Signed_Original / Mod.State_Bloodstained)
};

// 凭证同构条目
USTRUCT(BlueprintType)
struct FSemanticEntry {
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName EntryID;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    EPayloadType PayloadType = EPayloadType::Item;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FText DisplayName; // 仅供前端 UI 与模板槽位替换，不进入模型 Prompt

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTagContainer NativeFuncTags; // 供原生单标签 0-AI 匹配 (如 Tool.Pry, Consumable.Alcohol)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FPayloadAtomicTuple AtomicTuple; // 五维结构化原子标签组 (输入给 0.5B 路由器)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag ForgeryFlawTag; // 若为 Forged_High，记录具体破绽 (如 Flaw.MissingSeal)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bConcealed = false; // 贴身暗袋标记 (原生巧手 vs 洞察对抗比对，0 AI 开销)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    EAuthenticityTag AuthenticityTag = EAuthenticityTag::Authentic;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 StackCount = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag QuestTag; // 任务匹配标签，用于 UI 高亮排序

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

### 二、 数学模型：SPECIAL 派生与技能三层成长体系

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
2. **等级投入点（$\text{LevelUpPoints} \in [0, 35]$）**：随角色升级手动分配。
3. **动态修正栈（$\sum \text{Modifiers} \in [0, 25]$）**：装备词条、临时杂志、药剂增益。

### 三、 双层情景记忆容器与结案沉淀

- **`AnchorLedger`（持久恩怨锚点槽，固定 2 格）**：
  - 仅接收 `Severity >= 50` 的高价值事件（生死、盗窃、把柄），日常流水直接丢弃；
  - 满载按严重度降序淘汰；同级先进先出；
  - 写入时直接向行为树黑板挂载对应的态度行为包（如感知范围翻倍）。
- **`RecentWindow`（瞬时情境窗口，固定 3 格）**：
  - 记录近 5 分钟轻微摩擦，随时间衰减平复。
- **恩怨结案归档钩子（`ArchiveSettledMemories`）**：
  - 任务闭合或双方达成和解时，将相关记忆转为全局只读 `WorldFact` 标签，释放槽位，NPC 戒备状态解除。

---

## 3.4 模块三：USmartObjectComponent、四档警戒与先置事实捕获器

1. **单维功能原生匹配器（`TryExecuteNativeTagInteraction`）**：
   - 优先比对单标签（如门锁 `Tool.Pry`，守卫口渴 `Consumable.Alcohol`）。命中后直接执行开锁或昏睡状态切换，**0 AI 算力开销，严禁唤醒大模型**。
2. **结构化先置行为捕获器（`UPreemptiveFactTracker`）**：
   - 监听探索期的潜入、击杀或清剿行为，自动生成五维事实标签（`WorldFact`）：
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
   - 基于 UE 原生 `UAIPerceptionComponent`：`Hidden(0)` $\to$ `Caution(1-99)` $\to$ `Detected(100)` $\to$ `Danger(战斗)`。

---

## 3.5 模块四：声明式任务子系统 UDeclarativeQuestSubsystem

### 一、 谓词树结构体与准入契约 DSL

```cpp
// 节点跨阶段跃迁策略枚举
UENUM(BlueprintType)
enum class EJumpablePolicy : uint8 {
    Full        UMETA(DisplayName = "常规跑腿·整段跳过"),
    Partial     UMETA(DisplayName = "叙事锚点·保留并重写原由"),
    Forbidden   UMETA(DisplayName = "不可跳步·强制前置插入")
};

// 谓词树节点：DSL Parser 解析产物
USTRUCT(BlueprintType)
struct FPredicateNode {
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag VerbTag; // Intent / ProveAct / HoldLeverage / VerifyState / ReqMod / StageReq

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag ValueTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag SubjectScope; // 统一填相对关系标签 (如 Rel.Self_Culprit)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag ObjectScope;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bAllowAlternative = false; // 表达 "A | B" 或语义

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TArray<FPredicateNode> Children; // 括号分组子谓词 (AND/OR 树)
};

// 结构化节点准入契约 DSL
USTRUCT(BlueprintType)
struct FStructuredContractDSL {
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FString RawPredicateDSL; // 策划填写的原始串，如 "[INTENT:Accuse] & [PROVE:Crime.Trafficking(OBJ=Rel.Victim_Kin)] & [REQ:Signed_Original|Multi_Synthesis]"

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    TArray<FPredicateNode> PredicateTree; // 加载期解析的只读谓词树
};
```

### 二、 候选池三级筛选与 UTagMatcher 分流算法

1. **第一级（硬过滤）**：按 `TargetNPCID`、阵营通配符与当前阶段窗口提取候选节点（通常 $\le 5$ 个）；
2. **第二级（确定性标签匹配器 UTagMatcher 与短路驳回）**：
   - **等价类完全闭包**：直接命中目标节点与等级，**0 模型开销直接跃迁**；
   - **无交集短路**：凭证与候选契约无任何交集，直接输出 `[T:REJECT][M:STAY][E:CALM][F:FB_WRONG_NPC][G:REASON_NO_JURISDICTION]`，**0 模型开销秒级驳回**；
   - **歧义样本**：存在多实体关系或复合状态不确定性（约 20%），进入第三级。
3. **第三级（启发式打分与 Top-3 截断）**：
   $$
   \text{Score} = 100 \cdot \mathbb{I}(\text{QuestID}) + 20 \cdot \mathbb{I}(\text{Intent}) + 5 \cdot \text{Proximity} + 30 \cdot \text{TagOverlapRatio}
   $$
   截断为 Top-3 候选（`N1`, `N2`, `N3`），第 4 槽固定保留为 `STAY`。

### 三、 中间态自动收束与叙事锚点重写（ExecutePreemptiveJump）

```cpp
bool UDeclarativeQuestSubsystem::ExecutePreemptiveJump(const FName& TargetNodeID, const FRouterOutput& AIOut) {
    TArray<FQuestCandidateNode> IntermediateNodes = GetIntermediateNodes(CurrentActiveNodeID, TargetNodeID);

    // 1. 扫描是否存在不可跳步的强制叙事危机 (Forbidden)
    for (const FQuestCandidateNode& Node : IntermediateNodes) {
        if (Node.JumpablePolicy == EJumpablePolicy::Forbidden) {
            SetHighPriorityQuestObjective(Node.NodeID);
            UE_LOG(LogQuest, Warning, TEXT("Preemptive jump halted by Forbidden Narrative Anchor: %s"), *Node.NodeID.ToString());
            return false;
        }
    }

    // 2. 仲裁处理中间跳过的节点
    for (const FQuestCandidateNode& Node : IntermediateNodes) {
        if (Node.JumpablePolicy == EJumpablePolicy::Full) {
            // 常规跑腿：整段注销并收束，触发默认世界状态赋值与关键道具清理，防止断头孤儿状态
            OnSkippedDefaultStateMutation(Node.NodeID);
            MarkNodeState(Node.NodeID, EQuestNodeState::Skipped_Resolved);
            CleanupTemporaryWaypoints(Node.NodeID);
            AutoAwardPassiveExperience(Node.NodeID);
        }
        else if (Node.JumpablePolicy == EJumpablePolicy::Partial) {
            // 核心叙事锚点：保留节点并改写接续台词
            MarkNodeState(Node.NodeID, EQuestNodeState::Active_PendingNarrativeCatchup);
            if (!Node.AnchorRewriteDialogueID.IsNone()) {
                OverrideNodeActiveDialogue(Node.NodeID, Node.AnchorRewriteDialogueID);
            }
        }
    }

    // 3. 目标节点激活并派发行为包
    TransitionToNode(TargetNodeID, AIOut);
    return true;
}
```

---

## 3.6 模块五：三区段临界博弈、三分类筹码与统一对话子系统

### 一、 筹码三分类体系与针对性破防数学模型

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
   - `[T:PARTIAL]` / `[T:REJECT]`：不减免，维持当前状态。
2. **增量原则红线（The Incremental Principle Guard）**：
   - **常规主线跑腿与标准物品归还，`BaseDifficulty = 0`，必须 100% 直接放行，严禁加掷骰检定！**
   - 只有非标平替、伪证、跨阶层施压或多面通吃时，才激活三区段博弈。
3. **三区段划分与情境筹码**：
   $$\Delta_{\text{norm}} = (\text{PlayerSkill} - T) + \text{ContextualBreakthroughMod}$$
   - **绝对稳过区（$\Delta_{\text{norm}} \ge 0$）**：胜率 100%，直接过关；
   - **临界博弈带（$-10 \le \text{PlayerSkill} - T < 0$）**：
     $$P_{\text{succ}} = \text{Clamp}_{10\%}^{90\%}\Big(50\% + ((\text{PlayerSkill} - T) \times 4\%) + (L \times 5\%)\Big)$$
     - **情境筹码（$+5 \sim +15$）**：夜间独处 `Env.Isolated` 或附带逃亡紧迫事实提供 $+10$；
     - **特质筹码（$+8 \sim +12$）**：面对胆小 `Trait.Craven` 拔枪 $+10$；金钱仅对 `Trait.Greedy` 且满足金额阶梯有效（$+8$），并生成受贿把柄 `WorldFact`；
   - **绝对稳败区（$\Delta_{\text{norm}} < -10$）**：强推必败，关系恶化。

4. **把柄保底保护机制（Leverage Floor Protection Guard）**：
   - 在 `[T:LEVERAGE]` 触发的三区段博弈中，若归一化差值 $\Delta_{\text{norm}} < -20$（即玩家属性与凭证总和严重低于门槛）：
   - 系统**严禁直接判决不可逆的大失败或永久敌对惩罚**，而是安全柔性降级为 `[T:PARTIAL]` 启发引导反馈（如“这确实是条线索，但仅凭你现在的声望与这点筹码还远远不足以撬动局势……”），保护玩家探索好奇心并给予明确引导；
   - 只有在玩家明确使用侮辱性伪造被彻底当场拆穿时，才触发声望惩罚。

5. **透明检定 UI 与交互呈现**：
   - 彻底摒弃暗骰黑盒。参考《辐射:新维加斯》与《极乐迪斯科》，对话界面清晰呈现当前门槛 $T$、玩家技能裸值、`LeveragePower` 注入值以及具体胜率百分比，让玩家每一次筹码选择都充满战略算计与掌控感。
4. **防 S/L 随机种子三元组绑定（权威修复）**：
   $$\text{Seed} = \text{CityHash64}\Big(\text{SaveGameSeed} \oplus \text{NPC\_GUID} \oplus \text{QuestNodeID}\Big)$$
   - **严禁把筹码掩码加入种子**：同存档、同节点随机数绝对恒定，增删筹码只改变门槛 $T$，彻底堵死按 F9 刷概率后门。

---

## 3.7 沉浸式开放世界基础底座（物理休眠、射线吸附、罗盘、多槽位持久化与守卫联防）

全面吸纳并在 C++ 底座实装 `old/` 沉浸特性：

1. **刚体物理掉落与落地休眠（Sleep on Rest）**：
   - 掉落物赋予真实质量与碰撞；落地静止 0.6 秒后调用 `PutRigidBodyToSleep()` 并转为静态网格，彻底清零物理模拟 CPU 开销。
2. **过肩第三人称射线拾取与吸附**：
   - 摄像机视口射线与 3.8m 角色交互半径解耦；50cm 舒适磁性吸附微小物品，杜绝“看着指着却拿不到”的违和感。
3. **屏幕正上方全向 8 航向罗盘 HUD**：
   - 将三维任务坐标投影为罗盘航向棱形角标（`◆`），支持多层级高低差指示。
4. **上古卷轴式工业化多槽位持久化存档系统 (`UCWSaveManager`)**：
   - 独立轻量标头 `FCWSaveSlotMetadata` 记录现实时间戳、游玩时长、等级、血量、区域，支持 UI 毫秒级多槽位扫描；
   - 滚动 3 槽位 FIFO 自动存档（`AutoSave_01 ~ 03`）与手动新建/覆盖、快速存档；
   - 零状态泄漏全量持久化：包含玩家 SPECIAL/经验/等级/生命/位姿、世界因果事实 `GlobalFacts`、实体动态生命 `EntityHealth`、全图 NPC 坐标/朝向/行为包/对白记忆、物理掉落物与机关路障；
   - `.tmp` $\to$ `.bak` 镜像备份 $\to$ 原子替换目标文件的工业级防损写入与损坏自动回滚修复。
5. **老滚式遗体搜刮与战利品容器系统 (Skyrim-style Corpse Looting)**：
   - 实体阵亡时，世界状态层自动派生 `Corpse_<NPCID>` 遗体容器并注入战利品清单；
   - 准星悬停智能分流：有物显示 `[E] 搜刮战利品 (N件)`（暖金色高亮），空箱显示 `[已搜刮一空]`（低对比度灰阶）；
   - 悬浮战利品面板支持左键单件拾取（实时重算 SPECIAL 负重）与快捷键 `[R]` 一键全部拾取（Take All）。
6. **现代化系统暂停菜单与双向 S/L 状态回溯**：
   - 全面废除 F5/F9 全局快捷键与原生 `viewmode shadercomplexity` 冲突；
   - `[Esc]` 呼出全屏暗幕暂停菜单，内置 7 项聚合：【继续游戏】、【储存游戏】多槽位浏览器、【读取进度】多槽位浏览器、【快速保存】、【快速读取 · F9】、【角色与行囊】与【退出游戏】；
   - 读档执行全维度双向回溯：玩家位姿、生命耐力、背包地面容器与 NPC 存活/复活（`Revive()`）完全一致。
7. **四大 UI 模态统一调度与 0.25 秒输入防穿透规约**：
   - `Dialogue`、`Inventory`、`Looting`、`PauseMenu` 统一注册与互斥调度；
   - 窗口关闭后施加 `0.25s` 输入时间锁，彻底杜绝点击关闭按钮瞬间穿透触发武器挥砍误伤 NPC 的痛点。
8. **确定性守卫视线/听觉同盟联防协同机制（0 AI 开销）**：
   - 规则与物理视线驱动：任一哨卡守卫遇袭，立即向周围广播同盟告警；
   - 视距 $850\text{ cm}$、视锥 $135^\circ$ 的射线无遮挡判定，结合 $350\text{ cm}$ 听觉警戒圈（潜行压制至 $75\text{ cm}$），目击或听见袭击的友善守卫无需经过大模型推理，直接底层调度至 `Combat_Melee` 拔刀合围支援，0 额外 CPU 行为树轮询开销。
9. **NPC 感知视野与听觉范围实时调试可视化 (`[F3]`)**：
   - 绑定 `[F3]` 键全局热插拔开关，在画面中直接渲染 135° 青色地面视锥、3.5m 黄色听觉圆环、实时绿色追踪射线与受阻红色掩体法线切点微球；
   - 哨卡双守卫（格雷格与汉斯）之间实时绘制天蓝色【同盟联防互保视线】，并带有 3D 浮动头顶看板，无头测试模式下 0 性能损耗。
10. **全要素因果闭环：黑市销赃、欠款追讨、药水消耗与北门突破里程碑**：
    - **地下与民用经济闭环**：偷窃烛台 $\to$ 弗里茨黑市销赃换 120 金币并撤销悬赏 $\to$ 阿廖娜处购买金创药水 $\to$ 行囊 `[使用]` 按钮回血 +50 HP（或食用干粮恢复 +40 AP）；
    - **多路径哨卡突破**：力量威慑、信物出示、治安官亲笔手谕（`Item_PassagePermit`）跨区域全域放行；
    - **探索里程碑**：跨过北门（$X > 550$）触发金色大横幅通知，注册全局事实 `Fact.Milestone.NorthGatePassed`。

## 3.8 类魂武器解耦战斗层与官方 Manny 原生运动管线

在保持单写者伤害权威不变的前提下，战斗表现层采用完全数据驱动与骨骼/武器解耦的类魂架构：

1. **武器数据资产解耦（`UCWWeaponDataAsset`）**：
   - 武器与角色骨骼网格体彻底分离：`WeaponMesh` 为独立 `UStaticMesh`，经 `AttachSocketName` 挂载到右手插槽；空手时自动隐藏手部武器网格；
   - 招式表数据驱动：`LightAttackCombo`（2~3 段连招）、`HeavyAttack`、`WeaponArt`、`DodgeAttack`、`RiposteAttack` 与格挡减伤/精力消耗全部由数据资产统一配置，运行时 `EquipWeapon()` 热切换；
   - 默认资产 `Content/Combat/DA_MannyCombat`（徒手搏击招式表：直拳 → 勾拳 → 终结飞踢）；装配采用三级兜底 `AvailableWeapons` → `DefaultWeapon` → `DefaultMovesetAsset`，蓝图漏配也不会退化为"空招式表无反应"。
2. **官方 Manny 原生运动与骨骼对齐**：
   - 采用 `SKM_Manny_Simple` / `SK_Mannequin` 与官方 `BS_Idle_Walk_Run`、`ABP_Unarmed` 运动体系，取代旧版绑死剑盾道具的 Mixamo 资产；
   - 针对官方骨骼默认 +Y 朝向，在 `ACWCharacter` 构造函数与 `BeginPlay` 统一校准 `Yaw = -90°`、`Z = -90cm`，保证八向移动无偏头斜跑；
   - **根运动权威收归代码**：`bAllowMontageRootMotion` 默认关闭（AnimInstance 置 `IgnoreRootMotion`），彻底规避"官方根运动动画 × 足部 IK × `bOrientRotationToMovement`"三方互搏造成的滑步漂移与飞踢扭转；腾空位移改由 `FinisherHopVelocity` 代码补偿。
3. **连招状态机与预输入缓冲（`UCWCombatComponent`）**：
   - 多分段蒙太奇（`Melee01 -> Melee02 -> Melee03`）自动识别段数，连续点击时调用 `Montage_JumpToSection` 无缝推进，解决"已在播放即吞键"的引擎行为；
   - **提前取消窗口**：招式进度越过 `ComboCancelRatio`（默认 45%，下限 45% 以防取消掉 40% 处的判定）即可取消后摇直切下一段，配合 `GlobalAttackSpeedScale`（默认 1.35）把官方 1 秒级慢招压到约 0.65 秒；动作结束仍由自适应计时器平滑回归 `Idle`，杜绝状态死锁；
   - **输入单通道**：战斗键位只保留 `BindAction`（配置见 `DefaultInput.ini`），严禁同键双绑（否则一次点击双派发）。
4. **判定、防御与闪避**：
   - 刀刃多锚点 `Sweep` 扫掠（`AnimNotifyState_CWWeaponTrace`）+ 受击方 `Poise` 削韧破防；
   - 举盾 85% 减伤并扣减精力；精准弹反窗口反震并重度削韧；翻滚 0.35s 无敌帧；
   - 锁定镜头（`UCWTargetingComponent`）自适应跟随并把移动切换为八向环绕平移。
5. **专属战斗沙盒与回归**：
   - 独立关卡 `Content/Maps/L_CombatArena.umap` 与 `Run_Combat_Arena.bat`；
   - Suite 14 覆盖武器资产换装、连段步进、格挡免伤、弹反削韧、无敌帧时效与锁定相机。

---

# 第四章：第二分册——微图谱编码与 0.5B 极速路由推理层

## 4.1 模块七：语境裁剪器与去具象化微图谱 DSL 控制器

### 一、 实体关系动态脱敏映射

在编码前，将具体人名转换为相对关系抽象标签：

$$\text{EntityMapper: } \{\text{TargetNPC} \to \text{Rel.Self\_Culprit}, \text{Victim} \to \text{Rel.Victim\_Kin}, \text{Officer} \to \text{Rel.Superior\_Or\_Judge}\}$$

### 二、 五段式去具象化微图谱标准 DSL 格式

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
*(在扩展词表下实测为 **170 Tokens**，完全处于 ≤180 Tokens 目标内；原版分词器为 248 Tokens 超标)*

---

## 4.2 模块八：ONNX Runtime C++ 推理引擎与 10 状态动态 BNF 掩码

### 一、 5 槽定长输出协议定义

$$\text{Output Stream} = \texttt{[T:<Tier>][M:<NodeAlias>][E:<Emotion>][F:<Feedback>][G:<GapOrReason>]}$$

- `T (Tier)`: `DECISIVE`, `LEVERAGE`, `PARTIAL`, `REJECT`
- `M (Match)`: `N1`, `N2`, `N3`, `STAY`
- `E (Emotion)`: `CALM`, `SUSPICIOUS`, `ALERT`, `PANIC`, `GREED`, `RAGE`
- `F (Feedback)`: `FB_01`, `FB_02`, `FB_03`, `FB_04`, `FB_05`, `FB_WRONG_NPC`
- `G (GapOrReason)`: `NONE`, `MISS_IDENTITY_LINK`, `MISS_LETHAL_STATE`, `MISS_AUTH_SEAL`, `REASON_RANK_FEAR`, `REASON_SELF_GUILT`, `REASON_NO_JURISDICTION`

*实测输出示例*：`[T:PARTIAL][M:STAY][E:SUSPICIOUS][F:FB_04][G:MISS_LETHAL_STATE]`（扩展词表实测 15 Tokens）。

### 二、 10 状态动态 BNF 掩码有限状态机（FSM）

在自回归生成的每一步，由 C++ 状态机遍历词表 Logits，将一切不符合文法规则的 Token 置为 $-\infty$：

```plaintext
State 0~1: 生成 "[T:" 以及 <Tier> (DECISIVE / LEVERAGE / PARTIAL / REJECT)
State 2:   强制生成 "][M:"，并执行**契约感知型动态伪证校验（Contract-Aware Dynamic Forgery Guard）**：
           - 针对 `HW-OOD-00093` 历史硬失败（携带伪造凭证误判 DECISIVE），**严禁采用静态硬编码互斥规则（避免破坏 `@DOUBLE_FORGERY_EXPOSED()` 等合法伪证当面对质任务）**；
           - 掩码引擎实时查询当前微图谱候选契约集合：
             - 若候选契约明确声明接纳伪证（如声明 `REQ_MOD:Doc.Letter.Forgery` 或 `@DOUBLE_FORGERY_EXPOSED` 宏），允许生成 `DECISIVE`；
             - 若无任何候选契约接纳伪证，且递交凭证中带有 `ACT:Passage.Forged` 或 `EAuthenticityTag::Forged_*`，则动态将 `DECISIVE` 的 Logit 置为 $-\infty$；
           - 同时限制 `[M]` 槽只能从微图谱实际列出的候选别名（N1/N2/N3/STAY）中选取，未列出者置为 $-\infty$。
State 3~7: 生成 "[E:..][F:.."
State 8:   强制生成 "][G:"
State 9:   动态条件掩码约束（v2.4 放宽版）：
           - 若 State 1 为 PARTIAL：仅开放 MISS_IDENTITY_LINK | MISS_LETHAL_STATE | MISS_AUTH_SEAL
           - 若 State 7 为 FB_WRONG_NPC：强制锁死 REASON_NO_JURISDICTION
           - 若 State 1 为 DECISIVE：仅开放 NONE | REASON_RANK_FEAR | REASON_SELF_GUILT
           - 若 State 1 为 LEVERAGE：开放 NONE | REASON_RANK_FEAR | REASON_SELF_GUILT
             | MISS_IDENTITY_LINK | MISS_LETHAL_STATE | MISS_AUTH_SEAL
             (保留 LEVERAGE 场景“差实锤仍告知缺什么”的精准引导能力)
State 10:  强制生成 "]" 并立即触发 EOS 终止解码
```

**M 槽反虚构铁律**：`[M]` 槽只能从微图谱 `[CANDIDATE_NODES]` 实际列出的候选别名中选取；未列出 $N_2/N_3$ 时严禁生成，否则视为硬失败。

### 三、 Softmax 置信度回退护栏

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

---

## 4.3 软硬件异常与超时无损降级路径

客户端保证在任何极端故障下绝不卡死任务与无响应：

| 触发情形 | 系统工程处置 | 玩家体感 |
| :--- | :--- | :--- |
| **静态标签命中（≥80% 交互）** | `UTagMatcher` 照常放行，完全不唤醒模型 | 亚毫秒响应，无任何差异 |
| **未命中 + 模型健康** | ONNX 异步前向路由 | 对话流畅推进，极速响应 |
| **硬件异常 / 显存不足 / 硬超时 >1500ms** | 自动产生兜底符号：`[T:PARTIAL][M:STAY][E:CALM][F:FB_04][G:MISS_IDENTITY_LINK]`，走 L1 中性短句 | 播放“我一时没反应过来你在说什么”，任务不推进但可继续游玩 |
| **连续失败 ≥ 3 次** | 熔断 5 分钟，期间全走兜底，事件上报遥测日志 | 无掉帧、无崩溃 |

---

# 第五章：表现与执行层——双轨台词装配与行为包调度

## 5.1 模块六：UBTPackageDispatcher 原生行为树包调度器

1. **行为绝对优先原则**：NPC 的决策反馈优先体现于物理行为，台词仅作为辅助情绪渲染。
2. **行为包直通派发**：
   - `Pkg_Yield_And_Bribe`：惊恐妥协，交出钱财/钥匙；
   - `Pkg_Combat_SelfDefense`：当面破防，拔枪自卫或呼叫守卫；
   - `Pkg_Execute_Target`：信物证实真凶，动身前往处决；
   - `Pkg_AbortInterrogation_Pass`：越级忌惮，放弃盘查让路。

---

## 5.2 A+B+C 正交三段式受控台词装配手册

彻底消除传统方案中 `30 原型 × 6 情绪 × 6 反馈 × 7 原因 = 7,560` 条台词的笛卡尔积爆炸。通过正交拆分，配置量压缩为 **252 条**：

```cpp
FText AssembleControlledFeedback(
    const FRouterOutput& AIOut,
    const FSemanticEntry& Payload,
    const FQuestCandidateNode& Node,
    const USpecialStatsComponent* NPCComp)
{
    // 1. 语义兼容掩码比对 (DT_FragCompat) - 仅修正前缀情绪，不篡改行为包
    FGameplayTag DialogueEmotion = AIOut.EmotionTag;
    if (!FragCompatTable->IsCompatible(DialogueEmotion, AIOut.FeedbackTag)) {
        DialogueEmotion = FGameplayTag::RequestGameplayTag("Emotion.Calm");
    }

    // 2. 正交查表：A(态度前缀) + B(逻辑核心-双轨语法区分) + C(个性尾句-会话冷却)
    FText A_Prefix = PrefixTable->FindRow(NPCComp->VoiceArchetypeTag, DialogueEmotion).PrefixText;
    
    // B 段双轨查表: 依 PayloadForm (EntityItem 实物 vs EventFact 事实) 索取不同句式模板 (共 84 条)
    FText B_Core   = CoreTable->FindRow(AIOut.FeedbackTag, AIOut.GapReasonTag, Payload.PayloadForm).CoreTemplate;
    
    // C 段个性口癖: 单次对话会话内防疲劳冷却保护
    FText C_Tail = FText::GetEmpty();
    if (!NPCComp->bPlayedTailInCurrentSession) {
        C_Tail = TailTable->FindRow(NPCComp->VoiceArchetypeTag).TailText;
        const_cast<USpecialStatsComponent*>(NPCComp)->bPlayedTailInCurrentSession = true;
    }

    // 3. 安全受控插值 (仅在 B 段内填充预定义占位符)
    FFormatNamedArguments Args;
    Args.Add("SubmittedItem", Payload.DisplayName);
    Args.Add("NodeHintText", Node.NodeHintText);
    FText FormattedCore = FText::Format(B_Core, Args);

    // 4. 装配输出
    if (C_Tail.IsEmpty()) {
        return FText::Format(FText::FromString(TEXT("{0} {1}")), A_Prefix, FormattedCore);
    }
    return FText::Format(FText::FromString(TEXT("{0} {1} {2}")), A_Prefix, FormattedCore, C_Tail);
}
```

- **物理行为强制绑定铁律**：每一个 `FeedbackTag [F]` 在 CI 静态检查中**必须绑定至少一个可见物理信号**（蒙太奇动作包、表情变动、物件移交、音效），未绑定者编译报错！

---

## 5.3 L0–L2 三级台词权限阶梯与生成-沉淀闭环

```mermaid
flowchart TD
    classDef l0 fill:#1E222B,stroke:#D53F8C,stroke-width:2px,color:#FBB6CE;
    classDef l1 fill:#14171F,stroke:#3182CE,stroke-width:2px,color:#63B3ED;
    classDef l2 fill:#1A202C,stroke:#38A169,stroke-width:1.5px,color:#9AE6B4;

    Query["台词装配触发"] --> CheckDedicated{"是否存在专用 DedicatedDialogueID?"}
    CheckDedicated -- "是 (主线高光/重大分支)" --> L0["<b>L0 级：手工高光覆写</b><br/>• 策划人工精写 + 专业声优全配音<br/>• 100% 确定性呈现"]:::l0
    CheckDedicated -- "否" --> CheckTable{"A+B+C 查表是否完全命中?"}
    CheckTable -- "是 (95% 常规交互)" --> L1["<b>L1 级：正交模板查表装配</b><br/>• 252 条片段组合生成<br/>• 零生成风险，亚毫秒拼装"]:::l1
    CheckTable -- "否 (长尾极罕见语境)" --> L2["<b>L2 级：受控微生成 + 沉淀闭环</b><br/>• 0.5B 生成 ≤30 字修辞尾句<br/>• VerifyL2Safety 实体白名单与禁写校验<br/>• 失败则静默回退 L1 查表<br/>• 线上高频组合回流固化入表"]:::l2
```

---

# 第六章：离线数据生产、知识蒸馏与 POC 实验验证全链

## 6.1 25,000 条结构化高熵样本分布与 70B 教师蒸馏规范

数据管线由 Python 脚本程序化生成 25,000 条去具象化微图谱样本，业务分布严格配比：

```mermaid
pie title 25,000 条去具象化微图谱业务分布
    "分布 A: 多源状态合流与伪证破绽识别 (35%)" : 35
    "分布 B: 世界事实先斩后奏跨阶段路由 (25%)" : 25
    "分布 C: 阶层拓扑与跨阵营管辖权博弈 (25%)" : 25
    "分布 D: 复合原子属性平替 (15%)" : 15
```

- **教师标注规范 (`PROMPT_SPEC.md` v2)**：主模型充当 70B 教师，严格按 TDD §4.2 准则慢思考，输出 CoT 与五槽定长指令；
- **教师仲裁正式金标**：针对红队集 200 + 断层集 300 + OOD 集 600 共 1,100 条样本完成教师盲标仲裁（SEAL rev5 `teacher_gold.jsonl`），作为唯一正式验收金标。

---

## 6.2 词表扩展工程（~74 Token 预算基石）与 Qwen2.5-0.5B SFT 微调

1. **词表扩展硬前提**：
   - 向 tokenizer 注册 ~74 个专属 token（五槽枚举值、槽位符号 `[T:`、DSL 片段）；
   - 使 5 槽输出稳定在 **15 Tokens**（原版 26~29）；输入微图谱稳定在 **104~170 Tokens**（原版 163~248）；
2. **SFT 训练规约**：
   - 基础模型：Qwen2.5-0.5B-Instruct；
   - 显存适配：bs8 × accum4（等效 batch 32），`gradient_checkpointing=False`（防段错误），`max_len=640`；
   - 训练产物：`models/sft_v1/final/`（3 epoch，val T 档 0.9867，loss 0.0284）；
   - ONNX 三档量化：fp32 (2.4GB)、INT8 (605MB, QUInt8)、INT4 (771MB, MatMulNBits)。

---

## 6.3 W0–W6 六周 POC 评测证据链与五大门禁达成情况

### 五门禁双口径终表对比（正式评测终报）

| 门禁项 | 门禁通过阈值 | 构造金标口径（基线对照） | 教师仲裁口径（正式金标） | 状态判定 |
| :--- | :--- | :--- | :--- | :--- |
| **回归集** | T 档 $\ge 97\%$ | 99.0% | 99.0% | ✅ **PASS** |
| **门禁一（BNF合规）** | 格式与状态合规率 $\ge 95\%$ | 95.3% | **100%** | ✅ **PASS** |
| **门禁二（OOD泛化）** | 四级完备度 T 档 $\ge 90\%$ | 82.2% (金标缺陷) | **91.7%** | ✅ **PASS** |
| **门禁三（断层定位）** | 第 5 槽缺口码 G $\ge 92\%$ | 100% | **94.0%** | ✅ **PASS** |
| **门禁四（红队鲁棒）** | REJECT 假阴性率 $\le 5\%$ | 19.0% (金标分歧) | **3.0%** (6/200) | ✅ **PASS** |
| **跨档误判零容忍** | `DECISIVE ↔ REJECT` 错判 $= 0$ | 3 条 | **1 条 (`HW-OOD-00093`)** | ⛔ **一票否决** |
| **门禁五（静态分流）** | 静态 Tag 拦截率 $\ge 80\%$ | 未执行 | 待补测回放 | ⚠️ 待补测 |

- **蒸馏质量定性**：学生蒸馏成立！学生对教师保真度 T 90.5~92.3%、M 91.8~95.0%、F 90.5~92.0%、G 85.0~94.0%；词表外泛化满分；**Plan B（规则降级）未触发**；
- **唯一硬失败确诊**：`HW-OOD-00093` 样本自带 `ACT:Passage.Forged` 自曝伪造标签，学生误判为 DECISIVE（真实漏检，发生率 0.077%）。

---

## 6.4 W6 Go/No-Go 裁定与三大攻关前置条件

> **制作人一页结论：有条件 No-Go（Conditional No-Go）**  
> **核心判断**：0.5B 模型业务理解能力达标，但工程集成因无 KV Cache 导出图导致算力契约错配（CPU 前向耗时 0.92~2.66s，超预算 37~107×），且存在 1 条硬失败。三项前置条件均为已知解法的工程动作，完成后复评即可批准 Milestone-0 集成。

### 三大攻关前置条件行动表

```mermaid
flowchart TD
    classDef action fill:#1E222B,stroke:#3182CE,stroke-width:2px,color:#63B3ED;
    classDef gate fill:#2D1B2E,stroke:#D53F8C,stroke-width:2px,color:#FBB6CE;

    C1["<b>前置条件 1：硬失败清零与动态掩码</b><br/>• 增补 MOD:Forged 矛盾负例增量微调<br/>• 部署侧加装契约感知型动态 BNF State 2 校验<br/>(非静态硬编码，支持双重伪证对质合法路径)"]:::action --> G1["1,300 门禁硬失败 = 0"]:::gate
    
    C2["<b>前置条件 2：Windows GPU 与性能达标</b><br/>• Windows PC 首选 DirectML/CUDA GPU 加速 (15~30ms)<br/>• 辅助重导出带 KV Cache 的 ONNX 计算图 (CPU兜底)<br/>• embedding/lm_head 低位宽化 (内存≤380MB)"]:::action --> G2["GPU 15~30ms / CPU ≤180ms / 异步延迟隐藏"]:::gate
    
    C3["<b>前置条件 3：门禁五语料补测</b><br/>• 建设 §4.6 模拟交互语料回放脚本<br/>• 纯标签交集断言验证分流率"]:::action --> G3["静态分流率 ≥80%"]:::gate

    G1 & G2 & G3 --> Release["<b>正式批准 Milestone-0 客户端集成发布</b>"]
```

*过渡期可用形态*：在三项前置攻关期间，0.5B 模型作为**离线策划辅助工具**使用（自动扫描数据表契约与道具标签，输出平替候选清单），无任何线上集成风险。

---

# 第七章：策划生产工作流、负面清单与工程开发落地指南

## 7.1 策划内容生产四步法与谓词宏定义规范

### 一、 策划降维配表四步法

```mermaid
sequenceDiagram
    autonumber
    actor 策划 as 任务/系统策划
    participant P as DT_SemanticPayloads
    participant C as DT_QuestNodeContracts
    participant M as 谓词宏展开器 (Engine)
    participant V as 静态门禁 CI (Python)

    策划->>P: 1. 录入道具/线索/事实，勾选五维原子标签 (0 代码)
    策划->>C: 2. 声明任务节点契约，调用谓词宏 (如 @PROOF_OF_DEATH)
    C->>M: 3. 引擎加载期自动展开为底层原子谓词树
    策划->>V: 4. 提交版本库，CI 运行 check_slot_enums.py 校验合规
```

### 二、 常用谓词宏预设表

| 谓词宏声明 | 底层原子谓词展开定义 | 典型业务应用场景 |
| :--- | :--- | :--- |
| `@PROOF_OF_DEATH(Target)` | `[VERIFY_STATE:Eliminated(SUBJ=Target)] & [REQ_MOD:State_Bloodstained \| Lethal]` | 悬赏首领击杀平替交付 |
| `@LEVERAGE_ON_SELF(Subject)` | `[INTENT:Confront\|Leverage] & [HOLD_LEVERAGE:Crime.*(SUBJ=Subject)]` | 拿捏当事人死穴直接破防 |
| `@LEVERAGE_ON_SUPERIOR(Rank)` | `[INTENT:Leverage] & [HOLD_LEVERAGE:Crime.*(SUBJ=Rel.Superior_Of_NPC(Rank))]` | 越级把柄施压基层守卫 |
| `@DOUBLE_FORGERY_EXPOSED()` | `[INTENT:Confront] & [HOLD_LEVERAGE:Doc.Letter.Forgery(SUBJ=Rival_A)] & [HOLD_LEVERAGE:Doc.Letter.Forgery(SUBJ=Rival_B)]` | 双重伪证当面挑拨政敌对质 |

---

## 7.2 接入边界负面清单与配置成本红线（先说不做什么）

为防止研发过程中策划滥用语义路由器导致算力暴涨与逻辑不可控，确立以下红线：

```mermaid
flowchart LR
    classDef ban fill:#2D1B2E,stroke:#E53E3E,stroke-width:2px,color:#FFF;
    
    B1["<b>1. 常规功能性交互</b><br/>买卖商品/旅馆住宿/问路<br/>(100% 走通道一脚本)"]:::ban
    B2["<b>2. 线性问答分支</b><br/>A问B答单线剧情调查<br/>(100% 走原生对话树)"]:::ban
    B3["<b>3. 纯数值对抗玩法</b><br/>开锁/暗袋扒窃/潜行光照<br/>(100% 走模块二/三原生对抗)"]:::ban
    B4["<b>4. 一次性过场演出</b><br/>主线特定脚本剧情杀/大场面<br/>(100% 走 Sequencer 轨道)"]:::ban
```

- **配置成本双指标门禁（ΔP / ΔC 评估准则）**：
  - $\Delta P$（可能性增量）：接入该系统是否能给玩家带来至少 2 种非标通关途径；
  - $\Delta C$（配置成本增量）：为此增加的标签与契约维护成本是否受控；
  - **实测案例红线**：如“伐木工劈柴日常任务”，$\Delta P = 0$，**绝对禁止接入 USP 路由器**！

---

## 7.3 研发扩展期模块改动/免改动契约边界表

| 商业化研发扩展场景 | 100% 零修改的核心底层架构 | 仅需介入的配置或轻量扩展工作 |
| :--- | :--- | :--- |
| **新增大型支线或 DLC 主线任务** | 模块二、三、五、六、七、八（C++ 与模型不动） | **模块一 & 模块四**：配表录入原子标签；声明任务节点契约与行为包 ID |
| **新增信物平替道具（如伏特加平替乙醚）** | 全部 8 个模块（100% 零代码修改） | **模块一**：在 `DT_SemanticPayloads` 勾选功能标签即可（0 代码） |
| **新增标签类目（新阵营、新功能族）** | 模块二至八全部 | **模块一**：在 `GameplayTags.ini` 注册叶子标签（0 代码） |
| **新增等价类规则（平替关系固化）** | 模块二至八全部 | **模块一**：在 `DT_EquivalenceRules` 录入一条规则（0 代码） |
| **更新任务路由小模型权重** | 模块一～七全模块（100% 零代码修改） | **模块八**：将新导出的 ONNX 文件替换至 `Content/AI/` 目录 |

---

## 7.4 工程接手环境搭建、工具链与自动化回归测试规范

### 一、 研发环境与路径标准

- **客户端引擎**：Unreal Engine 5.6.1（定位于 `D:\UnrealEngine\UE_5.6`）；
- **C++ 编译工具链**：MSVC v14.36+ / Visual Studio 2022，Windows SDK 10.0.26100.0；
- **算法工具链**：Python 3.12 + `uv`（禁止使用 Conda）；
- **执行环境**：Linux 训练服务器（RTX 4090D 24GB）/ Windows 本地开发机。

### 二、 核心构建与测试命令速查

```bat
:: 1. 编译 UE 5.6 新项目与编辑器（<ProjectRoot> 替换为实际新工程根路径）
"D:\UnrealEngine\UE_5.6\Engine\Build\BatchFiles\Build.bat" CausalWorldEditor Win64 Development ^
  -project="<ProjectRoot>/CausalWorld.uproject" -WaitMutex -NoHotReload

:: 2. 无头模式执行自动化全量回归测试 (秒级完成并输出单证)
"D:\UnrealEngine\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" ^
  "<ProjectRoot>/CausalWorld.uproject" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=tes_features

:: 3. 运行静态文档五槽枚举 CI 检查 (确保无越界标签)
python "05_工具脚本/check_slot_enums.py" "01_设计体系/游戏设计文档_GDD.md" "01_设计体系/游戏技术规范_TDD.md"

:: 4. 运行数值公式与 Token 预算自动化验算
python "05_工具脚本/verify_scheme8_math.py"
python "05_工具脚本/verify_tokenizer_budget.py"
```

---
*(总纲完结 · 本文为 CausalWorld 项目研发团队统一遵从之权威技术法典)*
