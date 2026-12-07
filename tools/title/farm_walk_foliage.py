"""Offline branch sprays for the five trees reachable on foot; coordinates are Y-up."""
import math
import random
from generate_title_landscape import FOLIAGE, WOOD, ground_height
from tree_scenery import make_tree_shape

TREE_HEIGHT, TREE_SPREAD = 4.3, 1.45
SPRAYS = 12
FANS = 4
LEAVES = 6
MAX_CROWN_TRIANGLES = 32500
# Sample small neighbouring areas of the existing foliage tile, not the whole picture per leaf.
PALETTE = ((.35,.75),(.15,.15),(.75,.55),(.55,.85),(.35,.15),(.85,.55),(.75,.35))


def _lerp(a,b,t):
    return tuple(x+(y-x)*t for x,y in zip(a,b))


def _blade(mesh,root,yaw,length,width,pitch,roll,tone,tag='leaf'):
    x,y,z=root
    dx,dz=math.cos(yaw),math.sin(yaw)
    def point(along,side,up):
        return (x+dx*along-dz*side,y+along*pitch+side*roll+up,z+dz*along+dx*side)
    # The midrib has a convex top and a shallow underside. Both faces cast a silhouette.
    rim=(root,point(.26*length,.79*width,0),point(.57*length,width,.012*length),
         point(length,0,-.11*length),point(.62*length,-width,0),point(.28*length,-.87*width,0))
    u,v=PALETTE[tone]
    uv=((u,v+.022),(u-.012,v+.011),(u-.017,v-.007),(u,v-.029),(u+.017,v-.01),(u+.013,v+.01))
    rib=point(.46*length,0,width*.32)
    for a in range(6):
        b=(a+1)%6
        mesh.triangle((rim[a],rim[b],rib),(uv[a],uv[b],(u,v)),FOLIAGE,tag)
    for a,b,c in ((0,2,1),(0,3,2),(0,4,3),(0,5,4)):
        mesh.triangle((rim[a],rim[b],rim[c]),(uv[a],uv[b],uv[c]),FOLIAGE,tag)


def rosette(mesh,root,rng):
    phase=rng.uniform(0,math.tau)
    for i in range(7):
        size=rng.uniform(.082,.135)*(1-.034*i)
        _blade(mesh,root,phase+i*2.40,size,size*.23,.32+.09*i,rng.uniform(-.30,.30),
               rng.randint(1,5),'path_rosette')


def _limb(mesh,spine,radii,sides,tag):
    axis=tuple(b-a for a,b in zip(spine[0],spine[-1]))
    length=math.hypot(*axis)
    ax,ay,az=(n/length for n in axis)
    # Choose a perpendicular without dividing by a near-vertical XZ projection.
    u=(0,az,-ay) if abs(ax)<.85 else (-az,0,ax)
    ux,uy,uz=(n/math.hypot(*u) for n in u)
    v=(ay*uz-az*uy,az*ux-ax*uz,ax*uy-ay*ux)
    rings=[]
    for p,r in zip(spine,radii):
        rings.append([tuple(p[k]+r*(math.cos(i*math.tau/sides)*(ux,uy,uz)[k]+math.sin(i*math.tau/sides)*v[k])
                            for k in range(3)) for i in range(sides)])
    for lower,upper in zip(rings,rings[1:]):
        for i in range(sides):
            j=(i+1)%sides
            mesh.quad((lower[i],lower[j],upper[j],upper[i]),WOOD,tag,
                      ((i/sides,.89),((i+1)/sides,.89),((i+1)/sides,.18),(i/sides,.18)))


def _inner_leaf(mesh,root,yaw,length,width,pitch,roll,tone,tag='inner_leaf'):
    # Opposite diagonals close this small folded leaf; it casts from either direction
    # without spending the outermost leaves' ten faces throughout the entire crown.
    x,y,z=root
    dx,dz=math.cos(yaw),math.sin(yaw)
    def vertex(t,side,h):
        return (x+t*length*dx-side*width*dz,y+t*length*pitch+side*width*roll+h,
                z+t*length*dz+side*width*dx)
    rim=(root,vertex(.45,1,-.31*width),vertex(1,0,-.11*length),vertex(.53,-1,-.28*width))
    u,v=PALETTE[tone]
    uv=((u,v+.023),(u-.015,v),(u,v-.028),(u+.015,v))
    for a,b,c in ((0,1,2),(0,2,3),(0,3,1),(1,3,2)):
        mesh.triangle((rim[a],rim[b],rim[c]),(uv[a],uv[b],uv[c]),FOLIAGE,tag)


def _fan(mesh,start,yaw,span,rise,light,rng):
    # Each terminal shoot has two rows of alternate leaves, not an isolated starburst.
    dx,dz=math.cos(yaw),math.sin(yaw)
    tip=(start[0]+span*dx,start[1]+rise,start[2]+span*dz)
    _limb(mesh,(start,tip),(.006,.0018),3,'shoot')
    tilt=rng.uniform(-.46,.46)
    for i in range(LEAVES):
        t=(i+rng.uniform(.12,.52))/LEAVES
        side=1 if i%2 else -1
        root=_lerp(start,tip,t)
        leaf_yaw=yaw+side*(1.23-.55*t+rng.uniform(-.19,.19))
        size=rng.uniform(.168,.226)*(1.15-.23*t)
        tone=round(max(0,min(len(PALETTE)-1,2.7+1.6*light+.6*t+rng.uniform(-1.35,1.35))))
        blade=_blade if i==LEAVES-1 else _inner_leaf
        blade(mesh,root,leaf_yaw,size,size*rng.uniform(.23,.31),
              tilt*side+rng.uniform(-.24,.32),rng.uniform(-.47,.47),tone)


