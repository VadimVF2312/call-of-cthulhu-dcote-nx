@echo off
rem Builds the Switch NRO from your copy of the game, in WSL. Drop the game's folder or .iso on this file, or:
rem   build_nro.bat "D:\Games\Call of Cthulhu" [--files]
rem DEVKITPRO, COC_NVK, BUILD_ROOT and JOBS are Linux paths, set in Windows or in ~/.profile in WSL.
rem WSL_DISTRO (wsl.exe takes it without quotes) names the WSL distribution; by default the first one that has bash and git.
setlocal
set "GAME=%~1"
if defined GAME if "%GAME:~-1%"=="\" set "GAME=%GAME:~0,-1%"
set "HERE=%~dp0."
set "WSL_UTF8=1"
where wsl.exe >nul 2>nul || (echo WSL is missing. Install it with: wsl --install & goto :fail)
if not defined WSL_DISTRO for /f "usebackq delims=" %%d in (`wsl.exe -l -q`) do call :try "%%d"
if not defined WSL_DISTRO (echo No WSL distribution with bash and git. Install one with: wsl --install -d Ubuntu & goto :fail)
echo WSL: %WSL_DISTRO%
set "WSLENV=%WSLENV%:HERE/p:GAME/p:DEVKITPRO:COC_NVK:BUILD_ROOT:JOBS"
if defined GAME (
    wsl.exe -d %WSL_DISTRO% -e bash -lc "cd \"$HERE\" && exec bash build_nro.sh \"$GAME\" %~2"
) else (
    wsl.exe -d %WSL_DISTRO% -e bash -lc "cd \"$HERE\" && exec bash build_nro.sh"
)
if errorlevel 1 goto :fail
echo.
if not defined CI pause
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
