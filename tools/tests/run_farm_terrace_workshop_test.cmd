@echo off
setlocal
cd /d "%~dp0..\.."
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul || exit /b 1
set "o=generated\terrace_workshop\test"
set "s=project\application\farm\system"
if not exist "%o%" mkdir "%o%"
cl /nologo /std:c++20 /utf-8 /EHsc /O2 /DNDEBUG /W4 /WX /DNOMINMAX /DFARM_TERRACE_TRIAL /DFARM_TERRACE_WORKSHOP /Iproject /Iproject\application /Iproject\engine tools\tests\farm_terrace_workshop_test.cpp project\application\farm\core\FarmGrid.cpp %s%\FarmToolActionSystem.cpp %s%\FarmToolBehavior.cpp %s%\FarmVisualSystem.cpp %s%\FarmIrrigationSystem.cpp %s%\FarmDocumentSystem.cpp %s%\FarmDateSystem.cpp %s%\FarmProgressionSystem.cpp %s%\FarmEconomySystem.cpp %s%\FarmCropSelectionSystem.cpp %s%\FarmCropQualitySystem.cpp project\engine\command\CommandHistory.cpp project\engine\io\JsonFile.cpp project\engine\base\Logger.cpp /Fo:%o%\ /Fe:%o%\workshop_test.exe || exit /b 1
"%o%\workshop_test.exe"
