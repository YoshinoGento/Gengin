@echo off
setlocal
cd /d "%~dp0..\.."
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul || exit /b 1
if not exist generated\landscape_test mkdir generated\landscape_test
cl /nologo /std:c++20 /utf-8 /EHsc /O2 /W4 /WX /DNOMINMAX tools\tests\scenic_water_image_test.cpp /Fo:generated\landscape_test\water_image.obj /Fe:generated\landscape_test\water_image.exe /link d3d11.lib d3dcompiler.lib || exit /b 1
set "current=%~1"
if not defined current set "current=generated\play\farm_landscape_design\Resources\shader"
generated\landscape_test\water_image.exe generated\play\farm_meadow_exhibit\Resources\shader "%current%"
