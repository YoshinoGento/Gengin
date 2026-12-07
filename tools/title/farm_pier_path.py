"""Authored, dry footpath. All scenery and texture work happens at bake time."""
import math
import random
import generate_title_landscape as land
from farm_tour_land import PIER_X, PIER_START, PIER_HALF
from generate_title_grass import terrain_height

CONTROL=((5.4,2.),(3.,1.72),(.1,1.62),(-3.,1.48),(-5.5,1.42),
         (-7.35,2.15),(-8.62,3.3),(-9.5,4.65),(PIER_X,5.7),(PIER_X,PIER_START))
# Cell boundaries on the unchanged 5-m landscape lattice. UVs address texel centres.
BOUNDS=(-15,10,-4,11)
WIDTH,HEIGHT=1600,960
CLEAR_HALF=.68


def make_line():
    pts=[]
    for i,(a,b) in enumerate(zip(CONTROL,CONTROL[1:])):
        c,d=CONTROL[max(0,i-1)],CONTROL[min(i+2,len(CONTROL)-1)]
        for j in range(6):
            t=j/6
            pts.append(tuple(.5*(2*p+(q-o)*t+(2*o-5*p+4*q-r)*t*t+(3*p-3*q-o+r)*t**3)
                             for o,p,q,r in zip(c,a,b,d)))
    return (*pts,CONTROL[-1])


LINE=make_line()


def segments():
    for (x,z),(xx,zz) in zip(LINE,LINE[1:]):
        yield x,z,xx-x,zz-z


def too_close(x,z,extent):
    limit=CLEAR_HALF+extent
    if not (PIER_X-limit<x<CONTROL[0][0]+limit and 1-limit<z<PIER_START+limit):
        return False
    for a,b,dx,dz in segments():
        t=max(0,min(1,((x-a)*dx+(z-b)*dz)/(dx*dx+dz*dz)))
        if (x-a-t*dx)**2+(z-b-t*dz)**2<limit*limit: return True
    return False


def split_ground(mesh):
    patch=land.Mesh()
    kept=[]
    left,right,near,far=BOUNDS
    for tri in mesh.triangles:
        pts=tri[0]
        if tri[-1]=='ground' and all(left<=x<=right and near<=z<=far for x,_,z in pts):
            uv=tuple(((.5+(x-left)/(right-left)*(WIDTH-1))/WIDTH,
                      (.5+(z-near)/(far-near)*(HEIGHT-1))/HEIGHT) for x,_,z in pts)
            patch.triangles.append((pts,uv,*tri[2:]))
        else:
            kept.append(tri)
    mesh.triangles=kept
    return patch


