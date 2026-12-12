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

---

## 六、批次 B1：UI 素材语义注册表（2026-12-12，已验收）

### 6.1 解决什么问题

`CWUIKitMap.h`（185 行）是典型的"伪零硬编码"：内容包核心词表虽已 `HARDCODE_ZERO_OK`，但 UI 映射层仍按
**派系 ID / 单字徽章 / 中文标题子串 / 中文区域名子串** 硬编码 asset id。新增任意内容包（新派系、新区域、新文书）
都必须改这个头文件并重编译。同时 `UCWUIKitSubsystem::MakePackagePath` 里写死了素材包根路径。

### 6.2 交付物

| # | 交付物 | 位置 |
| :--- | :--- | :--- |
| 1 | `FCWUIKitAliasRow`（Domain / Key / AssetId / Priority） | `Public/UI/CWUIKitRegistryDataAsset.h` |
| 2 | `UCWUIKitRegistryDataAsset`（AliasTable + AssetTable 槽位，精确/关键词两种解析） | 同上 + `Private/UI/CWUIKitRegistryDataAsset.cpp` |
| 3 | `CWUIKitMap` 全量改为注册表查询（16 个函数签名不变，8 个 Overlay 零改动） | `Public/UI/CWUIKitMap.h` + 新增 `Private/UI/CWUIKitMap.cpp` |
| 4 | 素材包根路径配置化 `UIKitRootPackagePath`（默认在 ini） | `UCWProjectSettings` |
| 5 | 别名表真源与迁移脚本 | `Scripts/data/uikit_aliases.csv`（63 行）+ `Scripts/migrate_uikit_registry.py` |
| 6 | 语义等价性验收探针与脚本 | `CausalWorldEditor/CWUIKitProbeLibrary` + `Scripts/verify_uikit_registry.py` |

### 6.3 设计要点

- **语义域**：`Faction` / `FactionBadgeChar` / `Emotion` / `ParchmentItem` / `ParchmentTitle` / `ParchmentNotice` / `Landmark` / `Attribute` / `Skill` / `Vital`。
- **关键词匹配有优先级**：`ParchmentTitle`、`Landmark` 域按 `Priority` 升序做子串命中，**完全复刻**旧 `if/else` 链的判定顺序（如"哨卡"先于"LordCheckpoint"、"药"先于"码头"），这是等价性验收能 0 差异的关键。
- **命名约定保留**：`Portrait_<NPCID>`、`UI_Quest_<QuestID>`、`ItemId 即 IconId`、`POIID 即 IconId` 这类**纯公式**仍走代码；凡公式生成前先查表，允许美术用一行数据覆盖特例。
- **无损降级**：注册表缺失 / 表为空 / 未命中 → 返回改造前的同一兜底常量（`UI_Fac_Neutral`、`Doc_BoardDecree`、`UI_Save_SouthFerry`、`UI_Emo_Calm`）。

### 6.4 验收证据（无需截图）

`Scripts/verify_uikit_registry.py` 在无头编辑器中把**改造前的硬编码逻辑**复刻为期望值，
逐条与运行时探针（ini → `DA_UIKitRegistry` → `DT_UIKitAliases` → C++ 查询）比对：

```
IsUIKitRegistryReady = True
AliasRowCount        = 63
检查用例数 = 68           （含全部键、默认分支与未知输入）
不一致数   = 0
结论 = PASS
```

| 门 | 批次 A 后 | 批次 B1 后 |
| :--- | :--- | :--- |
| [4] 硬编码资产路径 | 48 | **47** |
| [5] 同步资产加载 | 33 | 33 |
| 无头回归 | 8 套 PASS | 8 套 PASS（tes_features/step2/step3/wp05/wp06/wp07/wp09/wp10） |

> 门禁只降 1 是因为 `CWUIKitMap.h` 里的 asset id 本来就不是包路径字面量（这正是"伪零硬编码"的含义：**审计脚本量不出来，但架构上是债**）。本批次真正的收益是"新增内容包零 C++ 改动"，由 63 行数据表承载。

### 6.5 后续（批次 B2）

`UCWItemVisualDataAsset` / `UCWInteractableVisualDataAsset`（对应 `CWItemActor::ApplyStyle` 与
`CWInteractableVisualLibrary::ApplyVisualStyling` 的 13 处硬编码几何/颜色）——这一批会动**实体外观**，
必须配合 `Run_BlackRiver_Probe.bat` 的 8 机位截图做视觉核验（本机无头无法出图）。

---

## 七、批次 B2：交互物 / 道具外观数据化（2026-12-12，已验收）

### 7.1 解决什么问题

`CWInteractableVisualLibrary::ApplyVisualStyling`（7 路 `switch` / 49 个部件）与
`ACWItemActor::ApplyStyle`（按 `ItemIdStr.Contains("Candlestick"/"Dagger"/...)` 硬分支 / 5 类档案 20 个部件）
把网格、位移、旋转、缩放、颜色、粗糙度、金属度全部写死在 C++ 里。替换任意一个宝箱外观都要改代码重编译。

