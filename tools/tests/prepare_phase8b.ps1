param(
    [ValidateSet('Capture','Transfer','Fair','Beds','Fresh')][string]$Board='Capture',
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Take
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/../..").Path
$source="$root/generated/tutorial_meter_phase1/p7-end-final/run"
$run="$root/generated/phase8b/$Take"
$exe="$source/Phase1Release.exe"
$candidate='5D506DC06D67B985162C4A4E999720DA0AE0EEEE72F371145117E82395D570AD'
if ((Get-FileHash $exe).Hash -ne $candidate) {throw 'Phase 7 candidate fingerprint mismatch'}
if (Test-Path -LiteralPath $run) {throw 'Use a new take. Existing farms are never overwritten.'}
$null=New-Item -ItemType Directory "$run/Settings/farm/saves"
Copy-Item "$source/Resources" $run -Recurse
Copy-Item "$source/Settings/farm_layouts" "$run/Settings" -Recurse
Get-ChildItem $source -File | Where-Object Extension -in '.dll','.cso' | Copy-Item -Destination $run
Copy-Item $exe "$run/FarmPhase8.exe"
function Experience($name){Get-Content -Raw -Encoding utf8 "$run/Resources/farm/experience/$name.json" | ConvertFrom-Json}
function Clone($value){$value | ConvertTo-Json -Depth 50 | ConvertFrom-Json}
foreach($name in 'bed_single','bed_end','bed_row'){
    Copy-Item -LiteralPath "$root/project/Resources/farm/$name.obj" -Destination "$run/Resources/farm"
}
if($Board -eq 'Fresh'){
    Write-Output "Fresh game, no farm document: $run"
    return
}
if($Board -eq 'Fair'){
    $farm=Experience 'campaign_start'
    $farm.date.day=9
    $farm.date.elapsedSecondsInDay=0
    $farm.pestSpread.lastProcessedDay=9
    $stock=(Experience 'trade').economy.harvestRecords[0]
    $records=@(foreach($id in 1,2){
        $one=Clone $stock
        $one.id=$id
        $one.saleProtected=$false
        $one.harvestedDay=9
        $one.quality.sizeMultiplier=1.0+0.2*$id
        $one
    })
    $farm.economy.harvestRecords=$records
    $farm.economy.nextHarvestRecordId=3
    $farm.economy.cropCounts=@(0,2,0,0)
    $farm.economy.cropValues=@(0,($records[0].quality.salePrice+$records[1].quality.salePrice),0,0)
}else{
    $farm=Experience 'water'
    $soil=$farm.tiles[0]
    $crop=$farm.tiles[6]
    $spring=$farm.tiles[2]
    $ditch=$farm.tiles[7]
    # The film and the transfer task deliberately do not share the same layout.
    $sourceIndex=if($Board -eq 'Capture'){2}else{0}
    $cropIndices=if($Board -eq 'Capture'){@(11)}else{@(11,8)}
    $dryDitches=if($Board -eq 'Capture'){@(12)}else{@()}
    $farm.tiles=@(foreach($i in 0..19){
        $base=if($i -eq $sourceIndex){$spring}elseif($i -in $cropIndices){$crop}elseif($i -in $dryDitches){$ditch}else{$soil}
        $tile=Clone $base
        $tile.height=1
        $tile.waterAmount=if($i -eq $sourceIndex){1.0}else{0.0}
        $tile.moisture=if($i -in $cropIndices){0.18}else{0.0}
        $tile
    })
    $farm.grid.selectedIndex=$cropIndices[0]
    if($Board -eq 'Beds'){
        foreach($i in 0..19){
            $tile=Clone $soil
            $tile.height=1
            $tile.state='Empty'
            $tile.moisture=0
            if($i -in @(1,3,5,6,7,8,11,12,13,16,18)){
                $tile.state='Tilled'
                if($i -in @(3,8)){ $tile.height=2 }
            }
            if($i -eq 7){ $tile=Clone $crop; $tile.height=1; $tile.moisture=.28 }
            if($i -eq 0){ $tile=Clone $spring; $tile.height=1; $tile.waterAmount=1 }
            $farm.tiles[$i]=$tile
        }
        $farm.grid.selectedIndex=19
    }
}
$farm.document.displayName="Phase 8-B $Board"
$file=Join-Path "$run/Settings/farm/saves" ($farm.document.id+'.json')
$farm | ConvertTo-Json -Depth 50 | Out-File -Encoding utf8 -NoClobber -LiteralPath $file
if($Take.StartsWith('p8b-')){
    $qa="$root/generated/tutorial_meter_phase1/$Take"
    if(Test-Path -LiteralPath $qa){throw 'Capture folder already exists'}
    $null=New-Item -ItemType Directory "$qa/frames"
    @{run=(Resolve-Path $run).Path;sha256=$candidate;configuration='Release'} |
        ConvertTo-Json | Out-File -Encoding utf8 -NoClobber "$qa/build.json"
}
Write-Output "$Board staged at $run (launch FarmPhase8.exe with this working directory)."
