"""Export the farm's standard river geometry to an isolated review folder."""
import json
from pathlib import Path
import generate_farm_arrival as farm
import farm_scenic_river as river

ROOT=Path(__file__).resolve().parents[2]
OVERLAY=ROOT/'generated/river_trial_overlay/Resources/farm/arrival'


def build():
    OVERLAY.mkdir(parents=True,exist_ok=True)
    rows=river.sections()
    water=[]
    land=farm.build_scenery(water_out=water,rows=rows)
    patch=farm.trail.split_ground(land)
    farm.trail.bake_texture(farm.OUT/'meadow_land.png',OVERLAY/'pier_path.png')
    grass=farm.build_grass_layout(rows)
    (OVERLAY/'grass_layout.json').write_text(json.dumps(grass),encoding='ascii')
    manifest=json.loads((farm.OUT/'manifest.json').read_text(encoding='utf8'))
    manifest.update(riverBanks=river.bank_data(rows),grassInstances=len(grass['patches']))
    manifest['triangles'].update(scenery=farm.save(land,'scenery',out=OVERLAY),pier_path=farm.save(patch,'pier_path',True,OVERLAY),
                                 tour_pool=farm.save(water[0],'tour_pool',True,OVERLAY))
    (OVERLAY/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='ascii')
    return rows

if __name__=='__main__': build()
