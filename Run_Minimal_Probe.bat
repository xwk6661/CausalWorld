@echo off
chcp 65001 >nul
setlocal
echo ================================================================
echo   CausalWorld [Minimal] 三机位视觉探针 (-cwminimalprobe)
echo   产物: Saved\Screenshots\WindowsEditor\Minimal_01~03*.png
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
set "PROJECT_PATH=%~dp0CausalWorld.uproject"

if not exist "%ENGINE_EXE%" (
    echo [ERROR] 未找到虚幻引擎: %ENGINE_EXE%
    pause
    exit /b 1
)
if not exist "%~dp0Content\Maps\L_MinimalSandbox.umap" (
    echo [ERROR] 缺少 L_MinimalSandbox.umap，请先运行 Run_Minimal_Sandbox.bat 自动烘焙。
    pause
    exit /b 1
)

echo [探针] 启动示例关卡并自动截图 (约 6 秒后自动退出)...
"%ENGINE_EXE%" "%PROJECT_PATH%" "/Game/Maps/L_MinimalSandbox" -game -windowed -ResX=1280 -ResY=720 -cwminimalprobe -cwminimalprobeexit -log
set "PROBE_EXIT=%ERRORLEVEL%"

echo.
echo ================================================================
echo   探针退出码: %PROBE_EXIT%
echo   截图目录: %~dp0Saved\Screenshots\WindowsEditor\
echo   Minimal_01_Spawn.png         出生点全景（数据装配的地面与两名 NPC）
echo   Minimal_02_LockedChest.png   上锁工具箱近景（道具由 JSON 生成）
echo   Minimal_03_Steward.png       授权 NPC 近景（动作白名单由数据注入）
echo ================================================================
if "%~1"=="-pause" pause
exit /b %PROBE_EXIT%
