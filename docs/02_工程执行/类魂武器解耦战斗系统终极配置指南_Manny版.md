# UE5 官方原生初始小人（Manny）战斗配置与武器解耦架构指南

> **工程路径**：`E:\llmUsage\CausalWorld` | **本地引擎**：UE 5.6 | **当前分支**：`feature/souls-like-combat`

---

## 一、 核心问题深度剖析

### 1. 为什么 Paladin 会自带剑盾？纯净初始小人从何而来？
* **Paladin 模型的本质**：
  在 Mixamo 中，该模型全名为 `Paladin WProp`（With Prop，即附带道具模型）。它的右手中剑、左臂上盾是**与人体网格体物理合并烘焙在同一套顶点/材质中的**，无法通过引擎进行独立拆分。这直接违背了现代 RPG「武器解耦、随心换装」的原则。
* **本地已提取的官方纯净初始小人**：
  我们已直接从您本地的 `D:\UnrealEngine\UE_5.6\Templates\` 中提取了官方标准小人资产，已存入工程：
  * **男性纯净小人**：`Content/Characters/Mannequins/Meshes/SKM_Manny_Simple.uasset`
  * **女性纯净小人**：`Content/Characters/Mannequins/Meshes/SKM_Quinn_Simple.uasset`
  * **官方骨骼体系**：`Content/Characters/Mannequins/Meshes/SK_Mannequin.uasset`
  * **特点**：100% 纯净人体模型，双手空空，无任何剑盾外挂，且**本地提取，零网络下载**！

---

### 2. 现在的武器究竟是什么东西？为什么之前是圆柱体白模？
* **历史成因**：
  在最初白盒测试阶段，为了验证射线扫掠判定与单写者伤害权限，在 C++ 中直接硬编码挂载了一个系统基本形状 `/Engine/BasicShapes/Cylinder` 作为临时测试碰撞棒。
* **现在的全新武器解耦架构**：
  * **模型与武器完全分离**：人体网格体（Manny）永远保持纯净。
  * **武器网格体（WeaponMesh）** 是一个独立的 StaticMesh，由数据资产 `CWWeaponDataAsset` 统一动态装配。
  * **空手状态（Unarmed）**：当数据资产未指定模型（`WeaponMesh = None`）时，系统自动将手部网格体隐藏（`Visibility = false`），角色变为徒手搏击/拳脚格斗，绝无任何白模突兀悬挂！
  * **持械状态（Armed）**：当装配具体武器数据资产时，武器自动 Snap 挂载到右手的 `hand_r` 骨骼插槽。

---

### 3. 非战斗情况下武器的位置与动画协调性（动作游戏工业标准）
在成熟动作游戏（《艾尔登法环》、《巫师3》、《对马岛之魂》）中，武器与身体动作的协调采用双层状态机：

```mermaid
stateDiagram-v2
    [*] --> 探索常态_PeaceMode
    state 探索常态_PeaceMode {
        [*] --> 自然双臂摆动行走_BS_Idle_Walk_Run
        武器位置 --> 背部或腰部剑鞘插槽_sheath_socket
    }
    探索常态_PeaceMode --> 战斗状态_CombatMode: 玩家按下攻击/锁定/翻滚
    state 战斗状态_CombatMode {
        [*] --> 拔刀进入右手插槽_hand_r
        动作表现 --> 战斗重心压低_轻重击连招_防御姿态
    }
    战斗状态_CombatMode --> 探索常态_PeaceMode: 8秒无战斗操作且无目标锁定(自动收刀入鞘)
