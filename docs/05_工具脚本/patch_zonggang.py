# -*- coding: utf-8 -*-
"""
Patch AI-WORLD_系统架构与开发工程总纲.md
Align with expert review recommendations, player-first game philosophy, solo dev testbed scope, and Windows standalone DirectML architecture.
"""
import re

path = 'AI-WORLD_系统架构与开发工程总纲.md'
with open(path, 'r', encoding='utf-8') as f:
    content = f.read()

# 1. Add 1.0 立项三大基石与原则声明 before 1.1
p1_target = '## 1.1 项目全景发展与认知演进时间线'
p1_repl = '''## 1.0 立项三大基石与原则声明

在进入具体架构与工程规约前，研发团队与评审人员必须在思想与目标层面对齐三大立项基石：

1. **游戏性与沉浸体验第一（Game-First Principle）**：
   本项目本质是一个具有创新玩法的开放世界 RPG 游戏，而非学术研究或大厂企业级重型软件基建。切忌脱离游戏语境过度站在纯软件工程形式主义或微服务拆分的角度对其苛责。一切技术选型、架构分层与算法约束的唯一目的，是服务于玩家在开放世界中的探索自由度、叙事交互张力与心流反馈。
2. **独立开发者验证原型定位（Solo Dev & Exploratory Prototype）**：
   本项目定位于由独立开发者全栈实现的测试与验证原型（Testbed & Playable Prototype），旨在验证“0.5B 本地小模型驱动开放世界通用语义交互与任务流”这一核心创新思路的可行性、表现力与商业游戏性价值。文档架构的完备性与数学严密性，核心目的是**为单人全栈开发提供清晰的施工护栏，扫清逻辑死锁与状态遗漏，避免后续迭代推倒重来**，而非追求 3A 大厂层级官僚化流程。
3. **专注 Windows PC 单机环境（Windows Standalone Platform Only）**：
   研发与运行环境 100% 聚焦于现代主流 Windows PC 单机平台，依托本地现代 GPU 算力（DirectML / CUDA）。多人网络同步、移动端与主机平台（PS5/Xbox）移植等跨平台约束完全不在本阶段考虑范围内。

## 1.1 项目全景发展与认知演进时间线'''

if '## 1.0 立项三大基石与原则声明' not in content:
    assert p1_target in content, 'p1_target not found'
    content = content.replace(p1_target, p1_repl, 1)

# 2. Update Table of Contents in Chapter 1
toc_target = '- [第一章：系统全景演进脉络与新旧冲突权威裁决](#第一章系统全景演进脉络与新旧冲突权威裁决)\n  - [1.1 项目全景发展与认知演进时间线](#11-项目全景发展与认知演进时间线)'
toc_repl = '- [第一章：系统全景演进脉络与新旧冲突权威裁决](#第一章系统全景演进脉络与新旧冲突权威裁决)\n  - [1.0 立项三大基石与原则声明](#10-立项三大基石与原则声明)\n  - [1.1 项目全景发展与认知演进时间线](#11-项目全景发展与认知演进时间线)'
if '- [1.0 立项三大基石与原则声明]' not in content:
    content = content.replace(toc_target, toc_repl, 1)

# 3. Update 2.4 Performance and timeout architecture
p24_pattern = re.compile(r'## 2\.4 客户端运行时性能与硬件分级预算体系[\s\S]*?(?=---\s*\n\s*# 第三章)')

