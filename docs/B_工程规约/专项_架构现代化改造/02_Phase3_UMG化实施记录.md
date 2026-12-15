# Phase 3 UMG 化实施记录（批次 A + B1 ~ B6：常驻 HUD 与全部模态）

> **对应方案**：《CausalWorld 项目架构审计与工程化改造实施方案》§七 Phase 3（P3 UI）
> **实施日期**：2026-12-12（承接 Phase 1 批次 C1 提交 `c7c8ac6`）
> **批次状态**：批次 A（常驻 HUD）+ 批次 B1（任务日志）+ 批次 B2（对话/交涉）+ 批次 B3（搜刮/扒窃）+ 批次 B4（暂停/存档/读档）+ 批次 B5（背包/文书）+ 批次 B6（角色档案）全部完成。Phase 3 模态迁移收口：所有模态均默认走 UMG，并保留 Canvas 单面板回退。

---

## 一、本批次解决什么问题

Phase 0 建立的架构门禁 [7] 统计到 **578 处** `Canvas->Draw*` / `HUD->Draw*` 立即模式调用。常驻 HUD 与模态面板全部依赖 `ACWHUD::DrawHUD()` 每帧重绘，存在三个结构性问题：

1. **每帧重新排版与绘制**：文本换行、图标解析、尺寸计算在绘制函数里反复执行，无法利用 Slate 的保留模式缓存；
2. **视觉与逻辑耦合**：罗盘、局势卡、战斗条、通知队列的布局直接写在绘制代码中，难以做动画、DPI 适配和设计器迭代；
3. **无法灰度切换**：Canvas 是唯一路径，任何 UI 改造都没有可回退的 A/B 对照。

批次 A 的目标不是一次清空 578 处调用，而是先建立**可持续迁移的 UMG 基座**：

- 常驻 HUD 由纯 C++ UMG WidgetTree 接管；
- Canvas 路径原样保留，通过单一开关即时回退；
- 模态面板暂不迁移，避免同批改动面过大；
- 提供无头探针，能在不出图的环境验证 WidgetTree 与数据刷新。

批次 B1 在同一基座上接管任务日志只读模态，验证“UMG 模态 + Canvas 回退”的双路径可行；批次 B2 继续接管对话/交涉模态。对话是最复杂的 Canvas 面板之一（打字机、动态选项、场景交互动作、历史记录、鼠标与键盘混用），因此 B2 的重点不是复刻像素，而是把**交互命中从 Canvas 包围盒迁移到真实 Slate 按钮**：

- 4 张池化选项卡与记录/关闭/翻页按钮全部是 `UButton`，点击事件直接回写 `ACWHUD` 单写者状态；
- UMG 对话激活时，`ACWHUD::HandleMouseClick` 直接返回，避免同一次点击在 Slate 与 Canvas 各执行一次；
- 选项排序与场景交互动作复用 `UCWHUDDialogueOverlay` 的既有逻辑，不维护第二套规则；
- `cw.UI.UMG.Dialogue` 可单独回退 Canvas，全局 `cw.UI.UMG 0` 时对话 UMG 强制关闭。

批次 B3 接管搜刮与扒窃两个物品列表模态。它们的共同点是“容器/口袋快照 + 逐行动作 + 关闭/批量操作”，差异只在数据来源与页签：

- 搜刮面板读取 `WorldState::FindContainer` 的容器堆叠，行按钮直接调用 `LootItem(StackIndex)`；
- 扒窃面板读取 NPC 口袋或玩家背包，按 `bPickpocketPlantTab` 切换窃取/栽赃列表；
- 窃取概率仍由 `UCWSpecialStatsComponent::EvaluatePickpocketSuccessChance` 计算，UMG 不复制公式；
- 两个面板共用 `cw.UI.UMG.Looting` 开关；UMG 激活时 Canvas 命中与绘制整体旁路；
- 探针覆盖容器搜刮、口袋窃取与栽赃页签三种状态。

批次 B4 接管暂停主菜单与存/读档浏览器。该面板的交互密度最高，且涉及存档文件副作用，因此迁移重点是“按钮行为与 Canvas 完全同源”：

- 8 项主菜单全部为真实 `UButton`，继续、角色属性、行囊、保存、读取、快速保存、快速读取与退出分别调用原 `ACWHUD` / `UCWSaveManager` 入口；
- 保存浏览器保留“新建槽位 + 覆盖保存”两类操作，读取浏览器保留“读取 + 删除”两类操作；
- 槽位列表直接读取 `ACWHUD::CachedSaveSlots`，显示名称、类型徽章、区域、等级、生命、日期与游玩时长；
- `cw.UI.UMG.Pause` 可单独回退，UMG 激活时 `ACWHUD::HandleMouseClick` 直接返回，避免同一次点击在 Slate 与 Canvas 命中表各执行一次；
- 探针覆盖暂停主菜单、保存浏览器与读取浏览器三种子页面。

批次 B5 接管背包与文书阅读。该批次的难点不在单一面板，而在共享状态与叠层关系：文书从背包物品打开，关闭文书后必须回到原背包：

