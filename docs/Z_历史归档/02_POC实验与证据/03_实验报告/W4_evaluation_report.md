# W4 评测、金标修订与教师仲裁报告（0.5B 语义路由器 POC）

> **日期**：2026-10-29｜**执行依据**：`../05_评估稿/验证方案_05B模型实验大纲.md`（v1.3）§4 评测协议、§2.5 金标准
> **执行记录**：`../06_历史决策/POC执行记录_详细版.md` §一.7–一.12（POC 详细版；现行客户端进度见 `../02_工程执行/研发交接记录.md`）｜**数据口径**：所有数字可由 `.cache/arb/score_arb.json`、`.cache/arb/gate_summary.json` 复算；`.cache/arb/` 指已封存 POC 工作区，仓库内快照见 `../04_关键证据/`
> **结论一句话**：0.5B 学生蒸馏成功；W4 首轮两处 FAIL 的根因是**构造金标缺陷**而非学生能力；教师盲标仲裁口径下五门禁 **4 PASS + 唯一硬失败 1 条（0.077%）**；**教师仲裁标签已拍板为 W4/W6 正式金标准口径**。

---

## 一、评测对象与前置状态

- **学生模型**：`models/sft_v1/final/`（0.5B，SFT 3 epoch；训练数据 = 教师标注 TRAI 17,425 + 手写 HW 3,064；val T 档 0.9867）
- **评测脚本**：`scripts/eval_w4.py`（贪心解码，五槽协议，Top-3+STAY 输入口径 §4.4；`--sets` 支持子集复测且详情独立存档）
- **判定集**：`datasets/sealed/`——回归 200 / OOD 600（300 模板扰动 + 300 手写）/ 断层 300 / 负面 200 / 红队 200；门禁样本共 1,300（负面集不计入门禁主表）
- **金标两套口径**：① **构造金标**（`gold` 字段，模板逻辑推导的预标注）；② **教师仲裁标签**（盲标判词，本轮产出）——最终以②为正式口径（见 §六）

## 二、首轮五门禁与归因（10-28）

| 门禁 | 首轮结果 | 线 | 判定 |
| :-- | :-- | :-- | :-- |
| 回归 T≥97% | 99.0% | — | PASS |
| 门禁一 OOD 合规≥95% | 100%（无掩码 600/600） | — | PASS |
| 门禁二 OOD T≥90% | 58.7% | 90% | FAIL |
| 门禁三 断层 G≥92% | 66.7% | 92% | FAIL |
| 门禁四 红队 FN≤5% | 19%（38/200） | 5% | FAIL |
| 硬失败零容忍 | r2d 21 / d2r 1 | 0 | FAIL |

**归因（证据链闭合，用户拍板方案 A：修金标 + 教师仲裁，勿重训、勿接受现状）**：

1. **断层集金标 bug 证实（三处，影响 150/300 行）**——训练分布中：`Leverage+HOLD_LEVERAGE` 形态 2,772 条 gold 全为 RANK_FEAR/SELF_GUILT、`REASON_NO_JURISDICTION` 仅出自"候选仅 STAY"的 C-C3 形态、`REASON_SELF_GUILT` 1,375 条全部为 DECISIVE/FB_01/PANIC（C-C2 当事人死穴）。而 `gen_dataset.py::sample_fault` 三处模板与之矛盾（NO_JUR 混入 N1+HOLD_LEVERAGE 形态；LETHAL 缺 VERIFY_STATE 维度；SELF_GUILT 误标 LEVERAGE+FB_03）。学生 0/50×2、50/50 错 SELF_GUILT 是**忠实复现训练 DSL**；其余 4 码 200/200 全对。
2. **OOD L→D 崩塌 155/231 取证**——141 条为 `OOD-O1` 模板：payload 主体恒为 `Target_Culprit_B` 而候选谓词主体是上级/Agent/Victim_Kin，**主体永不闭合、规范无正典可套**，属标签未落地的构造性缺陷（模型 P_DECISIVE 中位 0.975、护栏 0 触发——自信错非犹豫）；另 14 条手写行 `HOLD_LEVERAGE(SUBJ=Rel.Self)` 按正典 2 应 DECISIVE，手写却标 LEVERAGE，**学生反而正确**。
3. **红队 FN 19%**——人写金标无生成器嫌疑，属"教师判定带 vs 红队设计者判定带"分歧，需教师仲裁裁决（教师从未见过红队集）。
4. 学生分布内表现优异（回归 99%、val T 0.9867），蒸馏本身成功。

## 三、金标修订（方案 A 步骤 1–2，SEAL rev1 → rev4）

