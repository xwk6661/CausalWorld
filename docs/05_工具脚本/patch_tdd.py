# -*- coding: utf-8 -*-
"""
Patch 01_设计体系/游戏技术规范_TDD.md
Bump to v2.5.
Add Three Fundamental Declarations.
Update 1.4 Runtime Performance with Windows DirectML & Async Latency Hiding Contract.
Update 2.1 DataTables Schema with LeveragePower & PayloadForm dual-track.
Update 2.2 FSemanticEntry with LeveragePower & PayloadForm.
Update 2.4 ExecutePreemptiveJump with OnSkippedDefaultStateMutation.
Update 2.5 CalculateThreshold with LeveragePower, Floor Protection & Transparent UI.
Update 3.1 AssembleControlledFeedback with dual-track & session cooldown.
Update 3.3 BNF State 2 Dynamic Forgery Guard and Async Timeout (1500ms).
"""
import re

path = '01_设计体系/游戏技术规范_TDD.md'
with open(path, 'r', encoding='utf-8') as f:
    content = f.read()

# 1. Update Version and Header
v_target = '> **文档版本**：v2.4-Formal Spec (Dual-Layer Semantic Routing & 5-Slot BNF Architecture)'
v_repl = '''> **文档版本**：v2.5-Formal Spec (DirectML & Async Latency-Hiding Architecture)  
> **v2.5 变更摘要（2026-10-30，正式工程定案）**：全面吸收评审专家意见并固化三大基石：① 确立 Windows PC 单机定位，小模型前向首选 DirectML/CUDA GPU 加速（时延 15～30ms，常驻显存 ~300MB），彻底摆脱纯 CPU 线程挤占；② 推行 GameThread 零阻塞的异步延迟隐藏契约（NPC 0.6s～1.0s 审视思索动画，600ms 软超时过渡微表情，1500ms 硬超时无损降级）；③ 修复 HW-OOD-00093 硬失败：实施契约感知型动态 BNF State 2 校验（探查候选契约是否接纳伪证，禁止静态硬编码互斥，保留双重伪证对质合法路径）；④ 台词段 B 实行 EntityItem（实物）与 EventFact（事实）双轨语法分离（全系统 294 条片段），段 C 引入会话内口癖防疲劳冷却；⑤ 数值侧增设 `LeveragePower` (+15/+25/+35) 与把柄保底保护机制（$\\Delta < -20$ 柔性降级为 PARTIAL 引导，禁止惩罚性暴毙）；⑥ 先斩后奏 Full 跳步引入 `OnSkippedDefaultStateMutation` 补齐默认世界状态。  
> **v2.4 变更摘要（2026-10-24，勘误）**：修复 W1 发现 #2——§5.4 用例一路径 B 的预期输出 `LEVERAGE + MISS_AUTH_SEAL` 在 §3.3 State 9 原规则三下掩码不可达的自相矛盾。处置：**放宽 State 9**，`LEVERAGE` 档额外开放 `MISS_IDENTITY_LINK | MISS_LETHAL_STATE | MISS_AUTH_SEAL`（`DECISIVE` 仍维持仅 NONE|REASON_*），保留"方向正确但差实锤时仍告知玩家缺什么"的精准探索引导能力（对齐 GDD §4.3 语义）；§5.4-1B 加注合法性说明。数据侧 `gen_dataset.py` 的合法性断言已同步，已封存数据经复核无需重生成。'''

if 'v2.5-Formal Spec' not in content:
    assert v_target in content, 'v_target not found'
    content = content.replace(v_target, v_repl, 1)

