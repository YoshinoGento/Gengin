param([Parameter(Mandatory)][string]$RunDirectory,
      [Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Sample,
      [ValidateRange(3,30)][int]$Seconds=8)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/../../generated/tutorial_meter_phase1").Path
$run=(Resolve-Path $RunDirectory).Path
if(!(Split-Path $run -Leaf).Equals('run') -or !$run.StartsWith($root+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Expected an isolated run'}
$target=Get-Process -Name Phase1Release | Where-Object Path -eq (Join-Path $run 'Phase1Release.exe')
if(@($target).Count -ne 1){throw 'Expected one matching Release game'}
$take=Split-Path $run
$csv=Join-Path $take "$Sample-present.csv"
if(Test-Path $csv){throw 'Sample already exists'}
$bind=Get-Content "$take/build.json" -Raw | ConvertFrom-Json
if($bind.configuration -ne 'Release' -or $bind.sha256 -ne (Get-FileHash "$PSScriptRoot/../../generated/outputs/Release/CG2_00_01.exe").Hash){throw 'Not the production build'}
$pm=Join-Path $env:ProgramFiles 'NVIDIA Corporation/FrameViewSDK/bin/PresentMon_x64.exe'
$target.Refresh()
$working=$target.WorkingSet64
$private=$target.PrivateMemorySize64
# This is a per-process resident memory sample, not texture size or heap capacity.
$gpu=Get-CimInstance -ClassName Win32_PerfFormattedData_GPUPerformanceCounters_GPUProcessMemory -ErrorAction SilentlyContinue |
    Where-Object Name -like "pid_$($target.Id)_*"
$stats=[ordered]@{pid=$target.Id;sha256=$bind.sha256;utc=[datetime]::UtcNow.ToString('o');workingBytes=$working;privateBytes=$private;gpuMemory=@($gpu|Select-Object Name,DedicatedUsage,SharedUsage)}
$stats | ConvertTo-Json -Depth 4 | Out-File "$take/$Sample-memory.json" -NoClobber
$argsList=@('--process_id',$target.Id,'--output_file',('"{0}"' -f $csv),'--timed',$Seconds,'--terminate_after_timed','--no_console_stats','--session_name',"FarmP7-$($target.Id)-$Sample",'--no_track_input')
$collector=Start-Process $pm -ArgumentList $argsList -WindowStyle Hidden -PassThru -RedirectStandardError "$take/$Sample-etw.err" -RedirectStandardOutput "$take/$Sample-etw.log"
try{
    if(!$collector.WaitForExit(1000*($Seconds+20))){$collector.Kill();$collector.WaitForExit();throw 'ETW timeout'}
    if($collector.ExitCode -ne 0 -or !(Test-Path $csv)){throw "No ETW sample: $($collector.ExitCode); see collector log"}
}finally{$collector.Dispose()}
