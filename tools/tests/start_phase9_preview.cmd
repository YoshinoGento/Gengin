@echo off
setlocal
pushd "%~dp0..\..\generated\phase8b\phase9-play" || exit /b 1
if not exist FarmPhase9.exe (popd & exit /b 1)
start "" /wait FarmPhase9.exe
popd