# 2. Add Section 1.0 立项三大基石与技术原则声明
tdd_10_target = '## 1.1 架构演进定案：“留其坚固底座，换其错位大脑”对照表'
tdd_10_repl = '''## 1.0 立项三大基石与技术原则声明

在阅读与执行本工程规范前，开发团队与架构评审必须在思想与工程边界层面对齐三大立项基石：

1. **游戏性与沉浸体验第一（Game-First Principle）**：
   本项目本质是一个具有创新交互机制的开放世界 RPG 游戏，而非学术研究或大厂企业级重型软件基建。切忌脱离游戏语境过度站在纯软件工程形式主义或微服务拆分的角度对其苛责。一切技术选型、架构分层与算法约束的唯一目的，是服务于玩家在开放世界中的探索自由度、叙事交互张力与心流反馈。
2. **独立开发者验证原型定位（Solo Dev & Exploratory Testbed）**：
   本项目定位于由独立开发者全栈实现的测试与验证原型（Testbed & Playable Prototype），旨在验证“0.5B 本地小模型驱动开放世界通用语义交互与任务流”这一核心创新思路的可行性、表现力与商业游戏性价值。文档架构的完备性与数学严密性，核心目的是**为单人全栈开发提供清晰的施工护栏，扫清逻辑死锁与状态遗漏，避免后续迭代推倒重来**，而非追求 3A 大厂层级官僚化流程。
3. **专注 Windows PC 单机环境（Windows Standalone Platform Only）**：
   研发与运行环境 100% 聚焦于现代主流 Windows PC 单机平台，依托本地现代 GPU 算力（DirectML / CUDA）。多人网络同步、移动端与主机平台（PS5/Xbox）移植等跨平台约束完全不在本阶段考虑范围内。

## 1.1 架构演进定案：“留其坚固底座，换其错位大脑”对照表'''

if '## 1.0 立项三大基石与技术原则声明' not in content:
    assert tdd_10_target in content, 'tdd_10_target not found'
    content = content.replace(tdd_10_target, tdd_10_repl, 1)

# 3. Update Table of Contents in Chapter 1
toc_target = '- [第一章：系统架构总纲与工程边界协议](#第一章系统架构总纲与工程边界协议)\n  - [1.1 架构演进定案：“留其坚固底座，换其错位大脑”对照表](#11-架构演进定案留其坚固底座换其错位大脑对照表)'
toc_repl = '- [第一章：系统架构总纲与工程边界协议](#第一章系统架构总纲与工程边界协议)\n  - [1.0 立项三大基石与技术原则声明](#10-立项三大基石与技术原则声明)\n  - [1.1 架构演进定案：“留其坚固底座，换其错位大脑”对照表](#11-架构演进定案留其坚固底座换其错位大脑对照表)'
if '- [1.0 立项三大基石与技术原则声明]' not in content:
    content = content.replace(toc_target, toc_repl, 1)

# 4. Update 1.4 Runtime Performance
p14_pattern = re.compile(r'## 1\.4 运行时性能预算与硬件分级承诺表[\s\S]*?(?=---\s*\n\s*# 第二章)')