- 背包面板使用 5×4 槽位网格、5 个分类筛选按钮、角色档案切换、使用/丢弃与右侧检视区，槽位按钮按 `SourceIndex` 回写 `SelectedInventorySlotIndex`；
- 文书阅读器使用羊皮纸纹理、正文 `UScrollBox`、附近敌对威胁提示与关闭按钮，标题变化时自动回到顶部；
- 背包与文书共用 `cw.UI.UMG.Inventory` 开关；文书打开时背包面板折叠，关闭文书面板后背包自动恢复；
- `UseInventoryItem` 继续走原 `UCWInteractionFlowDispatcher` / `UCWWorldActionService`，UMG 不复制消耗、阅读、鉴毒或线索写入逻辑；
- `cw.UI.ProbeInventory` 与 `cw.UI.ProbeDocument` 分别覆盖背包网格与文书阅读状态，后者优先打开真实可阅读物品，缺物品时回退内置样本文书。

批次 B6 接管角色档案，完成 Phase 3 的最后一块模态拼图。角色档案同时承载 7 维 SPECIAL、7 项派生技能与加点操作，是唯一带“写回角色成长状态”的模态：

- 三栏布局：左栏头像/银币/生命·行动力·负重/战斗摘要/通缉声誉，中栏 7 张 SPECIAL 卡片（10 格 pip），右栏 7 项技能卡片与进度条；
- `[+]` 加点按钮是真实 `UButton`，分别调用 `UCWSpecialStatsComponent::AllocateStatPoint` / `AllocateSkillPoint`，成功后复用 `ACWHUD::ShowNotification` 输出与原 Canvas 相同的文案；
- 顶栏保留“角色档案 / 随身行囊”页签，行囊页签调用 `CloseCharacterSheet()` + `OpenInventory()`，与 Canvas 切换路径一致；
- `cw.UI.UMG.CharacterSheet` 可单独回退 Canvas；UMG 激活时 `DrawCharacterSheetModal` 与 `HandleMouseClick` 的 Canvas 命中同时旁路；
- `cw.UI.ProbeCharacterSheet` 覆盖等级、属性/技能行数、剩余加点与悬赏字段，验证完成后自动恢复关闭状态。

---

## 二、交付物

| # | 交付物 | 位置 | 说明 |
| :--- | :--- | :--- | :--- |
| 1 | `UCWUIManagerSubsystem` | `Public|Private/UI/CWUIManagerSubsystem.h/.cpp` | 世界子系统，托管 HUD 根控件、开关解析、探针输出 |
| 2 | `UCWHUDRootWidget` | `Public/UI/CWHUDRootWidget.h`、`Private/UI/CWHUDRootWidget.cpp` | 纯 C++ WidgetTree 构建；批次 A 常驻层基线 152，B1 后 356，B2 后 447，B3 后 597，B4 后 741，B5 后 907，B6 后 1144 |
| 3 | 数据刷新实现 | `Private/UI/CWHUDRootWidgetRefresh.cpp` | 每帧只改文本/尺寸/可见性，不重建树 |
| 4 | HUD 生命周期接入 | `Public|Private/Core/CWHUD.h/.cpp` | `BeginPlay` 建立、`DrawHUD` 刷新、`EndPlay` 释放 |
| 5 | 默认开关切换 | `Config/DefaultGame.ini` | `bUseUMGUI=True`，控制台可即时回退 |
| 6 | 无头验收探针 | `cw.UI.ProbeUMG` | 输出 `Saved/umg_hud_probe.json` |
| 7 | 任务日志 UMG 模态（B1） | `CWHUDRootWidget.cpp/.Refresh.cpp` | 12 行任务卡池、每卡 4 条目标、独立开关与 `cw.UI.ProbeQuestLog` |
| 8 | 对话/交涉 UMG 模态（B2） | `CWHUDRootWidget.cpp/.Refresh.cpp`、`CWHUDDialogueOverlay.h/.cpp` | 真实 UMG 按钮、打字机、记录抽屉、4 卡选项池、独立开关与双探针 |
| 9 | 搜刮/扒窃 UMG 模态（B3） | `CWHUDRootWidget.cpp/.Refresh.cpp`、`CWHUDLootingOverlay.h/.cpp` | 8 行搜刮池、6+6 行窃取/栽赃池、真实行按钮、页签、独立开关与三探针 |
| 10 | 暂停/存档/读档 UMG 模态（B4） | `CWHUDRootWidget.cpp/.Refresh.cpp` | 8 项主菜单、5 槽保存浏览器、6 槽读取/删除浏览器、独立开关与三探针 |
| 11 | 背包/文书 UMG 模态（B5） | `CWHUDRootWidget.cpp/.Refresh.cpp`、`CWHUDInventoryOverlay.cpp` | 5×4 背包槽位、5 类筛选、检视/使用/丢弃、羊皮纸文书阅读器、共享开关与双探针 |
| 12 | 角色档案 UMG 模态（B6） | `CWHUDRootWidget.cpp/.Refresh.cpp`、`CWHUDCharacterSheetOverlay.cpp` | 三栏 SPECIAL/技能加点、生命/行动力/负重、通缉声誉、页签切换、独立开关与探针 |

---

## 三、架构设计

### 3.1 管理器与创建时机

`UCWUIManagerSubsystem` 是 `UWorldSubsystem`，仅在游戏世界创建：

```cpp
bool UCWUIManagerSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    const UWorld* World = Cast<UWorld>(Outer);
    return World && World->IsGameWorld();
}
```

创建链：

