@echo off
chcp 65001 >nul
setlocal
echo ================================================================
echo   CausalWorld [Minimal] 数据驱动最小接入示例 (L_MinimalSandbox)
echo   一张关卡 = 一份 JSON，零每关 SceneBuilder (1280x720)
echo ================================================================
echo 【场景内容】(全部由 Content/SceneDefs/MinimalSandbox.json 装配):
echo   * 工坊工头·塞德里克  : 持 GrantAccess 权限，可凭火漆印放行库房
echo   * 货栈掮客·玛尔塔    : 只懂交易，无权放行 (越权必被门禁拦截)
echo   * 敞开的杂货木箱      : 可取【工坊火漆印】
echo   * 上锁的工具箱        : 需【库房钥匙】，内藏出入账册
echo   * 库房木门            : 凭火漆印交涉或直接用钥匙开启
echo.
echo 【核心按键】:
echo   [W/A/S/D] 移动   [C] 潜行蹲伏   [E] 交互/对话
echo   [Ctrl+E] 潜行绕背扒窃   [Tab/I] 行囊   [K] 属性   [F8] 因果遥测
echo   [~ 控制台] cw.Semantic.UseMock 1 切本地确定性 Mock (无网可玩)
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

if exist "%ENGINE_EXE%" (
    set "LAUNCH_BIN=%ENGINE_EXE%"
) else (
    set "LAUNCH_BIN=%ENGINE_CMD%"
)

if not exist "%LAUNCH_BIN%" (
    echo [ERROR] 未找到虚幻引擎: %LAUNCH_BIN%
    pause
    exit /b 1
)

if not exist "%~dp0Content\Maps\L_MinimalSandbox.umap" (
    echo [提示] 未找到 L_MinimalSandbox.umap，正在用脚本烘焙空关卡...
    "%ENGINE_CMD%" "%PROJECT_PATH%" -run=pythonscript -script="%~dp0Scripts\bake_minimal_sandbox.py" -unattended -nosplash
)

tasklist /FI "IMAGENAME eq UnrealEditor.exe" 2>NUL | find /I /N "UnrealEditor.exe">NUL
if "%ERRORLEVEL%"=="0" (
    echo [提示] 虚幻引擎编辑器正在运行，跳过离线编译。
) else (
    echo [自动构建] 正在核对并增量编译最新 C++ 源码...
    call "%BUILD_CMD%" CausalWorldEditor Win64 Development -project="%PROJECT_PATH%" -WaitMutex -NoHotReload
    if errorlevel 1 (
        echo [修复] 命中 UBT 导入库工艺缺陷，执行 RepairLink ...
        call "%~dp0Scripts\RepairLink.bat"
    )
)

echo.
echo [启动中] 正在进入数据驱动最小示例 (/Game/Maps/L_MinimalSandbox)...
"%LAUNCH_BIN%" "%PROJECT_PATH%" "/Game/Maps/L_MinimalSandbox" -game -windowed -ResX=1280 -ResY=720 -log
if %ERRORLEVEL% NEQ 0 (
    echo.
    echo [提示] 游戏运行异常退出 (ExitCode: %ERRORLEVEL%)
    pause
)
