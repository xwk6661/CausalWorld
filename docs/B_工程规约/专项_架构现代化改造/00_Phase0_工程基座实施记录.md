# Phase 0 工程基座实施记录（模块拆分 / L1 全局配置 / 架构门禁）

> **对应方案**：《CausalWorld 项目架构审计与工程化改造实施方案》§七 Phase 0（P0 基座）
> **实施日期**：2026-12-12
> **基线提交**：`e6d4fc1`（master，工作区干净）
> **结论**：Phase 0 四项交付物全部落地，编译 0 error、无头回归 8 套全 PASS、架构门禁 7 门全绿。

---

## 一、交付总览

| # | 交付物 | 落地位置 | 验收证据 |
| :--- | :--- | :--- | :--- |
| 1 | 独立编辑器模块 `CausalWorldEditor`（Type: Editor） | `Source/CausalWorldEditor/`（4 源文件）+ `CausalWorld.uproject` 注册 | `UnrealEditor-CausalWorldEditor.dll` 产出；编辑器内 `unreal.CWEditorAnimationTools` 可见 |
| 2 | L1 全局配置层 `UCWProjectSettings` | `Source/CausalWorld/Public|Private/Core/CWProjectSettings.h/.cpp` + `Config/DefaultGame.ini` | Project Settings -> Game -> CausalWorld 可读；CDO 实测解析出 `BP_CWCharacter_C` / `BP_CWHUD_C` |
| 3 | Runtime 剥离 `#if WITH_EDITOR` 资产改造代码（约 800 行） | 见 §三 逐文件清单 | 门禁 [6]：Runtime `#if WITH_EDITOR` 资产改造块 = 0；`Build.cs` 编辑器依赖 = 0 |
| 4 | 架构门禁升级为 7 门 + 棘轮基线 | `Scripts/audit_scene_assets.py` + `Scripts/audit/architecture_baseline.json` | `python Scripts/audit_scene_assets.py --strict` → PASS，RC=0 |

---

## 二、L1 全局配置层（UCWProjectSettings）

### 2.1 设计契约

- `UCLASS(config = Game, defaultconfig, BlueprintType, meta = (DisplayName = "CausalWorld"))`，归入 `Project Settings -> Game -> CausalWorld`。
- 所有资产槽位一律 **软引用**（`TSoftClassPtr` / `TSoftObjectPtr`）；**C++ 默认值全部为空**，真实路径只写在 `Config/DefaultGame.ini`。这一条是"Runtime 零硬编码资产路径"能够成立的结构性前提。
- 解析统一走空指针安全入口，加载失败只告警并回退原生类，绝不让存档/关卡起局失败：

| 入口 | 语义 |
| :--- | :--- |
| `ResolveDefaultPawnClass(Fallback)` | 未配置 → 返回 `Fallback`；配置但加载失败/类型不符 → Warning + `Fallback` |
| `ResolveDefaultHUDClass(Fallback)` | 同上 |
| `ResolveDataAsset(Slot, SlotName)` | 空槽位静默返回 `nullptr`（允许功能未启用），加载失败告警 |

### 2.2 已注册槽位

| 分组 | 槽位 | 现状 |
| :--- | :--- | :--- |
| `Core\|Classes` | `DefaultPawnClass` / `DefaultHUDClass` | ✅ 已接入 `ACWGameModeBase` |
| `Data\|Visuals` | `InteractableVisualRegistry` / `ItemVisualRegistry` / `NPCVisualProfileRegistry` | 空（Phase 1 产出资产后填写） |
| `Data\|UI` | `UIKitRegistry` / `UITheme` | 空（Phase 1 / Phase 3） |
| `Data\|Tuning` | `CombatTuning` / `LocomotionConfig` | 空（Phase 1） |
| `Data\|Animation` | `CharacterAnimSet` / `GestureLibrary` | 空（Phase 2） |
| `Data\|Localization` | `GlobalUIStringTable` / `GlobalSystemStringTable` | 空（Phase 1） |
| `Switches\|Runtime` | `bEnableEditorAssetFixupsOnStartup` / `bUseUMGUI` / `bUseEnhancedInput` | 默认 `False`（灰度开关，供 Phase 2/3/4 回退对照） |

