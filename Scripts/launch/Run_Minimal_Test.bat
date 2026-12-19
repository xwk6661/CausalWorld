@echo off
chcp 65001 >nul
setlocal
for %%I in ("%~dp0..\..") do set "REPO_ROOT=%%~fI\"
echo ================================================================
echo   TheCovertWeb [Minimal] 数据驱动最小示例无头回归 (TC-M01 ~ TC-M09)
echo   断言: JSON 解析 / 通用装配 / 动作白名单 / 上锁钥匙 /
echo         空手拒绝 / 凭据放行 / 单写者原子性 / 认知隔离 / 数据注入
echo ================================================================

call "%REPO_ROOT%Scripts\ResolveEngineRoot.bat"
if errorlevel 1 exit /b 1
set "ENGINE_CMD=%UE_ENGINE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
set "PROJECT_PATH=%REPO_ROOT%TheCovertWeb.uproject"

if not exist "%ENGINE_CMD%" (
    echo [ERROR] 未找到虚幻引擎: %ENGINE_CMD%
    if "%~1"=="-pause" pause
    exit /b 1
)

"%ENGINE_CMD%" "%PROJECT_PATH%" -game -nullrhi -unattended -nosplash -aiwbench -aiwscenario=minimal_sandbox
set "MINIMAL_EXIT=%ERRORLEVEL%"

echo.
echo ================================================================
echo   MINIMAL SUMMARY
echo ================================================================
if exist "%REPO_ROOT%Saved\TheCovertWeb\Regression_Summary_Minimal.json" (
    type "%REPO_ROOT%Saved\TheCovertWeb\Regression_Summary_Minimal.json"
) else (
    echo [WARN] 未生成 Regression_Summary_Minimal.json，请检查 Saved\Logs 下的运行日志。
)
echo ================================================================
if "%~1"=="-pause" pause
exit /b %MINIMAL_EXIT%
