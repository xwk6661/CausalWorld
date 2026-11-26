@echo off
chcp 65001 >nul
setlocal
echo ================================================================
echo   CausalWorld 沙盒视觉与交互多角度校准探针 (Sandbox Visual Probe)
echo   独立视口自动执行 9 机位截图，约 12 秒后安全退出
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
set "PROJECT_PATH=%~dp0CausalWorld.uproject"

if exist "%ENGINE_EXE%" (
    set "LAUNCH_BIN=%ENGINE_EXE%"
) else (
    set "LAUNCH_BIN=%ENGINE_CMD%"
)

if not exist "%LAUNCH_BIN%" (
    echo [ERROR] Unreal Engine executable not found at %LAUNCH_BIN%
    if "%~1"=="-pause" (
        pause
    )
    exit /b 1
)

echo [启动探针] 正在拉起 1280x720 视口执行自动化多角度截图...
"%LAUNCH_BIN%" "%PROJECT_PATH%" -game -windowed -ResX=1280 -ResY=720 -cwsandboxprobe -cwsandboxprobeexit -log

echo [完成] 探针运行完毕，截图见 Saved\Screenshots\WindowsEditor\Sandbox_01~09*.png
if "%~1"=="-pause" (
    pause
)
exit /b 0
