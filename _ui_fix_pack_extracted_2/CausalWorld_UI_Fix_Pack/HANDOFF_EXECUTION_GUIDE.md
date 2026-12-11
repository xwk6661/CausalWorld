# CausalWorld · 2D UI/HUD 综合修复执行手册（Agent 交接包）

> **适用基线**：`xwk6661/CausalWorld` commit `131e2e9`（2026-12-11，`feat(blackriver): add 2D UI kit, material refresh and gameplay tuning pass`）
> **修复目标**：一次性根治当前实机截图中暴露的四类核心 UI 缺陷：
> 1. **边界缺失与畸变**：`UI_Panel_ModalGold/Blue` 右侧金边被裁丢、`UI_Panel_HeaderBanner` 左端孤立尖刺、`UI_Card_DialogueNormal/Hover` 左侧画死凹槽与 96px 畸形边距；
> 2. **贴图压黑（Tint 误用）**：多处 `DrawUIKitBrush(..., BgCol/SubPanelBg/CardBg/SlotBg)` 将旧版 2%~5% 亮度的深色底色当成乘色传入，把原本带哑金边框的贴图整体压成黑块；
> 3. **进度条吞边 & 文本/元素重叠**：`DrawUIKitBar` 满血/满耐力时填充层盖死金框；底部提示文字压在底部金边上；页签与右上按钮撞角饰；`[Perception≥30]` 等检定标签文字溢出固定宽度框；
> 4. **新旧样式混用**：角色档案中/右栏底板、SPECIAL 卡片、`+提升` 按钮、点数徽章、声誉框、技能条、对话正文区与右上按钮、读档浏览器等仍混用旧式扁平 `DrawRect`。

---

## 一、压缩包目录结构

```text
CausalWorld_UI_Fix_Pack/
├── HANDOFF_EXECUTION_GUIDE.md          # 本文档（供 Agent 逐步执行与验收）
├── preview/
│   └── SymFix_BeforeAfter.png          # 6 件关键切图修复前后可视化对比图
├── patch/
│   └── causalworld_ui_fix.patch        # 针对基线 131e2e9 的源码与脚本 git diff（不含二进制 PNG）
└── files/                              # 可直接覆盖到项目根目录的完整文件（含已修好的 24 件 PNG）
    ├── ArtSource/UI/BlackRiver/...     # 24 件已对称重构/提亮/镂空的 PNG
    ├── Scripts/
    │   ├── rebuild_uikit_chrome.py     # 新增：结构件对称重构、条槽镂空与自动质检脚本
    │   └── gen_uikit_table.py          # 更新：对称重构后的九宫格安全边距表
    └── Source/CausalWorld/
        ├── Public/UI/CWUITheme.h       # 新增：黑曜石+哑金统一色板 + FCWModalChromeLayout 安全区盒模型
        ├── Public/Core/CWHUD.h         # 更新：DrawUIKitBrush(MaxCornerPx) + DrawUIKitTagPill
        └── Private/
            ├── Core/CWHUD.cpp          # 更新：9-Slice 角块上限、DrawUIKitBar 镂空顶层叠框、TagPill 动态测宽
            ├── UI/CWUIKitTable.inl     # 重新生成的 149 条 C++ 常量表
            └── Core/HUD/
                ├── CWHUDCharacterSheetOverlay.cpp  # 清理非回退 DrawRect、修 SubPanelBg 压黑、统一安全区与色板
                ├── CWHUDDialogueOverlay.cpp        # 修 CardBg 压黑、正文/右上按钮换皮、头像居中、动态 TagPill
                ├── CWHUDPauseOverlay.cpp           # 修按钮/存档行压黑、安全区防底部穿字、读档窗与返回钮换皮
                └── CWHUDInventoryOverlay.cpp       # 修 SlotBg 压黑 Tint
```

---

## 二、逐项改动说明（供 Agent 核对上下文）