### 7.2 交付物

| # | 交付物 | 位置 |
| :--- | :--- | :--- |
| 1 | `FCWVisualPartSpec`（部件规格：槽位 / 白盒几何 / 正式网格覆盖 / 可见性 / 位移旋转缩放 / 颜色 / 粗糙度金属度） | `Public/Core/CWVisualStylingTypes.h` |
| 2 | `FCWInteractableVisualRow` / `FCWItemVisualRow`（含 `MatchKeywords` 与 `Priority`） | 同上 |
| 3 | `UCWInteractableVisualDataAsset` / `UCWItemVisualDataAsset` | `Public|Private/Interaction|Inventory/…` |
| 4 | 多部件应用逻辑（槽位 → 组件，逐项按数据行是否声明来决定是否写入） | `CWInteractableVisualLibrary.cpp` / `CWItemActor.cpp` |
| 5 | 材质基材统一走 `UCWProjectSettings::WhiteboxBaseMaterial` | 两处 `Create*Material` |
| 6 | 真源抽取器 + 表生成器 + 三段验收脚本 + 编辑器探针 | `Scripts/extract_visual_specs.py` / `migrate_visual_tables.py` / `verify_visual_tables.py` / `CWVisualProbeLibrary` |

### 7.3 关键设计

- **机械抽取而非手抄**：`extract_visual_specs.py` 解析改造前的 C++（支持 `--git <rev>` 从历史提交抽取），
  产出 `Scripts/data/visual_specs.json`（7 类 × 49 部件 + 5 档案 × 20 部件）。数值来自代码本身，杜绝手抄漂移。
- **三态写入语义**：每个部件独立声明「是否写网格 / 是否写可见性 / 是否写位移 / 是否写旋转 / 是否写缩放 / 是否写材质」，
  严格对应旧代码"该部件是否真的调用过这个 Set 函数"。**这不是过度设计**——见 §7.5 的事故。
- **未登记类型 = 不施加外观**：等价于旧 `switch` 的 `default: break;`（如 `ECWInteractableType::Generic`）；
  只有"整张表都取不到"时才降级为通用占位体并告警一次。
- **关键词档案**：道具侧 `MatchKeywords + Priority` 复刻旧 `if/else if` 链；`Default` 行无关键词，作为兜底最后判定。

### 7.4 验收证据（无截图）

| 校验 | 内容 | 结果 |
| :--- | :--- | :--- |
| A 真源一致性 | `git show 7d80201` 重新抽取 vs 仓库 JSON | **PASS**（逐字节一致） |
| B 落盘一致性 | 走 `ini → DA → DT → 探针` 读回 69 个部件，比对槽位/几何/位移/旋转/缩放/颜色/粗糙度/金属度 | **69 部件，0 不一致** |
| B3 关键词解析 | `Item_RustyDagger→Dagger`、`Item_CaravanLedger→Permit`、`Item_MysteryPebble→Default` 等 6 例 | 全对 |
| C 注册表就绪 | `DA_InteractableVisuals` 7 行、`DA_ItemVisuals` 5 行，均为 ready | PASS |
| 无头回归 | 8 套（tes_features/step2/step3/wp05/wp06/wp07/wp09/wp10） | 全 PASS，`[VisualStyling]` 兜底告警 **0** |

| 门 | B1 后 | B2 后 |
| :--- | :--- | :--- |
| [4] 硬编码资产路径 | 47 | **38** |
| [5] 同步资产加载 | 33 | **24** |

### 7.5 事故与教训（重要）

首轮改完后 `tes_features` 的 **Suite 6 稳定 FAIL**（"400cm forward trace failed to acquire item"）。
根因：我把"位移/旋转/缩放"合并成一个 `bApplyTransform` 开关，于是给道具 `Body`（同时是 **RootComponent**）
也调用了 `SetRelativeLocation(0,0,0)` —— 对根组件而言这等于把 Actor **传送到世界原点**，
测试道具从 Z=1000 掉到 Z=0，射线自然打空。

修法：拆成 `bApplyLocation` / `bApplyRotation` / `bApplyScale` 三个独立开关，只在该部件原代码确实调用过对应
`Set` 函数时才写入。教训：**外观等价性必须精确到"是否调用了这个函数"，而不是"最终值看起来一样"**；
根组件上的相对变换等价于 Actor 变换，是白盒装配里最容易踩的隐式语义。

---

## 八、批次 C1：NPC 视觉档案 / 手势库 / 场景装配收口（2026-12-12，路径门归零）

### 8.1 交付物