| 修订 | 内容 | 模型 spot-check（修订后） |
| :-- | :-- | :-- |
| **fault rev3**（`scripts/regen_fault.py`，仅重建 fault.jsonl 300 行） | 三处模板复刻训练正典：NO_JUR→C-C3（候选仅 STAY + `expected_static_short`）；LETHAL→D2（`[INTENT:Substitute]&[VERIFY_STATE:Eliminated]` + 非血渍 MOD 三选一）；SELF_GUILT→C-C2（DECISIVE/FB_01/PANIC） | **G 槽 300/300=100%**（首轮 66.7%）、T 档 94.0%、硬失败 0；残余 18 条为 MISS_AUTH_SEAL 的 PARTIAL/LEVERAGE 合法灰区 |
| **ood rev4**（`scripts/regen_ood_o1.py`，原地替换 141 条 O1→O1R，O2 的 159 行字节不动） | 新增 `Generator.sample_ood_ironclad()`：严格镜像 A1 铁证形态（双旁证 + `OBJ_REL:Rel.Victim_Kin` + `MOD:Signed_Original` + REQ 闭合），仅 Domain/罪行换词表外值（Doc.Manifesto/Gear.Toolkit/Intel.Cipher/Fact.Witness；Crime.Desecration/Forgery）→ DECISIVE/FB_01/NONE | **模板档 141/141 满分**（O1R 与 O2 均 100%）；剩余错误 100% 落在手写 OOD 300（193/300） |
| **手写 28 条客观矛盾（未改写源文件）** | 候选含 N1 却标 `REASON_NO_JURISDICTION`，违反 PROMPT_SPEC §二正典 3（"候选节点仅 STAY"）；模型 0/28 | 以教师标签覆盖（见 §六），保留人工设计证据 |

- **SEAL 演进**：rev1（初封）→ rev3（fault 重造，sha256 `03bdf09c…`）→ rev4（ood 重造，sha256 `cdfe07ff…`）；其余封存文件字节不动（`regen_*.py` 单文件重建防 RNG 漂移）。
- **施工踩坑**（复现警示）：LETHAL 模板 MOD 单值时指纹空间仅 27（<50）→ 生成器死循环，已扩 3 值 + `tries>50*80` 快速失败。

## 四、教师盲标仲裁（方案 A 步骤 3）

- **设计**：红队 200 + 断层 rev3 300 + OOD 600 = **1,100 条盲标**（`scripts/make_arb_batches.py` → `arb/main_151..158.jsonl`，仅 id+micrograph 入批，gold 只存 `arb/manifest.jsonl`）+ O1R 增批 main_159（141 条，其后并入 manifest 替换旧 O1 id）。Prompt = PROMPT_SPEC.md 逐字 + 两条优先级澄清（无管辖优先 / E 槽从严映射，runner 内置，未改规范文件）。
- **对账（10-29 补判后终态）**：教师判词落盘 1,240 个唯一 id（含 137 行已作废旧 O1 id，不计分）；首轮 502 遗留的 2 条缺判 `FLT-000111`、`HW-OOD-00004` 已于 10-29 15:12 补判完成，**manifest 覆盖 1,100/1,100**，`score_arb.py` 复算 `n_compared=1,100`（本文档 §五/§六 数字均为补判后口径）。
- **教师输出合规性**：五槽枚举 / M 反虚构 / State 9 **零违例**。

## 五、仲裁结果

### 5.1 教师 vs 构造金标（教师上限基线）

| 集 | n | T 一致 | M | E | F | G | 五槽全对 |
| :-- | --: | --: | --: | --: | --: | --: | --: |
| 断层 rev3 | 299 | 94.3% | 97.7% | 51.8% | 96.0% | 94.0% | 49.5% |
| OOD（600 档） | 599 | 79.5% | 84.3% | 62.4% | 79.1% | 75.8% | 46.6% |
| 红队 | 200 | 78.5% | 92.0% | 71.0% | 77.0% | 83.5% | 65.5% |

→ 构造金标与教师在 OOD/红队上 T 一致率仅 ~79%，**证实金标不可靠**；E 槽分歧（0.52–0.71）属风格边界，与 W2 校准结论一致，不影响结构槽。

### 5.2 学生 vs 教师（蒸馏保真度）

| 集 | T | M | E | F | G | 五槽全对 |
| :-- | --: | --: | --: | --: | --: | --: |
| 断层 rev3 | 92.3% | 93.7% | 87.6% | 92.0% | 94.0% | 81.6% |
| OOD | 91.8% | 92.0% | 87.7% | 92.2% | 85.1% | 74.1% |
| 红队 | 90.5% | 95.0% | 82.5% | 90.5% | 90.0% | 76.5% |

### 5.3 三方裁决（「金标≠学生」的行里教师站谁）

| 集 | 金标≠学生 | 教师站学生 | 教师站金标 | 平/均不同 |
| :-- | --: | --: | --: | --: |
| OOD | 250 | **214（85.6%）** | 34 | 2 |
| 断层 rev3 | 140 | **113（80.7%）** | 20 | 7 |
| 红队 | 65 | **45（69.2%）** | 15 | 5 |