def append_verge(mesh):
    from farm_walk_foliage import rosette
    rng=random.Random(120587)
    lengths=[math.hypot(dx,dz) for _,_,dx,dz in segments()]
    total=sum(lengths)
    def sample(s,side):
        for (x,z,dx,dz),n in zip(segments(),lengths):
            if s<=n:
                return x+(dx*s-dz*side)/n,z+(dz*s+dx*side)/n
            s-=n
        raise ValueError("distance outside footpath")
    herb_rng=random.Random(11803)
    for sign in (-1,1):
        # Leave the worked plot, prop staging and the wet ramp clear of broad leaves.
        for s in (1.3,4.1,7.5,11.0,14.8):
            x,z=sample(s+herb_rng.uniform(-.25,.25),sign*herb_rng.uniform(.82,1.03))
            if -5.8<x<-3.9 and z>2.15: continue
            rosette(mesh,(x,terrain_height(x,z)+.004,z),herb_rng)
        s=.40+rng.random()*.31
        while s<total-.45:
            offset=rng.uniform(.53,1.02)
            x,z=sample(s,sign*offset)
            for _ in range(rng.randint(4,8)):
                xx,zz=x+rng.uniform(-.12,.12),z+rng.uniform(-.12,.12)
                # Keep the edge sparse at the board lip and around the existing hero leaf.
                if abs(xx-PIER_X)<PIER_HALF+.08 and zz>=PIER_START-.08: continue
                if -5.6<xx<-4.35 and 2.35<zz<3.25: continue
                y=terrain_height(xx,zz)
                h=rng.uniform(.055,.10)+(offset-.53)*rng.uniform(.13,.28)
                yaw=rng.uniform(0,math.tau); wx,wz=.018*math.cos(yaw),.018*math.sin(yaw)
                bend=2.0+8*h
                a,b=(xx-wx*.56,y,zz-wz*.56),(xx+wx*.56,y,zz+wz*.56)
                mid=(xx-wz*.58,y+h*.65,zz+wx*.58)
                c,d=(mid[0]-wx*.78,mid[1],mid[2]-wz*.78),(mid[0]+wx*.78,mid[1],mid[2]+wz*.78)
                tip=(xx-wz*bend,y+h,zz+wx*bend)
                mesh.quad((a,c,d,b),land.FOLIAGE,'path_grass',((.35,.36),(.36,.32),(.38,.32),(.37,.36)))
                mesh.triangle((c,tip,d),((.36,.32),(.36,.17),(.38,.32)),land.FOLIAGE,'path_grass')
            s+=rng.uniform(.22,.62)
        s=.8+rng.random()
        while s<total-.4:
            x,z=sample(s,sign*rng.uniform(.43,.76))
            for _ in range(rng.randint(1,3)):
                xx,zz=x+rng.uniform(-.12,.12),z+rng.uniform(-.12,.12)
                radius=rng.uniform(.045,.115); y=terrain_height(xx,zz)
                angle=rng.uniform(0,math.tau)
                rim=[(xx+radius*math.cos(angle+i*math.tau/6),y-.014,
                      zz+radius*.73*math.sin(angle+i*math.tau/6)) for i in range(6)]
                high=[(xx+(a-xx)*.65,y+radius*rng.uniform(.22,.40),zz+(c-zz)*.69) for a,_,c in rim]
                uv=((.24,.38),(.39,.42),(.32,.56))
                for i in range(6):
                    j=(i+1)%6
                    mesh.quad((rim[i],high[i],high[j],rim[j]),land.DIRT,'path_pebble')
                    mesh.triangle((high[i],(xx,y+radius*.45,zz),high[j]),uv,land.DIRT,'path_pebble')
            s+=rng.uniform(.95,2.45)


def bake_texture(atlas,out):
    import numpy as np
    from PIL import Image
    left,right,near,far=BOUNDS
    x=np.linspace(left,right,WIDTH,dtype=np.float32)[None,:]
    z=np.linspace(near,far,HEIGHT,dtype=np.float32)[:,None]
    dist=np.full((HEIGHT,WIDTH),np.inf,dtype=np.float32)
    for a,b,dx,dz in segments():
        t=np.clip(((x-a)*dx+(z-b)*dz)/(dx*dx+dz*dz),0,1)
        np.minimum(dist,(x-a-t*dx)**2+(z-b-t*dz)**2,out=dist)
    def noise(w,h,seed):
        rng=np.random.default_rng(seed)
        grid=Image.fromarray(rng.integers(0,256,(h,w),dtype=np.uint8))
        return np.asarray(grid.resize((WIDTH,HEIGHT),Image.Resampling.BICUBIC),dtype=np.float32)/255-.5
    broad=noise(27,16,91); grain=noise(470,280,95); turf=noise(115,70,94)
    edge=.61+.27*broad+.20*turf+.085*grain
    mask=np.clip((edge+.18-np.sqrt(dist))/.38,0,1)
    mask=mask*mask*(3-2*mask)*np.clip(.83+.37*broad+.26*turf,.52,.98)
    # Taper into the meadow at the start; stop under the first plank, not beside the deck.
    mask*=np.clip((CONTROL[0][0]+.22-x)/.90,0,1)*np.clip((PIER_START+.08-z)/.11,0,1)
    source=np.asarray(Image.open(atlas).convert('RGB'),dtype=np.float32)
    th,tw=source.shape[0]//2,source.shape[1]//3
    def mirror(t): return 1-np.abs(t%2-1)
    def tile(k,u,v):
        px=(k+.025+.95*u)*tw-.5; py=(.025+.95*v)*th-.5
        ix,iy=np.floor(px).astype(int),np.floor(py).astype(int)
        tx,ty=(px-ix)[...,None],(py-iy)[...,None]
        return (1-ty)*((1-tx)*source[iy,ix]+tx*source[iy,ix+1])+ty*((1-tx)*source[iy+1,ix]+tx*source[iy+1,ix+1])
    lawn=tile(0,mirror((x+50)/5),mirror((z+74)/5))
    soil=tile(1,mirror(x/2.7),mirror(z/2.7))*[.92,.88,.80]
    rgb=lawn+(soil-lawn)*mask[...,None]
    Image.fromarray(np.clip(np.rint(rgb),0,255).astype(np.uint8)).save(out)
