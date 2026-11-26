# CausalWorld 开放世界因果模拟与语义交互通用运行时

> **项目定位**：基于 **Unreal Engine 5.6 C++ 权威规则底座** 的开放世界因果模拟与语义交互通用运行时（针对腾讯 IEG、网易伏羲等大厂智能 NPC 工业级痛点设计）；0.5B 语义路由器已完成数据蒸馏并封存为离线研究。  
> **当前阶段**：**Step 1 已完成并在 Device B 实测闭环（P3 血量/HUD/AI 互斥债务清偿 + `L_Town` 因果核心实机接线 + 全量 UBT 编译 53/53 通过 + 14/14 无头回归与 9 机位视口探针双闭环 PASS）｜Step 2 待开工：通用开放世界 7-Slot `[T][M][E][F][R][A][X]` + 无自由打字通用筹码组合盘 + 标准异步第三方 LLM API/Mock 双轨 + 压缩版《黑盐修道院》（`L_MirehavenAbbey`）｜Step 3 为动静分离 Telemetry HUD 与 Suite 15~17 验收**。  
> **核心架构**：单写者因果世界权威（Single-Writer）｜通用开放世界 7-Slot 语义路由（Step 2 目标：`[T][M][E][F][R][A][X]`，标准异步 HTTP + `0.6s~0.8s` 沉思延迟掩盖，原 SSE 首行台词断流已归档）｜确定性动作门禁（Deterministic Action Gate）与两拍演出制｜抢占式事实自愈任务图｜门禁后置三表台词组装（Step 2 目标）｜动静分离 UMG Telemetry HUD（Step 3 目标）。
>
> **文档口径校准与双设备说明（2026-11-26 Phase 2）**：现行文档已按源码与实测结果全量校准：Step 1 已在 **Device B** 通过 UE 5.6 AutoSDK（`UE_SDKS_ROOT=E:\UE_AutoSDK` 挂载 VS2022 MSVC `14.44.35207`）与 `CausalWorldEditor.Target.cs` 双设备 `EngineWire` 条件保护完成首次全量编译（`BUILD_EXIT=0`）并复验通过 **14/14 无头回归**（`2026.11.26-08.54.53`）与 **9 机位视口探针**（`Sandbox_01~09`）；Step 2 全面转向**通用开放世界 7-Slot `[T][M][E][F][R][A][X]`、通用筹码组合盘（`[意图]+[1~2筹码]+[可选目标]`）与压缩版《黑盐修道院》（4 NPC / 9 物品 / 3 区）**，规约见 [`docs/02_工程执行/黑盐修道院关卡部署规约.md`](docs/02_工程执行/黑盐修道院关卡部署规约.md)。本地批处理与 `Target.cs` 自动兼容 **Device A（`D:\UnrealEngine\UE_5.6` + `EngineWire`）** 与 **Device B（`F:\UnrealEngine\UE_5.6` + VS2022）**，不破坏 A 机 `.uproject` 配置（详见 [`docs/02_工程执行/研发交接记录.md`](docs/02_工程执行/研发交接记录.md) §2.1 & 附录 B）。

---

## 快速上手与运行指南

### 1. 运行类魂战斗专属竞技场（Souls-Like Combat Arena Sandbox）
双击运行根目录批处理脚本（1280x720 独立专属沙盒，关卡：`L_CombatArena`）：
```bat
Run_Combat_Arena.bat
```
- **专属战斗竞技场架构（Souls-Like Combat Arena）**：
  - 彻底解耦城镇复杂干扰环境，关卡内包含平坦擂台、玩家出生点与类魂对决陪练 NPC（`Combat_Enemy_Opponent`）；
  - **类魂对决 AI（默认模式，`bIsTrainingDummy = false`）**：敌人具备沉稳巡游踱步、0.35~0.45s 随机显著前摇蓄势提示（Telegraphing）、60% 沉稳架盾防御、30% 受创打断硬直与挥空后 1.2s~1.8s 原地喘息后摇大破绽（Whiff Punish），拒绝泥鳅式无脑闪避，形成有来有回的类魂攻防；
  - **静止木桩切换（`bIsTrainingDummy = true`）**：在关卡大纲中勾选该项，敌人立即进入不还手、原地吸收连招的静止木桩模式，专供连段与帧率测试。
