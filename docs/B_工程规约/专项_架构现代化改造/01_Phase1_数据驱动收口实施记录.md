# Phase 1 数据驱动收口实施记录（批次 A：角色动作集）

> **对应方案**：《CausalWorld 项目架构审计与工程化改造实施方案》§三 专项一 / §七 Phase 1（P1 数据）
> **实施日期**：2026-12-12（承接 Phase 0 提交 `08135b4`）
> **状态**：批次 A 完成；批次 B（道具/交互物/UIKit 视觉）、批次 C（数值/文案）待续。

---

## 一、本批次解决什么问题

方案 §2.2 指出"同步硬加载 27 + 42 处 / 无软引用治理"与"多处重复硬编码基础动画与武器资产"是最高优先级的视觉/资产层债务。具体表现为同一批动画资产在**三个类各自的构造函数**里被 `ConstructorHelpers` 重复硬编码：

| 资产 | `ACWCharacter` | `ACWNPCCharacter` | `UCWCombatComponent` |
| :--- | :---: | :---: | :---: |
| `MM_Dash` | ✅ | — | ✅ |
| `MM_Blocking_2` | ✅ | — | ✅ |
| `AM_ComboAttack` | — | ✅ | ✅ |
| `AM_ChargedAttack` | — | — | ✅ |
| `MM_HitReact_Front_Lgt_01` | — | ✅ | ✅ |
| `MM_HitReact_Front_Hvy_01` | — | — | ✅ |
| `MM_Death_Front_01` | — | ✅ | — |
| `DA_MannyCombat` | ✅ | ✅ | — |
| `ABP_Unarmed` | ✅ | ✅ | — |
| `ABP_Crouch` | ✅ | — | — |

任一资产改名或需要按角色差异化，都要改三处 C++ 并重编译；构造期同步加载还会拖慢 CDO 构建。

---

## 二、交付物

| # | 交付物 | 位置 |
| :--- | :--- | :--- |
| 1 | `UCWCharacterAnimSetDataAsset`（角色基础动作集，12 个软引用字段 + 1 个标量） | `Source/CausalWorld/Public|Private/Character/CWCharacterAnimSetDataAsset.h/.cpp` |
| 2 | 白盒几何统一入口（Cube/Cylinder/Plane/Sphere + 基材） | `UCWProjectSettings` 新增 `Data\|Whitebox` 分组与 `ECWWhiteboxShape` |
| 3 | 三类消费者改造（构造期零同步加载，BeginPlay 一次性注入） | `CWCharacter.cpp` / `CWNPCCharacter.cpp` / `CWCombatComponent.cpp` / `CWLocomotionComponent.cpp` |
| 4 | 数据资产 `DA_CW_MannequinAnimSet` | `Content/Characters/Data/`（ini 已登记） |
| 5 | 幂等生成脚本 | `Scripts/migrate_phase1_animsets.py` |

### 2.1 动作集字段

| 分组 | 字段 | 原硬编码位置 |
| :--- | :--- | :--- |
| Sequence | `DodgeAnim` / `BlockAnim` / `BlockPoseTime` | `CWCharacter.cpp`、`CWCombatComponent.cpp` |
| Sequence | `HitReactLight` / `HitReactHeavy` | `CWNPCCharacter.cpp`、`CWCombatComponent.cpp` |
| Sequence | `DeathAnim` | `CWNPCCharacter.cpp` |
| Sequence | `CrouchTransitionAnim` | `CWLocomotionComponent.cpp`（运行期 `LoadObject`） |
| Sequence | `PeacefulIdleAnim` | `CWNPCCharacter::GetPeacefulIdleAnimation()`（运行期 `LoadObject`） |
| Montage | `ComboMontage` / `ChargedMontage` | 三处构造函数 |
| AnimBP | `UnarmedAnimBPClass` / `CrouchAnimBPClass` | `CWCharacter.cpp`、`CWNPCCharacter.cpp`、`CWLocomotionComponent.cpp` |
| 武器 | `DefaultMoveset` | `CWCharacter.cpp`、`CWNPCCharacter.cpp` |

### 2.2 注入语义（关键设计）

- **只填空，不覆盖**：`ApplyAnimSetDefaults()` 仅在目标槽位为空时赋值，蓝图对单个角色的显式指派永远优先——避免"数据资产反向吃掉美术在 BP 里的差异化配置"。
- **注入时机**：`ACWCharacter::BeginPlay` / `ACWNPCCharacter::BeginPlay` → `ApplyProjectAnimSet()`；构造期只创建组件、不加载任何资产。
- **解析链**：`Actor 蓝图值 → UCWProjectSettings::CharacterAnimSet → 空`；末级为空时只告警一次，行为回落到改造前的蓝图内配置，不崩不空转。
- **白盒几何**：`AvatarMesh` / `MeleeWeaponMesh` 的 Cylinder 网格改由 `ResolveWhiteboxMesh(ECWWhiteboxShape::Cylinder)` 注入，`/Engine/BasicShapes/*` 不再出现在 C++ 中。
- **招式表结构**：`UCWCombatComponent` 构造函数仍建好三段轻击/重击/处决的**数值与段名骨架**（保证不依赖资产即可被判分/回归测试），蒙太奇指针由动作集补齐。

