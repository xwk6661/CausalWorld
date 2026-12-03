@echo off
chcp 65001 >nul
setlocal
echo ================================================================
echo   CausalWorld [Minimal] 数据驱动最小示例无头回归 (TC-M01 ~ TC-M09)
echo   断言: JSON 解析 / 通用装配 / 动作白名单 / 上锁钥匙 /
echo         空手拒绝 / 凭据放行 / 单写者原子性 / 认知隔离 / 数据注入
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
set "ENGINE_CMD=%UE_ENGINE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
set "PROJECT_PATH=%~dp0CausalWorld.uproject"

if not exist "%ENGINE_CMD%" (
    echo [ERROR] 未找到虚幻引擎: %ENGINE_CMD%
    pause
    exit /b 1
)

"%ENGINE_CMD%" "%PROJECT_PATH%" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=minimal_sandbox
set "MINIMAL_EXIT=%ERRORLEVEL%"

echo.
echo ================================================================
echo   MINIMAL SUMMARY
echo ================================================================
if exist "%~dp0Saved\CausalWorld\Regression_Summary_Minimal.json" (
    type "%~dp0Saved\CausalWorld\Regression_Summary_Minimal.json"
) else (
    echo [WARN] 未生成 Regression_Summary_Minimal.json，请检查 Saved\Logs 下的运行日志。
)
echo ================================================================
if "%~1"=="-pause" pause
exit /b %MINIMAL_EXIT%