- **类魂核心战斗操作清单**：
  - `[鼠标左键]`：轻攻击 3 连招（直拳 25 $\to$ 勾拳 30 $\to$ 终结飞踢 45，数值取自 `DA_MannyCombat` 数据资产；结合 `AttackLungeSpeed = 220cm/s` 自然前跨垫步与 14cm 原生扫掠半径，彻底告别原地挥空打空气；一次点击只出一招）；
  - `[X 键]`：蓄力重击（Heavy Attack: `AM_ChargedAttack`，霸体出招，高额伤害 60 与削韧 85）；
  - `[V 键]`：专属战技（Weapon Art: 由 `DA_MannyCombat` 的 `WeaponArt` 字段驱动升龙回旋踢，霸体出招，Base Damage 75，Poise Damage 100；判定节点已由智能裁决器动态切换至右脚掌/脚尖 `foot_r` / `ball_r`，数据资产支持编辑器显式勾选 `bIsKickAttack` 与自定义插槽）；
  - `[Z 键]`：武器热切占位键。现行基线锁定纯徒手，按下仅弹出「纯净格斗模式」提示并把招式表回退到 `DA_MannyCombat`，不再挂载或切换任何武器网格体（工程内实际只有 `DA_MannyCombat`、`DA_SwordCombat`、`DA_GreatSwordCombat` 三个数据资产，战斧资产从未入库）；
  - `[鼠标右键 按住]`：专属武器防御（Block: 徒手 60% / 直剑 70% / 大剑 85% 伤害减免与强韧削韧，配备专属武器格挡动画，受击扣减精力条）；
  - `[F 键]`：完美弹反/招架（Parry: 弹反窗口 `ParryWindowDuration = 0.25s`，专属反手招架动作，反震敌人兵刃并造成重度削韧破防）；
  - `[空格 / Alt]`：战术滑步/翻滚闪避（Dodge Roll: 无敌帧 `min(0.35s, DodgeDuration × 0.7)`，官方 `MM_Dash` 动画）；
  - `[Q / 鼠标中键]`：目标锁定（Lock-On Camera: 镜头自适应跟随，移动自动切为八向环绕平移）；
  - `[CapsLock]`：切换步行模式（Walk / 约 200 cm/s，自然迈步，适合持械巡逻与优雅对峙）与慢跑模式（Jog / 约 480 cm/s）；
  - `[ [ / ] ]`：微调当前移动模式速度（每按一次 ±20 cm/s），屏幕即时浮现 HUD 调速通知与当前移速读数；
  - `[W/A/S/D]`：角色自然移动与八向步态（告别 T-Pose 与偏头斜跑，根据持械与潜行状态无缝动态切换 `ABP_Unarmed`、`ABP_Sword`、`ABP_GreatSword`、`ABP_Crouch` 及专属混合空间；旁路 ControlRig FootIK 彻底根治 Mixamo 步态 45° 倾斜与双脚锁死缺陷；加固独立运行 `-game` 模式下的 Legacy 轴映射修复与物理按键自愈兜底机制）。
- **控制台调速指令**：
  - `cw.SetWalkSpeed <速度>`：设置步行基准速度（默认 200 cm/s）；
  - `cw.SetJogSpeed <速度>`：设置慢跑基准速度（默认 480 cm/s）；
  - `cw.SetCrouchSpeed <速度>`：设置潜行半蹲基准速度（默认 212 cm/s，敏捷 6 派生 ~218.4 cm/s，匹配 `MM_Sneaking_Forward` 1.07x 步频）；
  - `cw.SetSpeedMultiplier <倍率>`：设置角色全局移动速度倍率（默认 1.0）；
  - `cw.ToggleWalk`：切换走/跑模式（等价于按 CapsLock）。

