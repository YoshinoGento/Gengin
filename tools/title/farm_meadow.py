"""Original farm meadow. UV.x is pigmentation; UV.y is the tuft's wind phase."""
import math
import random
from generate_title_landscape import GRASS, Mesh
from generate_title_grass import PATCH_RADIUS

ROWS,COLUMNS=13,15
SEED_STALKS=(26,91)
BASE_SPREAD=.043


def plant_position(tuft,rng):
    col,row=tuft%COLUMNS,tuft//COLUMNS
    x,z=col+rng.random(),row+rng.random()
    # Neighboring shoots sometimes share a tussock, but not every stem is a satellite.
    stand=random.Random(9749+(row//2)*COLUMNS+col//2)
    cx=2*(col//2)+stand.uniform(.55,1.45)
    cz=2*(row//2)+stand.uniform(.55,1.45)
    pull=rng.uniform(.22,.78) if rng.random()<.73 else 0
    radius=PATCH_RADIUS-BASE_SPREAD
    def coord(value,count):
        return (2*min(1,max(0,value/count))-1)*radius
    return coord(x+pull*(cx-x),COLUMNS),coord(z+pull*(cz-z),ROWS)


def ribbon(mesh,rows,phase,shades,tag):
    for i,((a,b),(c,d)) in enumerate(zip(rows,rows[1:])):
        low,high=(shades[i],phase),(shades[i+1],phase)
        mesh.triangle((a,c,b),(low,high,low),GRASS,tag)
        if c!=d: mesh.triangle((c,d,b),(high,high,low),GRASS,tag)


def build(far=False):
    mesh=Mesh()
    for tuft in range(ROWS*COLUMNS):
        rng=random.Random(15791+tuft)
        x,z=plant_position(tuft,rng)
        patch=.5+.28*math.sin(3.1*x+1.4*z)+.21*math.sin(3.2*z-1.3*x)
        h=rng.uniform(.15,.265)*(.62+.83*patch)
        # The stand has a common lay; individual leaves can cross it or lean away.
        fan=2.8*math.sin(1.8*x+.7*z)+1.9*math.sin(1.7*z-x)+rng.uniform(-1.65,1.65)
        phase=rng.random()
        shoots=[]
        for i in range(3):
            heading=fan+rng.uniform(-2.65,2.65)
            radius=rng.uniform(.012,BASE_SPREAD)
            shoots.append((x+radius*math.cos(heading),z+radius*math.sin(heading),heading))
        for blade in range(4 if far else 5):
            bx,bz,heading=shoots[blade%len(shoots)]
            yaw=heading+rng.uniform(-.85,.85)+(1.55 if blade>=3 else 0)
            upright=blade==0
            height=h*(rng.uniform(.96,1.13) if upright else rng.uniform(.53,1.01))
            width=rng.uniform(.026,.045)*(1+.23*patch)
            lean=rng.uniform(.057,.112) if upright else rng.uniform(.11,.174)
            twist=rng.uniform(-1,1)
            shade=rng.uniform(.11,.32)
            dx,dz=math.cos(yaw),math.sin(yaw)
            segments=(2 if blade==0 and tuft%2==0 else 1) if far else (2,2,2,2,1)[blade]
            rows=[]; shades=[]
            for j in range(segments+1):
                t=j/segments
                along=lean*(.16*t+.84*t*t)
                # Outer leaves arch lower than the emerging central shoot.
                dip=.32 if upright else .68
                y=height*((1+dip)*t-dip*t**3)
                side=lean*.19*twist*t*t
                w=width*(.50+.64*math.sin(math.pi*t))*(1-t**2)*(.99 if not far else 1.58)
                def edge(sign):
                    return (bx+dx*along-dz*side-sign*w*math.sin(yaw+t*twist)*.5,y,
                            bz+dz*along+dx*side+sign*w*math.cos(yaw+t*twist)*.5)
                rows.append((edge(-1),edge(1)))
                shades.append(shade+.45*t+.045*t*(blade%3))
            ribbon(mesh,rows,phase,shades,'blade')
        # A short offset shoot breaks up the exposed ground between primary fans.
        if not far:
            yaw=fan+rng.uniform(-2.2,2.2)
            vx,vz=math.cos(yaw),math.sin(yaw)
            r=rng.uniform(.055,.10); a,b=x+r*vx,z+r*vz
            w=rng.uniform(.011,.020)
            base=((a-w*vz,0,b+w*vx),(a+w*vz,0,b-w*vx))
            tip=(a+.075*vx,h*rng.uniform(.42,.72),b+.075*vz)
            ribbon(mesh,[base,(tip,tip)],phase,[.24,.69],'underleaf')
        if tuft in SEED_STALKS:
            # Very occasional mature culms, baked into the same draw as the leaves.
            dx,dz=math.cos(fan),math.sin(fan)
            def stalk(t):
                return (x+.085*t*t*dx,.416*t,z+.085*t*t*dz)
            def pair(t,w):
                a,y,b=stalk(t)
                return ((a-dz*w,y,b+dx*w),(a+dz*w,y,b-dx*w))
            ribbon(mesh,[pair(0,.003),pair(.72,.004),pair(1,0)],phase,[.31,.67,.86],'culm')
            for i in range(3 if far else 7):
                t=.70+.24*i/(2 if far else 6)
                a,y,b=stalk(t)
                ang=fan+i*2.40
                vx,vz=math.cos(ang),math.sin(ang)
                middle=(a+.013*vx,y+.014,b+.013*vz)
                m,n,o=middle
                wing=((m-vz*.0045,n,o+vx*.0045),(m+vz*.0045,n,o-vx*.0045))
                tip=(a+.026*vx,y+.039,b+.026*vz)
                mesh.triangle(((a,y,b),*wing),((.84,phase),(.90,phase),(.90,phase)),GRASS,'seed')
                mesh.triangle((wing[0],tip,wing[1]),((.90,phase),(.99,phase),(.90,phase)),GRASS,'seed')
    return mesh


def bake_land(source,out):
    """Only replace the turf cell. Dirt, wood, crowns and pond materials keep their pixels."""
    import numpy as np
    from PIL import Image,ImageDraw
    atlas=Image.open(source).convert('RGB')
    w,h=atlas.width//3,atlas.height//2
    noise=np.random.default_rng(718205)
    def field(size):
        raw=Image.fromarray(noise.integers(0,256,(size,size),dtype=np.uint8))
        return np.asarray(raw.resize((w,h),Image.Resampling.BICUBIC),dtype=float)/255-.5
    v=field(6)*17+field(30)*18+field(160)*11
    base=np.uint8(np.clip(np.array((78,105,52))+v[:,:,None],0,255))
    tile=Image.fromarray(base).resize((2*w,2*h))
    draw=ImageDraw.Draw(tile)
    rng=random.Random(718206)
    for _ in range(16500):
        x,z=rng.randrange(w),rng.randrange(h)
        angle=1.1*math.sin(x*.021)+.7*math.sin(z*.032)+rng.uniform(-1.7,1.7)
        sx,sz=math.cos(angle),math.sin(angle)
        length=rng.uniform(4,17); width=rng.uniform(.65,1.85)
        X,Z=x*2,z*2; mid=(X+sx*length*.55,Z+sz*length*.55)
        delta=rng.uniform(-22,23)
        colour=tuple(round(c+delta) for c in map(int,base[z,x]))
        draw.polygon(((X,Z),(mid[0]-sz*width,mid[1]+sx*width),
                      (X+sx*length-sz*1.3,Z+sz*length+sx*1.3),
                      (mid[0]+sz*width,mid[1]-sx*width)),fill=colour)
    atlas.paste(tile.resize((w,h),Image.Resampling.LANCZOS),(0,0))
    atlas.save(out)
