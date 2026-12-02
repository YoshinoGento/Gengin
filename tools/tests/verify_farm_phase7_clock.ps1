# Dot-source inside the isolated, HWND-guarded native game driver. No save or game clock writes.
function Test-SeasonClock {
    Add-Type -AssemblyName System.Drawing
    $refs=Join-Path (Split-Path $out) 'p7-live/frames'
    function RectangleMatch($image,$ref,$x,$y,$w,$height){
        $other=[Drawing.Bitmap]::new((Join-Path $refs "$ref.png"))
        try {
            $hit=0;$total=0
            for($j=$y;$j -lt $y+$height;$j+=3){for($i=$x;$i -lt $x+$w;$i+=3){
                $a=$image.GetPixel($i,$j);$b=$other.GetPixel($i,$j)
                if(([math]::Abs($a.R-$b.R)+[math]::Abs($a.G-$b.G)+[math]::Abs($a.B-$b.B)) -lt 40){$hit++}
                $total++
            }}
            return $hit -gt .93*$total
        }finally{$other.Dispose()}
    }
    Click 110 274
    Click 541 50
    $deadlines=0
    $lastWasDesk=$false
    for($cycle=1;$cycle -le 120;$cycle++){
        Start-Sleep -Seconds 6
        $tag="clock-$cycle"
        Shot $tag
        $img=[Drawing.Bitmap]::new((Join-Path "$out/frames" "$tag.png"))
        try{
            if($deadlines -ge 3 -and (RectangleMatch $img 'day30-outcome' 80 42 373 44)){
                Trace "FINAL SUMMARY $tag";return
            }
            if(RectangleMatch $img 'day30' 177 420 310 51){
                if(!$lastWasDesk){$deadlines++;Trace "DEADLINE $deadlines $tag"}
                $lastWasDesk=$true
                Click 640 520
                continue
            }
            $lastWasDesk=$false
            if(RectangleMatch $img 'after-twenty' 38 16 237 45){
                Click 1060 676
            }elseif(RectangleMatch $img 'season-ten' 337 30 33 37){
                Click 541 50
            }
        }finally{$img.Dispose()}
    }
    throw "Season end not observed: $deadlines deadlines"
}