```text
ACWHUD::BeginPlay()
  -> UCWUIManagerSubsystem::EnsureHUDWidget(this)
     -> CreateWidget<UCWHUDRootWidget>(PC, StaticClass)
     -> EnsureProgrammaticWidgetTree()
     -> AddToViewport(0)
     -> SetVisibility(SelfHitTestInvisible)
```

关键约束：

- **失败必回退**：管理器禁用、无 PlayerController、`CreateWidget` 失败或 WidgetTree 未构建时均返回 `nullptr`，`ACWHUD` 自动走 Canvas；
- **运行时撤层**：`cw.UI.UMG 0` 会调用 `ReleaseHUDWidget()`，立即移除已挂载的 UMG 层，避免与 Canvas 双画；
- **不依赖 WBP**：所有控件由 `WidgetTree->ConstructWidget` 创建，干净检出即可运行，不引入新的二进制资产依赖。

### 3.2 常驻层与模态层的绘制边界

`ACWHUD::DrawHUD()` 的新分流：

```text
UMG 启用且根控件可用
  ├─ 每帧 RefreshFromHUD()
  ├─ 跳过 Canvas 常驻 HUD（罗盘/准星/提示/局势卡/战斗条/通知）
  ├─ 任务日志/对话/搜刮/扒窃/暂停/背包/文书/角色档案 UMG 激活时，分别跳过对应 Canvas 模态与命中测试
  └─ 对应面板单独回退时，Canvas 仍按原逻辑绘制
UMG 禁用或创建失败
  └─ 全部走原 Canvas 路径
```

UMG 根控件内部再分三层：

| 层 | 内容 | 模态打开时 |
| :--- | :--- | :--- |
| `HUDLayer` | 罗盘、准星、交互提示、局势卡、战斗条、敌人血条、锁定、浮动伤害、操作指南 | `Collapsed` |
| `ModalLayer` | 任务日志只读面板（B1）、对话/交涉面板（B2）、搜刮/扒窃面板（B3）、暂停/存档/读档面板（B4）、背包/文书面板（B5）、角色档案面板（B6） | 由各面板自身可见性决定；`ModalLayer` 在根刷新阶段统一展开 |
| `NotificationLayer` | 通知队列 | 保持可见（通知属于跨模态反馈） |

每个模态的暗角与面板同步显隐：任务日志、搜刮、扒窃各自持有 scrim，非当前模态的暗角不会叠加；对话沿用其无全屏暗角的原视觉。

常驻层控件为 `SelfHitTestInvisible`，不抢占鼠标。B2~B6 模态例外：对话选项卡/记录/翻页、搜刮/扒窃行按钮、暂停/存档/读档按钮、背包槽位/筛选/使用/丢弃、文书关闭按钮与角色档案加点/页签/关闭按钮均为真实可命中的 Slate 按钮；面板背景与正文仍为 `SelfHitTestInvisible`，避免遮挡按钮。

### 3.3 数据权威与刷新策略

- **单一数据源**：UMG 不复制 HUD 状态，`RefreshFromHUD(ACWHUD*, bool bModalOpen)` 直接读取 `ACWHUD` 的权威字段；
- **不重建树**：控件在首次构建后复用，刷新只更新 `SetText`、`SetVisibility`、`SetColorAndOpacity` 与 `CanvasPanelSlot` 的位置/尺寸；
- **无 Tick**：不在 `NativeTick` 中刷新，由 `ACWHUD::DrawHUD()` 驱动，保持与旧 HUD 相同的更新节拍；
- **视口解析**：优先 `HUD->Canvas->ClipX/ClipY`，其次 `GEngine->GameViewport`，末级回退 `1920×1080`；
- **DPI**：统一使用 `CWUITheme::ComputeUIScale(ViewW, ViewH)`，与 Canvas 路径保持同一缩放口径；
- **静态笔刷只解析一次**：罗盘轨道、指针、准星、按键帽与生命/行动点/精力/架势图标在 `bStaticBrushesApplied` 后不再查 UIKit；
- **无资产兜底**：UIKit 未命中时使用瞬态 1×1 白色纹理 + 颜色 tint，避免默认棋盘格纹理破坏 HUD。

### 3.4 已覆盖的常驻元素

| 区域 | 内容 |
| :--- | :--- |
| 罗盘 | 8 航向刻度、可见刻度标签、POI 标签、中心指针 |
| 准星 | 基础准星、潜行警戒徽章、锁定标记 |
| 交互 | 世界锚点提示、按键帽、目标菱形字标、目击视线副标 |
| 局势卡 | 标题、任务摘要行、生命周期/目标状态徽章、感知图例 |
| 战斗 | 生命/行动点/精力/架势四条、敌人生命/架势条、战斗状态徽章 |
| 浮动反馈 | 8 个池化浮动伤害文本 |
| 通知 | 4 个池化通知条目 |
| 操作指南 | 可切换的底部左侧卡片 |
| 任务日志 | 12 行任务卡池、每卡最多 4 条目标、生命周期胶囊、Epoch、动态目标与状态角标 |
| 对话/交涉 | 980×428 底部模态、标题横幅、NPC 头像/阵营纹章、身份副标题、打字机正文、叙事舞台提示、快进提示 |
| 对话选项 | 4 张池化选项卡（真实 `UButton`）、热键方章、语义标签、上/下滚动按钮 |
| 对话记录 | 6 行池化时间线、上/下翻页、空记录提示、记录切换按钮 |
| 搜刮 | 660×500 居中模态、全屏暗角、8 行池化物品行（整行按钮）、空态、[R] 全部拾取、关闭 |
| 扒窃 | 660×520 居中模态、数值对抗条、窃取/栽赃页签、6+6 行池化动作池、成功率着色、风险提示 |
| 暂停主菜单 | 468×584 居中模态、状态摘要、8 项主菜单按钮、[Esc] 返回提示 |
| 保存浏览器 | 720×580 居中模态、新建槽位、5 行存档槽位、类型徽章、区域/等级/生命/时间/游玩时长、覆盖保存 |
| 读取浏览器 | 720×580 居中模态、6 行存档槽位、读取行按钮、删除按钮、空态、返回主菜单 |
| 背包 | 5×4 槽位网格、5 类筛选、金币/负重摘要、角色档案切换、右侧检视区、使用/丢弃、[Esc] 关闭 |
| 文书阅读 | 居中羊皮纸阅读器、标题、正文滚动区、敌对威胁提示、关闭后返回背包 |
| 角色档案 | 1040×610 三栏模态、等级/经验、头像/银币/生命·行动力·负重、7 维 SPECIAL 加点、7 项技能加点、战斗摘要、通缉声誉、因果特质、行囊页签 |

