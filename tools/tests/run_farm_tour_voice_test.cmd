@echo off
setlocal
cd /d "%~dp0..\.."
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 exit /b 1
if not exist generated\codex_checks\tour_voice mkdir generated\codex_checks\tour_voice
cl /nologo /std:c++20 /utf-8 /EHsc /O2 /W4 /WX /Iproject /Iproject\application /Iproject\engine /Iproject\externals\DirectXTex /Iproject\externals\DirectXTex\DirectXTex tools\tests\farm_tour_voice_test.cpp project\application\farm\system\FarmFieldAudioSystem.cpp project\engine\audio\Audio.cpp project\engine\base\Logger.cpp /Fo:generated\codex_checks\tour_voice\ /Fe:generated\codex_checks\tour_voice\test.exe /link ole32.lib
if errorlevel 1 exit /b 1
cd project
..\generated\codex_checks\tour_voice\test.exe
