# -*- coding: utf-8 -*-
"""
Patch 01_设计体系/游戏设计文档_GDD.md
Bump to v1.4.
Add Three Fundamental Declarations.
Add LeveragePower & Floor Protection to 3.3.
Enhance 4.3 GapReason in-game guidance.
Update 6.3 A+B+C dual-track grammar (294 total snippets) & session cooldown.
Update Appendix B async latency hiding and timeout contract.
"""
import re

path = '01_设计体系/游戏设计文档_GDD.md'
with open(path, 'r', encoding='utf-8') as f:
    content = f.read()

# 1. Update version and header
v_target = '> **文档版本**：v1.3 · 2026-10-24（勘误：附录 B 输入 Token 预算口径由"120～180"修正为"**≤180 目标（硬上限 220）**"，依据 0.5B POC W1 实测（扩展词表实测 104～170，详见验证方案 §0.5）；词表扩展为预算成立前提，工程细则见 TDD v2.3 §4.3）'
v_repl = '''> **文档版本**：v1.4 · 2026-10-30（正式定案：明确独立开发单机游戏基石、异步延迟隐藏拟真交互契约、段 B 实体/事实双轨语法拆分 294 片段、筹码把柄保底保护机制与 Windows DirectML 极速推理规约）
> **v1.3 · 2026-10-24（勘误：附录 B 输入 Token 预算口径修正为"≤180 目标（硬上限 220）"，依据 0.5B POC W1 实测）'''

if 'v1.4 · 2026-10-30' not in content:
    assert v_target in content, 'v_target not found'
    content = content.replace(v_target, v_repl, 1)

# 2. Add Section 1.0 立项三大基石与原则声明 before 1.1
gdd_10_target = '## 1.1 玩家高光时刻定义：从“机械对暗号”到“多域系统涌现”'
gdd_10_repl = '''## 1.0 立项三大基石与设计原则声明

在阅读与执行本设计文档前，必须确立三大根本立项认知：

1. **游戏性与玩家体验绝对第一（Game-First Principle）**：
   本项目本质是一个追求沉浸感、叙事张力与涌现乐趣的开放世界 RPG 游戏，而非学术算法课题或企业级重型软件项目。切忌脱离游戏语境过度站在纯软件工程形式主义的角度对其苛责。一切架构分层与算法约束，核心目的均是服务于玩家在开放世界中的探索自由度与心流体验。
2. **独立开发者验证原型定位（Solo Dev & Exploratory Testbed）**：
   本项目由独立开发者操盘全栈实现，首要使命是验证“0.5B 本地小模型驱动开放世界通用语义交互与任务流”这一核心创新玩法的落地可行性、表现力与商业游戏性价值。设计文档与规则系统的严密性，是为了**为单人全栈开发提供清晰的施工护栏，扫清逻辑死锁与状态遗漏，避免未来迭代时架构推倒重来**，而非追求 3A 大厂层级官僚化流程。
3. **专注 Windows PC 单机环境（Windows Standalone Platform Only）**：
   设计与运行环境 100% 聚焦于现代主流 Windows PC 单机平台，依托本地现代 GPU 算力（DirectML / CUDA）。多人网络同步、移动端与主机平台（PS5/Xbox）移植等复杂跨平台约束完全不在本阶段考虑范围内。

## 1.1 玩家高光时刻定义：从“机械对暗号”到“多域系统涌现”'''

if '## 1.0 立项三大基石与设计原则声明' not in content:
    assert gdd_10_target in content, 'gdd_10_target not found'
    content = content.replace(gdd_10_target, gdd_10_repl, 1)

# 3. Update Table of Contents in GDD Chapter 1
toc_target = '- [第一章：核心体验愿景与设计破局](#第一章核心体验愿景与设计破局)\n  - [1.1 玩家高光时刻定义：从“机械对暗号”到“多域系统涌现”](#11-玩家高光时刻定义从机械对暗号到多域系统涌现)'
toc_repl = '- [第一章：核心体验愿景与设计破局](#第一章核心体验愿景与设计破局)\n  - [1.0 立项三大基石与设计原则声明](#10-立项三大基石与设计原则声明)\n  - [1.1 玩家高光时刻定义：从“机械对暗号”到“多域系统涌现”](#11-玩家高光时刻定义从机械对暗号到多域系统涌现)'
if '- [1.0 立项三大基石与设计原则声明]' not in content:
    content = content.replace(toc_target, toc_repl, 1)

