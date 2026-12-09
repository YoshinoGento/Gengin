"""Derive movable spring stones and a distance canopy from the walking scene's own geometry."""
import math
import random
import generate_farm_arrival as arrival


def bake(out):
    out.mkdir(parents=True,exist_ok=True)
    trunk, crown = arrival.Mesh(), arrival.Mesh()
    _,pivot,_ = arrival.foliage.tree(trunk,crown,0,0,20261041)
    distant = arrival.Mesh()
    for pts,uv,n,mat,section in trunk.triangles:
        distant.triangles.append(([(x,y+2-pivot,z) for x,y,z in pts],uv,n,mat,section))
    # Retain the original crown silhouette and palette; combine nearby leaves into two folded planes.
    clusters = {}
    for pts,uv,_,mat,_ in crown.triangles:
        if mat!=arrival.landscape.FOLIAGE: continue
        p=tuple(sum(q[k] for q in pts)/3+(2 if k==1 else 0) for k in range(3))
        key=tuple(math.floor(a/.43) for a in p)
        clusters.setdefault(key,[]).append((p,uv[0]))
    rng=random.Random(1791)
    for leaves in clusters.values():
        center=tuple(sum(p[k] for p,_ in leaves)/len(leaves) for k in range(3))
        x,y,z=center
        tone=leaves[len(leaves)//2][1]
        heading=rng.uniform(0,math.tau)
        for turn in (0,1.54):
            a=heading+turn;dx=.30*math.cos(a);dz=.30*math.sin(a)
            points=((x-dx,y-.06,z-dz),(x-.08,y+.25,z+.08),(x+dx,y+.04,z+dz),(x+.08,y-.23,z-.08))
            distant.quad(points,arrival.landscape.FOLIAGE,'leaf_cluster',
                         tuple((tone[0]+u,tone[1]+v) for u,v in ((-.021,0),(0,-.022),(.021,0),(0,.022))))
    arrival.save(distant,'tree_far',out=out,indexed=True)
    spring=arrival.Mesh()
    for angle,radius in ((84,.23),(130,.31),(178,.35),(221,.29),(267,.21),(300,.12)):
        a=math.radians(angle);x,z=.53*math.sin(a),.53*math.cos(a)
        arrival.river.cobble(spring,x,-.018,z,radius,rng)
        arrival.river.cobble(spring,.84*x+.09,-.025,.84*z,radius*.48,rng)
        for j in range(4):
            px=x+rng.uniform(-.09,.09);pz=z+rng.uniform(-.09,.09);h=rng.uniform(.12,.24)
            spring.triangle(((px-.015,.03,pz),(px+.06,h,pz+.03),(px+.015,.03,pz)),
                            ((.3,.3),(.34,.39),(.37,.3)),arrival.landscape.FOLIAGE,'sedge')
    arrival.save(spring,'spring',out=out,indexed=True)
    bank=arrival.Mesh()
    for x,z,size in ((-.25,-.035,.105),(-.12,.025,.075),(.19,-.02,.062)):
        arrival.river.cobble(bank,x,0,z,size,rng)
    for _ in range(11):
        x,z=rng.uniform(-.16,.15),rng.uniform(.07,.16)
        bank.triangle(((x-.012,0,z),(x+rng.uniform(-.055,.04),rng.uniform(.10,.25),z+.035),(x+.012,0,z)),
                      ((.30,.32),(.33,.38),(.36,.32)),arrival.landscape.FOLIAGE,'sedge')
    arrival.save(bank,'bank',out=out,indexed=True)


if __name__=='__main__':
    bake(arrival.ROOT/'project/Resources/farm/design')
