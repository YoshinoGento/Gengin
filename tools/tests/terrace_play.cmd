@echo off
setlocal
cd /d "%~dp0" || exit /b 1
set "SUIRO_WATER_TRIAL="
start "" "FarmTerrace.exe"
