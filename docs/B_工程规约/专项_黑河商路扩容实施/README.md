# 《黑河商路》扩容实施专项（索引与落地对照）

> **文档性质**：B 类工程规约 — 《黑河商路》中尺度扩容的**实施文档仓库与验收校准基线**。
> **来源**：`E:\黑河商路扩容实施文档_修订版.zip`（2026-12-08 导入；SHA256 `3B7CF2989E4E3A8158724AFD03C166173B5B8C68071AFADE65C1760DCF97C9C0`；原临时解压目录 `.workbuddy/imports/blackriver_expansion/专项_黑河商路扩容实施/`）。
> **口径边界**：本目录保留实施文档原文与落地回填；进度与能力三态以 [01 研发状态与交接看板](../01_研发状态与交接看板.md) 为唯一权威，本 README 仅作验收对照索引。
> **信源顺序**：`Source/ + Config/ + Content/ + git log`（最终代码事实）> [01 研发状态与交接看板](../01_研发状态与交接看板.md) > 本目录实施文档 > `Z_历史归档/`。
> **落地状态**：四阶段已实施（2026-12-08）；9 套非 `wp08` 无头回归 PASS；两套静态门禁 PASS。2026-12-09 完成场景细节、屋顶、地表与植被终版优化：三面环河、石砌堤岸、码头/吊桥/城墙门楼/棚屋围栏成形；人字坡屋顶统一由 `spawn_roof()` 生成；地表共面重叠清零；阔叶/针叶/柳树与草丛/蕨类/灌木分层；NPC 与静态实体审计 0 穿模，8 机位终版复校。

---

## 1. 文档清单

| 序号 | 文档 | 管辖范围 | 落地状态 |
| :--- | :--- | :--- | :--- |
| **00** | [00_实施总览与依赖路线](00_实施总览与依赖路线.md) | 总体边界、复用/修改/新增清单、四阶段依赖与回归红线 | ✅ 已落地 |
| **01** | [01_世界生态与空间关卡搭建指南](01_世界生态与空间关卡搭建指南.md) | 5 区域拓扑、UE 5.6 白盒/NavMesh/烘焙/启动脚本实操与阶段 3 验收 | ✅ 已落地（8 机位） |
| **02** | [02_NPC派系与内容包数据配置规约](02_NPC派系与内容包数据配置规约.md) | 4 派系、12 NPC、物品、交互物、地标文案、银币与交割规则 | ✅ 已落地（12 / 5 / 4 / 4） |
| **03** | [03_HTN任务网络与跨昼夜演化设计](03_HTN任务网络与跨昼夜演化设计.md) | 全派系 HTN、4 条任务网、谓词覆盖、KeyAnchors 与跨昼夜演化 | ✅ 已落地（4 QuestFrames） |
| **04** | [04_引擎消费闭环与测试验收规约](04_引擎消费闭环与测试验收规约.md) | Rumor/DealTerms 闭环、回归兼容、静态门/无头/实机三级验收 | ✅ 门禁 A/B PASS；门禁 C 已出图 |

---

## 2. 四阶段落地对照（校准用）

| 阶段 | 对应文档 | 文档要求摘要 | 当前实现 | 证据 | 状态 |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **阶段 1** | 02 / 03 | 5 区域、4 派系、12 NPC、4 任务、全量 HTN 与 QuestFrames | `Content/ContentPacks/BlackRiverTrade.json`：12 NPC / 5 区域 / 4 派系 / 4 QuestFrames / 10 Props / 11 ItemOntologies / 41 MetadataStrings | `validate_v4_schemas.py` PASS；`step2_mirehaven` / `wp10_i18n` PASS | ✅ |
| **阶段 1** | 00 §5 / 04 §2.1 | 三处旧版断言同步 | `CWBenchmarkMirehavenSuite.cpp` 任务数 `<2`；`CWBenchmarkI18nSuite.cpp` 地标 `6`、哨卡坐标 `(0,2200,100)` | 代码已改；`wp10_i18n` PASS | ✅ |
| **阶段 2** | 04 §1 改造 1 | `ActiveRumorStrategy` 多跳传播：Withhold / Distort / Truthful | `CWKnowledgePropagationSubsystem`：450cm 同派系/中立转述、12s 冷却、Withhold 抑制上报、Distort 写衰减信念并计数 | `step2_mirehaven` PASS | ✅ |
| **阶段 2** | 04 §1 改造 2 | `ActiveDealTerms` 对话展示、区域乘数、接受后落账 | `CWDialogueSession`：`EffectiveCoinCost` + `Dyn_DealTerms_Accept`；`CWWorldActionService` / `CWInteractionFlowDispatcher` 扣费/发物/状态旗标/赏金 | `step2_mirehaven` PASS | ✅ |
| **阶段 3** | 01 | 关卡、烘焙脚本、启动脚本、6~8 机位探针 | `Content/Maps/L_BlackRiverTrade.umap`、`Scripts/bake_blackriver_trade.py`、`Run_BlackRiver_Trade.bat`、`Run_BlackRiver_Probe.bat` | 8 张 `BlackRiver_01~08*.png`（2026-12-09 终版复校）；加载日志 `NPC=12`、交互物 10、静态网格 5531；`audit_blackriver_layout.py` 0 穿模、`inspect_blackriver_surfaces.py` 0 共面 | ✅ |
| **阶段 4** | 04 §3 门禁 A | 离线静态门 | 两套检查均 0 命中 | `validate_v4_schemas.py` PASS；`audit_scene_assets.py --strict` PASS | ✅ |
| **阶段 4** | 04 §3 门禁 B | 全量无头回归 | 9 套非 `wp08` 套件全部 PASS | `Saved/CausalWorld/Regression_Summary*.json`；[看板 §1.3e](../01_研发状态与交接看板.md) | ✅ |
| **阶段 4** | 04 §3 门禁 C | 实机与人眼视觉验收 | 8 机位已出图并抽检；NavMesh 全覆盖与 F8 三档 Tick 逐点复核建议实机补录 | `Saved/Screenshots/WindowsEditor/BlackRiver_*.png` | ✅（有补录项） |
| **边界** | 04 §2.2 / §3 | `Q4` 激活与 `wp08` 需 LiveLLM | 无 `CW_LLM_API_KEY` 时 `Q4` 不激活、`wp08_strategy_ab` FAIL-by-design | 已在看板与本文档注明 | ⚠️ 需带 Key 环境 |
| **收口** | 04 §4 | 看板、根 README、docs 索引同步 | `README.md`、`docs/README.md`、主看板均已登记本专项 | 本目录 + [主看板](../01_研发状态与交接看板.md) | ✅ |