---

## 四、切换与回退

| 入口 | 值 | 行为 |
| :--- | :--- | :--- |
| `Config/DefaultGame.ini` → `bUseUMGUI` | `True` | 新默认：常驻 HUD 走 UMG |
| `Config/DefaultGame.ini` → `bUseUMGUI` | `False` | 常驻 HUD 走 Canvas |
| 控制台 `cw.UI.UMG` | `-1` | 跟随 Project Settings（默认） |
| 控制台 `cw.UI.UMG` | `0` | 强制 Canvas，并立即撤下 UMG 层 |
| 控制台 `cw.UI.UMG` | `1` | 强制 UMG，忽略设置 |
| 控制台 `cw.UI.UMG.QuestLog` | `-1` | 任务日志跟随全局 UMG（默认） |
| 控制台 `cw.UI.UMG.QuestLog` | `0` | 仅任务日志回退 Canvas，常驻 HUD 仍走 UMG |
| 控制台 `cw.UI.UMG.QuestLog` | `1` | 任务日志强制 UMG |
| 控制台 `cw.UI.UMG.Dialogue` | `-1` | 对话/交涉跟随全局 UMG（默认） |
| 控制台 `cw.UI.UMG.Dialogue` | `0` | 仅对话/交涉回退 Canvas，常驻 HUD 与任务日志不受影响 |
| 控制台 `cw.UI.UMG.Dialogue` | `1` | 对话/交涉强制 UMG |
| 控制台 `cw.UI.UMG.Looting` | `-1` | 搜刮/扒窃跟随全局 UMG（默认） |
| 控制台 `cw.UI.UMG.Looting` | `0` | 搜刮与扒窃同时回退 Canvas，其他 UMG 面板不受影响 |
| 控制台 `cw.UI.UMG.Looting` | `1` | 搜刮/扒窃强制 UMG |
| 控制台 `cw.UI.UMG.Pause` | `-1` | 暂停/存档/读档跟随全局 UMG（默认） |
| 控制台 `cw.UI.UMG.Pause` | `0` | 仅暂停/存档/读档回退 Canvas，其他 UMG 面板不受影响 |
| 控制台 `cw.UI.UMG.Pause` | `1` | 暂停/存档/读档强制 UMG |
| 控制台 `cw.UI.UMG.Inventory` | `-1` | 背包/文书跟随全局 UMG（默认） |
| 控制台 `cw.UI.UMG.Inventory` | `0` | 背包与文书同时回退 Canvas，其他 UMG 面板不受影响 |
| 控制台 `cw.UI.UMG.Inventory` | `1` | 背包/文书强制 UMG |
| 控制台 `cw.UI.UMG.CharacterSheet` | `-1` | 角色档案跟随全局 UMG（默认） |
| 控制台 `cw.UI.UMG.CharacterSheet` | `0` | 仅角色档案回退 Canvas，其他 UMG 面板不受影响 |
| 控制台 `cw.UI.UMG.CharacterSheet` | `1` | 角色档案强制 UMG |

回退不需要重启关卡，也不需要重新编译：

```text
cw.UI.UMG 0
cw.UI.ProbeUMG
```

探针应输出 `umg_enabled=false`、`widget_created=false`，且视口内不再残留 UMG 层。

---

## 五、验收证据

### 5.1 构建与静态门禁

| 检查 | 结果 |
| :--- | :--- |
| `Build.bat CausalWorldEditor Win64 Development` | **Succeeded**（Target is up to date） |
| `python Scripts/audit_scene_assets.py --strict` | **PASS / RC=0** |
| `python docs/C_工具脚本/validate_v4_schemas.py` | **PASS / RC=0** |
| 门禁 [4] 硬编码资产路径 | 0 |
| 门禁 [5] 同步资产加载 | 2（数据驱动动态路径，既有基线） |
| 门禁 [7] Canvas/HUD 立即模式绘制 | 578（Canvas 回退实现保留，待最终删除后收紧） |

### 5.2 正向 UMG 探针

命令：

```powershell
UnrealEditor-Cmd.exe CausalWorld.uproject /Game/Maps/L_MinimalSandbox `
  -game -nullrhi -unattended -nosplash '-ExecCmds=cw.UI.ProbeUMG' -log