def _inner_cluster(mesh,center,radii,phase,rng):
    # Two terminal shoots fork from each woody spur. Overlapping *individual*
    # leaves fill the inside, so no camera angle exposes a solid canopy shell.
    x,y,z=center
    rx,ry,rz=radii
    for n in range(36):
        level=-.86+1.87*(n+rng.uniform(.15,.85))/36
        az=phase+n*2.39996+rng.uniform(-.20,.20)
        ca,sa=math.cos(az),math.sin(az)
        radius=math.sqrt(max(0,1-level*level))*rng.uniform(.77,1.10)
        end=(x+rx*radius*ca,y+ry*level,z+rz*radius*sa)
        base=_lerp(center,end,.49)
        _limb(mesh,(center,end),(.008,.002),3,'spur')
        for side in (-1,1):
            q=_lerp(base,end,.46 if side==-1 else .87)
            heading=az+side*rng.uniform(.85,1.56)
            span=rng.uniform(.25,.37)
            tip=(q[0]+span*math.cos(heading),q[1]+rng.uniform(-.13,.23),q[2]+span*math.sin(heading))
            _limb(mesh,(q,tip),(.004,.0015),3,'shoot')
            slope=rng.uniform(-.42,.47)
            for i in range(9):
                t=(i+.32)/9
                sign=1 if i%2 else -1
                root=_lerp(q,tip,t)
                length=rng.uniform(.17,.229)*(1.14-.18*t)
                tone=round(max(0,min(6,3.1+1.5*level+rng.uniform(-1.4,1.4))))
                _inner_leaf(mesh,root,heading+sign*rng.uniform(.69,1.25),
                            length,length*rng.uniform(.29,.36),slope*sign+rng.uniform(-.33,.50),
                            rng.uniform(-.48,.48),tone,tag='fringe')


def tree(trunk,crown,x,z,seed):
    """Trunk is world-space; all crown geometry, including twigs, shares one wind pivot."""
    rng=random.Random(seed)
    shape=make_tree_shape(TREE_HEIGHT,TREE_SPREAD,seed)
    ground=ground_height(x,z)
    pivot=(x,ground+2,z)
    def world(p): return (p[0]+x,p[1]+ground,p[2]+z)
    stems={}
    for a,b,r,t in shape.branches:
        mid=list(_lerp(a,b,.50))
        bend=rng.uniform(0,math.tau)
        sag=math.dist(a,b)*rng.uniform(.045,.095)
        mid[0]+=math.cos(bend)*sag
        mid[2]+=math.sin(bend)*sag
        _limb(trunk,(world(a),world(mid),world(b)),(r*1.17,(r+t)*.45,t*.65),7,'trunk')
        stems[b]=tuple(mid)
    for tip,(rx,ry,rz) in shape.canopies:
        cx,cy,cz=tip
        base=(cx,cy-2,cz)
        midstem=stems[tip]
        neck=(midstem[0],midstem[1]-2,midstem[2])
        phase=rng.uniform(0,math.tau)
        center=_lerp(neck,base,.86)
        _inner_cluster(crown,center,(rx*1.01,ry*1.13,rz*1.04),phase,rng)
        for n in range(SPRAYS):
            theta=phase+n*2.39996+rng.uniform(-.20,.20)
            level=-.76+1.68*(n+rng.random())/SPRAYS
            radial=math.sqrt(1-level*level)*rng.uniform(.95,1.23)
            dx,dz=rx*radial*math.cos(theta),rz*radial*math.sin(theta)
            dy=ry*level
            origin=_lerp(neck,base,.35+.65*(n+rng.random())/SPRAYS)
            mid=(origin[0]+dx*.48,origin[1]+dy*.52+.095,origin[2]+dz*.48)
            end=(origin[0]+dx,origin[1]+dy,origin[2]+dz)
            _limb(crown,(origin,mid,end),(.015,.009,.002),3,'twig')
            for k in range(FANS):
                t=(k+rng.uniform(.40,.76))/FANS
                root=_lerp(origin,mid,t*2) if t<.5 else _lerp(mid,end,t*2-1)
                yaw=theta+(-1 if k%2 else 1)*rng.uniform(.63,1.26)
                _fan(crown,root,yaw,rng.uniform(.30,.48),.13*level+rng.uniform(-.13,.17),level,rng)
    if len(crown.triangles)>MAX_CROWN_TRIANGLES:
        raise ValueError('Walking-tree crown exceeds its fixed triangle budget')
    return pivot


def meadow_tint(x,z):
    # Broad changes continue across patch boundaries; never alternate colours on the layout grid.
    w=.5+.27*math.sin(x*.23+z*.11)+.23*math.sin(z*.31-x*.09)
    return [round(.48+.22*w,4),round(.59+.18*w,4),round(.32-.06*w,4),1]
