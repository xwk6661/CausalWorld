# AIWorld 历史探索对话记录（已废弃封存 · 仅供思路追溯）

> ⚠️ **历史工程状态说明**：  
> **本项目早期既定工程（原 `E:\llmUsage\AIWorld` 与 `D:\UnrealEngine\Project\AIWorld`）的具体代码与工程实现已被正式彻底抛弃。**  
> 所有经前期探索验证的有价值核心思想（单写者 WorldSimulation、纯 C++ 模拟层与表现层解耦、GameplayTags 架构选型、上古卷轴式物理休眠与 Delta Save）、开发模式（无头自动化测试流水线），以及开发过程中踩过的全部核心坑点与疑难杂症，已全量提炼并升华写入**崭新的工程文档体系**：
>
> 1. [02_工程执行/从零启动新项目构建指南与疑难杂症避坑宝典.md](file:///e:/AI-WORLD方案/02_工程执行/从零启动新项目构建指南与疑难杂症避坑宝典.md) —— **【必读】全新裸工程 8 步施工 + 14 大避坑宝典**
> 2. [02_工程执行/UE5_客户端架构与自动化测试规约.md](file:///e:/AI-WORLD方案/02_工程执行/UE5_客户端架构与自动化测试规约.md) —— **UE5.6 客户端核心底座标准规范**
> 3. [AI-WORLD_系统架构与开发工程总纲.md](file:///e:/AI-WORLD方案/AI-WORLD_系统架构与开发工程总纲.md) —— **全案最高技术法典**
>
> **从零搭建新项目请完全基于根目录全新体系开展，严禁再依赖本目录下过时的具体路径与代码绑定。**

---

## 📑 历史对话归档索引（只读参考）

| 序号 | 日期 | 对话主题 | 早期提炼思路与疑难杂症沉淀落点 |
| :---: | :---: | :--- | :--- |
| 01 | 2026-09-18 | [Build Unreal Engine Project](01_2026-09-18_Build_Unreal_Engine_Project.md) | UE 5.6 C++ 裸工程构建与无头编译规约 $\to$ 沉淀至施工指南步骤一/八 |
| 02 | 2026-09-21 | [查看项目当前进展](02_2026-09-21_查看项目当前进展.md) | 纯 C++ Runtime 与 Game 解耦架构 $\to$ 沉淀至施工指南步骤二 |
| 03 | 2026-09-22 | [Unreal Engine MCP Comparison](03_2026-09-22_Unreal_Engine_MCP_Comparison.md) | 外部自动化工具链评估 |
| 04 | 2026-09-23 | [UE MCP Status Check](04_2026-09-23_UE_MCP_Status_Check.md) | 工具链状态排查 |
| 05 | 2026-09-24 | [是否值得加入GAS](05_2026-09-24_是否值得加入GAS.md) | 否定重型 GAS，拥抱轻量 GameplayTags $\to$ 沉淀至核心思路四 |
| 06 | 2026-09-29 | [上古卷轴框架](06_2026-09-29_上古卷轴框架.md) | 上古卷轴式物理、作息与犯罪系统架构 $\to$ 沉淀至施工指南步骤六 |
| 07 | 2026-09-29 | [框架探讨1](07_2026-09-29_框架探讨1.md) | 破解叙事悖论（状态锚点骨骼 + AI 交互肌肉）$\to$ 沉淀至核心思路二 |
| 08 | 2026-10-13 | [Export Project Conversations in Markdown](08_2026-10-13_Export_Project_Conversations_in_Markdown.md) | 对话导出 |
| 09 | 2026-10-14 | [Project Documentation Review And Status](09_2026-10-14_Project_Documentation_Review_And_Status.md) | 早期状态盘点 |
| 10 | 2026-10-14 | [Project Documentation And Progress Review](10_2026-10-14_Project_Documentation_And_Progress_Review.md) | 物理休眠、过肩吸附、全向罗盘、Delta 存档 $\to$ 沉淀至疑难 02~04 |
| 11 | 2026-10-27 | [Export Project Conversation History](11_2026-10-27_Export_Project_Conversation_History.md) | 早期历史封存导出 |
