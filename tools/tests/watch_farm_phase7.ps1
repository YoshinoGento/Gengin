param([Parameter(Mandatory)][ValidatePattern('^p7-[a-zA-Z0-9-]+$')][string]$Take)
$ErrorActionPreference='Stop'
$driver=(Resolve-Path "$PSScriptRoot/../../generated/tutorial_meter_phase1").Path
$dir=Join-Path $driver "$Take/frames"
Add-Type -AssemblyName System.Drawing
function Read-Crop([string]$path){
    $img=[Drawing.Bitmap]::new($path)
    try{for($y=36;$y -le 62;$y+=2){for($x=341;$x -le 365;$x+=2){$img.GetPixel($x,$y).ToArgb()}}}finally{$img.Dispose()}
}
$reference=@(Read-Crop "$dir/season-ten.png")
for($i=1;$i -le 70;$i++){
    if(!(Get-Process Phase1Release -ErrorAction SilentlyContinue | Where-Object Path -eq "$driver\$Take\run\Phase1Release.exe")){break}
    $id="watch-$i"
    & "$driver/debug-step.ps1" -Take $Take -Steps @("shot $id")
    Start-Sleep -Seconds 3
    $file="$dir/$id.png"
    if(!(Test-Path $file)){break}
    $pixels=@(Read-Crop $file)
    $equal=0
    for($j=0;$j -lt $pixels.Count;$j++){if($pixels[$j] -eq $reference[$j]){$equal++}}
    # Only resume the normal game clock when the visible, detailed field HUD has the play icon.
    if($equal -ge .98*$reference.Count){& "$driver/debug-step.ps1" -Take $Take -Steps @('click 539 49')}
    Start-Sleep -Seconds 8
}
