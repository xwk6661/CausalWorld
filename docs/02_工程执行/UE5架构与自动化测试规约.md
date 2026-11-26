# UE5 客户端架构与自动化测试规约

> **文档性质**：CausalWorld 客户端 C++ 核心底座架构、沉浸式开放世界机制与自动化测试执行手册。回答"底层怎么分层、机制怎么实装、回归怎么跑"。  
> **适用对象**：UE C++ 引擎与玩法开发工程师、自动化 CI 运维、客户端架构师。  
> **工程基准**：Unreal Engine 5.6 C++ / Windows PC Standalone。  
> **更新日期**：2026-11-26  
> **信源等级**：权威信源（客户端架构与测试口径的唯一依据）。  
> **关联文档**：[`代码框架导读.md`](代码框架导读.md)（源码怎么读）、[`工程构建与避坑指南.md`](工程构建与避坑指南.md)（从零搭工程）、[`研发交接记录.md`](研发交接记录.md)（进度与决策）、[`黑盐修道院关卡部署规约.md`](黑盐修道院关卡部署规约.md)（Step 2 通用 7-Slot 与 15 组用例）。  
> **基准来源**：整合 `old/` 体系中 UE 5.6 C++ 骨架、单写者世界模拟、GAS 与 GameplayTags 选型结论、上古卷轴沉浸特性（刚体休眠、射线拾取、罗盘 HUD、增量存档 Delta Save），并与 `new/` 体系的声明式任务与 0.5B 语义路由对接。

---

## 目录