| # | 交付物 | 位置 |
| :--- | :--- | :--- |
| 1 | `FCWNPCVisualProfileRow` + `UCWNPCVisualProfileDataAsset`（按 `VisualArchetype` 取骨骼网格） | `Public|Private/Character/CWNPCVisualProfileDataAsset.*` |
| 2 | `FCWGestureRow` + `UCWGestureLibraryDataAsset`（关键词 + Priority 复刻 14 路 if/else，含 `GestureTag` 供 Phase 2） | `Public|Private/Character/CWGestureLibraryDataAsset.*` |
| 3 | `ApplyProjectVisualProfile()`：NPC 骨骼网格由档案注入，白盒圆柱/材质走 `Data|Whitebox` | `CWNPCCharacter.cpp` |
| 4 | `PlayGesture` 改为手势库查询；`CWInteractableActor` 勘验鞠躬改查 `Anim.Gesture.Bow` | 同上 / `CWInteractableActor.cpp` |
| 5 | 场景装配与表现类收口：`DefaultNPCClass` / `SecondaryWeaponAsset` / `HitCameraShakeClass` / `MinimalSandboxDefinition` | `UCWProjectSettings` + ini |
| 6 | 生成脚本与验收探针 | `Scripts/migrate_character_tables.py` / `CWCharacterProbeLibrary` / `verify_character_tables.py` |

### 8.2 验收证据

**手势等价性**（对照改造前 if/else 链复刻，覆盖全部关键词 + 大小写混排 + 未知输入）：

```
IsGestureLibraryReady = True    GetGestureRowCount = 14
手势用例 = 38，不一致 = 0
HumanoidManny / Default / UnknownArchetype -> SKM_Manny_Simple（与改造前一致）
结论 = PASS
```

**竞技场实机装配**（`-game /Game/Maps/L_CombatArena -nullrhi`）：

```
[CombatArena] 角斗场类魂高阶战斗对手就绪: BP_CWNPCCharacter_C_0
[StartupProbe] 玩家控制器=已创建 受控 Pawn=BP_CWCharacter_C_0
[StartupProbe] 战斗组件=有效 武器=DA_MannyCombat 轻击招式=3 段 重击蒙太奇=AM_ChargedAttack
```

**配置槽位实测**（`unreal.get_default_object(unreal.CWProjectSettings)`）：`default_npc_class` / `secondary_weapon_asset` / `hit_camera_shake_class` / `gesture_library` / `npc_visual_profile` / `character_anim_set` / `interactable_visual_registry` / `item_visual_registry` / `ui_kit_registry` 全部解析成功。

### 8.3 门禁：硬编码资产路径归零

| 门 | B2 后 | C1 后 | 说明 |
| :--- | :--- | :--- | :--- |
| [4] 硬编码资产路径 | 38 | **0** ✅ | 方案 §9.1 目标达成 |
| [5] 同步资产加载 | 24 | **2** | 剩余 2 处均为**数据驱动动态路径**：`SceneSetupSubsystem` 读 `SceneDefinition->FloorMaterialPath`、`UIKitSubsystem` 按素材 ID 计算包路径懒加载纹理，非硬编码 |
| [6] Runtime 编辑器资产改造 | 0 | 0 | 保持 |
| [7] 立即模式绘制 | 578 | 578 | Phase 3 目标 |

### 8.4 收口说明

- **白盒几何统一入口**：`Data|Whitebox`（Cube/Cylinder/Plane/Sphere + 基材）现在是全仓唯一来源，`CWItemActor` / `CWInteractableActor` / `CWNPCCharacter` / `CWTownSceneBuilder` / `CWSceneSetupSubsystem` 全部经 `ResolveWhiteboxMesh()` 取值。
- **场景定义仍走 JSON**：`Content/SceneDefs/` 下只有 `MinimalSandbox.json`（无 DA），故 `MinimalSandboxDefinition` 槽位保持留空、由 `LoadFromJsonFile` 回退——这是既有双通道设计，未改动。
- **未做（明确划归后续）**：`ST_CausalWorld_UI` 文案 StringTable（1412 处 `TEXT()`，需按 HUD/系统提示/错误文案分批迁移）；`UCWCombatTuningDataAsset` 数值化需先把"蓝图覆盖优先级"定死，否则会静默改写 NPC 数值手感，留待 Phase 4 与 Enhanced Input 一并处理。

---

## 九、批次 D 待办（Phase 2 动画前置）

| 项 | 关键交付物 | 说明 |
| :--- | :--- | :--- |
| D1 | `UCWGestureComponent` + 按 `GestureTag` 精确播放 | `DT_Gestures` 已备 `GestureTag` 列，替换关键词兼容层 |
| D2 | `ALI_CWLocomotion` + 4 个 Linked Layer，`LinkAnimClassLayers` 取代 `SetAnimInstanceClass` | 保留状态机上下文与 Inertialization |
| D3 | 移除 `UpdateWeaponIdleAnimation` 动态蒙太奇循环 Hack | 改由状态机 `bIsInCombatStance` 分支驱动 |