p24_new = r'''## 2.4 客户端运行时性能与硬件分级预算体系

> **Token 预算双口径严格隔离说明**：
> 1. **微图谱自身净预算（Micrograph DSL Budget）**：策划声明的去具象化微图谱本体，扩展词表下稳定控制在 **≤180 Tokens 目标（硬上限 220 Tokens；实测 104～170 Tokens）**；
> 2. **送入模型整序列总预算（Full Prefill Input Length）**：包含 `PROMPT_SPEC.md` 系统骨架（~330 Tokens）+ 聊天模板符号 + 微图谱（≤220 Tokens），真实前向实测为 **p50 ≈ 502 Tokens / max ≈ 542 Tokens**，严格受控于 SFT 训练上限 `max_len = 640`。严禁将二者混淆导致算力估算脱节！

### 一、 硬件分级运行时预算与执行路径

本项目专注于 **Windows PC 单机平台**，优先释放本地现代独立 GPU 算力：

| 性能指标 | Windows PC 主力配置（DirectML / CUDA，GTX 1650 / RTX 3060+） | 家用轻薄本 / 核显兜底（CPU INT4，Intel Iris Xe / AMD 780M / 6核CPU） | 底层工程保障与兜底机制 |
| :--- | :--- | :--- | :--- |
| **小模型常驻显存/内存** | **$\le 350\text{ MB}$ VRAM**（DirectML/CUDA 驻留） | $\le 380\text{ MB}$ 共享系统内存 | 专职语义路由，剥离所有多模态参数；单实例常驻。目前 INT4 为 808MB，需完成 embedding 低位宽化攻关 |
| **微图谱净输入长度** | **≤180 Tokens 目标**（硬上限 220；实测 104～170） | **≤180 Tokens 目标**（硬上限 220；实测 104～170） | 前置候选召回截断 Top-3 + STAY，Payload ≤ 3 项；**词表扩展为硬前提** |
| **整序列 Prefill 输入** | 实测 p50 ≈ 502 / max ≈ 542 Tokens (上限 640) | 实测 p50 ≈ 502 / max ≈ 542 Tokens (上限 640) | 骨架 Prompt (~330) + 微图谱 (≤220) + 模板；计算量 ~530 GFLOP |
| **输出序列长度** | **12～16 Tokens**（实测 15 Tokens） | **12～16 Tokens**（实测 15 Tokens） | 5 槽定长紧凑符号串，无自然语言解码开销 |
| **前向推理时延** | **15～30 ms**（DirectML GPU 首响） | **≤ 180 ms**（完成 KV Cache 重导出后的目标） | **Windows PC 优先走 DirectML/CUDA**，完全规避 CPU 线程饥饿与操作系统调度竞争 |
| **静态标签分流率** | $\ge 80\%$ 交互由静态 Tag 拦截 | $\ge 80\%$ 交互由静态 Tag 拦截 | `UTagMatcher` 亚毫秒响应，模型调用降至极低频次；待执行前置条件 3 补测验证 |
| **后台异步摊销调度** | 单次微批 $\le 10\text{ ms}$（P1/P2 队列） | 跨帧异步摊销，每帧算力 $\le 3\text{ ms}$ | 后台推演队列分摊执行，严禁前台掉帧 |
| **语法与状态合规率** | BNF 语法合规率 100%；状态机幻觉 0% | BNF 语法合规率 100%；状态机幻觉 0% | C++ 10 状态动态 BNF 掩码自回归逐 step 强制非法 Logits 为 $-\infty$ |

### 二、 异步交互延迟隐藏契约（Async Latency Hiding Contract）

彻底废除“GameThread 同步阻塞等待模型推理”的设计，推行基于 NPC 行为拟真与双阶段超时的无感交互协议：

1. **NPC 审视与思索动作遮掩（0.6s ～ 1.0s）**：
   - 当玩家提交多实体凭证触发通道三路由时，GameThread 永不挂起；
   - 对话请求通过 `FGraphEvent` 异步投递给后台 ONNX 推理线程；
   - NPC 立即播放战术微动作动画包（如扶眼镜、凝视信物、战术后仰、沉吟思索），0.6s～1.0s 的自然拟真反应时间完美覆盖 DirectML 15~30ms 推理，玩家体感不仅无卡顿，反而强化了 NPC 的严肃博弈感。
2. **软超时（600ms）——微表情平滑过渡**：
   - 若偶发后台计算或低配核显推理超过 600ms，NPC 自动平滑过渡至二级思索细节动作（如皱眉、轻哼、敲击桌面），无缝衔接动画，绝不让画面静止僵死。
3. **硬超时（1500ms）——保护性无损降级**：
   - 若 1500ms 内后台推理未返回（极端系统负载或显存溢出），触发熔断超时降级；
   - 主线程自动注入安全兜底输出：`[T:PARTIAL][M:STAY][E:CALM][F:FB_04][G:MISS_IDENTITY_LINK]`；
   - NPC 播报疑惑短句（“抱歉，我一时没反应过来你的意思……”），任务状态完好无损，绝不卡死主线程或导致程序崩溃。

### 三、 游戏性优先验证节奏：Milestone-0.5 灰盒垂直切片

为践行“独立开发者游戏性第一”原则，在投入大量精力进行底层 C++ 极速前向与蒸馏优化前，先期通过预设 5 槽 Mock 脚本回放，跑通包含《One for My Baby》在内的完整灰盒关卡垂直切片（Milestone-0.5）：
- 验证玩家收集多线索并向 NPC 摊牌的心理爽感与博弈趣味；
- 验证 A+B+C 动态台词与行为包调度是否足够生动自洽；
- 确保玩法核心乐趣得到实机验证后，再稳健推进底层工业级 ONNX 部署。

'''