```

批次 A 常驻层基线（`Saved/umg_hud_probe.json`，152 控件）：

```json
{
  "umg_enabled": true,
  "widget_created": true,
  "widget_class": "CWHUDRootWidget",
  "tree_built": true,
  "widget_count": 152,
  "viewport_w": 1920,
  "viewport_h": 1080,
  "ui_scale": 1.4,
  "visible_compass_ticks": 3,
  "notification_count": 1,
  "enemy_bar_visible": false,
  "hud_visible": true,
  "situation_title": "最小接入示例 · 数据驱动沙盒",
  "situation_lines": [
    "装配来源：SceneDefs/MinimalSandbox.json",
    "库房门：需火漆印交涉，或取得库房钥匙"
  ],
  "combat_state": "【常态 空闲】"
}
```

日志同时出现：

```text
[CWUMG] HUD 常驻层已启用（C++ WidgetTree，ZOrder=0，Widgets=152）。
[CWUMG] Probe PASS → Saved/umg_hud_probe.json
```

### 5.3 B1 任务日志探针

命令：

```powershell
UnrealEditor-Cmd.exe CausalWorld.uproject /Game/Maps/L_MinimalSandbox `
  -game -nullrhi -unattended -nosplash '-ExecCmds=cw.UI.ProbeQuestLog' -log
```

`Saved/umg_quest_log_probe.json` 实测：

```json
{
  "umg_enabled": true,
  "quest_log_umg_enabled": true,
  "tree_built": true,
  "widget_count": 356,
  "viewport_w": 1920,
  "viewport_h": 1080,
  "ui_scale": 1.4,
  "hud_visible": false,
  "quest_log_visible": true,
  "quest_log_umg_active": true,
  "quest_log_quest_count": 1,
  "quest_log_objective_count": 1
}
```

说明：

- B1 新增 204 个控件（12 行任务卡池），当前树总计 **356** 个控件；
- 任务日志打开时 `HUDLayer` 折叠、`ModalLayer` 显示，通知层仍在树顺序上后置并保持顶层；
- `RefreshQuestLog` 用任务快照签名缓存决定是否重建行内容，未变化时只保留已有 Slate 树。

### 5.4 B2 对话探针

命令：

```powershell
UnrealEditor-Cmd.exe CausalWorld.uproject /Game/Maps/L_MinimalSandbox `
  -game -nullrhi -unattended -nosplash '-ExecCmds=cw.UI.ProbeDialogue' -log
```

NPC 对话正向探针（`Saved/umg_dialogue_probe.json`）实测：

```json
{
  "umg_enabled": true,
  "dialogue_umg_enabled": true,
  "widget_count": 447,
  "dialogue_visible": true,
  "dialogue_umg_active": true,
  "dialogue_scene_mode": false,
  "dialogue_choice_count": 7,
  "dialogue_visible_choice_count": 4,
  "dialogue_history_count": 1,
  "dialogue_speaker": "守备队长·万斯",
  "dialogue_subtitle": "领主商站守备队  ·  神色平静",
  "dialogue_body_preview": "「黑河哨卡奉令盘查所有商队货车。你是来递交证据，还是替哪方说情？」"
}
```

场景交互对话正向探针（`Saved/umg_dialogue_scene_probe.json`）实测：

```json
{
  "dialogue_scene_mode": true,
  "dialogue_choice_count": 3,
  "dialogue_visible_choice_count": 3,
  "dialogue_history_count": 1,
  "dialogue_speaker": "封扣货箱",
  "dialogue_subtitle": "容器查探  ·  内含 1 件物品",
  "dialogue_body_preview": "商队货箱缝隙里透出一股浓烈的清热苦药草气息。"
}
```

说明：

- B2 新增 91 个控件（4 张选项卡 + 6 行记录池 + 按钮/装饰），当前树总计 **447** 个控件；
- 探针会临时打开对话面板，写盘后恢复关闭状态；场景探针优先选择世界中的 `ACWInteractableActor`；
- `RefreshDialogue` 每帧只刷新文本、尺寸与可见性，选项内容变化时复用同一批按钮；
- 场景交互动作由 `UCWHUDDialogueOverlay::RefreshSceneDialogueOptions` 重算，与 Canvas 路径同源；
- 选项排序由 `UCWHUDDialogueOverlay::GetOrderedExecutableChoices` 提供，UMG 与 Canvas 不再各自维护优先级规则。

### 5.5 B3 搜刮/扒窃探针

命令：

```powershell
UnrealEditor-Cmd.exe CausalWorld.uproject /Game/Maps/L_BlackRiverTrade `
  -game -nullrhi -unattended -nosplash '-ExecCmds=cw.UI.ProbeLooting' -log
UnrealEditor-Cmd.exe CausalWorld.uproject /Game/Maps/L_BlackRiverTrade `
  -game -nullrhi -unattended -nosplash '-ExecCmds=cw.UI.ProbePickpocket' -log
UnrealEditor-Cmd.exe CausalWorld.uproject /Game/Maps/L_BlackRiverTrade `
  -game -nullrhi -unattended -nosplash '-ExecCmds=cw.UI.ProbePickpocketPlant' -log
```

容器搜刮（`Saved/umg_looting_probe.json`）实测：

