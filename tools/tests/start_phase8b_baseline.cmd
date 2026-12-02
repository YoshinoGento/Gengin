@echo off
setlocal
echo 1. Field
echo 2. Fair
choice /c 12 /n /m "Test board: "
if errorlevel 2 (set "board=novice-fair-A") else (set "board=novice-transfer-A")
pushd "%~dp0..\..\generated\phase8b\%board%" || exit /b 1
if not exist FarmPhase8.exe (popd & exit /b 1)
start "" /wait FarmPhase8.exe
popd