p14_new = r'''## 1.4 运行时性能预算与硬件分级承诺表

> **Token 预算双重口径隔离与性能实测注记（v2.5-Formal）**：
> 1. **微图谱自身净预算（Micrograph DSL Budget）**：控制在 **≤180 Tokens 目标（硬上限 220 Tokens；扩展词表实测 104～170 Tokens）**；
> 2. **送入模型整序列总预算（Full Prefill Input Length）**：包含骨架 Prompt（~330 Tokens）+ 微图谱（≤220 Tokens）+ 模板符，实测前向为 **p50 ≈ 502 Tokens / max ≈ 542 Tokens**，受控于 SFT 训练上限 `max_len = 640`；
> 3. **Windows 单机硬件路径与异步延迟隐藏定案**：针对 Windows PC 单机平台，系统首选 **DirectML / CUDA GPU 极速推理（前向耗时 15～30ms，显存常驻 ~300MB）**，彻底避免 CPU 线程饥饿；辅以 KV Cache 重导出 CPU INT4 作为低配轻薄本兜底（≤180ms）。同时实行 **0.6s～1.0s NPC 审视动作延迟隐藏** 与 **600ms 软超时 / 1500ms 硬超时** 机制。

| 性能指标 | Windows PC 主力配置（DirectML / CUDA，GTX 1650 / RTX 3060+） | 家用轻薄本 / 核显兜底（CPU INT4，Intel Iris Xe / AMD 780M / 6核CPU） | 底层工程保障与兜底机制 |
| :--- | :--- | :--- | :--- |
| **小模型常驻显存/内存** | **$\le 350\text{ MB}$ VRAM**（DirectML/CUDA 驻留） | $\le 380\text{ MB}$ 共享系统内存 | 模型专职语义路由，剥离所有多模态参数；单实例常驻。目前 INT4 为 808MB，需完成 embedding 低位宽化攻关 |
| **微图谱净输入长度** | **≤180 Tokens 目标**（硬上限 220；扩展词表实测 104～170） | **≤180 Tokens 目标**（硬上限 220；扩展词表实测 104～170） | 前置候选召回截断 Top-3 + STAY，Payload ≤ 3 项；**词表扩展（§4.3）为硬前提** |
| **整序列 Prefill 输入** | 实测 p50 ≈ 502 / max ≈ 542 Tokens (上限 640) | 实测 p50 ≈ 502 / max ≈ 542 Tokens (上限 640) | 骨架 Prompt (~330) + 微图谱 (≤220) + 模板；计算量 ~530 GFLOP |
| **输出序列长度** | **12～16 Tokens**（5 槽定长紧凑符号串，实测 15） | **12～16 Tokens**（5 槽定长紧凑符号串，实测 15） | 采用 `[T:..][M:..][E:..][F:..][G:..]` 局部索引编码，消除自然语言与长节点字符串解码开销 |
| **前向推理时延** | **15～30 ms**（DirectML GPU 首响） | **≤ 180 ms**（完成 KV Cache 重导出后的目标） | **Windows PC 优先走 DirectML/CUDA**，完全规避 CPU 线程饥饿与操作系统调度竞争 |
| **静态标签分流率** | $\ge 80\%$ 交互由静态 Tag 拦截 | $\ge 80\%$ 交互由静态 Tag 拦截 | `UTagMatcher` 亚毫秒响应，模型调用降至极低频次；待执行前置条件 3 补测验证 |
| **后台异步摊销调度** | 单次微批 $\le 10\text{ ms}$（P1/P2 队列） | 跨帧异步摊销，每帧算力 $\le 3\text{ ms}$ | 后台推演队列分摊执行，严禁前台掉帧 |
| **语法与状态合规率** | BNF 语法合规率 100%；状态机幻觉 0% | BNF 语法合规率 100%；状态机幻觉 0% | C++ 10 状态动态 BNF 掩码自回归逐 step 强制非法 Logits 为 $-\infty$ |

### 异步交互延迟隐藏契约（Async Latency Hiding Contract）

彻底废除“GameThread 同步阻塞等待模型推理”的设计：
1. **NPC 审视与思索动作遮掩（0.6s ～ 1.0s）**：
   - 交互提交后，GameThread 永不挂起，请求异步投递至后台 TaskGraph 线程；
   - NPC 立即播放战术微动作动画包（如扶眼镜、凝视信物、战术后仰、沉吟思索），0.6s～1.0s 的自然拟真反应时间完美覆盖 DirectML 15~30ms 推理，玩家体感不仅无卡顿，反而强化了 NPC 的严肃博弈感。
2. **软超时（600ms）——微表情平滑过渡**：
   - 若偶发后台计算或低配核显推理超过 600ms，NPC 自动平滑过渡至二级思索细节动作（如皱眉、轻哼、敲击桌面），无缝衔接动画，绝不让画面静止僵死。
3. **硬超时（1500ms）——保护性无损降级**：
   - 若 1500ms 内后台推理未返回（极端系统负载或显存溢出），触发熔断超时降级；
   - 主线程自动注入安全兜底输出：`[T:PARTIAL][M:STAY][E:CALM][F:FB_04][G:MISS_IDENTITY_LINK]`；
   - NPC 播报疑惑短句（“抱歉，我一时没反应过来你的意思……”），任务状态完好无损，绝不卡死主线程或导致程序崩溃。

'''

if '### 异步交互延迟隐藏契约（Async Latency Hiding Contract）' not in content:
    assert p14_pattern.search(content), 'p14_pattern not found'
    content = p14_pattern.sub(lambda m: p14_new, content, count=1)