```json
{
  "widget_count": 597,
  "looting_visible": true,
  "looting_umg_active": true,
  "looting_title": "容器物品 · 封扣货箱",
  "looting_item_count": 1,
  "looting_visible_item_count": 1,
  "looting_empty": "(此箱内物品已全部取走)"
}
```

口袋窃取（`Saved/umg_pickpocket_probe.json`）实测：

```json
{
  "pickpocket_visible": true,
  "pickpocket_umg_active": true,
  "pickpocket_plant_tab": false,
  "pickpocket_title": "顺手牵羊 · 守备队长·万斯",
  "pickpocket_steal_count": 2,
  "pickpocket_visible_steal_count": 2,
  "pickpocket_plant_count": 0
}
```

栽赃页签（`Saved/umg_pickpocket_plant_probe.json`）实测：

```json
{
  "pickpocket_plant_tab": true,
  "pickpocket_steal_count": 2,
  "pickpocket_visible_steal_count": 0,
  "pickpocket_plant_count": 0
}
```

说明：

- B3 新增 150 个控件（8 行搜刮池 + 6+6 行窃取/栽赃池 + 页签/按钮/装饰），当前树总计 **597** 个控件；
- 搜刮与扒窃行均为整行 `UButton`，点击事件按 `SourceIndex` 调用 `LootItem` / `StealItem` / `PlantItem`，不再依赖 Canvas 包围盒；
- 搜刮行池上限 8 行，列表超出可视高度时截断；这与原 Canvas 面板“按剩余高度绘制”的行为一致，尚未引入滚动条；
- 窃取概率、栽赃过滤（`bCanPlant`）与口袋/背包容器 ID 均沿用原有业务入口；
- `cw.UI.ProbePickpocketPlant` 会打开面板后切到栽赃页，用于验证页签与行池切换，不实际执行栽赃。

### 5.6 B4 暂停/存档/读档探针

命令：

```powershell
UnrealEditor-Cmd.exe CausalWorld.uproject /Game/Maps/L_MinimalSandbox `
  -game -nullrhi -unattended -nosplash '-ExecCmds=cw.UI.ProbePause' -log
UnrealEditor-Cmd.exe CausalWorld.uproject /Game/Maps/L_MinimalSandbox `
  -game -nullrhi -unattended -nosplash '-ExecCmds=cw.UI.ProbeSaveBrowser' -log
UnrealEditor-Cmd.exe CausalWorld.uproject /Game/Maps/L_MinimalSandbox `
  -game -nullrhi -unattended -nosplash '-ExecCmds=cw.UI.ProbeLoadBrowser' -log
```

暂停主菜单（`Saved/umg_pause_probe.json`）实测：

```json
{
  "widget_count": 741,
  "pause_visible": true,
  "pause_umg_active": true,
  "pause_mode": "Main",
  "pause_summary": "生命 200/200  ·  耐力 83/83  ·  负重 0.0/210.0 kg",
  "pause_button_count": 8
}
```

保存浏览器（`Saved/umg_save_browser_probe.json`）实测：

```json
{
  "pause_mode": "SaveGameBrowser",
  "save_browser_visible": true,
  "save_slot_count": 4,
  "save_visible_slot_count": 4
}
```

读取浏览器（`Saved/umg_load_browser_probe.json`）实测：

```json
{
  "pause_mode": "LoadGameBrowser",
  "load_browser_visible": true,
  "load_slot_count": 4,
  "load_visible_slot_count": 4
}
```

说明：

- B4 新增 144 个控件（8 项主菜单 + 5 行保存槽 + 6 行读取槽 + 对应操作按钮/图标/文本），当前树总计 **741** 个控件；
- 主菜单 8 个按钮直接调用原 `ACWHUD` / `UCWSaveManager` 入口；保存与读取浏览器不复制存档序列化逻辑；
- 槽位数据每次打开浏览器时由 `UCWHUDPauseOverlay::RefreshSaveSlotList` 枚举，UMG 只消费 `CachedSaveSlots`；
- 探针会临时打开暂停菜单并切到目标子页面，写盘后恢复原暂停状态。

### 5.7 B5 背包/文书探针

命令：

```powershell
UnrealEditor-Cmd.exe CausalWorld.uproject /Game/Maps/L_MinimalSandbox `
  -game -nullrhi -unattended -nosplash '-ExecCmds=cw.UI.ProbeInventory,cw.UI.ProbeDocument' -log
```

背包（`Saved/umg_inventory_probe.json`）实测：

```json
{
  "widget_count": 907,
  "inventory_umg_enabled": true,
  "inventory_visible": true,
  "inventory_umg_active": true,
  "inventory_selected_name": "随身银币",
  "inventory_total_count": 1,
  "inventory_filtered_count": 1,
  "inventory_visible_slot_count": 1,
  "inventory_filter_index": 0
}
```

文书（`Saved/umg_document_probe.json`）实测：

```json
{
  "widget_count": 907,
  "document_visible": true,
  "document_umg_active": true,
  "document_title": "测试文书：黑盐河渡口通行记录",
  "document_body_preview": "此页为 UMG 文书阅读器探针回退样本……",
  "document_threat": false
}
```

说明（以下为 B5 提交时快照；B6 完成后总控件数为 **1144**）：

