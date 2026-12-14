@echo off
setlocal
pushd "%~dp0..\..\project" || exit /b 1
set "CG2_OPEN_RULE_LAB=1"
if not exist "..\generated\outputs\Development\CG2_00_01.exe" (
  echo Build Development/x64 first.
  pause
  exit /b 1
)
start "" "..\generated\outputs\Development\CG2_00_01.exe"
popd