---

## 三、门禁与回归证据

### 3.1 棘轮基线收紧

| 门 | 改造前 | 本批次后 | 说明 |
| :--- | :--- | :--- | :--- |
| [4] 硬编码资产路径 | 68 | **48**（−20） | 玩家/NPC/战斗/移动四个文件的动画与白盒几何路径清零 |
| [5] 同步资产加载 | 52 | **33**（−19） | 18 处 `ConstructorHelpers` + 1 处运行期 `LoadObject` 移除 |
| [6] Runtime 编辑器资产改造 | 0 | 0 | 保持 |
| [7] 立即模式绘制 | 578 | 578 | 属 Phase 3 |

### 3.2 无头回归

| 场景 | 结果 |
| :--- | :--- |
| `tes_features`（14 套） | PASS |
| `step2_mirehaven` / `step3_cognitive` | PASS / PASS |
| `wp05` / `wp06` / `wp07` / `wp09` / `wp10` | PASS（wp08 需 API Key，按口径跳过） |

### 3.3 运行期实测日志

```
[CWGameModeBase] 默认类解析结果：Pawn=BP_CWCharacter_C HUD=BP_CWHUD_C（来源 Project Settings -> Game -> CausalWorld）
[CombatComponent] 动作集已应用：闪避=MM_Dash 格挡=MM_Blocking_2 连招蒙太奇=AM_ComboAttack 重击蒙太奇=AM_ChargedAttack
```

即：ini → 动作集 DA → 组件槽位 的整条软引用链在无头模式下实测生效，且 12 个 NPC 与玩家共用同一份动作集。

### 3.4 视觉验证说明

本批次只改"资产解析时机"，不改任何资产本体与绘制代码，理论上零视觉差异。**但本机无头环境无法出图**（`-nullrhi` 无 RHI 不产帧；`-RenderOffscreen` 在本机崩溃），因此 8/11 机位截图需在交互式环境执行
`Run_BlackRiver_Probe.bat` 复核，这一点与既往会话口径一致。

---

## 四、踩坑记录（供后续批次复用）

1. **Python 不能直接写软引用属性**：`set_editor_property("dodge_anim", unreal.SoftObjectPath(...))` 会抛
   `NativizeProperty: Cannot nativize 'SoftObjectPath' as 'SoftObjectProperty'`。
   正确做法：`unreal.load_asset(path)` / `unreal.load_class(None, path)` 取硬引用再赋值，引擎自动回写为软引用路径。
2. **`DataAssetFactory` 创建自定义 DA**：需先 `factory.set_editor_property("data_asset_class", unreal.CWCharacterAnimSetDataAsset)`，
   否则会创建成基类 `DataAsset` 而无法保存正确类型。
3. **每 NPC 一条日志过噪**：动作集应用日志已降为 `Verbose`，避免 12 NPC × 每局刷屏。

---

## 五、批次 B / C 待办（方案 §3.3 剩余项）

| 批次 | 范围 | 关键交付物 | 预估门禁收益 |
| :--- | :--- | :--- | :--- |
| B | 道具与交互物视觉、UIKit 注册表 | `UCWItemVisualDataAsset` / `UCWInteractableVisualDataAsset` / `UCWUIKitRegistryDataAsset` + `DT_*` 与迁移脚本；`CWItemActor::ApplyStyle`、`CWInteractableVisualLibrary::ApplyVisualStyling`、`CWUIKitMap.h`、`CWUIKitSubsystem` 路径模板 | 路径门 48 → ~30；并清掉"伪零硬编码"语义映射 |
| C | 战斗/移动数值、NPC 视觉档案、文案 StringTable | `UCWCombatTuningDataAsset` / `UCWLocomotionConfigDataAsset` / `UCWNPCVisualProfileDataAsset` + `ST_CausalWorld_UI` | 路径门 → 0；数值可在编辑器调 |
| D | 动画 Phase 2 前置 | `UCWGestureLibraryDataAsset` + `UCWGestureComponent`（替换 `PlayGesture` 14 路分支）、`ALI_CWLocomotion` + 4 个 Linked Layer | 手势路径清零，蒙太奇 Hack 退场 |
