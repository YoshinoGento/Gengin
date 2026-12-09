@echo off
setlocal
cd /d "%~dp0..\.."
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul || exit /b 1
set "obj=generated\terrace_trial\test"
if not exist "%obj%" mkdir "%obj%"
cl /nologo /std:c++20 /O2 /utf-8 /EHsc /W4 /WX /DNOMINMAX /DFARM_TERRACE_TRIAL /Iproject /Iproject\application /Iproject\engine tools\tests\farm_terrace_trial_test.cpp project\application\farm\core\FarmGrid.cpp project\application\farm\system\FarmVisualSystem.cpp project\application\farm\system\FarmIrrigationSystem.cpp /Fo:%obj%\ /Fe:%obj%\terrace_test.exe || exit /b 1
"%obj%\terrace_test.exe"
