@echo off
setlocal
cd /d "%~dp0..\.."
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 exit /b 1
if not exist generated\codex_checks\tour mkdir generated\codex_checks\tour
cl /nologo /std:c++20 /utf-8 /EHsc /W4 /WX /D NOMINMAX /Iproject\application /Iproject\engine tools\tests\farm_tour_test.cpp project\engine\3d\Camera.cpp project\engine\math\Matrix.cpp /Fo:generated\codex_checks\tour\ /Fe:generated\codex_checks\tour\farm_tour_test.exe
if errorlevel 1 exit /b 1
generated\codex_checks\tour\farm_tour_test.exe