if '### 二、 异步交互延迟隐藏契约（Async Latency Hiding Contract）' not in content:
    assert p24_pattern.search(content), 'p24_pattern not found'
    content = p24_pattern.sub(lambda m: p24_new, content, count=1)

# 4. Update 3.2 DT_SemanticPayloads and DT_CompositionalDialogues
m1_target = '''1. **`DT_SemanticPayloads`（结构化原子标签载荷表）**：
   - `PayloadTag` (`FGameplayTag`): 唯一主键；
   - `DisplayName` (`FText`): 本地化 UI 展示名（**严禁进入模型 Prompt**，仅供前端显示与台词插值）；
   - `NativeFuncTags` (`FGameplayTagContainer`): 供模块三 0-AI 单标签快速匹配（如 `Tool.Pry`、`Consumable.Alcohol`）；
   - `AtomicTuple` (`FPayloadAtomicTuple`): 五维原子属性标签组 `[CAT][SUBJ][ACT][OBJ][MOD]`。'''

m1_repl = '''1. **`DT_SemanticPayloads`（结构化原子标签载荷表）**：
   - `PayloadTag` (`FGameplayTag`): 唯一主键；
   - `DisplayName` (`FText`): 本地化 UI 展示名（**严禁进入模型 Prompt**，仅供前端显示与台词插值）；
   - `PayloadForm` (`EPayloadForm`): 载荷载体形态（`EntityItem` 实物道具 / `EventFact` 既定事实与情报），用于驱动 A+B+C 段 B 语法分支；
   - `NativeFuncTags` (`FGameplayTagContainer`): 供模块三 0-AI 单标签快速匹配（如 `Tool.Pry`、`Consumable.Alcohol`）；
   - `AtomicTuple` (`FPayloadAtomicTuple`): 五维原子属性标签组 `[CAT][SUBJ][ACT][OBJ][MOD]`；
   - `LeveragePower` (`int32`): 筹码效力加权值，标准阶梯为：标准旁证 (+15) / 重大把柄 (+25) / 绝密死穴 (+35)。'''

if 'LeveragePower' not in content:
    assert m1_target in content, 'm1_target not found'
    content = content.replace(m1_target, m1_repl, 1)

m4_target = '''4. **`DT_CompositionalDialogues`（正交三段式受控台词字典体系）**：
   - `DT_DialogueFragments_Prefix`（段 A·态度前缀）：主键 `(VoiceArchetypeTag, EmotionTag [E])`；
   - `DT_DialogueFragments_Core`（段 B·逻辑回应）：主键 `(FeedbackTag [F], GapReasonTag [G])`，与 NPC 原型解耦，带 `{SubmittedItem}` 与 `{NodeHintText}` 插值槽；
   - `DT_DialogueFragments_Tail`（段 C·个性口癖）：主键 `(VoiceArchetypeTag)`；
   - `DT_FragCompat`（语义兼容掩码）：布尔矩阵 `(EmotionTag, FeedbackTag) -> bool`，阻断冲突表情。'''

