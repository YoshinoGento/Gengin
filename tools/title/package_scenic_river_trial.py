"""Stage an independent play directory from the verified normal release, never its Settings."""
from hashlib import sha256
import json
import shutil
from bake_scenic_river_trial import ROOT,OVERLAY,build

def digest(path):
    return sha256(path.read_bytes()).hexdigest().upper()

def stage():
    build()
    play=ROOT/'generated/play'
    base=play/'farm_main_tour'
    target=play/'farm_river_trial'
    expected=json.loads((play/'farm_main_tour_manifest.json').read_text(encoding='utf-8-sig'))
    entries={}
    for item in expected:
        src=(base/item['Path']).resolve()
        rel=src.relative_to(base.resolve())
        if rel.parts[0].lower()=='settings' or digest(src)!=item['SHA256'].upper():
            raise ValueError(f'Unexpected baseline: {rel}')
        entries[rel]=src
    from pathlib import Path
    for name in ('scenery.obj','pier_path.obj','pier_path.png','tour_pool.obj','manifest.json','grass_layout.json'):
        entries[Path('Resources/farm/arrival')/name]=OVERLAY/name
    for name in ('FarmScenicStream.PS.hlsl','FarmScenicPond.PS.hlsl','ScenicWaterSurface.hlsli'):
        shader=Path('Resources/shader')/name
        entries[shader]=ROOT/'project'/shader
    entries[Path('RiverGuide.txt')]=ROOT/'docs/design/ScenicRiverTrial.txt'
    manifest=[]
    for rel,src in entries.items():
        dst=(target/rel).resolve()
        dst.relative_to(target.resolve())
        dst.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(src,dst)
        h=digest(dst)
        if h!=digest(src): raise IOError(rel)
        manifest.append(dict(Path=rel.as_posix(),SHA256=h))
    (play/'farm_river_trial_manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf8')
    print(f'Verified {len(expected)} normal files and {len(manifest)} trial files: {target}')

if __name__=='__main__': stage()
