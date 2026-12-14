@echo off
setlocal
set "VSLANG=1033"
set "VSROOT="
for /f "usebackq delims=" %%D in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%D"
if not defined VSROOT (
  echo MSVC x64 build tools not found.
  exit /b 2
)
call "%VSROOT%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 exit /b 2
set "CL="
set "_CL_="
cl /nologo /c /std:c++20 /utf-8 /Od /W4 /we4715 /we4716 /constexpr:steps2000000 /I "." /Fo"preview.obj" "%~dp0preview.cpp"
exit /b %errorlevel%
