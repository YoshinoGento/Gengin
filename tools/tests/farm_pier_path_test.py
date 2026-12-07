import json
import math
import sys
import unittest
from pathlib import Path
from collections import Counter

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'title'))
import generate_farm_arrival as farm
from farm_pier_path import LINE,WIDTH,HEIGHT


class PierPath(unittest.TestCase):
    def test_walking_line(self):
        self.assertEqual(LINE[0],(5.4,2.))
        self.assertEqual(LINE[-1],(farm.tour.PIER_X,farm.tour.PIER_START))
        for x,z in LINE:
            for a,b,c,d in farm.GRASS_KEEPOUTS:
                self.assertFalse(a<=x<=b and c<=z<=d)
            self.assertGreater(((x+9)/3.7)**2+((z-10)/2.45)**2,1)
            self.assertTrue(farm.trail.too_close(x,z,0))

    def test_patch_fills_ground_once(self):
        def positions(name):
            return [tuple(map(float,l.split()[1:])) for l in (farm.OUT/name).read_text().splitlines() if l.startswith('v ')]
        ground=farm.Mesh()
        ground.ground()
        expected=Counter(tuple(sorted((-x,round(y,6),z) for x,y,z in pts)) for pts,*_ in ground.triangles)
        patch=positions('pier_path.obj')
        self.assertEqual(len(patch),90)
        scene=positions('scenery.obj')[:sum(expected.values())*3-len(patch)]
        data=scene+patch
        self.assertEqual(expected,Counter(tuple(sorted(data[i:i+3])) for i in range(0,len(data),3)))
        from PIL import Image
        with Image.open(farm.OUT/'pier_path.png') as im:
            self.assertEqual(im.size,(WIDTH,HEIGHT))
        self.assertEqual(json.loads((farm.OUT/'manifest.json').read_text())['triangles']['pier_path'],len(patch)//3)

    def test_verge_stays_dry_and_off_boards(self):
        mesh=farm.Mesh()
        farm.trail.append_verge(mesh)
        grass=[pts for pts,_,_,_,tag in mesh.triangles if tag=='path_grass']
        stones=[pts for pts,_,_,_,tag in mesh.triangles if tag=='path_pebble']
        self.assertTrue(grass and stones)
        for blade in grass:
            for x,y,z in blade:
                self.assertGreaterEqual(y-farm.grass.terrain_height(x,z),-1e-6)
        herbs=[pts for pts,_,_,_,tag in mesh.triangles if tag=='path_rosette']
        self.assertGreater(len(herbs),70)
        for pts in grass+stones+herbs:
            for x,y,z in pts:
                self.assertFalse(abs(x-farm.tour.PIER_X)<=farm.tour.PIER_HALF and z>=farm.tour.PIER_START)
                self.assertTrue(math.isfinite(y))
        self.assertLess(max(y-farm.landscape.GROUND_Y for pts in stones for _,y,_ in pts),.06)
        heights=[max(p[1] for p in pts)-farm.landscape.GROUND_Y for pts in grass]
        self.assertLess(min(heights),.08)
        self.assertGreater(max(heights),.17)

if __name__=='__main__': unittest.main()
