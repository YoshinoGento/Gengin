"""Validate the baked geometry and speech cells consumed by the retail renderer."""
import json
import math
from pathlib import Path
import unittest
import re
import wave
from PIL import Image

ROOT=Path(__file__).resolve().parents[2]
ASSETS=ROOT/'project/Resources/farm/farmer'

class TourAssets(unittest.TestCase):
    def test_people(self):
        counts={}
        for name in ['spectator_0','spectator_1','spectator_2','spectator_arm','spectator_arm_right','spectator_thigh','spectator_boot','judge_0','judge_1']:
            vertices=[]; uv=[]; normals=[]; triangles=0
            for line in (ASSETS/(name+'.obj')).read_text(encoding='ascii').splitlines():
                tag,*parts=line.split()
                if tag=='v': vertices.append(tuple(map(float,parts)))
                elif tag=='vt': uv.append(tuple(map(float,parts)))
                elif tag=='vn': normals.append(tuple(map(float,parts)))
                elif tag=='f':
                    self.assertGreaterEqual(len(parts),3)
                    for vertex in parts:
                        for index,limit in zip(map(int,vertex.split('/')),(len(vertices),len(uv),len(normals)),strict=True):
                            self.assertTrue(0<index<=limit,name)
                    triangles+=len(parts)-2
            self.assertTrue(all(math.isfinite(v) and abs(v)<1.25 for p in vertices for v in p),name)
            self.assertTrue(all(0<=v<=1 for p in uv for v in p),name)
            self.assertTrue(all(abs(math.hypot(*p)-1)<.0001 for p in normals),name)
            self.assertTrue(200<triangles<6500,(name,triangles))
            counts[name]=triangles
        limbs=counts['spectator_arm']+counts['spectator_arm_right']+2*(counts['spectator_thigh']+counts['spectator_boot'])
        for i in range(3):
            self.assertLess(counts[f'spectator_{i}']+limbs,6500)

    def test_textured_faces(self):
        with Image.open(ASSETS/'spectator_albedo.png') as tex:
            self.assertEqual(tex.size,(1024,1024))
        for name,index in [('spectator_0',0),('spectator_1',1),('spectator_2',2),('judge_0',0),('judge_1',1)]:
            uvs=[]; mapped=0
            for line in (ASSETS/(name+'.obj')).read_text(encoding='ascii').splitlines():
                tag,*parts=line.split()
                if tag=='vt':
                    uvs.append(tuple(map(float,parts)))
                elif tag=='f':
                    points=[uvs[int(p.split('/')[1])-1] for p in parts]
                    if all(v<.50 for _,v in points):
                        self.assertTrue(all(8+340*index<=u*1024<=333+340*index for u,_ in points),name)
                        (a,b),(c,d),(e,f)=points[:3]
                        if abs((c-a)*(f-b)-(d-b)*(e-a))>1e-6:
                            mapped+=1
            self.assertGreater(mapped,450,name)

    def test_judges_bend_only_the_raised_elbow(self):
        def positions(name):
            return [tuple(map(float,line.split()[1:])) for line in (ASSETS/(name+'.obj')).read_text().splitlines() if line.startswith('v ')]

        def landmark(points,indices):
            return tuple(sum(points[i][axis] for i in indices)/len(indices) for axis in range(3))

        def flex(a,b,c):
            upper=[j-i for i,j in zip(a,b)]
            lower=[j-i for i,j in zip(b,c)]
            cosine=sum(i*j for i,j in zip(upper,lower))/(math.hypot(*upper)*math.hypot(*lower))
            return math.degrees(math.acos(max(-1,min(1,cosine))))

        arms=[positions('spectator_arm'),positions('spectator_arm_right')]
        for judge in range(2):
            stage=positions(f'judge_{judge}')
            start=len(stage)-sum(map(len,arms))
            for side,rest in enumerate(arms):
                # The stage bake preserves vertex order. Compare the centres of the same three rings.
                indices=[[i for i,p in enumerate(rest) if abs(p[1]-height)<.001] for height in (-.021,-.157,-.300)]
                self.assertTrue(all(len(ring)>=8 for ring in indices))
                posed=stage[start:start+len(rest)]
                before=[landmark(rest,r) for r in indices]
                after=[landmark(posed,r) for r in indices]
                delta=flex(*after)-flex(*before)
                if side==judge: self.assertTrue(40<delta<70,delta)
                else: self.assertLess(abs(delta),.1)
                for bone in (0,1):
                    self.assertAlmostEqual(math.dist(after[bone],after[bone+1]),math.dist(before[bone],before[bone+1]),delta=.010)
                start+=len(rest)
    def test_voice_duration(self):
        table=(ROOT/'project/application/farm/data/FarmTourClips.h').read_text()
        rows=re.findall(r'\{"(road_\d+.wav)", ([\d.]+)f\}',table)
        self.assertEqual(len(rows),12)
        for i,(name,seconds) in enumerate(rows):
            self.assertEqual(name,f'road_{i:02}.wav')
            with wave.open(str(ASSETS/'voice'/name)) as pcm:
                self.assertEqual(pcm.getparams()[:3],(1,2,24000))
                self.assertAlmostEqual(pcm.getnframes()/pcm.getframerate(),float(seconds),places=5)

    def test_talk_atlas(self):
        groups=json.loads((ROOT/'tools/title/farm_tour_lines.json').read_text(encoding='utf8'))
        self.assertEqual(list(map(len,groups)),[4,4,4])
        self.assertEqual(len({tuple(pair) for group in groups for pair in group}),12)
        with Image.open(ASSETS/'tour_talk.png') as atlas:
            self.assertEqual(atlas.size,(272,76*12))
            for i in range(12):
                cell=atlas.crop((0,76*i,272,76*(i+1)))
                self.assertEqual(cell.getpixel((0,0))[3],0)
                self.assertEqual(cell.getpixel((136,69))[3],255)
                for a,b in ((5,31),(32,57)):
                    counts=cell.crop((8,a,264,b)).getcolors(256*(b-a))
                    self.assertGreater(sum(n for n,p in counts if p[:3]==(42,38,30)),30)

if __name__=='__main__': unittest.main()
