@echo off
chcp 65001 >nul
setlocal
echo ================================================================
echo   CausalWorld 独立类魂战斗训练竞技场 (Combat Arena Sandbox)
echo   启动独立专属测试视口 (1280x720) - 专用战斗关卡: L_CombatArena
echo   [竞技场对手特性]:
echo     * 战术环绕步态 (Circling Standoff): 不再笔直逼近，而是动态对峙环绕
echo     * 招式体系: 具备与玩家完全同款的轻击三连、蓄力重击与专属战技
echo     * 即时防御反制: 侦测玩家攻击起手，以举盾格挡、侧后翻滚或极限弹反应对
echo     * 后摇调息拉扯: 连招结束后主动拉开间距，形成类魂回合制博弈张力
echo ================================================================
echo 【类魂纯徒手格斗与解剖学判定控制指南】:
echo   [鼠标左键]      纯徒手连招 (直拳 25 -^> 勾拳 30 -^> 终结飞踢 45，解剖学骨骼扫掠判定)
echo   [X 键]          霸体蓄力重拳 (Heavy Attack: 压低重心重拳冲刺，高额破防与削韧)
echo   [V 键]          升龙回旋踢战技 (Unarmed Art: 专属霸体腾空回旋飞踢)
echo   [Z 键]          武器系统 (现行基线锁定纯徒手；多武器数据资产作为备用库保留)
echo   [鼠标右键 按住] 防御架势 (Block: 徒手格挡免伤 60%%，受击抵扣精力槽)
echo   [F 键]          极速弹反/招架 (Parry: 招架反震敌人并造成重度削韧破防)
echo   [空格 / Alt]    战术滑步闪避 (Dodge Roll / Dash: 0.35s 无敌帧)
echo   [Q / 鼠标中键]  目标锁定 (Lock-On: 镜头自适应对准前锋敌人，八向平移)
echo.
echo 【系统与角色操作】:
echo   [W/A/S/D]   角色移动控制 (锁定状态下为环绕敌人的八向平移)
echo   [CapsLock]  切换移动步态 (沉稳步行 200cm/s ^<--^> 标准慢跑 480cm/s)
echo   [ [ / ] ]   实时微调当前模式移速 (步进 ±20 cm/s，屏幕浮字显示)
echo   [C / Ctrl]  切换潜行下蹲 (顺滑过渡动作下蹲与站起，纯空手半蹲待机与行走)
echo   [B 键]      开启/关闭战斗碰撞盒与立体扫掠框可视化
echo   [G 键]      切换时间流速慢放 (1.0x -^> 0.2x -^> 0.05x -^> 1.0x)
echo   [N 键]      切换NPC视野与感知范围可视化
echo   [E]         与假人/守卫交互
echo   [Tab/I/K]   开启老滚式角色面板与属性/技能加点 (有点数时金黄按钮加点)
echo   [Esc]       系统暂停菜单
echo ================================================================

if not defined UE_ENGINE_ROOT (
    if exist "D:\UnrealEngine\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" (
        set "UE_ENGINE_ROOT=D:\UnrealEngine\UE_5.6"
    ) else if exist "F:\UnrealEngine\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" (
        set "UE_ENGINE_ROOT=F:\UnrealEngine\UE_5.6"
    ) else (
        set "UE_ENGINE_ROOT=D:\UnrealEngine\UE_5.6"
    )
)
set "ENGINE_EXE=%UE_ENGINE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe"
set "ENGINE_CMD=%UE_ENGINE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
set "BUILD_CMD=%UE_ENGINE_ROOT%\Engine\Build\BatchFiles\Build.bat"
set "PROJECT_PATH=%~dp0CausalWorld.uproject"

if not exist "%ENGINE_CMD%" (
    echo [ERROR] UnrealEditor-Cmd.exe not found at %ENGINE_CMD%
    pause
    exit /b 1
)

tasklist /FI "IMAGENAME eq UnrealEditor.exe" 2>NUL | find /I /N "UnrealEditor.exe">NUL
if "%ERRORLEVEL%"=="0" (
    echo [提示] 虚幻引擎编辑器正在运行中，跳过离线DLL构建（若改动了C++代码请在编辑器内按 Ctrl+Alt+F11 热重载）。
) else (
    echo [自动构建] 编辑器已关闭，正在检查并增量编译最新 C++ 源码以更新 DLL...
    call "%BUILD_CMD%" CausalWorldEditor Win64 Development "%PROJECT_PATH%" -WaitMutex
)

echo.
echo [启动中] 正在启动竞技场独立测试视口...
if exist "%ENGINE_EXE%" (
    "%ENGINE_EXE%" "%PROJECT_PATH%" /Game/Maps/L_CombatArena -game -windowed -ResX=1280 -ResY=720 -log
) else (
    "%ENGINE_CMD%" "%PROJECT_PATH%" /Game/Maps/L_CombatArena -game -windowed -ResX=1280 -ResY=720 -log
)
if %ERRORLEVEL% NEQ 0 (
    echo.
    echo [提示] 游戏运行异常退出 (ExitCode: %ERRORLEVEL%)
    pause
)
