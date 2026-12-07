@echo off
setlocal
cd /d "%~dp0..\.."
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 exit /b 1
set "out=generated\codex_checks\window_input_pump"
if not exist "%out%" mkdir "%out%"
cl /nologo /std:c++20 /utf-8 /EHsc /D NOMINMAX /D UNICODE /D _UNICODE /Iproject\engine tools\tests\window_input_pump_test.cpp project\engine\base\WinApp.cpp /Fo:%out%\ /Fe:%out%\pump.exe /link user32.lib ole32.lib
if errorlevel 1 exit /b 1
"%out%\pump.exe"
