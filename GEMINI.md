# GEMINI.md — TheCovertWeb (CausalWorld) 项目协作规约

本文件供 Antigravity Remote Agents、Gemini 网页端与 GitHub 协作者在分析、审查或修改本仓库代码时遵循。

## 1. 项目概况
- **对外项目名 / GitHub 仓库**：`TheCovertWeb`（内部 Unreal 工程文件名、C++ 模块名与 `CW` / `UCW*` 代码前缀保持 `CausalWorld` 不变）。
- **引擎与语言**：Unreal Engine 5.9 C++（Windows PC Standalone 单机项目，含 `CausalWorld` 运行时与 `CausalWorldEditor` 编辑器模块）。
- **核心目录**：
  - `Source/`：C++ 源码（世界权威核 `UCWWorldState`、动态任务网络 `UCWQuestWebSubsystem`、四维门禁 `UCWActionValidator`、双核异步 LLM 管线 A/B、三层记忆与 HTN 规划、空间分区与轻量 Canvas HUD）。
  - `Content/ContentPacks/` & `Content/SceneDefs/`：数据驱动 JSON 配置；其余 `Content/` 下多为 `.uasset` / `.umap` 二进制资产。
  - `Scripts/`：Python 关卡烘焙脚本、资产审计脚本及 Windows 批处理启动脚本。
  - `docs/`：工程规约、数据校验脚本与回归归档（`docs/B_工程规约/01_研发状态与交接看板.md` 为唯一进度信源）。

## 2. 架构与安全红线
1. **单写者与认知边界**：
   - 仅 `UCWWorldSimulation` 及其授权路径可写入 `UCWWorldState` 权威状态。
   - 管线 A（`UCWQuestArbiterService`）严禁直接写 NPC 私有信念；管线 B（`UCWNPCStrategyService`）严禁输入 `WorldTruth`。
2. **禁止修改二进制资产**：
   - 在云端/Linux 环境下**严禁修改或生成** `*.uasset`、`*.umap` 等 Unreal 二进制文件。
3. **禁止提交敏感信息**：
   - 严禁写入 API Key、Token 或本地私钥；本地运行 LLM 配置固定放在已忽略的 `Config/aiworld_llm.json`。
4. **分支与提交纪律**：
   - 本仓库采用「国内腾讯工蜂（UGit）主开发 + GitHub 云端同步协作」双端架构。
   - **禁止直接推送到 `master`**；所有 AI 改动必须落在 `ai/*`、`gemini/*` 或 `antigravity/*` 分支并通过 Pull Request 审核。
   - 未部署 SCF Webhook 时，推完工蜂后需手动触发 GitHub Actions `Sync TGit and GitHub`（`direction=tgit_to_github`）；完整流程见 [12_Git双端同步与手动发布](docs/B_工程规约/12_Git双端同步与手动发布.md)。

## 3. 云端可用的只读校验命令
GitHub Actions Linux Runner 无法运行 Unreal Editor 或 `.bat` 实机脚本，修改源码、JSON 或 Python 工具后可运行以下离线校验：
```bash
python3 docs/C_工具脚本/validate_v4_schemas.py
python3 Scripts/audit_scene_assets.py --strict
```
