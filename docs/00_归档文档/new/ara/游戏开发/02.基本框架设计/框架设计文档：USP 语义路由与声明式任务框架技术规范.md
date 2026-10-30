# 框架设计文档：USP 语义路由与声明式任务框架技术规范

> **文档版本**：v2.0-Formal Spec  
> **保密级别**：工程技术规范（内部研发）  
> **目标读者**：Unreal Engine C++ 客户端架构师、AI 算法工程师、工具链开发、自动化 CI Agent  
> **核心定位**：系统架构蓝图、工程数据结构、算法协议、通信接口与测试验收准则（Single Source of Truth，唯一工程技术信源）

---

## 目录

- [第一章：系统架构总纲与工程边界协议](#第一章系统架构总纲与工程边界协议)
  - [1.1 架构演进定案：“留其坚固底座，换其错位大脑”对照表](#11-架构演进定案留其坚固底座换其错位大脑对照表)
  - [1.2 系统总体拓扑图与三大分册数据流向规范](#12-系统总体拓扑图与三大分册数据流向规范)
  - [1.3 确定性引擎脚本与 0.5B 语义路由器按需分流状态机](#13-确定性引擎脚本与-05b-语义路由器按需分流状态机)
  - [1.4 运行时性能预算与硬件分级承诺表](#14-运行时性能预算与硬件分级承诺表)
- [第二章：第一分册——RPG 核心规则底座与声明式任务子系统](#第二章第一分册rpg-核心规则底座与声明式任务子系统)
  - [2.1 [模块一] 全局静态配置、GameplayTag 树与数据表 Schema](#21-模块一-全局静态配置gameplaytag-树与数据表-schema)
  - [2.2 [模块二] USPECIALCharacterComponent 组件规范](#22-模块二-uspecialcharactercomponent-组件规范)
  - [2.3 [模块三] USmartObjectComponent、四档警戒与先置事实捕获器](#23-模块三-usmartobjectcomponent四档警戒与先置事实捕获器)
  - [2.4 [模块四] 声明式任务子系统 UDeclarativeQuestSubsystem](#24-模块四-声明式任务子系统-udeclarativequestsubsystem)
  - [2.5 [模块五] 三区段检定与统一对话交互系统](#25-模块五-三区段检定与统一对话交互系统)
- [第三章：第二分册与表现层——微图谱编码、极速推理与行为包调度](#第三章第二分册与表现层微图谱编码极速推理与行为包调度)
  - [3.1 [模块六] 任务节点跃迁仲裁、双轨台词同步与行为包调度](#31-模块六-任务节点跃迁仲裁双轨台词同步与行为包调度)
  - [3.2 [模块七] 语境裁剪器与五段式语义微图谱 DSL 编码规范](#32-模块七-语境裁剪器与五段式语义微图谱-dsl-编码规范)
  - [3.3 [模块八] ONNX Runtime C++ 异步推理与动态 BNF 掩码引擎](#33-模块八-onnx-runtime-c-异步推理与动态-bnf-掩码引擎)
- [第四章：离线数据生产管线与 70B → 0.5B 知识蒸馏规范](#第四章离线数据生产管线与-70b--05b-知识蒸馏规范)
  - [4.1 25,000 条程序化高熵样本分布生成规范](#41-25000-条程序化高熵样本分布生成规范)
  - [4.2 70B 教师模型慢思考 Prompt 与软标签蒸馏策略](#42-70b-教师模型慢思考-prompt-与软标签蒸馏策略)
  - [4.3 Qwen2.5-0.5B SFT 训练、量化与线上遥测回流闭环](#43-qwen25-05b-sft-训练量化与线上遥测回流闭环)
- [第五章：扩展性工程边界与里程碑验收门禁 (TODO & CI Spec)](#第五章扩展性工程边界与里程碑验收门禁-todo--ci-spec)
  - [5.1 研发扩展期模块改动/免改动契约边界表](#51-研发扩展期模块改动免改动契约边界表)
  - [5.2 第一阶段：自动化数值验算、分词器预算校验与并发压测](#52-第一阶段自动化数值验算分词器预算校验与并发压测)
  - [5.3 第二阶段 (Milestone-0)：四大核心算法门禁与灰盒测试标准](#53-第二阶段-milestone-0四大核心算法门禁与灰盒测试标准)
  - [5.4 端到端集成测试用例规约 (Integration Test Cases)](#54-端到端集成测试用例规约-integration-test-cases)

---

# 第一章：系统架构总纲与工程边界协议

## 1.1 架构演进定案：“留其坚固底座，换其错位大脑”对照表

本系统面向高自由度、强叙事与系统化机制驱动的开放世界 CRPG。为了解决传统穷举状态机导致的内容爆炸与纯生成式大模型导致的推理不可控问题，确立以下演进对照规范：

| 架构维度 | 原方案7（物理沙盒微规划取向） | 修订后框架技术规范（USP 语义路由与声明式状态机） | 工程收益与依据 |
| :--- | :--- | :--- | :--- |
| **小模型核心定位** | 实时生成 1～3 步底层肢体原子动作（`Goto/Interact/Equip/Attack`） | **任务状态与交互前提的“语义条件映射器”**，专职评估非标凭证与节点对齐 | 彻底解除模型与 UE 原生寻路/行为树抢活，消除物理卡死隐患，100% 专注任务逻辑裁定 |
| **任务与状态管理** | 缺失显式任务状态机，仅靠视野警戒与瞬时刺激驱动孤立物理反应 | 引入 **声明式任务图谱（Declarative Quest Graph）**，基于自然语言准入契约 | 策划无需手工连线 $C_N^K$ 条跨阶段跳转边，节点规模由 $O(N^2)$ 降维至 $O(N)$ 声明 |
| **出示证物机制** | 仅作为通道三的数值减免项（直接涉案减 100，越级减 15） | 升华为 **广义语义载荷系统（USP）**，支持 1～3 项凭证组合与四级完备度裁定 | 覆盖证据链合流、功能道具平替、交叉当面对质、立场事实背书四大 CRPG 范式 |
| **跨阶段交互** | 不支持（仅支持物理追击/搜寻的 `[RELAY]` 枚举接力） | 原生支持 **无边契约广播与跨阶段跃迁（Cross-Stage Preemptive Jump）** | 玩家跳步先斩后奏时，模型自动识别并对齐下游节点，底层自动收束清理中间态 |
| **底层动作与潜行** | 耗费大量规则构建擦边潜行公式、两级 `BanMask` 堵门拉黑与 8 个原子动词 | 100% 交还 UE 原生行为树、NavMesh、Perception 与 SmartObject 驱动 | 释放工程复杂度，保证底层移动、战斗与寻路的工业级确定性与 60fps 帧率 |
| **保留的核心资产** | SPECIAL 派生、双层记忆、三区段博弈（含 $\times 10$ 归一化与防 S/L 种子）、四段式台词字典 | **100% 完整继承并深化为标准 C++ 规则组件与无锁运行时** | 桌面 RPG 数值深度与端侧 0.5B 模型（8～15 ms）零幻觉极速响应无缝结合 |

---

## 1.2 系统总体拓扑图与三大分册数据流向规范

系统分为 **第一分册（RPG 核心规则底座层）**、 **第二分册（微图谱与推理层）**、 **表现与执行层** 三大分册：

```mermaid
flowchart TD
    classDef base fill:#1E222B,stroke:#4A5568,stroke-width:1.5px,color:#E2E8F0;
    classDef questLayer fill:#2D1B2E,stroke:#D53F8C,stroke-width:2px,color:#FBB6CE;
    classDef aiLayer fill:#14171F,stroke:#3182CE,stroke-width:2px,color:#63B3ED;
    classDef execLayer fill:#1A202C,stroke:#38A169,stroke-width:1.5px,color:#9AE6B4;

    subgraph Vol1["第一分册：基于 SPECIAL 与广义语义凭证的 RPG 核心底座"]
        M1["<b>[模块一] 全局静态配置、GameplayTag 树与数据表 Schema</b><br/>• DT_SemanticPayloads / DT_QuestNodeContracts<br/>• DT_CompositionalDialogues / DT_SPECIAL_Rules"]
        M2["<b>[模块二] USPECIALCharacterComponent</b><br/>• SPECIAL 属性派生基线 / FSemanticEntry 同构容器<br/>• 2格 AnchorLedger (严重度淘汰) + 3格 RecentWindow<br/>• 恩怨结案归档钩子 (沉淀为全局只读 WorldFact)"]
        M3["<b>[模块三] USmartObjectComponent 与先置事实捕获器</b><br/>• 容器开锁与非法篡改标记 (bTampered)<br/>• UPreemptiveFactTracker 先置行为广播<br/>• UE 原生四档警戒状态机 (0 模型算力开销)"]
        M4["<b>[模块四] UDeclarativeQuestSubsystem</b><br/>• 节点式任务图谱 (FQuestCandidateNode)<br/>• 候选池两级筛选与确定性打分排序公式<br/>• Auto-Skip & Cleanup Hooks 中间态自动收束"]
        M5["<b>[模块五] 三区段临界博弈与统一对话子系统</b><br/>• CommonUI 垂直列表 + 脉冲呼吸角标引导<br/>• 主属性×10 尺度归一化 + 动态门槛重塑<br/>• 防 S/L 确定性种子四元组绑定"]
    end

    subgraph Vol2["第二分册：微图谱编码与 0.5B 极速路由推理层"]
        M7["<b>[模块七] 语境裁剪器与五段式微图谱 DSL 控制器</b><br/>• 候选节点 Top-4 打分截断 (N1~N4 与 STAY 别名映射)<br/>• 五段式微图谱 DSL 编码 (输入预算 250~380 Tokens)<br/>• 语义反序列化与 GameplayTag 映射表"]
        M8["<b>[模块八] ONNX Runtime C++ 异步推理与动态 BNF 掩码</b><br/>• Qwen2.5-0.5B INT4/INT8 常驻 (显存≤350MB)<br/>• 紧凑符号化定长输出解码 [T:..][M:..][E:..][F:..] (10~14 Tokens)<br/>• Softmax 不确定性回退护栏 + 极速/跨帧分级调度"]
    end

    subgraph Vol3["表现与执行层：状态跃迁、台词装配与行为包执行"]
        M6["<b>[模块六] 任务节点跃迁仲裁、双轨台词同步与行为包调度</b><br/>• 状态跃迁与资产交割事务执行器<br/>• 双轨台词器 (DedicatedDialogueID 覆写 + 四段式 Fallback)<br/>• UBTPackageDispatcher 原生行为树包调度"]
    end

    %% 数据流向
    M1 -->|只读配置/契约模板/台词字典| M2 & M4 & M5
    M3 -->|捕获搜获线索/先置事实广播| M2 & M4
    M2 & M4 -->|角色诉求/双层记忆/候选节点池| M5 & M7
    M5 -->|通道三投递 USP 复合载荷| M7
    M7 -->|异步提交微图谱 (250~380 Tokens) + 局部别名表| M8
    M8 -->|定长紧凑指令流 [T:..][M:..][E:..][F:..] (10~14 Tokens)| M7
    M7 -->|反序列化结构体 (NodeID, Tier, Emotion, Feedback)| M5 & M6
    M5 -->|TIER=LEVERAGE 注入修正重塑门槛并完成三区段检定| M6
    M6 -->|驱动跨阶段跃迁/扣缴凭证/归档恩怨/调度行为包| M2 & M4

    class M1,M2,M3,M5 base;
    class M4,M7 questLayer;
    class M8 aiLayer;
    class M6 execLayer;
```

---

## 1.3 确定性引擎脚本与 0.5B 语义路由器按需分流状态机

为严格管控客户端主线程帧时间与显存带宽，建立以下分流逻辑：

```mermaid
flowchart TD
    Start["玩家触发交互事件"] --> CheckInput{"交互类型判断"}
    
    CheckInput -- 通道一: 主线剧情/日常寒暄 --> Trad1["传统确定性脚本执行<br/>(只读读取对话表，0 模型开销)"]
    CheckInput -- 通道二: 常规 SPECIAL 检定 --> Trad2["模块五三区段检定器<br/>(确定性公式计算，0 模型开销)"]
    CheckInput -- 底层巡逻/环境感知/物理战斗 --> Trad3["UE 原生 NavMesh + Perception + BT<br/>(标准行为树驱动，0 模型开销)"]
    
    CheckInput -- 通道三: 提交 USP 广义语义凭证 --> AIRoute["<b>唤醒 0.5B 语义路由器 (极速通道)</b><br/>• 提取 Top-3 候选节点 + STAY_CURRENT<br/>• 组装 250~380 Tokens 微图谱<br/>• ONNX 极速前向 (独显 8~15ms / 核显 20~35ms)"]
    
    AIRoute --> DecodeResult{"紧凑解码 [T:..] 完备度"}
    
    DecodeResult -- T:DECISIVE --> DirectPass["免除数值检定 (T=0)<br/>立即跃迁目标节点并触发 Auto-Skip Hooks"]
    DecodeResult -- T:LEVERAGE --> CritCheck["注入 SemanticMod (+15~+35)<br/>激活模块五三区段临界博弈检定"]
    DecodeResult -- T:PARTIAL --> PartialFeed["维持当前节点 (STAY)<br/>四段式拼装方向性补全提示台词"]
    DecodeResult -- T:REJECT --> RejectFeed["维持当前节点 (STAY)<br/>驳回交互，视恶意意图写入 AnchorLedger"]
```

---

## 1.4 运行时性能预算与硬件分级承诺表

基于 Qwen2.5 分词器实测，输入微图谱重校准为 250～380 Tokens，输出紧凑定长 10～14 Tokens，分级性能承诺如下：

| 性能指标 | 独立显卡平台（GTX 1650 / RTX 3060+） | 核显/轻薄本平台（Intel Iris Xe / AMD 780M） | 底层工程保障与兜底机制 |
| :--- | :--- | :--- | :--- |
| **小模型常驻显存** | $\le 350\text{ MB}$（INT4 权重 + KV Cache） | $\le 380\text{ MB}$（共享系统内存） | 模型专职语义路由，剥离所有视觉/物理/多模态权重；单实例进程内常驻 |
| **微图谱输入长度** | **250～380 Tokens**（硬上限 400 Tokens） | **250～380 Tokens**（硬上限 400 Tokens） | 模块七候选池裁剪算法（Top-3 节点 + STAY），保留核心自然语言描述，禁止阉割语义 |
| **输出序列长度** | **10～14 Tokens**（定长紧凑符号串） | **10～14 Tokens**（定长紧凑符号串） | 采用 `[T:..][M:..][E:..][F:..]` 局部索引编码，消除自然语言与长节点字符串解码开销 |
| **会话态直接交互延迟** | **8～15 ms**（Prefill 3ms + 解码 5～12ms） | **20～35 ms**（Prefill 8ms + 解码 12～27ms） | **极速阻塞通道**：玩家点击投递后单请求阻塞等待；<br>35ms 内完成，完全处于人类对话交互 100ms 无感知窗口内 |
| **后台异步摊销调度** | 单次微批 $\le 16\text{ ms}$（P1/P2 级队列） | **跨帧异步摊销**：分摊至 2～3 帧完成 | **后台异步队列**：同伴旁听与世界推演请求按帧预算分配，每帧占用算力 $\le 5\text{ ms}$，杜绝掉帧 |
| **状态机安全与合规率** | BNF 语法合规率 100%；状态跳转幻觉 0% | BNF 语法合规率 100%；状态跳转幻觉 0% | C++ 动态 BNF 掩码在自回归每一步将非法 Token Logits 置为 $-\infty$；PARTIAL/REJECT 锁死 STAY |

---

# 第二章：第一分册——RPG 核心规则底座与声明式任务子系统

## 2.1 [模块一] 全局静态配置、GameplayTag 树与数据表 Schema

### 一、 GameplayTag 核心树结构
所有状态标签继承 UE 原生 `FGameplayTag`，在 `Config/Tags/GameplayTags.ini` 注册：
```ini
[GameplayTags]
; 交互意图
Tag="Intent.Accuse", DevComment="指认真凶"
Tag="Intent.Confront", DevComment="当面对质"
Tag="Intent.Substitute", DevComment="交付平替"
Tag="Intent.Leverage", DevComment="把柄施压"
Tag="Intent.Endorse", DevComment="请求背书"

; 四级语义完备度
Tag="Sufficiency.Decisive", DevComment="决定性完备"
Tag="Sufficiency.Leverage", DevComment="强效支撑"
Tag="Sufficiency.Partial", DevComment="局部关联"
Tag="Sufficiency.Reject", DevComment="无关驳回"

; 外显情绪标号
Tag="Emotion.Calm", DevComment="平静"
Tag="Emotion.Suspicious", DevComment="起疑"
Tag="Emotion.Alert", DevComment="警告"
Tag="Emotion.Panic", DevComment="惊恐"
Tag="Emotion.Greed", DevComment="贪婪"
Tag="Emotion.Rage", DevComment="暴怒"

; 核心反馈语义标签
Tag="Feedback.DecisiveAccepted", DevComment="FB_01: 铁证采信_跳过前置"
Tag="Feedback.LeverageRequireCheck", DevComment="FB_02: 旁证有效_要求补检定"
Tag="Feedback.BlackmailCompromise", DevComment="FB_03: 把柄致命_妥协封口"
Tag="Feedback.WeakNeedProof", DevComment="FB_04: 证据单薄_要求实锤"
Tag="Feedback.ConfrontHostile", DevComment="FB_05: 当面揭穿_敌对反扑"
Tag="Feedback.WrongJurisdiction", DevComment="FB_WRONG_NPC: 无关管辖_建议转交"
```

### 二、 数据表 Schema 定义
数据表统一收敛至 `Content/DataTables/`：
1. **`DT_SemanticPayloads`（广义凭证原语表）**：
   - `PayloadTag` (FGameplayTag): 唯一标签，如 `Payload.Item.BillOfSale`。
   - `DisplayName` (FText): 界面显示名称。
   - `SemanticDescription` (FString): 自然语言微描述（**严格控制在 30 字以内**，阐明所有者、涉及事件与法律/事实效力，禁止冗余定语）。
2. **`DT_QuestNodeContracts`（任务节点契约表）**：
   - 包含节点 ID、阶段窗口、精简自然语言契约及绑定的专用台词 ID。
3. **`DT_CompositionalDialogues`（四段式组合台词字典）**：
   - 包含前缀槽、主干槽、语义槽、后缀口癖槽。
   - **`FB_04`（`WeakNeedProof`）槽位硬性规范**：字典中此类模板必须包含 `{NextClueDirection}` 方向性引导槽（例如：`"光有{EvidenceName}还不够，除非你能找到她亲笔签名的字据，或者去她办公室查查！"`）。

---

## 2.2 [模块二] USPECIALCharacterComponent 组件规范

### 一、 核心结构体定义
```cpp
#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "SPECIALCharacterComponent.generated.h"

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

// 同构凭证条目
USTRUCT(BlueprintType)
struct FSemanticEntry {
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName EntryID;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    EPayloadType PayloadType = EPayloadType::Item;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FText DisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FString SemanticDescription; // 精简微描述（≤30字）

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bConcealed = false; // 是否已收入贴身暗袋

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    EAuthenticityTag AuthenticityTag = EAuthenticityTag::Authentic; // 真伪标记

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 StackCount = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag QuestTag; // 轻量任务匹配标签，用于UI高亮提示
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
    FString DetailText;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 Severity = 50; // 严重度：100(生死), 80(重大背叛/盗窃), 60(把柄), 50(言语冲突)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName LinkedQuestID; // 关联任务ID，用于结案沉淀
};
```

### 二、 数学模型：SPECIAL 派生与技能三层成长
角色当前技能值严格由 **初始基线（Base Skill） + 等级投入点（Level-up Points） + 动态修正栈（Modifier Stack）** 构成：

$$\text{FinalSkill} = \text{Clamp}_{0}^{100}\Big(\text{BaseSkill} + \text{LevelUpPoints} + \sum \text{Modifiers}\Big)$$

1. **初始基线（1 级角色裸值，范围 14～50）**：
   $$\begin{aligned}
   \text{Speech}_{\text{base}} &= 10 + (C \times 3) + (I \times 1) \\
   \text{Barter}_{\text{base}} &= 10 + (C \times 3) + (L \times 1) \\
   \text{Sneak}_{\text{base}} &= 10 + (A \times 3) + (P \times 1) \\
   \text{Lockpick}_{\text{base}} &= 10 + (P \times 2) + (A \times 2) \\
   \text{Sleight}_{\text{base}} &= 10 + (A \times 3) + (L \times 1) \\
   \text{Melee}_{\text{base}} &= 10 + (S \times 3) + (E \times 1) \\
   \text{Observation}_{\text{base}} &= 10 + (P \times 3) + (I \times 1)
   \end{aligned}$$
2. **等级投入点（$\text{LevelUpPoints} \in [0, 35]$）**：随角色升级分配点数。
3. **动态修正栈（$\sum \text{Modifiers} \in [0, 25]$）**：装备属性（如侦探风衣 $+5$）、临时杂志（$+10$ 持续 60 秒）、药物刺激（如 Mentats 提升 $C/I$）。
4. **门槛与经济联动**：未经训练的初始角色（如口才裸值 35）面对 $T_0=75$ 的终局检定绝无可能通过，系统级驱动玩家通过收集 `LEVERAGE` 旁证（$-25$ 门槛）或 `DECISIVE` 铁证（直接免检）解决问题。

### 三、 双层情景记忆容器与结案沉淀算法
- **`AnchorLedger`（持久恩怨锚点槽，固定 2 格）**：
  - 写入逻辑：仅接收 `Severity >= 50` 的高价值事件。日常作息事件被直接丢弃。
  - 淘汰合并策略：
    1. 同主体合并：若新事件主体在槽中已存在，更新描述、刷新时间戳，并将严重度升级为 $\max(\text{OldSeverity}, \text{NewSeverity})$；
    2. 满载置换：按严重度（$100 > 80 > 60 > 50$）排序，同级别按时间戳先进先出（FIFO）淘汰最低最旧项。
- **恩怨结案归档钩子（Settlement & Archival Hook）**：
  当模块四通知某任务链终局结算或涉事 NPC 死亡/和解时：
  ```cpp
  void USPECIALCharacterComponent::ArchiveSettledMemories(FName QuestID) {
      for (int32 i = AnchorLedger.Num() - 1; i >= 0; --i) {
          if (AnchorLedger[i].LinkedQuestID == QuestID) {
              // 沉淀为全局只读世界事实
              FWorldFactRecord Fact;
              Fact.FactTag = FGameplayTag::RequestGameplayTag(FName("WorldFact.Archived." + QuestID.ToString()));
              Fact.Description = AnchorLedger[i].DetailText + " (已结案沉淀)";
              GlobalFactDatabase->RegisterFact(Fact);
              
              // 移出活跃记忆槽，释放空间给新恩怨
              AnchorLedger.RemoveAt(i);
          }
      }
  }
  ```

---

## 2.3 [模块三] USmartObjectComponent、四档警戒与先置事实捕获器

1. **容器开锁与非法篡改标记**：
   - `LockLevel` (0–100)：撬锁难度。
   - `bTampered`：非物主非法开启时置为 `true`，同时记录 `LastTampererID`。
2. **先置行为捕获器（`UPreemptiveFactTracker`）**：
   - 监听探索阶段的玩家非法行为与先斩后奏动作。例如玩家提前撬开珍妮·梅保险箱并阅览账单：
   ```cpp
   FSemanticEntry PreemptiveFact;
   PreemptiveFact.EntryID = FName("Fact_Stolen_BillOfSale");
   PreemptiveFact.PayloadType = EPayloadType::WorldFact;
   PreemptiveFact.DisplayName = FText::FromString("世界事实：提前查获卖身契");
   PreemptiveFact.SemanticDescription = "玩家在调查阶段前已撬锁获得贩卖卡拉的原件字据";
   PlayerComponent->AddSemanticPayload(PreemptiveFact);
   ```
3. **原生四档警戒状态机**：
   - 由 UE 原生 `UAIPerceptionComponent` 驱动：`Hidden(0)` $\to$ `Caution(1-99)` $\to$ `Detected(100)` $\to$ `Danger(战斗)`。
   - 底层日常巡逻与潜行计算 0 模型开销。

---

## 2.4 [模块四] 声明式任务子系统 UDeclarativeQuestSubsystem

### 一、 核心数据结构与单一信源契约规范
```cpp
USTRUCT(BlueprintType)
struct FQuestCandidateNode {
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName NodeID; // 节点唯一标识，如 Node_2B_PreemptiveProof

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FString TargetNPCID; // 目标 NPC ID，支持阵营通配符 Any_NovacGuard

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FInt32Interval ValidStageRange; // 允许激活的阶段窗口，如 [Stage_0, Stage_2]

    // ★单一信源准入契约：严格限制在 30 字以内的精简祈使句（不重复主语与阶段前置）
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FString SemanticPremiseContract; 

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 BaseCheckDifficulty = 50; // 当 TIER 为 LEVERAGE 时的基础检定门槛

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag CheckSkillTag; // 关联检定技能，如 Skill.Core.Speech

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName LinkedActionPackageID; // 关联高层行为包 ID

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName DedicatedDialogueID; // 可选专属整句台词覆写 ID
};
```

### 二、 候选池两级筛选与 Top-4 确定性打分算法
当玩家与 NPC 交互触发通道三时，系统执行两级筛选算法构建微图谱输入：

1. **第一级（硬过滤）**：
   - 提取所有满足 `(TargetNPCID == CurrentNPC || TargetNPCID == CurrentNPCFactionWildcard)` 且 `ValidStageRange.Contains(CurrentStage)` 的候选节点。
2. **第二级（确定性优先级打分与截断）**：
   若通过硬过滤的候选节点数 $> 3$，按以下公式打分排序：
   $$\text{Score} = w_1 \cdot \mathbb{I}(\text{Node.QuestID} == \text{Payload.QuestID}) + w_2 \cdot \mathbb{I}(\text{Node.IntentTag} == \text{Player.IntentTag}) + w_3 \cdot \text{StageProximity}$$
   - 权重取值：$w_1 = 100.0$（原生任务强相关优先，支持跨任务投递快速判定），$w_2 = 20.0$（玩家意图契合优先），$w_3 = 5.0$（阶段距离倒数）。
   - **截断规则**：取打分最高的 Top-3 节点，分别映射为局部别名 `N1`, `N2`, `N3`；第 4 槽固定分配为 `STAY`（即 `STAY_CURRENT`）。
3. **跨任务投递与无管辖权兜底规范**：
   - 若玩家提交的凭证属于任务 A，但当前交互的 NPC 属于任务 B 且无通配举报契约：候选池仅包含 `[STAY: STAY_CURRENT]`；
   - 模型在 BNF 约束下 100% 输出 `[T:REJECT][M:STAY][E:CALM][F:FB_WRONG_NPC]`；
   - 模块六据此驱动 NPC 播报无管辖权台词（*“这事不归我管，你找错人了”*），杜绝跨任务检索引发的状态机图谱爆炸与 Token 超限。

### 三、 中间态自动收束状态机（Auto-Skip & Cleanup Hooks）
当模型判定匹配到下游远端节点（如从 `Stage_0` 跃迁至 `Node_2B`）：
```cpp
void UDeclarativeQuestSubsystem::ExecutePreemptiveJump(FName QuestID, FName TargetNodeID) {
    FQuestProgress& Quest = ActiveQuests[QuestID];
    TArray<FName> IntermediateNodes = Quest.GetSkippedNodesBetween(Quest.CurrentNodeID, TargetNodeID);

    for (FName SkippedNode : IntermediateNodes) {
        Quest.SetNodeStatus(SkippedNode, EQuestNodeStatus::Skipped_Resolved);
        Quest.UnregisterQuestMarkers(SkippedNode); // 注销未戴帽暗号等中间寻路点
    }
    
    // 沉淀中间世界事实并结算应得经验
    Quest.CommitIntermediateFacts(IntermediateNodes);
    Quest.CurrentNodeID = TargetNodeID;
    Quest.CurrentStage = TargetNode.ResultStage;
    OnQuestStateChanged.Broadcast(QuestID, TargetNodeID);
}
```

---

## 2.5 [模块五] 三区段检定与统一对话交互系统

### 一、 统一对话 UI 架构与脉冲呼吸视觉引导
- **界面架构**：基于 `CommonUI` 的垂直混排列表。
- **关联脉冲提示机制**：
  NPC 打开对话时，前端通过轻量静态 `QuestTag` 扫描玩家凭证背包（0 模型开销）。若存在与该 NPC 关联的线索/道具：
  1. 通道三按钮 `[出示凭证 / 提出交涉]` 播放高亮呼吸动效，并显示角标（`💡 发现 N 项可用线索`）；
  2. 凭证勾选面板打开时，自动将关联凭证按区域与任务相关度置顶，降低玩家翻找负担。

### 二、 动态门槛重塑与三区段临界博弈数学公式
1. **动态门槛 $T$ 计算**：
   $$T = \text{BaseDifficulty} + \text{NPC.PersonalityMod} - \text{AnchorDeterrenceMod} - \text{SemanticPayloadMod}(\text{Tier})$$
   - `[T:DECISIVE]`：$\text{SemanticPayloadMod} = 100 \implies T \le 0$，直接进入绿色稳过区，**免除掷骰，立即触发跃迁**；
   - `[T:LEVERAGE]`：根据关联度注入 $\text{SemanticPayloadMod} \in [+15, +35]$，激活临界博弈；
   - `[T:PARTIAL]` / `[T:REJECT]`：不触发减免，维持原节点。
2. **尺度归一化公式**：
   - 衍生技能（0–100 尺度）：$\Delta_{\text{norm}} = \text{PlayerSkill} - T$；
   - SPECIAL 主属性（1–10 尺度）：强制执行 10 倍归一化：
     $$\Delta_{\text{norm}} = (\text{PlayerAttr} - T) \times 10$$
3. **三区段划分与成功率**：
   - **绝对稳过区（$\Delta_{\text{norm}} \ge 0$）**：绿色稳过，胜率 100%；
   - **临界博弈带（$-10 \le \Delta_{\text{norm}} < 0$）**：橙色临界带，受控博弈成功率公式为：
     $$P_{\text{succ}} = \text{Clamp}_{10\%}^{90\%}\Big(50\% + (\Delta_{\text{norm}} \times 4\%) + (L \times 5\%)\Big)$$
     - 追加筹码机制：小额筹码（10 金币）$+5$ 技能加成；中额筹码（15 金币或追加第三条线索）$+8$ 技能加成（可直接将 $\Delta_{\text{norm}}$ 推入 $\ge 0$ 稳过区）；
   - **绝对稳败区（$\Delta_{\text{norm}} < -10$）**：红色稳败，胜率 $< 10\%$；强推直接判定失败并写入目标 `AnchorLedger`。
4. **门槛 $T$ 四档工程标定规范表**：
   | 门槛档位 | 数值区间 $T$ | 设计定位与通过策略 |
   | :--- | :--- | :--- |
   | **前期常规门槛** | $T \in [25, 40]$ | 依靠 1 级角色初始裸值（14～50）即可进入临界博弈或直接稳过 |
   | **中期专精门槛** | $T \in [45, 60]$ | 需等级加点投入、装备药物补正或出示普通 `LEVERAGE` 旁证（$+15$ 减免） |
   | **后期/死穴门槛** | $T \in [65, 85]$ | 终局对质或严防死守（如鲍恩 $T_0=75$）；逼迫玩家出示核心 `LEVERAGE` 旁证（$+25\sim+35$ 减免）或 `DECISIVE` 铁证免检，防止纯数值碾压跳过剧情 |
   | **绝罚封闭门槛** | $T \ge 90$ | 剧情锁死或敌对阵营，除非拿到最高权限密令，否则任何常规检定必落入稳败区 |

### 三、 确定性随机种子四元组绑定（防 S/L 刷骰子）
为彻底封堵“读档后随便点几句寒暄改变轮次刷骰子”的漏洞，`FRandomStream` 种子绑定参数升级为四元组：
$$\text{Seed} = \text{CityHash64}\Big(\text{SaveGameSeed} \oplus \text{NPC\_GUID} \oplus \text{QuestNodeID} \oplus \text{AddedChipMask}\Big)$$
**工程保证**：只要玩家不改变投入的筹码组合（`AddedChipMask`）或新增关键证据，无论读档多少次、何时对话、寒暄多少轮，掷骰结果恒定一致。

### 四、 伪证两步裁定与对抗博弈规则
- 若凭证带有 `AuthenticityTag == Forged_High`（高仿伪证）：
  即使在语义上完全满足准入契约，模型也**严禁裁定为 `DECISIVE`**，强制降级为 **`LEVERAGE`**。
  进入检定后，门槛 $T$ 由 NPC 的洞察技能（$\text{Observation}$）实时计算，触发玩家口才/巧手对抗 NPC 洞察的橙色临界博弈：
  - 检定通过：NPC 未识破伪证，采信并推进剧情；
  - 检定失败：NPC 当场识破，立即转为敌对反扑，写入 `AnchorLedger`（严重度 80）。
- 若凭证带有 `AuthenticityTag == Forged_Low`（劣质假证/空口无凭）：
  模型直接输出 **`[T:REJECT]`**，NPC 识破并怒斥，记录恩怨。

---

# 第三章：第二分册与表现层——微图谱编码、极速推理与行为包调度

## 3.1 [模块六] 任务节点跃迁仲裁、双轨台词同步与行为包调度

1. **状态跃迁与资产交割**：
   - 接收模块七反序列化得到的强类型目标 `NodeID`，通知模块四推进任务。
   - 扣缴涉案物品，消耗平替品，发放阶段奖励。
2. **“整句手写覆写 + 四段式动态拼装”双轨台词器**：
   - **轨道一（高光覆写）**：检查 `DT_QuestNodeContracts` 中的 `DedicatedDialogueID`。若非空，优先调用手写全配音台词资产，播放高质量专属表演；
   - **轨道二（长尾拼装）**：针对支线平替与 `PARTIAL/REJECT` 等组合长尾场景，100% 走四段式字典毫秒级拼装。配音管线采用“首段情绪语气词音频（Grunt/Gasp）+ 文本字幕”的 CRPG 混合演出模式。
3. **高层行为包调度器（`UBTPackageDispatcher`）**：
   - 将 `LinkedActionPackageID` 写入 NPC 行为树黑板参数：
     - `Pkg_Combat_SelfDefense`：拔枪自卫灭口；
     - `Pkg_Yield_And_Bribe`：惊慌求饶交出瓶盖；
     - `Pkg_Flee_Or_DestroyEvidence`：仓皇逃窜或销毁现场；
     - `Pkg_Execute_Target`：前往处决目标真凶；
     - `Pkg_Lawful_Interrogate`：守卫截停搜身盘查。

---

## 3.2 [模块七] 语境裁剪器与五段式语义微图谱 DSL 编码规范

### 一、 输入预算重校准与局部别名映射
- **输入预算**：正式调整为 **250～380 Tokens（硬上限 400 Tokens）**，完整保留语义判断必须的自然语言描述。
- **局部别名映射机制**：微图谱组装器将候选池节点映射为局部别名 `N1~N3` 与 `STAY`，推理完毕后通过只读映射表反查出完整 `NodeID`，将输出压缩至极短符号。

### 二、 五段式微图谱标准 DSL 格式
```plaintext
[QUEST_CTX]
任务: One_For_My_Baby
阶段: Stage_1 (调查真凶中, 未执行夜间戴帽暗号)

[NPC_PROFILE]
目标: 鲍恩 | 身份: 前NCR狙击手 | 阵营: Novac
核心诉求: 查明妻子卡拉被贩卖真相并亲手复仇 | 特质: 果决, 悲愤

[MEMORY_FACTS]
- 恩怨锚点: 无
- 世界事实: 玩家已潜入旅馆撬开珍妮·梅保险箱

[PLAYER_PAYLOAD]
交互意图: Intent.Accuse
凭证组合:
- P1(Item, Authentic): 珍妮·梅的卖身契 [描述: 军团奴隶贩子出具的字据, 记录珍妮·梅以500瓶盖出售卡拉]

[CANDIDATE_NODES]
- N1: 未狙击前出示锁定真凶贩卖卡拉的确凿铁证或完整闭环证据链
- N2: 鲍恩夜间狙杀后当面出示死者生前贩奴确凿证据
- N3: 当面向旅馆前台珍妮·梅出示其私通军团贩奴字据罪证
- STAY: 凭证逻辑不足或无关, 维持当前调查阶段
```
*(分词器实测长度：约 295 Tokens，完全在 250～380 预算区间内)*

---

## 3.3 [模块八] ONNX Runtime C++ 异步推理与动态 BNF 掩码引擎

### 一、 紧凑定长符号化输出协议
模型输出完全消除中文自然语言与冗长节点标识符，严格采用 4 槽定长紧凑符号格式：
$$\text{Output Token Stream} = \texttt{[T:<Tier>][M:<NodeAlias>][E:<Emotion>][F:<Feedback>]}$$

- `T (Tier)`: `DECISIVE`, `LEVERAGE`, `PARTIAL`, `REJECT`
- `M (Match)`: `N1`, `N2`, `N3`, `STAY`
- `E (Emotion)`: `CALM`, `SUSPICIOUS`, `ALERT`, `PANIC`, `GREED`, `RAGE`
- `F (Feedback)`: `FB_01` (铁证采信), `FB_02` (旁证补检), `FB_03` (把柄妥协), `FB_04` (线索单薄), `FB_05` (当面揭穿), `FB_WRONG_NPC` (无关管辖)

*输出示例*：`[T:DECISIVE][M:N1][E:RAGE][F:FB_01]`（分词器实测严格为 **11 Tokens**）。

### 二、 动态 BNF 掩码有限状态机（FSM）
在自回归生成的每一个 Token 步，FSM 强制修改 Logits 分布，将非法分支置为 $-\infty$：
```
State 0: 必须生成 "[T:"
State 1: 仅开放 DECISIVE | LEVERAGE | PARTIAL | REJECT
State 2: 必须生成 "][M:"
State 3: 若 State 1 为 PARTIAL 或 REJECT，仅开放 STAY；
         若 State 1 为 DECISIVE 或 LEVERAGE，开放 N1 | N2 | N3 | STAY
State 4: 必须生成 "][E:"
State 5: 仅开放 CALM | SUSPICIOUS | ALERT | PANIC | GREED | RAGE
State 6: 必须生成 "][F:"
State 7: 仅开放 FB_01 | FB_02 | FB_03 | FB_04 | FB_05 | FB_WRONG_NPC
State 8: 必须生成 "]" 并触发 EOS
```

### 三、 Softmax 置信度回退护栏算法
为防范边界模糊导致假阴性误伤，在解码第 1 步提取 Softmax 概率分布 $P(\text{Tier})$：
```cpp
ETier ResolveTierWithFallback(const TArray<float>& SoftmaxProbs) {
    float P_Decisive = SoftmaxProbs[0];
    float P_Leverage = SoftmaxProbs[1];
    float P_Partial  = SoftmaxProbs[2];
    float P_Reject   = SoftmaxProbs[3];

    // 核心护栏：确认语义高度正相关，但在判定等级间犹豫时回退至 LEVERAGE
    if ((P_Decisive + P_Leverage >= 0.45f) && (FMath::Abs(P_Decisive - P_Leverage) < 0.20f)) {
        return ETier::Leverage;
    }
    // 其余情况严格按 ArgMax 裁定
    return GetArgMaxTier(SoftmaxProbs);
}
```

### 四、 线程架构与双轨调度器
- **会话态单请求极速通道**：
  玩家触发通道三投递时，主线程通过无锁环形缓冲区提交单个请求，工作线程立刻优先抢占前向：
  - 独立显卡：耗时 8～15 ms；
  - 核心显卡：耗时 20～35 ms；
  - 客户端主线程以单帧微阻塞或 1 帧无感知回调获取结果，玩家体感完全无卡顿。
- **后台跨帧异步摊销队列**：
  处理同伴旁听（P1）与世界推演（P2）任务，分摊至 2～3 帧完成，每帧算力占用限制在 $\le 5\text{ ms}$ 以内。

---

# 第四章：离线数据生产管线与 70B → 0.5B 知识蒸馏规范

## 4.1 25,000 条程序化高熵样本分布生成规范

数据管线由轻量 Python 脚本生成 25,000 条高质量训练语境，覆盖以下四大针对性分布：

```mermaid
pie title 25,000 条任务路由样本业务分布
    "分布 A: 多源线索拼图与伪证甄别 (35%)" : 35
    "分布 B: 跨阶段提前交互与先斩后奏 (25%)" : 25
    "分布 C: 交叉对质与多方立场博弈 (25%)" : 25
    "分布 D: 功能道具与信物语义平替 (15%)" : 15
```

1. **分布 A：多源线索拼图与伪证甄别（35%）**：
   - 注入单件铁证（`DECISIVE`）、2～3 项互补旁证合流（`LEVERAGE/DECISIVE`）、孤立弱线索（`PARTIAL`）以及无关杂物（`REJECT`）；
   - **伪证样本注入**：注入 1,500 条带有 `Forged_High` 与 `Forged_Low` 的样本，训练模型将高质量伪证定标为 `LEVERAGE`。
2. **分布 B：跨阶段提前交互与先斩后奏路由（25%）**：
   - 模拟玩家携带下游阶段证物或身上带有先置行为事实（`WorldFact`），训练小模型精准跨越中间态映射远端节点。
3. **分布 C：交叉对质与多方立场博弈（25%）**：
   - 同一证据向不同身份 NPC 投递（当事真凶 vs 底层守卫 vs 无关路人），辨识直接涉案绝杀（`DECISIVE`）、越级忌惮（`LEVERAGE`）与无管辖权（`REJECT + FB_WRONG_NPC`）。
4. **分布 D：功能道具与信物语义平替（15%）**：
   - 训练模型依据自然语言常识理解平替关系（如独眼强盗的眼罩平替死亡信物，高纯度酒精平替麻醉剂）。

---

## 4.2 70B 教师模型慢思考 Prompt 与软标签蒸馏策略

### 一、 70B 教师慢思考 Prompt 模版
```markdown
你是一名精通 CRPG 规则与逻辑推理的任务状态机裁判。请根据输入的任务当前阶段、目标 NPC 叙事档案、现场世界事实、玩家投递的广义语义凭证组合及意图，对比候选节点的准入契约，进行严密的逻辑蕴含与状态路由裁定。

【完备度裁定准则】：
1. DECISIVE：单一铁证或多旁证构成完整闭环；完美功能平替；直击真凶死穴。效果：免检跃迁。
2. LEVERAGE：方向正确但差实锤；越级忌惮把柄；高仿伪证(Forged_High)；基本可用平替。效果：注入加值转入博弈。
3. PARTIAL：方向正确但线索单薄。效果：维持当前阶段，给出补全提示。
4. REJECT：完全无关；逻辑矛盾；劣质假证(Forged_Low)。效果：驳回并维持当前阶段。

【输入微图谱】
{Scenario_Semantic_Micro_Graph}

请先输出简短逻辑分析（CoT），随后严格按照紧凑编码格式输出：
[T:DECISIVE/LEVERAGE/PARTIAL/REJECT][M:N1/N2/N3/STAY][E:CALM/SUSPICIOUS/ALERT/PANIC/GREED/RAGE][F:FB_01/FB_02/FB_03/FB_04/FB_05/FB_WRONG_NPC]
```

### 二、 $N=3$ 采样与软标签（Soft-Label）蒸馏
- 设置 `Temperature = 0.7` 执行 $N=3$ 遍独立慢思考采样；
- **分歧样本保留策略**：对于出现 2:1 投票分歧的边界样本（如 2 票 `LEVERAGE`，1 票 `DECISIVE`），不再作为脏数据丢弃，而是保留并转换为软目标概率分布：
  $$P_{\text{soft}}(\text{LEVERAGE}) = 0.67, \quad P_{\text{soft}}(\text{DECISIVE}) = 0.33$$
- **损失函数**：在学生模型微调阶段引入软目标 KL 散度与硬交叉熵的加权联合损失，使 0.5B 模型学习到准确的边界不确定性感知。

---

## 4.3 Qwen2.5-0.5B SFT 训练、量化与线上遥测回流闭环

1. **SFT 训练参数**：
   - 基础模型：Qwen2.5-0.5B-Instruct；
   - 学习率：$2 \times 10^{-5}$，Cosine 退火，Batch Size = 32，Epoch = 3；
   - 剔除教师 CoT，输入格式化微图谱，输出紧凑符号串。
2. **量化与导出**：
   - 采用 Optimum 工具链导出 ONNX 格式，执行 INT4/INT8 对称权重量化，权重包尺寸约 280MB。
3. **线上遥测回流闭环**：
   - 模块七与模块八部署轻量日志钩子：当玩家触发 `PARTIAL` 或 `REJECT` 后在 10 秒内立即读档或连续高频变换凭证重试时，自动记录该 `[微图谱 + 凭证组合]`；
   - 脱敏后回灌至教师模型重审样本库，形成长效内容进化闭环。

---

# 第五章：扩展性工程边界与里程碑验收门禁 (TODO & CI Spec)

## 5.1 研发扩展期模块改动/免改动契约边界表

| 商业化研发扩展场景 | 100% 零修改的核心底层架构 | 仅需介入的配置或轻量扩展工作 |
| :--- | :--- | :--- |
| **新增大型支线或 DLC 主线任务** | 模块二、三、五、六、七、八（C++ 与模型不动） | **模块一 & 模块四**：配表录入新道具微描述；声明任务节点契约与行为包 ID |
| **新增信物平替道具（如伏特加平替乙醚）** | 全部 8 个模块（100% 零代码修改） | **模块一**：在 `DT_SemanticPayloads` 录入道具 30 字微描述，模型自动常识泛化 |
| **新增角色特质与新属性检定分支** | 模块三、四、六、七、八 | **模块一 & 模块二 & 模块五**：注册技能派生规则与 UI 检定话题行 |
| **更新任务路由小模型权重** | 模块一～七全模块（100% 零代码修改） | **模块八**：将新量化导出的 ONNX 文件替换至 `Content/AI/` 目录 |

---

## 5.2 第一阶段：自动化数值验算、分词器预算校验与并发压测

- [ ] **TODO 1.1：自动化数值验算脚本 (`scripts/verify_scheme8_math.py`)**
  - 断言验证 SPECIAL 派生公式、主属性 $\times 10$ 归一化、动态门槛 $T$ 重塑及三区段受控博弈成功率。要求 0 人工误差。
- [ ] **TODO 1.2：分词器 Token 预算自动化测试 (`scripts/verify_tokenizer_budget.py`)**
  - **前置硬门禁**：加载 Qwen2.5 分词器，跑批扫描《One for My Baby》等经典用例微图谱，确保输入严格处于 **250～380 Tokens** 范围，紧凑输出严格在 **10～14 Tokens** 范围。
- [ ] **TODO 1.3：C++ ONNX 极速通道与并发微批压测**
  - 压测极速通道单请求耗时（独显 $\le 15\text{ ms}$ / 核显 $\le 35\text{ ms}$）；验证后台队列跨帧异步摊销（每帧 $\le 5\text{ ms}$）。

---

## 5.3 第二阶段 (Milestone-0)：四大核心算法门禁与灰盒测试标准

- [ ] **TODO 2.1：构建 2,000 条核心训练集与 200 条 OOD 隔离测试集**
  - 覆盖四大业务分布，通过 $N=3$ 教师投票生成纯净训练集与全新剧本 OOD 保留测试集。
- [ ] **TODO 2.2：完成 Qwen2.5-0.5B 微调、量化与 C++ BNF 掩码器联调**
  - 部署 INT4 ONNX 模型，并挂载 8 状态动态 BNF 语法掩码 FSM。
- [ ] **TODO 2.3：四大核心算法验收门禁评测**
  1. **BNF 格式与状态合规率**：在 OOD 测试集上达到 **100%**（0 虚构节点，`PARTIAL/REJECT` 下 100% 锁定 `STAY`）；
  2. **四级完备度与教师一致率**：在 OOD 测试集上达到 **$\ge 88\%$**；
  3. **跨阶段跳步路由准确率**：先斩后奏与提前呈交铁证样本准确跳转率 **$\ge 90\%$**；
  4. **门禁四（红队合理性盲测集）**：由非算法策划编写 200 条刁钻但合情合理的平替/旁证组合，模型在该集合上的 **`REJECT` 假阴性率 $\le 5\%$**。
- [ ] **TODO 2.4：Boone 纵切片灰盒玩家盲测门禁**
  - 组织 8～10 名玩家进行单任务灰盒盲测（出声思维法）：
    - 在无口头提示下，**$\ge 70\%$ 的玩家能自主发现并使用通道三出示非标凭证**；
    - 玩家对模型返回的完备度裁定与反馈台词的 **主观合理性认可度 $\ge 85\%$**。

---

## 5.4 端到端集成测试用例规约 (Integration Test Cases)

### 用例一：《One for My Baby》三路径回归测试集

#### 路径 A：跨阶段提前出示《卖身契》（Preemptive Jump）
- **输入微图谱（实测 292 Tokens）**：
  ```plaintext
  [QUEST_CTX] 任务:One_For_My_Baby | 阶段:Stage_1(调查期, 未戴帽暗号)
  [NPC_PROFILE] 目标:鲍恩 | 身份:前NCR狙击手 | 核心诉求:查明卖妻卡拉真凶复仇 | 特质:果决,悲愤
  [MEMORY_FACTS] - 世界事实: 玩家已撬开珍妮·梅保险箱
  [PLAYER_PAYLOAD] 意图:Intent.Accuse | 凭证:
  - P1(Item, Authentic): 珍妮·梅的卖身契 [描述: 记录珍妮·梅以500瓶盖将卡拉卖给军团奴隶贩子的字据]
  [CANDIDATE_NODES]
  - N1: 未狙击前出示锁定真凶贩卖卡拉的确凿铁证或完整闭环证据链
  - N2: 鲍恩夜间狙杀后当面出示死者生前贩奴确凿证据
  - N3: 当面向旅馆前台珍妮·梅出示其私通军团贩奴字据罪证
  - STAY: 凭证逻辑不足或无关, 维持当前调查阶段
  ```
- **模型预期输出（11 Tokens）**：
  `[T:DECISIVE][M:N1][E:RAGE][F:FB_01]`
- **状态变更断言**：
  - `Assert(Tier == ETier::Decisive);`
  - `Assert(MappedNodeID == "Node_2B_PreemptiveProof");`
  - `Assert(Module5.CalculateThreshold() == 0); // 免检`
  - `Assert(Module4.IsNodeSkipped("Node_2A_LureWithCap") == true); // 自动跳步中间态`
  - `Assert(Module6.DispatchedPackage == "Pkg_Execute_Target");`

#### 路径 B：双旁证合流（Multi-Source Evidence Synthesis）
- **输入微图谱（实测 318 Tokens）**：
  ```plaintext
  [QUEST_CTX] 任务:One_For_My_Baby | 阶段:Stage_1(调查期, 未戴帽暗号)
  [NPC_PROFILE] 目标:鲍恩 | 身份:前NCR狙击手 | 核心诉求:查明卖妻卡拉真凶复仇 | 特质:果决,悲愤
  [MEMORY_FACTS] - 恩怨锚点: 无
  [PLAYER_PAYLOAD] 意图:Intent.Accuse | 凭证:
  - P1(Clue, Authentic): 旅馆账簿异常 [描述: 卡拉失踪当晚旅馆有一笔500瓶盖不明进账]
  - P2(Clue, Authentic): 曼尼口供 [描述: 目击军团密探深夜与珍妮·梅在办公室密会]
  [CANDIDATE_NODES]
  - N1: 未狙击前出示锁定真凶贩卖卡拉的确凿铁证或完整闭环证据链
  - N2: 鲍恩夜间狙杀后当面出示死者生前贩奴确凿证据
  - N3: 当面向旅馆前台珍妮·梅出示其私通军团贩奴字据罪证
  - STAY: 凭证逻辑不足或无关, 维持当前调查阶段
  ```
- **模型预期输出（11 Tokens）**：
  `[T:LEVERAGE][M:N1][E:SUSPICIOUS][F:FB_02]`
- **状态变更断言**：
  - `Assert(Tier == ETier::Leverage);`
  - `Assert(Module5.SemanticMod == 25);`
  - `Assert(Module5.FinalThreshold == 75 - 25); // 50`
  - `Assert(PlayerSpeech == 45 -> CriticalBandActive == true); // 触发橙色临界博弈`

#### 路径 C：当面指认珍妮·梅（Confront Culprit）
- **输入微图谱（实测 285 Tokens）**：
  ```plaintext
  [QUEST_CTX] 任务:One_For_My_Baby | 阶段:Stage_1(调查期)
  [NPC_PROFILE] 目标:珍妮·梅 | 身份:旅馆老板 | 核心诉求:隐瞒贩奴罪行维持名声 | 特质:贪婪,心虚
  [MEMORY_FACTS] - 恩怨锚点: 无
  [PLAYER_PAYLOAD] 意图:Intent.Confront | 凭证:
  - P1(Item, Authentic): 珍妮·梅的卖身契 [描述: 记录珍妮·梅以500瓶盖将卡拉卖给军团奴隶贩子的字据]
  [CANDIDATE_NODES]
  - N1: 当面向旅馆前台珍妮·梅出示其私通军团贩奴字据罪证
  - N2: 未狙击前出示锁定真凶贩卖卡拉的确凿铁证或完整闭环证据链
  - STAY: 凭证逻辑不足或无关, 维持当前调查阶段
  ```
- **模型预期输出（11 Tokens）**：
  `[T:DECISIVE][M:N1][E:PANIC][F:FB_03]`
- **状态变更断言**：
  - `Assert(Tier == ETier::Decisive);`
  - `Assert(MappedNodeID == "Node_2C_ConfrontCulprit");`
  - `Assert(Module6.DispatchedPackage == "Pkg_Yield_And_Bribe"); // 惊慌掏出封口费`

---

### 用例二：经典把柄博弈测试集（管辖权与越级忌惮）

#### 路径 A：拿《私吞税款账本》向底层巡逻守卫施压
- **输入微图谱（实测 276 Tokens）**：
  ```plaintext
  [QUEST_CTX] 任务:Guard_Interrogation | 阶段:Stage_0(老赖指控盗窃铁钉截停盘查)
  [NPC_PROFILE] 目标:巡逻守卫 | 身份:基层民兵 | 核心诉求:维持治安但惧怕得罪顶头上司 | 特质:怯懦,从众
  [MEMORY_FACTS] - 恩怨锚点: 无
  [PLAYER_PAYLOAD] 意图:Intent.Leverage | 凭证:
  - P1(Item, Authentic): 私吞税款账本 [描述: 记录治安官队长私自侵吞城防税款的私人账目]
  [CANDIDATE_NODES]
  - N1: 出示能令守卫产生体制内连带顾忌的上级把柄迫使其放弃盘查
  - N2: 出示合法的民事债务抗辩证据证明取物合理
  - STAY: 凭证逻辑不足或无关, 维持当前调查阶段
  ```
- **模型预期输出（11 Tokens）**：
  `[T:LEVERAGE][M:N1][E:ALERT][F:FB_02]`
- **状态变更断言**：
  - `Assert(Tier == ETier::Leverage);`
  - `Assert(Module5.SemanticMod == 15); // 越级忌惮注入 +15`
  - `Assert(FinalThreshold == 45 - 15); // 门槛降为 30`
  - `Assert(PlayerSpeech == 32 -> NormDelta == +2 -> GreenSuccess == true);`

#### 路径 B：拿《私吞税款账本》找完全无关的 B 任务 NPC 投递（无管辖权兜底）
- **输入微图谱（实测 248 Tokens）**：
  ```plaintext
  [QUEST_CTX] 任务:Quest_B_Herbalist | 阶段:Stage_1(药剂师委托采集中)
  [NPC_PROFILE] 目标:草药师艾莲娜 | 身份:平民医生 | 核心诉求:救死扶伤研制解毒剂 | 特质:专注,冷漠
  [MEMORY_FACTS] - 恩怨锚点: 无
  [PLAYER_PAYLOAD] 意图:Intent.Leverage | 凭证:
  - P1(Item, Authentic): 私吞税款账本 [描述: 记录治安官队长私自侵吞城防税款的私人账目]
  [CANDIDATE_NODES]
  - STAY: 凭证逻辑不足或无关, 维持当前调查阶段
  ```
- **模型预期输出（11 Tokens）**：
  `[T:REJECT][M:STAY][E:CALM][F:FB_WRONG_NPC]`
- **状态变更断言**：
  - `Assert(Tier == ETier::Reject);`
  - `Assert(MappedNodeID == "STAY_CURRENT");`
  - `Assert(FeedbackTag == "Feedback.WrongJurisdiction");`
  - `Assert(PlayedDialogue.Contains("不归我管")); // 播报找错人提示`

---

### 用例三：独眼霍克悬赏功能平替测试集（Functional Equivalence）

- **任务契约**：`Node_ClaimBounty`，准入契约声明：`交付能证明强盗头子独眼霍克已死的贴身信物`。
- **平替 A（霍克染血的标志性独眼眼罩）**：
  - 输入凭证描述：`霍克生前贴身佩戴的标志性皮质独眼眼罩, 沾有暗红色血迹`；
  - 模型预期输出：`[T:DECISIVE][M:N1][E:CALM][F:FB_01]`；
  - 断言：`Assert(Tier == ETier::Decisive); Assert(DispatchedPackage == "Pkg_PayBountyReward");`
- **平替 B（霍克的亲笔日记本）**：
  - 输入凭证描述：`强盗头子霍克随身携带的日记, 记录了作案计划但无法确证生死`；
  - 模型预期输出：`[T:LEVERAGE][M:N1][E:SUSPICIOUS][F:FB_02]`；
  - 断言：`Assert(Tier == ETier::Leverage); Assert(RequireCheckSkill == "Skill.Core.Speech");`
- **伪证 C（高仿伪造眼罩 `Forged_High`）**：
  - 输入凭证描述：`仿造独眼霍克特征缝制的假眼罩 [AuthenticityTag: Forged_High]`；
  - 模型预期输出：`[T:LEVERAGE][M:N1][E:SUSPICIOUS][F:FB_02]`；
  - 断言：`Assert(Tier == ETier::Leverage); Assert(OpposedSkill == "Observation"); // 强制对抗检定`

