param(
    [string]$InitialFarm,
    [switch]$MainGame,
    [switch]$ParticleShowcase,
    [switch]$PondBank,
    [switch]$CanalLab,
    [switch]$FirstPerson,
    [string]$OutputDirectory = 'generated/exhibitions/system_experience_20261111',
    [string]$BuildDirectory = 'generated/outputs/Release'
)
$ErrorActionPreference = 'Stop'
if ($FirstPerson -and ($MainGame -or $ParticleShowcase -or $PondBank -or $CanalLab -or $InitialFarm)) { throw 'Choose only one runtime edition' }
if (($MainGame -and $ParticleShowcase) -or ($PondBank -and ($MainGame -or $ParticleShowcase -or $InitialFarm)) -or
    ($CanalLab -and ($MainGame -or $ParticleShowcase -or $PondBank -or $InitialFarm))) { throw 'Choose only one runtime edition' }
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$target = [IO.Path]::GetFullPath((Join-Path $root $OutputDirectory))
$farm = if (!$MainGame -and !$PondBank -and !$CanalLab -and !$FirstPerson) { (Resolve-Path -LiteralPath $InitialFarm -ErrorAction Stop).Path }
if ($MainGame -and $InitialFarm) { throw 'Main game ships without a prepared save' }
$release = (Resolve-Path -LiteralPath (Join-Path $root $BuildDirectory)).Path
foreach ($path in @($target, $farm, $release) | Where-Object { $_ }) {
    if (!$path.StartsWith($root + '\', [StringComparison]::OrdinalIgnoreCase)) { throw 'Workspace paths only' }
    $parent = $path
    while ($parent) {
        if ((Test-Path -LiteralPath $parent) -and ((Get-Item -LiteralPath $parent).Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw 'Linked path' }
        $parent = Split-Path -Parent $parent
    }
}
if (Test-Path -LiteralPath $target) { throw 'Refusing to overwrite a runtime' }
if (!$MainGame -and !$PondBank -and !$CanalLab -and !$FirstPerson) {
    if (!(Test-Path -LiteralPath (Join-Path $farm 'farm_documents.json'))) { throw 'Missing prepared catalog' }
    if (Get-ChildItem -LiteralPath $farm -Recurse -Attributes ReparsePoint) { throw 'Linked farm' }
}
foreach ($name in @('CG2_00_01.exe','dxcompiler.dll','dxil.dll')) {
    if (!(Test-Path -LiteralPath (Join-Path $release $name) -PathType Leaf)) { throw "Missing build file: $name" }
}
$resources = Join-Path $root 'project/Resources'
$atlasHash = (Get-FileHash -LiteralPath (Join-Path $resources 'ui/farm_runtime_menu.png') -Algorithm SHA256).Hash.ToLowerInvariant()
$contract = 'FarmRuntimeAtlas:sha256:' + $atlasHash
$binary = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes((Join-Path $release 'CG2_00_01.exe')))
if (!$binary.Contains($contract)) { throw 'EXE and farm UI atlas do not match. Rebuild Release before packaging.' }
$speechDirectory = Join-Path $resources 'farm/contest/audio/cheers'
$speechManifest = Join-Path $speechDirectory 'manifest.json'
$speechContract = 'FarmContestSpeech:sha256:' + (Get-FileHash -LiteralPath $speechManifest).Hash.ToLowerInvariant()
if (!$binary.Contains($speechContract)) { throw 'EXE and speech timing do not match. Rebuild Release before packaging.' }
$speech = Get-Content -LiteralPath $speechManifest -Raw -Encoding utf8 | ConvertFrom-Json
if ($speech.clips.Count -ne 32) { throw 'Expected all32 cheer clips' }
foreach ($clip in $speech.clips) {
    if ($clip.file -notmatch '^[A-Za-z0-9_]+\.wav$' -or
        (Get-FileHash -LiteralPath (Join-Path $speechDirectory $clip.file)).Hash.ToLowerInvariant() -ne $clip.sha256) {
        throw 'Speech file differs from its measured metadata'
    }
}
$binary = $null
New-Item -ItemType Directory -Path $target | Out-Null
$extensions = @('.obj','.png','.json','.txt','.wav','.hlsl','.hlsli')
$assets = foreach ($folder in @('farm','ui','shader','generated','title','transition')) {
    Get-ChildItem -LiteralPath (Join-Path $resources $folder) -Recurse -File | Where-Object Extension -In $extensions
}
$assets += Get-Item -LiteralPath (Join-Path $resources 'text_textures.json'), (Join-Path $resources 'levels/farm_scene.json')
# Serif is baked into title textures; only Sans is loaded at runtime.
foreach ($name in @('NotoSansJP-VF.ttf','OFL.txt','NotoSerifJP-OFL.txt')) {
    $assets += Get-Item -LiteralPath (Join-Path $resources ('fonts/' + $name))
}
foreach ($asset in $assets) {
    if (!$FirstPerson -and $asset.FullName.StartsWith((Join-Path $resources 'farm\first_person\'), [StringComparison]::OrdinalIgnoreCase)) { continue }
    if (!$CanalLab -and $asset.FullName.StartsWith((Join-Path $resources 'farm\canal_lab\'), [StringComparison]::OrdinalIgnoreCase)) { continue }
    if ($MainGame -and $asset.FullName.StartsWith((Join-Path $resources 'farm\experience\'), [StringComparison]::OrdinalIgnoreCase)) { continue }
    $dest = Join-Path $target ('Resources/' + [IO.Path]::GetRelativePath($resources, $asset.FullName))
    New-Item -ItemType Directory -Path (Split-Path $dest) -Force | Out-Null
    Copy-Item -LiteralPath $asset.FullName -Destination $dest
}
Copy-Item -LiteralPath (Join-Path $release 'CG2_00_01.exe') -Destination (Join-Path $target 'SuiroNogyo.exe')
$copiedHash = (Get-FileHash -LiteralPath (Join-Path $target 'Resources/ui/farm_runtime_menu.png') -Algorithm SHA256).Hash.ToLowerInvariant()
$copiedBinary = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes((Join-Path $target 'SuiroNogyo.exe')))
if ($copiedHash -ne $atlasHash -or !$copiedBinary.Contains($contract)) { throw 'Build/assets changed during packaging. Do not use this incomplete runtime.' }
if (!$copiedBinary.Contains($speechContract) -or
    (Get-FileHash -LiteralPath (Join-Path $target 'Resources/farm/contest/audio/cheers/manifest.json')).Hash -ne
    (Get-FileHash -LiteralPath $speechManifest).Hash) { throw 'Speech changed during packaging' }
foreach ($clip in $speech.clips) {
    $copied = Join-Path $target ('Resources/farm/contest/audio/cheers/' + $clip.file)
    if ((Get-FileHash -LiteralPath $copied).Hash.ToLowerInvariant() -ne $clip.sha256) { throw 'Copied speech hash mismatch' }
}
$copiedBinary = $null
$roadVoices = Join-Path $resources 'farm/farmer/voice'
foreach ($row in 0..11) {
    $file = 'road_{0:D2}.wav' -f $row
    if ((Get-FileHash -LiteralPath (Join-Path $roadVoices $file)).Hash -ne
        (Get-FileHash -LiteralPath (Join-Path $target "Resources/farm/farmer/voice/$file")).Hash) {
        throw "Road voice copy differs: $file"
    }
}
foreach ($name in @('dxcompiler.dll','dxil.dll')) { Copy-Item -LiteralPath (Join-Path $release $name) -Destination $target }
Get-ChildItem -LiteralPath $release -Filter '*.cso' -File | Copy-Item -Destination $target
Copy-Item -LiteralPath (Join-Path $root 'generated/codex_checks/contest_finish_20261027/review/Licenses') -Destination $target -Recurse
$edition = if ($FirstPerson) { '農場散策' } elseif ($CanalLab) { '水路の試験田' } elseif ($PondBank) { '池岸の畑' } elseif ($MainGame) { '大会本編' } elseif ($ParticleShowcase) { 'パーティクルエフェクト' } else { 'ゲームシステム体験版' }
$credits = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'exhibition/CREDITS.txt')).Replace('ゲームオーバー演出デモ版',$edition)
$credits += "`r`n雨音・害虫駆除音: プロジェクト内の音声合成で生成。Resources/farm/weather/audio と pests/audio の manifest.json を参照。`r`n"
$credits += [Environment]::NewLine + [IO.File]::ReadAllText((Join-Path $roadVoices 'CREDITS.txt'))
[IO.File]::WriteAllText((Join-Path $target 'CREDITS.txt'), $credits, [Text.UTF8Encoding]::new($true))
New-Item -ItemType Directory -Path (Join-Path $target 'Settings') | Out-Null
if ($FirstPerson) {
    New-Item -ItemType Directory -Path (Join-Path $target 'Settings/runtime') | Out-Null
    New-Item -ItemType File -Path (Join-Path $target 'Settings/runtime/first_person.flag') | Out-Null
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'first_person_readme.txt') -Destination (Join-Path $target 'README.txt')
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'launch_farm_tour.cmd') -Destination (Join-Path $target 'Play.cmd')
} elseif ($CanalLab) {
    New-Item -ItemType Directory -Path (Join-Path $target 'Settings/runtime') | Out-Null
    New-Item -ItemType File -Path (Join-Path $target 'Settings/runtime/canal_workshop.flag') | Out-Null
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'canal_lab_readme.txt') -Destination (Join-Path $target 'README.txt')
} elseif ($PondBank) {
    New-Item -ItemType Directory -Path (Join-Path $target 'Settings/runtime') | Out-Null
    New-Item -ItemType File -Path (Join-Path $target 'Settings/runtime/pond_bank.flag') | Out-Null
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'pond_bank_readme.txt') -Destination (Join-Path $target 'README.txt')
} elseif ($MainGame) {
    New-Item -ItemType Directory -Path (Join-Path $target 'Settings/runtime') | Out-Null
    New-Item -ItemType File -Path (Join-Path $target 'Settings/runtime/main_game.flag') | Out-Null
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'kurihaku/README.txt') -Destination $target
} else {
    if (!$ParticleShowcase) {
        New-Item -ItemType Directory -Path (Join-Path $target 'Settings/runtime') | Out-Null
        New-Item -ItemType File -Path (Join-Path $target 'Settings/runtime/system_experience.flag') | Out-Null
    }
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'system_experience/README.txt') -Destination $target
    Copy-Item -LiteralPath $farm -Destination (Join-Path $target 'Settings/farm') -Recurse
}
$files = @(Get-ChildItem -LiteralPath $target -File -Recurse)
if ($files.Extension -contains '.pdb') { throw 'Debug symbols in runtime' }
@($files | ForEach-Object { [pscustomobject]@{Path=[IO.Path]::GetRelativePath($target,$_.FullName);SHA256=(Get-FileHash -LiteralPath $_.FullName).Hash} }) |
    ConvertTo-Json -Depth 4 | Set-Content -LiteralPath ($target + '_manifest.json') -Encoding utf8
[pscustomobject]@{Runtime=$target;Files=$files.Count;MiB=[Math]::Round(($files | Measure-Object Length -Sum).Sum/1MB,2)} | ConvertTo-Json
