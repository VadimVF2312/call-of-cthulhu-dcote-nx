@echo off
setlocal
rem Packages the current Switch NRO and publishes a GitHub release.
rem Usage:
rem   tools\release_nro.bat <tag> [notes-file]
rem Examples:
rem   tools\release_nro.bat v0.1.0
rem   tools\release_nro.bat v0.1.0 notes.md
rem
rem Requires: GitHub CLI (gh) authenticated, and a built NRO at
rem switch_sd\switch\callofcthulhu\callofcthulhu.nro (build with build_nro.bat).

cd /d "%~dp0\.."
if "%~1"=="" (
  echo Usage: tools\release_nro.bat ^<tag^> [notes-file]
  echo Example: tools\release_nro.bat v0.1.0
  exit /b 1
)

set "TAG=%~1"
set "NOTES_FILE=%~2"

set "PSARGS=-NoProfile -ExecutionPolicy Bypass -File tools\release_nro.ps1 -Tag %TAG%"
if not "%NOTES_FILE%"=="" set "PSARGS=%PSARGS% -NotesFile \"%NOTES_FILE%\""

powershell %PSARGS%
exit /b %errorlevel%
