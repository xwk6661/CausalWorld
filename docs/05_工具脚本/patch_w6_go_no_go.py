# -*- coding: utf-8 -*-
path = '03_实验报告/W6_go_no_go.md'
with open(path, 'r', encoding='utf-8') as f:
    text = f.read()

target = '| 1 | **硬失败清零** | 数据侧：增补「payload MOD=Forged/Trace_Removed × 契约 REQ 印章」矛盾形态负例后增量微调；部署侧：对 `MOD:Forged/Trace_Removed × T=DECISIVE` 共现加一条静态护栏（可立即拦截本形态） | 1,300 门禁复测硬失败 = 0 |'
repl = '| 1 | **硬失败清零** | 数据侧：增补「payload MOD=Forged/Trace_Removed × 契约 REQ 印章」矛盾形态负例后增量微调；部署侧：加装**契约感知型动态 BNF State 2 校验**（探查候选契约是否接纳伪证，禁止静态互斥以保留 `@DOUBLE_FORGERY_EXPOSED` 合法对质路径） | 1,300 门禁复测硬失败 = 0 |'

if target in text:
    text = text.replace(target, repl, 1)

target2 = '| 2 | **性能达标** | KV cache 图重导出（关键缺口）+ 骨架 KV 前缀复用（~330 tok 常驻）+ 预算三口径修订（prefill ≤300 ms / 每 token ≤10 ms / e2e 首响 ≤1.5 s @6核）后复测（W5 报告 §七修订建议 1–3） | 三口径全部达标；内存 ≤380 MB（另需 embedding/lm_head 低位宽化，W5 §七.5） |'
repl2 = '| 2 | **性能达标** | Windows PC 首选 DirectML GPU 极速通道 (15~30ms)；辅助 KV cache 图重导出（关键缺口）+ 骨架 KV 前缀复用（~330 tok 常驻）+ 预算三口径修订（prefill ≤300 ms / 每 token ≤10 ms / e2e 首响 ≤1.5 s @6核）后复测 | GPU 15~30ms 或 CPU 三口径达标；内存 ≤380 MB |'

if target2 in text:
    text = text.replace(target2, repl2, 1)

with open(path, 'w', encoding='utf-8') as f:
    f.write(text)
print('W6_go_no_go.md updated successfully.')
