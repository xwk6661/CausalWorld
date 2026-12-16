# 06 · 《黑河商路》2D 素材切图与 HUD / 场景接入

> 台账口径：本文是 2D 素材从"源合图"到"引擎内实际生效"的唯一说明。
> 上游源目录：`E:\llmUsage\DevAsset\_source\art\CausalWorld`（只读，不改动）。

---

## 一、源素材盘点（16 张 2D 合图，逐张核对实际网格）

文档标称格网与生成图实测尺寸并不总一致（如 2D-01 实为 3061×1312、2D-06/07 实为 2048×2048 正方形），
因此**以实测像素等分**为切图基准，并用连通域分析兜住"AI 合图格内偏移"。

| 图集 | 实测尺寸 | 实际网格 | 有效格 | 内容核对结论 | 采用来源 |
| :--- | :--- | :--- | :--- | :--- | :--- |
| 2D-01 | 3061×1312 | 6×2 | 12 | 5 纹章 + 罗盘花 + 6 POI，色相与内容包 `CompassPOIs[].Color` 一致 | `[AB]` |
| 2D-02 | 2336×1752 | 4×3 | 12 | 11 物品 + 空钱袋，与 `ItemOntologies` 1:1 | `[AB]` |
| 2D-03 | 2496×1664 | 2×2 | 4 | 4 张横版羊皮纸，中央留白可用 | `[AB]` |
| 2D-04 | 2720×1530 | 5×3 | 13 | 13 头像齐备；**A 版肩部留白更足、无底边裁切**，B 版肩线贴边 | **A**（B 存档不采用） |
| 2D-05 | 2048×2048 | 6×6 | 35+1 | 35 材质 + 1 灰校准格；格间细黑线需内缩裁掉 | `[compiled-fullbatch]` |
| 2D-06 | 2048×2048 | 4×4 | 16 | 16 状态/潜行/视线/键帽图标完整 | `[AB]` |
| 2D-07 | 2048×2048 | 4×4 | 14 | 7 属性 + 7 技能，2 格空 | `[AB]` |
| 2D-08 | 2336×1752 | 4×3 | 12 | 8 情绪 + 4 任务徽记 | `[AB]` |
| 2D-09 | 2048×2048 | 单图 | 1 | 盾形纹章（桥/水波/车轮/双旗），零文字 | `[AB]` |
| 2D-10 | 2496×1664 | 3×2 | 6 | 6 圆窗地标徽章，模板统一 | `[AB]` |
| 2D-11 | 2720×1530 | 4×2 | 8 | 8 件框体/容器/分隔件，采用 `[subset]` 版（边框更规整） | `[subset]` |
| 2D-12 | 2720×1530 | 4×2 | 8 | 槽位 3 态 + 对话卡 2 态 + 列表行 + 红/青语义框 | `[compiled-fullbatch]` |
| 2D-13a | 2720×1530 | 4×3 | 12 | 按钮/页签/标签/滚动条套件（**滚动条轨+滑块同格、上下箭头同格，需二次拆分**） | `[subset]` |
| 2D-13b | 2720×1530 | 5×2 | 10 | 地图界面组件（青色描边风格，与本套黑曜石+哑金**不同源**） | `[45-B]`（备用） |
| 2D-14 | 2720×1530 | 4×3 | 12 | 罗盘槽/指针/条槽/填充条/**分段格满空同格**/浮窗/菱形/通知条/准星/3 态目标标 | `[compiled-complete]` |

**取舍登记**
* 2D-04 选 A 版：A 版人物肩部下方留 6–8% 透明边，缩到 44–68px 不切肩；B 版贴边裁切。
* 2D-11 只有 `[subset]` 版本在库（`[compiled-*]` 已不在源目录），A/B 决策收敛为"用现存版本"。
* 2D-13 两个文件**不是同一张的不同版本**：`[subset]` 是交互控件套件，`[45-B]` 是地图专项，分别落到 `Controls/` 与 `Map/`；后者当前**无挂载点**，按"无挂载点不排产"原则只入库不接入。

---

## 二、拆分策略：按"使用方式"而不是按"图集"拆分

源合图按**生成批次**组织，游戏侧却按**用途**消费。因此切图产物不再保留图集层级，改为 15 个功能目录，
并且区分三类产物：

