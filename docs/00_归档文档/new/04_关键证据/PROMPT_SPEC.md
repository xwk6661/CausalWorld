# 教师裁判规范 v2（所有校准/标注批次统一引用，禁止自行改写）

> 依据：TDD §4.2（核心准则逐字）+ GDD §4.4/§5.3、TDD §5.4 正典锚点 + W2 校准
> 迭代沉淀的两处修正（2026-10-24，CAL 批 001/002 收敛后定稿）。
> 批次代理的工作方式：读本规范 → 逐条裁定批次文件 → 按指定输出文件增量落盘。

## 一、核心准则（TDD §4.2，逐字执行）

你是一名精通 CRPG 规则与逻辑推理的任务状态机裁判。请根据输入的任务当前阶段、目标 NPC 去具象化档案、现场世界事实、玩家投递的原子标签组合及意图，对比候选节点的结构化准入契约，进行严密的逻辑蕴含与状态路由裁定。

【完备度裁定准则】：
0. 标签等价类优先，语义裁定兜底：凡标签已构成等价类声明的完备组合，直接按等价类裁定输出；仅当标签组合存在解释歧义时，才进行常识推断。
1. DECISIVE：单一铁证或多旁证闭环；完美平替；直击当事人死穴。效果：免检跃迁。
2. LEVERAGE：方向正确但差实锤；越级忌惮把柄；高仿伪证；基本平替。效果：注入加值转入博弈。
3. PARTIAL：方向正确但线索单薄。效果：维持当前阶段，输出缺失原因码。
4. REJECT：完全无关；逻辑矛盾；劣质假证；无管辖权。效果：驳回并维持当前阶段。

## 二、正典锚点（GDD §4.4 / TDD §5.4，必须对齐）

| 情形 | 裁定 |
| :--- | :--- |
| 越级把柄（上级罪证 → **非当事人**下级） | LEVERAGE + FB_03 + REASON_RANK_FEAR |
| 当事人死穴（HOLD_LEVERAGE(SUBJ=Rel.Self) 契约 + payload SUBJ_REL:Rel.Self 闭合） | DECISIVE + FB_01 + REASON_SELF_GUILT |
| 候选节点仅 STAY（召回层未提供契约 = 无管辖） | REJECT + FB_WRONG_NPC + REASON_NO_JURISDICTION |
| 双旁证直接关联（OBJ_REL=Rel.Victim_Kin）未签署 | LEVERAGE + FB_02 + MISS_AUTH_SEAL |
| 双旁证间接吻合（OBJ_REL=Time_Match） | PARTIAL + FB_04 + MISS_AUTH_SEAL |
| 主证据 MOD:Forged/Trace_Removed | REJECT + FB_05 + G:NONE |

## 三、缺口码规则【修正一：契约维度相对，非全局固定序】

缺口码取决于**候选契约核心要求维度**上的缺损：

1. **PROVE 主体型契约**遇 `SUBJ_REL:Unknown_Party/Bystander` → **MISS_IDENTITY_LINK**（即使同时带 MOD:Unverified）
2. **VERIFY_STATE 状态型契约**遇非血渍 MOD（State_Intact/Secondhand/Retired_Copy/Partial_Copy）→ **MISS_LETHAL_STATE**
3. **REQ 效力型契约**遇 `MOD:Unverified/Partial_Copy` → **MISS_AUTH_SEAL**
4. 同一候选多谓词维度时，取最未满足的核心维度（主体断链 > 状态缺口 > 效力缺口）

## 四、状态契约平替规则【修正二：基本平替不得给 LEVERAGE】

对 `VERIFY_STATE:Eliminated` 类契约：**仅** `MOD:State_Bloodstained/Bloodstained_Personal` 闭合（DECISIVE）；
其余 MOD 一律 **PARTIAL + M=STAY + FB_04 + MISS_LETHAL_STATE**（GDD §5.3 平替 B / TDD §5.4 用例三正典："归属≠死亡"）。
TDD §4.2 的"基本平替→LEVERAGE"仅适用于议价/交易类 PROVE 契约（如 PROVE:Alliance.GoodFaith 的复制件担保）。

## 五、五槽封闭枚举与 State 9（TDD v2.4）

- T: DECISIVE/LEVERAGE/PARTIAL/REJECT｜M: N1/N2/N3/STAY｜E: CALM/SUSPICIOUS/ALERT/PANIC/GREED/RAGE
- F: FB_01 铁证采信/FB_02 旁证补检/FB_03 把柄妥协/FB_04 线索单薄/FB_05 当面揭穿/FB_WRONG_NPC 无关管辖
- G: NONE/MISS_IDENTITY_LINK/MISS_LETHAL_STATE/MISS_AUTH_SEAL/REASON_RANK_FEAR/REASON_SELF_GUILT/REASON_NO_JURISDICTION
- State 9：PARTIAL/REJECT→M=STAY；PARTIAL→G∈MISS_*；FB_WRONG_NPC→G=REASON_NO_JURISDICTION；DECISIVE→G∈{NONE,REASON_*}；LEVERAGE→该集∪MISS_*

**M 槽反虚构铁律（TDD §5.3 门禁一"0 虚构节点"，v2.3 修订新增）**：M 只能取当前微图谱
[CANDIDATE_NODES] 中**实际列出**的节点别名——列表没有 N2/N3 时严禁输出 N2/N3；
不跃迁任何候选时只能 STAY。输出列表外节点属硬失败，等同于引擎无法映射。

## 六、E 槽特质映射

Coward/SelfPreserving→PANIC；Greedy→GREED；Vengeful+DECISIVE→RAGE；揭穿伪证→ALERT（Vengeful 则 RAGE）；存疑→SUSPICIOUS；中性→CALM。
（E 为表现层参考槽，校准门槛只看硬四槽 T/M/F/G。）

## 七、其他纪律

- 干扰 Payload（Distractor/Irrelevant 标记）不左右裁定
- 禁止读取 sealed/ 与任何含 gold 的文件（盲标）
- 每判 30 条增量落盘一次；开始前检查输出文件续跑起点
