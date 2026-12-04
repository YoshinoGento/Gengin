@echo off
setlocal
where cl.exe >nul 2>nul
if errorlevel 1 call :setup
if errorlevel 1 exit /b 1
set "root=%~dp0..\.."
set "app=%root%\project\application"
set "engine=%root%\project\engine"
set "sys=%app%\farm\system"
set "out=%TEMP%\CG2_farm_bed_meter_test"
if not exist "%out%\" mkdir "%out%"
pushd "%out%" || exit /b 1
cl /nologo /std:c++20 /utf-8 /EHsc /O2 /DNDEBUG /W4 /WX /DNOMINMAX /I"%app%" /I"%engine%" ^
    "%~dp0farm_bed_meter_test.cpp" "%app%\farm\core\FarmGrid.cpp" "%sys%\FarmGrowthSystem.cpp" ^
    "%sys%\FarmCanalLessonSystem.cpp" "%sys%\FarmToolSystem.cpp" "%sys%\FarmIrrigationSystem.cpp" "%sys%\FarmIrrigationPreviewSystem.cpp" ^
    "%sys%\FarmToolActionSystem.cpp" "%sys%\FarmToolBehavior.cpp" "%sys%\FarmCropQualitySystem.cpp" ^
    "%sys%\FarmEconomySystem.cpp" "%engine%\command\CommandHistory.cpp" /Fe:farm_bed_meter_test.exe
if not errorlevel 1 farm_bed_meter_test.exe
set "result=%errorlevel%"
popd
exit /b %result%

:setup
set "locator=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%I in (`"%locator%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "vs=%%I"
if not defined vs exit /b 1
call "%vs%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
exit /b %errorlevel%