# 4. Update 3.3 in GDD: LeveragePower, Floor Protection, and Transparent UI
p33_target = r'''| **凭证筹码**<br/>(Evidence Leverage) | **通道三提交有效凭证**：<br/>`[T:LEVERAGE]` 旁证或越级把柄 | 门槛直接减免<br/>$-15 \sim -35$ | 凭证曝光风险；部分一次性涉案实物凭证交出后被销毁 | 出示异常账目让底层守卫产生越级忌惮；出示染血残片迫使凶嫌露出破绽 |

3. **情境破防实战体感**：
   - 面对 `[特质:怯懦]` 的守卫，交互前拔出武器或穿戴高阶军装（武装姿态）即可提供 $+10$ 威慑直接拉入绿色稳过区；
   - 面对 `[特质:贪婪]` 的商人或贪官，递交与其身价匹配的金钱特质筹码，获得门槛减免，但该受贿记录作为世界事实沉淀，后续可被政敌用作把柄；
   - 面对 `[特质:复仇心切]` 的鲍恩，出示其仇家订票逃离的情境事实，利用紧迫感消除最后 10 点心理门槛。'''

p33_repl = r'''| **凭证筹码**<br/>(Evidence Leverage) | **通道三提交有效凭证**：<br/>`[T:LEVERAGE]` 旁证或越级把柄 | 门槛直接减免<br/>`LeveragePower`<br/>($-15 \sim -35$) | 凭证曝光风险；部分一次性涉案实物凭证交出后被销毁 | 出示异常账目让底层守卫产生越级忌惮；出示染血残片迫使凶嫌露出破绽 |

3. **情境破防实战体感**：
   - 面对 `[特质:怯懦]` 的守卫，交互前拔出武器或穿戴高阶军装（武装姿态）即可提供 $+10$ 威慑直接拉入绿色稳过区；
   - 面对 `[特质:贪婪]` 的商人或贪官，递交与其身价匹配的金钱特质筹码，获得门槛减免，但该受贿记录作为世界事实沉淀，后续可被政敌用作把柄；
   - 面对 `[特质:复仇心切]` 的鲍恩，出示其仇家订票逃离的情境事实，利用紧迫感消除最后 10 点心理门槛。

4. **把柄保底保护机制（Leverage Floor Protection Guard）**：
   - 在 `[T:LEVERAGE]` 激活的临界博弈中，若玩家当前技能与凭证筹码总和极度匮乏（归一化差值 $\Delta_{\text{norm}} < -20$）：
   - 系统**严禁直接判决不可逆的大失败、关门永久敌对或扣减阵营声望**；
   - 系统安全柔性降级为 `[T:PARTIAL]` 启发引导反馈（如 *“这确实是个线索，但仅凭你现在的名望和这点旁证，根本无法让治安官立案……你得去把带公章的原件找来。”* ）；
   - 保护玩家尝试多样化解法的探索好奇心，确保玩家始终知道“下一步该去哪里补全缺口”。

5. **透明检定 UI 与交互呈现**：
   - 彻底摒弃暗骰黑盒。参考《辐射:新维加斯》与《极乐迪斯科》，投递台界面清晰呈现当前门槛 $T$、玩家技能裸值、`LeveragePower` (+15/+25/+35) 注入值与具体胜率百分比，让玩家每一次筹码选择都充满战略算计与掌控感。'''

if '把柄保底保护机制' not in content:
    assert p33_target in content, 'p33_target not found'
    content = content.replace(p33_target, p33_repl, 1)

# 5. Update 6.3 A+B+C Segment B dual-track and Segment C session cooldown
p63_target = r'''- **配置量降维奇迹**：配置总量为 $|A| + |B| + |C| = (30 \times 6) + (6 \times 7) + 30 = 180 + 42 + 30 = \mathbf{252}$ 条短句！
- **呈现丰富度**：呈现组合高达 $180 \times 42 \times 30 = \mathbf{226,800}$ 种不重样表达（兼容掩码实际放行约 60%，仍有 13 万种以上）！'''

