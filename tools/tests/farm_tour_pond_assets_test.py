"""Check the depth gradient on the actual exported shoreline, not just on generator inputs."""
import collections
import math
from pathlib import Path
import unittest


class ScenicPond(unittest.TestCase):
    def test_depth_coordinates(self):
        path=Path(__file__).resolve().parents[2]/'project/Resources/farm/arrival/tour_pool.obj'
        vertices=[];uv=[]; depths={};edges=collections.Counter(); stream=set()
        for line in path.read_text(encoding='ascii').splitlines():
            tag,*p=line.split()
            if tag=='v': vertices.append(tuple(map(float,p)))
            elif tag=='vt': uv.append(float(p[0]))
            elif tag=='f':
                if uv[int(p[0].split('/')[1])-1]>2:
                    stream.update(vertices[int(f.split('/')[0])-1] for f in p)
                    continue
                corners=[]
                for field in p:
                    i,j,_=map(int,field.split('/'))
                    pos=vertices[i-1]
                    depth=uv[j-1]
                    self.assertTrue(math.isfinite(depth) and 0<=depth<=1.1)
                    self.assertEqual(depths.setdefault(pos,depth),depth)
                    corners.append(pos)
                self.assertEqual(len(set(corners)),3)
                for a,b in zip(corners,corners[1:]+corners[:1]):
                    edges[tuple(sorted((a,b)))]+=1
        boundary={p for edge,n in edges.items() if n==1 for p in edge}
        self.assertTrue(all(n in (1,2) for n in edges.values()))
        self.assertEqual(boundary,{p for p,d in depths.items() if d>1} | (stream & depths.keys()))
        self.assertTrue(any(d==1 for d in depths.values()))
        self.assertEqual(sum(d==0 for d in depths.values()),1)
        self.assertGreaterEqual(len(set(depths.values())),5)

if __name__=='__main__': unittest.main()