# 5. Update 2.1 DataTables Schema
m1_target = '''1. **`DT_SemanticPayloads`（结构化原子标签载荷表）**：
   - `PayloadTag` (`FGameplayTag`): 唯一标识。
   - `DisplayName` (`FText`): 本地化 UI 显示名称（仅用于前端展示与台词槽位填空，**不输入给 AI**）。
   - `NativeFuncTags` (`FGameplayTagContainer`): 供模块三 `USmartObjectComponent` 进行 0 AI 原生单维匹配的功能标签（如 `Tool.Pry`、`Consumable.Alcohol`）。
   - `AtomicTuple` (`FPayloadAtomicTuple`): 五维原子属性标签组（替代原自然语言描述）。'''

m1_repl = '''1. **`DT_SemanticPayloads`（结构化原子标签载荷表）**：
   - `PayloadTag` (`FGameplayTag`): 唯一标识。
   - `DisplayName` (`FText`): 本地化 UI 显示名称（仅用于前端展示与台词槽位填空，**不输入给 AI**）。
   - `PayloadForm` (`EPayloadForm`): 载体形态（`EntityItem` 实物道具 / `EventFact` 既定事实与情报），用于驱动 A+B+C 段 B 语法分支。
   - `NativeFuncTags` (`FGameplayTagContainer`): 供模块三 `USmartObjectComponent` 进行 0 AI 原生单维匹配的功能标签（如 `Tool.Pry`、`Consumable.Alcohol`）。
   - `AtomicTuple` (`FPayloadAtomicTuple`): 五维原子属性标签组（替代原自然语言描述）。
   - `LeveragePower` (`int32`): 筹码效力加权值，标准阶梯为：标准旁证 (+15) / 重大把柄 (+25) / 绝密死穴 (+35)。'''

if 'LeveragePower' not in content:
    assert m1_target in content, 'm1_target not found'
    content = content.replace(m1_target, m1_repl, 1)

m4_target = '''4. **`DT_CompositionalDialogues`（正交三段式受控台词字典体系，彻底消灭乘法爆炸）**：
   - **`DT_DialogueFragments_Prefix`（段 A·态度前缀表）**：
     - 主键：`(VoiceArchetypeTag, EmotionTag [E])`；
     - 字段：`PrefixText`（如 *“（手按在枪套上，冷笑一声）”*）；配置量约 30 × 6 = 180 条；
   - **`DT_DialogueFragments_Core`（段 B·逻辑回应表）**：
     - 主键：`(FeedbackTag [F], GapReasonTag [G])`，与 NPC 原型解耦；
     - 字段：`CoreTemplate`（包含 `{SubmittedItem}` 与 `{NodeHintText}` 占位符受控插值）；配置量约 6 × 7 = 42 条（其中约 40% 组合被 `DT_FragCompat` 屏蔽，实际需写约 26 条）；
   - **`DT_DialogueFragments_Tail`（段 C·个性口癖表）**：
     - 主键：`(VoiceArchetypeTag)`；
     - 字段：`TailText`（如 *“……我劝你最好别拿这种半吊子东西糊弄我。”*）；配置量约 30 条；
   - **`DT_FragCompat`（语义兼容掩码表）**：
     - 二维布尔矩阵 `(EmotionTag, FeedbackTag) -> bool bAllowed`，屏蔽语义冲突组合（如 `[E:PANIC]` 阻断 `[F:FB_01]` 抓捕宣告）。配置量仅数十条布尔值。'''

m4_repl = '''4. **`DT_CompositionalDialogues`（正交三段式受控台词字典体系，彻底消灭乘法爆炸）**：
   - **`DT_DialogueFragments_Prefix`（段 A·态度前缀表）**：
     - 主键：`(VoiceArchetypeTag, EmotionTag [E])`；
     - 字段：`PrefixText`（如 *“（手按在枪套上，冷笑一声）”*）；配置量约 30 × 6 = 180 条；
   - **`DT_DialogueFragments_Core`（段 B·逻辑回应表）**：
     - 主键：`(FeedbackTag [F], GapReasonTag [G], PayloadForm)`，双轨语法分离：
       - `EntityItem` 实物道具轨（如 *“你递交的这件{SubmittedItem}……”*）
       - `EventFact` 事实线索轨（如 *“你提到的关于{SubmittedItem}这件事……”*）
     - 字段：`CoreTemplate`（包含 `{SubmittedItem}` 与 `{NodeHintText}` 占位符受控插值）；配置量 6 × 7 × 2 = 84 条模板，彻底消除“把事实当实物”的语法违和；
   - **`DT_DialogueFragments_Tail`（段 C·个性口癖表）**：
     - 主键：`(VoiceArchetypeTag)`；
     - 字段：`TailText`（如 *“……我劝你最好别拿这种半吊子东西糊弄我。”*）；配置量约 30 条；支持会话内口癖防疲劳冷却（Session Cooldown），单次对话不重复触发；
   - **`DT_FragCompat`（语义兼容掩码表）**：
     - 二维布尔矩阵 `(EmotionTag, FeedbackTag) -> bool bAllowed`，屏蔽语义冲突组合（如 `[E:PANIC]` 阻断 `[F:FB_01]` 抓捕宣告）。配置量仅数十条布尔值。
   - **片段总计规模**：180 + 84 + 30 = 294 条，加法正交组合覆盖海量情境，极大减轻独立开发者配表负担。'''