| 层面 | 文件 | 核心改动 | 解决的实机问题 |
| :--- | :--- | :--- | :--- |
| **素材对称与镂空** | `Scripts/rebuild_uikit_chrome.py` | ① `UI_Panel_ModalGold/Blue` 水平/上下对称重建补回右金边；② `HeaderBanner` 裁去左端孤立尖刺并对称化；③ `Card_DialogueNormal/Hover` 抹平左侧画死凹槽（Hover 仅保留左 5px 哑金亮条）；④ `UI_Bar_TrackFrame` 内腔镂空（Alpha=0）；⑤ 统一提亮暖金边线并自动备份原图至 `_before_symfix/` | 消除右边框缺失、左上突刺、卡片凹槽拉歪、黑底糊边、满血吞框 |
| **九宫格边距** | `Scripts/gen_uikit_table.py` → `CWUIKitTable.inl` | 清理 `UI_Card_DialogueNormal/Hover` 畸形的 `96px` 左边距，统一为 `(24, 14, 24, 14)`；校准主模态框 `(36,36,36,36)`、横幅 `(20,12,20,12)`、条槽 `(32,16,32,16)` | 消除对话卡拉伸成梭形、横幅与按钮比例失衡 |
| **主题与安全区** | `Public/UI/CWUITheme.h`（新增） | 定义 `SpriteNormal`/`SpriteHover`（明确区分乘色与回退底色）、收敛黑曜石哑金色板（替换刺眼亮粉/亮薄荷绿）、新增 `FCWModalChromeLayout::Build()` 自动切分 `Banner / Content / Footer` 安全区 | 消除底部提示压金边、页签撞角饰、全项目配色割裂 |
| **HUD 核心绘制** | `Public/Core/CWHUD.h`、`Private/Core/CWHUD.cpp` | ① `DrawUIKitBrush` 新增 `MaxCornerPx` 限制角块视觉像素（宽屏大窗与窄菜单边框厚度一致）；② `DrawUIKitBar` 改为「暗腔底 → 填充层 → 顶层叠镂空 `TrackFrame`」；③ 新增 `DrawUIKitTagPill` 按 `GetTextSize` 动态测宽并右对齐 | 解决窄窗粗角、满血吞金边、`[Perception≥30]` 溢出右边界 |
| **角色档案** | `CWHUDCharacterSheetOverlay.cpp` | 修复 `UI_Panel_SubContainer` 传 `SubPanelBg` 压黑 Bug；中/右栏补 `UI_Panel_SubContainer`、SPECIAL 卡补 `UI_Row_ListCard`、`+提升` 换 `UI_Btn_ActionPositive`、点数角标走 `DrawUIKitTagPill`、声誉框换 `UI_Box_InfoCyan/AlertRed`、技能条走 `DrawUIKitBar`、徽章移至名字右侧、底部提示进 `FooterY` | 彻底消除角色档案左/中/右三栏新旧混用与底部穿字 |
| **对话弹窗** | `CWHUDDialogueOverlay.cpp` | 修复对话卡传 `CardBg` 压黑 Bug；正文区换 `UI_Panel_SubContainer`；`[记录]`/`[离开]` 换 `UI_Btn_Primary*`/`Danger*` 并对齐 `HeaderRightX`；头像垂直居中于横幅不压底线；右侧检定标签改用 `DrawUIKitTagPill` | 消除卡片黑糊、右上旧式扁平按钮、头像压线、标签溢框 |
| **暂停与存读档** | `CWHUDPauseOverlay.cpp` | 修复 8 个主菜单按钮及存/读档行传 `BgCol/CardBg` 压黑 Bug；`按 [Esc] 返回游戏` 与返回主菜单按钮退入安全区；读档浏览器接入 `UI_Panel_ModalBlue`、`UI_Panel_HeaderBanner` 及读/删/返按钮皮肤 | 消除菜单按钮全黑、底部提示压金边、读档界面纯白盒 |
| **随身行囊** | `CWHUDInventoryOverlay.cpp` | 修复背包槽位 `DrawUIKitBrush(SlotAsset, ..., SlotBg)` 压黑 Bug，改为 `FLinearColor::White` / 选中高光乘色 | 恢复背包格金框质感 |

---

## 三、Agent 标准执行步骤（Windows / UE 5.6）

> **前置检查**：先在项目根目录确认当前分支干净（建议新建分支 `git checkout -b fix/ui-kit-polish` 以便随时回滚）。

### Step 1：应用代码与修复后的切图文件

**方式 A（推荐，直接覆盖 `files/`，一步到位包含 24 件已修复 PNG + 全部源码与脚本）：**
将压缩包内 `files/` 目录下的 `ArtSource/`、`Scripts/`、`Source/` 整体复制覆盖到项目根目录。

