# -*- coding: utf-8 -*-
"""
Patch 02_工程执行/从零启动新项目构建指南与疑难杂症避坑宝典.md
1. Update Step 7 (1.7) with DirectML GPU setup, async latency-hiding contract (600ms soft / 1500ms hard).
2. Update 3.11 (HW-OOD-00093 Forgery Guard) to dynamic contract-aware BNF State 2 (prohibiting static lock that breaks @DOUBLE_FORGERY_EXPOSED).
3. Update 3.12 with Windows DirectML GPU priority.
4. Add 3.15 GameThread 50ms deadlock vs async latency hiding.
5. Add 3.16 Fact-as-Item grammar mismatch, Segment B dual-track split (294 total templates), and Segment C session cooldown.
"""
import re

path = '02_工程执行/从零启动新项目构建指南与疑难杂症避坑宝典.md'
with open(path, 'r', encoding='utf-8') as f:
    content = f.read()

# 1. Update 1.7 步骤七
s17_target = '''## 1.7 步骤七：集成 0.5B ONNX Runtime 极速路由与 10 状态动态 BNF 掩码

1. **引入 ONNX Runtime C++ API**：在 `ThirdParty/` 放置 ONNX Runtime 库；
2. **实装 10 状态动态 BNF 掩码器**：在逐 Token 解码循环中，强制非法 Logits 置为 $-\\infty$；
3. **词表扩展**：必须使用携带 ~74 个专属 Token 的分词器（保证输出 15 Tokens、输入 ≤180 Tokens）；
4. **降级兜底**：超时 >50ms 或异常时，立即产出兜底符号 `[T:PARTIAL][M:STAY][E:CALM][F:FB_04][G:MISS_IDENTITY_LINK]` 并熔断 5 分钟。'''

s17_repl = '''## 1.7 步骤七：集成 0.5B ONNX Runtime 极速路由与 10 状态动态 BNF 掩码

1. **引入 ONNX Runtime C++ API 与 DirectML**：在 `ThirdParty/` 放置 ONNX Runtime 动态库与 DirectML 头文件，Windows PC 平台优先启用 DirectML Execution Provider，实现在本地现代独立显卡上 **15～30ms 极速前向**，常驻显存 ~300MB；
2. **实装 10 状态动态 BNF 掩码器**：在逐 Token 解码循环中，强制非法 Logits 置为 $-\\infty$；State 2 实装**契约感知型伪证动态校验**，支持双重伪证对质合法路径；
3. **词表扩展**：必须使用携带 ~74 个专属 Token 的分词器（保证输出 15 Tokens、输入 ≤180 Tokens）；
4. **异步延迟隐藏与双阶段超时降级**：
   - 交互提交后 GameThread 永不挂起，NPC 播放 0.6s～1.0s 战术审视思索微动作遮掩延迟；
   - 软超时 600ms 平滑过渡至二级思索细节动作（揉太阳穴、冷哼）；
   - 硬超时 1500ms 或异常时，立即产出安全兜底符号 `[T:PARTIAL][M:STAY][E:CALM][F:FB_04][G:MISS_IDENTITY_LINK]`，NPC 播报通用疑惑短句，熔断 5 分钟且游戏永不卡死。'''

if 'DirectML Execution Provider' not in content:
    assert s17_target in content, 's17_target not found'
    content = content.replace(s17_target, s17_repl, 1)

# 2. Update 3.11 疑难 11 Forgery Guard
p311_target = '''### 3.11 [疑难 11] 自曝伪造凭证漏检引发一票否决 (HW-OOD-00093 真实漏检)

- **深坑症状**：W6 最终评测中，1,300 条样本出现唯一 1 条硬失败：凭证明确标注 `ACT:Passage.Forged`（伪造通行证），模型依然判决为 `DECISIVE` 铁证，触发零容忍一票否决。
- **事故根因**：训练数据中伪证样本主要集中在低级盗窃，缺少“高级背书契约 + 劣质伪证”的高维对抗样本，模型在该长尾特征组合下产生置信度过拟合。
- **实战避坑方案**：
  - **数据与工程双重兜底**：
    1. 数据侧增补 200 条「强效背书契约 × 自曝伪造载荷」的强负例进行增量微调；
    2. 部署侧在 C++ 推理引擎加装静态互斥硬护栏：
       `if (Payload.HasTag("Mod.Forged") && AIOut.Tier == ETier::Decisive) AIOut.Tier = ETier::Reject;`'''

