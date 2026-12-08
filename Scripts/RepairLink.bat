@echo off
chcp 65001 >nul
setlocal enabledelayedexpansion
echo ================================================================
echo   CausalWorld 链接修复 (RepairLink)
echo   用途: 绕过 UBT 导入库动作缺陷 (/DEF 缺参数) 导致的重链失败
echo ================================================================

set "ROOT=%~dp0.."
for %%I in ("%ROOT%") do set "ROOT=%%~fI"
set "RSP=%ROOT%\Intermediate\Build\Win64\x64\UnrealEditor\Development\CausalWorld\UnrealEditor-CausalWorld.dll.rsp"
set "LIBOUT=%ROOT%\Intermediate\Build\Win64\x64\UnrealEditor\Development\CausalWorld\UnrealEditor-CausalWorld.lib"

if not exist "%RSP%" (
    echo [RepairLink] 未找到链接响应文件，本次无待链接改动，无需修复。
    exit /b 0
)

set "VCROOT="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCROOT=%%i"
)
if not defined VCROOT if exist "D:\Program Files\Microsoft Visual Studio\2022\VC\Tools\MSVC" set "VCROOT=D:\Program Files\Microsoft Visual Studio\2022"
if not defined VCROOT if exist "C:\Program Files\Microsoft Visual Studio\2022\VC\Tools\MSVC" set "VCROOT=C:\Program Files\Microsoft Visual Studio\2022"
REM Standalone VS is optional: fallback to the engine-bundled toolchain below

set "MSVC="
set "TOOLBIN="
if defined VCROOT (
    for /d %%d in ("%VCROOT%\VC\Tools\MSVC\*") do set "MSVC=%%~d"
    if defined MSVC set "TOOLBIN=%MSVC%\bin\Hostx64\x64"
)

REM 回退：本机未安装独立 VS 时，改用随引擎捆绑的 E:\UE_AutoSDK 工具链（UBT 实际使用的就是它）
if not defined TOOLBIN (
    for /d %%d in ("E:\UE_AutoSDK\HostWin64\Win64\VS2022\*") do (
        if exist "%%~d\bin\Hostx64\x64\link.exe" set "TOOLBIN=%%~d\bin\Hostx64\x64"
    )
)
if not defined TOOLBIN (
    echo [RepairLink] 未能定位 MSVC 工具链（既无独立 VS 也无捆绑 E:\UE_AutoSDK）。
    exit /b 1
)

set "PATH=%TOOLBIN%;%PATH%"
echo [RepairLink] 工具链: %TOOLBIN%

if not defined UE_ENGINE_ROOT if exist "D:\UnrealEngine\UE_5.6\Engine\Source" set "UE_ENGINE_ROOT=D:\UnrealEngine\UE_5.6"
if not defined UE_ENGINE_ROOT if exist "F:\UnrealEngine\UE_5.6\Engine\Source" set "UE_ENGINE_ROOT=F:\UnrealEngine\UE_5.6"
if not defined UE_ENGINE_ROOT (
    echo [RepairLink] 未能定位 UE_ENGINE_ROOT。
    exit /b 1
)

echo [RepairLink] 正在重链 UnrealEditor-CausalWorld.dll ...
pushd "%UE_ENGINE_ROOT%\Engine\Source"
link.exe /NOLOGO @"%RSP%"
set "LINK_RC=%ERRORLEVEL%"
popd
if not "%LINK_RC%"=="0" (
    echo [RepairLink] 重链失败（退出码 %LINK_RC%），请查看上方 LINK 输出。
    exit /b 2
)

if not exist "%ROOT%\Saved" mkdir "%ROOT%\Saved"
> "%ROOT%\Saved\cw_link.def" echo LIBRARY UnrealEditor-CausalWorld
>> "%ROOT%\Saved\cw_link.def" echo EXPORTS
lib.exe /NOLOGO /DEF:"%ROOT%\Saved\cw_link.def" /MACHINE:x64 /OUT:"%LIBOUT%" >nul
if errorlevel 1 (
    echo [RepairLink] 占位导入库生成失败（不影响运行，可忽略）。
)

REM ---- 4. 手工重写 target 收据（UBT 自派子进程会失败，手工执行同一命令可成功）----
set "METADATA_IN=%ROOT%\Intermediate\Build\Win64\x64\CausalWorldEditor\Development\TargetMetadata.dat"
set "DOTNET=%UE_ENGINE_ROOT%\Engine\Binaries\ThirdParty\DotNet\8.0.300\win-x64\dotnet.exe"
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
        if exist "%~dp0CausalWorldEditor.target.template.json" copy /y "%~dp0CausalWorldEditor.target.template.json" "%ROOT%\Binaries\Win64\CausalWorldEditor.target" >nul
    )
) else (
    if exist "%~dp0CausalWorldEditor.target.template.json" (
        copy /y "%~dp0CausalWorldEditor.target.template.json" "%ROOT%\Binaries\Win64\CausalWorldEditor.target" >nul
        echo [RepairLink] 已用模板补齐 target 收据
    )
)

echo [RepairLink] 完成。DLL 已更新，可正常启动游戏。
exit /b 0
