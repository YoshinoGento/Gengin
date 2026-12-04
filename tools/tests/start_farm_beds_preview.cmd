@echo off
setlocal
cd /d "%~dp0..\.." || exit /b 1
set "play=generated\phase8b\bed-row-play"
if not exist "generated\outputs\Release\CG2_00_01.exe" exit /b 1
if not exist "%play%\Settings\farm\saves" (
    pwsh -NoProfile -File tools\tests\prepare_phase8b.ps1 -Board Beds -Take bed-row-play || exit /b 1
)
pwsh -NoProfile -File tools\tests\stage_player_lettering.ps1 -Take bed-row-play || exit /b 1
for %%F in (bed_single bed_end bed_row) do copy /y "project\Resources\farm\%%F.obj" "%play%\Resources\farm\%%F.obj" >nul || exit /b 1
copy /y "project\Resources\ui\farm_hud_icons.png" "%play%\Resources\ui\" >nul || exit /b 1
copy /y "project\Resources\shader\Sprite2D.VS.hlsl" "%play%\Resources\shader\" >nul || exit /b 1
copy /y "generated\outputs\Release\CG2_00_01.exe" "%play%\FarmBeds.exe" >nul || exit /b 1
pushd "%play%" || exit /b 1
start "" /wait FarmBeds.exe
popd
