@echo off
rem Builds the Switch NRO from your copy of the game, in WSL. Drop the game's folder or .iso on this file, or:
rem   build_nro.bat "D:\Games\Call of Cthulhu" [--files] [--release TAG]
rem   build_nro.bat --files --release v0.1.0     (when default.xbe is already in assets/)
rem --release creates or updates the GitHub release after a successful build (needs gh on Windows).
rem DEVKITPRO, COC_NVK, BUILD_ROOT and JOBS are Linux paths, set in Windows or in ~/.profile in WSL.
rem WSL_DISTRO (wsl.exe takes it without quotes) names the WSL distribution; by default the first one that has bash and git.
setlocal EnableExtensions

set "GAME="
set "BUILD_ARGS="
set "RELEASE_TAG="
if "%~1"=="" goto :parse_args
set "FIRST=%~1"
if "%FIRST:~0,2%"=="--" goto :parse_args
set "GAME=%FIRST%"
if "%GAME:~-1%"=="\" set "GAME=%GAME:~0,-1%"
shift

:parse_args
if "%~1"=="" goto :parsed_args
if /i "%~1"=="--release" (
    if "%~2"=="" (
        echo error: --release needs a tag
        goto :fail
    )
    set "RELEASE_TAG=%~2"
    shift
    shift
    goto :parse_args
)
if /i "%~1"=="-h" goto :usage
if /i "%~1"=="--help" goto :usage
set "BUILD_ARGS=%BUILD_ARGS% %~1"
shift
goto :parse_args

:parsed_args
set "HERE=%~dp0."
set "WSL_UTF8=1"
where wsl.exe >nul 2>nul || (echo WSL is missing. Install it with: wsl --install & goto :fail)
if not defined WSL_DISTRO for /f "usebackq delims=" %%d in (`wsl.exe -l -q`) do call :try "%%d"
if not defined WSL_DISTRO (echo No WSL distribution with bash and git. Install one with: wsl --install -d Ubuntu & goto :fail)
echo WSL: %WSL_DISTRO%
set "WSLENV=%WSLENV%:HERE/p:GAME/p:DEVKITPRO:COC_NVK:BUILD_ROOT:JOBS"
if defined GAME (
    wsl.exe -d %WSL_DISTRO% -e bash -lc "cd \"$HERE\" && exec bash build_nro.sh \"$GAME\"%BUILD_ARGS%"
) else (
    wsl.exe -d %WSL_DISTRO% -e bash -lc "cd \"$HERE\" && exec bash build_nro.sh%BUILD_ARGS%"
)
if errorlevel 1 goto :fail
if defined RELEASE_TAG (
    echo.
    powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\release_nro.ps1" -Tag "%RELEASE_TAG%"
    if errorlevel 1 goto :fail
)
echo.
if not defined CI pause
exit /b 0

:usage
echo Usage: build_nro.bat ["game folder or .iso"] [--files] [--release TAG]
echo Examples:
echo   build_nro.bat "D:\Games\Call of Cthulhu"
echo   build_nro.bat "D:\Games\Call of Cthulhu" --files --release v0.1.0
exit /b 0

:try
if defined WSL_DISTRO exit /b 0
wsl.exe -d %~1 -e bash -c "command -v git" >nul 2>nul && set "WSL_DISTRO=%~1"
exit /b 0

:fail
echo.
echo   BUILD FAILED. Read the last message above.
if not defined CI pause
exit /b 1
