from pathlib import Path
import json
import math
import re
import statistics
from collections import defaultdict
import sys
import tempfile
import unittest
from PIL import Image, ImageChops, ImageDraw

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'project/Resources/farm/arrival'
sys.path.insert(0,str(ROOT/'tools/title'))
import generate_farm_arrival as farm
import farm_meadow as meadow


def footprint(triangles):
    # A top-down union, not a sum of triangle areas: overlapping blades only count once.
    img=Image.new('1',(384,384))
    draw=ImageDraw.Draw(img)
    scale=img.width/farm.grass.PATCH_SPACING
    for pts in triangles:
        draw.polygon([(x*scale+img.width/2,z*scale+img.height/2) for x,_,z in pts],fill=1)
    return img.histogram()[1]/(img.width*img.height)


class FarmMeadow(unittest.TestCase):
    def test_open_meadow_wind_and_clearance(self):
        shader=(ROOT/'project/Resources/shader/TitleGrass.VS.hlsl').read_text()
        def parameter(name):
            return float(re.search(r'const float '+name+r'\s*=\s*([\d.]+);',shader)[1])
        growth=parameter('interiorGrowth')
        bound=parameter('clearanceBladeHeight')
        self.assertLessEqual(bound,farm.grass.MAX_HEIGHT)
        # Use the tallest blade in each authored tuft, not the two unusually long seed stalks.
        heights={}
        for tri,uv,_,_,tag in meadow.build().triangles:
            if tag=='blade':
                key=uv[0][1]
                heights[key]=max(heights.get(key,0),*(p[1] for p in tri))
        original=statistics.median(heights.values())
        self.assertTrue(.08<original*parameter('vergeScale')<.16)
        tall=original*(1+growth)
        self.assertTrue(.33<tall<.50)
        def lever(h,b):
            return h*h/math.hypot(1,(h/b)**2)
        self.assertGreater(lever(tall,bound),3*original**2)
        for scale in farm.GRASS_SCALE:
            b=bound*scale
            for h in (0,tall,.8,1.2):
                self.assertLess(lever(h,b),b*b)
                delta=.00001
                slope=(lever(h+delta,b)-lever(h-delta,b))/(2*delta)
                self.assertAlmostEqual(slope,2*h/math.hypot(1,(h/b)**2)**3,places=7)
                self.assertLessEqual(farm.grass.MAX_WIND*lever(h,b)/farm.grass.BEND_HEIGHT,
                                     farm.grass.MAX_WIND*(farm.grass.MAX_HEIGHT*scale)**2/farm.grass.BEND_HEIGHT)
        self.assertEqual(lever(0,bound),0)

    def test_lod_roots_and_budget(self):
        near,far=(meadow.build(f) for f in (False,True))
        def roots(mesh):
            bases={}
            for (a,b,c),uv,normal,_,tag in mesh.triangles:
                self.assertLess(abs(math.hypot(*normal)-1),1e-6)
                for x,y,z in (a,b,c):
                    self.assertTrue(0<=y<=farm.grass.MAX_HEIGHT)
                    self.assertLess(max(abs(x),abs(z)),farm.grass.PATCH_RADIUS+farm.grass.MAX_LEAN+farm.grass.MAX_WIDTH/2)
                self.assertTrue(all(0<=u<=1 and 0<=v<=1 for u,v in uv))
                if tag=='blade' and a[1]==c[1]==0:
                    mid=tuple(round((a[k]+c[k])/2,6) for k in (0,2))
                    bases[mid]=uv[0][1]
            return bases
        bases=roots(far)
        self.assertEqual(roots(near),bases)
        shoots=defaultdict(list)
        for pos,phase in bases.items():
            shoots[phase].append(pos)
        self.assertEqual(len(shoots),meadow.ROWS*meadow.COLUMNS)
        for group in shoots.values():
            self.assertEqual(len(group),3)
            self.assertLessEqual(max(math.dist(a,b) for a in group for b in group),2*meadow.BASE_SPREAD+.000002)
        centers=[tuple(map(statistics.mean,zip(*group))) for group in shoots.values()]
        nearest=[min(math.dist(a,b) for b in centers if b!=a) for a in centers]
        # Both adjacent plants and more open ground must survive in the same tile.
        q=statistics.quantiles(nearest,n=4)
        self.assertGreater(q[2]/q[0],1.65)
        for mesh,name,budget in ((near,'near',2800),(far,'far',1000)):
            self.assertLessEqual(len(mesh.triangles),budget)
            self.assertGreater(sum(t[-1]=='seed' for t in mesh.triangles),0)
            with tempfile.TemporaryDirectory() as d:
                farm.save(mesh,'meadow_'+name,True,Path(d),indexed=True)
                self.assertEqual((Path(d)/f'meadow_{name}.obj').read_bytes(),(OUT/f'meadow_{name}.obj').read_bytes())

    def test_projected_meadow_density(self):
        near,far=(footprint(t[0] for t in meadow.build(lod).triangles) for lod in (False,True))
        self.assertGreater(near,.26)
        self.assertGreater(far,.22)
        self.assertTrue(.72<far/near<1.25)

    def test_roots_meet_visible_ground_triangles(self):
        # Independently intersect the emitted ground faces, including both sides of the diagonal.
        mesh=farm.Mesh()
        mesh.ground()
        cells={}
        for pts,_,_,_,_ in mesh.triangles:
            origin=(min(p[0] for p in pts),min(p[2] for p in pts))
            cells.setdefault(origin,[]).append(pts)
        for patch in json.loads((OUT/'grass_layout.json').read_text())['patches']:
            cx,_,cz=patch['position']
            for dx,dz in ((0,0),(-1.16,.92),(.94,-1.21)):
                x,z=cx+dx,cz+dz
                key=(5*math.floor((x+50)/5)-50,5*math.floor((z+74)/5)-74)
                for (ax,ay,az),(bx,by,bz),(cx2,cy,cz2) in cells[key]:
                    det=(bx-ax)*(cz2-az)-(bz-az)*(cx2-ax)
                    u=((x-ax)*(cz2-az)-(z-az)*(cx2-ax))/det
                    v=((bx-ax)*(z-az)-(bz-az)*(x-ax))/det
                    if min(u,v,1-u-v)>=-1e-9:
                        self.assertAlmostEqual(farm.grass.terrain_height(x,z),ay+u*(by-ay)+v*(cy-ay),places=6)
                        break
                else:
                    self.fail('No visible ground triangle at sampled meadow position')

    def test_density_contour_crosses_tile_interiors_without_seams(self):
        layout=json.loads((OUT/'grass_layout.json').read_text())
        x0,_,z0,_=farm.GRASS_BOUNDS
        cells={(round((p['position'][0]-x0)/farm.grass.PATCH_SPACING),
                round((p['position'][2]-z0)/farm.grass.PATCH_SPACING)):p for p in layout['patches']}
        self.assertEqual(len(cells),len(layout['patches']))
        self.assertEqual(layout['version'],2)
        self.assertTrue(any(min(p['plantingMargins'])>2.4 for p in cells.values()))
        crossings=[]
        for (x,z),p in cells.items():
            m=p['plantingMargins']
            for neighbor,edge,opposite in (((x+1,z),m[2::3],slice(0,None,3)),
                                           ((x,z+1),m[6:],slice(0,3))):
                if neighbor in cells:
                    self.assertEqual(edge,cells[neighbor]['plantingMargins'][opposite])
                else:
                    self.assertLessEqual(max(edge),0)
            for i,j in ((0,1),(1,2),(3,4),(4,5),(0,3),(3,6)):
                if m[i]*m[j]<0:
                    crossings.append(int(10*m[i]/(m[i]-m[j])))
        self.assertGreater(len(crossings),100)
        self.assertEqual(set(crossings),set(range(10)))

    def test_ground_and_path_share_turf_only(self):
        with Image.open(ROOT/'project/Resources/title/countryside_atlas.png') as old, Image.open(OUT/'meadow_land.png') as new:
            self.assertEqual(ImageChops.difference(old,new).getbbox(),(0,0,old.width//3,old.height//2))
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)/'path.png'
            farm.trail.bake_texture(OUT/'meadow_land.png',path)
            self.assertEqual(path.read_bytes(),(OUT/'pier_path.png').read_bytes())


if __name__=='__main__': unittest.main()
