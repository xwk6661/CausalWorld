# Mixamo YBot → UE5 Manny 动画重定向 · 逐步操作指南（v2）

> **环境**：Unreal Engine 5.9，项目 `<ProjectRoot>`。全程图形界面手动操作。  
> **用法**：14 步，编号 `S001`–`S014`；故障编号 `F001`–`F012`；验收门编号 `G-A`–`G-E`。每步一条确定路径。  
> **反馈格式**：`S0xx / 实际操作 / 实际现象 / Output Log 红字 / 截图路径`。卡住时先查附录 A 报 `F0xx`。  
> **更新日期**：2026-11-21（v3）｜**信源等级**：权威信源（本项目 Mixamo → Manny 的唯一操作口径）。  
> **原理不明先读**：[`骨骼动画重定向通用指南.md`](骨骼动画重定向通用指南.md)。本文只讲"在本项目怎么点"，那份讲"为什么"，换任何骨架都适用。  
> **关联文档**：[动画资源委托与交接规约.md](动画资源委托与交接规约.md)（动作采购验收）、[../06_类魂战斗与纯徒手配置指南.md](../06_类魂战斗与纯徒手配置指南.md)（动画如何接进战斗）、[../00_文档维护规约.md](../00_文档维护规约.md)。

---

## 目录

