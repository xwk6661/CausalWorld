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
echo   [E]       准星拾取地面道具 / 对准生者开启对话博弈 / 对准尸体搜刮战利品
echo   [1/2/3]   对话模式下选择交涉方案:
echo             [1] 通道一 (日常交涉: 0 模型开销)
echo             [2] 通道二 (力量威慑: 成功放行并开启北门路障)
echo             [3] 通道三 (凭证出示: 烛台把柄使守卫惊恐让路)
echo   [R]       搜刮模式下 [全部拾取 (Take All)] / 平时模式下丢弃测试物品
echo   [Tab/I]   开启角色属性与随身行囊面板 (SPECIAL 与负重系统)
echo   [Esc]     系统暂停菜单 (集成继续游戏、快速存档、快速读取、行囊面板与退出)
echo   [顶部罗盘] 420px 8 航向罗盘与城镇全员 POI 实时导航
echo   [状态横幅] 屏幕顶部实时展示存读盘、战利品拾取、犯罪目击与放行通知
echo ----------------------------------------------------------------
echo 本次更新测试特性:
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