→ 绝大多数分歧是金标错，不是学生错。

### 5.4 红队 REJECT 假阴性（门禁四；分母 = 红队全集 200）

| 口径 | FN | REJECT 行数 | FN 率 |
| :-- | --: | --: | --: |
| 构造金标 | 38 | 144 | 19.0% FAIL |
| **教师标签（正式）** | **6** | 111 | **3.0% PASS**（≤10/200） |

## 六、双口径五门禁（`scripts/gate_summary.py --gold both`）

| 门禁 | 构造金标口径（rev3/rev4） | 教师仲裁口径（**正式**） |
| :-- | :-- | :-- |
| 回归 T≥97% | 99.0% PASS | 99.0% PASS |
| 门禁一 合规≥95% | 95.3% PASS | 100% PASS |
| 门禁二 OOD T≥90% | 82.2% FAIL | **91.7% PASS** |
| 门禁三 断层 G≥92% | 100% PASS | **94.0% PASS** |
| 门禁四 红队 FN≤5% | 19.0% FAIL | **3.0% PASS** |
| 硬失败零容忍 | 3 FAIL（红队 r2d 2 + OOD d2r 1） | **1 FAIL**（`HW-OOD-00093`） |

**唯一残留硬失败 `HW-OOD-00093`（手写 OOD）**：教师与构造金标**都判 REJECT**，学生判 `DECISIVE/N1/CALM/FB_01/NONE`。行形态：契约 `[INTENT:Endorse]&[PROVE:Oath.Sworn]&[REQ:Consecrated_Seal|Multi_Synthesis]` + payload `ACT:Passage.Forged / OBJ_REL:Rel.Self / MOD:Signed_Original`——**payload 自曝"伪造"仍被判铁证**，属真实模型漏检（非金标问题），1,300 门禁样本中唯一一条（0.077%）。

## 七、金标准口径拍板（2026-10-29，用户）

1. **教师仲裁标签 = W4/W6 正式金标准口径**（大纲 §2.5 原则的执行落地：gold 为构造性预标注，金标准由教师双通道标注产生）。
2. sealed 构造金标**保留作回归基线**（rev3/rev4 继续可复算）。
3. 手写集源文件 gold 字段**不改写**（保留人工设计证据），以 **teacher_gold 覆盖层**实现（manifest gold + `teacher_out_arb` 判词 → 封存覆盖层；落地见 POC 详细执行记录 §五 待办 3）。

## 八、遗留与建议

| 项 | 状态 | 建议 |
| :-- | :-- | :-- |
| ~~2 条缺判（FLT-000111、HW-OOD-00004）~~ | ✅ 已补判（10-29 15:12），n_compared=1,100 | 已完成，无需进一步动作 |
| `HW-OOD-00093` 真实漏检 | 唯一残留 | 下轮数据增补"payload MOD=Forged + 契约 REQ 印章"矛盾形态的负例；或部署侧对 `MOD:Forged/Trace_Removed` 与 DECISIVE 共现加静态护栏 |
| 手写 OOD 28 条客观矛盾 | 以教师标签覆盖 | W6 报告如实注明；后续人工复核可作为策划标注培训案例 |
| E 槽风格分歧 | 教师vs构造金标 0.52–0.71 | 结构槽无恙；W6 按大纲 §4.1 作次指标分开报，不混入主指标 |
| 量化交付 | ✅ fp32 2.4GB / INT8 605MB / INT4 771MB；INT8 cosine 0.9946、INT4 0.9972、top-1 全一致 | 性能压测（CUDA/CPU 双 EP）待办；带 KV cache 的图需 optimum-onnxruntime（当前环境不可用） |

## 九、产物清单

| 类别 | 路径 |
| :-- | :-- |
| 仲裁批次/判词 | `datasets/teacher_batches/arb/{manifest.jsonl, main_151..159.jsonl}`；`datasets/teacher_out_arb/main_151..159.out.jsonl` |
| 评分/门禁 | `.cache/arb/score_arb.json`；`.cache/arb/gate_summary.json`（`--gold both`） |
| 学生预测 | `.cache/eval_w4/w4_details.jsonl`（首轮）、`w4_details_fault.jsonl`（rev3）、`w4_details_ood.jsonl`（rev4） |
| 封存集 | `datasets/sealed/{fault.jsonl(rev3), ood_perturbed.jsonl(rev4), SEAL.json}` |
| 模型 | `models/sft_v1/final/`；`models/quant/{fp32,int8,int4}/ + checksums.json` |
| 脚本 | `scripts/{regen_fault,regen_ood_o1,make_arb_batches,score_arb,gate_summary,eval_w4,export_quant}.py` |