### 2.3 默认值（Config/DefaultGame.ini）

```ini
[/Script/CausalWorld.CWProjectSettings]
DefaultPawnClass=/Game/Core/Blueprints/BP_CWCharacter.BP_CWCharacter_C
DefaultHUDClass=/Game/Core/Blueprints/BP_CWHUD.BP_CWHUD_C
bEnableEditorAssetFixupsOnStartup=False
bUseUMGUI=False
bUseEnhancedInput=False
```

> 换角色/HUD 蓝图从此只需改 ini 或在编辑器面板下拉选择：**0 行 C++ 改动、0 次重编译**。

---

## 三、Runtime 编辑器代码剥离（逐文件）

| 文件 | 处理 | 行数变化 |
| :--- | :--- | :--- |
| `Private/Character/CWCharacterAnimInstance.cpp` | 删除编辑器 include 块与 `UpgradeAnimBPsForLayeredCrouch` / `cw.UpgradeLayeredCrouchABP` / `cw.DiagnoseABP`，仅保留 `NativeUpdateAnimation` | 546 → 35 |
| `Private/Combat/CWCombatAnimationLibrary.cpp` | 删除编辑器 include 块与 `FixupLocomotionBlendSpaces` / `BypassControlRigInAnimBP` | 510 → 158 |
| `Public/Character/CWCharacterAnimInstance.h` | 删除 `#if WITH_EDITOR` 静态工具声明（留注释指向新宿主） | — |
| `Private/Combat/CWCombatAnimationLibrary.h` | 同上 | — |
| `Public/Combat/CWCombatComponent.h` / `Private/.../CWCombatComponent.cpp` | 删除 `FixupLocomotionBlendSpaces` 转发层 | — |
| `Private/Core/CWGameModeBase.cpp` | ① 构造函数两处 `ConstructorHelpers::FClassFinder`（含 `BP_AIWorldCharacter` 历史回退）改为原生兜底类 + `InitGame` 走 `UCWProjectSettings`；② 删除 `-cwfixupblendspaces` 开关与"首次进关卡自动修 BlendSpace" | 净减 2 处硬编码路径 / 1 个隐式副作用 |
| `CausalWorld.Build.cs` | 移除 `UnrealEd` / `AnimGraph` / `AnimGraphRuntime` / `BlueprintGraph` 条件依赖；新增 `DeveloperSettings` | — |
| `CWSceneSetupSubsystem.cpp` | **保留** `#if WITH_EDITOR` 的 `GetActorLabel()`（编辑器标签读取，非资产改造），在门禁 [6] 白名单登记 | — |

> **行为变更（唯一可见影响）**：进入 PlayableDemo 关卡时不再自动重绑 BlendSpace。需要时在编辑器执行 `cw.FixupBlendSpaces`，或在 `UCWProjectSettings` 打开 `bEnableEditorAssetFixupsOnStartup`（默认关闭）。

---

## 四、CausalWorldEditor 模块

### 4.1 模块边界

```
Source/CausalWorldEditor/
├─ CausalWorldEditor.Build.cs          Type: Editor；依赖 UnrealEd / AnimGraph / AnimGraphRuntime / BlueprintGraph
├─ Public/CausalWorldEditorModule.h    模块入口（注册/注销控制台命令）
├─ Private/CausalWorldEditorModule.cpp
├─ Public/CWEditorAnimationTools.h     UBlueprintFunctionLibrary（CallInEditor）
├─ Private/CWEditorAnimationTools.cpp  原 Runtime 编辑器逻辑逐行迁入（行为零变更）
├─ Public/CWEditorLog.h                独立日志分类 LogCWEditor（避免跨 DLL 引用未导出符号）
└─ Private/CWEditorLog.cpp
```

### 4.2 工具入口（三通道可用）