### 2. 运行可玩滑板切片体验 Demo（Playable Skateboard Demo）
双击运行根目录批处理脚本（主城镇关卡：`L_Town`）：
```bat
Run_Playable_Demo.bat
```
- **城镇探索与 RPG 交互操作指南**：
  - `[W/A/S/D]`：角色移动控制；
  - `[鼠标]`：第三人称越肩视口环顾；
  - `[CapsLock]`：切换步行模式（Walk / 200 cm/s）与慢跑模式（Jog / 480 cm/s）；
  - `[ [ / ] ]`：微调当前模式移动速度（步进 ±20 cm/s）；
  - `[C / Ctrl]`：切换潜行与正常站立姿态（进入/退出平滑播放 `MM_Standing_To_Crouch` 1.85x / `MM_Crouch_To_Stand` 2.15x 过渡动画，过渡期约 0.5s 自动锁定 WASD 防漂移；移动接入 `BS_Crouch_Locomotion` 驱动无武器 `MM_Sneaking_Forward` 1.07x，纯静止保持 `MM_Crouch_Idle`；胶囊体在 $96\text{ cm}$ 与 $56\text{ cm}$ 间安全切换并锁定足底贴地，消音降噪压制 NPC 听觉视距并动态驱动 HUD 潜行警戒眼准星）；
  - `[E]`：通用场景交互（准星对准地面物品拾取 / 对准活体 NPC 开启交涉对话并触发 0.35s 电影感过肩特写运镜 / 潜行绕背顺手牵羊 / 对准 NPC 遗体搜刮 / 对准场景交互实体调查触发）；
  - `[1/2/3]`：交涉对话模式下选择交涉方案；
  - `[Tab / I]`：开启角色属性与随身行囊面板（SPECIAL 属性与负重系统，支持 UInvalidationBox 优化）；
  - `[N]`：切换全场 NPC 视野与感知范围可视化（135° 视锥扇区、3.5m 听觉圈、实时追踪射线与同盟联防线）；
  - `[F9]`：快速读取最新存档（极速回溯世界状态）；
  - `[Esc]`：打开/关闭系统暂停菜单（包含 7 项聚合：继续游戏、快速保存、快速读取、储存游戏浏览器、读取进度浏览器、角色行囊、退出游戏）；对话模式下按 Esc 平滑切出对话机位返回自由视口；
  - `[R]`：搜刮模式下【全部拾取 (Take All)】/ 平时模式下丢弃随身物品生成 3D 刚体实体。
- **M1 微型系统沙盒核心实体与闭环体验（关卡：`L_Town`）**：
  - **电影感过肩特写对话机位（M1-2）**：接近守卫格雷格（`Guard_Greg`）或黑市掮客弗里茨（`Fritz`）按 `[E]`，镜头自适应玩家右肩机位并平滑立方插值（0.35s `VTBlend_Cubic`）过渡至过肩特写（NPC 自动面向玩家），退出对话平滑恢复自由视口；
  - **暗巷宝箱 `Container_AlleyChest`（M1-3/M1-4）**：暗巷深处宝箱，对准浮现金黄色菱形角标 `[E] 开启 【暗巷宝箱】`；开启后经单写者原子转移内置【失窃的纯银烛台】（`UnitWeight = 3.5kg`，`UnitValue = 85`，红标赃物，原主 `Lord_Manor`），角色负重即时响应增加；
  - **北门戒严告示牌 `Interactable_NoticeBoard`（M1-3/M1-4）**：城门前告示牌，对准浮现青蓝色角标 `[E] 阅读 【北门戒严告示牌】`；阅读触发羊皮纸公文模态，并向单写者事实库写入 `EntryID = Fact_Notice_Read`（`Cat.Fact.WorldAction` / `Act.Item.Inspected` / `Mod.Verified`）的阅读事实；
  - **北门防卫大门 `Actor_NorthGate`（M1-3/M1-4）**：城门通道大门，对准浮现深灰色角标 `[E] 调查 【北门防卫大门】 (锁闭)`；当世界因果事件派发 `Act.Gate.Open`、全局事实满足 `Fact.Guard.Yielded`、或玩家背包持有守卫钥匙 `Item_GateKey`（按 `[E]` 消费 1 把钥匙解锁）时，大门平滑旋转 90 度敞开通行。

### 3. 执行自动化全量无头基准测试（Headless Immersion Benchmark）
双击运行根目录批处理脚本：
```bat
Run_Immersion_Benchmark.bat
```
- 运行于无 GPU/无显示器 `-nullrhi` 环境下，自动化执行 **14 套全量回归套件**（通过产物见 `Saved/CausalWorld/Regression_Summary.json` 与 `Saved/CausalWorld/SEAL_BENCHMARK_CERT.txt`）。

### 3.1 战斗手感与姿态回归探针（可选）
在任意启动命令后追加 `-cwcombatprobe` 开关（例如 `Run_Combat_Arena.bat` 的等价命令行），进入竞技场后会：
- 自动把玩家传送到假人正前方，**切成侧视机位**，按 0.55s 节奏自动打完完整三段连招；
- 沿途记录【位置 / 速度 / 状态机 / 蒙太奇进度】并抓取 7 张引擎截图（`Saved/Screenshots/WindowsEditor/Probe_0*.png`）；
- 注入一次真实鼠标左键事件，用于核验 `[Input] OnLeftClick 派发` 是否**一次点击只出现一行**（出现两行即代表键位被重复绑定）。

