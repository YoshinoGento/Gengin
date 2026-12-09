param([switch]$QA)
$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$base=Join-Path $root 'generated/play/farm_meadow_exhibit'
$out=Join-Path $root $(if($QA){'generated/landscape_test/play'}else{'generated/play/farm_landscape_design'})
New-Item -ItemType Directory -Force -Path $out | Out-Null
$exe=Join-Path $out 'FarmTerrace.exe'
if(Test-Path -LiteralPath $exe){
    # A running game must not observe new shaders with its old Root Signature.
    $probe=[IO.File]::Open($exe,[IO.FileMode]::Open,[IO.FileAccess]::ReadWrite,[IO.FileShare]::None)
    $probe.Dispose()
}
foreach($name in 'Resources','Licenses'){
    robocopy (Join-Path $base $name) (Join-Path $out $name) /E /R:1 /W:1 /NFL /NDL /NJH /NJS /NP | Out-Null
    if($LASTEXITCODE -ge 8){throw "Cannot copy $name"}
}
Get-ChildItem -LiteralPath $base -File | Where-Object { $_.Extension -in '.dll','.cso' -or $_.Name -eq 'CREDITS.txt' } | Copy-Item -Destination $out
$dst=Join-Path $out 'Resources/farm/design'
New-Item -ItemType Directory -Force -Path $dst | Out-Null
Get-ChildItem (Join-Path $root 'project/Resources/farm/design/*') -File | Copy-Item -Destination $dst
Get-ChildItem (Join-Path $root 'project/Resources/shader/Landscape*') -File | Copy-Item -Destination (Join-Path $out 'Resources/shader')
foreach($shader in 'ScenicWaterSurface.hlsli','FarmScenicPond.PS.hlsl','FarmScenicStream.PS.hlsl'){
    Copy-Item (Join-Path $root "project/Resources/shader/$shader") (Join-Path $out 'Resources/shader')
}
New-Item -ItemType Directory -Force -Path (Join-Path $out 'Settings/runtime') | Out-Null
New-Item -ItemType File -Force -Path (Join-Path $out 'Settings/runtime/landscape_design.flag') | Out-Null
Copy-Item (Join-Path $root 'generated/meadow_exhibit_build/bin/CG2_00_01.exe') (Join-Path $out 'FarmTerrace.exe')
Copy-Item (Join-Path $root 'tools/tests/terrace_play.cmd') (Join-Path $out 'Play.cmd')
Copy-Item (Join-Path $root 'docs/design/FarmDesignMode/自由造園の遊び方.txt') $out
Write-Output (Join-Path $out 'Play.cmd')
