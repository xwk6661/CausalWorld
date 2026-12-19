@echo off
chcp 65001 >nul
setlocal
echo ================================================================
echo   TheCovertWeb [Step 2] 黑河商路：十字河湾 (L_BlackRiverTrade)
echo   5 区域商路封锁 / 12 NPC 生态 ^& 动态条款与仲裁升级
echo ================================================================
echo 【场景分区与核心交互物】:
echo   * 北岸领主哨卡 : 万斯 / 黑尔 / 布拉姆 / 黑河吊桥铁闸(需商路特许状)
echo   * 黑河商队营地 : 奥林 / 罗尔夫(白天) / 托比 / 加雷斯 / 封扣货箱与暗账货台
echo   * 河湾药师棚   : 塞拉 / 莉娜 / 配药台 / 急症退热合剂补给线
echo   * 黑水暗渡码头 : 玛伦 / 克鲁(白天驿集) / 暗渡水门(需渡帮铜牌)
echo   * 河湾中转驿集 : 托马 / 封锁告示 / 驿栈长桌 / 四向路标
echo.
echo 【核心按键与机制】:
echo   [W/A/S/D] 移动   [CapsLock] 步行/慢跑   [C / Ctrl] 潜行蹲伏
echo   [E]       交互/勘验/阅读/对话   [Ctrl+E] 潜行扒窃与栽赃
echo   [Tab/I]   背包筹码与属性   [J] 完整任务图谱   [F5] 快速存档   [F9] 快速读档
echo   [F8]      因果遥测看板   [Esc] 取消/暂停
echo   [~ 控制台] cw.Cognitive.Mode 0=LiveLLM / 1=DeterministicUtility / 2=RecordedReplay
echo   [~ 控制台] cw.SetHour 20 1  快进到黄昏   cw.AdvanceHours 6  跨昼夜验证
echo ================================================================

call "%~dp0Scripts\ResolveEngineRoot.bat"
if errorlevel 1 (
    if "%~1"=="-pause" pause
    exit /b 1
)
set "ENGINE_EXE=%UE_ENGINE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe"
set "ENGINE_CMD=%UE_ENGINE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
set "BUILD_CMD=%UE_ENGINE_ROOT%\Engine\Build\BatchFiles\Build.bat"
set "PROJECT_PATH=%~dp0TheCovertWeb.uproject"

if exist "%ENGINE_EXE%" (
    set "LAUNCH_BIN=%ENGINE_EXE%"
) else (
    set "LAUNCH_BIN=%ENGINE_CMD%"
)

if not exist "%LAUNCH_BIN%" (
    echo [ERROR] Unreal Engine executable not found at %LAUNCH_BIN%
    if "%~1"=="-pause" pause
    exit /b 1
)

tasklist /FI "IMAGENAME eq UnrealEditor.exe" 2>NUL | find /I /N "UnrealEditor.exe">NUL
if "%ERRORLEVEL%"=="0" (
    echo [提示] 虚幻引擎编辑器正在运行，跳过离线编译。
) else (
    echo [自动构建] 正在核对并增量编译最新 C++ 源码...
    call "%BUILD_CMD%" TheCovertWebEditor Win64 Development -project="%PROJECT_PATH%" -WaitMutex -NoHotReload
    if errorlevel 1 (
        echo [修复] 命中 UBT 导入库工艺缺陷，执行 RepairLink ...
        call "%~dp0Scripts\RepairLink.bat"
        if errorlevel 1 (
            echo [ERROR] 构建与链接修复失败，请查看上方编译输出。
            if "%~1"=="-pause" pause
            exit /b 1
        )
    )
)

echo.
echo [启动中] 正在进入《黑河商路：十字河湾》(/Game/World/Maps/L_BlackRiverTrade)...
"%LAUNCH_BIN%" "%PROJECT_PATH%" "/Game/World/Maps/L_BlackRiverTrade" -game -windowed -ResX=1280 -ResY=720 -log
set "LAUNCH_EXIT=%ERRORLEVEL%"
if %LAUNCH_EXIT% NEQ 0 (
    echo.
    echo [提示] 游戏运行异常退出 (ExitCode: %LAUNCH_EXIT%)
    if "%~1"=="-pause" pause
)
exit /b %LAUNCH_EXIT%