### 4. 编辑器 MCP 自动化（全自动连接，UE 5.6 原生 EngineWire 0.6.0 + 自动化测试桥）
- **UE 侧自动就绪**：EngineWire 0.6.0 以外部插件挂载，编辑器启动后自动在 `http://127.0.0.1:3000/mcp` 提供 Streamable HTTP MCP；能力令牌自动生成并落盘于 `Saved/MCP/capability-token`。
- **Antigravity 原生自动化支持**：
  - 全局配置位于 `~/.gemini/config/mcp_config.json`，服务名 `unreal-engine`，调用 `<UnrealMCPRoot>/dist/cli.js` 桥接进程；
  - 架构工具定义于 `<appDataDir>/mcp/unreal-engine/unreal.json`；
  - **下次对话自动连接机制**：只要虚幻编辑器处于开启状态（已载入 `CausalWorld.uproject`），**任何新开启的对话会话均会自动发现并挂接 `unreal` 工具**，支持涵盖关卡对象、属性检查、蓝图编译、资产增删等 245+ 项子能力，零手动干预。
- **Trae CN 3.4.17 客户端配置**：全局路径 `%APPDATA%\Trae CN\User\mcp.json`（工程内 `.trae/mcp.json` 作为版本化备份），重载窗口或新开会话后自动热加载。
- **已完整闭环验证**：MCP 客户端直接执行 `control_actor.list`、`inspect.get_property`、`inspect.set_property`、`manage_level.save`、`blueprint.get_blueprint` 均 100% 成功，实机操控与读写无延迟。细节详见 [UE5 规约 §3.5](docs/02_工程执行/UE5架构与自动化测试规约.md) 与 [HANDOFF §21.2 & §22](docs/02_工程执行/研发交接记录.md)。

---

## 核心系统特性与 P1 成果一览

1. **单写者因果世界权威模拟（Single-Writer WorldSimulation）**：
   - 所有物品所有权、容器转移、生命扣减、阵营好恶与任务事实跃迁由唯一单写者原子修改，广播不可变事件流。
2. **城镇 6 大特色 NPC 阵营生态与独立声明式 SUDS 对白**：
   - 包含守卫格雷格（北门巡逻）、守卫汉斯（哨位站岗）、治安官拉迪姆（公堂执政）、木匠库尼什（负债木工）、杂货商阿廖娜（集市补给）与黑市掮客弗里茨（暗巷销赃）；
   - 各角色拥有专属 `.dialogue` 脚本、A+B+C 动态情绪姿态与独立行为包；当前统一使用 Manny 骨骼外观，独立材质/服饰差异化待补。
3. **确定性守卫视线/听觉联防协同机制（0 AI 开销）**：
   - 规则与物理视线驱动：任一守卫遭受攻击，立即向周围广播告警；
   - 视距 $850\text{ cm}$、视锥 $135^\circ$ 的射线无遮挡判定，以及 $350\text{ cm}$ 听觉警戒圈；目击盟友（或听见动静）的友善守卫立即介入协同合围，0 复杂行为树开销。
4. **沉浸式潜行姿态与活体顺手牵羊/偷窃系统（Stealth & Theft Authority）**：
   - **潜行姿态压缩与消音**：按 `[C / Ctrl]` 切换半蹲，平滑播放 `MM_Standing_To_Crouch`（1.85x）/ `MM_Crouch_To_Stand`（2.15x 跳过前导静默帧）过渡动画且过渡期内自动锁定 WASD 防止漂移；胶囊体 $96\text{ cm} \to 56\text{ cm}$ 配合网元对齐（`-96cm / -56cm`）与 `pelvis` 水平位移剥离（零循环闪现、零浮空陷地）；前向采用空手俯身 `MM_Sneaking_Forward`（1.07x）与 `SneakWalkSpeed = 212 cm/s`（派生约 `218.4 cm/s`）1:1 匹配；脚步声压制使 NPC 听觉察知范围从 $350\text{ cm}$ 骤降至 $75\text{ cm}$ 贴身碰撞圈，潜行技能缩减视线探测距离；
   - **动态警戒准星 UX**：HUD 准星实时呈现 `[ · ] 潜行隐蔽`（青绿）、`[ (·) ] 警觉察知`（琥珀金）与 `[ <·> ] 暴露曝光`（猩红）；
   - **背身活体顺手牵羊**：在未被发现且处于目标身后（视线夹角 $\ge 78.5^\circ$）时，按 `[E]` 唤起暗色调顺手牵羊窃取模态；
   - **CRPG / D&D 对抗数学模型**：$45\% + \text{AGI}\times 3 + \text{Sleight}\times 0.5 - \text{PER}\times 4 - \text{OBS}\times 0.25 - \text{Weight}\times 6 - \text{Value}\times 0.05$，严格双向钳位 $[5\%, 95\%]$；
   - **当场抓获与警报追捕**：扒窃失败立即强制脱离潜行，目标 NPC 怒吼转身拔剑进入近战迎击，全城通缉悬赏 $+100$ 并广播周边守卫协同合围；
   - **单写者权威与死者防克隆**：生前成功窃取的物品原子转移至玩家行囊，NPC 阵亡后尸体战利品继承随身口袋剩余物，杜绝物品克隆。
