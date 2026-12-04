param([Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Take,
      [Parameter(Mandatory)][string]$Route,[int]$Seconds=42,[string]$Sheet,[string]$Replay,
      [ValidateSet('Capture','Transfer','Fair','Beds','Fresh')][string]$Board='Capture',[switch]$FirstCrop,[string]$RuntimeAtlas,[string]$HudAtlas,
      [string]$SpriteVertexShader,[switch]$CurrentLettering)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/../..").Path
$run=Join-Path "$root/generated/phase8b" $Take
if((Test-Path $run) -or $Seconds -lt 6 -or $Seconds -gt 135){throw 'Choose a fresh run and a bounded recording.'}
$rows=Get-Content -Encoding utf8 -LiteralPath $Route
if(!$rows -or ($rows | Where-Object {$_ -notmatch '^\d+ \d+ \d+ [0-7]$'})){throw 'Invalid replay commands'}
& "$PSScriptRoot/prepare_phase8b.ps1" -Board $Board -Take $Take
$run=(Resolve-Path -LiteralPath $run).Path
if($FirstCrop){
    $null=New-Item -ItemType Directory "$run/Settings/runtime" -Force
    $null=New-Item -ItemType File "$run/Settings/runtime/first_crop_trial.flag"
}
if(!$Replay){$Replay="$root/generated/phase8b/replay-build/FarmReplay.exe"}
Copy-Item -LiteralPath $Replay -Destination "$run/FarmReplay.exe"
if($CurrentLettering){& "$PSScriptRoot/stage_player_lettering.ps1" -Take $Take}
if($RuntimeAtlas){Copy-Item -LiteralPath $RuntimeAtlas -Destination "$run/Resources/ui/farm_runtime_menu.png"}
if($HudAtlas){Copy-Item -LiteralPath $HudAtlas -Destination "$run/Resources/ui/farm_hud_icons.png"}
if($SpriteVertexShader){Copy-Item -LiteralPath $SpriteVertexShader -Destination "$run/Resources/shader/Sprite2D.VS.hlsl"}
$rows | Set-Content -Encoding ascii "$run/qa-route.txt"
if($Sheet){
    $dst=New-Item -ItemType Directory "$run/Resources/ui/experiments" -Force
    Copy-Item -LiteralPath $Sheet -Destination "$dst/water_demo.png"
}
$ff=(Get-Command ffmpeg -CommandType Application).Source
$game=[Diagnostics.ProcessStartInfo]::new("$run/FarmReplay.exe")
$game.WorkingDirectory=$run
$game.UseShellExecute=$false
$game.CreateNoWindow=$true
$p=[Diagnostics.Process]::Start($game)
try{
    for($i=0;$i -lt 200;$i++){
        $p.Refresh()
        if($p.HasExited){throw "Replay exited: $($p.ExitCode)"}
        if($p.MainWindowHandle -ne [IntPtr]::Zero){break}
        Start-Sleep -Milliseconds 100
    }
    $h=$p.MainWindowHandle
    if($h -eq [IntPtr]::Zero -or $p.Path -ne "$run\FarmReplay.exe"){throw 'Cannot bind game window'}
    $capture=[Diagnostics.ProcessStartInfo]::new($ff)
    $capture.WorkingDirectory=$run
    $capture.UseShellExecute=$false
    $capture.CreateNoWindow=$true
    $capture.RedirectStandardError=$true
    Start-Sleep -Milliseconds 1500
    foreach($arg in @('-nostdin','-loglevel','error','-n','-f','lavfi','-i',
      "gfxcapture=hwnd=${h}:max_framerate=24:capture_cursor=0:capture_border=0:resize_mode=scale_aspect,hwdownload,format=bgra",'-t',"$Seconds",
      '-vf','fps=24,format=yuv420p','-c:v','libx264','-preset','veryfast','-crf','17','raw.mp4')){
        $capture.ArgumentList.Add($arg)
    }
    $writer=[Diagnostics.Process]::Start($capture)
    try{
        if(!$writer.WaitForExit(($Seconds+18)*1000)){ $writer.Kill();$writer.WaitForExit();throw 'Recording timeout' }
        if($writer.ExitCode -ne 0){throw ("Encoder failed: "+$writer.StandardError.ReadToEnd())}
        $p.Refresh()
        if($p.HasExited){throw "Game exited during recording: $($p.ExitCode)"}
        $duration=& ffprobe -v error -select_streams v:0 -show_entries stream=duration -of csv=p=0 "$run/raw.mp4"
        if(([double]::Parse($duration,[cultureinfo]::InvariantCulture)) -lt $Seconds-.1){throw "Short capture: $duration"}
        [pscustomobject]@{Hash=(Get-FileHash $game.FileName).Hash;Seconds=$Seconds;ProcessPrivateBytes=$p.PrivateMemorySize64;WorkingSet=$p.WorkingSet64;Window=[int64]$h} |
            ConvertTo-Json | Set-Content "$run/capture.json"
    }finally{$writer.Dispose()}
}finally{
    if(!$p.HasExited){[void]$p.CloseMainWindow();if(!$p.WaitForExit(8000)){ $p.Kill();$p.WaitForExit() }}
    $p.Dispose()
}