if 'PayloadForm, 双轨语法分离' not in content:
    assert m4_target in content, 'm4_target not found'
    content = content.replace(m4_target, m4_repl, 1)

# 6. Update 2.2 FSemanticEntry with PayloadForm and LeveragePower
fse_target = '''    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag QuestTag; // 轻量任务匹配标签，用于 UI 静态高亮与排序扫描
};'''

fse_repl = '''    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag QuestTag; // 轻量任务匹配标签，用于 UI 静态高亮与排序扫描

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    EPayloadForm PayloadForm = EPayloadForm::EntityItem; // 载体形态: EntityItem(实物道具) vs EventFact(既定事实/情报)

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 LeveragePower = 15; // 筹码效力值: 标准(+15) / 重大(+25) / 绝密(+35)
};'''

if 'EPayloadForm PayloadForm' not in content:
    assert fse_target in content, 'fse_target not found'
    content = content.replace(fse_target, fse_repl, 1)

# 7. Update 2.4 ExecutePreemptiveJump with OnSkippedDefaultStateMutation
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

# 8. Update 2.5 LeveragePower and Floor Protection
p25_target = r'''1. **动态门槛 $T$ 计算公式**：
   $$
   T = \text{BaseDifficulty} + \text{NPC.PersonalityMod} - \text{AnchorDeterrenceMod} - \text{SemanticPayloadMod}(\text{Tier})
   $$
   - `[T:DECISIVE]`：$\text{SemanticPayloadMod} = 100 \implies T \le 0$，免除掷骰，直接跃迁；
   - `[T:LEVERAGE]`：注入 $\text{SemanticPayloadMod} \in [+15, +35]$，激活临界博弈；
   - `[T:PARTIAL]` / `[T:REJECT]`：不触发减免，维持原节点。'''

p25_repl = r'''1. **动态门槛 $T$ 计算公式**：
   $$
   T = \text{BaseDifficulty} + \text{NPC.PersonalityMod} - \text{AnchorDeterrenceMod} - \text{LeveragePower}
   $$
   - `[T:DECISIVE]`：$\text{LeveragePower} \ge 100 \implies T \le 0$，免除掷骰，直接跃迁；
   - `[T:LEVERAGE]`：根据凭证注入 $\text{LeveragePower} \in [+15, +35]$（标准旁证 +15 / 重大把柄 +25 / 绝密死穴 +35），激活临界博弈；
   - `[T:PARTIAL]` / `[T:REJECT]`：不触发减免，维持原节点。'''

if '动态门槛 $T$ 计算公式' in content and 'SemanticPayloadMod' in content:
    assert p25_target in content, 'p25_target not found'
    content = content.replace(p25_target, p25_repl, 1)