5. **老滚风格（Skyrim-style）遗体搜刮与战利品容器系统**：
   - NPC 阵亡自动初始化 `Corpse_<NPCID>` 专属战利品容器（内置长剑、钥匙、金币与口粮）；
   - 准星悬停智能识别并区分活体对白与遗体搜刮；
   - 悬浮战利品面板支持单项拾取与快捷键 `[R]` 一键全部拾取（Take All）。
6. **通用行为树 AI 框架与上古卷轴式行为包系统（Generic Behavior Tree AI & Elder Scrolls Packages）**：
   - **数据解耦与无代码配置**：行为逻辑由 `UCWNPCAIDataAsset` 或关卡实例 `InlineAIPackages` 数据驱动，彻底摆脱原地站桩与硬编码；
   - **优先级抢占堆栈 (Package Priority Stack)**：交涉对话 (200) > 战斗 (100) > 逃跑 (80) > 探查 (50) > 问候 (30) > 日常巡逻/漫步 (10)，高阶事件自动抢占并优雅退回；
   - **自主作息与路点进阶**：支持多路点巡逻循环（Loop）、乒乓往返（PingPong）、区域漫步（Wander）与到站随机驻留（Dwell）；
   - **动态空间感知与多阶反馈**：视口瞩目跟踪、近身主动问候台词（Greeting Barks）、潜行脚步声响起疑侦察；
   - **阵营特质反馈分流**：勇敢守卫拔刀近战追击合围，胆怯平民（Trait.Craven）以 380cm/s 恐慌逃窜呼救；
   - **双模运行原生行为树体系**：提供原生 UE5 `UBTTask_CWExecutePackage`、`UBTService_CWPerception`、`UBTDecorator_CWPackageCondition` 节点，并内置全确定性无头回退保证。
7. **上古卷轴式工业化多槽位持久化存档系统（`UCWSaveManager`）**：
   - 独立轻量标头 `FCWSaveSlotMetadata` 实现毫秒级存档列表检索；
   - 支持手动槽位、快速存档与滚动 3 槽位 FIFO 自动存档（AutoSave_01 ~ 03）；
   - 零状态泄漏全量持久化：玩家位姿/SPECIAL属性/经验等级/负重、因果事实 `GlobalFacts`、动态生命 `EntityHealth`、全图 NPC 坐标/朝向/行为/记忆、掉落物与路障机关；
   - `.tmp` $\to$ `.bak` $\to$ 目标文件的原子防损写入与损坏自动回滚修复机制。
8. **现代化系统暂停菜单与双向 S/L 状态回溯**：
   - 彻底废除引起着色器复杂度全屏变绿的 F5 绑定，转由 `[Esc]` 暂停菜单 7 项聚合驱动；
   - 集成【储存游戏】与【读取进度】多槽位可视化浏览器；
   - 读盘完整恢复玩家状态与场景实体生死（支持死亡倒地与满血复生）。
9. **四大 UI 模态统一调度与 0.25 秒防穿透保护**：
   - `Dialogue`（对话）、`Inventory`（背包）、`Looting`（搜刮）、`PauseMenu`（暂停菜单）统一互斥调度；
   - 窗口关闭施加 0.25 秒输入时间锁，杜绝点击关闭按钮余波误触发武器挥砍。
10. **极速构建体系与零死锁工程架构**：
    - 通过 NTFS 目录联接（Directory Junction）将 `Intermediate` 挂载至高速 NVMe 盘，增量编译时间由 30 分钟降至 **0.73 ~ 6 秒**。