m4_repl = '''4. **`DT_CompositionalDialogues`（正交三段式受控台词字典体系）**：
   - `DT_DialogueFragments_Prefix`（段 A·态度前缀）：主键 `(VoiceArchetypeTag, EmotionTag [E])`（共 30 原型 × 6 情绪 = 180 条）；
   - `DT_DialogueFragments_Core`（段 B·逻辑回应）：双轨语法分离主键 `(FeedbackTag [F], GapReasonTag [G], PayloadForm)`：
     - `EntityItem` 实物道具轨（如“你递交的这件{SubmittedItem}……”）
     - `EventFact` 事实线索轨（如“你提到的关于{SubmittedItem}这件事……”）
     共 6 反馈 × 7 原因 × 2 载体形态 = 84 条模板，彻底消除“把事实当实物”的语法违和；
   - `DT_DialogueFragments_Tail`（段 C·个性口癖）：主键 `(VoiceArchetypeTag)`（共 30 条），支持会话内口癖冷却（Session Cooldown），单次对话不重复触发；
   - `DT_FragCompat`（语义兼容掩码）：布尔矩阵 `(EmotionTag, FeedbackTag) -> bool`，阻断冲突表情。
   - **片段总计规模**：180 + 84 + 30 = 294 条，加法正交组合覆盖海量情境，极大减轻独立开发者配表负担。'''

if '片段总计规模' not in content:
    assert m4_target in content, 'm4_target not found'
    content = content.replace(m4_target, m4_repl, 1)

# 5. Update 3.3 FSemanticEntry with PayloadForm and LeveragePower
fse_target = '''    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag QuestTag; // 任务匹配标签，用于 UI 高亮排序
};'''

fse_repl = '''    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag QuestTag; // 任务匹配标签，用于 UI 高亮排序

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    EPayloadForm PayloadForm = EPayloadForm::EntityItem; // 载体形态: EntityItem(实物道具) vs EventFact(既定事实/情报)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 LeveragePower = 15; // 筹码效力值: 标准(+15) / 重大(+25) / 绝密(+35)
};'''

if 'EPayloadForm PayloadForm' not in content:
    assert fse_target in content, 'fse_target not found'
    content = content.replace(fse_target, fse_repl, 1)

# 6. Update 3.5 ExecutePreemptiveJump with OnSkippedDefaultStateMutation
jump_target = '''        if (Node.JumpablePolicy == EJumpablePolicy::Full) {
            // 常规跑腿：整段注销并收束
            MarkNodeState(Node.NodeID, EQuestNodeState::Skipped_Resolved);
            CleanupTemporaryWaypoints(Node.NodeID);
            AutoAwardPassiveExperience(Node.NodeID);
        }'''

jump_repl = '''        if (Node.JumpablePolicy == EJumpablePolicy::Full) {
            // 常规跑腿：整段注销并收束，触发默认世界状态赋值与关键道具清理，防止断头孤儿状态
            OnSkippedDefaultStateMutation(Node.NodeID);
            MarkNodeState(Node.NodeID, EQuestNodeState::Skipped_Resolved);
            CleanupTemporaryWaypoints(Node.NodeID);
            AutoAwardPassiveExperience(Node.NodeID);
        }'''

if 'OnSkippedDefaultStateMutation' not in content:
    assert jump_target in content, 'jump_target not found'
    content = content.replace(jump_target, jump_repl, 1)

# 7. Update 3.6 LeveragePower and Floor Protection
p36_target = r'''1. **动态门槛 $T$ 计算公式**：
   $$
   T = \text{BaseDifficulty} + \text{NPC.PersonalityMod} - \text{AnchorDeterrenceMod} - \text{SemanticPayloadMod}(\text{Tier})
   $$
   - `[T:DECISIVE]`：$\text{SemanticPayloadMod} = 100 \implies T \le 0$，免除掷骰，直接跃迁；
   - `[T:LEVERAGE]`：注入 $\text{SemanticPayloadMod} \in [+15, +35]$，激活临界博弈；
   - `[T:PARTIAL]` / `[T:REJECT]`：不减免，维持当前状态。'''

