@echo off
setlocal
if not exist "%~dp0generated\outputs\Debug\CG2_00_01.exe" (
    echo Build CG2_00_01 in Debug x64 first.
    pause
    exit /b 1
)
set "CG2_OPEN_RULE_LAB="
start "" /d "%~dp0project" "%~dp0generated\outputs\Debug\CG2_00_01.exe"
exit /b %errorlevel%