- [v2 修订说明（2026-11-16）](#v2-修订说明2026-11-16)
- [六条铁律（贴在显示器边上）](#六条铁律贴在显示器边上)
- [读前必知：UE 5.6/5.9 的四处界面规则与一条原理](#读前必知ue-5659-的四处界面规则与一条原理)
- [阶段一：准备与导入（S001–S003）](#阶段一准备与导入s001s003)
- [阶段二：建立两个 IK Rig 的全部链（S004–S005）](#阶段二建立两个-ik-rig-的全部链s004s005)
- [阶段三：配置 IK Retargeter（S006–S008）](#阶段三配置-ik-retargeters006s008)
- [阶段四：专项配置（S009–S010）](#阶段四专项配置s009s010)
- [阶段五：验证、导出与接入（S011–S014）](#阶段五验证导出与接入s011s014)
- [附录 A：故障速查（F001–F012）](#附录-a故障速查f001f012)
- [附录 B：验收门总表](#附录-b验收门总表)
- [附录 C：术语对照](#附录-c术语对照)
- [附录 D：修订记录](#附录-d修订记录)

---

## v2 修订说明（2026-11-16）

### 1. 为什么改：一次真实的返工

现象：按 v1 全部执行完毕后，Manny 手指**始终弯曲**——握不成拳，也伸不直，持续保持半勾状态（截图：右手食指前伸、其余三指勾曲，且指根处有固定内收角）。

根因不是"手指链建错了"，而是 **v1 的步骤顺序本身留出了缺陷窗口**：

```text
v1 顺序：  S004/S005 建 6 条身体链  →  S008 Auto Align  →  S010 才建 10 条手指链
                                    ↑                      ↑
                            只对齐"已映射链内"的骨骼      手指链此刻还不存在
```

`Auto Align All Bones` 的定义是"对齐**所有已映射链内**的骨骼"（Epic 官方 API 说明：*align all bones in mapped chains*）。S008 执行时手指链尚未创建，因此：

- Manny 的 30 根手指骨**从未被对齐**，一直停在官方 A-Pose 的默认内弯手型；
- S010 用 `One to One` 复制源手指旋转时，复制的是"相对基准姿势的增量"，这个增量被叠加在一个**错误的基准**上；
- 源（Mixamo T-Pose，五指平直）与目标（Manny A-Pose，五指内弯）的基准夹角被永久保留 → 手指怎么动都带弯。

叠加第二层原因：v1 通篇未提 `Translation Mode`。该模式若不为 `None`，会把源的骨骼长度/偏移搬过来，异构骨架（Mixamo 每指 3 节、Manny 每指 3 节 + 掌骨）必然被压扁、塌陷，视觉上同样是"手指弯、手掌缩"。

第三层：掌骨 `metacarpal` 按 v1 规则不进链——**不进链就意味着 `Auto Align` 永远管不到它**，于是掌指关节处固定保留 Manny 的内收角。

### 2. v2 改法与 v1 对照

v2 不做"打补丁式补救"，而是**从顺序上消除这类问题的发生条件**：所有链一次建齐 → 再对齐 → 再验收。

| 项 | v1 | v2 |
|---|---|---|
| 手指链建立时机 | S010（在 `Auto Align` 之后） | **S004 / S005（在 `Auto Align` 之前）** |
| 单个 Rig 的链数量 | 先 6 条身体链，后补 10 条手指链 | **一次建齐 16 条** |
| `Translation Mode` | 未提及 | **S007 强制逐链设 `None`** |
| 掌骨 `metacarpal` | 只说"不进链" | **S008 明确要求手动摆正基准** |
| 手型验收 | 无 | S008 验收门 G-D + S010 专项判定表 |
| 重新导出提醒 | 无 | S010 与 S012 双处强制提醒 |

**旧 S 号 → 新 S 号对照**（按老笔记操作时先换算）：

| 旧编号 | 旧内容 | 现在的位置 |
|---|---|---|
| S001–S003 | 准备与导入 | S001–S003（新增 G-A 验收门） |
| S004 | 源 6 条身体链 | S004（**并新增 10 条手指链**） |
| S005 | 目标 6 条身体链 | S005（**并新增 10 条手指链与掌骨规则**） |
| S006 | 建 Retargeter | S006（不变） |
| S007 | 6 条身体链映射 | S007（**并新增 10 条手指映射 + 全部 Translation Mode**） |
| S008 | Auto Align | S008（**现在含手指与掌骨，并新增 G-D 门**） |
| S009 | 脚部 IK | S009（不变） |
| S010 第一/二部分 | 两侧各建 10 条手指链 | 已并入 S004 / S005 |
| S010 第三部分 | 映射手指链 | 已并入 S007 |
| S010 | —— | 改为**手指专项验收与修复** |
| S011–S014 | 验证/导出/接入/实测 | 不变（S012 增加强制重导提醒） |

---

## 六条铁律（贴在显示器边上）

1. **先建全链，后对齐姿势。** 任何链只要在 `Auto Align` 之后才建，它的骨骼就永远没被对齐过。后续加手指链、道具链、披风链，都必须回 S008 重跑对齐并重新保存 pose。
2. **重定向搬的是"旋转增量"，不是绝对旋转。** 目标结果 = `目标 Retarget Pose ⊗ (源 Retarget Pose⁻¹ ⊗ 源动画)`。两边基准姿势的**语义**必须一致（都"手平摊"或都"手自然放松"），否则增量永远作用在错的基准上。
3. **`Translation Mode` 一律显式设 `None`。** 位移模式会搬运骨骼长度/偏移；异构骨架骨长不同，手指被压扁、手掌塌陷、手腕折断都源于此。
4. **掌骨 `metacarpal` 不进链，但必须手动摆正。** 不在链里 = `Auto Align` 管不到 = 永远停在 A-Pose 内收角，掌指关节处就有固定勾角。
5. **改过 Retarget Pose，已导出的动画全部作废。** Pose 决定烘焙结果，必须重跑 S012。
6. **每阶段过验收门再往下。** 附录 B 的 G-A~G-E 不通过就停下，别拖到 S011 才发现 37 个动画集体返工。

---

## 读前必知：UE 5.6/5.9 的四处界面规则与一条原理

1. **导入器是 Interchange。** 旧教程的 `Mesh Type` / `Import Uniform Scale` / `Convert Scene` / `Import Rotation` 在 5.6 对话框里不存在。字段名以 S002、S003 为准。
2. **IK Retargeter 用 Op Stack。** 链映射与 `Rotation Mode` / `Translation Mode` 在 **Op Stack → 选中 `Pelvis Motion` / `FK Chains` / `Run IK Rig` 等 Op → Details 面板**。
3. **旋转骨骼前先切模式。** 视口左上角 `Running Retarget` 是模式开关，点它切到 **`Editing Retarget Pose`**（视口变蓝边）后骨骼才可旋转。编辑时从左侧 `Hierarchy` 面板点选骨骼，按 `R` 显示旋转手柄在视口拖动。
4. **`Auto Align` 的作用域是"已映射链"。** 没进链的骨骼（掌骨、末端骨、辅助骨）不会被自动对齐，只能手动摆或干脆不管。这条是所有"某部位纹丝不动 / 始终歪着"类问题的总解释。

> 一句话原理：**重定向 = 把源骨骼"相对自己基准姿势的旋转增量"，搬到目标骨骼"同名的基准姿势"上。** 所以"基准是否对齐"决定成败，而不是"骨骼名是否写对"。完整推导见通用原理文档 P1–P5。

---

## 阶段一：准备与导入（S001–S003）

### S001 — 开工检查与目录规划
- **目的**：确认环境干净、建立隔离目录，回滚靠 git。
- **操作**：
  1. 在项目根目录执行 `git status --short`；有未提交改动先 `git add` + `git commit`。
  2. 双击 `<ProjectRoot>\CausalWorld.uproject` 启动编辑器，确认版本 5.6。
  3. 在 Content Browser 新建目录：
     ```
     Content/_ThirdParty/MixamoRetarget/
         ├── Source_YBot/
         │   └── Anims_YBot/
         ├── Rigs/
         ├── Retargeters/
         └── Anims_Manny/
             ├── Unarmed/
             ├── OneHanded/
             └── TwoHanded/
     ```
  4. 确认目标骨架文件在 `Content/Characters/Mannequins/Meshes/`：骨架 `SK_Mannequin`（约 191 KB，动画挂靠）、网格 `SKM_Manny_Simple`（约 15 MB，建 IK Rig 用）。
  - **回滚**：`git checkout -- <文件>` 还原单个文件；`git reset --hard HEAD` 回到最近提交。
- **不要在 S002 之前动任何官方 Manny 资产**：重定向成果全部隔离在 `_ThirdParty/` 下，回滚只需删一个目录。

### S002 — 导入 YBot 网格建立骨架
- **目的**：用带蒙皮的 FBX 创建 Mixamo 骨架，后续 37 个动画挂到它上面，同时确定"源基准姿势"。
- **操作**：
  1. 进入 `Source_YBot`，拖入 `<MixamoDeliverables>\Mixamo战斗动作_三套\参考资源_重定向用\完整角色Mesh_YBot.fbx`，弹出 Interchange 对话框。
  2. 按分组设置，**只改表中项，其余保持默认**：

     | 分组 | 参数 | 设为 |
     |---|---|---|
     | Common Skeletal Meshes and Anims | `Skeleton` | `None`（此项为 None 且导入蒙皮网格时 UE 自动新建骨架） |
     | Common Skeletal Meshes and Anims | `Import Only Animations` | 不勾选 |
     | Common Skeletal Meshes and Anims | `Import Meshes in Bone Hierarchy` | 勾选 |
     | Skeletal Meshes | `Import Skeletal Meshes` | 勾选 |
     | Skeletal Meshes | `Import Content Type` | `Geometry and Skin Weights` |
     | Skeletal Meshes | `Create Physics Asset` | 不勾选 |
     | Animations | `Import Animations` | 不勾选 |

  3. 点 **Import**。生成网格 `完整角色Mesh_YBot` 和骨架 `完整角色Mesh_YBot_Skeleton`。
  4. 骨架按 **F2 重命名为 `SKEL_YBot`**，后续统一用此名。
  5. **确认源基准姿势**：双击 `SKEL_YBot` 打开骨架编辑器，3D 视口应呈现 **T-Pose：双臂水平、五指平直撑开、掌心朝下**。这是本流程的"语义基准"，S008 要把 Manny 的手型对齐到它。
  - 角色应面朝 +X，身高约 180 cm。朝向由 S008 的 Auto Align 修正；尺寸异常时检查 `Common → Offset Uniform Scale` 为 `1.0`。

### S003 — 批量导入动画并核对
- **目的**：37 个动作全部挂到 `SKEL_YBot`，后续只重定向一次。
- **操作**：
  1. 进入 `Source_YBot/Anims_YBot`。
  2. 资源管理器分别选中 `空手`、`单手`、`双手` 三目录下全部 `.fbx`，分三次拖入。
  3. 每批 Interchange 对话框设置：

     | 分组 | 参数 | 设为 |
     |---|---|---|
     | Common Skeletal Meshes and Anims | `Import Only Animations` | 勾选（FBX 为纯骨骼，只建动画） |
     | Common Skeletal Meshes and Anims | `Skeleton` | 选 `SKEL_YBot`（必须选现有骨架） |
     | Animations | `Import Animations` | 勾选 |
     | Animations | `Animation Length` | `Source Timeline` |

  4. 点 Import，生成约 37 个 AnimSequence。
  5. 核对：双击 `Fighting_Idle`，Details 中 **Skeleton = `SKEL_YBot`**，播放为格斗待机而非 T-pose。
  6. 双击 `SKEL_YBot` 核对骨骼树：顶层 `mixamorig:Hips`，含 `mixamorig:Spine / LeftArm / LeftHandIndex1..4`，共 66 根。
  7. `Ctrl+Shift+S` 保存。

- **验收门 G-A（源资产门）** —— 三条全过才进阶段二：

  | 检查项 | 通过标准 |
  |---|---|
  | 骨骼总数 | 66 根，含 `Hips` / `Spine`×3 / `Neck` / `Head` / 四肢各链 / 每指 `Index1..4` |
  | 每指骨骼数 | **4 节**（`1/2/3/4`，其中 `4` 是末端叶子骨，后续不进链） |
  | 基准姿势 | T-Pose，**五指平直**。若 YBot 导入后手指已内弯，说明 FBX bind pose 不干净，先换一份干净 T-Pose 资源 |

---

## 阶段二：建立两个 IK Rig 的全部链（S004–S005）

> 本阶段一次性建齐 **16 条链 = 6 条身体 + 10 条手指**。
> **顺序铁律**：手指链必须在 S008 对齐之前建好，否则会复现"手指始终弯曲"。

### S004 — 建立源 IK Rig（`IK_YBot`，16 条链）
- **目的**：定义源骨架根骨、6 条身体链与 10 条手指链。
- **操作**：
  1. `Rigs` 目录 → 右键 → **Add → Animation → IK Rig → IK Rig** → 命名 `IK_YBot` → Skeletal Mesh 选 `完整角色Mesh_YBot` → 双击打开。
  2. 设根骨：Hierarchy 右键 `mixamorig:Hips` → **`Set Pelvis`**。
  3. **建链手法（通用）**：Hierarchy 点选首骨 → 按 `Ctrl` 依次点选到尾骨之间所有骨骼 → 右键 → **`New Retarget Chain...`** → Start/End Bone 自动填好 → 确认 Chain Name → **`Add Chain`** → 弹 Goal 框选 **`No Goal`**。
  4. 建 6 条身体链：

     | Chain Name | Start Bone | End Bone | 选中的骨骼 |
     |---|---|---|---|
     | `Spine` | `mixamorig:Spine` | `mixamorig:Spine2` | Spine, Spine1, Spine2 |
     | `Head` | `mixamorig:Neck` | `mixamorig:Head` | Neck, Head |
     | `LeftArm` | `mixamorig:LeftShoulder` | `mixamorig:LeftHand` | LeftShoulder, LeftArm, LeftForeArm, LeftHand |
     | `RightArm` | `mixamorig:RightShoulder` | `mixamorig:RightHand` | 右侧对应 4 根 |
     | `LeftLeg` | `mixamorig:LeftUpLeg` | `mixamorig:LeftFoot` | LeftUpLeg, LeftLeg, LeftFoot |
     | `RightLeg` | `mixamorig:RightUpLeg` | `mixamorig:RightFoot` | 右侧对应 3 根 |

     腿链 End 用 `LeftFoot`/`RightFoot`，不用 ToeBase。

  5. 建 10 条手指链（**与身体链在同一次会话内建完，不要留到后面**）：

     | Chain Name | 选中的骨骼 |
     |---|---|
     | `Index_L` | `mixamorig:LeftHandIndex1 → 2 → 3`（**不含 4**） |
     | `Middle_L` | `mixamorig:LeftHandMiddle1 → 2 → 3` |
     | `Ring_L` | `mixamorig:LeftHandRing1 → 2 → 3` |
     | `Pinky_L` | `mixamorig:LeftHandPinky1 → 2 → 3` |
     | `Thumb_L` | `mixamorig:LeftHandThumb1 → 2 → 3` |
     | `Index_R` / `Middle_R` / `Ring_R` / `Pinky_R` / `Thumb_R` | 右侧对应骨骼，同样 `1→2→3` |

     **为什么排除第 4 节**：`...Index4` 是末端叶子骨（几乎无长度、无蒙皮权重），Manny 侧只有 3 节有效指骨。把它纳入链会让链末端多出一节无法配对的骨，`One to One` 下末端旋转被丢弃、`Interpolated` 下则摊薄旋转，两种都让指尖姿态失真。

  6. 核对共 **16 条链**（6 身体 + 10 手指）；End Bone 不含 `Hips_skin`、`HeadTop_End`、`LeftToe_End` 等辅助骨；`Ctrl+S`。

### S005 — 建立目标 IK Rig（`IK_Manny`，16 条链）
- **目的**：在 Manny 上建与源逐字同名的 16 条链。
- **操作**：
  1. `Rigs` → 右键 → Add → Animation → IK Rig → IK Rig → 命名 `IK_Manny` → Skeletal Mesh 选 **`SKM_Manny_Simple`** → 双击打开。
  2. 设根骨：Hierarchy 右键 **`pelvis`** → **`Set Pelvis`**（不选 `root`）。
  3. **骨骼树定位**：用 Hierarchy 顶部 **`Filter Hierarchy Tree...`** 搜索框输入关键字（如 `clavicle`、`upperarm`），树会只显示匹配项并自动展开。主链骨骼名：

     | 部位 | 骨骼名 |
     |---|---|
     | 脊柱 | `pelvis / spine_01 / spine_02 / spine_03 / spine_04 / spine_05` |
     | 头颈 | `neck_01 / neck_02 / head` |
     | 左臂 | `clavicle_l / upperarm_l / lowerarm_l / hand_l` |
     | 右臂 | `clavicle_r / upperarm_r / lowerarm_r / hand_r` |
     | 左腿 | `thigh_l / calf_l / foot_l / ball_l` |
     | 右腿 | `thigh_r / calf_r / foot_r / ball_r` |

     **旁支 twist 骨不进链**：`upperarm_twist_01/02_l/r`、`lowerarm_twist_01/02_l/r`、`thigh_twist_01/02_l/r`、`calf_twist_01/02_l/r`。IK 辅助骨：`ik_foot_root/l/r`、`ik_hand_root/gun/l/r`。

  4. 建 6 条身体链（手法同 S004 第 3 步，**只选主链**）：

     | Chain Name | Start Bone | End Bone | 选中的骨骼 |
     |---|---|---|---|
     | `Spine` | `spine_01` | `spine_05` | spine_01, 02, 03, 04, 05 |
     | `Head` | `neck_01` | `head` | neck_01, neck_02, head |
     | `LeftArm` | `clavicle_l` | `hand_l` | clavicle_l, upperarm_l, lowerarm_l, hand_l |
     | `RightArm` | `clavicle_r` | `hand_r` | clavicle_r, upperarm_r, lowerarm_r, hand_r |
     | `LeftLeg` | `thigh_l` | `ball_l` | thigh_l, calf_l, foot_l, ball_l |
     | `RightLeg` | `thigh_r` | `ball_r` | thigh_r, calf_r, foot_r, ball_r |

  5. 建 10 条手指链：

     | Chain Name | 选中的骨骼 |
     |---|---|
     | `Index_L` | `index_01_l → index_02_l → index_03_l` |
     | `Middle_L` | `middle_01_l → middle_02_l → middle_03_l` |
     | `Ring_L` | `ring_01_l → ring_02_l → ring_03_l` |
     | `Pinky_L` | `pinky_01_l → pinky_02_l → pinky_03_l` |
     | `Thumb_L` | `thumb_01_l → thumb_02_l → thumb_03_l` |
     | `Index_R` / `Middle_R` / `Ring_R` / `Pinky_R` / `Thumb_R` | 右侧对应 `_01/_02/_03` |

     **★ 掌骨规则**：每指的 `*_metacarpal_l/r`（如 `index_metacarpal_l`）是 Manny 比 YBot 多出的骨，**不进任何手指链**——从 `_01` 开始选，绝不能包含掌骨。

     - 进链 → 掌骨会被当成"第 1 节指骨"去配对源的 `Index1`，整条链错位一节，手掌塌陷（对应 `F003`）。
     - 不进链 → 掌骨保持 A-Pose 内收角，**由 S008 手动摆正**。这正是"指根有固定勾角"的来源，别指望 `Auto Align` 帮你处理。

  6. 核对无掌骨混入、无 twist 骨混入；两 Rig 的 16 条链名**逐字相同**（大小写、下划线都要一致）；`Ctrl+S`。

- **验收门 G-B（链门）** —— 四条全过才进阶段三：

  | 检查项 | 通过标准 |
  |---|---|
  | 链总数 | `IK_YBot` 16 条、`IK_Manny` 16 条 |
  | 命名 | 16 个名字逐字相同，`_L/_R` 后缀对称 |
  | 干净度 | 无 `metacarpal`、无 `twist`、无 `*End` / `*_End` 叶子骨混入 |
  | 骨骼数 | 点选任一条手指链，层级里高亮 3 根（源与目标都是 3 根，不多不少） |

---

## 阶段三：配置 IK Retargeter（S006–S008）

### S006 — 建立 Retargeter 并指定源与目标
- **目的**：把两个 Rig 组合成可预览、可导出的重定向器。
- **操作**：
  1. `Retargeters` → 右键 → Add → Animation → IK Rig → IK Retargeter → 创建时 Source IK Rig 选 `IK_YBot` → 命名 `IRT_YBotToManny` → 双击打开。
  2. 点顶部 **Asset Settings** → **Target IK Rig** 设为 `IK_Manny`。
  3. 确认 **Source Preview Mesh = `完整角色Mesh_YBot`**、**Target Preview Mesh = `SKM_Manny_Simple`**。
  4. Asset Browser 搜索 `Fighting_Idle`，拖到视口播放。
  5. `Ctrl+S`。

### S007 — Op Stack、16 条链映射与两种 Mode（关键步）
- **目的**：配对 16 条链，并把旋转/位移两种模式按部位设对。
- **操作**：
  1. **Op Stack** 面板整理为两个 Op，顺序固定：

     | 顺序 | Op 名 | 作用 |
     |---|---|---|
     | 1 | `Pelvis Motion` | 传髋部位移 |
     | 2 | `FK Chains` | 传骨骼旋转 |

     多余的 Op 选中后删除；缺少的用 `Add New Op` 添加。（`Run IK Rig` 在 S009 添加。）

  2. 选中 **`FK Chains`** → Details 是链映射表。此时应看到 **16 行**（不足 16 行说明 S004/S005 有链没建成，回 G-B）。
  3. 逐行确认 16 条 Target Chain 都有**同名 Source Chain**：`Spine↔Spine`、`Head↔Head`、`LeftArm↔LeftArm`、`RightArm↔RightArm`、`LeftLeg↔LeftLeg`、`RightLeg↔RightLeg`、`Index_L↔Index_L` … `Thumb_R↔Thumb_R`。不符则用该行 **Source Chain** 下拉改正。
     - 若出现 `metacarpal` 相关链被自动映射，把它的 **Source Chain 设为 `None`**（或回 Rig 里删掉该链）。
  4. **`Rotation Mode`**：16 条链全部从 `Interpolated` 改为 **`One to One`**。
     - 作用：目标链每根骨一一复制源链对应骨的旋转，避免旋转被分摊到 twist 骨造成手臂扭曲，也避免手指旋转被摊薄。
  5. **`Translation Mode`**：16 条链全部显式设为 **`None`**。逐条展开（点行首三角或 Ctrl+点击该行）确认，不要只看列表默认值。
     - 作用：不搬运源的骨骼长度与偏移。设为 `One to One` 时，Mixamo 的指节间距会覆盖 Manny 的指节间距 → 手指被压扁、手掌塌陷、手腕折断（对应 `F001`、`F006`）。
     - 该分组在部分版本 UI 里名为 `Translation`，按同名项设即可。
  6. 汇总成一张表逐行打勾（**这张表是本步的唯一验收标准**）：

     | Target Chain | Rotation Mode | Translation Mode |
     |---|---|---|
     | `Spine` / `Head` | `One to One` | `None` |
     | `LeftArm` / `RightArm` | `One to One` | `None` |
     | `LeftLeg` / `RightLeg` | `One to One` | `None` |
     | `Index/Middle/Ring/Pinky/Thumb` × `_L/_R`（10 条） | `One to One` | `None` |

  7. `Ctrl+S`。

- **验收门 G-C（映射门）** —— 三条全过才进 S008：

  | 检查项 | 通过标准 |
  |---|---|
  | 行数 | 16 行，无空 Source（`metacarpal` 行除外，应为 `None`） |
  | Rotation Mode | 16 行全 `One to One` |
  | Translation Mode | 16 行全 `None` |

### S008 — 对齐 Retarget Pose（含手指与掌骨，关键步）
- **目的**：把 Manny 的基准姿势调到与 YBot 的 T-Pose 一致——**这是"手指能不能伸直"的唯一决定点**。
- **操作**：
  1. 点视口左上角 **`Running Retarget`** → 切到 **`Editing Retarget Pose`**（视口蓝边）。此时视口不播放动画，显示两边各自的**基准姿势**。
  2. 左侧 `Hierarchy` 点选 **Target** 标签（只改目标，不动源）。
  3. 点 **`Auto Align All Bones`**。
     - 此刻 16 条链都已存在，所以**手指也会一起被对齐**（这正是 v1 缺失的一步）。
     - 若担心覆盖已调好的手臂/脚：也可只多选两侧手指骨（搜 `index`、`middle`、`ring`、`pinky`、`thumb`），执行选中版对齐（工具栏或右键菜单中的 `Auto Align Selected Bones`）。找不到该入口就整体对齐后，再重做第 6、7 步的手臂脚微调。
  4. **手指基准检查（本步第一个硬指标）**：对齐后，视口里 Manny 双手应呈 **五指平直张开、掌心朝下**，与 YBot 侧一致。
     - 仍内弯 → 说明对齐没吃到手指链。回 G-B / G-C 确认 10 条手指链存在且已映射，再回来重跑第 3 步。
  5. **掌骨摆正（本步第二个硬指标，v1 完全缺失）**：`Auto Align` 管不到掌骨，必须手动。
     - Hierarchy 搜 `metacarpal`，逐个点选 `index_metacarpal_l/r`、`middle_metacarpal_l/r`、`ring_metacarpal_l/r`、`pinky_metacarpal_l/r`、`thumb_metacarpal_l/r`（共 10 根）。
     - 视口按 **`R`** 显示旋转手柄，把掌骨转到与 YBot 对应指根方向一致，直到**掌心完全摊平、指根没有内收勾角**。
     - 判定标准：从手背方向看，五指的根节应与掌骨连成一条直线，不出现"先向下折再向前"的折角。
  6. **修手臂**：Hierarchy 搜 `upperarm`，点选 `upperarm_l`，视口按 **`R`** 抬到与 YBot `LeftArm` 方向一致；`upperarm_r` 同样。必要时微调 `lowerarm_l/r`、`hand_l/r`，让两角色 frame 0 的手部位空间重合。
  7. **修脚**：Hierarchy 搜 `foot`，点选 `foot_l`，用 `R` 手柄把脚掌转到平贴地面、方向与 YBot 一致；`foot_r` 同样。脚趾翘则搜 `ball` 微调 `ball_l/r`。
     - 判定标准：脚底平贴地面。不使用 `Reset Selected Bone and Its Children`（会把脚复位到竖直参考姿势）。
  8. 检查脊柱、头部直立，歪则用 `R` 调正。
  9. 点姿势面板 **`Save`**（或 `Ctrl+S`）保存到当前 `RetargetPose_T`。
     - **保存前必须确认第 4、5 条已通过**，否则弯手型会被写进 pose，后面所有动画继承这个错。
  10. 点左上角按钮切回 **`Running Retarget`**，播放 `Fighting_Idle` 确认手臂方向、手位、脚掌平放与 YBot 一致。

- **验收门 G-D（姿势门）** —— 五条全过才进阶段四。建议截图存档，便于后续对比：

  | 检查项 | 通过标准 |
  |---|---|
  | 手指 | 基准姿势下五指平直张开；播放时能伸直也能握拳 |
  | 掌骨 | 掌心摊平，指根无固定内收角 |
  | 手臂 | frame 0 手位与 YBot 空间重合，手肘不翻折 |
  | 脚 | 脚底平贴地面，方向与 YBot 一致 |
  | 躯干 | 脊柱直立、头不歪、无整体旋转偏差 |

> **此门之后若再新增任何链（道具、披风、表情），必须回到 S008 重跑 `Auto Align` 并重新 `Save`。**

---

## 阶段四：专项配置（S009–S010）

### S009 — 脚部 IK（防止特定动作帧脚穿地）
- **目的**：FK 逐帧复制旋转会让脚在大幅动作帧穿进地面；脚部 IK 用 Goal 锁定每帧脚位置，消除穿模。
- **结构规则**：一个 Limb IK Solver = 一个根骨 + 一个 Goal，只驱动一条腿。两条腿建**两个独立 Solver**（左：Root `thigh_l` + Goal 左脚；右：Root `thigh_r` + Goal 右脚）。

  **第一部分：`IK_Manny` 建两个 Solver 与 Goal**

  1. 双击打开 `IK_Manny`。Solver Stack 若有 `Solver Missing`，点右侧垃圾桶清空。
  2. Solver Stack 点 **`Add New Solver`** → **`Limb IK`**（得到 `1-Limb IK`）。
  3. 选中 `1-Limb IK` → Hierarchy 搜 `foot` → 右键 `foot_l` → **`New IK Goal`**（Ctrl+N）→ 弹窗选 **`Assign Goal`**。
  4. 保持选中 `1-Limb IK` → Hierarchy 点选 `thigh_l` → 右键 → **`Set Start Bone on Selected Solver`** → Details 的 `Root Bone` 变为 `thigh_l`。
  5. 选中该 Goal → Details 的 **Goal Name** 改为 **`LeftFootIK`**。
  6. Solver Stack 再点 **`Add New Solver`** → **`Limb IK`**（得到 `2-Limb IK`）。
  7. 选中 `2-Limb IK` → 右键 `foot_r` → `New IK Goal` → `Assign Goal`。
  8. 保持选中 `2-Limb IK` → 点选 `thigh_r` → 右键 → `Set Start Bone on Selected Solver` → Root 变为 `thigh_r`。
  9. 选中该 Goal → Goal Name 改为 **`RightFootIK`**。
  10. 核对 IK Retargeting 链列表 `LeftLeg` / `RightLeg` 行的 IK Goal 栏显示这两个 Goal；`Ctrl+S`。

  **第二部分：`IK_YBot` 建两个 Solver 与 Goal**

  11. 双击打开 `IK_YBot` → Solver Stack 点 `Add New Solver` → `Limb IK`。
  12. 选中该 Solver → Hierarchy 搜 `foot` → 右键 `mixamorig:LeftFoot` → `New IK Goal` → `Assign Goal`。
  13. 保持选中该 Solver → 点选 `mixamorig:LeftUpLeg` → 右键 → `Set Start Bone on Selected Solver` → Goal 改名 **`LeftFootIK`**。
  14. Solver Stack 再点 `Add New Solver` → `Limb IK` → 选中它 → 右键 `mixamorig:RightFoot` → `New IK Goal` → `Assign Goal`。
  15. 保持选中第 2 个 Solver → 点选 `mixamorig:RightUpLeg` → 右键 → `Set Start Bone on Selected Solver` → Goal 改名 **`RightFootIK`**。
  16. 两侧 Goal 名一致（`LeftFootIK` / `RightFootIK`）；`Ctrl+S`。

  **第三部分：Retargeter 里启用 IK**

  17. 回 `IRT_YBotToManny` → Op Stack 点 **`Add New Op`** → 添加 **`Run IK Rig`**，放在 `FK Chains` 下方。
  18. 选中 **`FK Chains`** → Details 链映射表点选 **`LeftLeg`** 行 → 展开下方 **IK Settings / IK** 分组设置：

      | 属性 | 设为 |
      |---|---|
      | `Enable IK` | 勾选 |
      | `Blend to Source` | `1`（IK Goal 跟随源脚位置） |
      | `Affected by IK Warping` | 不勾选 |

  19. 对 **`RightLeg`** 行同样设置。
  20. `Ctrl+S`。切回 `Running Retarget`，播放 `Standing_Melee_Attack_Downward`、`Drop_Kick` 确认脚不再穿地。轻微穿地/浮空时微调对应 Goal 的 **Static Offset Z**（陷地调正、浮空调负）。

### S010 — 手指专项验收与修复（v2 重写：本步不再建链）
- **目的**：v1 在这里建手指链，导致链晚于对齐；v2 手指链已在 S004/S005 建好。**本步只做判定与修复**，把"手指弯曲"这类问题在导出前彻底清零。
- **前置**：G-B、G-C、G-D 三扇门已全部通过。

  **第一步：三秒判定法（先分清是配置问题还是动画本身）**

  1. 在 `IRT_YBotToManny` 的 Asset Browser 双击当前怀疑的动作（例如 `Fighting_Idle`），播放到同一帧并暂停。
  2. 视口里左右两侧同时存在：**左 = 源 YBot，右 = 目标 Manny**（未并排时用 Asset Settings 的 `Target Actor Offset` 拉开距离）。
  3. 对比同一只手：

     | 观察结果 | 结论 | 处置 |
     |---|---|---|
     | 源**伸直**、目标**弯曲** | 重定向配置问题 | 走第二步 A / B / C |
     | 源**弯曲**（半握拳 / 指点）、目标**同样弯曲** | **动画本身如此**，跟随正确 | 不用改，直接进 S011 |
     | 源弯曲、目标弯得更厉害或更僵 | 基准叠加了额外弯角 | 走第二步 A |
     | 目标手指完全不动 | 链未映射 | 回 G-C，走第二步 B |

     > Mixamo 的格斗待机、出拳、抓握类动作用**半握拳**是正常的。截图里"食指前伸、其余三指勾曲"这种指点/抓握手势，很可能就是源动画本身——**先做这一步，别急着改配置**。

  **第二步：按判定结果修复**

  - **A. 基准姿势未对齐（最常见）**
    1. 回 `IRT_YBotToManny` → `Editing Retarget Pose` → `Target` 标签。
    2. 确认 10 条手指链都在（Hierarchy 搜 `index_01_l` 能看到链高亮）。
    3. 重跑 `Auto Align All Bones`，再手动摆正 10 根 `metacarpal`。
    4. `Save` 保存 pose。
  - **B. 映射或模式不对**
    1. `FK Chains` → 确认 10 行手指链 Source Chain 非 `None`。
    2. `Rotation Mode` = `One to One`，`Translation Mode` = `None`（逐行确认，别信默认值）。
  - **C. 掌骨把指根顶弯**
    1. `Editing Retarget Pose` → `Target` → 选 `*_metacarpal_l/r`（10 根）。
    2. `R` 手柄摊平掌心；`Save`。
  - **D. 确认是动画本身**（第一步判定表第 2 行）
    1. 不改配置。若业务上确实需要"手伸直"的表现，在 S013 的蒙太奇里用 `Layered Blend` 或手部 Curve 修正，不要动重定向。

  **第三步：改完必须重导（强制提醒）**

  只要动过 Retarget Pose 或任何 Mode，**已经导出的 `Manny_*` 动画全部是旧的**。游戏里看到的仍然是旧弯手指，必须回 S012 重新导出该批动画，否则白改。

  快速自查：`Anims_Manny` 里资产的 `Date Modified` 必须晚于 `IRT_YBotToManny` 的修改时间。

---

## 阶段五：验证、导出与接入（S011–S014）

### S011 — 预览验证
- **目的**：导出前确认所有动作正常，避免 37 个动画集体返工。
- **操作**：Asset Browser 依次双击播放，逐项核对：

  | 动作 | 检查点 |
  |---|---|
  | `Fighting_Idle` | 静态手不扭、脚掌平放、无整体漂移 |
  | 任一走路动作 | 脚不过度穿地/浮空 |
  | `Punch_Combo` / `Hook_3` | 快速挥臂不抖、**握拳时手指闭合、张开帧能伸直** |
  | `Drop_Kick` | 大幅腿部动作脚不插地 |
  | `Great_Sword_High_Spin_Attack` | 手臂过顶手腕不翻折 |
  | `Sword_And_Shield_Block` | 持械静态姿势手部自然 |

  手法：手部无翻折/袖口拧麻花；**手指在展开帧与握拳帧之间有明显开合差异**；脚掌基本平贴；角色无整体漂移；肩部不穿模。

- **验收门 G-E（导出前门）**：

  | 检查项 | 通过标准 |
  |---|---|
  | 抽查覆盖率 | 至少 6 个动作，含 1 个过顶、1 个握拳、1 个大踢腿 |
  | 手指 | 握拳动作确实握上，展开动作确实张开 |
  | 脚 | 无穿地、无整体浮空 |
  | 姿态 | 无手腕翻折、无肩部穿模 |

### S012 — 批量导出到 Manny 骨架
- **目的**：37 个动画批量转成 Manny 骨架可播的 Animation Sequence。
- **操作**：
  1. 单个试导：`Anims_YBot` 选 `Fighting_Idle` → 右键 → **`Retarget Animation Assets`** → Retargeter 选 `IRT_YBotToManny` → **Export Animations** → 目录 `Anims_Manny/Unarmed`，命名 `Manny_Fighting_Idle`。
  2. 双击新资产，确认 **Skeleton = `SK_Mannequin`**，播放正常。
  3. 按目录批量导出，每批走右键 `Retarget Animation Assets` → `IRT_YBotToManny` → Export：

     | 动作类别 | 源目录 / 关键资产 | 导出目录 | 规范命名 | 说明 |
     |---|---|---|---|---|
     | `空手招式` | `空手/` | `Content/Combat/Animations/Unarmed` | `AM_Unarmed_*` / `MM_*` | 拳击、飞踢、受击硬直、格挡 |
     | `单手剑步态与招式` | `单手/`（含 `Sword And Shield` 系列） | `Content/Combat/Animations/Sword` | `MM_Sword_And_Shield_*` | 包含 Walk / Run / Idle_4 及三连斩、刺击蒙太奇 |
     | `双手大剑步态与招式`| `双手/`（含 `Great Sword` 系列） | `Content/Combat/Animations/GreatSword` | `MM_Great_Sword_*` | 包含 Walk / Run / Idle 及三连斩、跳劈、旋风斩 |
     | `潜行步态与姿态` | `潜行/`（Crouch 系列） | `Content/Combat/Animations/Crouch` | `MM_Crouch_*` | 包含纯空手俯身前行 `MM_Sneaking_Forward`（现行主步态，1.07x）、旧步态 `MM_Crouched_Walking_2`（保留未用）、半蹲静止 `MM_Crouch_Idle`，以及姿态过渡蒙太奇 |
     | `NPC剧情演出手势` | `09-gestures/` | `Content/Combat/Animations/Gestures` | `MM_*_Gesture` / `MM_Talking` 等 | 包含交谈、点头赞许、挥手驱赶、引路、抱头恐慌、躬身行礼 6 套表演手势 |

     - **重新导出时勾选 `Overwrite Existing Files`**，否则会生成 `Manny_Fighting_Idle_1` 这类副本，游戏引用的还是旧的弯手指版本。
  4. 核对总数约 50+（含新增 Locomotion 与姿态序列），抽检 3 个（含过顶动作与持械步态）；`Ctrl+S`。
  5. **本步是修完 S010 后的必做项**：只要 S008 / S010 动过 pose，就必须整批重导，不能只重导一个。

### S013 — 接入战斗系统
- **目的**：让战斗逻辑播放新动画并对齐伤害判定。
- **操作**：
  1. `Anims_Manny` 右键需要的 `Manny_*` → **Create → Anim Montage**，命名如 `AM_Mixamo_Hook`。
  2. 每个 Montage 的 **Slot** 设为 `UpperBody`，与现有战斗 Montage 一致。
  3. 打开 `Content/Combat/Data/DA_MannyCombat.uasset` 核对：

     | 数据项 | 调整依据 |
     |---|---|
     | 攻击窗口时间 | 与新动作时长匹配 |
     | 踢击插槽 | `foot_r` / `ball_r` |
     | `bIsKickAttack` | 踢击类动作勾选 |

  4. 详细战斗配置见 [../06_类魂战斗与纯徒手配置指南.md](../06_类魂战斗与纯徒手配置指南.md)。
  5. **若 S010 后重导过动画**：同名 Montage 会自动引用新序列，但要打开确认 Slot 与 Notify 未被重置。

### S014 — 竞技场实测与提交
- **目的**：实机验证并固化成果。
- **操作**：
  1. 双击 `Run_Combat_Arena.bat` 启动 `L_CombatArena`，试打三段连招，观察动作、**手部手指开合**、武器、脚部。
  2. 需自动截图时启动命令追加 `-cwcombatprobe`，截图到 `Saved/Screenshots/WindowsEditor/Probe_0*.png`。
  3. `git status` → `git add` → `git commit -m "feat(anim): retarget Mixamo YBot animations to Manny"`。
  4. 回滚：`git checkout -- <文件>`；重定向成果都在 `_ThirdParty/MixamoRetarget`。

---

## 附录 A：故障速查（F001–F012）

> 报问题时先报 `F0xx`，再报所在 S 步。每条都给出"一眼确认"的方法。

| 编号 | 症状 | 根因 | 修法 | 相关步 |
|---|---|---|---|---|
| **F001** | **手指始终弯曲**：握不成拳也伸不直，持续半勾 | ① 手指链晚于 `Auto Align` 建立，基准没对齐；② 掌骨未摆正；③ `Translation Mode` 非 `None` | 依序：先做 S010 第一步判定（排除源动画本身）→ 重跑 S008 第 3–5 步 → 核 S007 第 5 条 | S004/S005 → S008 → S007 |
| F002 | 握拳动作时手指完全不动 | 10 条手指链未映射，或 `Source Chain = None` | G-C 门复查，逐行补 Source | S007 |
| F003 | 手掌塌陷、指节错位一节 | 掌骨 `metacarpal` 被混进链，整条链错位 | 重建该指链，从 `_01` 起选；见 S005 第 5 条 | S005 |
| F004 | 手腕向内翻折折断 | `Rotation Mode` 仍为 `Interpolated`，或手臂链含 twist 骨 | 改 `One to One`；剔 twist 骨 | S005 / S007 |
| F005 | 手臂拧麻花、袖口旋转 | twist 骨进了 `LeftArm` / `RightArm` 链 | 重建手臂链，只选主链 4 根 | S005 |
| F006 | 手指被拉长/压短、比例失真 | `Translation Mode` 非 `None`，搬了源骨长 | 16 行全设 `None` | S007 |
| F007 | 特定动作帧脚穿地/浮空 | 未启用脚部 IK，或 Goal 未配对 | 走完 S009 三部分；微调 `Static Offset Z` | S009 |
| F008 | 角色整体漂移、朝向偏 90° | Retarget Pose 未对齐，或 `Pelvis Motion` 缺失 | 重跑 S008；确认 Op Stack 有 `Pelvis Motion` | S006 / S008 |
| F009 | 改完配置，游戏里手指还是弯的 | 没重导，游戏引用的仍是旧烘焙结果 | 回 S012 勾 `Overwrite Existing Files` 整批重导 | S012 |
| F010 | 预览正常、进游戏动作不对 | 蒙太奇 Slot / 骨架 / 数据资产引用错 | 核 `Skeleton = SK_Mannequin`、Slot = `UpperBody` | S013 |
| F011 | `Auto Align` 后手臂又歪了 | 对齐覆盖了之前的 S008 手调 | 重做 S008 第 6–8 步（手臂/脚微调） | S008 |
| F012 | 只有一只手正常，另一只弯/不动 | 单侧链缺失，或 `_L/_R` 命名不对称 | 回 G-B，补建缺失侧链并重新映射 | S004 / S005 |
| **F013** | **持械或潜行移动时角色 45° 倾斜、双脚锁死钉在地面、下肢严重拉伸变形（橡皮人）** | 官方动画蓝图底层接入了 `CR_Mannequin_FootIK` (ControlRig)。Mixamo 重定向出的步态动画原生缺失 `ik_foot_root`/`ik_foot_l`/`ik_foot_r` 骨骼曲线，ControlRig 采样失败时强制将双脚锁定至世界原点 (0,0,0)，拉扯骨盆与双脚 | 为持械与潜行构建变体动画蓝图（`ABP_Sword`、`ABP_GreatSword`、`ABP_Crouch`），在 AnimGraph 中彻底旁路（Bypass）`ControlRig` 节点，使混合空间直通 DefaultSlot / Output Pose | S013 |

**通用排查顺序**（任何"某部位不对"都按这个走，能省 80% 时间）：

```text
1. 源侧对不对？  → 源动画本身如此   → 不是 bug，停
2. 链在不在？    → G-B（数量 / 命名 / 干净度）
3. 映射通不通？  → G-C（Source 非 None / 两种 Mode）
4. 基准齐不齐？  → G-D（Editing Retarget Pose 下对比两侧）
5. 导出了吗？    → 改完是否重跑 S012
```

---

## 附录 B：验收门总表

| 门 | 位置 | 一句话标准 | 不过关的典型后果 |
|---|---|---|---|
| G-A | S003 后 | 源骨架 66 骨、每指 4 节、T-Pose 五指平直 | 后面所有链配对全错 |
| G-B | S005 后 | 两 Rig 各 16 条同名链，无掌骨/twist/末端骨 | 掌骨塌陷、手臂麻花 |
| G-C | S007 后 | 16 行 Source 齐全，Rotation=`One to One`，Translation=`None` | 手指弯、手被压扁 |
| G-D | S008 后 | 基准姿势手平直、掌摊平、脚贴地、躯干直立 | 全部动画继承错基准 |
| G-E | S011 后 | 6 个抽查动作手能开合、脚不穿地 | 37 个动画集体返工 |

---

## 附录 C：术语对照

| 本文用词 | UE 界面英文 | 含义 |
|---|---|---|
| 基准姿势 | `Retarget Pose` | 重定向比对的"起算姿势"，可编辑可保存（如 `RetargetPose_T`） |
| 绑定姿势 | `Ref Pose` / `Reference Pose` | 骨架自带姿势，改它会破坏蒙皮，不要动 |
| 链 | `Chain` / `Retarget Chain` | 一串父子骨 + 起止骨 + 命名，是映射与配置的最小单元 |
| 旋转模式 | `Rotation Mode` | `One to One`（逐骨一一复制）/ `Interpolated`（按链摊分）/ `None` |
| 位移模式 | `Translation Mode` | 是否搬运骨骼长度偏移；本项目一律 `None` |
| 掌骨 | `metacarpal` | Manny 比 Mixamo 多的一节，位于指骨之前，不进链 |
| 扭转骨 | `twist` | 用于分摊前臂/大腿扭转的辅助骨，不进链 |
| 对齐 | `Auto Align All Bones` | 只对"已映射链内"的骨骼生效 |

---

## 附录 D：修订记录

| 版本 | 日期 | 变更 | 触发原因 |
|---|---|---|---|
| v1 | 2026-11-16 | 14 步初版：`Auto Align`（S008）排在手指建链（S010）之前 | —— |
| v2 | 2026-11-16 | ① 手指链前移到 S004/S005，与身体链一次建齐；② S007 强制 `Translation Mode = None`；③ S008 新增掌骨手动摆正与手指基准检查；④ S010 改为"验收与修复"并加入三秒判定法；⑤ 新增 G-A~G-E 五道验收门；⑥ 新增 F001–F012 故障速查；⑦ S012 强调 `Overwrite` 与整批重导 | 按 v1 执行后手指持续弯曲，定位为"链晚于对齐 + 未设 Translation Mode + 掌骨未对齐"三重叠加 |
| v3 | 2026-11-21 | ① S012 资产表增补单手剑、双手大剑与潜行多向 Locomotion 步态、`MM_Crouch_Idle` 纯静止待机与 `MM_Stand_To_Crouch`/`MM_Crouch_To_Stand` 姿态过渡资产清单；② 附录 A 收录 F013，彻底剖析 Mixamo 步态缺少 IK 曲线导致 ControlRig FootIK 骨骼拉伸 45° 倾斜与双脚锁死根因，确立变体动画蓝图 Bypass ControlRig 规约 | 闭环持械与潜行步态接入、解决下半身拉伸严重畸变 |
| v4 | 2026-11-22 | ① 增补 6 套 NPC 表演手势重定向记录（`Content/Combat/Animations/Gestures/`，含交谈、点头、驱赶、引路、恐慌、行礼）；② 纠正潜行移动步态资产绑定（纯空手自然行走姿态 `MM_Crouched_Walking_2`）；③ 联动《客户端架构演进与大厂求职战略纲要.md》与纯徒手格斗基线锁定 | 丰富 NPC 剧情演出并彻底消除潜行持枪姿态违和感 |
