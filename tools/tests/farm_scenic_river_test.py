"""Verify the production water, bank contacts, and unchanged timber geometry."""
import math
import sys
import unittest
from collections import Counter
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'title'))
import generate_farm_arrival as farm
import farm_scenic_river as river


class ScenicRiver(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rows=river.sections()

    def test_seam_and_ground_clearance(self):
        export=(farm.OUT/'tour_pool.obj').read_text(encoding='ascii').splitlines()
        vertices=[tuple(map(float,l[2:].split())) for l in export if l.startswith('v ')]
        uv=[tuple(map(float,l[3:].split())) for l in export if l.startswith('vt ')]
        edges=[Counter() for _ in range(3)]
        for l in export:
            if not l.startswith('f '): continue
            ids=[int(f.split('/')[0])-1 for f in l[2:].split()]
            points=[vertices[i] for i in ids]
            u=[uv[i][0] for i in ids]
            band=0 if max(u)<2 else 1 if min(u)>=3 and max(u)<=5 else 2
            for a,b in zip(points,points[1:]+points[:1]):
                edges[band][tuple(sorted((a,b)))]+=1
            if band==1:
                # Terrain and both wet/dry banks may touch; terrain must never pierce the stream itself.
                for weights in ((1,0,0),(.2,.6,.2),(.34,.33,.33)):
                    x,y,z=(sum(p[k]*w for p,w in zip(points,weights)) for k in range(3))
                    self.assertGreater(y-farm.grass.terrain_height(-x,z),.012)
            if band==2:
                self.assertGreater(min(u),2)
                self.assertLessEqual(max(u),5.35)
                self.assertTrue(max(u)<=3 or min(u)>=5)
        shared=edges[0].keys() & edges[1].keys()
        self.assertEqual(len(shared),river.COLUMNS)
        self.assertEqual(len(edges[1].keys() & edges[2].keys()),2*(len(self.rows)-1))
        self.assertTrue(all(edges[0][e]==edges[1][e]==1 for e in shared))
        self.assertTrue(all(a[0]<b[0] and a[1][2][1]>b[1][2][1] for a,b in zip(self.rows,self.rows[1:])))
        self.assertEqual(self.rows[-1][0],0)

    def test_pier_and_footprint(self):
        from json import loads
        original=farm.Mesh()
        farm.tour.pier(original)
        trial_land=farm.build_scenery()
        timber=lambda m:[t for t in m.triangles if t[-1].startswith('pier_')]
        self.assertTrue(timber(original))
        self.assertEqual(timber(original),timber(trial_land))
        banks=loads((farm.OUT/'manifest.json').read_text())['riverBanks']
        self.assertEqual(banks,[[r[0][0],r[0][2],r[-1][0],r[-1][2]] for _,r in self.rows])
        for (_,a),(_,b) in zip(self.rows,self.rows[1:]):
            width=math.dist(a[0],a[-1])
            self.assertTrue(.8<width<2.5)
            for j in range(river.COLUMNS):
                for p,q,r in ((a[j],b[j],b[j+1]),(a[j],b[j+1],a[j+1])):
                    self.assertGreater((q[2]-p[2])*(r[0]-p[0])-(q[0]-p[0])*(r[2]-p[2]),0)

if __name__=='__main__': unittest.main()
