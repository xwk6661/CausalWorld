# CausalWorld UI 重构归档 · v3（2026-12-11）

本目录是《黑河商路》（CausalWorld，UE 5.6 / C++ Canvas UI）本轮 UI 重构的**完整归档**，用于后续开发者理解、复现与继续迭代。

> **版本说明**：本归档保留 UI 重构实施时的 UE 5.6 环境记录；现行工程基准为 UE 5.9，当前代码与资产口径以 [01 研发状态与交接看板](../B_工程规约/01_研发状态与交接看板.md) 和 [03 C++ 源码架构导读](../B_工程规约/03_C++源码架构与模块导读.md) 为准。

## 一、归档结构

| 文件 | 内容 |
|---|---|
| `01_修改清单与实现细节.md` | 逐文件改动清单、问题根因、实现方式与代码位置 |
| `02_UI设计思路与参考来源.md` | 视觉规范、色板/层级/间距原则、参考图来源与设计取舍 |
| `03_原始素材清单与来源.md` | 48 件高清素材清单、九宫格数据、素材来源与安装位置 |
| `04_图标质量优化记录.md` | 纹理导入参数审计、mip 策略、像素对齐、回滚与验收方式 |
| `05_完整提示词.md` | 本次任务的完整原始提示词（三阶段）与本轮追加需求 |
| `06_技术说明与编辑器可调性评估.md` | 是否可在编辑器手调、CVar 清单、修改路径、构建说明与已知限制 |
| `07_回归验收清单与结果.md` | 交接包验收清单逐项状态与本轮回归结论 |
| `manifests/ui_kit_v3_assets.csv` | 48 件素材：尺寸、九宫格 px/uv、引擎路径、SHA256 前缀 |
| `manifests/icon_quality_policy.csv` | 149 件 UI 纹理的 mip 策略（是否九宫格 → 是否启用 mip） |
| `manifests/texture_audit.json` | 全量纹理导入参数审计快照（149 件，0 不一致） |

## 二、三句话结论

1. **素材管线零差异**：48 张透明 PNG 已覆盖并与交接包逐字节一致，`_catalog.json` / `gen_uikit_table.py` / `CWUIKitTable.inl` 三份真源同步，UE 无头导入 **48/48 成功、0 失败**。
2. **C++ UI 已按 Phase 0–4 完成**：统一 `UIScale`、收敛色板、补齐投影/居中/截断工具、重做主 HUD 态势卡与生存槽、角色档案、行囊、暂停与存档浏览器、任务日志；**Phase 5 的搜刮/对话 Overlay 仅部分完成**（未接 `UIScale`）。
3. **图标质量再做一轮**：149 件 UI 纹理导入参数全部统一（0 不一致），119 件图标类启用 mip 链以消除小尺寸锯齿、30 件九宫格保持无 mip 以保住金边锐度，并新增绘制像素对齐与 `cw.UI.ScaleBias` 运行时缩放微调。

## 三、快速复现（推荐顺序）

```bat
:: 0) 前置：确认无 UnrealEditor.exe 占用
:: 1) 素材覆盖 + 九宫格真源同步（已执行，可重复执行以校验）
python "E:\CausalWorld_UI_Final_Package_v3\scripts\apply_uikit_pack_v2.py" --project-root "E:\llmUsage\CausalWorld"

:: 2) 重新生成九宫格表（149 条）
python "E:\llmUsage\CausalWorld\Scripts\gen_uikit_table.py"

:: 3) 无头增量导入 48 件纹理（需 %UE_ENGINE_ROOT%）
call "E:\llmUsage\CausalWorld\Scripts\ResolveEngineRoot.bat"
"%UE_ENGINE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" ^
  "E:\llmUsage\CausalWorld\CausalWorld.uproject" ^
  -run=pythonscript -script="E:\CausalWorld_UI_Final_Package_v3\scripts\import_uikit_v2_only.py" ^
  -nullrhi -unattended -nosplash

:: 4) 图标质量策略（全量 149 件：参数统一 + mip 分级）
"%UE_ENGINE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" ^
  "E:\llmUsage\CausalWorld\CausalWorld.uproject" ^
  -run=pythonscript -script="E:\llmUsage\CausalWorld\Scripts\optimize_ui_icon_quality.py" ^
  -nullrhi -unattended -nosplash

:: 5) 审计（生成 Saved/UIKitTextureAudit.json）
"%UE_ENGINE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" ^
  "E:\llmUsage\CausalWorld\CausalWorld.uproject" ^
  -run=pythonscript -script="E:\llmUsage\CausalWorld\Scripts\audit_ui_texture_settings.py" ^
  -nullrhi -unattended -nosplash

:: 6) 编译
call "E:\llmUsage\CausalWorld\Scripts\rename_dll_and_build.bat"
```

> ⚠️ 严禁再运行 `Scripts/slice_blackriver_ui.py`、`Scripts/rebuild_uikit_chrome.py`、`Scripts/fix_uikit_edges.py`：它们会用旧的低清切图覆盖本轮高清素材。

## 四、运行时开关

| 控制台变量 | 默认 | 作用 |
|---|---|---|
| `cw.UI.Textures` | `1` | `1` 使用切图素材；`0` 强制纯 Canvas 程序绘制（回退验证） |
| `cw.UI.ScaleBias` | `1.0` | 全体 Canvas UI 的等比缩放偏置（0.90 缩小 10%，1.10 放大 10%，最终仍限制在 0.85~1.40） |

## 五、本轮未完成 / 已知限制

- `CWHUDLootingOverlay.cpp`（搜刮/扒窃）与 `CWHUDDialogueOverlay.cpp`（对话）**尚未接入 `UIScale`**：两者已使用 UIKit 皮肤、`CWUITheme` 色板与 `FCWModalChromeLayout` 安全区，但内部坐标仍是 720p 绝对值，1080p 下相对偏小。
- 本机环境 **UBT 无法执行任何编译动作**（45 个 action 全部退出码 5，属环境问题），已改用 UBT 生成的 `.obj.rsp` 手动编译本次改动的全部翻译单元验证（0 error / 0 warning）；**链接与编辑器加载需在本地执行** `Scripts\rename_dll_and_build.bat`。
- 若在 GameMode/蓝图里为 `InventoryWidgetClass` / `CharacterSheetWidgetClass` 指定了 UMG 控件，Canvas 版界面会被**整体旁路**，本归档的 Canvas 修复不再生效（见 `06` 文档）。