| 类型 | 目录 | 消费方式 |
| :--- | :--- | :--- |
| 单件图标/头像/徽章 | `Factions/ POI/ Items/ Portraits/ Status/ Attributes/ Emotions/ Quests/ Landmarks/` | 单张贴图，等比缩放到设计尺寸（26/34/48/52/68px） |
| 九宫格组合件 | `Chrome/ Controls/ HUD/` | 贴图 + 像素边距（`nine_slice`），Canvas 侧 3×3 拉伸 |
| 成对/拆分件 | `HUD/`、`Controls/` | 条槽+填充条、轨+滑块、上/下箭头、分段格满/空 —— 原本画在同一格里，切图时二次拆分 |
| 场景材质 | `Textures/`（35 张） | 作为 `BaseTexture` 绑进 35 个 `MI_BlackRiver_*` 材质实例 |
| 组合成品 | `Composites/` | 肖像托框+黑曜体内腔、4 档稀有度色框（省掉运行期叠色） |

九宫格边距在切图时**自动探测定档并按短边 10.5% 对称化**（合图件均为对称斜切角，逐边"数线"会被斜切角带偏），
实测值写入清单，C++ 侧直接读表，不再手写数字。

**边距语义（踩过的坑）**：清单里存的是**源图像素**边距，绘制时先换算成 UV 比例再乘目标尺寸
（等价 UMG `Draw As: Box` 的 Margin 语义）。若直接把像素边距当目标像素用，128px 源图 14px 的角
画到 32×26 的热键方章上会把四周吃掉 87%，方章退化成菱形——首轮实机截图即由此暴露，已改为比例换算。

---

## 三、处理链（`Scripts/slice_blackriver_ui.py`）

1. **等分裁切**：按实测像素 / 网格，不用文档标称数值。
2. **连通域抠底**：从格边泛洪（容差 18 / 头像 14），**不按键值全局抠**——面板的深色内腔被金边包住，泛洪进不去，因此内腔得以保留。
3. **主导域过滤**：只保留面积 ≥ 最大连通域 25% 的部件，剔除被格线切进来的相邻格残片（实测修正了 2D-12/13/14 的格位偏移）。
4. **1px 去黑边 + 紧致裁剪 + 透明留白**，再按目标尺寸等比缩放（图标类方形化）。
5. **二次拆分**：滚动条按"金色滑块 vs 深色轨道"分色拆并补平轨道；箭头/分段格按连通域拆。
6. **九宫格边距探测** → 同时写入 `_catalog.json` 与 C++ 常量表。
7. 产物：`ArtSource/UI/BlackRiver/` 共 **184 件**（149 件 UI + 35 张材质）+ `_CATALOG.md` + `_Preview/`（8 张合成预览）。

预览图（`_Preview/Preview_01~06`）是在没有引擎的情况下用同一套九宫格算法合成的 1280×720 假屏，
用来在进引擎前验证边距与搭色；`Preview_07/08` 是接触表，用于逐件目检。

---

## 四、导入引擎

`Scripts/import_blackriver_ui.py`（无头 `UnrealEditor-Cmd -run=pythonscript`）：

* UI 类 → `/Game/UI/BlackRiver/<Folder>/<ID>`：`TextureGroup=UI`、`TC_EDITOR_ICON`（未压缩 RGBA，等价 UI 常用口径）、
  `MipGen=NoMipmaps`、`sRGB`、`NeverStream`；
* 材质类 → `/Game/Materials/Textures/BlackRiver/T_BlackRiver_*`：`TextureGroup=World`、`TC_DEFAULT`、保留 Mip。

`Scripts/gen_uikit_table.py` 把清单编译成 `Source/CausalWorld/Private/UI/CWUIKitTable.inl`
（149 条 `{ID, Folder, 九宫格 L/T/R/B}`），**杜绝手写路径拼串漂移**；清单是唯一真源。

---

## 五、C++ 侧接入

### 5.1 新增模块

| 文件 | 职责 |
| :--- | :--- |
| `Public/UI/CWUIKitSubsystem.h` / `Private/UI/CWUIKitSubsystem.cpp` | `Resolve(ID)` 懒加载+缓存（`UPROPERTY` GC 安全）、`GetNineSlice()`、缺图告警去重 |
| `Public/UI/CWUIKitMap.h` | 业务概念 → 素材 ID：派系/徽章字→纹章、NPCID→头像、ItemID→图标、`ECWEmotion`→情绪、QuestID→徽记、文书标题→羊皮纸、区域名→地标徽章、SPECIAL/技能键→图标 |
| `Private/UI/CWUIKitTable.inl` | 生成文件（勿手改） |
| `ACWHUD` 新增成员 | `UIKitTexture / HasUIKitTexture / DrawUIKitTexture / DrawUIKitBrush（九宫格）/ DrawUIKitIcon（等比内接）/ DrawUIKitBar（条槽+填充）` |

### 5.2 硬约定：素材缺失必须无损回退

所有接入点都写成 `if (!HUD->DrawUIKitXxx(...)) { …原有 DrawRect/DrawLine/DrawText… }`。
因此**没有导入素材的干净检出仍能完整游玩**，视觉退回到 v4.1 R2 的程序绘制白盒 HUD；
运行期还可 `cw.UI.Textures 0` 强制回退做 A/B 对照。

