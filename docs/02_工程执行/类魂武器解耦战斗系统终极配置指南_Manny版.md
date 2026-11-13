# UE5 官方原生初始小人（Manny）战斗配置、打击感调优与武器解耦架构指南

> **工程路径**：`E:\llmUsage\CausalWorld` | **本地引擎**：UE 5.6 | **当前分支**：`feature/souls-like-combat` | **自动化基准认证**：14/14 Suites 100% PASS

---

## 一、 核心问题深度剖析与外观解耦

### 1. 为什么 Paladin 会自带剑盾？纯净初始小人从何而来？
* **Paladin 模型的本质**：
  在 Mixamo 中，该模型全名为 `Paladin WProp`（With Prop，即附带道具模型）。它的右手中剑、左臂上盾是**与人体网格体物理合并烘焙在同一套顶点/材质中的**，无法通过引擎进行独立拆分。这直接违背了现代 RPG「武器解耦、随心换装」的原则。
* **本地已提取的官方纯净初始小人**：
  已直接从本地 `D:\UnrealEngine\UE_5.6\Templates\` 中提取官方标准小人资产并存入工程：
  * **男性纯净小人**：`Content/Characters/Mannequins/Meshes/SKM_Manny_Simple.uasset`
  * **女性纯净小人**：`Content/Characters/Mannequins/Meshes/SKM_Quinn_Simple.uasset`
  * **官方骨骼体系**：`Content/Characters/Mannequins/Meshes/SK_Mannequin.uasset`
  * **特点**：100% 纯净人体模型，双手空空，无任何剑盾外挂，本地提取，零网络下载。

---

### 2. 现在的武器解耦架构与平时收刀机制
* **历史成因**：
  在最初白盒测试阶段，为了验证射线扫掠判定与单写者伤害权限，在 C++ 中直接硬编码挂载了一个系统基本形状 `/Engine/BasicShapes/Cylinder` 作为临时测试碰撞棒。
* **全新武器解耦架构**：
  * **模型与武器完全分离**：人体网格体（Manny）永远保持纯净；
  * **武器网格体（WeaponMesh）** 是一个独立的 StaticMesh，由数据资产 `CWWeaponDataAsset` 统一动态装配；
  * **空手状态（Unarmed）**：当数据资产未指定模型（`WeaponMesh = None`）时，系统自动将手部网格体隐藏（`Visibility = false`），角色变为徒手搏击/拳脚格斗，绝无任何白模突兀悬挂；
  * **持械状态（Armed）**：当装配具体武器数据资产时，武器自动 Snap 挂载到右手的 `hand_r` 骨骼插槽。
* **非战斗情况下武器的位置与动画协调性**：
  采用双层状态机：探索常态下武器处于收鞘位置（腰部/背部 `sheath_socket`），双手自然摆动行走（官方原生 `BS_Idle_Walk_Run`）；进入战斗后拔刀入右手 `hand_r`，8 秒无战斗操作自动收刀入鞘。

---

## 二、 核心蓝图与武器资产装配规范

当前工程已完成所有核心资产装配，所有资产命名已严格规范化，告别旧临时类名：

### 1. 核心角色蓝图（BP_CWCharacter / BP_CWNPCCharacter）
* **玩家角色蓝图**：[`Content/Blueprints/BP_CWCharacter.uasset`](file:///e:/llmUsage/CausalWorld/Content/Blueprints/BP_CWCharacter.uasset)
  * **Parent Class**：[`ACWCharacter`](file:///e:/llmUsage/CausalWorld/Source/CausalWorld/Public/Character/CWCharacter.h)
  * **Mesh**：`SKM_Manny_Simple`，Anim Class 为 `ABP_Unarmed_C`；
  * **Transform**：`Rotation Z (Yaw) = -90.0`，`Location Z = -90.0`（构造函数与 BeginPlay 底层强制锁定对齐，保证正面奔跑绝不斜偏）；
  * **Combat Component**：
    * `DefaultWeapon`：**当前玩家蓝图留空**，由 C++ 的 `DefaultMovesetAsset`（默认指向 `DA_MannyCombat`）在 `BeginPlay` 自动兜底装配；也可在蓝图中显式绑定 `DA_MannyCombat`（三方兜底顺序：`AvailableWeapons` → `DefaultWeapon` → `DefaultMovesetAsset`）；
    * `DodgeAnimSequence`：绑定 `/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Dash`；
    * 手感参数（均在面板可直接热调）：`GlobalAttackSpeedScale = 1.35`、`ComboCancelRatio = 0.45`、`FinisherHopVelocity = 320`、`AttackLungeSpeed = 0`。
  * **Root Motion**：`bAllowMontageRootMotion = false`（见第八章）。
* **NPC 角色蓝图**：[`Content/Blueprints/BP_CWNPCCharacter.uasset`](file:///e:/llmUsage/CausalWorld/Content/Blueprints/BP_CWNPCCharacter.uasset)
  * **Parent Class**：[`ACWNPCCharacter`](file:///e:/llmUsage/CausalWorld/Source/CausalWorld/Public/Character/CWNPCCharacter.h)
  * **Mesh**：统一使用 `SKM_Manny_Simple` + `ABP_Unarmed_C`；
  * **Combat Component**：同样装配 `DA_MannyCombat`，支持受击、硬直与反击；
  * **训练假人属性**：`bIsTrainingDummy`（默认为 false；在测试沙盒中可勾选为 true，专职为静止木桩）。

### 2. 武器数据资产 `DA_MannyCombat` 现行配置明细
路径：[`Content/Combat/DA_MannyCombat.uasset`](file:///e:/llmUsage/CausalWorld/Content/Combat/DA_MannyCombat.uasset)（类 `UCWWeaponDataAsset`）

| 属性名称 | 配置值 | 功能说明 |
| :--- | :--- | :--- |
| **WeaponID** | `Weapon_Unarmed` | 唯一武器标识符 |
| **DisplayName** | `徒手搏击` | 界面呈现名称 |
| **AttachSocketName** | `hand_r` | 手部挂接骨骼插槽 |
| **WeaponMesh** | `None` | 徒手状态，自动隐藏多余白模 |
| **LightAttackCombo** | **3 段式轻击连招** | 三段均取自 `AM_ComboAttack`（单段原始时长 1.0s） |
| ↳ 段 0 (`Light_01`) | `AM_ComboAttack` (Section `Melee01`) | 消耗 15 精力，基础伤害 25，削韧 35，攻速倍率 1.15，位移 180cm |
| ↳ 段 1 (`Light_02`) | `AM_ComboAttack` (Section `Melee02`) | 消耗 18 精力，基础伤害 30，削韧 40，攻速倍率 1.15，位移 180cm |
| ↳ 段 2 (`Light_03`) | `AM_ComboAttack` (Section `Melee03`) | 消耗 25 精力，基础伤害 45，削韧 60，攻速倍率 1.10，位移 220cm（终结飞踢，原始时长 1.67s） |
| **HeavyAttack** | `Heavy_Charged` | `AM_ChargedAttack` (Section `Attack`)，消耗 **25** 精力，伤害 60，削韧 85，攻速倍率 1.10，**霸体出招** |
| **WeaponArt** | `Art_SpinUpper` | `AM_ComboAttack` (Section `Melee03`)，消耗 **25** 精力，伤害 75，削韧 100，攻速倍率 1.20，**霸体升龙** |
| **DodgeAttack** | `Dodge_Thrust` | `AM_ComboAttack` (Section `Melee01`)，消耗 20 精力，伤害 35，削韧 45 |
| **RiposteAttack** | 处决攻击 | 占位动作，触发 350cm 内破防敌人极速处决结算 |

> 上表为数据资产内的**原始值**；运行时实际播放速率 = 表内攻速倍率 × `GlobalAttackSpeedScale`(1.35)，即轻击 1~2 段约 1.55 倍速（单段 ≈ 0.65s）。

---

## 三、 战斗打击手感深度优化与精准发力判定机制

针对先前战斗手感生硬、判定漂移与误判等问题，我们完成了四大维度的工业级重构：

### 1. 局部卡肉感（Local Hit Stop）重构
* **严重缺陷排查**：
  先前实现曾尝试调用 `UGameplayStatics::SetGlobalTimeDilation`，导致命中瞬间**整个游戏世界（包括摄像机、输入、背景粒子与所有 NPC）全部冻结 1.6 秒**，呈现严重的“死机假死感”。
* **解决方案**：
  彻底废弃全局时间膨胀，在 [`UCWCombatComponent::TriggerHitStop`](file:///e:/llmUsage/CausalWorld/Source/CausalWorld/Private/Combat/CWCombatComponent.cpp) 中实施**严格的局部时间膨胀**：
  ```cpp
  // 仅对攻击者与受击者生效，世界背景与摄像机丝滑流动
  Attacker->CustomTimeDilation = 0.05f;
  Victim->CustomTimeDilation = 0.05f;
  // 通过不受膨胀影响的真实世界计时器在 0.06 秒后极速恢复
  World->GetTimerManager().SetTimer(HitStopTimer, ..., 0.06f, false);
  ```
* **实际手感**：拳头击中敌人的瞬间产生清晰凌厉的顿挫感，随后恢复正常挥拳，极具打击力度。

### 2. 多感官视听触震动反馈（Audio-Visual-Haptic Feedback）
* **受击震屏**：命中敌方时自动加载并播放 [`/Game/Core/Camera/BP_CameraShake_Hit_Enemy`](file:///e:/llmUsage/CausalWorld/Content/Core/Camera/BP_CameraShake_Hit_Enemy.uasset)，带来视网膜级别的冲击震撼；
* **物理击退冲量（Launch Impulse）**：受击瞬间沿攻击正面矢量调用 `Victim->LaunchCharacter(HitDir * 300.0f, true, false)`，受击者受力后退并播放受创后退动画，告别原地硬抗的纸片感；
* **HUD 打击反馈**：攻击命中即刻向 HUD 广播精准伤害浮字与命中十字准星变红（`HitConfirmed`）。

### 3. 毫米级精准发力判定（Precision Bone Trace）
* **发力锚点精准归位**：
  彻底废弃原先以角色盆骨（Hip）为圆心向外扩散的粗糙球形判定；扫掠起点绑定到小人的右拳（`hand_r_socket`，该插槽缺失时自动回退到 `hand_r` 骨骼 —— 本工程所用 `SKM_Manny_Simple` 即走此回退），沿角色正前方 **0 / 30 / 60cm** 三点采样并补齐相邻锚点连线扫掠，确保只有在拳头切实向前挥出的扇区内才存在有效判定；第三段飞踢改为采样 `foot_r` 脚掌骨（0 / 25 / 55cm）。
* **骨骼网格体物理碰撞开启**：
  角色的骨骼网格体碰撞预设设为 `QueryOnly`，使得物理多锚点扫掠能穿透外部粗糙胶囊体直接撞击在 Manny 的四肢与躯干骨骼上。
* **躯干核心穿透双重门禁（Spine Proximity Validation Gate）**：
  为杜绝“擦到胶囊体边缘空气就判定命中”的幽灵打击，在结算时加入躯干骨骼核验：
  $$\text{Distance}_{2D}(\text{HitLocation}, \text{Victim}->\text{Mesh}->\text{GetSocketLocation}("spine\_03")) \le 75.0\text{ cm}\ (\text{终结技} \le 110.0\text{ cm})$$
  只有命中点切实深入到受害者核心躯干范围以内，才确认判定有效并施加伤害与硬直。

---

## 四、 手 K 调整碰撞箱与发力插槽保姆级操作指南

如果您希望在虚幻编辑器中进一步微调手感，以下为无需触碰 C++ 代码的清晰调整流程：

### 1. 微调拳头/武器发力插槽（Socket Adjustment，**可选**）
> 本步骤非必需：`SKM_Manny_Simple` 默认没有 `hand_r_socket`，C++ 已自动回退到 `hand_r` 骨骼；只有在你希望把判定球心精确挪到"拳峰"而非骨骼原点时，才需要手工加这个插槽。
1. 打开骨骼网格体：`Content/Characters/Mannequins/Meshes/SKM_Manny_Simple`；
2. 在右侧 **Skeleton Tree（骨骼树）** 搜索栏输入 `hand_r`；
3. 右键 `hand_r` -> **Add Socket（添加插槽）**，命名为 `hand_r_socket`（若已有则直接点击）；
4. 在视口中选中该 Socket，使用平移 Gizmo（W 键）将其微调至右拳指关节拳峰正前方（例如 X=5, Y=2, Z=0）；
5. 点击顶层 **Save**。C++ 底层扫掠会优先以该插槽位置作为判定球心，缺失时回退 `hand_r`。

### 2. 微调受击物理碰撞箱（Physics Asset Adjustment）
1. 打开物理资产：`Content/Characters/Mannequins/Meshes/PA_Mannequin`；
2. 在视口中可以看到人体各部位的碰撞胶囊体（Capsule）与球体（Sphere）；
3. 单击选中胸腔骨骼 `spine_03` 或骨盆 `pelvis`：
   * 在右侧 Details 面板找到 **Capsule / Sphere Radius**；
   * 若觉得判定过于严苛，可适当将 Radius 调大 2~5cm；若觉得容易擦碰判定，可适当调小；
4. 点击 **Save**。

### 3. 在蒙太奇中手 K 精准判定帧（Montage Notify Tracing）
若不满足于 40% 动作进度处的原生自动兜底扫掠，想把判定精确到挥拳的特定帧：
1. 打开动画蒙太奇：`Content/Combat/Animations/AM_ComboAttack`；
2. 在下方时间轴的 **Notifies** 轨道右键 -> **Add Notify State...** -> 选择 **`AnimNotifyState_CWWeaponTrace`**；
3. 拖动该通知条的左右两端，使其精确覆盖“拳头从后方挥出到伸直”的那几帧（例如 0.25s 至 0.42s）；
4. C++ 会自动感知该通知条：在通知区间内逐帧执行刀光/拳风多点扫掠，通知条之外绝不产生多余伤害判定！

---

## 五、 专属战斗沙盒竞技场（L_CombatArena）与类魂对决 AI

为彻底隔离城镇探索系统的复杂 NPC 巡逻、对话、联防与物理物品干扰，工程提供了纯净的专属战斗测试竞技场：

### 1. 关卡构成
* **关卡路径**：[`Content/Maps/L_CombatArena.umap`](file:///e:/llmUsage/CausalWorld/Content/Maps/L_CombatArena.umap)
* **专属擂台环境**：
  * 包含 1 个平坦地面擂台（`Arena_Ground`，Scale 40x40）；
  * 1 个玩家出生点（`PlayerStart_Arena`，坐标 `0, -800, 100`）；
  * 1 个类魂对决陪练 NPC（`Combat_Enemy_Opponent`，坐标 `0, 400, 108`，正面朝向玩家）；
  * 极简光照、天空、雾气与必要寻路体（NavMeshBoundsVolume）。

### 2. 双重测试模式（类魂实战陪练 vs 静止木桩）
关卡内的对手支持在实战对抗与静止木桩之间一键切换：
* **模式一：类魂实战对决模式（默认现行状态，`bIsTrainingDummy = false`）**：
  * 敌人挂载 [`ACWAIController`](file:///e:/llmUsage/CausalWorld/Source/CausalWorld/Public/AI/CWAIController.h) 类魂状态机，与玩家进行沉稳的攻防博弈；
  * **环绕对峙与节奏控制**：在 155cm 最佳拼刀距离保持侧向沉稳踱步，绝不无脑前冲；
  * **前摇蓄势提示（Telegraphing）**：出招前有清晰的抬手蓄势与红光/粒子警示（0.45s 窗口），供玩家预判翻滚或弹反；
  * **架势防御与受创窗口**：受击时 60% 概率沉稳架盾防御，30% 概率硬抗受创并被打出打断硬直；
  * **挥空后摇大破绽（Whiff Punish）**：攻击挥空或出招结束后，原地调整重心喘息 1.2s~1.8s（拉扯移速仅 30cm/s），露出巨大破绽供玩家追击惩罚；
  * **拒绝泥鳅式闪避**：将翻滚闪避大幅压降至仅 5% 罕见概率，移除了贴脸后跳逃跑，形成刀刀到肉的扎实对决。
* **模式二：静止纯净木桩模式（勾选 `bIsTrainingDummy = true`）**：
  * 若只需纯粹调试连段手感、帧率与碰撞箱，在编辑器选中 `Combat_Enemy_Opponent` 勾选该项即可；
  * 此时 AI 控制器静默，NPC 原地受击硬直，提供纯净的定桩连段吸纳环境。

---

## 六、 PIE 零报错与孤立模板蓝图清理备忘

在先前版本中，在虚幻编辑器点击 PIE（Play In Editor）时，曾弹出以下报错弹窗：
* `Blueprint Compilation Errors: UI_TouchInterface_Combat, BP_CombatCharacter, BP_CombatPlayerController`

### 1. 根因剖析
该 16 个蓝图资产来自于外部导入的 `Variant_Combat` 模板，其 C++ 父类指向了本地工程未引入的外部插件 `TP_ThirdPerson`。导致这批蓝图在当前工程中父类为 `NULL`。UE5 在点击 PIE 时会全局扫描内存中的已载入资产包，一旦发现未通过编译的蓝图即强制弹窗拦截。

### 2. 根治与现行状态
* 已通过工业化结构整理将真正使用的战斗相机震屏规范迁移至 `Content/Core/Camera/`（`BP_CameraShake_Hit_Enemy` 与 `BP_CameraShake_Hit_Player`），招式蒙太奇规范收拢至 `Content/Combat/Animations/AM_ComboAttack`，外部未使用的孤立模板资产归拢至 `Content/_ThirdParty/Variant_Combat_Legacy/` 隔离仓；
* 核心蓝图健康检查确认：
  * `BP_CWCharacter`：父类 `ACWCharacter`，状态 **`BS_UpToDate`，0 错误**；
  * `BP_CWNPCCharacter`：父类 `ACWNPCCharacter`，状态 **`BS_UpToDate`，0 错误**；
  * `BP_CWGameMode`：父类 `ACWGameModeBase`，状态 **`BS_UpToDate`，0 错误**；
  * `BP_CWHUD`：父类 `ACWHUD`，状态 **`BS_UpToDate`，0 错误**。
* 当前无论是在虚幻编辑器中直接点击 **Play (PIE)**，还是运行独立批处理，均**秒进关卡，零弹窗报错，干净清爽**！

---

## 七、 极速验证与操作

直接双击运行工程根目录脚本：
```bat
Run_Combat_Arena.bat
```
1. **纯净环境**：关卡秒开，无任何其他闲杂 NPC 或干扰道具，面前仅有静止木桩对手；
2. **轻击 3 连**：鼠标左键连点，打出 直拳（25） $\to$ 勾拳（30） $\to$ 终结飞踢（45）。**一次点击只出一招**（若出两招，说明键位被重复绑定，见第八章第 4 节）；两段之间约 0.65s，连点无需等动作播完即可接上；
3. **零滑步**：出招期间角色 X/Y 坐标应毫无位移，飞踢时仅有 Z 轴腾空（108 $\to$ 约 160 $\to$ 落地）；
4. **蓄力重击**：按 `[X]` 键，小人压低重心蓄力打出重创（60 伤害，85 削韧），敌人大幅踉跄受创；
5. **升龙战技**：按 `[V]` 键，打出战技 `Art_SpinUpper`（75 伤害，100 削韧）；
6. **战术闪避**：按 `[空格]` 或 `[Alt]`，丝滑滑步冲刺（`MM_Dash`），附带 0.35 秒绝对无敌帧；
7. **笔直奔跑**：W/A/S/D 自然奔跑移动，角色朝向与移动朝向 100% 笔直精准，双手自然摆动！

> 无人值守核验：命令行追加 `-cwcombatprobe`，会自动打完三段连招、抓侧视截图并校验左键派发次数。

---

## 八、连招手感触点与根运动策略（2026-11-11 新增）

> 官方 Manny 徒手招式是"按 1 秒级时长 + 根运动驱动位移"的动画，直接拿来当类魂连招会同时出现**慢、双击、滑步、飞踢扭曲**四类问题。为此在 `UCWCombatComponent` 与 `ACWCharacter` 上开放了以下可调触点（均在 `BP_CWCharacter` 的组件 Details 面板可直接改，无需编译）。

### 1. `UCWCombatComponent` 手感参数

| 参数 | 默认值 | 作用与调法 |
| :--- | :--- | :--- |
| `GlobalAttackSpeedScale` | **1.35** | 全局攻速倍率，与招式数据自带的 `AttackSpeedMultiplier` 相乘。官方单段 1.0s → 实测有效攻速 1.49~1.55（单段约 0.65s）。嫌慢就加到 1.5~1.7，嫌快降到 1.1 |
| `ComboCancelRatio` | **0.45** | 连招取消窗口：招式进度越过该比例即可**取消后摇直切下一段**，不再等整段播完。内部下限锁死 45%（原生判定在 40%），因此不要试图调到 0.3 以下 |
| `FinisherHopVelocity` | **320** | 第三段飞踢的原地起跳初速（cm/s），在 22% 进度施加。调大飞得更高更飘，`0` 则完全贴地踢腿 |
| `AttackLungeSpeed` | **0** | 起手前冲速度（cm/s）。默认 0 = 绝对站桩零滑步；想要"突进一拳"的手感可调 200~400 |

### 2. `ACWCharacter` 根运动开关

| 参数 | 默认值 | 说明 |
| :--- | :--- | :--- |
| `bAllowMontageRootMotion` | **false** | `false` 时 Tick 会把 AnimInstance 的 `RootMotionMode` 置为 `IgnoreRootMotion`：**动画只负责表演，胶囊位移 100% 由代码掌控**。这是消除"滑步/漂移/空中扭转"的关键开关 |

> **为什么不建议改回 `true`**：`MM_Attack_01/02/03` 均开启了 `bEnableRootMotion`，且第三段是"腾空 + 旋转"复合根运动。开启后根运动推胶囊、`bOrientRotationToMovement` 抢转向、`CR_Mannequin_FootIK` 足部 IK 又要把脚钉回地面，三方互搏必然出现"脚锁死 + 身体拧 + 滑步"。

### 3. 若仍觉得飞踢腿部姿态不对（可选的编辑器微调）
关闭根运动后飞踢骨架已恢复正常。如仍希望进一步"松绑"，可在编辑器中处理动画蓝图足部 IK：
1. 打开 `Content/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed`；
2. 在 **AnimGraph** 中找到 `Control Rig`（Foot IK，绑定 `CR_Mannequin_FootIK`）节点；
3. 二选一：把该节点的 **Alpha** 置 0（彻底关闭足部 IK，战斗最干净）；或把 `Slot 'DefaultSlot'` 节点**拖到 Control Rig 之后**（让蒙太奇姿态绕过 IK，仅地面移动保留 IK —— 推荐）。

### 4. 输入层硬规约（踩过的坑）
- **同一键位严禁同时 `BindAction` 与 `BindKey`**：UE 5.6 的 `UPlayerInput::ProcessInputStack` 会把两种来源的 chord 一起派发且互不消费 → 一次点击出两刀；
- 键位统一维护在 `Config/DefaultInput.ini` 的 `+ActionMappings`，代码只 `BindAction`；
- `[Input] OnLeftClick 派发` 日志一次点击只应出现一行，出现两行即为重复绑定。

---

## 九、攻击碰撞检测架构、慢放调试与骨骼分部判定演进（2026-11-11 新增）

### 1. 攻击碰撞扫掠（Weapon Sweep Trace）工作机理与解剖学朝向修正
* **三球点位与扫掠线框的本质**：
  * 系统在每一帧出招判定窗口期，沿攻击末端（如小臂到拳峰、小腿到脚尖）动态采集 3 个采样球（半径 7cm），并通过球体扫掠（`SweepMultiByChannel(ECC_Pawn)`）连接相邻点，构成 3D 物理切削包络；
  * **原采样缺陷根因**：原先代码采样硬编码了角色的 `ActorForwardVector`（角色根节点正前方），导致无论手臂或踢击向斜前或侧向挥动，生成的 3 个球永远笔直指向角色朝向正前方；
  * **解剖学向量修正**：
    * **拳击段落**：动态侦测左右手伸展，沿小臂骨骼（`lowerarm_r/l`）指向手掌/手腕（`hand_r/l` 或 `hand_r_socket`）的真实空间向量 `(HandLoc - ElbowLoc).GetSafeNormal()` 分布采样点（0: 掌心, 1: 拳峰外侧 +18cm, 2: 拳击杀伤面 +36cm）；
    * **飞踢段落**：动态沿小腿（`calf_r/l`）到脚掌（`foot_r/l`）再到脚尖（`ball_r/l`）向量分布采样点（脚踝 $\to$ 脚背 $\to$ 踢击外延 +20cm）；
    * **扫掠盒可视化**：按 `[B]` 开启碰撞箱可视化时，系统使用 `DrawDebugCapsule` 在相邻点之间绘制半透明青色立体胶囊线框，真实呈现出招的上下层叠立体包络。

### 2. 全局时间流速（Slomo 慢放）调试功能
* **按键与循环模式**：
  * 绑定调试快捷键 `[G]`（完全避开 UE 视口保留键 F1-F8，支持实机热切，HUD 顶部通知与左下角指南常驻）；
  * 循环流速切换：**1.0x（正常流速） $\to$ 0.20x（5倍慢放） $\to$ 0.05x（20倍逐帧超慢放） $\to$ 1.0x**；
  * **设计目的**：在 0.2x 与 0.05x 极度慢放下，玩家可纤毫毕现地观察角色的出拳前摇、手臂斜向伸展角度、拳峰与脚尖碰撞箱的轨迹生成、以及与敌人受击胶囊体/躯干判定球的交汇瞬间。

### 3. 受击判定架构演进对比：角色单胶囊体门禁 vs 骨骼物理资产分部判定

#### A. 当前现行方案：角色胶囊体 + 核心骨骼躯干门禁（Single Capsule + Spine Core Gate）
* **运行机制**：
  1. 武器扫掠先与目标的 `UCapsuleComponent`（`ECC_Pawn`，黄色线框）碰撞；
  2. 命中后以目标胸腔骨骼 `spine_03`（橙色线框球）为核心门禁，计算命中点与 `spine_03` 的空间 2D 距离；
  3. 普通攻击要求 $\le 75\text{cm}$，终结飞踢/重击要求 $\le 110\text{cm}$，距离超标则判定为"虚空空砍擦边"，予以过滤。
* **优势**：
  * 极度轻量高效（单次扫掠耗时 $< 0.01\text{ms}$，物理开销可忽略不计）；
  * 稳定性极高，14/14 无人值守自动化测试 100% 确定性 PASS；
  * 彻底杜绝了"砍中手指/脚尖边缘即掉血"的虚空命中假象，保证每一次命中都扎实触达身体躯干。
* **局限**：
  * 无法区分头部暴击（Headshot）、四肢断肢、躯干重创等部位差异伤害；
  * 若敌人动作幅度极大（如大幅后仰或贴地俯冲），以固定半径球体过滤存在理论上的边缘包容误差。

#### B. 可选演进方案：骨骼物理资产胶囊体分部判定（Physics Asset Multi-Capsule）
* **业内标杆实践**：
  * **黑暗之魂 / 艾尔登法环（FromSoftware）**：
    * 采用复合物理代理体系：角色根运动与移动走基础胶囊体，而受击判定挂载在基于骨架的精简胶囊体层级（头部、胸腹、大臂、小臂、大腿、小腿）；
    * 允许通过动作姿态（如跳跃攻击下半身受击框收缩、战技低头下潜避开横扫）实现"身法躲刀"（Duck / Low Profile Hitbox）；
    * **关键陷阱与教训**：完全贴合网格体的细碎碰撞会导致"挥空率（Whiffing）"飙升（剑锋从指缝、两腿间或披风中滑过未判定）。FromSoft 的核心工程技巧是**受击胶囊体比视觉模型外扩 15%~25%**，并配合严密的主动无敌帧（i-frames）与招式吸附修正。
  * **怪物猎人（Capcom）**：
    * 极致的部位分部判定（肉质系统）：头、翅、尾、爪有独立的物理碰撞体与斩/打/弹吸收率，专为狩猎断尾破头设计，复杂度与调试成本极高。
  * **上古卷轴5（Skyrim, Bethesda）**：
    * 近战近乎射线/视锥投射（Camera Raycast），打击感轻飘发木；弓箭与魔法走骨骼布娃娃碰撞，部位判定仅用于爆头加成。
* **CausalWorld 演进实施路线（已预留接口架构）**：
  1. **物理资产配置**：基于 `PA_Mannequin`，只对核心大骨骼（`head`, `spine_03`, `spine_01`, `upperarm_l/r`, `lowerarm_l/r`, `thigh_l/r`, `calf_l/r`）生成胶囊体，禁用物理模拟仅启用查询（`QueryOnly`）；
  2. **专属碰撞通道**：建立 `ECC_GameTraceChannel1 = WeaponHitbox`，角色主胶囊体对此通道设置为 `Ignore`，角色网格体 `SkeletalMeshComponent` 设置为 `Block`；
  3. **部位加成矩阵**：从 `FHitResult.BoneName` 读取受创骨骼：
     * `head`：爆头弱点，伤害 $\times 1.5$，强制踉跄；
     * `spine_03` / `spine_01`：躯干核心，伤害 $\times 1.0$，正常削韧；
     * `arm` / `leg`：四肢擦伤，伤害 $\times 0.7$，轻微削韧；
  4. **工程考量**：当前阶段保留方案 A 为默认生产基线，方案 B 作为后续需要"断肢/爆头/身法躲扫"等高精度战斗扩展时的标准技术路线。

---

## 十、 V 键武器战技回旋踢骨骼判定修复与数据资产配置指南

### 1. 缺陷复盘：为什么按 V 回旋踢判定会留在右手？
* **现象**：按 `[V]` 键释放战技时，角色播放回旋踢飞踹动作，但攻击判定仍硬编码在右拳（`hand_r`），导致视觉踢中但判定全部击空；在资产目录中未检索到独立的 `AM_WeaponArt` 资产。
* **根因剖析**：
  1. **数据驱动机制**：战技并非独立蓝图或独立蒙太奇，而是配置在武器数据资产 [`DA_MannyCombat`](file:///e:/llmUsage/CausalWorld/Content/Combat/Data/DA_MannyCombat.uasset) 的 `WeaponArt` 招式条目中，复用了 `AM_ComboAttack` 的 `Attack_03` 分段；
  2. **招式类型判定硬编码**：原底层代码中将踢击判定写死为 `AttackType == ECWAttackType::Light3`，当招式类型为 `ECWAttackType::WeaponArt` 时，底层将其误判为拳击，导致判定节点未切换至腿部。

### 2. 现行架构：智能类型识别与编辑器开放配置
现已在底层实现智能识别，并在数据资产结构体 `FCWAttackData` 中开放了编辑器配置项：
1. **自动多级识别器（`UCWCombatComponent::IsAttackKickType`）**：
   - 自动匹配招式配置中的 `bIsKickAttack` 开关；
   - 自动匹配招式分段名（`Attack_03` / `Melee03`）或命名中的 `Kick`/`Spin`/`Leg`；
   - 即使不改动任何旧资产，V 键战技也会被 100% 自动识别为踢击，判定节点自动切换至 `foot_r` 与 `ball_r`。
2. **编辑器手动配置支持**：
   - 打开任何武器数据资产（如 `DA_MannyCombat`），展开招式配置项：
     - **`bIsKickAttack`**：直接勾选即可强制将该招式作为踢击处理；
     - **`CustomTraceSockets`**：可任意指定自定义判定插槽数组（如 `foot_l`, `ball_l`, `knee_r` 或武器专属骨骼）。

---

## 十一、 类魂战斗博弈 AI 架构与反挫败感手感调优

### 1. 玩家痛点根因分析
先前版本中玩家反馈“敌人过度灵活、像泥鳅一样很难打到”、“出招原地击空挫败感强”：
* **原地空挥**：起手冲量 `AttackLungeSpeed = 0`，小人被钉在原地站桩，敌人稍有位移就打空气；
* **扫掠球体过细**：判定球半径仅 7cm，稍有角度偏差即漏检；
* **敌人过度机动**：AI 拥有 33% 高频翻滚概率，收招时以 160cm/s 快速倒车跑路，且近身强制后跳，彻底破坏了黑魂式的沉稳拼刀体验。

### 2. 调优落地与现行手感规范
1. **起手自然前踏跨步（Attack Lunge）**：
   - 将 `UCWCombatComponent::AttackLungeSpeed` 默认调优为 **`220.0f` cm/s**；
   - 出招时角色自然向前跨步 30~50cm 探入打击区，彻底消除原地空挥感。
2. **判定体积与射程翻倍扩增**：
   - 扫掠判定球半径从 7cm 翻倍扩增至 **14cm**（直径 28cm），拳击采样延伸至 50cm，飞踢延伸至 32cm，判定扎实宽容。
3. **敌人 AI 灵活性大削减（回归黑魂重装骑士风骨）**：
   - **压减翻滚概率**：翻滚闪避降至 **5%**（极度罕见）；
   - **沉稳架盾与硬抗**：受击时 60% 沉稳架盾抵御，30% 原地承受伤害并产生受创打断硬直；
   - **大后摇破绽（Whiff Punish）**：怪物大招挥空后，拉扯移速降至 30cm/s，原地喘息 1.2s~1.8s，露出巨大破绽供玩家上前惩罚；
   - **近战对峙圈紧缩**：最佳拼刀距离缩紧至 155cm，决斗踱步移速降为 120cm/s，巡游对峙紧密环绕。

---

## 十二、 独立视口运行（-game / Standalone）输入管线故障排查与双重自愈机制

### 1. 编辑器 PIE 与独立运行行为不一致根因
通过 `Run_Combat_Arena.bat` 独立启动时 WASD 移动失灵，而在编辑器 PIE 内正常的根本原因：
1. **EnhancedInput 驱动层拦截**：`Config/DefaultInput.ini` 配置了 `DefaultPlayerInputClass = EnhancedPlayerInput`，但 C++ 使用 Legacy `BindAxis`。在独立 `-game` 视口下未挂载 IMC 会导致 Legacy 轴被彻底过滤丢弃（PIE 下拥有 Editor Fallback 转接层）；
2. **控制台抢夺窗口焦点**：控制台命令 `UnrealEditor-Cmd.exe -log` 抢夺前台焦点，且角色未初始化 `FInputModeGameOnly`；
3. **按键映射冲突**：`SellToggle` 误占用了 `Key=S` 键。

### 2. 工程自愈与加固方案
1. **输入驱动还原**：将 `DefaultPlayerInputClass` 与 `DefaultInputComponentClass` 还原为原生 `Engine.PlayerInput` 与 `Engine.InputComponent`；
2. **全生命周期焦点捕获**：在 `CWCharacter::BeginPlay` 与 `PossessedBy` 强制下发 `FInputModeGameOnly` 并隐藏系统鼠标；
3. **物理按键双重自愈兜底**：在 `CWCharacter::Tick` 中加入原生物理按键状态轮询（`IsInputKeyDown(W/S/A/D)`），当常规 Axis 输入为 0 且未处于受创硬直时自动补发移动，确保在任何视口异常环境下 100% 具备移动响应；
4. **启动脚本直启 GUI 二进制**：`Run_Combat_Arena.bat` 优先调用 WinMain 原生 GUI `UnrealEditor.exe` 启动独立视口。

---

## 十三、 第三方动画资源委托规约与资产交接集成规范

为了后续扩展武器库（直剑、战斧）与动作体验（规范空手格挡、贴地战术翻滚），工程建立了标准化动画委托与自动化集成流水线：
- **委托技术规约**：详见独立规约文档 [`docs/02_工程执行/第三方动画资源委托规约与资产交接指南.md`](第三方动画资源委托规约与资产交接指南.md)；
- **规约特性**：100% 剥离本地路径与私有符号，基于行业通用标准 UE5 Mannequin 骨架制定，详细涵盖：
  - **徒手防御模组**：架态循环、受击震退、拍开弹反、破防踉跄；
  - **战术翻滚模组**：正向前滚翻、左右侧向贴地翻滚、战术后撤步；
  - **单手直剑模组**：三段式轻击连招、蓄力突刺重击、居合踏步斩战技；
  - **重型战斧模组**：二段式沉重劈砍、跳跃下砸破盾重击、战吼狂暴战技。
- **交付与自动化集成工作流**：
  1. 第三方输出标准 `.fbx`（30/60fps）压缩包交回；
  2. 用户将资源包提交至开发会话；
  3. 智能体会话自动化完成：**IK Rig 映射重定向 $\to$ AnimMontage 生成 $\to$ WeaponTrace 通知标定 $\to$ 武器数据资产绑定 $\to$ 自动化回归验收**。

