# -*- coding: utf-8 -*-
path = '01_设计体系/文档演进与关系梳理.md'
with open(path, 'r', encoding='utf-8') as f:
    text = f.read()

target1 = '当前**唯一有效**的交付物是 `游戏设计文档_GDD.md`（GDD v1.3，曾用名《游戏设计文档.md》）与 `游戏技术规范_TDD.md`（TDD v2.4，曾用名《游戏技术文档.md》）'
repl1 = '当前**唯一有效**的交付物是 `游戏设计文档_GDD.md`（GDD v1.4，曾用名《游戏设计文档.md》）与 `游戏技术规范_TDD.md`（TDD v2.5，曾用名《游戏技术文档.md》）'

if target1 in text:
    text = text.replace(target1, repl1, 1)

target2 = '| `游戏设计文档_GDD.md` | ⑤ 终稿 | 650 行 | **现行有效 · v1.3** | GDD 终稿；v1.2 修正枚举基数与台词核算，新增 §6.5 边界负面清单、附录 C 枚举权威表；v1.3 勘误附录 B Token 预算口径（≤180 目标，W1 实测依据） |'
repl2 = '| `游戏设计文档_GDD.md` | ⑤ 终稿 | 650 行 | **现行有效 · v1.4** | GDD 终稿；v1.4 明确独立开发单机游戏基石、异步延迟隐藏拟真交互契约、段 B 实体/事实双轨语法拆分 294 片段、筹码把柄保底保护机制与 Windows DirectML 极速推理规约 |'

if target2 in text:
    text = text.replace(target2, repl2, 1)

target3 = '| `游戏技术规范_TDD.md` | ⑤ 终稿 | 1057 行 | **现行有效 · v2.4** | TDD 终稿；v2.2 补谓词树、降级路径、标签治理与门禁分工，组件更名 `USpecialStatsComponent`；v2.3 勘误 Token 实测值并确立词表扩展前提（§4.3）；v2.4 State 9 放宽（LEVERAGE 开放 MISS_*，W1 发现 #2 勘误） |'
repl3 = '| `游戏技术规范_TDD.md` | ⑤ 终稿 | 1057 行 | **现行有效 · v2.5** | TDD 终稿；v2.5 DirectML 极速推理 (15~30ms) 与 TaskGraph 异步延迟隐藏契约、动态 BNF State 2 伪证校验、段 B 双轨语法分离 (294 条)、筹码效力值与把柄保底保护机制 |'

if target3 in text:
    text = text.replace(target3, repl3, 1)

target4 = 'FIX --> GDD["<b>游戏设计文档_GDD.md</b> v1.3<br/>GDD 终稿"]:::final'
repl4 = 'FIX --> GDD["<b>游戏设计文档_GDD.md</b> v1.4<br/>GDD 终稿"]:::final'
if target4 in text:
    text = text.replace(target4, repl4, 1)

target5 = 'FIX --> TDD["<b>游戏技术规范_TDD.md</b> v2.4<br/>TDD 终稿<br/>+ 5.5 标签治理 / 5.6 200 例回归"]:::final'
repl5 = 'FIX --> TDD["<b>游戏技术规范_TDD.md</b> v2.5<br/>TDD 终稿<br/>+ 5.5 标签治理 / 5.6 200 例回归"]:::final'
if target5 in text:
    text = text.replace(target5, repl5, 1)

target6 = '- **`游戏技术规范_TDD.md`（现行 v2.4）**：'
repl6 = '- **`游戏技术规范_TDD.md`（现行 v2.5）**：'
if target6 in text:
    text = text.replace(target6, repl6, 1)

with open(path, 'w', encoding='utf-8') as f:
    f.write(text)
print('01_设计体系/文档演进与关系梳理.md updated successfully.')