| 控制台命令 | 等价 Python | 说明 |
| :--- | :--- | :--- |
| `cw.FixupBlendSpaces` | `unreal.CWEditorAnimationTools.fixup_locomotion_blend_spaces()` | 重建 Sword / GreatSword / Crouch 三个 Locomotion BlendSpace 采样，并旁路 Mixamo ABP 的 FootIK ControlRig |
| `cw.UpgradeLayeredCrouchABP` | `...upgrade_layered_crouch_anim_b_ps()` | SK_Mannequin 插槽组 + ABP_Unarmed 分层蹲伏升级（幂等） |
| `cw.FixupAllAnimAssets` | `UCWEditorAnimationTools::RunAllAnimationFixups()`（C++） | 一次性跑完全部动画资产修复 |
| `cw.DiagnoseABP` | `...diagnose_anim_blueprint(path)` | 转储动画蓝图编译消息与 AnimGraph 全节点连线 |

命令名与迁移前保持一致，既有脚本与文档零改动。

### 4.3 为什么不用 LogCW

跨模块直接引用 Runtime 的 `LogCW` 会导致 `LNK2001: 无法解析的外部符号 LogCW`（该符号未 `dllexport`）。编辑器模块改用独立分类 `LogCWEditor`：既解决链接问题，也方便在编辑器 Output Log 中单独过滤/静音资产修复输出。日志前缀（`[LayeredCrouchUpgrade]` / `[Animation]`）保持不变。

---

## 五、架构门禁升级（7 门 + 棘轮）

### 5.1 门禁清单

| 门 | 名称 | 判据 | 当前实测 |
| :--- | :--- | :--- | :--- |
| [1] | 蓝图词表清零门 | Source 内不得出现内容包专名 | 0 |
| [2] | 玩家文案抽样门 | 玩家文案必须来自 JSON | 0 |
| [3] | 每帧热路径迭代器门 | 热路径文件 `TActorIterator` = 0 | 0 |
| [4] | 硬编码资产路径门 | Runtime `/Game/`·`/Engine/` 字面量 ≤ 基线 | 68（基线 68） |
| [5] | 同步资产加载门 | `ConstructorHelpers` / `LoadObject` / `StaticLoadObject` ≤ 基线 | 52（基线 52） |
| [6] | **Runtime 编辑器资产改造门（硬门）** | Runtime `#if WITH_EDITOR` 资产改造块 = 0 **且** `Build.cs` 不依赖编辑器图谱模块 | 0 / 0 ✅ |
| [7] | Canvas / HUD 立即模式绘制门 | `Canvas->Draw*` + `HUD->Draw*` ≤ 基线（Phase 3 归零） | 578（基线 578） |

### 5.2 棘轮（ratchet）语义

- 基线存于 `Scripts/audit/architecture_baseline.json`，**只允许下降**；
- 当前值 > 基线 → 立即 FAIL（新增债务当场拦截）；
- 当前值 < 基线 → PASS 并提示可收紧；维护者用 `--update-baseline` 主动下调；
- 基线缺失 → 首次运行自动 bootstrap 写入，不判失败（保证新克隆仓库不会红）。

### 5.3 用法

```bash
python Scripts/audit_scene_assets.py                 # 审查（不因命中而失败）
python Scripts/audit_scene_assets.py --strict        # CI / 阶段门禁：任一失败 RC=1
python Scripts/audit_scene_assets.py --update-baseline  # 债务下降后收紧基线
```

---

## 六、验收证据

### 6.1 编译

| 项 | 结果 |
| :--- | :--- |
| `Build.bat CausalWorldEditor Win64 Development` | `Result: Succeeded`（`Target is up to date`） |
| 产出 | `Binaries/Win64/UnrealEditor-CausalWorld.dll`、`UnrealEditor-CausalWorldEditor.dll` |
| 编译错误 | 0；UHT 反射生成正常（`BlueprintType` 生效，Python 可见 `unreal.CWProjectSettings`） |

### 6.2 无头回归（`-game -nullrhi -unattended -nosplash -aiwbench`）

