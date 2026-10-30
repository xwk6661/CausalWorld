# 对话记录: Unreal Engine MCP Comparison

> - **会话 ID**: `4f0830e6-50d8-4578-8869-09cb404fcd7b`
> - **关联工作区**: `file:///e%3A/llmUsage/AIWorld`
> - **最后活动时间**: `2026-09-22 12:55:52 (UTC+8)`
> - **交互统计**: 共 4 轮交互 / 4 次提问 / 10 条助手输出

---

## 💬 交互轮次 01

### 👤 用户 (User)
> ⏰ *2026-09-22 11:17:34*

比较https://www.modelscope.cn/mcp/servers/@ChiR24/unreal-engine-mcp和https://www.modelscope.cn/mcp/servers/@ayeletstudioindia/unreal-analyzer-mcp 看看哪个更适合当前环境、当前项目

---

### 🤖 助手 (Assistant)
> ⏰ *2026-09-22 11:19:32*

对这两个在 ModelScope 上的 MCP 服务进行对比分析，结合**当前项目（AIWorld - UE 5.6.1 C++ 架构项目）**与**当前环境（Windows + Antigravity 智能体）**的实际情况，评估结论与详细对比如下：

---

### 一、 两个 MCP 的本质区别与核心功能

| 维度 | **@ChiR24/unreal-engine-mcp** | **@ayeletstudioindia/unreal-analyzer-mcp** |
| :--- | :--- | :--- |
| **定位定位** | **实时编辑器/引擎自动化控制桥梁**（Live Automation Bridge） | **C++ 静态源码分析与知识库**（Static Code Analyzer） |
| **底层原理** | TypeScript MCP Server + **UE 内部 C++ 插件**（监听本地 8091 端口双向通信） | Node.js + **Tree-sitter C++ AST 解析器**（纯离线静态文件分析） |
| **运行前提** | **必须开启 Unreal Editor**，并在工程中安装编译 `McpAutomationBridge` 插件 | **无需开启引擎**，仅需指定项目或引擎源码目录即可离线工作 |
| **主要功能** | • 关卡与 Actor 实时生成/变换/删除 (`control_actor`)<br>• 资产与材质创建/管理 (`manage_asset`)<br>• 编辑器视口、相机与 PIE 运行截屏 (`control_editor`)<br>• 蓝图节点图生成与编辑 (`manage_blueprint`)<br>• 特效、骨骼、动画、物理、Niagara 控制<br>• 自动化测试、日志抓取、CVars、UBT 编译触发 | • C++ 类结构解析与方法属性查看 (`analyze_class`)<br>• 类继承关系链与接口分析 (`find_class_hierarchy`)<br>• 函数/变量交叉引用查找 (`find_references`)<br>• 代码模式检测与最佳实践建议 (`detect_patterns`, `get_best_practices`)<br>• 引擎子系统与官方 API 检索 (`query_api`, `analyze_subsystem`) |

---

### 二、 结合当前环境与当前项目（AIWorld）的适配度评估

#### 1. 关于当前项目与环境的现状
- **项目特征**：`AIWorld` 是基于 **UE 5.6.1** 的强架构 C++ 项目，核心分为 `Runtime`（纯逻辑仿真单写者闭环）与 `Game`（视口表现层：TownBuilder、罗盘 HUD、NPC/道具 Actor）。
- **当前开发流程**：大量工作依赖 UBT 编译、无头命令行（`UnrealEditor-Cmd.exe`）执行 Gate 门卡回归测试以及直接的 C++ 源码维护。
- **Agent 本身能力**：当前所用的 Antigravity 编程智能体已经**原生具备非常强的源码搜索、正则分析、代码重构、文件读写及命令行执行能力**。

#### 2. 对两个 MCP 的实际价值对比

##### 🔴 对于 `unreal-analyzer-mcp`（静态分析器）：**推荐度：较低 / 功能冗余**
- **优点**：即开即用，对项目没有侵入性，不需要把插件放进工程源码。
- **局限性**：
  1. **与 Agent 能力高度重叠**：它的主要功能是查找类层次、搜索引用、检查 UPROPERTY 规范。然而当前 Agent 已具备全局文本索引（ripgrep）、符号定位和深厚的大模型 UE 知识，并不缺乏这些静态查询手段。
  2. **UE 复杂宏的解析痛点**：Tree-sitter 对 UE 的复杂反射宏（`GENERATED_BODY()`, `UCLASS()`, 宏拼接模板等）容易出现语法树解析误差，实际效果往往不如直接阅读头文件。