11. **黑魂式武器解耦战斗系统与官方 Manny 原生运动管线**：
    - **骨骼与网格体彻底解耦**：采用纯净的 UE5 官方标准人体模型（`SKM_Manny_Simple` / `SK_Mannequin`），杜绝武器模型与角色皮肤绑死；
    - **数据资产驱动招式（Data-Driven）**：由 `UCWWeaponDataAsset` 统管轻击 3 连招（`LightAttackCombo`）、蓄力重击（`HeavyAttack`）、武器战技（`WeaponArt`）、伤害削韧数值与格挡减伤属性；
    - **智能动作分段步进（Montage Section Branching）**：在 `UCWCombatComponent` 中集成 `Montage_JumpToSection`，自动感知蒙太奇内部多段（如 `Melee01` -> `Melee02` -> `Melee03`）并在连续点击时顺畅无缝连击；
    - **预输入缓冲池 + 提前取消（Cancel Window）**：招式进度越过 `ComboCancelRatio`（C++ 默认 `0.70`，内部下限 `0.45` 以避开 40% 处的判定窗口）即可取消后摇直切下一段，配 0.45s 输入缓冲池，动作结束自动重置 `Idle`，杜绝状态死锁与卡顿吞键；
    - **全程站立式手感调参（Combat Feel Tuning）**：`GlobalAttackSpeedScale`（C++ 默认 `1.0`，沉稳类魂节奏；历史调优值 `1.35` 可把官方 1 秒级慢招压到约 0.65 秒）、`ComboCancelRatio`、`FinisherHopVelocity`（默认 320 cm/s）、`AttackLungeSpeed` 全部可在蓝图组件面板热调；
    - **打击手感与反挫败感重构（Combat Feel & Anti-Frustration）**：
      - **起手自然前跨垫步（Attack Lunge）**：`AttackLungeSpeed = 220.0f cm/s`，出招自然踏前探入打击区，彻底消除"站在敌人跟前原地空挥打空气"的挫败感；
      - **宽容判定体积**：原生骨骼扫掠球半径 **14cm**（直径 28cm，`CWCombatComponent` 回退路径；`AnimNotifyState_CWWeaponTrace` 默认 `TraceRadius = 7cm`，由武器数据资产同名字段覆盖），拳峰采样点沿出拳矢量延伸 24cm / 50cm，飞踢延伸至 32cm，判定扎实不漏检；
      - **局部卡肉感（Local Hit Stop）**：重构 `TriggerHitStop`，仅对攻击者与受击者局部施加 `CustomTimeDilation = 0.05f` 持续 0.08 秒（`TriggerHitStop` 默认 `Duration = 0.08`，真实时间定时器恢复），彻底根除旧全局时间膨胀导致整个游戏假死 1.6 秒的严重缺陷；
      - **击退物理冲量（Physical Knockback）**：命中瞬间沿攻击矢量施加 `LaunchCharacter` 击退冲量，配合受击后退动画呈现扎实受创；
      - **受击镜头震屏（Camera Shake）**：命中敌人自动触发 `BP_CameraShake_Hit_Enemy`，强化视网膜冲击力；
    - **零滑步位移权威（Root Motion Authority）**：`bAllowMontageRootMotion` 默认关闭，蒙太奇 `RootMotionMode` 置为 `IgnoreRootMotion` —— 动画只负责表演，胶囊位移 100% 由代码掌控，根除官方根运动动画与足部 IK 叠加造成的滑步、漂移与空中扭转；第三段飞踢的腾空改由 `FinisherHopVelocity` 代码补偿；
    - **毫米级精准发力与腿技动态切换（Precision Bone Trace）**：
      - 扫掠判定锚点绑定右拳（`hand_r_socket`，缺失时自动回退 `hand_r` 骨骼），沿小臂到手掌解剖学生成采样球；
      - **战技与腿法动态识别**：智能多级裁决器（`IsAttackKickType`）结合数据资产 `bIsKickAttack`，自动将 V 键战技与终结飞踢切换至右脚掌/脚尖（`foot_r` / `ball_r`），彻底解决回旋踢判定粘在右手上的历史缺陷；
      - 角色网格体开启 `QueryOnly` 物理碰撞，配合 75cm（终结技 110cm）`spine_03` 脊柱核心穿透双重校验，杜绝胶囊体外边缘蹭碰的空气刀；
    - **姿态与朝向自适应对齐**：构造函数与 `BeginPlay` 强制将骨骼网格体校准为 `Yaw = -90.0°` 与 `Z = -96.0cm`（匹配 96cm 胶囊体半高贴地），并对玩家 Mesh 禁用 `ECC_Visibility` 碰撞以避免 `FootIK` 自碰撞；
    - **多武器专属 Locomotion 与变体动画蓝图动态切换**：
      - 基于当前持械类型（徒手 / 单手剑 / 双手大剑）与潜行状态，`ACWCharacter::UpdateLocomotionAnimInstance()` 动态无缝切换 `ABP_Unarmed`、`ABP_Sword`、`ABP_GreatSword`、`ABP_Crouch`；
      - 专属混合空间（`BS_Sword_Locomotion`、`BS_GreatSword_Locomotion`、`BS_Crouch_Locomotion`）内置专属持握、静止待机与走跑步态；
      - **ControlRig FootIK 旁路架构**：攻克 Mixamo 步态重定向缺少 `ik_foot` 曲线导致的骨盆倾斜 45°、双脚世界原点钉死与下肢拉扯变形硬伤，在变体动画蓝图中彻底旁路 `CR_Mannequin_FootIK`，实现丝滑纯正的自然步态；
    - **移动速度多阶调校与运行时调速体系**：
      - 建立 `WalkSpeed`（200 cm/s，自然脚步步频）、`JogSpeed`（480 cm/s，慢跑巡航）、`SneakWalkSpeed`（212 cm/s，敏捷 6 派生 ~218.4 cm/s 与 `MM_Sneaking_Forward` 1.07x 1:1 同步）分级基准体系；
      - 深度集成 SPECIAL 敏捷、耐力加成与背包负重超重阶梯惩罚；
      - 支持 `CapsLock` 一键切换走/跑，`[` 和 `]` 实时微调（±20 cm/s）带 HUD 屏显通知，并提供完整控制台调速指令；
    - **NPC RPG 属性统一与竞技场沉浸对决调校**：
      - `ACWNPCCharacter` 统一复用与玩家完全一致的 `USpecialStatsComponent` 属性计算与背包/战利品容器框架；
      - 竞技场陪练守卫 `Endurance = 46` 派生 **1000 HP**（`80 + Endurance × 20`），支持高强度多轮连招、战技与重击测试；
      - 竞技场守卫移动速度削减 50%（`CustomSpeedMultiplier = 0.5f`），走位沉稳扎实，为玩家提供清晰的前摇预警与战术周旋博弈空间；
    - **类魂博弈 AI 与静止木桩双模**：敌人默认搭载沉稳对峙、0.35~0.45s 显著前摇警示、60% 架盾防御（余下 30% 硬抗 / 5% 弹反 / 5% 翻滚）与 1.2~1.8s 挥空后摇大破绽的类魂 AI，拒绝泥鳅式无脑后撤；同时支持勾选 `bIsTrainingDummy` 切回静止吸招木桩模式；
    - **独立视口输入双重自愈保障**：重置 `DefaultInput.ini` 原生输入驱动类，全生命周期锁定 `FInputModeGameOnly`，并在 `Tick` 中加入原生物理键态兜底，彻底杜绝 `-game` 独立启动时 WASD 失灵的现象；
    - **PIE 编译报错根治**：清理 `Variant_Combat` 中 16 个依赖缺失插件 `TP_ThirdPerson` 的孤立模板资产；标准蓝图 `BP_CWCharacter`、`BP_CWNPCCharacter`、`BP_CWGameMode`、`BP_CWHUD` 编译零错误，PIE 告别弹窗报错，一键即开；
    - **专属战斗测试沙盒**：提供专属独立竞技场关卡 `L_CombatArena` 与一键启动脚本 `Run_Combat_Arena.bat`；
    - **武器资产三级兜底 + 启动自检**：装配顺序为 `AvailableWeapons` → 组件 `DefaultWeapon` → 内置 `DefaultMovesetAsset`（默认 `DA_MannyCombat`），蓝图漏配也不会出现"空招式表导致按键无反应"；进入竞技场 3 秒后自动打印六项自检。

