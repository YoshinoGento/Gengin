param([Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Take)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/../..").Path
$source=Join-Path $root 'project/Resources'
$target=(Resolve-Path "$root/generated/phase8b/$Take/Resources").Path
$items=@('title/logo.png','title/start.png','title/logo_reflection.png','title/audio_settings.png',
    'title/ASSET_CREDITS.txt','ui/font/ascii_bitmap_font.png','ui/farm_runtime_menu.png','ui/hoe_practice_loop.png','ui/seed_practice_loop.png','ui/watering_practice_loop.png','ui/harvest_practice_loop.png','farm/first_person/hud.png')
$items+=@('judging','passed','failed','missed','recorded','review','name_turnip','name_carrot','name_tomato','name_pumpkin') |
    ForEach-Object {"farm/contest/ceremony/$_.png"}
$items+=(Get-Content -Raw -Encoding utf8 "$source/text_textures.json" | ConvertFrom-Json).textTextures |
    Where-Object id -Like 'hud_*' | ForEach-Object {$_.output.Substring('Resources/'.Length)}
foreach($item in $items){
    $to=Join-Path $target $item
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($to))
    Copy-Item -LiteralPath (Join-Path $source $item) -Destination $to
}
