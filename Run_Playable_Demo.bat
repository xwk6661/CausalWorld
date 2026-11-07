@echo off
setlocal
echo ================================================================
echo   CausalWorld P1 滑板级开放世界交互切片 (Playable Skateboard Demo)
echo   启动独立窗口化体验 (1280x720)
echo ================================================================
echo 操作指南:
echo   [W/A/S/D] 角色移动控制
echo   [鼠标]    第三人称环顾视口
echo   [鼠标左键] 挥击近战武器 (攻击守卫将触发警觉、追击与迎击反抗)
echo   [C/Ctrl]  切换潜行姿态 (半蹲消音、压制 NPC 听觉、背后顺手牵羊活体目标)
echo   [E]       准星拾取地面道具 / 对准生者开启对话博弈 / 潜行绕背扒窃 / 对准尸体搜刮战利品
echo   [1/2/3]   对话模式下选择交涉方案:
echo             [1] 通道一 (日常交涉: 0 模型开销)
echo             [2] 通道二 (力量威慑: 成功放行并开启北门路障)
echo             [3] 通道三 (凭证出示: 烛台把柄使守卫惊恐让路)
echo   [R]       搜刮模式下 [全部拾取 (Take All)] / 平时模式下丢弃测试物品
echo   [Tab/I]   开启角色属性与随身行囊面板 (SPECIAL 与负重系统)
echo   [Esc]     系统暂停菜单 (集成继续游戏、储存游戏浏览器、读取进度浏览器、快速保存、快速读取、行囊面板与退出)
echo   [F3]      切换NPC视野与感知范围可视化 (青色=135°视锥/黄色=3.5m听觉圈/绿色=可见射线/红色=掩体阻挡)
echo   [F9]      快捷快速读取最新存档 (支持快速存档/自动存档/手动存档自动降序捕获)
echo   [顶部罗盘] 420px 8 航向罗盘与城镇全员 POI 实时导航
echo   [状态横幅] 屏幕顶部实时展示存读盘、战利品拾取、犯罪目击与放行通知
echo ----------------------------------------------------------------
echo 本次工业级重构特性 (通用行为树 AI 框架 ^& 上古卷轴式行为包):
echo   1. 自主行为与作息驱动 (Autonomous Behavior Packages):
echo      - NPC 不再原地站桩！格雷格与拉迪姆按航线多路点规律巡逻，阿廖娜与库尼什在区域内自主漫步，汉斯坚守哨位站桩扫视。
echo      - 包含路点进阶 (Loop/PingPong/Random)、到站随机驻留等待、自言自语/吆喝动态台词 (Barks)。
echo   2. 空间感知与玩家动态反馈 (Player Perception ^& Feedback):
echo      - 玩家接近注视瞩目 (Look-At Tracking) 与主动寒暄问候 (Greeting Barks)。
echo      - 察觉周围正常奔跑脚步声或潜行极限逼近时，立即由平静 (Normal) 转为起疑 (Suspicious)，前往声源可疑点勘验。
echo   3. 阵营特质与遇袭反馈分流 (Brave Combat vs Craven Flee):
echo      - 守卫/勇敢 NPC (Brave): 拔剑进入迎战姿态，发起近战挥砍追击与群体协同连带警备。
echo      - 平民/胆怯 NPC (Craven): 立即转入恐慌逃窜 (Flee)，以 380cm/s 速度向远离危险源方向疾奔并呼救。
echo   4. 行为包优先级堆栈抢占与无缝恢复 (Priority Preemption Stack):
echo      - 优先级梯队：交涉对话 (200) > 战斗迎战 (100) > 恐慌逃跑 (80) > 起疑探查 (50) > 寒暄注视 (30) > 常态日常 (10)。
echo      - 玩家与 NPC 对话时其自主暂停日常并转向玩家；对话关闭后自动无缝恢复原漫步/巡逻作息！
echo   5. 策划级数据解耦 (Data-Driven Architecture):
echo      - 支持 PrimaryDataAsset (UCWNPCAIDataAsset) 预设或关卡实例细节面板 (InlineAIPackages) 自由配置，零 C++ 编码门槛。
echo ----------------------------------------------------------------
echo 场景互动与联防测试特性:
echo   1. 守卫视线联防机制: 攻击守卫【格雷格】(深蓝)，旁边视线内的守卫【汉斯】(铁灰蓝)
echo      将立即受到框架射线/视锥检测判定，拔剑协助格雷格夹击玩家(0 AI 开销)!
echo   2. 城镇全员生态 (6 名角色各具独立坐标、外观色彩与独有声明式对白):
echo      - 格雷格 & 汉斯 (北门双哨卡守卫, 视线互保, 威慑/交涉通行)
echo      - 执政官·拉迪姆 (中央广场, 城镇治安官, 通行证与悬赏调查)
echo      - 木匠·库内什   (伐木场工坊, 负债欠款纠纷与懦弱屈服)
echo      - 草药商·阿莱娜 (集市摊位, 售卖疗伤草药与透露守卫弱点情报)
echo      - 销赃客·弗里茨 (背街暗巷角落, 高价120金币收购银烛台/售开锁器)
echo ================================================================

set "ENGINE_CMD=D:\UnrealEngine\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
set "PROJECT_PATH=%~dp0CausalWorld.uproject"

if not exist "%ENGINE_CMD%" (
    echo [ERROR] UnrealEditor-Cmd.exe not found at %ENGINE_CMD%
    pause
    exit /b 1
)

"%ENGINE_CMD%" "%PROJECT_PATH%" -game -windowed -ResX=1280 -ResY=720 -log
