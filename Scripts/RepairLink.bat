@echo off
chcp 65001 >nul
setlocal enabledelayedexpansion
echo ================================================================
echo   TheCovertWeb 链接修复 (RepairLink)
echo   用途: 绕过 UBT 导入库动作缺陷 (/DEF 缺参数) 导致的重链失败
echo ================================================================

set "ROOT=%~dp0.."
for %%I in ("%ROOT%") do set "ROOT=%%~fI"
set "RSP=%ROOT%\Intermediate\Build\Win64\x64\UnrealEditor\Development\TheCovertWeb\UnrealEditor-TheCovertWeb.dll.rsp"
set "LIBOUT=%ROOT%\Intermediate\Build\Win64\x64\UnrealEditor\Development\TheCovertWeb\UnrealEditor-TheCovertWeb.lib"
set "DEVICE_CONFIG=%ROOT%\Config\device.local.json"

if not exist "%RSP%" (
    echo [RepairLink] 未找到链接响应文件，本次无待链接改动，无需修复。
    exit /b 0
)

call "%~dp0ResolveEngineRoot.bat"
if errorlevel 1 (
    echo [RepairLink] 未能定位 UE_ENGINE_ROOT。
    exit /b 1
)

set "TOOLBIN="
set "CFG_TOOLCHAIN="
call :read_json_string "%DEVICE_CONFIG%" "ToolchainRoot" CFG_TOOLCHAIN
if defined CFG_TOOLCHAIN (
    if exist "!CFG_TOOLCHAIN!\bin\Hostx64\x64\link.exe" (
        set "TOOLBIN=!CFG_TOOLCHAIN!\bin\Hostx64\x64"
    ) else (
        echo [RepairLink] Ignoring device config ToolchainRoot=!CFG_TOOLCHAIN!: link.exe not found.
    )
)

if not defined TOOLBIN (
    set "VCROOT="
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if exist "!VSWHERE!" (
        for /f "usebackq tokens=*" %%i in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCROOT=%%i"
    )
    if not defined VCROOT if exist "D:\Program Files\Microsoft Visual Studio\2022\VC\Tools\MSVC" set "VCROOT=D:\Program Files\Microsoft Visual Studio\2022"
    if not defined VCROOT if exist "C:\Program Files\Microsoft Visual Studio\2022\VC\Tools\MSVC" set "VCROOT=C:\Program Files\Microsoft Visual Studio\2022"
    if not defined VCROOT if exist "E:\Program Files\Microsoft Visual Studio\2022\VC\Tools\MSVC" set "VCROOT=E:\Program Files\Microsoft Visual Studio\2022"

    if defined VCROOT (
        for /d %%d in ("!VCROOT!\VC\Tools\MSVC\*") do (
            if exist "%%~d\bin\Hostx64\x64\link.exe" set "TOOLBIN=%%~d\bin\Hostx64\x64"
        )
    )
)

REM 回退：本机未安装独立 VS 时，改用 AutoSDK 工具链（%UE_SDKS_ROOT% 或 E:\UE_AutoSDK）
if not defined TOOLBIN if defined UE_SDKS_ROOT (
    for /d %%d in ("%UE_SDKS_ROOT%\HostWin64\Win64\VS2022\*") do (
        if exist "%%~d\bin\Hostx64\x64\link.exe" set "TOOLBIN=%%~d\bin\Hostx64\x64"
    )
)
if not defined TOOLBIN (
    for /d %%d in ("E:\UE_AutoSDK\HostWin64\Win64\VS2022\*") do (
        if exist "%%~d\bin\Hostx64\x64\link.exe" set "TOOLBIN=%%~d\bin\Hostx64\x64"
    )
)
if not defined TOOLBIN (
    echo [RepairLink] 未能定位 MSVC 工具链（既无独立 VS 也无 AutoSDK）。
    exit /b 1
)

set "PATH=%TOOLBIN%;%PATH%"
echo [RepairLink] 工具链: %TOOLBIN%

echo [RepairLink] 正在重链 UnrealEditor-TheCovertWeb.dll ...
pushd "%UE_ENGINE_ROOT%\Engine\Source"
link.exe /NOLOGO @"%RSP%"
set "LINK_RC=%ERRORLEVEL%"
popd
if not "%LINK_RC%"=="0" (
    echo [RepairLink] 重链失败（退出码 %LINK_RC%），请查看上方 LINK 输出。
    exit /b 2
)

