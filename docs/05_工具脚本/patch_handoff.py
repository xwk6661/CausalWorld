# -*- coding: utf-8 -*-
path = '02_工程执行/HANDOFF.md'
with open(path, 'r', encoding='utf-8') as f:
    text = f.read()

target = '① 硬失败清零（负例增补 + `MOD:Forged\u00d7DECISIVE` 静态护栏）→ 1,300 复测；② KV cache 图重导出 + 骨架前缀复用 + 预算三口径复测（W5 §七）；③ 门禁五模拟交互语料回放脚本（§4.6）。'
repl = '① 硬失败清零（负例增补 + 契约感知型动态 BNF State 2 校验，非静态互斥，保留双重伪证对质合法路径）→ 1,300 复测；② Windows PC 首选 DirectML GPU (15~30ms) + 辅助 KV cache 图重导出 + 骨架前缀复用 + 预算三口径复测（W5 §七）；③ 门禁五模拟交互语料回放脚本（§4.6）。'

assert target in text, 'target not found'
text = text.replace(target, repl, 1)

with open(path, 'w', encoding='utf-8') as f:
    f.write(text)
print('HANDOFF.md updated successfully.')