---

## 项目完整文档导航与分类标准

项目文档分为两类并持续同步更新：
* **A 类（面向人 · 极少量）**：供阅读审查，要求精简干净、直击要点（如下表中的总纲、白皮书、战略纲要）；**Agent 回复亦必须严格遵照 A 类精简标准**。
* **B 类（面向 Agent · 全量实操）**：供指导开发，要求细致严格、参数闭环（如下表中的配置指南、代码导读、避坑指南）。

文档总入口为 [`docs/README.md`](docs/README.md)。0.5B 语义路由器当前为离线 POC（未集成到运行时），详见总索引“现行口径”。

| 文档名称 | 路径 | 核心内容 |
| :--- | :--- | :--- |
| **技术现状与专家交接审议报告** | [`docs/02_工程执行/CausalWorld_技术现状与规划交接审议报告.md`](docs/02_工程执行/CausalWorld_技术现状与规划交接审议报告.md) | **专家评审权威决议**、微型沙盒架构升级、通用 7-Slot + 标准异步 HTTP 方案与 Step 1~3 三步落地规划 |
| **客户端演进与大厂求职战略纲要** | [`docs/02_工程执行/客户端架构演进与大厂求职战略纲要.md`](docs/02_工程执行/客户端架构演进与大厂求职战略纲要.md) | 腾讯/网易客户端考察标准、战斗AI否定复盘、防穿透应答应试指南与 Shared Core 架构 |
| **系统架构与开发工程总纲** | [`docs/系统架构总纲.md`](docs/系统架构总纲.md) | 顶层技术最高准则、新旧体系演化编年史与全要素工程蓝图 |
| **类魂武器解耦战斗配置指南** | [`docs/02_工程执行/类魂战斗系统配置指南.md`](docs/02_工程执行/类魂战斗系统配置指南.md) | 纯净 Manny/Quinn 小人配置、武器数据资产创建、连招蒙太奇、打击感调优、类魂博弈 AI、判定切换与沙盒指南 |
| **第三方动画资源委托与交接指南** | [`docs/02_工程执行/动画资源委托与交接规约.md`](docs/02_工程执行/动画资源委托与交接规约.md) | 脱敏面向第三方的动作资产委托规约（徒手格挡、战术翻滚、直剑、大剑；战斧为待委托项）与智能体全自动集成流水线 |
| **第三方复杂测试场景委托与交接规约** | [`docs/02_工程执行/测试场景委托与交接规约.md`](docs/02_工程执行/测试场景委托与交接规约.md) | 面向外部策划/测试设计方的项目能力清单、现行沙盒局限性分析、AI 复杂测试场景设计要求与交付验收标准 |
| **黑盐修道院关卡部署规约** | [`docs/02_工程执行/黑盐修道院关卡部署规约.md`](docs/02_工程执行/黑盐修道院关卡部署规约.md) | 压缩版 `L_MirehavenAbbey` 正式部署蓝图：4 名高反差 NPC、8~9 多用途物品、2~3 区、通用开放世界 7-Slot 协议、两拍演出制与 15 组用例 |
| **文档总目录与导读索引** | [`docs/README.md`](docs/README.md) | 角色化阅读路线（制作人/策划/工程师）、全案目录索引 |
| **代码框架与实现逻辑导读** | [`docs/02_工程执行/代码框架导读.md`](docs/02_工程执行/代码框架导读.md) | 10 阶段渐进阅读路线、78 文件职责矩阵与核心业务时序图 |
| **可玩性验证与AI评估白皮书** | [`docs/01_设计体系/可玩性验证与AI接入评估白皮书.md`](docs/01_设计体系/可玩性验证与AI接入评估白皮书.md) | 评测白皮书、AI接入前可玩性结论与AI接入后质变要素 |
| **研发执行交接唯一信源 (HANDOFF)** | [`docs/02_工程执行/研发交接记录.md`](docs/02_工程执行/研发交接记录.md) | 研发进度追踪、POC 裁决、P1 成果记录、疑难攻关与交接备忘 |
| **UE5 客户端架构与测试规约** | [`docs/02_工程执行/UE5架构与自动化测试规约.md`](docs/02_工程执行/UE5架构与自动化测试规约.md) | 模块 Public/Private 规范、沉浸机制实现与 14 套无头测试规约 |
| **工程构建与避坑指南** | [`docs/02_工程执行/工程构建与避坑指南.md`](docs/02_工程执行/工程构建与避坑指南.md) | 裸工程搭建与疑难杂症避坑（含独立视口输入修复、踢击判定节点切换、局部卡肉感重构、Junction 挂载等） |
| **第三方开发与内容配置指南** | [`docs/02_工程执行/内容配置与对话脚本指南.md`](docs/02_工程执行/内容配置与对话脚本指南.md) | 关卡搭建、防浮空吸附、6大NPC配置与类 SUDS 声明式脚本实操配置指南 |
| **游戏设计文档 (GDD v1.5)** | [`docs/01_设计体系/游戏设计文档_GDD.md`](docs/01_设计体系/游戏设计文档_GDD.md) | 玩法机制、三通道博弈、SPECIAL 与动态叙事策划规范 |
| **游戏技术规范 (TDD v2.6)** | [`docs/01_设计体系/游戏技术规范_TDD.md`](docs/01_设计体系/游戏技术规范_TDD.md) | 0.5B 语义路由架构（离线 POC）、DirectML GPU 推理目标与 10 状态动态 BNF 掩码 |