if not exist "%ROOT%\Saved" mkdir "%ROOT%\Saved"
> "%ROOT%\Saved\cw_link.def" echo LIBRARY UnrealEditor-TheCovertWeb
>> "%ROOT%\Saved\cw_link.def" echo EXPORTS
lib.exe /NOLOGO /DEF:"%ROOT%\Saved\cw_link.def" /MACHINE:x64 /OUT:"%LIBOUT%" >nul
if errorlevel 1 (
    echo [RepairLink] 占位导入库生成失败（不影响运行，可忽略）。
)

REM ---- 4. 手工重写 target 收据（UBT 自派子进程会失败，手工执行同一命令可成功）----
set "METADATA_IN=%ROOT%\Intermediate\Build\Win64\x64\TheCovertWebEditor\Development\TargetMetadata.dat"
set "DOTNET="
for /d %%D in ("%UE_ENGINE_ROOT%\Engine\Binaries\ThirdParty\DotNet\*") do (
    if exist "%%~fD\win-x64\dotnet.exe" set "DOTNET=%%~fD\win-x64\dotnet.exe"
)
set "UBT=%UE_ENGINE_ROOT%\Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.dll"
if exist "%METADATA_IN%" if exist "%DOTNET%" (
    pushd "%UE_ENGINE_ROOT%\Engine\Source"
    "%DOTNET%" "%UBT%" -Mode=WriteMetadata -Input="%METADATA_IN%" -Version=2 >nul 2>&1
    set "META_RC=!ERRORLEVEL!"
    popd
    if "!META_RC!"=="0" (
        echo [RepairLink] 已重建 target 收据（WriteMetadata 手工执行成功）
    ) else (
        echo [RepairLink] WriteMetadata 手工执行失败（!META_RC!），回退为模板收据
        if exist "%~dp0TheCovertWebEditor.target.template.json" copy /y "%~dp0TheCovertWebEditor.target.template.json" "%ROOT%\Binaries\Win64\TheCovertWebEditor.target" >nul
    )
) else (
    if exist "%~dp0TheCovertWebEditor.target.template.json" (
        copy /y "%~dp0TheCovertWebEditor.target.template.json" "%ROOT%\Binaries\Win64\TheCovertWebEditor.target" >nul
        echo [RepairLink] 已用模板补齐 target 收据
    )
)

echo [RepairLink] 完成。DLL 已更新，可正常启动游戏。
exit /b 0

:read_json_string
set "%~3="
if not exist "%~1" goto :eof
setlocal EnableDelayedExpansion
set "_RJS_RAW="
for /f "usebackq tokens=1,* delims=:" %%A in (`findstr /i /c:"%~2" "%~1" 2^>nul`) do (
    if not defined _RJS_RAW (
        set "_RJS_K=%%A"
        set "_RJS_K=!_RJS_K:"=!"
        set "_RJS_K=!_RJS_K: =!"
        set "_RJS_K=!_RJS_K:	=!"
        if /i "!_RJS_K!"=="%~2" set "_RJS_RAW=%%B"
    )
)
if not defined _RJS_RAW (
    endlocal
    goto :eof
)
set "_RJS_VAL=!_RJS_RAW:"=!"
set "_RJS_VAL=!_RJS_VAL:,=!"
for /f "tokens=*" %%V in ("!_RJS_VAL!") do set "_RJS_VAL=%%V"
if not defined _RJS_VAL (
    endlocal
    goto :eof
)
:rjs_trim_tail
if "!_RJS_VAL:~-1!"==" " (
    set "_RJS_VAL=!_RJS_VAL:~0,-1!"
    if defined _RJS_VAL goto :rjs_trim_tail
)
if defined _RJS_VAL (
    set "_RJS_VAL=!_RJS_VAL:\\=\!"
    set "_RJS_VAL=!_RJS_VAL:/=\!"
)
for /f "delims=" %%R in ("!_RJS_VAL!") do (
    endlocal
    set "%~3=%%R"
)
goto :eof