##### 🟢 对于 `ChiR24/unreal-engine-mcp`（自动化控制）：**推荐度：显著更高 / 核心能力互补**
- **优点**：
  1. **填补了 AI 的核心能力空白**：代码编辑和无头运行 AI 能自己做，但**操作正在运行的 UE 编辑器、视口放置 Actor、调节材质/光照、创建/修改蓝图节点、动态触发 PIE 并截屏反馈**是普通文本工具无法做到的。
  2. **非常契合 AIWorld 的表现层需求**：AIWorld 目前正在推进 `TownBuilder`、道具箱交互、场景物件布局与视口验证。借助该 MCP，AI 可以在你开启编辑器时，直接帮你检查关卡中的 Actor 分布、调整参数、触发实机验证。
- **注意事项（实施成本）**：
  1. 当前项目使用的是较新的 **UE 5.6.1**，需将该仓库的 `plugins/McpAutomationBridge` 复制到工程的 `Plugins/` 目录下，并重新生成解决方案（Generate Project Files）进行一次编译，验证其 API 在 5.6 下是否有弃用报错。
  2. 需要运行 Node.js 环境拉起 MCP 服务，并在 UE 编辑器开启时才能发挥全部威力。

---

### 三、 选型建议与结论

> **结论：强烈推荐选用 `@ChiR24/unreal-engine-mcp`。**

- **为什么不选 `unreal-analyzer-mcp`**：你目前是在配合能力强劲的代码助手（Antigravity）开发，代码的阅读、跳转、架构梳理可以直接由助手完成，静态分析器带来的增量收益极小。
- **为什么选 `unreal-engine-mcp`**：它能将 AI 助手的边界从**“只能写 C++ 代码的助手”**扩展为**“能够直接在虚幻编辑器里帮你摆场景、改蓝图、调资产、控视口的全流程助理”**。

