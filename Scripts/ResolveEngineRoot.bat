@echo off
rem Resolve UE_ENGINE_ROOT for this machine without hardcoding a single drive.
rem
rem Device isolation (Device A / Device B): machine-specific paths live in the
rem gitignored file Config\device.local.json (template: Config\device.local.json.example).
rem Precedence:
rem   1. "UE_ENGINE_ROOT" from Config\device.local.json  (per-device authority)
rem   2. UE_ENGINE_ROOT environment variable            (legacy override)
rem   3. common install paths + registry
rem Every candidate is accepted only when its engine version matches the project's
rem EngineAssociation (read from TheCovertWeb.uproject), so a stale path meant for
rem another project or device can never hijack the build.

setlocal EnableExtensions

set "PROJ_ROOT=%~dp0.."
for %%I in ("%PROJ_ROOT%") do set "PROJ_ROOT=%%~fI"
set "UPROJECT=%PROJ_ROOT%\TheCovertWeb.uproject"
set "DEVICE_CONFIG=%PROJ_ROOT%\Config\device.local.json"

set "WANT_VER="
set "DEVICE_ID="
set "CFG_ROOT="
call :read_json_string "%UPROJECT%" "EngineAssociation" WANT_VER
call :read_json_string "%DEVICE_CONFIG%" "DeviceId" DEVICE_ID
call :read_json_string "%DEVICE_CONFIG%" "UE_ENGINE_ROOT" CFG_ROOT

set "REQUESTED_ROOT=%UE_ENGINE_ROOT%"
set "UE_ENGINE_ROOT="
set "FOUND="

if defined DEVICE_ID echo [ResolveEngineRoot] Device profile: %DEVICE_ID%
if not exist "%DEVICE_CONFIG%" echo [ResolveEngineRoot] No Config\device.local.json found; using env/probe fallback.

rem ---- 1) device config ----
if defined CFG_ROOT (
    call :check_candidate "%CFG_ROOT%"
    if defined CANDIDATE_OK (
        set "FOUND=%CFG_ROOT%"
    ) else (
        echo [ResolveEngineRoot] Ignoring device config UE_ENGINE_ROOT=%CFG_ROOT%: version or path does not match the project.
    )
)

rem ---- 2) environment variable ----
if not defined FOUND if defined REQUESTED_ROOT (
    call :check_candidate "%REQUESTED_ROOT%"
    if defined CANDIDATE_OK (
        set "FOUND=%REQUESTED_ROOT%"
    ) else (
        echo [ResolveEngineRoot] Ignoring env UE_ENGINE_ROOT=%REQUESTED_ROOT%: version or path does not match the project.
    )
)

rem ---- 3) common install paths ----
if not defined FOUND (
    for %%R in (
        "D:\UnrealEngine\UE_5.9"
        "F:\UnrealEngine\UE_5.9"
        "E:\UnrealEngine\UE_5.9"
        "E:\UE_5.9"
        "C:\UnrealEngine\UE_5.9"
        "D:\Program Files\Epic Games\UE_5.9"
        "C:\Program Files\Epic Games\UE_5.9"
    ) do (
        if not defined FOUND (
            call :check_candidate "%%~R"
            if defined CANDIDATE_OK set "FOUND=%%~R"
        )
    )
)

rem ---- 4) registry ----
if not defined FOUND (
    for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.9" /v InstalledDirectory 2^>nul ^| findstr /I "InstalledDirectory"') do (
        if not defined FOUND (
            call :check_candidate "%%B"
            if defined CANDIDATE_OK set "FOUND=%%B"
        )
    )
)
if not defined FOUND (
    for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\WOW6432Node\EpicGames\Unreal Engine\5.9" /v InstalledDirectory 2^>nul ^| findstr /I "InstalledDirectory"') do (
        if not defined FOUND (
            call :check_candidate "%%B"
            if defined CANDIDATE_OK set "FOUND=%%B"
        )
    )
)

if not defined FOUND goto :fail
echo [ResolveEngineRoot] Using UE %WANT_VER% at %FOUND%
endlocal & set "UE_ENGINE_ROOT=%FOUND%"
exit /b 0

:fail
echo [ERROR] Could not locate UE %WANT_VER%. Set UE_ENGINE_ROOT in Config\device.local.json to the matching engine root.
endlocal & set "UE_ENGINE_ROOT="
exit /b 1

:read_json_string
rem %~1 = json file, %~2 = key name, %~3 = output variable name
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

:check_candidate
rem %~1 = candidate engine root. Sets CANDIDATE_OK=1 when usable and version matches WANT_VER.
set "CANDIDATE_OK="
if not exist "%~1\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" goto :eof
if not exist "%~1\Engine\Binaries\Win64\UnrealEditor.exe" goto :eof
if not defined WANT_VER (
    set "CANDIDATE_OK=1"
    goto :eof
)
if not exist "%~1\Engine\Build\Build.version" goto :eof
set "CV_MAJOR="
set "CV_MINOR="
call :read_json_string "%~1\Engine\Build\Build.version" "MajorVersion" CV_MAJOR
call :read_json_string "%~1\Engine\Build\Build.version" "MinorVersion" CV_MINOR
if "%CV_MAJOR%.%CV_MINOR%"=="%WANT_VER%" set "CANDIDATE_OK=1"
goto :eof
