@echo off
setlocal
cd /d "%~dp0..\.."
set "savedPath=%PATH%"
set "Path="
set "PATH=%savedPath%"
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul || exit /b 1
set "CL=/DFARM_TERRACE_TRIAL"
set "out=%CD%\generated\terrace_trial"
if /i "%~1"=="workshop" (
    set "CL=/DFARM_TERRACE_TRIAL /DFARM_TERRACE_WORKSHOP"
    set "out=%CD%\generated\terrace_workshop"
)
if /i "%~1"=="design" (
    set "CL=/DFARM_TERRACE_TRIAL /DFARM_TERRACE_WORKSHOP"
    set "out=%CD%\generated\design_plot_build"
)
if /i "%~1"=="exhibit" goto exhibit
if not exist "%out%" mkdir "%out%"
msbuild project\CG2_00_01.vcxproj /nologo /v:minimal /m:1 /p:Configuration=Release /p:Platform=x64 /p:CL_MPCount=6 "/p:SolutionDir=%CD%\project/" "/p:IntDir=%out%\obj/" "/p:OutDir=%out%\bin/" "/flp:logfile=%out%\build.log;verbosity=normal"
exit /b %errorlevel%

:exhibit
set "out=%CD%\generated\meadow_exhibit_build"
if not exist "%out%" mkdir "%out%"
set "CL="
msbuild project\externals\DirectXTex\DirectXTex_Desktop_2022_Win10.vcxproj /nologo /v:minimal /m:1 /p:Configuration=Release /p:Platform=x64 /p:CL_MPCount=6 "/p:SolutionDir=%CD%\project/" "/p:IntDir=%out%\texture-obj/" "/p:OutDir=%out%\bin/" || exit /b 1
set "CL=/DFARM_TERRACE_TRIAL /DFARM_TERRACE_WORKSHOP"
msbuild project\CG2_00_01.vcxproj /nologo /v:minimal /m:1 /p:BuildProjectReferences=false /p:Configuration=Release /p:Platform=x64 /p:CL_MPCount=6 "/p:SolutionDir=%CD%\project/" "/p:IntDir=%out%\game-obj/" "/p:OutDir=%out%\bin/" "/flp:logfile=%out%\build.log;verbosity=normal"
