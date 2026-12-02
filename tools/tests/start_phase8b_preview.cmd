@echo off
setlocal
pushd "%~dp0..\..\generated\phase8b\participant-guide-final-Transfer" || exit /b 1
if not exist FarmGuide.exe (popd & exit /b 1)
start "" /wait FarmGuide.exe
popd
