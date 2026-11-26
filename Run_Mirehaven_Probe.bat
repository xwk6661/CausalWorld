@echo off
chcp 65001 >nul
setlocal
echo ================================================================
echo   CausalWorld [Step 2] 黑盐修道院多机位视觉校准探针
echo   抓取玩家视角 / 高空俯视 / 侧向全景 / 三分区道具 / 筹码盘与栽赃 UI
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
    exit /b 1
)

echo [启动探针] 正在加载 /Game/Maps/L_MirehavenAbbey 执行 8 机位截图...
"%LAUNCH_BIN%" "%PROJECT_PATH%" "/Game/Maps/L_MirehavenAbbey" -game -windowed -ResX=1280 -ResY=720 -cwmirehavenprobe -cwmirehavenprobeexit -log

echo [完成] 截图已保存至 Saved\Screenshots\WindowsEditor\Mirehaven_01~08*.png
if "%~1"=="-pause" (
    pause
)
exit /b 0