p25_part2_target = r'''   - **绝对稳败区（$\Delta_{\text{norm}} < -10$）**：强推必败并恶化关系。'''
p25_part2_repl = r'''   - **绝对稳败区（$\Delta_{\text{norm}} < -10$）**：强推必败并恶化关系。

4. **把柄保底保护机制（Leverage Floor Protection Guard）**：
   - 在 `[T:LEVERAGE]` 激活的临界博弈中，若玩家当前技能与凭证筹码总和极度匮乏（归一化差值 $\Delta_{\text{norm}} < -20$）：
   - 系统**严禁直接判决不可逆的大失败、关门永久敌对或扣减阵营声望**；
   - 系统安全柔性降级为 `[T:PARTIAL]` 启发引导反馈（如 *“这确实是个线索，但仅凭你现在的名望和这点旁证，根本无法让治安官立案……你得去把带公章的原件找来。”* ）；
   - 保护玩家尝试多样化解法的探索好奇心，确保玩家始终知道“下一步该去哪里补全缺口”。

5. **透明检定 UI 与交互呈现**：
   - 彻底摒弃暗骰黑盒。参考《辐射:新维加斯》与《极乐迪斯科》，投递台界面清晰呈现当前门槛 $T$、玩家技能裸值、`LeveragePower` (+15/+25/+35) 注入值与具体胜率百分比，让玩家每一次筹码选择都充满战略算计与掌控感。'''

if '把柄保底保护机制' not in content:
    assert p25_part2_target in content, 'p25_part2_target not found'
    content = content.replace(p25_part2_target, p25_part2_repl, 1)

# 9. Update 3.1 AssembleControlledFeedback
p31_target = '''         // 2. 正交分段查表提取 (整句方案需 30×6×6×7 = 7,560 条，正交后仅需 252 条)
         FText A_Prefix = PrefixTable->FindRow(NPCComp->VoiceArchetypeTag, DialogueEmotion).PrefixText;
         FText B_Core   = CoreTable->FindRow(AIOut.FeedbackTag, AIOut.GapReasonTag).CoreTemplate;
         FText C_Tail   = TailTable->FindRow(NPCComp->VoiceArchetypeTag).TailText;

         // 3. 槽位受控安全插值 (仅在 B 段内填充)
         FFormatNamedArguments Args;
         Args.Add("SubmittedItem", Payload.DisplayName);
         Args.Add("NodeHintText", Node.NodeHintText);
         FText FormattedCore = FText::Format(B_Core, Args);

         // 4. 拼装呈现: A + B + C
         return FText::Format(FText::FromString(TEXT("{0} {1} {2}")), A_Prefix, FormattedCore, C_Tail);'''

p31_repl = '''         // 2. 正交分段查表提取 (A + B双轨语法 + C会话冷却，共 294 条)
         FText A_Prefix = PrefixTable->FindRow(NPCComp->VoiceArchetypeTag, DialogueEmotion).PrefixText;
         
         // B 段双轨查表: 依 PayloadForm (EntityItem 实物 vs EventFact 事实) 索取不同句式模板 (共 84 条)
         FText B_Core   = CoreTable->FindRow(AIOut.FeedbackTag, AIOut.GapReasonTag, Payload.PayloadForm).CoreTemplate;
         
         // C 段个性口癖: 单次对话会话内防疲劳冷却保护
         FText C_Tail = FText::GetEmpty();
         if (!NPCComp->bPlayedTailInCurrentSession) {
             C_Tail = TailTable->FindRow(NPCComp->VoiceArchetypeTag).TailText;
             const_cast<USpecialStatsComponent*>(NPCComp)->bPlayedTailInCurrentSession = true;
         }

         // 3. 槽位受控安全插值 (仅在 B 段内填充)
         FFormatNamedArguments Args;
         Args.Add("SubmittedItem", Payload.DisplayName);
         Args.Add("NodeHintText", Node.NodeHintText);
         FText FormattedCore = FText::Format(B_Core, Args);

         // 4. 拼装呈现: A + B (+ C)
         if (C_Tail.IsEmpty()) {
             return FText::Format(FText::FromString(TEXT("{0} {1}")), A_Prefix, FormattedCore);
         }
         return FText::Format(FText::FromString(TEXT("{0} {1} {2}")), A_Prefix, FormattedCore, C_Tail);'''

if 'bPlayedTailInCurrentSession' not in content:
    assert p31_target in content, 'p31_target not found'
    content = content.replace(p31_target, p31_repl, 1)

