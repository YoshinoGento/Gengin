"""Validate procedural art, scale parity between LODs, and the staged editor's shader inputs."""
import hashlib
import math
import sys
import tempfile
from pathlib import Path

root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'tools/title'))
import generate_landscape_nature as nature

def inspect(path):
    vertices=[];faces=0
    for line in path.read_text(encoding='ascii').splitlines():
        if line.startswith('v '): vertices.append(tuple(map(float,line.split()[1:])))
        if line.startswith('f '):
            indices=[int(e.split('/')[0]) for e in line.split()[1:]]
            assert len(indices)==3 and min(indices)>=1 and max(indices)<=len(vertices)
            faces+=1
    assert vertices and all(math.isfinite(v) for p in vertices for v in p)
    return tuple((min(p[k] for p in vertices),max(p[k] for p in vertices)) for k in range(3)),faces

def digest(path):
    return hashlib.sha256(path.read_bytes()).digest()

source=root/'project/Resources'
package=Path(sys.argv[1])/'Resources' if len(sys.argv)>1 else source
art=source/'farm/design'
with tempfile.TemporaryDirectory() as tmp:
    target=Path(tmp)
    nature.bake(target)
    for name in ('spring.obj','bank.obj','tree_far.obj'):
        assert digest(target/name)==digest(art/name)==digest(package/'farm/design'/name)
near,n=inspect(art/'tree.obj')
far,f=inspect(art/'tree_far.obj')
assert f<n//8 and all(abs(a-b)<.42 for pair,other in zip(near,far) for a,b in zip(pair,other)),(near,far,n,f)
for name,w,h,limit in (('spring.obj',1.2,.45,500),('bank.obj',.60,.35,130)):
    bounds,faces=inspect(art/name)
    assert faces<limit and bounds[1][0]<=.04 and 0<bounds[1][1]<h and max(abs(a) for k in (0,2) for a in bounds[k])<w
for name in ('ScenicWaterSurface.hlsli','FarmScenicPond.PS.hlsl','FarmScenicStream.PS.hlsl',
             'LandscapeWorld.hlsli','LandscapeWorld.VS.hlsl','LandscapeWorld.PS.hlsl',
             'LandscapeMeadow.VS.hlsl','LandscapeMeadow.PS.hlsl','LandscapeTree.VS.hlsl','LandscapeTree.PS.hlsl'):
    assert digest(package/'shader'/name)==digest(source/'shader'/name),name
for name in ('meadow_far.obj','meadow_land.png'):
    assert digest(package/'farm/arrival'/name)==digest(source/'farm/arrival'/name),name
print(f'PASS: reproducible spring/bank/canopy, tree silhouette bounds, LOD {n} / {f} triangles, packaged resources.')
