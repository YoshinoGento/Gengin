param(
    [Parameter(Mandatory)][ValidatePattern('^P[0-9]{2,3}$')][string]$Participant,
    [Parameter(Mandatory)][ValidateSet('A','B')][string]$Condition
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/../..").Path
$take="firstday-observe-$Participant"
$run=Join-Path "$root/generated/phase8b" $take
$release=Get-Item -LiteralPath "$root/generated/outputs/Release/CG2_00_01.exe"
# One fresh farm per person, not per condition: a second run is not a first look.
& "$PSScriptRoot/prepare_phase8b.ps1" -Take $take -Board Fresh
& "$PSScriptRoot/stage_player_lettering.ps1" -Take $take
Copy-Item -LiteralPath "$root/project/Resources/ui/farm_hud_icons.png" -Destination "$run/Resources/ui/"
Copy-Item -LiteralPath "$root/project/Resources/shader/Sprite2D.VS.hlsl" -Destination "$run/Resources/shader/"
$exe=Join-Path $run 'FarmPhase8.exe'
Copy-Item -LiteralPath $release.FullName -Destination $exe
if ($Condition -eq 'B') {
    $null=New-Item -ItemType Directory "$run/Settings/runtime" -Force
    $null=New-Item -ItemType File "$run/Settings/runtime/first_crop_trial.flag"
}
$hash=(Get-FileHash -LiteralPath $exe).Hash
if ($hash -ne (Get-FileHash -LiteralPath $release.FullName).Hash -or
    @(Get-ChildItem -Force -LiteralPath "$run/Settings/farm/saves").Count -ne 0 -or
    (Test-Path -LiteralPath "$run/Settings/runtime/first_crop_trial.flag") -ne ($Condition -eq 'B')) {
    throw 'Unexpected build, initial save or trial flag. Do not use this session.'
}
[pscustomobject]@{participant=$Participant;condition=$Condition;releaseSHA256=$hash} |
    ConvertTo-Json | Set-Content -Encoding utf8 -LiteralPath "$run/session.json"
Copy-Item -LiteralPath "$root/docs/testing/first-day-crop/observation.md" -Destination "$run/observation.md"
@('@echo off','pushd "%~dp0" || exit /b 1','start "" /wait ".\FarmPhase8.exe"','popd') |
    Set-Content -LiteralPath "$run/Start.cmd" -Encoding ascii
Write-Output "Prepared (not played): $run/Start.cmd"