p36_repl = r'''1. **动态门槛 $T$ 计算公式**：
   $$
   T = \text{BaseDifficulty} + \text{NPC.PersonalityMod} - \text{AnchorDeterrenceMod} - \text{LeveragePower}
   $$
   - `[T:DECISIVE]`：$\text{LeveragePower} \ge 100 \implies T \le 0$，免除掷骰，直接跃迁；
   - `[T:LEVERAGE]`：根据凭证注入 $\text{LeveragePower} \in [+15, +35]$（标准旁证 +15 / 重大把柄 +25 / 绝密死穴 +35），激活临界博弈；
   - `[T:PARTIAL]` / `[T:REJECT]`：不减免，维持当前状态。'''

if '动态门槛 $T$ 计算公式' in content and 'SemanticPayloadMod' in content:
    assert p36_target in content, 'p36_target not found'
    content = content.replace(p36_target, p36_repl, 1)

# 8. Add Leverage Floor Protection & Transparent Dice UI in 3.6
p36_part2_target = r'''   - **绝对稳败区（$\Delta_{\text{norm}} < -10$）**：强推必败，关系恶化。'''
p36_part2_repl = r'''   - **绝对稳败区（$\Delta_{\text{norm}} < -10$）**：强推必败，关系恶化。

4. **把柄保底保护机制（Leverage Floor Protection Guard）**：
   - 在 `[T:LEVERAGE]` 触发的三区段博弈中，若归一化差值 $\Delta_{\text{norm}} < -20$（即玩家属性与凭证总和严重低于门槛）：
   - 系统**严禁直接判决不可逆的大失败或永久敌对惩罚**，而是安全柔性降级为 `[T:PARTIAL]` 启发引导反馈（如“这确实是条线索，但仅凭你现在的声望与这点筹码还远远不足以撬动局势……”），保护玩家探索好奇心并给予明确引导；
   - 只有在玩家明确使用侮辱性伪造被彻底当场拆穿时，才触发声望惩罚。

5. **透明检定 UI 与交互呈现**：
   - 彻底摒弃暗骰黑盒。参考《辐射:新维加斯》与《极乐迪斯科》，对话界面清晰呈现当前门槛 $T$、玩家技能裸值、`LeveragePower` 注入值以及具体胜率百分比，让玩家每一次筹码选择都充满战略算计与掌控感。'''

if '把柄保底保护机制' not in content:
    assert p36_part2_target in content, 'p36_part2_target not found'
    content = content.replace(p36_part2_target, p36_part2_repl, 1)

# 9. Update 4.2 State 2 Dynamic BNF Mask for Forgery
p42_target = '''State 0~7: 生成 "[T:..][M:..][E:..][F:.."
State 8:   强制生成 "][G:"
State 9:   动态条件掩码约束（v2.4 放宽版）：
           - 若 State 1 为 PARTIAL：仅开放 MISS_IDENTITY_LINK | MISS_LETHAL_STATE | MISS_AUTH_SEAL
           - 若 State 7 为 FB_WRONG_NPC：强制锁死 REASON_NO_JURISDICTION
           - 若 State 1 为 DECISIVE：仅开放 NONE | REASON_RANK_FEAR | REASON_SELF_GUILT
           - 若 State 1 为 LEVERAGE：开放 NONE | REASON_RANK_FEAR | REASON_SELF_GUILT
             | MISS_IDENTITY_LINK | MISS_LETHAL_STATE | MISS_AUTH_SEAL
             (保留 LEVERAGE 场景“差实锤仍告知缺什么”的精准引导能力)
State 10:  强制生成 "]" 并立即触发 EOS 终止解码'''

