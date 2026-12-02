param([Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9_-]{1,24}$')][string]$Participant,
      [ValidateSet('Current','Control','Demo')][string]$Condition='Current',
      [ValidateSet('Transfer','Fair')][string]$Board='Transfer',
      [switch]$PrepareOnly)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/../..").Path
$take="participant-$Participant-$Board"
$run=Join-Path "$root/generated/phase8b" $take
$build="$root/generated/phase8b/replay-build/FarmGuide.exe"
$sheet="$root/docs/testing/tutorial-phase8b/water_demo.png"
if($Condition -ne 'Current' -and !(Test-Path $build -PathType Leaf)){throw 'Build the normal-input guide player first.'}
if($Condition -eq 'Demo' -and !(Test-Path $sheet -PathType Leaf)){throw 'Missing reviewed sheet'}
& "$PSScriptRoot/prepare_phase8b.ps1" -Board $Board -Take $take
$exe="$run/FarmPhase8.exe"
if($Condition -ne 'Current'){$exe="$run/FarmGuide.exe";Copy-Item $build $exe}
if($Condition -eq 'Demo'){
    $dir=New-Item -ItemType Directory "$run/Resources/ui/experiments" -Force
    Copy-Item $sheet "$dir/water_demo.png"
}
[pscustomobject]@{participant=$Participant;board=$Board;condition=$Condition;sha256=(Get-FileHash $exe).Hash} |
    ConvertTo-Json | Set-Content "$run/proctor.json"
if(!$PrepareOnly){Start-Process -FilePath $exe -WorkingDirectory $run -Wait}