p311_repl = '''### 3.11 [疑难 11] 自曝伪造凭证漏检引发一票否决 (HW-OOD-00093 真实漏检)

- **深坑症状**：W6 最终评测中，1,300 条样本出现唯一 1 条硬失败：凭证明确标注 `ACT:Passage.Forged`（伪造通行证），模型依然判决为 `DECISIVE` 铁证，触发零容忍一票否决。
- **事故根因**：训练数据中伪证样本主要集中在低级盗窃，缺少“高级背书契约 + 劣质伪证”的高维对抗样本，模型在该长尾特征组合下产生置信度过拟合。
- **实战避坑方案与避免静态硬护栏破绽**：
  - 早期曾草率提出加装静态硬编码互斥规则（`MOD:Forged × DECISIVE -> Reject`），但该规则会导致**合法的高光伪证对质剧情被误杀**（例如 `@DOUBLE_FORGERY_EXPOSED()` 任务中，玩家正是需要拿着两份伪造书信当面对质挑拨政敌，此时 `DECISIVE` 是合法且唯一的通关路径）；
  - **正确的实战避坑方案**：
    1. 数据侧增补 200 条「常规准入契约 × 自曝伪造载荷」的强负例进行增量微调；
    2. 部署侧实施 **契约感知型动态 BNF State 2 校验（Contract-Aware Dynamic Forgery Guard）**：
       在解码 State 1/2 时，C++ 掩码引擎实时查询当前微图谱候选契约集合。若当前候选契约明确声明接纳伪证（如声明了 `REQ_MOD:Doc.Letter.Forgery` 或 `@DOUBLE_FORGERY_EXPOSED` 谓词宏），则允许生成 `DECISIVE`；反之，若无任何候选契约接纳伪证，而玩家凭证携带了 `ACT:Passage.Forged` 或 `EAuthenticityTag::Forged_*`，则动态将 `DECISIVE` 的 Logits 强制置为 $-\\infty$。'''

if '契约感知型动态 BNF State 2 校验' not in content:
    assert p311_target in content, 'p311_target not found'
    content = content.replace(p311_target, p311_repl, 1)

# 3. Update 3.12 DirectML GPU note
p312_target = '''  - 修订三口径预算：Prefill ≤300ms / 每 Token 解码 ≤10ms / 端到端首响 ≤1.5s，完全契合玩家对话交互心理窗口。'''
p312_repl = '''  - 修订三口径预算：Prefill ≤300ms / 每 Token 解码 ≤10ms / 端到端首响 ≤1.5s，完全契合玩家对话交互心理窗口；
  - **Windows PC 单机平台 DirectML 破局**：在 Windows 平台直接调用 DirectML/CUDA 运行 ONNX，GTX 1650 即可跑出 15~30ms 前向时延，在工程初期直接解除了 CPU 算力挤占的燃眉之急。'''

if 'DirectML 破局' not in content:
    assert p312_target in content, 'p312_target not found'
    content = content.replace(p312_target, p312_repl, 1)

# 4. Add 3.15 and 3.16 to Chapter 3 and TOC
toc_p_target = '- [3.14 [疑难 14] 开放世界先斩后奏跳步摧毁核心叙事危机 (JUMPABLE 仲裁)](#314-疑难-14-开放世界先斩后奏跳步摧毁核心叙事危机-jumpable-仲裁)'
toc_p_repl = '''- [3.14 [疑难 14] 开放世界先斩后奏跳步摧毁核心叙事危机 (JUMPABLE 仲裁)](#314-疑难-14-开放世界先斩后奏跳步摧毁核心叙事危机-jumpable-仲裁)
  - [3.15 [疑难 15] 50ms 同步阻塞等待导致 GameThread 卡顿死锁](#315-疑难-15-50ms-同步阻塞等待导致-gamethread-卡顿死锁)
  - [3.16 [疑难 16] “事实当实物”语法出戏与段 B 实体/事实双轨拆分 (294 片段)](#316-疑难-16-事实当实物语法出戏与段-b-实体事实双轨拆分-294-片段)'''

if '3.15 [疑难 15]' not in content:
    assert toc_p_target in content, 'toc_p_target not found'
    content = content.replace(toc_p_target, toc_p_repl, 1)

end_target = '''### 3.14 [疑难 14] 开放世界先斩后奏跳步摧毁核心叙事危机 (JUMPABLE 仲裁)

- **深坑症状**：玩家在自由探索中提前跑进古墓拿到了龙石，随后直接提交给宫廷法师，导致雪漫城领主警告、主线龙袭等至关重要的紧急前置剧情被静默跳过，玩家一头雾水。
- **事故根因**：声明式任务图谱支持跨阶段先斩后奏（Preemptive Jump），但缺乏对关键叙事危机节点的拦截策略。
- **实战避坑方案**：
  - 任务节点引入 `JUMPABLE` 三档状态机仲裁：
    - `Full`（常规跑腿）：整段跳过，自动结算经验与清理寻路标记；
    - `Partial`（叙事锚点）：保留节点，自动改写接续台词（如“领主已听法仁加汇报，你竟已带回龙石！”）；
    - `Forbidden`（危机阻断）：强制中断超前跃迁，将当前目标锁定至该紧急叙事锚点（如必须先抵御龙袭）。

---
*(宝典完结 · 本文为 AI-WORLD 新项目从零启航与规避工程暗礁的最高实战法典)*'''