p42_repl = r'''State 0~1: 生成 "[T:" 以及 <Tier> (DECISIVE / LEVERAGE / PARTIAL / REJECT)
State 2:   强制生成 "][M:"，并执行**契约感知型动态伪证校验（Contract-Aware Dynamic Forgery Guard）**：
           - 针对 `HW-OOD-00093` 历史硬失败（携带伪造凭证误判 DECISIVE），**严禁采用静态硬编码互斥规则（避免破坏 `@DOUBLE_FORGERY_EXPOSED()` 等合法伪证当面对质任务）**；
           - 掩码引擎实时查询当前微图谱候选契约集合：
             - 若候选契约明确声明接纳伪证（如声明 `REQ_MOD:Doc.Letter.Forgery` 或 `@DOUBLE_FORGERY_EXPOSED` 宏），允许生成 `DECISIVE`；
             - 若无任何候选契约接纳伪证，且递交凭证中带有 `ACT:Passage.Forged` 或 `EAuthenticityTag::Forged_*`，则动态将 `DECISIVE` 的 Logit 置为 $-\infty$；
           - 同时限制 `[M]` 槽只能从微图谱实际列出的候选别名（N1/N2/N3/STAY）中选取，未列出者置为 $-\infty$。
State 3~7: 生成 "[E:..][F:.."
State 8:   强制生成 "][G:"
State 9:   动态条件掩码约束（v2.4 放宽版）：
           - 若 State 1 为 PARTIAL：仅开放 MISS_IDENTITY_LINK | MISS_LETHAL_STATE | MISS_AUTH_SEAL
           - 若 State 7 为 FB_WRONG_NPC：强制锁死 REASON_NO_JURISDICTION
           - 若 State 1 为 DECISIVE：仅开放 NONE | REASON_RANK_FEAR | REASON_SELF_GUILT
           - 若 State 1 为 LEVERAGE：开放 NONE | REASON_RANK_FEAR | REASON_SELF_GUILT
             | MISS_IDENTITY_LINK | MISS_LETHAL_STATE | MISS_AUTH_SEAL
             (保留 LEVERAGE 场景“差实锤仍告知缺什么”的精准引导能力)
State 10:  强制生成 "]" 并立即触发 EOS 终止解码'''

if '契约感知型动态伪证校验' not in content:
    assert p42_target in content, 'p42_target not found'
    content = content.replace(p42_target, p42_repl, 1)

# 10. Update 4.3 Timeout Table
p43_target = '''| **ONNX 缺失 / 显存不足 / 超时 >50ms** | 自动产生兜底符号：`[T:PARTIAL][M:STAY][E:CALM][F:FB_04][G:MISS_IDENTITY_LINK]`，走 L1 中性短句 | 播放“我听不明白你在说什么”，任务不推进但可继续游玩 |'''
p43_repl = '''| **硬件异常 / 显存不足 / 硬超时 >1500ms** | 自动产生兜底符号：`[T:PARTIAL][M:STAY][E:CALM][F:FB_04][G:MISS_IDENTITY_LINK]`，走 L1 中性短句 | 播放“我一时没反应过来你在说什么”，任务不推进但可继续游玩 |'''
if '硬超时 >1500ms' not in content:
    assert p43_target in content, 'p43_target not found'
    content = content.replace(p43_target, p43_repl, 1)

# 11. Update 5.2 AssembleControlledFeedback
p52_target = '''    // 2. 正交查表：A(态度前缀) + B(逻辑核心) + C(个性尾句)
    FText A_Prefix = PrefixTable->FindRow(NPCComp->VoiceArchetypeTag, DialogueEmotion).PrefixText;
    FText B_Core   = CoreTable->FindRow(AIOut.FeedbackTag, AIOut.GapReasonTag).CoreTemplate;
    FText C_Tail   = TailTable->FindRow(NPCComp->VoiceArchetypeTag).TailText;

    // 3. 安全受控插值 (仅在 B 段内填充预定义占位符)
    FFormatNamedArguments Args;
    Args.Add("SubmittedItem", Payload.DisplayName);
    Args.Add("NodeHintText", Node.NodeHintText);
    FText FormattedCore = FText::Format(B_Core, Args);

    // 4. 装配输出
    return FText::Format(FText::FromString(TEXT("{0} {1} {2}")), A_Prefix, FormattedCore, C_Tail);'''

