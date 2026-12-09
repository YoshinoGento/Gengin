param([switch]$Workshop,[switch]$Design,[switch]$Playtest,[switch]$HandTools,[switch]$Meadow,[switch]$Exhibit)
$Meadow=$Meadow -or $Exhibit
$Playtest=$Playtest -or $HandTools
$Design=$Design -or $Playtest -or $Meadow
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot/../..").Path
$base = Join-Path $root 'generated/play/farm_tutorial_speed'
$target = Join-Path $root 'generated/play/farm_terrace_trial'
$binary = Join-Path $root 'generated/terrace_trial/bin/CG2_00_01.exe'
if ($Workshop -or $Design) {
    $target=Join-Path $root 'generated/play/farm_terrace_workshop'
    $binary=Join-Path $root 'generated/terrace_workshop/bin/CG2_00_01.exe'
}
if ($Design) {
    $target=Join-Path $root 'generated/play/farm_design_plot'
    if($Playtest){ $target=Join-Path $root 'generated/play/farm_design_playtest' }
    if($HandTools){ $target=Join-Path $root 'generated/play/farm_handtools_playtest' }
    if($Meadow){ $target=Join-Path $root 'generated/play/farm_creative_meadow' }
    if($Exhibit){ $target=Join-Path $root 'generated/play/farm_meadow_exhibit' }
    $binary=Join-Path $root 'generated/design_plot_build/bin/CG2_00_01.exe'
    if($Exhibit){ $binary=Join-Path $root 'generated/meadow_exhibit_build/bin/CG2_00_01.exe' }
}
if (!(Test-Path $binary -PathType Leaf) -or !(Test-Path "$base/Resources/farm/arrival/manifest.json")) {
    throw 'Build the terrace Release and prepare the farm_tutorial_speed baseline first.'
}
New-Item -ItemType Directory -Force "$target/Settings/runtime" | Out-Null
# Never inherit the baseline's runtime flags, farm catalog or saves.
foreach ($item in Get-ChildItem -LiteralPath $base) {
    if ($item.Name -in @('Settings','FarmUI.exe','Play.cmd','Logs')) { continue }
    if ($item.PSIsContainer -and $item.Name -notin @('Resources','Licenses')) { continue }
    if (!$item.PSIsContainer -and $item.Extension -notin @('.dll','.cso','.txt')) { continue }
    Copy-Item -LiteralPath $item.FullName -Destination $target -Recurse -Force
}
Copy-Item -LiteralPath $binary -Destination "$target/FarmTerrace.exe" -Force
if ($Workshop -or $Design) {
    foreach ($shader in 'FarmWorkshopMeadow.VS.hlsl','TitleGrass.VS.hlsl','TitleGrass.hlsli') {
        Copy-Item -LiteralPath "$root/project/Resources/shader/$shader" -Destination "$target/Resources/shader/$shader" -Force
    }
}
if ($Design) {
    Copy-Item -LiteralPath "$root/project/Resources/farm/first_person/design_hud.png" -Destination "$target/Resources/farm/first_person/" -Force
    New-Item -ItemType File -Force "$target/Settings/runtime/design_plot.flag" | Out-Null
}
Get-ChildItem -Path (Split-Path $binary) -File | Where-Object { $_.Extension -in @('.dll','.cso') } | Copy-Item -Destination $target -Force
if($Meadow){
    New-Item -ItemType File -Force "$target/Settings/runtime/creative_meadow.flag" | Out-Null
    if ($Exhibit) {
        New-Item -ItemType File -Force "$target/Settings/runtime/meadow_exhibit.flag" | Out-Null
        Copy-Item -LiteralPath "$root/docs/design/FarmDesignMode/展示の遊び方.txt" -Destination $target -Force
    } else {Copy-Item -LiteralPath "$root/docs/design/FarmDesignMode/草地の造り方.txt" -Destination $target -Force}
}
Copy-Item -LiteralPath "$PSScriptRoot/terrace_play.cmd" -Destination "$target/Play.cmd" -Force
if($Playtest){ Copy-Item -LiteralPath "$root/docs/design/FarmDesignMode/プレイ会の遊び方.txt" -Destination $target -Force }
New-Item -ItemType File -Force "$target/Settings/runtime/first_person.flag" | Out-Null
foreach ($asset in 'scenery.obj','tour_pool.obj','tour_road_0.obj','tour_road_1.obj','pier_path.obj') {
    $rel="Resources/farm/arrival/$asset"
    if ((Get-FileHash "$target/$rel").Hash -ne (Get-FileHash "$base/$rel").Hash) { throw "Asset mismatch: $asset" }
}
if ((Get-FileHash $binary).Hash -ne (Get-FileHash "$target/FarmTerrace.exe").Hash) { throw 'Executable mismatch' }
Write-Output "$target/Play.cmd"
