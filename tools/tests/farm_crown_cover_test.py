"""Projected crown coverage, measured on the shipped OBJ, without trunk, light or sky colour."""
import math
import sys
import unittest
from pathlib import Path
from PIL import Image, ImageDraw

ASSETS=Path(__file__).resolve().parents[2]/'project/Resources/farm/arrival'
SCALE=64  # pixels per world metre; the same for all versions and views


def hull(points):
    def half(seq):
        out=[]
        for x,y in seq:
            while len(out)>1:
                a,b=out[-2:]
                if (b[0]-a[0])*(y-a[1])>(b[1]-a[1])*(x-a[0]): break
                out.pop()
            out.append((x,y))
        return out[:-1]
    ordered=sorted(set(points))
    return half(ordered)+half(reversed(ordered))


def coverage(path):
    vertices=[]
    faces=[]
    for line in path.read_text(encoding='ascii').splitlines():
        if line.startswith('v '): vertices.append(tuple(map(float,line[2:].split())))
        elif line.startswith('f '): faces.append(tuple(int(v.split('/')[0])-1 for v in line[2:].split()))
    result=[]
    for angle in (0,45,90,135):
        ca,sa=math.cos(math.radians(angle)),math.sin(math.radians(angle))
        elev=math.radians(12)
        pts=[(round(SCALE*(x*ca+z*sa)),round(SCALE*(y*math.cos(elev)+(z*ca-x*sa)*math.sin(elev))))
             for x,y,z in vertices]
        xmin,ymin=map(min,zip(*pts))
        pts=[(x-xmin,y-ymin) for x,y in pts]
        xmax,ymax=map(max,zip(*pts))
        mask=Image.new('1',(xmax+1,ymax+1))
        dc=ImageDraw.Draw(mask)
        for tri in faces: dc.polygon([pts[i] for i in tri],fill=1)
        envelope=Image.new('1',mask.size)
        ImageDraw.Draw(envelope).polygon(hull(pts),fill=1)
        result.append(sum(mask.histogram()[1:])/sum(envelope.histogram()[1:]))
    return result


class SummerCrown(unittest.TestCase):
    def test_connected_mass_with_visible_gaps(self):
        paths=sorted(ASSETS.glob('crown_*.obj'))
        self.assertEqual(len(paths),5)
        for path in paths:
            with self.subTest(path=path.name):
                ratios=coverage(path)
                self.assertGreater(sum(ratios)/len(ratios),.76)
                for ratio in ratios:
                    self.assertGreater(ratio,.70)
                    self.assertLess(ratio,.90)


if __name__=='__main__':
    if len(sys.argv)>1:
        for path in sorted(Path(sys.argv[1]).glob('crown_*.obj')):
            print(path.name,' '.join(f'{v:.3f}' for v in coverage(path)))
    else: unittest.main()