### 5.3 落点对照（本次实际改动）

| 界面 | 文件 | 换上了什么 |
| :--- | :--- | :--- |
| 对话模态窗 | `CWHUDDialogueOverlay.cpp` | 主窗框 9-slice、标题横幅、NPC 头像（`NPCID`）压在 30px 位、阵营纹章（`RoleName`/旧徽章字双路）、情绪图标、选项卡常态/悬停两态、数字热键方章、滚动条轨+滑块 |
| 顶部罗盘 / 战斗 HUD | `CWHUDCompassRenderer.cpp` | 罗盘底槽 + 指针、6 个 POI 地标图标（按 `POIID`，保留 POI 色 `Tint`）、准星、交互浮窗 + 菱形锚点 + `[E]` 键帽、HP/AP/精力/架势四条（条槽+着色填充）+ 生存图标、敌方血条与架势条、锁定菱形、通知条 + 铃铛、潜行三态徽章 |
| 行囊 | `CWHUDInventoryOverlay.cpp` | 空格/有物/选中槽位、各稀有度色框、52×52 与 78×78 物品图标、赃物角标、木铜文书外框 + 四张羊皮纸（按标题关键词选皮）、危险按钮皮肤 |
| 角色档案 | `CWHUDCharacterSheetOverlay.cpp` | 主窗框、标题横幅、激活/未激活页签、肖像托框 + 主角头像 + 中立徽章、生存条图标、7 个 SPECIAL 属性图标、10 格分段计量（满/空）、7 张技能卡图标 + 列表行底板 |
| 因果任务图谱 | `CWHUDQuestLogOverlay.cpp` | 任务徽记（按 QuestID）、目标三态微标（进行中/已完成/前提破坏）、图谱面板框体 |
| 暂停 / 存读档 | `CWHUDPauseOverlay.cpp` | 菜单框体 + 标题横幅 + 徽章 Logo、8 个菜单按钮（主/悬停/危险三套皮肤）、存档主框、新建档按钮、槽卡列表底板、6 枚区域地标徽章 |

### 5.4 边框不变形的三条硬规则（本轮修复）

窗口/按钮的"边缘变形、细节缺失"来自九个切片的**各自独立拉伸**，本轮针对性定了三条规则：

1. **角块统一缩放，且上限 1.0**
   `S = clamp(min(W/TexW, H/TexH), 0.02, 1.0)`，四角按同一 S 绘制、边条只沿自身长度拉伸。
   旧做法按横/纵各自的缩放率算边距，45° 斜切角会被拉成 74×32 这种不等比形状（窗框角被"抻歪"）；
   上限 1.0 则保证角饰**永不放大**，1060×620 的档案面板不会把 39px 角块撑到 65px。
2. **边缘透明缺口必须在素材层补掉**
   合图里角帽高出平直边线 4~6px，那一带被抠成透明；9-slice 横向拉伸后会变成一条贯穿整宽的透明缝。
   `Scripts/fix_uikit_edges.py` 只对**接近实心矩形**的精灵做定向补边（行/列方向、仅"浅口子"，
   长缺口且有深度的镂空一律不碰），因此斜切角外轮廓与中空框体的镂空区都保留。实测修补 13 件 / 37087 px。
3. **内部装饰不能落进中段 slice**
   对话选项卡左侧的凹槽若被中段拉伸，会变成一条贯穿全卡的暗色长条。
   `Scripts/gen_uikit_table.py` 提供 `MARGIN_OVERRIDES`，把该件左边距设为 96px（源图尺度，含凹槽），
   凹槽随角块等比缩放，不再被抻长。

配套的排布修正：标题横幅两端带垂饰，整宽贴合窗框时垂饰会凸到框外，故内缩 12px；
对话框头像让开 39px 角饰，起点由 `ModalX+12` 改到 `ModalX+46`；角色档案/行囊的页签与关闭钮、
存档浏览器标题同样内缩到 `+46 / -46`。

`MARGIN_OVERRIDES` 里逐件登记的端饰安全边距（源图像素）：