#### 接入推荐路径（以 `ChiR24/unreal-engine-mcp` 为例）：
1. **下载插件**：从 [ChiR24/Unreal_mcp](https://github.com/ChiR24/Unreal_mcp) 获取 `plugins/McpAutomationBridge` 放入 `e:\llmUsage\AIWorld\Plugins\`。
2. **编译验证**：在 Visual Studio 或通过 UBT 编译 `AIWorldEditor`，确保在 UE 5.6.1 下顺利编过。
3. **配置 MCP Client**：在编辑器设置或客户端 MCP 配置中添加：
   ```json
   {
     "mcpServers": {
       "unreal-engine": {
         "command": "npx",
         "args": ["unreal-engine-mcp-server"],
         "env": {
           "UE_PROJECT_PATH": "e:/llmUsage/AIWorld"
         }
       }
     }
   }
   ```

---

## 💬 交互轮次 02

### 👤 用户 (User)
> ⏰ *2026-09-22 11:20:24*

帮助我安装配置@ChiR24/unreal-engine-mcp到antigravity或当前项目

---

### 🤖 助手 (Assistant)
> ⏰ *2026-09-22 11:23:46*

已为您制定了完整的集成与配置实施计划，详情请查阅 [实施方案文档](file:///C:/Users/Sanperish/.gemini/antigravity/brain/4f0830e6-50d8-4578-8869-09cb404fcd7b/implementation_plan.md)。

### 关键步骤概要：
1. **拉取 C++ 桥接插件**：将 `ChiR24/Unreal_mcp` 仓库中的 `McpAutomationBridge` 部署到当前工程的 `Plugins/` 目录。
2. **启用引擎依赖并编译**：更新 [AIWorld.uproject](file:///e:/llmUsage/AIWorld/AIWorld.uproject) 并使用 UE 5.6.1 的 UBT 编译工具链进行兼容性编译验证。
3. **配置 Antigravity 全局 MCP**：在 `C:\Users\Sanperish\.gemini\config\mcp_config.json` 中配置 `unreal-engine` 服务。

请您审阅方案，如果确认无误，请点击 **Proceed** 或回复批准，我将立即开始执行安装与编译配置。

---

## 💬 交互轮次 03

### 👤 用户 (User)
> ⏰ *2026-09-22 11:27:54*

开始吧

---

### 🤖 助手 (Assistant)
<details>
<summary><b>🔧 中间执行步骤与阶段状态（共 6 项，点击展开）</b></summary>

- *2026-09-22 11:28:08* `正在从 GitHub 拉取 `ChiR24/Unreal_mcp` 并提取 `McpAutomationBridge` 插件到项目 `Plugins/` 目录，请稍候...`
- *2026-09-22 11:28:11* `已完成克隆，正在完成插件目录的拷贝...`
- *2026-09-22 11:31:30* `正在调用 UnrealBuildTool（UBT）编译包含 `McpAutomationBridge` 插件的 `AIWorldEditor`，请稍候...`
- *2026-09-22 11:33:58* `已针对 UE 5.6 模块探测逻辑完成适配修复，正在重新编译 `AIWorldEditor`，请稍候...`
- *2026-09-22 12:13:47* `正在进行增量编译验证，请稍候...`
- *2026-09-22 12:15:52* `正在进行最后的链接与编译，请稍候...`

</details>

> ⏰ *2026-09-22 12:17:21*

正在验证 `unreal-engine-mcp-server` 的 npx 包可用性...

---

## 💬 交互轮次 04

### 👤 用户 (User)
> ⏰ *2026-09-22 12:55:05*

怎么一直等待到现在 很久没响应了

---

### 🤖 助手 (Assistant)
> ⏰ *2026-09-22 12:55:50*

刚才等待的原因是：在执行最后一步的连通性验证时，`unreal-engine-mcp-server` 作为标准 MCP stdio 服务器，启动成功后会**长驻后台保持监听并等待客户端输入**（而不是退出），导致后台任务一直在持续运行等待。已将其正常关闭。

从测试日志中可以看到，服务端已初始化完成并就绪：
```text
[DynamicToolManager] Initialized with 23 tools across 4 categories
[UE-MCP] Unreal Engine MCP Server started on stdio
```

---

### 安装与配置已全部顺利完成！详细成果如下：

#### 1. 虚幻引擎 C++ 桥接插件（已成功集成与编译）
- 插件源码已部署至 [Plugins/McpAutomationBridge](file:///e:/llmUsage/AIWorld/Plugins/McpAutomationBridge)。
- 在 [AIWorld.uproject](file:///e:/llmUsage/AIWorld/AIWorld.uproject) 中启用了该插件及依赖（`EditorScriptingUtilities`, `PythonScriptPlugin`, `Niagara`, `GameplayAbilities`, `SmartObjects` 等）。
- 针对当前 **UE 5.6.1 + MSVC** 解决了 4 处模块与 API 兼容问题（TEDS 头文件路径适配、Fab 依赖探测优化、EditableTextBox 样式接口调用与 Unity Build 变量遮蔽修复）。
- **UBT 编译与链接 100% 成功通过**：已生成 `UnrealEditor-McpAutomationBridge.dll` 及 `UnrealEditor-McpAutomationBridgeFab.dll`。

#### 2. Antigravity 全局 MCP 配置
已在全局配置文件 [mcp_config.json](file:///C:/Users/Sanperish/.gemini/config/mcp_config.json) 中完成配置：
```json
{
  "mcpServers": {
    "unreal-engine": {
      "command": "cmd.exe",
      "args": [
        "/c",
        "npx",
        "-y",
        "unreal-engine-mcp-server"
      ],
      "env": {
        "UE_PROJECT_PATH": "e:/llmUsage/AIWorld",
        "MCP_AUTOMATION_HOST": "127.0.0.1",
        "MCP_AUTOMATION_PORT": "8091"
      }
    }
  }
}
```

---

### 如何开始使用：
1. **打开虚幻编辑器**：像往常一样打开 `AIWorld` 工程，编辑器加载时插件会自动在本地开启 `127.0.0.1:8091` 端口监听；
2. **在 Antigravity 中协同**：重启 Antigravity 或在新对话中，AI 将会自动挂载 20~30 项虚幻引擎控制工具，可直接让 AI 为你摆放 Actor、调整关卡视口、修改蓝图或执行自动化操作。

详细改动与验证记录已整理至 [安装配置总结文档（walkthrough.md）](file:///C:/Users/Sanperish/.gemini/antigravity/brain/4f0830e6-50d8-4578-8869-09cb404fcd7b/walkthrough.md)。

---