p63_repl = r'''- **双轨语法分离（彻底消除“实物与事实”语法违和）**：
  为彻底解决“把既定事实/情报（如已荡平营地）当作实物道具说出‘递交了这件...’导致的严重出戏”，段 B（逻辑回应核心）在数据表底层按 `PayloadForm` 实行双轨配置：
  - **实物道具轨（EntityItem）**：句式模板聚焦物品承接（如 *“你出示的这件【{SubmittedItem}】确实是真品，但……”* ）；
  - **既定事实/情报轨（EventFact）**：句式模板聚焦事件承接（如 *“你提到的关于【{SubmittedItem}】这件事确实属实，但……”* ）；
- **配置量降维奇迹**：
  - 段 A（态度前缀）：$30 \text{ 原型} \times 6 \text{ 情绪} = 180$ 条；
  - 段 B（逻辑回应）：$6 \text{ 反馈} \times 7 \text{ 原因} \times 2 \text{ 载体形态 (实物 vs 事实)} = 84$ 条；
  - 段 C（个性口癖）：$30 \text{ 原型} = 30$ 条；
  - **全系统配置总量**：$180 + 84 + 30 = \mathbf{294}$ 条短句！独立开发者仅需 1~2 天即可全量录入完毕。
- **会话内口癖防疲劳冷却（Session Cooldown）**：
  NPC 的段 C 个性口癖（如 *“……杂种，别拿这种破烂糊弄我”* ）在单次连续对话会话中**仅播放一次**（或在发生重大情绪突变时触发），避免连续交涉时每句话结尾都重复同一口癖造成听觉疲劳。'''

if '双轨语法分离' not in content:
    assert p63_target in content, 'p63_target not found'
    content = content.replace(p63_target, p63_repl, 1)

# 6. Update Appendix B Async Latency Hiding & Timeout
appb_target = r'''- **降级路径（模型不可用时的安全网）** ：模型文件缺失、ONNX 初始化失败、单次推理超时（$> 50\text{ ms}$）或连续 3 次输出不合 BNF 时，系统**不阻塞玩家**，直接降级为确定性兜底：`UTagMatcher` 命中则照常放行；未命中则输出 `[T:PARTIAL][M:STAY][E:CALM][F:FB_04][G:MISS_IDENTITY_LINK]` 并播报"我听不明白你在说什么"类受控引导句。**降级期间通道一、通道二与全部原生标签交互完全不受影响**——这是"100% 确定性安全网"承诺的工程落地口径；'''

appb_repl = r'''- **异步交互与延迟隐藏契约**：
  - **GameThread 永不挂起**：玩家在投递台点击提交后，交互请求异步投递给后台 ONNX 推理线程（Windows PC 平台依托 DirectML GPU，耗时仅 15~30ms）；
  - **NPC 拟真反应动作遮掩（0.6s ～ 1.0s）**：提交瞬间 NPC 立即进入战术微动作动画包（如扶眼镜、凝视信物、皱眉思索），自然吸收掉推理时延，玩家体感无缝而逼真；
  - **软超时（600ms）**：平滑过渡至二级思索细节动画（冷哼、揉太阳穴），绝不画面僵死；
  - **硬超时（1500ms）**：触发保护性无损降级，主线程自动生成兜底符号 `[T:PARTIAL][M:STAY][E:CALM][F:FB_04][G:MISS_IDENTITY_LINK]`，NPC 播报疑惑短句（“抱歉，我一时没反应过来你的意思……”），任务状态完好无损，绝不卡死主线程或导致程序崩溃。
- **降级路径（模型不可用时的安全网）** ：模型文件缺失、ONNX 初始化失败、硬超时（$> 1500\text{ ms}$）或连续 3 次输出不合 BNF 时，系统**不阻塞玩家**，直接降级为确定性兜底：`UTagMatcher` 命中则照常放行；未命中则输出兜底 5 槽符号并播报受控引导句。**降级期间通道一、通道二与全部原生标签交互完全不受影响**——这是"100% 确定性安全网"承诺的工程落地口径；'''

if '异步交互与延迟隐藏契约' not in content:
    assert appb_target in content, 'appb_target not found'
    content = content.replace(appb_target, appb_repl, 1)

with open(path, 'w', encoding='utf-8') as f:
    f.write(content)

print("01_设计体系/游戏设计文档_GDD.md successfully patched!")