| 件 | 原自动边距 | 覆盖值 | 原因 |
| :--- | :--- | :--- | :--- |
| `UI_Card_DialogueNormal/Hover` | 11/11 | 96 / 14 / 61 / 14 | 左侧凹槽 + 右端斜收，进角块后不再被拉成梭形 |
| `UI_Btn_*`（5 件） | 14 左右 | 61 / 14 / 61 / 14 | 按钮端肩跨度大，否则整体被拉成"船形" |
| `UI_Tab_*`（3 件） | 18 | 61 / 16 / 61 / 14 | 同上 |
| `UI_Row_ListCard` `UI_Box_*` `UI_Pill_Tag` `UI_Prompt_FloatingBar` | 9~16 | 48 / 12 / 48 / 12 | 保护端头斜收 |
| `UI_Toast_Notification` | 20 | 90 / 14 / 90 / 14 | 端部装饰较宽 |
| `UI_Bar_TrackFrame` `UI_Compass_Track` | 26 / 31 | 64 / 17~24 | 端帽整体进角块 |
| `UI_Slot_Empty/Filled/Selected` | 8 | 0（整图等比） | 严格正方绘制，避免角部刻痕被拉成竖线 |

### 5.5 场景（3D 白盒）接入

`Scripts/bind_blackriver_materials.py`：

1. 新建父材质 `M_BlackRiver_Textured`：`BaseTexture`（贴图参数）× `TintColor`（默认白）+ `UVTiling`，
   并保留原 `M_FlatCol` 的 `Metallic` / `Roughness` **同名参数**，使 35 个实例既有覆盖值（水系低粗糙、铁金属度 0.85）继续生效；
2. 把 35 个 `MI_BlackRiver_*` 的父材质切到新材质并逐一绑定 `T_BlackRiver_<名>`；
3. 落盘报告 `Saved/blackriver_material_bind_report.json`（本次 `ok=35 / fail=0`）。

回退：把脚本顶部 `MODE` 改成 `"revert"` 再跑一次即可回到平涂；**不重烘焙关卡、不改几何**。

---

## 六、验证与命令

```bat
:: 1) 重切素材（源图不变时不必跑）
python Scripts\slice_blackriver_ui.py
python Scripts\gen_uikit_table.py

:: 2) 导入贴图（无头）
UnrealEditor-Cmd.exe CausalWorld.uproject -run=pythonscript -script="Scripts/import_blackriver_ui.py" -nullrhi -unattended -nosplash

:: 2.5) 修补切图边缘缺口（改素材后需重导）
python Scripts\fix_uikit_edges.py

:: 3) 绑定场景材质（可 MODE=revert 回退）
UnrealEditor-Cmd.exe CausalWorld.uproject -run=pythonscript -script="Scripts/bind_blackriver_materials.py" -nullrhi -unattended -nosplash

:: 4) 编译 + 实机八机位
Scripts\rename_dll_and_build.bat
Run_BlackRiver_Probe.bat
```

**探针注意**：`Run_BlackRiver_Probe.bat` 在 GUI 模式下若从非工程目录启动，UE 会按 CWD 解析关卡路径失败并**弹出模态框卡住**
（本次即为此现象，日志止于 EOS 初始化）。稳妥做法是显式指定工作目录并以 `-unattended` 运行：

```bat
cd /d E://llmUsage//CausalWorld
UnrealEditor-Cmd.exe CausalWorld.uproject /Game/Maps/L_BlackRiverTrade -game -windowed ^
    -ResX=1280 -ResY=720 -cwsceneprobe -cwsceneprobeexit -unattended
```

**构建注意**：本机 UBT 的*增量*编译会以 `Exited with error code 5` 批量失败（同一命令手动跑 `cl.exe @rsp` 可通过），
实测**先 `-Clean` 再全量构建**才能稳定出包；这属于本机 UBT 状态问题，与源码无关，已在构建脚本流程中按"先清后建"执行。

---

## 七、已知限制（本次不覆盖）

0. **源合图已上游归档**：切图时 `_source/art/CausalWorld/2D` 尚在；本轮结束时该目录已被 DevAsset 流程打包为
   `_source/art/CausalWorld.rar`，因此 `slice_blackriver_ui.py` 现仅支持 `--previews-only`（基于既有切图重出预览/清单）。
   需要重切时先从 rar 解出源目录。
1. **无缝性未做偏移修补**：35 张材质按格裁切后未做 50% Offset 接缝修补，大面积水面/地面在极端视角下可能见到接缝。
2. **合图网格非严格等分**：靠连通域主导域兜底，个别件（如 `UI_Panel_HeaderBanner`）保留了合图自带的端头小菱形装饰。
3. **地图组件未接**：`Map/` 10 件与世界观风格不同源，当前无地图界面挂载点，仅入库。
4. **3D 参考图未消费**：`3D_Reference/` 6 张仅作建模参考，本次不涉及 Image-to-3D。
5. **排布精度**：角色档案左下提示、暂停菜单底部提示与底边框有 2~6px 交叠（属布局微调，非素材变形）。
6. **UMG 路径未接**：`CWInventoryWidget::IconTexture` 等 UMG 挂点仍为空，画布 HUD 已全部接入，UMG 迁移留待后续。
