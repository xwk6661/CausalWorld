@echo off
chcp 65001 >nul
setlocal
echo ================================================================
echo   CausalWorld 类魂战斗系统与开放世界交互切片 (Playable Demo)
echo   启动独立窗口化体验 (1280x720)
echo ================================================================
echo 【类魂战斗操作指南 (Souls-Like Combat)】:
echo   [Q / 鼠标中键]  目标锁定 (Lock-On): 镜头自适应对准前锋敌人，切换八向平移
echo   [鼠标微滑]      左右切换锁定目标 (Cycle Targets)
echo   [鼠标左键]      轻攻击连招 (Light Attack Combo): 消耗16精力，触发刀身精准扫掠
echo   [X 键]          重攻击蓄力劈砍 (Heavy Attack): 消耗35精力，高额削韧破防
echo   [鼠标右键 按住] 举盾防御 (Block): 免除85%%伤害，受击抵扣精力槽
echo   [F 键]          完美弹反/招架 (Parry): 受击瞬间反震敌人兵刃，触发弹刀反冲
echo   [空格 / Alt]    战术翻滚闪避 (Dodge Roll): 0.35s 无敌帧，中断后摇位移
echo.
echo 【系统与角色交互】:
echo   [W/A/S/D] 角色移动控制 (锁定状态下为环绕敌人的八向平移)
echo   [C/Ctrl]  切换潜行姿态 (半蹲消音、绕背活体扒窃)
echo   [E]       准星拾取地面道具 / 对准生者开启对话博弈 / 潜行绕背扒窃 / 搜刮战利品
echo   [1/2/3]   对话模式下选择交涉方案
echo   [Tab/I]   开启角色属性与随身行囊面板 (SPECIAL 与负重系统)
echo   [Esc]     系统暂停菜单 (存档/读档/行囊/设置)
echo   [F3]      切换NPC视野与感知范围可视化 (青色=视锥/黄色=听觉圈/绿红=视线射线)
echo   [F9]      快捷快速读取最新存档
echo ----------------------------------------------------------------
echo 【核心机制提示】:
echo   1. 屏幕左下方实时展示：[生命值]、[AP点数]、[精力值(绿)]、[架势条(黄)] 与动作状态角标
echo   2. 锁定敌人时其胸口将显示金色 [◆ 锁定] 准星，屏幕顶端罗盘下方显示其血条与架势条
echo   3. 精准武器切削：每次挥砍均进行刀刃 3 锚点物理级 Sweep 检测，拒绝拖尾光效假碰撞！
echo ================================================================

set "ENGINE_CMD=D:\UnrealEngine\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
set "BUILD_CMD=D:\UnrealEngine\UE_5.6\Engine\Build\BatchFiles\Build.bat"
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
echo [启动中] 正在启动独立测试视口...
"%ENGINE_CMD%" "%PROJECT_PATH%" -game -windowed -ResX=1280 -ResY=720 -log
if %ERRORLEVEL% NEQ 0 (
    echo.
    echo [提示] 游戏运行异常退出 (ExitCode: %ERRORLEVEL%)
    pause
)