**方式 B（仅应用文本补丁 + 本地重跑切图脚本）：**
```bat
git apply path\to\patch\causalworld_ui_fix.patch
python Scripts\rebuild_uikit_chrome.py
python Scripts\gen_uikit_table.py
```
> 若执行 `rebuild_uikit_chrome.py`，脚本会自动备份原图到 `ArtSource/UI/BlackRiver/_before_symfix/`，并输出对称质检结果（`PASS=21, WARN=3` 为预期，3 个 `WARN` 仅因页签本身上宽下平的梯形造型，左右对称度均为 `0.000`）。

### Step 2：无头重新导入修改后的 24 件 UI 贴图到 UE5

> **必须执行！** 仅替换 `ArtSource/` 下的 PNG 不会自动更新 `Content/UI/BlackRiver/*.uasset`，必须运行无头导入脚本：

```bat
cd /d <你的CausalWorld工程根目录>
UnrealEditor-Cmd.exe CausalWorld.uproject -run=pythonscript ^
    -script="Scripts/import_blackriver_ui.py" -nullrhi -unattended -nosplash
```
确认日志末尾输出 `导入完成 成功=184 失败=0`（或无失败项）。

### Step 3：清理并全量编译（遵守项目构建铁律）

> 根据项目文档 `06_2D素材切图与HUD接入.md` 第六章记录，本机 UBT 增量编译易报 `error code 5`，需按「先清后建」执行：

```bat
cd /d <你的CausalWorld工程根目录>
Scripts\rename_dll_and_build.bat
```
（若脚本未包含 `-Clean`，请先执行 UBT `-Clean` 再构建 `CausalWorldEditor Win64 Development`。）

### Step 4：运行 11 机位视觉探针截图验收

> **注意**：必须在工程根目录 `cd /d` 并带 `-unattended` 启动，避免 GUI 模态框阻塞：

```bat
cd /d <你的CausalWorld工程根目录>
UnrealEditor-Cmd.exe CausalWorld.uproject /Game/Maps/L_BlackRiverTrade -game -windowed ^
    -ResX=1280 -ResY=720 -cwsceneprobe -cwsceneprobeexit -unattended
```

---

## 四、逐项验收清单（目检 `Saved/Screenshots/WindowsEditor/BlackRiver_*.png`）

- [ ] **外框四边完整对称**：对话窗、暂停菜单、角色档案、行囊、存读档浏览器的左右与上下金边全部清晰闭合，无右侧缺边、无左上孤立尖刺。
- [ ] **无黑块压暗**：暂停菜单 8 个按钮、对话选项卡片、角色档案三栏底板、背包槽位均清晰呈现黑曜石底 + 哑金描边，不再糊成纯黑块。
- [ ] **进度条不吞边**：角色档案左侧 HP / AP 满格时，外层金框依然清晰可见；色彩为收敛的暗朱红/苔藓绿/琥珀金。
- [ ] **零重叠与零溢出**：
  - 暂停菜单底部 `按 [Esc] 返回游戏` 与角色档案底部提示文字均在底金边上方留出清晰净空；
  - 对话窗头像居中于顶栏不压线，右上 `[记录]`/`[离开]` 为新按钮皮肤且不压右角；
  - 对话选项右侧 `[Perception≥30]` 完整包在胶囊标签内，不越界；
  - 角色档案左上激活页签不撞外框折角，主角头像肩部不被徽章遮挡。
- [ ] **新旧样式统一**：角色档案左/中/右三栏全部使用 `UI_Panel_SubContainer` + `UI_Row_ListCard` + `UI_Btn_ActionPositive` + `UI_Pill_Tag` + `UI_Box_InfoCyan` + `DrawUIKitBar`，无遗留扁平色块。
- [ ] **回退开关可用**：运行期控制台输入 `cw.UI.Textures 0` 可无损切回白盒 HUD，`cw.UI.Textures 1` 恢复贴图。

---

## 五、后续可选延伸项（不在本次补丁内，按需安排）

1. **`CWHUDLootingOverlay.cpp` 补接 UIKit**：当前搜刮/扒窃面板仍是纯 `DrawRect`（0 处 `DrawUIKit`），可参照 `CWHUDPauseOverlay.cpp` 接入 `UI_Panel_ModalGold` + `UI_Row_ListCard` + `UI_Btn_*`。
2. **回滚方式**：
   - 贴图回滚：`python Scripts/rebuild_uikit_chrome.py --restore` 后重跑 `import_blackriver_ui.py`；
   - 代码回滚：`git checkout -- Source/ Scripts/` 或切回原分支。
