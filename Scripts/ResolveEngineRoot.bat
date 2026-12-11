@echo off
rem Resolve UE_ENGINE_ROOT for this machine without hardcoding a single drive.
rem Set UE_ENGINE_ROOT yourself to override; otherwise probe common paths + registry.

if defined UE_ENGINE_ROOT if exist "%UE_ENGINE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" goto :eof
set "UE_ENGINE_ROOT="

setlocal EnableExtensions
set "FOUND="

for %%R in (
    "D:\UnrealEngine\UE_5.6"
    "F:\UnrealEngine\UE_5.6"
    "E:\UnrealEngine\UE_5.6"
    "E:\UE_5.6"
    "C:\UnrealEngine\UE_5.6"
    "D:\Program Files\Epic Games\UE_5.6"
    "C:\Program Files\Epic Games\UE_5.6"
) do (
    if not defined FOUND if exist "%%~R\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" set "FOUND=%%~R"
)

if not defined FOUND (
    for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.6" /v InstalledDirectory 2^>nul ^| findstr /I "InstalledDirectory"') do (
        if not defined FOUND if exist "%%B\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" set "FOUND=%%B"
    )
)
if not defined FOUND (
    for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\WOW6432Node\EpicGames\Unreal Engine\5.6" /v InstalledDirectory 2^>nul ^| findstr /I "InstalledDirectory"') do (
        if not defined FOUND if exist "%%B\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" set "FOUND=%%B"
    )
)

endlocal & set "UE_ENGINE_ROOT=%FOUND%"
if defined UE_ENGINE_ROOT exit /b 0
echo [ERROR] 未能自动定位 UE 5.6。请设置环境变量 UE_ENGINE_ROOT 指向引擎根目录。
exit /b 1