```

* **为什么之前觉得不协调？**
  先前 Mixamo 下载的那套动画（`Anim_Idle`、`Anim_Walk`）是强行绑死「左手举盾牌防御、右手斜握长剑」的永久战斗架势。把剑盾抽离后，空手的小人依然弓着背端着空气，在城镇探索时显得极为怪异。
* **切换至 Manny 官方体系的巨大优势**：
  我们同时为您从本地引擎中提取了完整的 `Content/Variant_Combat/` 与 `Content/Characters/Mannequins/Anims/Unarmed/`：
  * **平时移动**：Manny 原生的 `BS_Idle_Walk_Run` 具有最顶级的自然双臂摆动、急停、转向（Turn in Place），无论是探索还是对话都极为自然。
  * **战斗连段**：原生集成了 `AM_ComboAttack`（标准 3 段连击蒙太奇）与 `AM_ChargedAttack`（蓄力重击蒙太奇）。
  * **零骨骼重定向**：全部由 Epic 官方针对 `SK_Mannequin` 原生制作，**零穿模、零 T-Pose 风险、免去一切手动连线**！

---

## 二、 极速装配指南（全本地原生资产）

所有资产已就绪于工程目录中，您无需再导入任何 FBX，打开虚幻编辑器直接按以下步骤装配：

### 步骤 1：在角色蓝图赋予官方初始小人 Manny
1. 打开 `Content/Blueprints/BP_AIWorldCharacter`。
2. 在左侧 Components 点击 **`Mesh (CharacterMesh0)`**：
   * **Skeletal Mesh Asset**：选择 **`SKM_Manny_Simple`**（纯净小白人）。
   * **Anim Class**：选择 **`ABP_Unarmed_C`**（或 `ABP_Manny_Combat_C`）。
   * **Transform**：确保 **Rotation Z (Yaw) = -90.0**，**Location Z = -90.0**（与胶囊体正面朝向一致，脚底贴地）。
   * *(此时视口中的小人立即恢复极度自然的呼吸与行走姿势，彻底告别僵硬与端盾怪异姿态！)*

### 步骤 2：新建武器数据资产 `DA_MannyCombat`
1. 在 `Content/Combat/` 目录下右键 -> **Miscellaneous** -> **Data Asset**。
2. 选择 **`CWWeaponDataAsset`**，命名为 **`DA_MannyCombat`**。
3. 双击打开，填入以下参数：
   * **Weapon ID**：`Manny_Unarmed`
   * **Display Name**：`徒手搏击 / 拳风`
   * **Weapon Mesh**：**保持为 None**（空手状态，彻底隐藏白模圆柱体！）。
   * **Attach Socket**：`hand_r`
   * **Light Attack Combo**（轻击 3 连招）：
     * 点击 `+` 添加 1 个元素：设置 Montage 为 **`AM_ComboAttack`**（来自 `Content/Variant_Combat/Anims/`）。
     * *(底层 C++ 现已支持智能分段感知：点击时自动调用 `Montage_JumpToSection`，打出 1拳右直 -> 2拳左勾 -> 3拳终结连招！)*
   * **Heavy Attack**（蓄力重击）：
     * 设置 Montage 为 **`AM_ChargedAttack`**。
   * **Dodge Attack / Riposte Attack**：均可指定为 `AM_ComboAttack`。
4. 保存 `DA_MannyCombat`。

### 步骤 3：在角色蓝图装配默认武器与翻滚动作
1. 回到 `BP_AIWorldCharacter`：
2. 点击 **`Combat Component`**：
   * **Default Weapon**：选择 **`DA_MannyCombat`**。
   * **Dodge Anim Sequence**：直接选择 **`MM_Dash`**（来自 `Content/Characters/Mannequins/Anims/Unarmed/Jump/MM_Dash`，无需转换蒙太奇！）。
3. 点击顶层根节点 **`BP_AIWorldCharacter(Self)`**：
   * 在 **Available Weapons** 中添加 **`DA_MannyCombat`**。
4. 点击 **Compile（编译）** 并 **Save（保存）**。

---

## 三、 当前工程默认动作装配与判定回退（2026-11-10）

为避免“有状态无动画/有动画无伤害”，C++ 已提供开箱即用的默认装配，蓝图可随时覆盖：

| 能力 | 默认资产 | 说明 |
| :--- | :--- | :--- |
| 轻击 / 重击 | `DA_MannyCombat` → `AM_ComboAttack` / `AM_ChargedAttack` | 数据资产驱动，连招自动分段 |
| 翻滚闪避 | `MM_Dash`（AnimSequence） | 通过 `PlaySlotAnimationAsDynamicMontage` 播放，0.35s 无敌帧 |
| 举盾格挡 | `AM_ChargedAttack` 定格 0.25s | 占位防御姿态，`BlockMontage` / `BlockPoseTime` 可覆盖 |
| 精准弹反 | `AM_ComboAttack` 的 `Attack_02` 段（1.6x） | 占位招架动作，`ParryMontage` / `ParrySectionName` / `ParryPlayRate` 可覆盖 |
| NPC 外观 | `SKM_Manny_Simple` + `ABP_Unarmed` | 与玩家统一骨骼动画管线，自动隐藏白盒圆柱 |
| NPC 攻击 | `AM_ComboAttack` 的 `Attack_01` 段 | `AttackSectionName` 可配置，伤害在段长 45% 处结算 |
| NPC 阵亡 | `MM_Death_Front_01` | `DeathAnimSequence` 可覆盖 |

**伤害判定回退**：项目蒙太奇默认不含 `AnimNotifyState_CWWeaponTrace`。出招时 C++ 会检测该通知：
- 存在 → 由通知在指定帧驱动刀刃多锚点扫掠；
- 不存在 → 在动作 45% 处自动执行同一套原生扫掠，确保攻击必定有判定。
如需精确到帧，直接在蒙太奇中追加 `CWWeaponTrace` 通知即可，无需改代码。

## 四、 验证运行

直接双击运行：
```text
E:\llmUsage\CausalWorld\Run_Combat_Arena.bat
```
* **非战斗移动**：Manny 双手自然前后摆动奔跑、急停，没有任何怪异举盾或僵硬姿态，且朝向与移动方向完全一致。
* **攻击输出**：鼠标左键连续轻点，顺畅打出 3 连击拳招（右直拳 ➔ 左勾拳 ➔ 终结重拳），按 X 打出蓄力重击（`AM_ChargedAttack`）。
* **战术机动**：按空格键或 Alt 触发滑步冲刺闪避（`MM_Dash`），并带有时长 0.35 秒的无敌帧！
* **双手状态**：无多余白模圆柱体，外观清爽干净！
