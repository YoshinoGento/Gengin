@echo off
setlocal
cd /d "%~dp0..\.." || exit /b 1
if not exist "generated\outputs\Release\CG2_00_01.exe" exit /b 1
set "take=first-crop-player"
set "run=generated\phase8b\%take%"
if not exist "%run%\Settings\farm\saves" (
    pwsh -NoProfile -File tools\tests\prepare_phase8b.ps1 -Board Fresh -Take "%take%" || exit /b 1
)
pwsh -NoProfile -File tools\tests\stage_player_lettering.ps1 -Take "%take%" || exit /b 1
if not exist "%run%\Settings\runtime" mkdir "%run%\Settings\runtime" || exit /b 1
type nul > "%run%\Settings\runtime\first_crop_trial.flag"
copy /y "project\Resources\ui\farm_hud_icons.png" "%run%\Resources\ui\" >nul || exit /b 1
copy /y "project\Resources\shader\Sprite2D.VS.hlsl" "%run%\Resources\shader\" >nul || exit /b 1
copy /y "generated\outputs\Release\CG2_00_01.exe" "%run%\FirstCrop.exe" >nul || exit /b 1
pushd "%run%" || exit /b 1
start "" /wait FirstCrop.exe
popd