# 10. Update 3.3 State 2 Dynamic BNF Mask for Forgery
p33_bnf_target = '''State 0~7: 生成 [T:..][M:..][E:..][F:..
State 8:   必须生成 "][G:"
State 9:   动态条件掩码约束：
           - 若 State 1 为 PARTIAL：仅开放 MISS_IDENTITY_LINK | MISS_LETHAL_STATE | MISS_AUTH_SEAL
           - 若 State 7 为 FB_WRONG_NPC：强制锁死 REASON_NO_JURISDICTION
           - 若 State 1 为 DECISIVE：仅开放 NONE | REASON_RANK_FEAR | REASON_SELF_GUILT
           - 若 State 1 为 LEVERAGE：开放 NONE | REASON_RANK_FEAR | REASON_SELF_GUILT
             | MISS_IDENTITY_LINK | MISS_LETHAL_STATE | MISS_AUTH_SEAL
             (v2.4 放宽：修复 §5.4 用例一 路径B 预期输出不可达矛盾，保留
              LEVERAGE 场景"差实锤仍告知缺什么"的精准引导能力)
State 10:  必须生成 "]" 并立即触发 EOS'''

p33_bnf_repl = r'''State 0~1: 生成 "[T:" 以及 <Tier> (DECISIVE / LEVERAGE / PARTIAL / REJECT)
State 2:   强制生成 "][M:"，并执行**契约感知型动态伪证校验（Contract-Aware Dynamic Forgery Guard）**：
           - 针对 `HW-OOD-00093` 历史硬失败（携带伪造凭证误判 DECISIVE），**严禁采用静态硬编码互斥规则（避免破坏 `@DOUBLE_FORGERY_EXPOSED()` 等合法伪证当面对质任务）**；
           - 掩码引擎实时查询当前微图谱候选契约集合：
             - 若候选契约明确声明接纳伪证（如声明 `REQ_MOD:Doc.Letter.Forgery` 或 `@DOUBLE_FORGERY_EXPOSED` 宏），允许生成 `DECISIVE`；
             - 若无任何候选契约接纳伪证，且递交凭证中带有 `ACT:Passage.Forged` 或 `EAuthenticityTag::Forged_*`，则动态将 `DECISIVE` 的 Logit 置为 $-\infty$；
           - 同时限制 `[M]` 槽只能从微图谱实际列出的候选别名（N1/N2/N3/STAY）中选取，未列出者置为 $-\infty$。
State 3~7: 生成 "[E:..][F:.."
State 8:   必须生成 "][G:"
State 9:   动态条件掩码约束：
           - 若 State 1 为 PARTIAL：仅开放 MISS_IDENTITY_LINK | MISS_LETHAL_STATE | MISS_AUTH_SEAL
           - 若 State 7 为 FB_WRONG_NPC：强制锁死 REASON_NO_JURISDICTION
           - 若 State 1 为 DECISIVE：仅开放 NONE | REASON_RANK_FEAR | REASON_SELF_GUILT
           - 若 State 1 为 LEVERAGE：开放 NONE | REASON_RANK_FEAR | REASON_SELF_GUILT
             | MISS_IDENTITY_LINK | MISS_LETHAL_STATE | MISS_AUTH_SEAL
             (v2.4 放宽：修复 §5.4 用例一 路径B 预期输出不可达矛盾，保留
              LEVERAGE 场景"差实锤仍告知缺什么"的精准引导能力)
State 10:  必须生成 "]" 并立即触发 EOS'''

if '契约感知型动态伪证校验' not in content:
    assert p33_bnf_target in content, 'p33_bnf_target not found'
    content = content.replace(p33_bnf_target, p33_bnf_repl, 1)

# 11. Update 3.3 Section IV Timeout & Downgrade
p33_down_target = r'''2. 单次推理耗时 $> 50\text{ ms}$（超过人类无感知窗口）；'''
p33_down_repl = r'''2. 单次推理硬超时 $> 1500\text{ ms}$（触发熔断降级；600ms 平滑过渡微表情，NPC 0.6~1.0s 审视动作延迟隐藏）；'''
if '硬超时 > 1500' not in content:
    assert p33_down_target in content, 'p33_down_target not found'
    content = content.replace(p33_down_target, p33_down_repl, 1)

with open(path, 'w', encoding='utf-8') as f:
    f.write(content)

print("01_设计体系/游戏技术规范_TDD.md successfully patched!")