- [第一章：UE5.6 工程架构与分层设计原则](#第一章ue56-工程架构与分层设计原则)
  - [1.0 立项三大基石与原则声明](#10-立项三大基石与原则声明)
  - [1.1 模块目录结构与工业化架构解耦](#11-模块目录结构与工业化架构解耦)
  - [1.2 单写者 WorldSimulation 权威架构与事件溯源](#12-单写者-worldsimulation-权威架构与事件溯源)
  - [1.3 GAS 评估结论与 GameplayTags 轻量化选型定案](#13-gas-评估结论与-gameplaytags-轻量化选型定案)
  - [1.4 异步语义推理与两拍门禁调度（Step 2 第三方 API + Mock 主线 / 0.5B 已封存）](#14-异步语义推理与两拍门禁调度step-2-第三方-api--mock-主线--05b-已封存)
- [第二章：上古卷轴沉浸式开放世界核心子系统实装](#第二章上古卷轴沉浸式开放世界核心子系统实装)
  - [2.1 Chaos 刚体物理掉落与 0.6s 落地休眠机制](#21-chaos-刚体物理掉落与-06s-落地休眠机制)
  - [2.2 第三人称过肩视口射线拾取与 50cm 磁性吸附](#22-第三人称过肩视口射线拾取与-50cm-磁性吸附)
  - [2.3 屏幕正上方全向 8 航向罗盘 HUD 投影](#23-屏幕正上方全向-8-航向罗盘-hud-投影)
  - [2.4 容器双列搜刮、赃物标记与所有权流转 (MoveItem)](#24-容器双列搜刮赃物标记与所有权流转-moveitem)
  - [2.5 上古卷轴式工业化多槽位持久化存档系统 (Industrial Multi-Slot Save Architecture)](#25-上古卷轴式工业化多槽位持久化存档系统-industrial-multi-slot-save-architecture)
  - [2.6 多因子空间感知与视锥潜行模型](#26-多因子空间感知与视锥潜行模型)
  - [2.7 类 SUDS 声明式对话状态机、外部 DSL 与 A+B+C 分段融合](#27-类-suds-声明式对话状态机外部-dsl-与-abc-分段融合)
  - [2.8 物品丢弃物理冲量、负重惩罚与 NPC 记忆保持](#28-物品丢弃物理冲量负重惩罚与-npc-记忆保持)
  - [2.9 老滚式敌人尸体搜刮与战利品容器系统 (Skyrim-style Looting)](#29-老滚式敌人尸体搜刮与战利品容器系统-skyrim-style-looting)
  - [2.10 系统暂停菜单 UI 与双向 S/L 状态同步机制](#210-系统暂停菜单-ui-与双向-sl-状态同步机制)
  - [2.11 四大 UI 模态统一调度与 0.25 秒输入防穿透规约](#211-四大-ui-模态统一调度与-025-秒输入防穿透规约)
  - [2.12 守卫视线/听觉感知与同盟联防协同机制 (0 AI 开销底层规则驱动)](#212-守卫视线听觉感知与同盟联防协同机制-0-ai-开销底层规则驱动)
- [第三章：自动化回归测试管线与无头执行规范](#第三章自动化回归测试管线与无头执行规范)
  - [3.1 无头测试命令行与场景套件 (-nullrhi -aiwbench)](#31-无头测试命令行与场景套件--nullrhi--aiwbench)
  - [3.2 UBT 编译脚本与 MSVC 工具链规范](#32-ubt-编译脚本与-msvc-工具链规范)
  - [3.3 自动化测试验收结果判定与证据存档](#33-自动化测试验收结果判定与证据存档)

---

# 第一章：UE5.6 工程架构与分层设计原则

## 1.0 立项三大基石与原则声明

在阅读与执行本工程规范前，开发团队与架构评审必须在思想与工程边界层面对齐三大立项基石：

1. **游戏性与沉浸体验第一（Game-First Principle）**：
   本项目本质是一个追求沉浸感、叙事张力与涌现乐趣的开放世界 RPG 游戏，而非学术研究或大厂企业级重型软件基建。切忌脱离游戏语境过度站在纯软件工程形式主义或微服务拆分的角度对其苛责。一切架构分层与算法约束，核心目的均是服务于玩家在开放世界中的探索自由度与心流体验。
2. **独立开发者验证原型定位（Solo Dev & Exploratory Testbed）**：
   本项目由独立开发者全栈实现，首要使命是验证“0.5B 本地小模型驱动开放世界通用语义交互与任务流”这一核心创新玩法的落地可行性、表现力与商业游戏性价值。架构的严谨性与确定性，是为了**为单人全栈开发提供清晰的施工护栏，扫清逻辑死锁与状态遗漏，避免未来迭代时架构推倒重来**，而非追求 3A 大厂层级官僚化流程。
3. **专注 Windows PC 单机环境（Windows Standalone Platform Only）**：
   运行与开发环境 100% 聚焦于现代主流 Windows PC 单机平台，依托本地现代 GPU 算力（DirectML / CUDA）。多人网络同步、移动端与主机平台（PS5/Xbox）移植等复杂跨平台约束完全不在本阶段考虑范围内。

## 1.1 模块目录结构与工业化架构解耦

CausalWorld 客户端严格遵循 **“逻辑模拟与渲染表现完全物理隔离”** 的工业级规范，采用 Epic 标准的 `Public/` 与 `Private/` 领域子系统架构，划分为 8 大对称 C++ 物理子系统与 7 大 Content 资产目录：

```text
Source/CausalWorld/
├── Public/                          ← 【公有 API 与契约声明层】
│   ├── AI/                          (CWAIController.h, CWNPCAIDataAsset.h, BTTask_*, BTService_*, BTDecorator_*)
│   ├── Character/                   (CWCharacter.h, CWNPCCharacter.h)
│   ├── Combat/                      (CWCombatComponent.h, CWWeaponDataAsset.h, CWTargetingComponent.h, AnimNotifyState_CW*)
│   ├── Core/                        (CWGameModeBase.h, CWHUD.h, CWLog.h, CWSaveManager.h, CWTypes.h, CWBenchmarkRunner.h)
│   ├── Dialogue/                    (CWDialogueTypes.h, AgentMind.h)
│   ├── Interaction/                 (CWInteractionComponent.h, CWInteractableActor.h, CWSmartObjectComponent.h, ActionValidator.h, InteractionFlowDispatcher.h)
│   ├── Inventory/                   (CWItemActor.h)
│   ├── Simulation/                  (WorldSimulation.h, WorldState.h, TagMatcher.h, SpecialStatsComponent.h, Quest/DeclarativeQuestSubsystem.h, Quest/PreemptiveFactTracker.h)
│   ├── UI/                          (CWUserWidget.h, CWInventoryWidget.h)
│   └── CausalWorld.h
├── Private/                         ← 【私有实现层】(逻辑与渲染解耦实现)
│   ├── AI/                          (CWAIController.cpp, CWNPCAIDataAsset.cpp, BTTask_*, BTService_*, BTDecorator_*)
│   ├── Character/                   (CWCharacter.cpp, CWNPCCharacter.cpp)
│   ├── Combat/                      (CWCombatComponent.cpp, CWWeaponDataAsset.cpp, CWTargetingComponent.cpp, AnimNotifyState_CW*)
│   ├── Core/                        (CWGameModeBase.cpp, CWHUD*.cpp, CWLog.cpp, CWSaveManager.cpp, CWBenchmarkRunner.cpp, CWTypes.cpp)
│   ├── Dialogue/                    (CWDialogueTypes.cpp, AgentMind.cpp)
│   ├── Interaction/                 (CWInteractionComponent.cpp, CWInteractableActor.cpp, CWSmartObjectComponent.cpp, ActionValidator.cpp, InteractionFlowDispatcher.cpp)
│   ├── Inventory/                   (CWItemActor.cpp)
│   ├── Simulation/                  (WorldSimulation.cpp, WorldState.cpp, TagMatcher.cpp, SpecialStatsComponent.cpp, Quest/DeclarativeQuestSubsystem.cpp, Quest/PreemptiveFactTracker.cpp)
│   ├── UI/                          (CWUserWidget.cpp, CWInventoryWidget.cpp)
│   └── CausalWorld.cpp
└── CausalWorld.Build.cs             ← 模块编译规则 (Core, CoreUObject, Engine, InputCore, EnhancedInput, GameplayTags, AIModule, NavigationSystem, GameplayTasks, HTTP, Json, JsonUtilities, Slate, SlateCore, UMG；编辑器附加 UnrealEd, AnimGraph, BlueprintGraph)

Content/
├── Characters/                      ← 【角色资产】：Epic 官方共享骨架体系 (Mannequins/ 包含 Anims/, Meshes/, Materials/, Rigs/, Textures/)
├── Combat/                          ← 【战斗招式体系】：连招/蓄力蒙太奇 (Animations/), 武器数据资产 (Data/)
├── Core/                            ← 【系统核心资产】：玩家与NPC蓝图 (Blueprints/), 镜头抖动 (Camera/)
├── Environments/                    ← 【关卡场景原型】：网格体 (Meshes/), 材质 (Materials/), 贴图 (Textures/)
├── Narrative/                       ← 【叙事纯文本对白】：(Dialogues/*.dialogue 免编译热更脚本)
├── Maps/                            ← 【关卡地图】：战斗竞技场 (L_CombatArena), 城镇 (L_Town)
└── _ThirdParty/                     ← 【外部导入隔离仓】：(ShooterTemplate/, Quinn/, Variant_Combat_Legacy/, LevelPrototyping_Raw/, Legacy_AIWorld/)
```

### 架构铁律
1. `Simulation/` 核心因果逻辑与数值模型，**绝对禁止反向依赖任何具体表现层 Actor 或 UI 控件**；
2. 表现层 Actor 仅通过监听 `WorldSimulation` 发射的 `WorldEvent` 追加事件流或读取只读快照来播放动画、音频与特效，**严禁反向向 `WorldState` 直接写入未经校验的内部状态**；
3. 官方原生模板骨骼与动画体系（`Characters/Mannequins/`）属于底层基座资产，不可拆解重命名，项目战斗招式必须解耦独立于 `Content/Combat/`。

---

## 1.2 单写者 WorldSimulation 权威架构与事件溯源

```mermaid
sequenceDiagram
    autonumber
    actor Player as 玩家 / AI Policy
    participant Val as ActionValidator (因果校验)
    participant Sim as WorldSimulation (唯一单写者)
    participant State as WorldState (权威真相)
    participant Log as EventLog (只读追加流)
    participant View as Game 表现层 (Actor/UI)

    Player->>Val: 提交 ActionProposal (如 MoveItem / 提交把柄)
    Val->>State: 读取当前状态，校验因果律与在场事实
    alt 校验合法
        Val->>Sim: 批准执行
        Sim->>State: 权威修改数据 (原子迁移)
        Sim->>Log: 追加写入不可变 WorldEvent
        Sim->>View: 广播 Event，触发蒙太奇/音效/UI动效
    else 校验不合法
        Val-->>Player: 驳回请求 (给出非法原因码)
    end
```

- **单写者保证**：系统所有实体生命周期、背包流转、任务阶段跃迁，唯一合法的写入点只有 `UWorldSimulation` 的成员函数；
- **确定性回放**：每个事件包含单调递增的全局序列号 `EventSeqID` 与微秒时间戳，支持无头模式秒级重放 1,000+ 条历史事件，完全复现世界演化路径。

---

## 1.3 GAS 评估结论与 GameplayTags 轻量化选型定案

在项目初期（`old/05` 会话），针对**“是否引入 Gameplay Ability System (GAS)”**进行了系统性技术评估，正式确立以下选型定案：

| 评估维度 | 完整引入 GAS 方案 | 本工程轻量化 GameplayTags 方案（定案） | 决策理由与工程收益 |
| :--- | :--- | :--- | :--- |
| **架构契合度** | 差。GAS 强依赖 Actor 与 UObject，破坏纯 C++ Runtime 无头独立性 | **优**。仅依赖 UE 原生 `GameplayTags` 基础模块，解耦 UObject | 保证纯逻辑底座脱离图形渲染以 `-nullrhi` 极速运行 |
| **抽象粒度** | 错配。GAS 针对毫秒级技能冷却、连招、蒙太奇打断 | **契合**。本项目动词是宏观意图（`PROPOSE_DEAL`、`SUBSTITUTE`） | 避免为宏观任务交互编写沉重的 ASC 与 GameplayEffect 模板代码 |
| **属性模型** | 连续浮点战斗数值（HP/MP 衰减与 Buff 堆叠） | **SPECIAL 七维主属性 + 心理特质 + 三区段离散门槛** | 心理特质与技能检定使用标准整型公式比浮点 Aggregator 更自洽 |
| **结论** | ❌ **核心模拟层坚决不引入 GAS** | ✅ **全面吸纳 GameplayTags 层次化标签思想** | 既享有分层点分标签的强大表达力，又保持系统极度轻量与高内聚 |

---

## 1.4 异步语义推理与两拍门禁调度（Step 2 第三方 API + Mock 主线 / 0.5B 已封存）

> **现行状态（2026-11-26 Phase 2 更新）**：原 0.5B ONNX / DirectML 方案已封存为离线 POC；同时因运行时禁止 AI 生成自由台词，“SSE 首行流式文本断流熔断”已失去运行时收益并**正式归档备忘**。Step 1 源码维持 `AgentMind.cpp` 5-Slot 本地规则路由并已接入实机；Step 2 将通过 `ISemanticProvider` 接入**标准异步 HTTP 第三方大模型 API（`IHttpRequest`）+ 本地 Mock（`cw.Semantic.UseMock`）双轨**，输入端由**通用筹码组合盘**组装，输出采用**通用开放世界 7-Slot `[T][M][E][F][R][A][X]`**：

1. **标准异步 HTTP 请求 + `0.6s~0.8s` 沉思延迟掩盖**：
   - 提交后 GameThread 永不阻塞；NPC 切入 `Contemplating` 思索姿态掩盖网络延迟，玩家按 Esc 或超时自动调用 `CancelRequest()` 安全撤销；
2. **双层 Action Gate 确定性校验 + 两拍 BT 演出**：
   - 收到定长 7-Slot 后立即经 `ActionValidator` 执行硬物理校验（查 `WorldTruth`/背包/`UCWActionRuleSetDataAsset`）与软认知校验（查 `NPCBeliefs`），越权立即覆写 `FPostGateVerdict`（`[A:Verb.None]`）；
   - 涉及寻路查验的动作（如 `Verb.InspectTarget`）按**两拍演出制（Two-Beat Execution）**执行：Beat 1 播前导短祈使并走近目标，Beat 2 抵达后扫描现场并结算终局回执；
3. **异常超时降级与门禁后置台词**：
   - 弱网断线、取消或超时立即降级回本地 Mock / 安全兜底符号；气泡文本由门禁后置三张静态 DataTable 组装（详见 [`黑盐修道院关卡部署规约.md`](黑盐修道院关卡部署规约.md) §2.3 & 第六章）。

---

# 第二章：上古卷轴沉浸式开放世界核心子系统实装

## 2.1 Chaos 刚体物理掉落与 0.6s 落地休眠机制

传统物理掉落常因海量杂物持续物理碰撞消耗高达 40% 的 CPU 帧时间。本工程实装带有自适应休眠保护的物品实体：

```cpp
void ACWItemActor::OnComponentHit(
    UPrimitiveComponent* HitComp, AActor* OtherActor,
    UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit) 
{
    // 监听物体与地面/静态物体的剧烈碰撞
    if (GetWorldTimerManager().IsTimerActive(SleepTimerHandle)) {
        GetWorldTimerManager().ClearTimer(SleepTimerHandle);
    }

    // 设置 0.6 秒静止检测窗口
    GetWorldTimerManager().SetTimer(SleepTimerHandle, this, &ACWItemActor::PutPhysicalItemToSleep, 0.6f, false);
}

void ACWItemActor::PutPhysicalItemToSleep() {
    if (UPrimitiveComponent* RootPrim = Cast<UPrimitiveComponent>(GetRootComponent())) {
        // 关闭物理模拟并强制进入休眠
        RootPrim->PutRigidBodyToSleep();
        RootPrim->SetSimulatePhysics(false);
        RootPrim->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
        UE_LOG(LogCW, Verbose, TEXT("Item %s safely put to sleep."), *GetName());
    }
}
```

---

## 2.2 第三人称过肩视口射线拾取与 50cm 磁性吸附

为了解决角色移动与准星瞄准脱节、微小掉落物拾取困难的问题，将交互判定分为**过肩主视口射线**与**球体空间吸附**两级：

1. **主视口射线扫描**：从摄像机视口正中向前发射 $400\text{ cm}$ 射线，捕获准星直接对准的目标；
2. **50cm 磁性柔性吸附**：若射线未命中，但在准星锥体 $15^\circ$ 内且距玩家 $380\text{ cm}$ 半径内存在可拾取物品，自动激活最近物品的 HUD 轮廓高亮并映射为默认交互目标；
3. **空间一致性校验**：玩家与物品之间若存在阻挡墙体，强制丢弃吸附，杜绝隔墙拾取 Bug。

---

## 2.3 屏幕正上方全向 8 航向罗盘 HUD 投影

```cpp
void ACWHUD::UpdateCompass(float PlayerYaw, const FVector& PlayerLocation, const FVector& TargetLocation) {
    // 1. 计算玩家面向与目标方向的相对偏角
    FVector ToTarget = (TargetLocation - PlayerLocation).GetSafeNormal2D();
    FRotator TargetRot = ToTarget.Rotation();
    float RelativeAngle = FMath::FindDeltaAngleDegrees(PlayerYaw, TargetRot.Yaw);

    // 2. 映射至水平罗盘条像素偏量 (假设可视视场角 FOV 为 90 度，罗盘宽度 600px)
    if (FMath::Abs(RelativeAngle) <= 45.0f) {
        float NormalizedOffset = RelativeAngle / 45.0f; // [-1.0, 1.0]
        float ScreenX = CompassCenterPx + (NormalizedOffset * (CompassWidthPx * 0.5f));
        SetMarkerVisibility(true);
        SetMarkerPosition(ScreenX);
    } else {
        SetMarkerVisibility(false); // 超出正面视野，不显示或贴边指示
    }
}
```

---

## 2.4 容器双列搜刮、赃物标记与所有权流转 (MoveItem)

1. **双列 UI 数据源解耦**：左侧为玩家背包容器，右侧为外部容器（箱子/尸体/货架）；
2. **红标赃物标记（Stolen Flag）**：
   - 物品结构体 `FItemStack` 显式记录 `OriginalOwnerID` 与 `bIsStolen`；
   - 若物品 `OriginalOwnerID != Player` 且未经合法购买或赠予从所属私有容器被取走，自动标记为 `bIsStolen = true`；
   - 守卫盘查或搜身检定时，若暗袋未藏匿成功，全部红标赃物直接收缴没收并追加赏金。
3. **`MoveItem` 事务原子性**：
   ```cpp
   bool UWorldSimulation::MoveItem(FName SourceContainerID, FName DestContainerID, FName ItemID, int32 Quantity) {
       // 1. 扣减源容器库存并检查充足性
       // 2. 增加宿主容器库存
       // 3. 校验是否触发偷窃目击 (若在非所有者领地且有目击者，发射 Event.Crime.Theft)
       // 4. 原子发射 Event.Item.Transferred
       return true;
   }
   ```

---

## 2.5 上古卷轴式工业化多槽位持久化存档系统 (Industrial Multi-Slot Save Architecture)

针对早期单一 `QuickSave.json` 覆盖损坏风险及数据泄漏痛点，本工程全面吸纳《上古卷轴5：天际》工业化标准，实装独立的存档管理中枢 `UCWSaveManager`：

### 1. 独立轻量元数据标头体系 (`FCWSaveSlotMetadata`)
在存档持久化 JSON 文件头部嵌入轻量标头，支持仅解析 Header 块实现**毫秒级全量存档槽位扫描与排序**，杜绝遍历全量庞大世界状态带来的 UI 顿挫：
```cpp
USTRUCT(BlueprintType)
struct FCWSaveSlotMetadata {
    GENERATED_BODY()

    UPROPERTY()
    int32 SaveVersion = 1;
    UPROPERTY()
    FString SlotName;           // 槽位键名 (如 "Save_001", "QuickSave", "AutoSave_01")
    UPROPERTY()
    ESaveSlotType SaveType = ESaveSlotType::Manual; // Manual / Quick / Auto
    UPROPERTY()
    FString DisplayName;        // UI展示名 (如 "手动存档 #1")
    UPROPERTY()
    int64 RealTimestamp = 0;    // 现实时间戳 (秒级，用于严格排序)
    UPROPERTY()
    FString DateFormatted;      // 现实日期格式化串
    UPROPERTY()
    float PlayTimeSeconds = 0.f;// 游戏内游玩时长
    UPROPERTY()
    FString PlayTimeFormatted;  // 格式化游玩时长
    UPROPERTY()
    FString CharacterName;      // 角色名称
    UPROPERTY()
    int32 CharacterLevel = 1;   // 角色等级
    UPROPERTY()
    float Health = 100.f;       // 当前生命
    UPROPERTY()
    float MaxHealth = 100.f;    // 生命上限
    UPROPERTY()
    FString LocationName;       // 所处区域 (如 "城镇大门哨卡")
    UPROPERTY()
    FString Checksum;           // 快速校验和
};
```

### 2. 槽位类型多维管理与滚动 3 槽位 FIFO 自动存档 (Skyrim Rolling AutoSave)
- **手动存档 (Manual)**：支持新建自由命名槽位（`Save_001`、`Save_002`...）及对旧槽位的覆盖写入；
- **快速存档 (Quick)**：对应固定槽位 `QuickSave`，通过快捷键或暂停菜单瞬时触发；
- **自动存档队列 (Auto FIFO)**：维护定长为 3 的自动存档轮转队列：
  $$\text{AutoSave\_01} \longrightarrow \text{AutoSave\_02} \longrightarrow \text{AutoSave\_03} \longrightarrow \text{AutoSave\_01 (覆盖最旧)}$$
  当触发区域切换、任务关键节点或进入危险区域时自动触发轮换写入，确保玩家拥有多个安全历史锚点可供追溯。

### 3. 零状态泄漏的全量深层持久化 (`FCWSaveGamePayload`)
彻底杜绝死活状态丢失与数值硬编码，持久化数据涵盖 5 大维度：
1. **玩家层数据**：物理位置、朝向姿态、移动模式、7 项 SPECIAL 属性、角色等级、累计经验、未分配技能点、生命耐力绝对值与背包负重；
2. **世界因果层数据**：`WorldSimulation` 全量容器状态、物品所有权与赃物标记、阵营赏金账本、任务先置事实集合 `GlobalFacts`（如 `Act.Gate.Open`）与全场景动态实体生命值映射 `EntityHealth`；
3. **全图 NPC 实体层数据**：所有场景 NPC 的全局唯一 GUID、实时三维坐标与航向旋转、当前生命值、生死布尔、当前行为包标识（`Sentry_Idle`/`Combat_Melee`/`Yield_OpenGate`）、外部对白节点记忆（`CurrentDialogueNode`）以及个性服饰色彩；
4. **场景道具与机关状态**：所有地面物理掉落物实体 `ACWItemActor` 的位置/刚体休眠状态，北门城防路障机关（`BP_GateBarrier`）的退缩开启状态；
5. **死亡名单与遗体容器**：永久收录 `DeadEntities`，确保重读档案时已阵亡敌人 100% 维持遗体搜刮状态，生还敌人 100% 维持站岗巡逻状态。

### 4. 工业级原子防损写入与 `.bak` 镜像容错恢复
为彻底根除突然断电、进程崩溃导致存档文件产生 0 字节损坏的致命灾难，系统构建了三阶原子事务保障：
1. **写入事务流**：
   $$\text{内存序列化 JSON} \longrightarrow \text{写入临时文件 } \texttt{<Slot>.json.tmp} \longrightarrow \text{旧存档转存镜像 } \texttt{<Slot>.json.bak} \longrightarrow \text{原子重命名替换目标文件}$$
2. **读取与容错回滚流**：
   - 优先加载目标文件 `<Slot>.json`；
   - 若解析失败或文件损坏（截断/空字节），系统自动捕获错误，无缝尝试加载备份镜像 `<Slot>.json.bak`；
   - 容错读取成功后，系统自动用备份镜像重写并修补原损坏文件，并记录 Warning 日志，保障玩家存档资产绝对安全。

---

## 2.6 多因子空间感知与视锥潜行模型

由 `CWNPCCharacter` 的空间几何判定（`CanSeeActor` / `CanHearActor`）与定制感知状态机联合驱动；下式为设计期评分模型，实际判定以源码为准：

$$\text{DetectionScore} = \text{BaseVisibility} \times \text{DistanceFalloff} \times \text{LightLevel} \times \cos(\theta) - \text{SneakSkillMod}$$

- **视锥范围（现行）**：水平视角 $135^\circ$、基础视距 $850\text{ cm}$，听觉半径 $350\text{ cm}$（以 `CWNPCCharacter` 为准；早期 110°/60° 口径已作废）。
- **三态潜行准星 HUD**：
  - `[ — 隐蔽 ]`：$\text{DetectionScore} \le 0$，目标未察觉；
  - `[ ◑ 警戒 ]`：$0 < \text{DetectionScore} < 100$，NPC 头顶黄色问号并向声源/最后目击点寻路移动；
  - `[ ● 暴露 ]`：$\text{DetectionScore} \ge 100$，NPC 拔枪/警报，进入战斗或盘查状态。

---

## 2.7 类 SUDS 声明式对话状态机、外部 DSL 与 A+B+C 分段融合

为解决传统硬编码对话“完成事件后不刷新/不关闭”以及“难以配置调整”的严重弊端，工程吸收了虚幻开源插件 `UE-SUDS` 的精髓，实现纯 C++ 声明式对话框架：

```mermaid
flowchart TD
    DSL["Content/Narrative/Dialogues/*.dialogue 纯文本脚本 DSL"] -->|LoadFromFile| ScriptAsset["UDialogueScriptAsset 静态图节点"]
    ScriptAsset -->|StartSession| Session["UDialogueSession 运行时状态机"]
    Session -->|OnNodeChanged| HUD["CWHUD 动态计算卡片布局并自适应刷新"]
    Session -->|DispatchEvent| Sim["UWorldSimulation 权威触发开门/任务推进"]
    NPC["ACWNPCCharacter"] <-->|记忆状态保持| Session
```

### 1. 外部纯文本脚本 DSL 规范
- 存放在 `Content/Narrative/Dialogues/<NPC_ID>.dialogue`，支持无需重新编译 C++ 直接记事本修改与热更新；
- 节点以 `:NodeID` 声明，选项以 `* 文本` 声明，支持 `[goto NextNode]`、`[channel 1/2/3]`、`[require ItemID]`、`[stat Strength 6]`、`[event Act.Gate.Open]`、`[oneshot]`、`[exit]`。

### 2. A+B+C 分段式台词体系
节点的完整文本由 `GetFullDialogueText()` 统一拼装：
$$\text{FullDialogue} = \text{Segment A (情绪姿态)} + \text{Segment B (核心台词)} + \text{Segment C (特质尾声)}$$
- **A 段（姿态前缀）**：由 `Emotion: ALERT / PANIC / RAGE / CALM` 自动映射对应姿态（如 `（脸色煞白，冷汗顺着额角滑落）`）；
- **B 段（核心台词）**：`Text: ...` 承载剧情主干；
- **C 段（特质尾声）**：`Tail: ...` 承载特质尾音，单次会话只播一次并触发冷却。

### 3. 动态刷新、不可执行隐藏与退出闭环
- **不可执行自动隐藏**：在 `CWHUD_Dialogue.cpp` 展示、翻页与快捷键派发中通过 `CanChooseOption()` 过滤未满足 `[require ItemID]` 或 `[stat ...]` 条件的选项，避免界面出现无法点击的灰色测试选项；`UDialogueSession::CanChooseOption` 仍保留后端硬校验以保障接口安全；
- **节点自动跃迁**：选定选项后，状态机推进至下一节点，HUD 立即以新节点的台词与选项做**全面覆盖刷新**；
- **优雅退出**：终点节点提供离开按钮，点击或按 `[Esc]` 解冻游戏；
- **NPC 记忆演进**：完成事件后，NPC 的默认交互节点记录为 `GateAlreadyOpen`，再次交谈直接展开开门后问候。

---

## 2.8 物品丢弃物理冲量、负重惩罚与 NPC 记忆保持

1. **随身物品丢弃与 3D 实体生成**：
   - 玩家在背包界面点击 `[丢弃]` 或移动中按下快捷键 `[R]` 时，调用单写者事务 `WorldSimulation->MoveItem(Player_Inventory, Ground, ItemID, 1)`；
   - 在玩家视线前生成 `ACWItemActor`，施加微弱前向与向上的物理冲量落地，并触发 0.6s 自适应休眠；
2. **负重超载与惩罚模型**：
   - $\text{MaxCarryWeight} = 120 + \text{Strength} \times 15$；
   - 超载时角色移速被强行限制至 150 units/s，跳跃能力完全禁用，背包 HUD 顶部进度条呈猩红高亮报警；
3. **增量差量存档持久化（Delta Save System）**：
   - `WorldSimulation::ExportDeltaSave()` 输出增量 JSON 格式快照；
   - `WorldSimulation::ImportDeltaSave()` 可在状态重置后 100% 幂等恢复所有容器、物品所有权、赏金账本、ActorDelta 位姿与死亡实体集。

---

## 2.9 老滚式敌人尸体搜刮与战利品容器系统 (Skyrim-style Looting)

为解决打死 NPC 后仍显示无效对话提示的逻辑断层，工程实现了老滚 5 风格的沉浸式遗体搜刮与战利品容器系统：

1. **遗体容器动态生成与初始掉落契约**：
   - 当 NPC 判定死亡进入 `Die()` 状态时，单写者世界状态层自动为其创建专属容器 `Corpse_<NPCID>`（例如 `Corpse_Guard_Greg`）；
   - 首次死亡时，按 NPC 身份注入战利品清单（如 `Item_IronSword` 精钢直剑、`Item_GateKey` 关卡手谕钥匙、`Item_GoldCoin` 军饷金币、`Item_Ration` 野战干粮）；
   - 将 NPCID 永久收录进世界 `DeadEntities` 集合。
2. **准星智能识别与状态分流**：
   - 当准星对准活体 NPC 时，投影青蓝菱形，显示 `[E] 对话 【NPC名字】`；
   - 当准星对准尸体时：
     - 若容器内有剩余战利品：投影老滚暖金色菱形，显示 `[E] 搜刮战利品 【NPC名字】 (N件物品)`（高对比度暖金）；
     - 若战利品已全被拾空：投影半透明暗灰色菱形，显示 `【NPC名字】 [已搜刮一空]`（低对比度灰阶，禁止无效点击）。
3. **沉浸式悬浮搜刮面板与快捷交互**：
   - 按 `[E]` 唤起居中/偏右悬浮的黑金质感战利品面板；
   - **单项拾取**：鼠标点击单项物品右侧 `[拾取]`，通过 `Sim->MoveItem` 原子转移至 `Player_Inventory`，实时刷新负重与 HUD 状态；
   - **一键全部拾取（Take All）**：遵循老滚玩家肌肉记忆，按下快捷键 `[R]` 或点击底部大按钮，一键将尸体内所有遗留物品扫入行囊并自动关闭搜刮窗口。

---

## 2.10 系统暂停菜单 UI 与双向 S/L 状态同步机制

为彻底杜绝 UE 原生 `F5` 快捷键触发 `viewmode shadercomplexity` 导致全屏变绿严重破坏沉浸感的隐患，存读档全面升级为由 UI 驱动的现代化菜单体系：

1. **暂停菜单面板 (Pause Menu Modal)**：
   - 玩家按下 `[Esc]` 键时唤起全屏半透明暗幕系统菜单；
   - 顶部实时渲染玩家属性摘要（Lv、生命值、耐力值、负重状态与当前区域）；
   - 提供 7 大交互核心功能项：
     - `【继续游戏】` (Resume Game)
     - `【储存游戏 (Save Game)】` $\to$ 呼出老滚风格多槽位存档浏览器，支持点击 `[+ 建立新存档槽位]` 动态生成新槽位，或点击旧槽位覆盖保存
     - `【读取进度 (Load Game)】` $\to$ 呼出多槽位读取浏览器，按现实时间逆序罗列所有可用档案，展示时间戳、等级、血量、游玩时长与地标，支持一键读取或删除
     - `【快速保存】` (Quick Save) $\to$ 瞬时写入 `QuickSave` 槽位并弹出绿色成功胶囊通知
     - `【快速读取 · F9】` (Quick Load) $\to$ 从磁盘秒级恢复最新进度（与快捷键 `[F9]` 功能一致）
     - `【角色与行囊】` (Inventory & SPECIAL) $\to$ 无缝切换至角色属性面板
     - `【退出游戏】` (Quit Game)
2. **读档双向全维度状态回溯 (Bidirectional State Recovery)**：
   - 玩家坐标与朝向、当前生命、耐力状态精准复原；
   - 玩家背包、地面掉落物、尸体战利品容器完全同步；
   - **世界 NPC 生死状态动态双向同步**：
     - 若读档数据中 NPC 处于死亡名单，世界实体自动触发倒地与战利品容器装配；
     - 若读档数据中 NPC 处于生还状态（例如玩家回溯至击杀前），死去的 NPC 自动触发 `Revive()` 满血复生并回到巡逻站岗状态。

---

## 2.11 四大 UI 模态统一调度与 0.25 秒输入防穿透规约

针对复杂的弹窗层叠与点击余波误伤痛点，工程建立了统一模态栈与防穿透防护网：

1. **四模态互斥状态机**：
   - 统一由 `CWHUD` 集中管控四大互斥模态：`Dialogue`（对话）、`Inventory`（背包）、`Looting`（搜刮）、`PauseMenu`（暂停菜单）；
   - 打开任何一个模态时，其余模态自动强制关闭，杜绝视觉与交互打架；
2. **0.25 秒防穿透时间锁 (Anti-Penetration Debounce)**：
   - 关闭任何模态时，统一记录时间戳 `LastUIClosedTimestamp = FPlatformTime::Seconds()`；
   - 角色在窗口关闭后 0.25 秒内，鼠标左键挥刀近战攻击与 `[E]` 键交互判定全部拦截，彻底杜绝关窗口瞬间打出普攻误伤友善 NPC 的业界通病；
3. **Esc 栈式回退机制**：
   - 若当前打开了子界面（对话/背包/搜刮/存档浏览器），按 `[Esc]` 优先优雅关闭当前子界面；
   - 若当前在正常游戏视角，按 `[Esc]` 打开系统暂停菜单；
   - 若系统暂停菜单已打开，按 `[Esc]` 恢复游戏。

---

## 2.12 守卫视线/听觉感知与同盟联防协同机制 (0 AI 开销底层规则驱动)

在开放世界 RPG 中，守门守卫若在同僚遇袭时毫无反应，会瞬间破坏战斗沉浸感。工程实装了纯底层 C++ 驱动的同盟受袭协同联防机制（完全规避行为树高频轮询的 CPU 开销）：

1. **同盟受袭告警广播 (Aggro Assistance Broadcast)**：
   - 当任一守卫角色（`Guard_Greg` / `Guard_Hans`）遭受玩家近战武器打击（`ReceiveDamage`）或被击杀时，被击中的受害者立即向周围物理空间广播联防警报事件；
   - 告警携带受害者指针、攻击者指针（玩家）以及事故发生的世界坐标。
2. **多因子物理感知门槛 (Dual-Factor Perception)**：
   - 周围具有守卫同盟身份（`Faction.Guard`）的角色收到广播后，执行感知校验：
     1. **视线穿透感知 (Line of Sight)**：
        - 侦测视距：$850\text{ cm}$（8.5m），视锥角 $135^\circ$；
        - 使用 `LineTraceSingleByChannel(ECC_WorldStatic)` 验证同盟守卫双眼到受害者/攻击者之间是否存在场景建筑或静态遮挡；
        - 若视线通畅（无遮挡），守卫判定为“目击行凶”，立即拔刀介入战斗；
     2. **听觉感知 (Auditory Perception)**：
        - 日常感知听觉半径 $350\text{ cm}$（潜行压制至 $75\text{ cm}$）；
        - 当前**同盟联防以视线判定为准**，听觉用于 NPC 自身起疑/侦查行为包，不直接触发跨守卫合围。
3. **确定性状态协同与战术合围**：
   - 响应联防的守卫立即将仇恨目标切换为攻击者（玩家），当前行为包自动升格为 `Combat_Melee`；
   - 守卫同时向目标拔足飞奔、形成战术合围，攻击玩家直至威胁解除或玩家脱战；世界侧同步记录 `Act.Combat.AllyAssisted` 与 `Act.Crime.Assault`。

---

# 第三章：自动化回归测试管线与无头执行规范

## 3.1 无头测试命令行与场景套件 (-nullrhi -aiwbench)

本工程支持在无显示器、无 GPU 渲染的 CI/CD 服务器上秒级运行完整世界模拟回归套件：

```bat
:: 自动化全量回归测试命令（<ProjectRoot> 替换为本地绝对路径）
"D:\UnrealEngine\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" ^
  "<ProjectRoot>/CausalWorld.uproject" ^
  -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=tes_features
```

### 核心测试场景套件矩阵

| 场景标识 `-aiwscenario=` | 重点回归测试点 | 预期通过断言 |
| :--- | :--- | :--- |
| `tes_features` | 物理休眠、射线拾取吸附、容器搜刮与赃物标记全流程 | 全部实体状态迁移正确，落地 0.6s 进入休眠 |
| `witness` | 有目击者状态下的白天盗窃行为捕获 | 成功触发 `Event.Crime.Theft`，赏金账本记账正确 |
| `nonwitness` | 无目击者状态下的深夜潜入盗窃 | 零警报逃离，仅店主次日晨起盘点触发延时报案 |
| `sellpath` | 脏物销赃与商人议价检定三区段博弈 | 赃物被正规商人拒绝，黑市商人折价接收 |
| `attackpath` | 物理攻击伤害计算、死亡状态跃迁与先置事实广播 | 目标阵亡并自动向任务系统发射 `Act.Combat.Eliminated` 事实 |
| `rpg_inventory_deltasave` | SPECIAL 负重生存、物理丢弃、盗窃赏金账本、因果事实与动态生命导出导入 | Suite 8 全量校验通过，全状态 100% 幂等复原 |
| `declarative_dialogue_suds`| 外部 .dialogue 脚本加载、A+B+C 融合、状态机跃迁与记忆演进 | Suite 9 全量校验通过，节点推进与记忆保持完备 |
| `combat_damage_authority` | 近战伤害权威、单写者伤害扣减、暴击率与受击击退硬直 | Suite 10 全量校验通过，伤害原子计算与死亡触发完备 |
| `p1_core_mechanics` | 工业级多槽位存档、标头快速解析、FIFO自动轮替、.bak容错回滚、双轨对话与行为包调度 | Suite 11 全量校验通过，P1 阶段核心因果链路全部闭环 |
| `stealth_perception_theft` | 潜行胶囊压缩、听觉衰减、偷窃判定与悬赏金累加 | Suite 12 全速校验通过：感知三层穿透与犯罪权威 |
| `generic_ai_packages` | 行为树日程 Packages 轮换、警戒与仇恨移交 | Suite 13 全速校验通过：上古卷轴式生态闭环 |
| `souls_combat_precision_trace` | 武器解耦连击分支、耐力与韧性削减、翻滚无敌帧 | Suite 14 全速校验通过：高精度武器盒体扫掠与单写者伤害 |

### 全量 14 大无头自动化测试套件矩阵（Suite 1 ~ 14）

| 套件编号 | 套件名称 (Suite Name) | 核心检验能力 | 状态 |
| :--- | :--- | :--- | :--- |
| **Suite 1** | `SimulationAuthority` | 单写者权威状态机、事件原子流转与非法写拦截 | **100% PASS** |
| **Suite 2** | `SpecialStatsAndMath` | SPECIAL 7 维衍生公式、CityHash64 防 S/L 随机数 | **100% PASS** |
| **Suite 3** | `TagMatcherAndEquivalence` | GameplayTag 等价类闭包查表与 0 AI 开销拦截 | **100% PASS** |
| **Suite 4** | `DeclarativeQuestJump` | 声明式任务图谱抢占式跳跃与前置自动追赶 | **100% PASS** |
| **Suite 5** | `CanonicalIntegrationCases` | 3 大正典集成用例与 A+B+C 对白装配校验 | **100% PASS** |
| **Suite 6** | `ImmersionMechanics` | Chaos 0.6s 休眠、400cm 射线拾取、顶部 8 航向罗盘 | **100% PASS** |
| **Suite 7** | `ThreeChannelNegotiation` | 三通道博弈路由、临界博弈与底线保护软降级 | **100% PASS** |
| **Suite 8** | `RPGInventoryAndDeltaSave` | SPECIAL 负重移动惩罚、单写者物理丢弃、盗窃目击赏金、GlobalFacts与生命持久化、现代 UMG/Slate 事件驱动与 InvalidationBox (8.7) | **100% PASS** |
| **Suite 9** | `DeclarativeDialogueAndSegmentedFeedback` | 类 SUDS 外部脚本 DSL 解析、条件可见性、状态机刷新、NPC 记忆演进 | **100% PASS** |
| **Suite 10** | `CombatFrameworkAndDamageAuthority` | 近战伤害权威、单写者生命判定、击退位移、暴击概率与阵亡状态机 | **100% PASS** |
| **Suite 11** | `P1CoreFrameworkAndMechanics` | 多槽位SaveManager、标头快速解析、FIFO轮换、.bak容错恢复、双轨交涉与NPC行为包 | **100% PASS** |
| **Suite 12** | `StealthPerceptionAndTheft` | 潜行姿态HalfHeight压缩、NPC听觉衰减与近距离触觉、视线阻挡判定、摸包概率梯度与销赃悬赏 | **100% PASS** |
| **Suite 13** | `GenericAIAndBehaviorPackages` | 上古卷轴式昼夜日程 Packages、行为树黑板驱动、仇恨追踪与视线警戒巡逻、单写者交接 | **100% PASS** |
| **Suite 14** | `SoulsCombatAndPrecisionTrace` | 动作状态机、输入缓冲、韧性削减、解剖学骨骼扫掠、纯徒手格斗连招与招式解耦判定 (14.6)、RPG属性加点与文书阅读模态 (14.7) | **100% PASS** |

> **Step 3 扩容计划（待开工）**：后续在完成压缩版 `L_MirehavenAbbey` 与 Step 2 通用 7-Slot 增量后，将新增 **Suite 15~17** 覆盖 `NPCBeliefs` 认知隔离、`PlantItem` 物理栽赃与两拍 `InspectTarget` 搜身、$4 \times 4$ `RelationMatrix` 火并、通用 7-Slot 硬/软动作门禁拦截（TC-01~TC-15）及三表台词与 `UInvalidationBox` 零 Tick 校验，验收规格见 [`黑盐修道院关卡部署规约.md`](黑盐修道院关卡部署规约.md) 第七章。

---

## 3.2 UBT 编译脚本与 MSVC 工具链规范（双设备隔离）

### 1. 编译命令
```bat
:: Device A（D:\UnrealEngine\UE_5.6）/ Device B（F:\UnrealEngine\UE_5.6），可用 %UE_ENGINE_ROOT% 覆盖
"<UE_ENGINE_ROOT>\Engine\Build\BatchFiles\Build.bat" CausalWorldEditor Win64 Development ^
  -project="<ProjectRoot>/CausalWorld.uproject" -WaitMutex -NoHotReload
```

### 2. 双设备环境隔离与编译锁
- **Device A（原始主机 + `EngineWire`）**：`E:\llmUsage\CausalWorld`，UE `D:\UnrealEngine\UE_5.6`，挂载 `E:\llmUsage\Unreal_mcp\plugins\EngineWire`；
- **Device B（克隆开发机）**：`E:\E-Download\CausalWorld`，UE `F:\UnrealEngine\UE_5.6`，Visual Studio 2022 位于 `E:\Program Files\Microsoft Visual Studio\2022`（MSVC `14.44.35207` + Windows SDK `10.0.26100.0`）。因 B 机 `vswhere` 未注册该实例，已通过 UE 5.6 官方 **AutoSDK 机制**（用户环境变量 `UE_SDKS_ROOT=E:\UE_AutoSDK`，以 NTFS Junction 联接 `VS2022\14.44.35207` 与 `DIA SDK\VS2022`）原生识别并 97.58s 完成 53/53 全量编译（`BUILD_EXIT=0`）；
- **`EngineWire` 双设备零破坏隔离**：**严禁删除 `CausalWorld.uproject` 中的 A 机 `EngineWire` 声明**；由 `Source/CausalWorldEditor.Target.cs` 在缺失 `EngineWire` 目录时自动执行 `DisablePlugins.Add("EngineWire")`，从而在编译期跳过并在 `Binaries/Win64/CausalWorldEditor.target` 回执写入 `"EngineWire": false`，使 B 机 `-nullrhi` 基准与独立窗口探针均无需修改 `.uproject` 即可零报错运行，而 A 机仍原生启用 `EngineWire`；
- **禁止项**：严禁在运行中触发 HotReload（热重载），所有代码修改一律关闭编辑器后通过 UBT 干净编译。

---

## 3.3 自动化测试验收结果判定与证据存档

测试执行完毕后，引擎自动在 `Saved/CausalWorld/` 下生成机器可读与人工可读的双格式单证：

```text
Saved/CausalWorld/
├── Benchmark_Run_Latest.log       ← 完整执行控制台日志流
├── Regression_Summary.json        ← 机器可读 JSON，包含通过用例数、耗时、状态
└── SEAL_BENCHMARK_CERT.txt        ← 带有 SHA256 签名的验收单证
```

- **CI 合入红线**：若测试用例失败数 $> 0$ 或存在任何未捕获的 C++ 断言崩溃，CI 流程强制中断，严禁合入主干分支。


---

## 3.4 自动化执行脚本编写铁律 (防死等与 CI 挂死)

为了保证 CI/CD 流水线以及智能体自动化工具链能够无缝调用无头回归验证：

1. **绝对严禁无条件 `pause`**：
   - 自动化脚本（如 `Run_Immersion_Benchmark.bat`）末尾严禁写死 `pause` 指令。`pause` 会永久阻塞标准输入（stdin），导致调用方（CI Runner、异步监控任务等）永远无法捕获进程退出信号，直接发生数十小时死等挂死；
   - 如需兼容开发者手工双击运行窗口防闪退，一律采用参数开关：
     ```bat
     if "%~1"=="-pause" (
         pause
     )
     exit /b 0
     ```
2. **规范退出码 (Exit Codes)**：
   - 脚本必须显式传递测试结论退出码：测试全通返回 `exit /b 0`，失败返回 `exit /b 1`；
3. **命令字符安全转义**：
   - 在 `echo` 打印日志中若包含 `&`（例如 `Routing & Negotiation`），必须在 cmd 脚本中转义为 `^&`，防止被当作命令拼接符执行导致报错。

---
## 3.5 EngineWire MCP 编辑器自动化桥接（UE 5.6）

为支持 AI 智能体直接操作编辑器（关卡、蓝图、资产、PIE 验证与截图），工程接入 **EngineWire 0.6.0**（外部插件，UE 5.0–5.8）：

1. **插件挂载**：
   - 插件源码位于本地 `<UnrealMCPRoot>\plugins\EngineWire`；
   - `CausalWorld.uproject` 通过 `AdditionalPluginDirectories` 引用，并在 `Plugins` 中启用 `EngineWire`；
   - **必须同时启用** `MovieRenderPipeline` 与 `MoviePipelineMaskRenderPass`：EngineWire 静态导入其模块，缺失会导致 `UnrealEditor-EngineWire.dll` 加载失败（GetLastError=126）。
2. **UE 5.6 兼容补丁**：`EngineWireGameFeaturesModule.cpp` 需包含 `GameFeaturePluginOperationResult.h`（5.6 中 `FResult` 仅有前置声明）。
3. **服务与鉴权**：
   - 编辑器启动后自动在 `http://127.0.0.1:3000/mcp` 提供 Streamable HTTP MCP；
   - 能力令牌写入 `Saved/MCP/capability-token`，请求需携带 `X-MCP-Capability-Token` 头；
   - 同时保留 `127.0.0.1:8090/8091` WebSocket 兼容桥。
4. **Trae 客户端配置（实测 Trae CN 3.4.17）**：
   - **实际生效路径**：`%APPDATA%\Trae CN\User\mcp.json`（全局用户级）；工程内 `.trae/mcp.json` 保留同一份配置作为版本化备份，但该版本的工作区级配置未被自动加载。
   - 使用 stdio 代理，`node` 必须写绝对路径（Trae 启动进程的 PATH 与终端可能不同）：
   ```json
   {
     "mcpServers": {
       "unreal-engine": {
         "command": "D:\\Program Files\\Nodejs\\node.exe",
         "args": ["<UnrealMCPRoot>\\dist\\cli.js"],
         "env": {
           "UE_PROJECT_PATH": "<ProjectRoot>",
           "UNREAL_MCP_URL": "http://127.0.0.1:3000/mcp"
         }
       }
     }
   }
   ```
   - 配置保存后 Trae 会热加载并启动服务（日志：`MCPClient#start ... Got tools: unreal`）；**已存在的对话会话不会注入新工具**，需新开会话才能直接调用 `unreal` 工具。
5. **Antigravity 智能体客户端全局自动接入机制**：
   - **全局配置文件**：`%USERPROFILE%\.gemini\config\mcp_config.json`，配置同名服务 `unreal-engine`，直接执行 Node.js stdio 桥接：
   ```json
   {
     "mcpServers": {
       "unreal-engine": {
         "command": "D:/Program Files/Nodejs/node.exe",
         "args": ["<UnrealMCPRoot>/dist/cli.js"],
         "env": {
           "UE_PROJECT_PATH": "<ProjectRoot>",
           "MCP_AUTOMATION_HOST": "127.0.0.1",
           "MCP_AUTOMATION_PORT": "8090"
         }
       }
     }
   }
   ```
   - **工具 Schema 定义**：位于 `<appDataDir>\mcp\unreal-engine\unreal.json`，声明了统一四元调度协议（`search` -> `describe` -> `execute` -> `configure`）；
   - **跨会话自动就绪（Zero Intervention）**：只要虚幻编辑器处于启动且挂载 `EngineWire` 状态，任何新开会话的智能体直接天然持有 `unreal` 工具，可执行 245+ 项 UE 原生自动化能力（包含 `control_actor`、`inspect`、`manage_level`、`manage_blueprint`、`asset`、`animation_physics` 等），实测与引擎零延迟双向交互。

---

## 3.4 全生命周期“双闭环”研发与视口校准规约（强制执行标准）

> [!IMPORTANT]
> **本条为全工程最高优先级强制开发规约**。后续无论是 Agent 自动化研发、辅助编程还是人工接手，**严禁脱离实际视口截图空谈完成**。每次涉及角色动作、位移速度、场景陈设、UI 排布、视角运镜的改动，必须无条件执行以下“双闭环”工作法：

1. **逻辑无头自动化闭环（100% PASS 门禁）**：
   - 运行 [`Run_Immersion_Benchmark.bat`](../../Run_Immersion_Benchmark.bat)，全量 14 套无头测试套件（Suite 1 ~ Suite 14）必须保持 100% PASS；
   - 验证日志中不得含有任何未处理的 `Handled ensure`、内存泄漏、断言失败或崩溃日志。
2. **多机位视口探针视觉闭环（肉眼质检校准）**：
   - 运行 [`Run_Sandbox_Probe.bat`](../../Run_Sandbox_Probe.bat)，由引擎在独立窗口渲染模式（`-game -windowed -ResX=1280 -ResY=720`）下，按既定时序自动执行全量关键机位高分辨率截图（保存在 `Saved/Screenshots/WindowsEditor/`）：
     - `Sandbox_01_SpawnOverview.png`：出生点全景与自然呼吸站立；
     - `Sandbox_02_NoticeBoard_And_Gate.png`：哨卡通告板与守卫站姿；
     - `Sandbox_03_Dialogue_OverTheShoulder.png`：过肩对话运镜与面部对齐；
     - `Sandbox_04_AlleyChest_And_Fritz.png`：暗巷宝箱与货商生活待机；
     - `Sandbox_05_Inventory_Widget.png`：现代 UMG 背包渲染；
     - `Sandbox_06_Gate_Opened.png`：机关大门机械旋转开合；
     - `Sandbox_07_Player_Crouch_Idle.png`：玩家蹲伏贴地与阴影接触；
     - `Sandbox_08_Player_Crouch_Walking.png`：潜行慢步步幅与移速匹配；
     - `Sandbox_09_Player_Stand_Up.png`：挺拔起立与站立呼吸无缝过渡。
   - 研发代理/工程师必须通过图像读取工具（`read_file`）逐张亲自核对画面，确认角色双足严丝合缝贴地（无浮空、无穿地插土）、动作无滑步闪现、场景无白模残留，否则绝不视为任务完成。
   - **本机制永久生效，后续任何任务均须自主执行，无需用户重复指定。**

---

## 修订记录

| 版本 | 日期 | 变更 | 触发原因 |
|---|---|---|---|
| v1 | 2026-11-06 | 三章初版：工程架构与分层、开放世界子系统实装、自动化回归管线 | —— |
| v2 | 2026-11-16 | ① 头部改为统一元信息块（补更新日期/信源等级/关联文档）；② 补修订记录 | `02_工程执行` 统一文档规范，需可判断时效与适用边界 |
| v3 | 2026-11-24 | 写入 3.4 节《全生命周期“双闭环”研发与视口校准规约》，确立逻辑回归与视口肉眼截图双闭环强制执行标准 | 根除动作浮空/沉地、场景无材质与移速滑步缺陷，固化自动化验收流程 |
| v4 | 2026-11-26 | 更新 §1.4 为第三方 API 异步请求 + Mock 双轨与 7-Slot 动作门禁规范（明确 0.5B POC 已封存），并在 §3.1 登记 Suite 15~17 扩容规划 | 对齐 11-26 7-Slot、禁止自由打字与第三方 API 架构决策 |
| v5 | 2026-11-26 | Phase 2 同步：§1.4 归档 SSE 首行文本断流改为标准异步 HTTP + 0.6s~0.8s 沉思遮掩 + 两拍演出制；§3.2 登记 Device B AutoSDK（`UE_SDKS_ROOT`）与 `CausalWorldEditor.Target.cs` 双机 `EngineWire` 条件保护及 14/14 Step 1 实测复验 | 同步 Phase 2 通用化方案、Device B 工具链打通与 Step 1 双闭环验收 |

---

*(规约完结 · 本文为 CausalWorld 客户端底层实现与工程质量保证的最高准则)*