p52_repl = '''    // 2. 正交查表：A(态度前缀) + B(逻辑核心-双轨语法区分) + C(个性尾句-会话冷却)
    FText A_Prefix = PrefixTable->FindRow(NPCComp->VoiceArchetypeTag, DialogueEmotion).PrefixText;
    
    // B 段双轨查表: 依 PayloadForm (EntityItem 实物 vs EventFact 事实) 索取不同句式模板 (共 84 条)
    FText B_Core   = CoreTable->FindRow(AIOut.FeedbackTag, AIOut.GapReasonTag, Payload.PayloadForm).CoreTemplate;
    
    // C 段个性口癖: 单次对话会话内防疲劳冷却保护
    FText C_Tail = FText::GetEmpty();
    if (!NPCComp->bPlayedTailInCurrentSession) {
        C_Tail = TailTable->FindRow(NPCComp->VoiceArchetypeTag).TailText;
        const_cast<USpecialStatsComponent*>(NPCComp)->bPlayedTailInCurrentSession = true;
    }

    // 3. 安全受控插值 (仅在 B 段内填充预定义占位符)
    FFormatNamedArguments Args;
    Args.Add("SubmittedItem", Payload.DisplayName);
    Args.Add("NodeHintText", Node.NodeHintText);
    FText FormattedCore = FText::Format(B_Core, Args);

    // 4. 装配输出
    if (C_Tail.IsEmpty()) {
        return FText::Format(FText::FromString(TEXT("{0} {1}")), A_Prefix, FormattedCore);
    }
    return FText::Format(FText::FromString(TEXT("{0} {1} {2}")), A_Prefix, FormattedCore, C_Tail);'''

if 'bPlayedTailInCurrentSession' not in content:
    assert p52_target in content, 'p52_target not found'
    content = content.replace(p52_target, p52_repl, 1)

# 12. Update 6.4 Action items
p64_target = '''    C1["<b>前置条件 1：硬失败清零</b><br/>• 增补 MOD:Forged 矛盾负例增量微调<br/>• 部署侧加装 MOD:Forged × DECISIVE 静态互斥护栏"]:::action --> G1["1,300 门禁硬失败 = 0"]:::gate
    
    C2["<b>前置条件 2：性能重导出达标</b><br/>• 重导出带 KV Cache 的 ONNX 计算图<br/>• 骨架 KV 前缀复用 (~330 tokens 常驻)<br/>• embedding/lm_head 低位宽化 (内存≤380MB)"]:::action --> G2["Prefill ≤300ms / 每token ≤10ms / e2e ≤1.5s"]:::gate'''

p64_repl = '''    C1["<b>前置条件 1：硬失败清零与动态掩码</b><br/>• 增补 MOD:Forged 矛盾负例增量微调<br/>• 部署侧加装契约感知型动态 BNF State 2 校验<br/>(非静态硬编码，支持双重伪证对质合法路径)"]:::action --> G1["1,300 门禁硬失败 = 0"]:::gate
    
    C2["<b>前置条件 2：Windows GPU 与性能达标</b><br/>• Windows PC 首选 DirectML/CUDA GPU 加速 (15~30ms)<br/>• 辅助重导出带 KV Cache 的 ONNX 计算图 (CPU兜底)<br/>• embedding/lm_head 低位宽化 (内存≤380MB)"]:::action --> G2["GPU 15~30ms / CPU ≤180ms / 异步延迟隐藏"]:::gate'''

if '契约感知型动态 BNF State 2 校验' not in content:
    assert p64_target in content, 'p64_target not found'
    content = content.replace(p64_target, p64_repl, 1)

with open(path, 'w', encoding='utf-8') as f:
    f.write(content)

print("AI-WORLD_系统架构与开发工程总纲.md successfully patched!")