| 场景 | 结果 |
| :--- | :--- |
| `tes_features`（14 套） | `[PASS]`（Suite 1~14 全 PASS） |
| `step2_mirehaven` | `[PASS]` |
| `step3_cognitive` | `[PASS]` |
| `wp05_questweb` | `[PASS]` |
| `wp06_memory` | `[PASS]` |
| `wp07_htn` | `[PASS]` |
| `wp09_stress` | `[PASS]` |
| `wp10_i18n` | `[PASS]` |
| `wp08_strategy_ab` | 未跑（需 API Key，按既定口径豁免） |

全部场景日志中 `CWProjectSettings` 告警数 = **0**，说明软引用默认类均解析成功、无回退。

### 6.3 编辑器自检（`-run=pythonscript`，`Saved/phase0_selfcheck.py`）

```
UCWProjectSettings: REGISTERED (CWProjectSettings)
  default_pawn_class                     = /Game/Core/Blueprints/BP_CWCharacter.BP_CWCharacter_C
  default_hud_class                      = /Game/Core/Blueprints/BP_CWHUD.BP_CWHUD_C
  use_umgui                              = False
  use_enhanced_input                     = False
  enable_editor_asset_fixups_on_startup  = False
CWEditorAnimationTools visible: True
```

游戏侧（`-game -nullrhi -aiwbench -aiwscenario=tes_features`）日志实测：

```
LogCW: [CWGameModeBase] 默认类解析结果：Pawn=BP_CWCharacter_C HUD=BP_CWHUD_C（来源 Project Settings -> Game -> CausalWorld）
```

即**默认类已完全由 ini 软引用驱动，并且实际生效**（非静默回退到原生 C++ 类）。

### 6.4 静态门禁

| 命令 | 结果 |
| :--- | :--- |
| `python Scripts/audit_scene_assets.py --strict` | PASS，RC=0 |
| `python docs/C_工具脚本/validate_v4_schemas.py` | `[PASS]`，RC=0 |

---

## 七、环境备注：本机 UBT `Exited with error code 5`

本机 UBT 子进程（`cl.exe` / `link.exe` / `WriteMetadata`）存在**随机**进程级失败（`Exited with error code 5`），与代码本身无关，特征是该次 action 完全无编译输出。实测处置顺序（已验证可收敛到 `Target is up to date`）：

1. 重跑 `Build.bat`：多数情况下失败的 action 换成另一个，逐轮推进；
2. 若仍失败，从 UBT 日志提取失败 action 的 `*.obj.rsp`，在 `D:\UnrealEngine\UE_5.6\Engine\Source` 工作目录下手工执行：
   `cl.exe "@<rsp>"`（编译）/ `link.exe "@<dll.rsp>"`、`link.exe /LIB "@<lib.rsp>"`（链接）；
3. 若只剩 `WriteMetadata` 失败，手工执行：
   `dotnet.exe ...\UnrealBuildTool.dll -Mode=WriteMetadata -Input=<.../TargetMetadata.dat> -Version=2`；
4. 再跑一次 `Build.bat` 即报 `Target is up to date / Result: Succeeded`。

> 该缺陷不阻断 P0，但属于方案 §6.1 待根治项（建议在 Phase 4 排查杀软/文件锁导致的 CreateProcess 失败，并接入 CI）。

---

## 八、Phase 0 未做（明确划归后续阶段）

| 事项 | 归属 | 原因 |
| :--- | :--- | :--- |
| 74 处 `/Game/`·`/Engine/` 硬编码路径清零 | Phase 1 | 需先产出 `DT_InteractableVisuals` / `DT_ItemVisuals` / `DA_UIKitRegistry` 等 L2 资产 |
| `ConstructorHelpers` / `LoadObject` 清零 | Phase 1 | 同上（`UCWWeaponDataAsset` 之外的动画与外观资产需先数据化） |
| `bUseUnity = true` | Phase 4 | 需先确认全部 `.cpp` 满足 IWYU，否则会掩盖缺失 include |
| `Scripts/` 目录按 `bake/assets/audit/build` 重组 | Phase 4 | 需同步改写全部 `.bat` 引用，属独立风险批次 |
| UMG 化 / 动画 Linked Layer / Enhanced Input | Phase 3 / 2 / 4 | 依赖 P0 底座已就位（本阶段完成） |
