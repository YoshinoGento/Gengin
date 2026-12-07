@echo off
setlocal
cd /d "%~dp0..\.."
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 exit /b 1
set "out=generated\codex_checks\farm_review_boundaries"
if not exist "%out%" mkdir "%out%"
cl /nologo /std:c++20 /utf-8 /EHsc /W4 /WX /Iproject\application /Iproject\engine tools\tests\farm_review_boundaries_test.cpp /Fo:%out%\ /Fe:%out%\test.exe
if errorlevel 1 exit /b 1
"%out%\test.exe"
exit /b %errorlevel%
