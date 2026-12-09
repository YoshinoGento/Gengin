@echo off
setlocal
cd /d "%~dp0..\.."
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul || exit /b 1
if not exist generated\landscape_test mkdir generated\landscape_test
cl /nologo /std:c++20 /utf-8 /EHsc /O2 /W4 /WX /DNOMINMAX /Iproject /Iproject\application /Iproject\engine tools\tests\farm_landscape_test.cpp /Fo:generated\landscape_test\test.obj /Fe:generated\landscape_test\test.exe || exit /b 1
generated\landscape_test\test.exe