end_repl = '''### 3.14 [疑难 14] 开放世界先斩后奏跳步摧毁核心叙事危机 (JUMPABLE 仲裁)

- **深坑症状**：玩家在自由探索中提前跑进古墓拿到了龙石，随后直接提交给宫廷法师，导致雪漫城领主警告、主线龙袭等至关重要的紧急前置剧情被静默跳过，玩家一头雾水。
- **事故根因**：声明式任务图谱支持跨阶段先斩后奏（Preemptive Jump），但缺乏对关键叙事危机节点的拦截策略。
- **实战避坑方案**：
  - 任务节点引入 `JUMPABLE` 三档状态机仲裁：
    - `Full`（常规跑腿）：整段跳过，必须触发 `OnSkippedDefaultStateMutation` 补齐默认世界状态与关键物品清理，防止出现断头孤儿状态；
    - `Partial`（叙事锚点）：保留节点，自动改写接续台词（如“领主已听法仁加汇报，你竟已带回龙石！”）；
    - `Forbidden`（危机阻断）：强制中断超前跃迁，将当前目标锁定至该紧急叙事锚点（如必须先抵御龙袭）。

---

### 3.15 [疑难 15] 50ms 同步阻塞等待导致 GameThread 卡顿死锁

- **深坑症状**：早期试图在 GameThread 主线程中同步阻塞等待小模型推理结果，若规定 50ms 超时，遇系统偶发抖动或核显推理时频繁触发超时错误；若不设超时，主线程直接冻结无响应。
- **事故根因**：严禁在 GameThread 中执行任何 AI 前向推理！操作系统调度波动与着色器编译等背景任务必然打破严苛的毫秒级同步约束。
- **实战避坑方案**：
  - **实行异步 TaskGraph 投递与动画延迟隐藏**：
    1. 玩家点击投递时，主线程通过 `TaskGraph` 将任务异步分发给后台计算线程；
    2. NPC 在 GameThread 立即进入 0.6s～1.0s 的战术微动作动画包（审视信物、推眼镜、冷峻思索），将模型推理时延完美隐藏在 NPC 的生理反应时间中；
    3. 软超时 600ms 平滑过渡至二级思索细节动作（微表情变化），硬超时 1500ms 触发安全兜底输出，绝不死锁 GameThread。

---

### 3.16 [疑难 16] “事实当实物”语法出戏与段 B 实体/事实双轨拆分 (294 片段)

- **深坑症状**：当玩家提交既定世界事实（如 `[已荡平黑石山匪帮]`）时，NPC 查表播报的台词却是：“你递交的这件【已荡平黑石山匪帮营地】确实是真品，但缺少火漆印章”，语言逻辑荒谬，严重打破叙事沉浸感。
- **事故根因**：A+B+C 模板中的段 B（逻辑回应核心）在设计初期默认所有 Payload 都是可触摸的“物理实体道具（Item）”，未对“世界事实与情报（Fact/Clue）”进行语法承接分离。
- **实战避坑方案**：
  - **实施 PayloadForm 双轨语法配置**：
    - `DT_SemanticPayloads` 显式区分 `PayloadForm`（`EntityItem` 实物 vs `EventFact` 事实）；
    - 段 B 逻辑回应表拆分为双轨主键：
      - 实物轨（`EntityItem`）：*“你出示的这件【{SubmittedItem}】确实是真品，但……”*
      - 事实轨（`EventFact`）：*“你提到的关于【{SubmittedItem}】这件事确实属实，但……”*
    - 结合段 A（180 条）+ 段 B 双轨（84 条）+ 段 C（30 条），总配置量仅为 **294 条短句**；
    - 段 C（个性口癖）在 NPC 单次对话中引入冷却机制（Session Cooldown），避免每一句话结尾都重复口癖导致听觉疲劳。

---
*(宝典完结 · 本文为 AI-WORLD 新项目从零启航与规避工程暗礁的最高实战法典)*'''

if '3.15 [疑难 15]' not in content:
    assert end_target in content, 'end_target not found'
    content = content.replace(end_target, end_repl, 1)

with open(path, 'w', encoding='utf-8') as f:
    f.write(content)

print("02_工程执行/从零启动新项目构建指南与疑难杂症避坑宝典.md successfully patched!")
