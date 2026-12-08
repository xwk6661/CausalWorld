# 回归留档归档（regression-archives）

## 为什么存在

`Saved/` 被 `.gitignore` 整体忽略，`Saved/CausalWorld/Regression_Summary_*.json` 只存在于执行机本地，
远程复核者与后来者无法验证「场景资产唯一来源」与「双管线真实验证」两项硬标准的达成证据。
本目录是这些 JSON 的**仓库内归档**，不改变 `Saved/` 的忽略策略。

## 归档规约

- 命名：`Regression_Summary_<suite>_<yyyymmdd>.json`（`suite` 取原文件名中 `Regression_Summary_` 之后的部分）。
- 来源：执行机 `Saved/CausalWorld/` 下的同名文件，原样复制，**不得手工编辑数值**。
- 时机：每次全量回归（`Run_Immersion_Benchmark.bat` / `Run_Minimal_Test.bat`）结束后归档一次；
  脚本已在 `Run_Immersion_Benchmark.bat` 收尾处内置自动复制钩子（见该文件 `ARCHIVE` 段）。
- 双态要求：`wp08_strategy_ab` 必须同时存在两份——
  - 无 key 形态（证明「未配置明确 FAIL」语义，而非缺陷）；
  - 带 `CW_LLM_API_KEY` 形态（证明 LiveLLM 真跑通、`GroupB_SalvageCount == 0`）。
- 只读约定：已归档的报告视为历史证据，不随代码修复回填；新一轮回归生成新日期后缀的文件。

## 索引

留档索引表维护在看板 `docs/B_工程规约/01_研发状态与交接看板.md` §1.3e。
