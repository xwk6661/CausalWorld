# -*- coding: utf-8 -*-
path = 'README.md'
with open(path, 'r', encoding='utf-8') as f:
    text = f.read()

target1 = '顶层技术总纲 + 游戏设计 (GDD v1.3) + 技术规范 (TDD v2.5)'
repl1 = '顶层技术总纲 + 游戏设计 (GDD v1.4) + 技术规范 (TDD v2.5)'
if target1 in text:
    text = text.replace(target1, repl1, 1)

target2 = '│   ├── 游戏设计文档_GDD.md                    ← GDD 现行有效终版（v1.3：输入口径 ≤180/220 已回写）\n│   ├── 游戏技术规范_TDD.md                    ← TDD 现行有效终版（v2.4：State 9 放宽 + 词表扩展已回写）'
repl2 = '│   ├── 游戏设计文档_GDD.md                    ← GDD 现行有效终版（v1.4：独立开发单机基石、段 B 双轨语法 294 条与把柄保底已回写）\n│   ├── 游戏技术规范_TDD.md                    ← TDD 现行有效终版（v2.5：Windows DirectML GPU、动态 BNF State 2 伪证校验与异步延迟隐藏已回写）'
if target2 in text:
    text = text.replace(target2, repl2, 1)

with open(path, 'w', encoding='utf-8') as f:
    f.write(text)
print('README.md updated successfully.')