- B5 新增 166 个控件（背包 156 + 文书 10），当前树总计 **907** 个控件；
- 背包按 5×4 固定槽池构建，空槽折叠；筛选、选中槽与检视区数据均来自 `Player_Inventory` 与 `FCWItemUtils`；
- 文书打开时 `RefreshInventory` 折叠背包面板，`RefreshDocument` 显示阅读器；关闭文书面板后背包自动恢复；
- 探针优先查找背包内 `bReadable` 物品并调用 `UseInventoryItem`；当前最小/黑河存档无此类物品时，回退内置样本文书；
- `cw.UI.UMG.Inventory 0` 时背包与文书均回退 Canvas，探针输出 `inventory_visible=false`、`document_visible=false`。

### 5.8 B6 角色档案探针

命令：

```powershell
UnrealEditor-Cmd.exe CausalWorld.uproject /Game/Maps/L_BlackRiverTrade `
  -game -nullrhi -unattended -nosplash '-ExecCmds=cw.UI.ProbeCharacterSheet' -log
```

`Saved/umg_character_sheet_probe.json` 实测（B6 完成后总控件数 1144）：

```json
{
  "umg_enabled": true,
  "character_sheet_umg_enabled": true,
  "widget_count": 1144,
  "character_sheet_visible": true,
  "character_sheet_umg_active": true,
  "character_sheet_name": "无名旅人",
  "character_sheet_level": 1,
  "character_sheet_stat_count": 7,
  "character_sheet_skill_count": 7,
  "character_sheet_unassigned_stat_points": 1,
  "character_sheet_unassigned_skill_points": 5,
  "character_sheet_bounty": 0
}
```

说明：

- B6 新增 237 个控件（三栏面板、7 张 SPECIAL 卡 + 70 格 pip、7 张技能卡 + 进度条、页签/关闭/加点按钮与摘要文本），当前树总计 **1144** 个控件；
- 属性与技能加点直接调用 `UCWSpecialStatsComponent` 的既有分配入口，成功后通过 `ACWHUD::ShowNotification` 复用 Canvas 文案；
- 行囊页签先关闭角色档案再打开背包，避免两个模态同时持有输入焦点；
- 探针会临时打开角色档案，写盘后恢复原来的关闭状态。

### 5.9 回退探针

执行 `cw.UI.UMG 0,cw.UI.ProbeUMG` 后：

```json
{
  "umg_enabled": false,
  "widget_created": false,
  "widget_class": "None"
}
```

执行 `cw.UI.UMG.QuestLog 0,cw.UI.ProbeQuestLog` 后：

```json
{
  "umg_enabled": true,
  "quest_log_umg_enabled": false,
  "hud_visible": false,
  "quest_log_visible": false,
  "quest_log_umg_active": false
}
```

说明全局开关能在运行期卸下 UMG 层，且任务日志可单独回退 Canvas，不影响常驻 HUD。

执行 `cw.UI.UMG.Dialogue 0,cw.UI.ProbeDialogue` 后：

```json
{
  "umg_enabled": true,
  "dialogue_umg_enabled": false,
  "dialogue_visible": false,
  "dialogue_umg_active": false
}
```

说明对话可单独回退 Canvas，常驻 HUD 与任务日志仍保持 UMG。

执行 `cw.UI.UMG.Looting 0,cw.UI.ProbeLooting` 后：

```json
{
  "umg_enabled": true,
  "looting_umg_enabled": false,
  "looting_visible": false,
  "looting_umg_active": false
}
```

执行 `cw.UI.UMG.Looting 0,cw.UI.ProbePickpocket` 后：

```json
{
  "looting_umg_enabled": false,
  "pickpocket_visible": false,
  "pickpocket_umg_active": false
}
```

说明搜刮/扒窃共用开关，可整体回退 Canvas，常驻 HUD、任务日志与对话仍保持 UMG。

执行 `cw.UI.UMG.Pause 0,cw.UI.ProbePause` 后：

```json
{
  "umg_enabled": true,
  "pause_umg_enabled": false,
  "pause_visible": false,
  "pause_umg_active": false
}
```

执行 `cw.UI.UMG.Pause 0,cw.UI.ProbeSaveBrowser` 后，`save_browser_visible=false`、`save_visible_slot_count=0`；说明暂停/存档/读档可单独回退，常驻 HUD 与其他 UMG 模态保持启用。

执行 `cw.UI.UMG.Inventory 0,cw.UI.ProbeInventory,cw.UI.ProbeDocument` 后：

```json
{
  "umg_enabled": true,
  "inventory_umg_enabled": false,
  "inventory_visible": false,
  "inventory_umg_active": false,
  "document_visible": false,
  "document_umg_active": false
}
```

说明背包/文书共用开关，可整体回退 Canvas，常驻 HUD、任务日志、对话、搜刮与暂停仍保持 UMG。

执行 `cw.UI.UMG.CharacterSheet 0,cw.UI.ProbeCharacterSheet` 后：

```json
{
  "umg_enabled": true,
  "character_sheet_umg_enabled": false,
  "character_sheet_visible": false,
  "character_sheet_umg_active": false
}
```

说明角色档案可单独回退 Canvas，常驻 HUD 与其他 UMG 模态仍保持启用。

### 5.10 逻辑回归

| 场景 | 结果 |
| :--- | :--- |
| `Run_Minimal_Test.bat` | **PASS** |
| `tes_features`（14 套） | **PASS**，14 个 Suite 全为 `true` |
| `step2_mirehaven` / `step3_cognitive` | PASS（批次内既有复跑） |
| `wp05` / `wp06` / `wp07` / `wp09` / `wp10` | PASS（批次内既有复跑） |

---

## 六、已知边界

1. **视觉验收仍需交互式执行**：本机 `-nullrhi` 不产帧，`-RenderOffscreen` 会崩溃；探针只能证明树结构与数据状态，不能替代像素级比对。需在交互式环境运行 `Run_BlackRiver_Trade.bat`，对比 `cw.UI.UMG 1` 与 `cw.UI.UMG 0`。
2. **Canvas 回退实现全部保留**：常驻 HUD、任务日志、对话/交涉、搜刮/扒窃、暂停/存档/读档、背包/文书与角色档案均已由 UMG 接管，但对应 Canvas 代码仍保留用于单面板回退。Canvas 模态与 Slate 通知层的最终叠放顺序仍需实机确认。
3. **门禁 [7] 暂不下降**：任务日志、对话、搜刮/扒窃与暂停/存档/读档的 Canvas 实现均保留用于单面板回退，因此计数仍为 578；只有最终删除对应 Canvas 代码后才收紧。
4. **纯 C++ WidgetTree 的取舍**：优点是零 WBP 依赖、可无头验证、便于 Code Review；代价是设计师无法直接在 UMG Designer 中调整布局。若后续需要美术迭代，可增加可选 WBP 子类覆盖，而不改变管理器契约。
5. **刷新仍由 DrawHUD 驱动**：不是零 Tick 的事件驱动架构；任务日志已用签名缓存避免每帧重建行，对话选项与记录池也只复用控件，但文本排版仍由每帧刷新驱动。后续模态迁移可进一步借鉴 `UCWCausalTelemetryWidget` 的 `InvalidationBox` + 事件失效模式。
6. **UMG 模态的鼠标接管边界**：仅当对应 `b*UMGActive` 为真时旁路 Canvas 命中（对话、搜刮、扒窃、暂停、背包、文书、角色档案分别判断）；单面板回退后仍走原 Canvas 包围盒逻辑。键盘快捷键（数字选项、R、Esc、J、F9、I/Tab、K 等）继续由 `ACWHUD` / `ACWCharacter` 统一处理，UMG 不另建输入栈。
7. **场景交互对话的选项来源**：UMG 每帧调用 `RefreshSceneDialogueOptions`，其内部仍会访问场景实体与内容注册表；当前刷新节拍与 Canvas 相同，尚未做签名缓存。
8. **搜刮/扒窃列表未加滚动**：行池按面板可视高度截断，超出部分需先取走或关闭重开；与 Canvas 现有行为一致，后续可再引入 `UScrollBox`。
9. **存档浏览器固定槽位上限**：保存浏览器显示 5 行、读取浏览器显示 6 行，超出部分当前不滚动；与 Canvas 面板原有显示上限一致，后续可统一改为 `UScrollBox`。

---

## 七、批次收口：模态面板迁移

Phase 3 的模态迁移已全部完成：

| 顺序 | 面板 | 现有实现 | 门禁调用数（参考） |
| :--- | :--- | :--- | :--- |
| ~~B1~~ | ~~任务日志~~ | `CWHUDQuestLogOverlay.cpp` | 已完成（UMG + Canvas 回退） |
| ~~B2~~ | ~~对话/协商~~ | `CWHUDDialogueOverlay.cpp` | 已完成（UMG + Canvas 回退，447 控件） |
| ~~B3~~ | ~~搜刮/扒窃~~ | `CWHUDLootingOverlay.cpp` | 已完成（UMG + Canvas 回退，597 控件） |
| ~~B4~~ | ~~暂停/存档/读档~~ | `CWHUDPauseOverlay.cpp` | 已完成（UMG + Canvas 回退，741 控件） |
| ~~B5~~ | ~~背包/文书~~ | `CWHUDInventoryOverlay.cpp` | 已完成（UMG + Canvas 回退，907 控件） |
| ~~B6~~ | ~~角色档案~~ | `CWHUDCharacterSheetOverlay.cpp` | 已完成（UMG + Canvas 回退，1144 控件） |

每个面板应满足：

- 独立开关或统一 `cw.UI.UMG` 回退；
- UMG 打开时完全旁路对应 Canvas 绘制；
- 鼠标命中、键盘快捷键、暂停状态与存档槽位行为保持不变；
- 探针记录面板可见性、关键文本与按钮数量；
- 删除对应 Canvas 实现后再运行 `--update-baseline` 收紧门禁 [7]。

---

## 八、文件清单

```text
Source/CausalWorld/Public/UI/CWUIManagerSubsystem.h
Source/CausalWorld/Private/UI/CWUIManagerSubsystem.cpp
Source/CausalWorld/Public/UI/CWHUDRootWidget.h
Source/CausalWorld/Private/UI/CWHUDRootWidget.cpp
Source/CausalWorld/Private/UI/CWHUDRootWidgetRefresh.cpp
Source/CausalWorld/Private/Core/HUD/CWHUDDialogueOverlay.h
Source/CausalWorld/Private/Core/HUD/CWHUDDialogueOverlay.cpp
Source/CausalWorld/Private/Core/HUD/CWHUDLootingOverlay.h
Source/CausalWorld/Private/Core/HUD/CWHUDLootingOverlay.cpp
Source/CausalWorld/Public/Core/CWHUD.h
Source/CausalWorld/Private/Core/CWHUD.cpp
Config/DefaultGame.ini
```
