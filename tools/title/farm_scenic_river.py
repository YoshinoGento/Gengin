"""Geometry and footprint for the stream that joins the farm pond. Coordinates are world X/Z."""
import math
import random
import farm_tour_land as tour
import generate_title_landscape as landscape
import generate_title_grass as grass

INLET=(13,17)
COLUMNS=INLET[1]-INLET[0]
CONTROL=((-24,31,.56),(-20,26,.77),(-20.8,22,.66),(-18.1,18.5,.94),
         (-15.2,17.8,.78),(-14.2,14.5,1.03))
def sections():
    mouth=[tour.shore_point(i) for i in range(INLET[0],INLET[1]+1)]
    cx,_,cz=mouth[COLUMNS//2]
    controls=(*CONTROL,(cx,cz,math.dist(mouth[0],mouth[-1])*.5))
    centers=[]
    for i,(a,b) in enumerate(zip(controls,controls[1:])):
        prev,nxt=controls[max(i-1,0)],controls[min(i+2,len(controls)-1)]
        n=math.ceil(math.dist(a[:2],b[:2])/.68)
        for j in range(n):
            t=j/n
            centers.append(tuple(.5*(2*p+(q-o)*t+(2*o-5*p+4*q-r)*t*t+
                               (3*p-3*q-o+r)*t**3) for o,p,q,r in zip(prev,a,b,nxt)))
    centers.append(controls[-1])
    distances=[0.]
    for a,b in zip(centers,centers[1:]):
        distances.append(distances[-1]+math.dist(a[:2],b[:2]))
    rows=[]
    for i,((x,z,w),d) in enumerate(zip(centers,distances)):
        a,b=centers[max(0,i-1)],centers[min(i+1,len(centers)-1)]
        length=math.dist(a[:2],b[:2])
        nx,nz=(a[1]-b[1])/length,(b[0]-a[0])/length
        s=d-distances[-1]
        y=mouth[0][1]
        w*=1+.07*math.sin(d*1.48)
        points=[(x+w*nx*(1-2*j/COLUMNS),y,z+w*nz*(1-2*j/COLUMNS)) for j in range(COLUMNS+1)]
        if i==len(centers)-1: points=mouth
        rows.append((s,points))
    # Clearance follows the actual triangulated ground, not the analytical hill equation.
    for i in range(len(rows)-2,-1,-1):
        s,r=rows[i]
        sn,n=rows[i+1]
        y=max(max(grass.terrain_height(x,z) for x,_,z in r)+.019,n[2][1]+(sn-s)*.00085)
        rows[i]=(s,[(x,y,z) for x,_,z in r])
    return rows


def cobble(mesh,x,y,z,r,rng):
    a=rng.random()*math.tau
    contour=[(r*math.cos(a+j*math.tau/7)*rng.uniform(.8,1.1),
              r*.72*math.sin(a+j*math.tau/7)*rng.uniform(.8,1.1)) for j in range(7)]
    rim=[(x+dx,y-r*.17,z+dz) for dx,dz in contour]
    cap=[(x+dx*.72,y+r*rng.uniform(.32,.55),z+dz*.7) for dx,dz in contour]
    for j in range(7):
        k=(j+1)%7
        mesh.quad((rim[j],cap[j],cap[k],rim[k]),landscape.DIRT,'stream_stone')
        mesh.triangle((cap[j],(x,y+.58*r,z),cap[k]),((0,0),(.5,1),(1,0)),landscape.DIRT,'stream_stone')


def bank_data(rows):
    return [[r[0][0],r[0][2],r[-1][0],r[-1][2]] for _,r in rows]


def add_channel(land,pool,rows):
    if not 2<=len(rows)<=96:
        raise ValueError("Stream exceeds RiverFootprint capacity")
    rng=random.Random(4301)
    shoulders=[]
    toes=[]
    def surface(mesh,points,material,tag,uv):
        def normal_y(indices):
            a,b,c=(points[j] for j in indices)
            return (b[2]-a[2])*(c[0]-a[0])-(b[0]-a[0])*(c[2]-a[2])
        for pairs in (((0,1,2),(0,2,3)),((0,1,3),(1,2,3))):
            if normal_y(pairs[0])*normal_y(pairs[1])<=0: continue
            for face in pairs:
                if normal_y(face)<0: face=face[::-1]
                mesh.triangle(tuple(points[k] for k in face),tuple(uv[k] for k in face),material,tag)
            return
        raise ValueError(f'Folded {tag} near {points[0]}')
    def grass_uv(p):
        def mirror(t): return 1-abs(t%2-1)
        return mirror((p[0]+50)/5),mirror((p[2]+74)/5)
    for i,(s,row) in enumerate(rows):
        banks=[]
        damp=[]
        for j,side in ((0,1),(-1,-1)):
            p=row[j]
            x,y,z=p
            prev=rows[max(i-1,0)][1][j]
            nxt=rows[min(i+1,len(rows)-1)][1][j]
            length=math.dist(prev,nxt)
            dx,dz=side*(prev[2]-nxt[2])/length,side*(nxt[0]-prev[0])/length
            width=min(.45+.16*math.cos(s*1.6+side),.65*length)
            ox,oz=x+dx*width,z+dz*width
            if s>-1.9:
                adjacent=INLET[0]-1 if j==0 else INLET[1]+1
                sx,_,sz=tour.shore_point(adjacent)
                angle=adjacent*math.tau/40
                cx,cz,_,_=tour.POND
                k=1.052+.028*math.cos(3*angle-.8)+.009*math.sin(7*angle)
                mouth=rows[-1][1][j]
                blend=min(1,(s+1.9)/1.3)
                blend*=blend*(3-2*blend)
                ox+=(x+cx+(sx-cx)*k-mouth[0]-ox)*blend
                oz+=(z+cz+(sz-cz)*k-mouth[2]-oz)*blend
            banks.append((ox,grass.terrain_height(ox,oz)+.002,oz))
            toe=.16+.095*math.sin(1.3*s+side)+.025*math.cos(.54*s)
            toe_y=y+.008+.009*math.sin(s*1.7+side)**2 if i<len(rows)-1 else y+(banks[-1][1]-y)*toe
            damp.append((x+(ox-x)*toe,toe_y,z+(oz-z)*toe))
            if i and i<len(rows)-2 and rng.random()<.54:
                offset=rng.uniform(-.13,.17)
                size=rng.uniform(.065,.22)
                cobble(land,x+dx*offset,y,z+dz*offset,size,rng)
                if size>.14:
                    cobble(land,x+dx*offset+size*.92,y,z+dz*offset+size*.59,size*.55,rng)
            if i and i<len(rows)-2 and rng.random()<.53:
                for _ in range(rng.randint(4,9)):
                    u=rng.uniform(.27,.86)
                    xx=x+(ox-x)*u+rng.uniform(-.09,.09)
                    zz=z+(oz-z)*u+rng.uniform(-.09,.09)
                    yy=y+(banks[-1][1]-y)*u
                    w=rng.uniform(.009,.024)
                    land.triangle(((xx-w,yy-.012,zz),(xx+rng.uniform(-.07,.07),yy+rng.uniform(.09,.23),zz+.035),
                                   (xx+w,yy-.012,zz)),((0,0),(.55,1),(1,0)),landscape.FOLIAGE,'sedge')
        shoulders.append(banks)
        toes.append(damp)
    for i,((sa,a),(sb,b)) in enumerate(zip(rows,rows[1:])):
        for j in range(COLUMNS):
            u=3+2*j/COLUMNS
            v=3+2*(j+1)/COLUMNS
            pool.quad((a[j],b[j],b[j+1],a[j+1]),0,'stream',((u,sa),(u,sb),(v,sb),(v,sa)))
        for j,edge in enumerate((0,-1)):
            # Extend the water UV across the wet shore, but leave its outside edge walkable.
            wet_u,dry_u=(3.,2.65) if j==0 else (5.,5.35)
            surface(pool,(a[edge],b[edge],toes[i+1][j],toes[i][j]),landscape.DIRT,'wet_toe',
                    ((wet_u,sa),(wet_u,sb),(dry_u,sb),(dry_u,sa)))
            slope=(toes[i][j],toes[i+1][j],shoulders[i+1][j],shoulders[i][j])
            surface(land,slope,landscape.GRASS,'grassy_bank',tuple(map(grass_uv,slope)))
    head=rows[0][1]
    for x,y,z in head:
        cobble(land,x,y,z,.48+rng.random()*.23,rng)


def overlaps_grass(x,z,radius,rows):
    for (_,a),(_,b) in zip(rows,rows[1:]):
        p,q=a[2],b[2]
        dx,dz=q[0]-p[0],q[2]-p[2]
        t=max(0,min(1,((x-p[0])*dx+(z-p[2])*dz)/(dx*dx+dz*dz)))
        width=max(math.dist(a[0],p),math.dist(b[0],q),math.dist(a[-1],p),math.dist(b[-1],q))
        if math.hypot(x-p[0]-t*dx,z-p[2]-t*dz)<width+radius+.30:
            return True
    return False