---

## 3. 一键校准命令

```powershell
# 1) 离线静态门
python docs/C_工具脚本/validate_v4_schemas.py
python Scripts/audit_scene_assets.py --strict

# 2) 无头回归（wp08 需先设置 CW_LLM_API_KEY；无 Key 按设计 FAIL）
Run_Immersion_Benchmark.bat

# 3) 关卡与视觉探针
Run_BlackRiver_Trade.bat
Run_BlackRiver_Probe.bat
```

> 视觉探针必须使用标准 RHI + 非隐藏窗口；若用 `Start-Process` 启动，使用 `-WindowStyle Minimized`，不要用 `-WindowStyle Hidden` 或 `-RenderOffscreen`，否则日志可能显示截图已采集但文件不落盘。

---

## 3.1 2026-12-09 二次验收证据（屋顶 / 地表 / 植被终版）

| 项 | 命令 / 产物 | 结果 |
| :--- | :--- | :--- |
| 编辑器构建 | `Build.bat CausalWorldEditor Win64 Development` | Succeeded（仅既有 `InputKey` C4996 弃用警告） |
| 关卡烘焙 | `UnrealEditor-Cmd ... -ExecutePythonScript=Scripts/bake_blackriver_trade.py` | `Saved/bake_blackriver_vegetation_final.log`：`Boxes=5531 NPCs=12 Props=10 Trees=37 Rocks=37 Reeds=31 Shrubs=25` |
| 布局审计 | `Scripts/audit_blackriver_layout.py` | `Saved/blackriver_layout_report.txt`：`actors=5578 static_meshes=5531`；`npc_clearance_violations=0`、`npc_npc_close_pairs=0` |
| 屋顶坡向审计 | `Scripts/audit_blackriver_roofs.py` | `Saved/blackriver_roof_report.txt`：`roof_groups=18 roof_slope_actors=36 roof_slope_sign_violations=0` |
| 地表审计 | `Scripts/inspect_blackriver_surfaces.py` | `Saved/blackriver_surface_report.txt`：`coplanar_pairs=0`（道路/广场/地台/徽章/箱体包边无近似共面） |
| 视觉探针 | `Run_BlackRiver_Probe.bat` | `Saved/Screenshots/WindowsEditor/BlackRiver_01~08*.png`；屋顶坡向一致，03 哨卡桥梁/河面、05 棚内配药台、06 栈桥/水面、07 驿集多坡屋顶均清晰入画 |
| 数据与资产门 | `validate_v4_schemas.py`、`audit_scene_assets.py --strict`、`wp10_i18n`、`step2_mirehaven` | 全部 PASS / RC=0 |

> 本轮专项：修正 `spawn_roof()` 坡面 Roll 反向问题，统一门楼/驿栈/药棚/货棚/水井等屋顶朝向；修复箱体包边偏移量单位错误与装饰盘共面；树冠改为阔叶 15 团、针叶 5 层锥体+尖顶、柳树 10 团冠+8 条连续垂叶帘；草丛增加 5~6 片叶、基部叶座、种穗，并新增 7 叶蕨类；灌木增至 6 团+3 个顶梢。所有草叶/芦苇/灌木与远景冠层关闭阴影，仅近景主冠层投影，材质复用 3 种叶色与 4 种草色以控制 Draw Call 与阴影开销。
>
> 最终地图备份：`Saved/MapBackups/L_BlackRiverTrade_roof_terrain_vegetation_final_20261209.umap`（9,818,975 字节，约 9.4 MB）。

---

## 4. 已知边界

- `wp08_strategy_ab` 的 Group B 走真实 LiveLLM，需 `CW_LLM_API_KEY`；未配置时按设计 `FAIL`，不是代码回归失败。
- `Q4_BlackRiverUpheaval` 仅能经管线 A 的 `ActivateQuest` 从 `Latent` 转 `Active`；验收需在带 Key 环境进行。
- `01 §4` 的 NavMesh 绿色覆盖与 F8 三档 Tick 逐点核验仍建议在实机按坐标补录；当前以 8 机位截图与 `wp09_stress` 作为空间降频基线。
- 打包产物、CI 流水线与音频资产仍属项目既定边界，不在本次扩容范围。

---

## 5. 相关入口

- [01 研发状态与交接看板](../01_研发状态与交接看板.md) §1.1 现行主链路、§1.3e 回归留档索引
- [项目 README](../../../README.md) §三 快速上手、§七 证据与可复现性
- [回归归档索引](../regression-archives/README.md)
