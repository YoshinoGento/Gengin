"""Original articulated road farmhands; metres in rig space, +Z toward the face."""
from math import cos, sin, exp, pi, tau
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT/'project/Resources/farm/farmer'
TEX = 1024
STRAW, BAND, BRASS, RED, SCARF, SKIN, HAIR, LEATHER, LINEN, INDIGO, DENIM, OLIVE, RUBBER, SOLE, ARM_SKIN, STITCH = range(16)
HIP, HIP_X, SHOULDER, SHOULDER_X, THIGH = .495, .052, .801, .132, .245
FACE_BASE, FACE_HEIGHT = .846, .167


def face_rect(i):
    return (8+340*i, 520, 332+340*i, 1015)


def arm_skin_tile(base):
    # Colour variation only: the shared atlas must not bake one sun direction into both arms.
    rng=np.random.default_rng(3201)
    y,x=np.mgrid[:128,:256]
    angle=((x-5)/245-.5)*tau
    h=1-(y-5)/117
    rear=(1-np.cos(angle))*.5
    elbow=np.exp(-((h-.535)/.085)**2)*rear
    forearm=np.exp(-((h-.31)/.21)**2)
    coarse=Image.fromarray(np.uint8(rng.uniform(0,255,(12,22)))).resize((256,128),Image.Resampling.BICUBIC)
    mottling=(np.asarray(coarse,dtype=float)/255-.5)*.085
    pigmentation=rng.normal(0,.018,x.shape)+mottling
    freckles=(rng.random(x.shape)<.023)*forearm*(.2+.8*rear)
    rgb=base*(1+pigmentation[...,None])
    rgb+=elbow[...,None]*np.array([4,-10,-10])-freckles[...,None]*np.array([20,23,18])
    return Image.fromarray(np.uint8(np.clip(rgb,0,255)))


def atlas():
    im=Image.new('RGB',(TEX,TEX))
    colors=[(186,144,80),(94,65,42),(179,132,64),(147,72,57),(134,62,46),
            (195,142,106),(71,57,48),(113,77,55),(204,187,148),(50,75,83),
            (64,85,89),(101,110,77),(79,81,66),(57,53,45),(142,140,120),(165,152,123)]
    rng=np.random.default_rng(1047)
    y,x=np.mgrid[:128,:256]
    for i,color in enumerate(colors):
        noise=rng.normal(0,.018,x.shape)
        if i in (LINEN,INDIGO,DENIM,OLIVE,RED,SCARF,STITCH):
            noise+=.048*np.sin(2.2*x+1.9*y)+.027*np.cos(y*2.5)+.030*np.cos(x*.10+np.sin(y*.046))
            if i==RED: noise-=.19*((x%57)<6)+.14*((y%46)<4)
        elif i==STRAW:
            noise+=.095*np.cos(y*1.1+.65*np.sin(x*1.4))+.035*np.sin(x*1.5)
        elif i==SKIN:
            noise*=.5
        elif i==LEATHER or i==RUBBER:
            noise+=.026*np.sin(x*.12+y*.08)+.025*np.cos(y*.067)
        tile=np.clip(np.array(color)*(1+noise[:,:,None]),0,255).astype('uint8')
        im.paste(Image.fromarray(tile),(i%4*256,i//4*128))
    im.paste(arm_skin_tile(np.array(colors[SKIN])),(ARM_SKIN%4*256,ARM_SKIN//4*128))
    source=np.asarray(Image.open(Path(__file__).with_name('farm_tour_face_source.png')).convert('RGB'),dtype=float)
    assert source.shape[:2]==(724,2172)
    for i,cx in enumerate((367,1085,1808)):
        l,top,r,b=face_rect(i)
        yy,xx=np.mgrid[:b-top+1,:r-l+1]
        t=1-yy/(b-top); a=(xx/(r-l)-.5)*tau
        width=np.interp(t,[0,.055,.17,.36,.55,.73,.88,1],[75,149,185,207,218,221,193,85])
        sx=np.rint(cx+width*np.sin(a)).astype(int)
        sy=np.rint(668-t*658).astype(int)
        face=source[sy,sx]
        front=np.clip((np.cos(a)+.12)/.50,0,1)
        # Extend the temples into hair and nape, never mirror the eyes onto the back.
        rear=np.clip(-np.cos(a),0,1)
        hairline=.60-.40*rear+.016*np.sin(13*a)
        hair=np.clip((t-hairline)*40,0,1)[...,None]
        back=(1-hair)*np.array(colors[SKIN])+hair*np.array([(75,68,59),(48,41,34),(58,46,36)][i])
        back*=1+rng.normal(0,.026,xx.shape)[:,:,None]
        skin=front[:,:,None]*face+(1-front[:,:,None])*back
        # Two-pixel gutters prevent skin bleeding onto a neighbour in the mip chain.
        patch=Image.fromarray(np.uint8(np.clip(skin,0,255)))
        im.paste(patch,(l,top)); im.paste(patch.crop((0,0,1,patch.height)).resize((3,patch.height)),(l-3,top))
        im.paste(patch.crop((patch.width-1,0,patch.width,patch.height)).resize((3,patch.height)),(r+1,top))
        for row,dest in [(0,top-3),(patch.height-1,b+1)]:
            im.paste(patch.crop((0,row,patch.width,row+1)).resize((patch.width,3)),(l,dest))
    im.save(OUT/'spectator_albedo.png',optimize=True)


def uv(material,u,v):
    if material>=16:
        x0,y0,x1,y1=face_rect(material-16)
    else:
        x0,y0=material%4*256+5,material//4*128+5
        x1,y1=x0+245,y0+117
    return ((x0+.5+(x1-x0)*u)/TEX,1-(y1+.5-(y1-y0)*v)/TEX)


class Mesh:
    def __init__(self):
        self.p=[]; self.n=[]; self.t=[]; self.f=[]
        self.uv_index={}

    def tex(self,material,u,v):
        key=(material,round(u,6),round(v,6))
        if key not in self.uv_index:
            self.t.append(uv(*key)); self.uv_index[key]=len(self.t)
        return self.uv_index[key]

    def face(self,points,mat):
        pts=np.array(points)
        n=np.cross(pts[1]-pts[0],pts[2]-pts[0]); n/=np.linalg.norm(n)
        base=len(self.p); self.p.extend(pts); self.n.extend([n]*len(pts))
        coords=[(0,0),(1,0),(1,1),(0,1)]
        self.f.append([(base+j+1,self.tex(mat,*coords[j]),base+j+1) for j in range(len(pts))])

    def rings(self,rows,material,sides=20,deform=None):
        # Rows can shift the centre to trace a limb or anatomical profile.
        phi=np.linspace(-pi,pi,sides,endpoint=False)
        verts=[]
        for y,rx,rz,cz,*cx in rows:
            ring=[]
            for a in phi:
                pt=((cx[0] if cx else 0)+rx*sin(a),y,cz+rz*cos(a))
                ring.append(deform(pt,a) if deform else pt)
            verts.append(ring)
        verts=np.asarray(verts)
        around=np.roll(verts,-1,axis=1)-np.roll(verts,1,axis=1)
        up=np.gradient(verts,axis=0)
        ns=np.cross(around,up); ns/=np.linalg.norm(ns,axis=2,keepdims=True)
        base=len(self.p)
        self.p.extend(verts.reshape(-1,3)); self.n.extend(ns.reshape(-1,3))
        span=rows[-1][0]-rows[0][0]
        for k in range(len(rows)-1):
            for j in range(sides):
                c=material(k,phi[j]+pi/sides) if callable(material) else material
                face=[]
                for h,s in ((k,j),(k,j+1),(k+1,j+1),(k+1,j)):
                    idx=base+h*sides+s%sides+1
                    face.append((idx,self.tex(c,s/sides,(rows[h][0]-rows[0][0])/span),idx))
                self.f.append(face)
        for k,direction,band in [(0,-1,0),(-1,1,len(rows)-2)]:
            row=verts[k]; c=material(band,0) if callable(material) else material
            center=row.mean(axis=0)
            for j in range(sides):
                a,b=row[j],row[(j+1)%sides]
                self.face([center,a,b] if direction==1 else [center,b,a],c)

    def obj_lines(self):
        rows=['# Original rig-space sculpt. Material/face UVs in spectator_albedo.png.']
        for x,y,z in self.p: rows.append(f'v {-x:.6f} {y:.6f} {z:.6f}')
        for u,v in self.t: rows.append(f'vt {u:.7f} {v:.7f}')
        for x,y,z in self.n: rows.append(f'vn {-x:.7f} {y:.7f} {z:.7f}')
        rows+=['f '+' '.join(f'{i}/{t}/{n}' for i,t,n in reversed(face)) for face in self.f]
        return rows

    def save(self,name):
        (OUT/(name+'.obj')).write_text('\n'.join(self.obj_lines())+'\n',encoding='ascii')


def ellipse(m,base,height,rx,rz,cx,cz,mat,sides=12,deform=None):
    m.rings([(base+height*t,rx*w,rz*w,cz,cx) for t,w in ((0,.17),(.13,.70),(.46,1),(.77,.86),(1,.19))],mat,sides,deform)


def head(m,index):
    profiles=[(0,.017,.027,.018),(.045,.030,.037,.014),(.12,.044,.044,.009),
              (.24,.051,.051,.004),(.36,.056,.058,0),(.52,.060,.063,-.002),
              (.69,.061,.066,-.005),(.81,.058,.062,-.008),(.93,.047,.050,-.009),(1,.022,.025,-.010)]
    ts,ws,ds,zs=np.array(profiles).T
    rows=[]
    for t in sorted(set(ts)|{.095,.20,.28,.33,.39,.45,.49,.575,.62,.77}):
        w=np.interp(t,ts,ws)*[1,1.025,1.055][index]
        rows.append((FACE_BASE+FACE_HEIGHT*t,w,np.interp(t,ts,ds),np.interp(t,ts,zs)))
    def face(pt,a):
        x,y,z=pt; t=(y-FACE_BASE)/FACE_HEIGHT
        if cos(a)<=0: return pt
        def bump(cx,cy,wx,wy): return exp(-((x-cx)/wx)**2-((t-cy)/wy)**2)
        nose=.020*bump(0,.36,.012,.075)+.012*bump(0,.48,.009,.19)
        side=1 if x>=0 else -1
        brows=.0040*bump(side*.025,.60,.025,.046)-.007*bump(side*.026,.53,.015,.045)
        cheek=.006*bump(side*.034,.413,.017,.08)
        lips=.005*bump(0,.221,.022,.042)+.006*bump(0,.095,.026,.08)
        return x,y,z+cos(a)*(nose+brows+cheek+lips)
    m.rings(rows,16+index,32,face)
    for sign in (-1,1):
        ellipse(m,.908,.047,.010,.014,sign*.058,-.004,SKIN,10)
    m.rings([(.788,.048,.042,-.006),(.826,.039,.039,-.004),(.852,.035,.035,.001),
             (.879,.041,.037,.003)],SKIN,16)


def torso(m,i):
    cloth=(INDIGO,RED,OLIVE)[i]; breadth=(1,1.055,.975)[i]
    rows=[(.458,.051,.046,-.004),(.495,.090,.067,-.004),(.524,.095,.064,0),(.546,.092,.062,0),
          (.557,.087,.060,0),(.566,.089,.063,.001),(.578,.087,.060,.001),(.595,.090,.064,.001),
          (.617,.095,.067,0),(.645,.102,.072,0),(.681,.114,.081,-.001),(.725,.127,.087,-.004),
          (.754,.135,.085,-.005),(.782,.151,.075,-.007),(.802,.141,.062,-.008),
          (.818,.105,.052,-.008),(.833,.051,.040,-.004)]
    rows=[(y,w*breadth,d,z) for y,w,d,z in rows]
    def folds(pt,a):
        x,y,z=pt
        w=exp(-((y-.612)/.063)**2)
        wrinkle=.0037*w*sin(110*y+2.8*sin(a)+.7*cos(2*a))
        # The shirt bridges the sternum; only the broad underlying masses show.
        ax=abs(x)
        def mound(y0,dy,x0,dx):
            return exp(-((y-y0)/dy)**2-((ax-x0)/dx)**2)
        chest=.014*mound(.749+.11*ax,.041,.061,.052)-.003*mound(.723,.052,0,.017)
        scapula=.007*mound(.761,.046,.068,.045)
        lat=.005*mound(.699,.061,.094,.043)
        return (x+(wrinkle+lat)*sin(a),y,
                z+wrinkle*cos(a)+chest*max(0,cos(a))-scapula*max(0,-cos(a)))
    def fabric(k,a):
        if k<3: return DENIM
        if k==3: return LEATHER
        if i==0:
            y,w,_,_=rows[k]
            if y<.645 or (y<.725 and cos(a)>0 and abs(w*sin(a))<.070): return DENIM
            return LINEN
        return cloth
    m.rings(rows,fabric,24,folds)
    def surface_z(x,y):
        yy,ww,dd,zz=np.array(rows).T; w=np.interp(y,yy,ww)
        a=np.arcsin(np.clip(x/w,-1,1))
        return folds((x,y,np.interp(y,yy,zz)+np.interp(y,yy,dd)*cos(a)),a)[2]
    # Garment panels follow the chest curvature; the upper border stands off the shirt.
    def panel(points,color,offset=.002):
        pts=[(x,y,surface_z(x,y)+offset) for x,y in points]
        m.face(pts if np.cross(np.subtract(pts[1],pts[0]),np.subtract(pts[2],pts[0]))[2]>0 else pts[::-1],color)
    if i==0:
        for side in (-1,1):
            for y,h in ((.698,.736),(.736,.775),(.775,.81)):
                panel([(side*.048,y),(side*.065,y),(side*.067,h),(side*.051,h)],DENIM,.006)
            ellipse(m,.702,.012,.005,.003,side*.058,surface_z(side*.058,.708)+.008,BRASS,8)
    else:
        for sign in (-1,1):
            panel([(sign*.008,.786),(sign*.032,.821),(sign*.066,.792),(sign*.044,.765)],cloth,.006)
        for y in (.614,.656,.699,.743,.781):
            ellipse(m,y,.007,.0035,.002,0,surface_z(0,y)+.002,BAND,6)
    mid=.0 if i==0 else .064
    panel([(mid-.027,.666),(mid,.655),(mid+.027,.666),(mid+.026,.710)],cloth,.007)
    panel([(mid-.027,.666),(mid+.026,.710),(mid-.025,.710)],cloth,.007)
    panel([(mid-.025,.700),(mid+.026,.700),(mid+.026,.708),(mid-.025,.708)],DENIM if i==0 else cloth,.009)
    panel([(-.013,.546),(.013,.546),(.013,.557),(-.013,.557)],BRASS,.004)


def hat(m,i):
    if i==0:
        def curl(pt,a):
            x,y,z=pt
            return x,y+.013*(sin(a)**2)*min(1,(abs(x)/.13)**2)-.005*max(0,cos(a)),z
        m.rings([(.971,.130,.118,.002),(.975,.132,.120,.002),(.980,.102,.092,0),
                 (.985,.076,.074,0),(.996,.073,.072,-.001),(1.009,.072,.070,-.003),
                 (1.037,.065,.060,-.005),(1.045,.047,.051,-.005)],lambda k,a:BAND if k in (3,4) else STRAW,24,curl)
    elif i==1:
        m.rings([(.953,.062,.066,-.004),(.958,.064,.069,-.004),(.969,.064,.070,-.004),
                 (.976,.062,.068,-.005)],SCARF,28,lambda p,a:(p[0],p[1]-.005*sin(a),p[2]))
        ellipse(m,.939,.034,.016,.014,.052,-.046,RED)
        ellipse(m,.914,.038,.010,.009,.054,-.050,SCARF)
    else:
        m.rings([(.961,.065,.068,-.003),(.968,.067,.070,-.003),(.990,.063,.068,-.005),
                 (1.010,.053,.057,-.007),(1.025,.028,.034,-.006),(1.029,.009,.010,-.006)],lambda k,a:INDIGO if k==0 else OLIVE,28)
        m.rings([(.966,.060,.043,.056),(.970,.063,.045,.055),(.974,.052,.039,.051)],
                OLIVE,24,lambda p,a:(p[0],p[1]-.010*max(0,cos(a)),p[2]))


def arm(m,side,raised=False):
    rows=[(-.361,.016,.024,.033),(-.350,.020,.029,.032),(-.325,.024,.030,.030),
          (-.311,.021,.025,.026),(-.300,.017,.020,.022),(-.282,.019,.022,.020),
          (-.257,.023,.025,.013),(-.226,.028,.029,.004),(-.203,.030,.031,-.004),
          (-.178,.028,.027,-.011),(-.157,.025,.025,-.010),(-.134,.030,.029,-.003),
          (-.106,.035,.035,.002),(-.077,.037,.038,.001),(-.063,.037,.038,0),
          (-.057,.043,.043,0),(-.047,.043,.043,0),(-.043,.040,.041,0),
          (-.018,.043,.047,-.003),(.007,.041,.042,-.002),(.026,.031,.034,0),(.035,.016,.020,0)]
    # Inward thumb and a curled bank of fingers; the opposing hands are mirrored.
    def shoulder(y):
        return min(1,max(0,(y+.031)/.066))

    def pose(pt,a):
        if not raised: return pt
        x,y,z=pt
        # Blend rotation through the elbow crease; fingers rotate rigidly below it.
        elbow_y,elbow_z=-.160,-.009
        t=min(1,max(0,(elbow_y+.040-y)/.080))
        angle=-.94*t*t*(3-2*t)
        dy,dz=y-elbow_y,z-elbow_z
        return x,elbow_y+cos(angle)*dy-sin(angle)*dz,elbow_z+sin(angle)*dy+cos(angle)*dz

    def relief(pt,a):
        x,y,z=pt
        # Peaks lie on different sides of the limb; a uniform bulge reads as a bead.
        lateral=side*a
        def belly(y0,length,direction,focus):
            return exp(-((y-y0)/length)**2+focus*(cos(lateral-direction)-1))
        deltoid=.009*belly(-.027,.050,1.50,2.2)
        biceps=(.018 if raised else .012)*belly(-.095 if raised else -.108,.040,-.26,2.8)
        triceps=.012*belly(-.081,.060,2.80,2.0)
        brachialis=.006*belly(-.127,.033,1.48,3.4)
        elbow_tip=.006*belly(-.157,.020,3.04,3.2)
        # Trace the oblique forearm ridge toward the thumb, rather than a second biceps.
        ridge_angle=1.25+6.0*(y+.19)
        forearm=.011*belly(-.204,.056,ridge_angle,3.1)+.007*belly(-.221,.049,-.70,2.8)
        radius=deltoid+biceps+triceps+brachialis+elbow_tip+forearm
        return pose((x+radius*sin(a),y,z+radius*cos(a)),a)

    m.rings([(y-.014*shoulder(y),x,z,f,side*(.008+.006*sin(-y*13)-.034*shoulder(y))) for y,x,z,f in rows],
            lambda k,a:ARM_SKIN if k<14 else STITCH if k==15 else LINEN,12,relief)
    for j in range(4):
        ellipse(m,-.372+.0025*abs(j-1),.033,.009,.007,side*.011,.012+j*.012,SKIN,6,pose)
    ellipse(m,-.350,.039,.009,.011,-side*.012,.046,SKIN,8,pose)


def legs():
    m=Mesh()
    m.rings([(-.262,.032,.037,.004),(-.242,.036,.044,.003),(-.222,.038,.045,.006),
             (-.211,.038,.044,.002),(-.194,.042,.047,.001),(-.165,.043,.049,.002),
             (-.125,.048,.057,.001),(-.075,.055,.065,-.002),(-.024,.060,.066,-.005),
             (.019,.054,.063,-.004),(.037,.047,.052,-.003)],DENIM,14,
             lambda p,a:(p[0],p[1]+.006*sin(a)*exp(-((p[1]+.215)/.038)**2),p[2]))
    m.save('spectator_thigh')
    m=Mesh()
    m.rings([(-.250,.035,.072,.028),(-.245,.038,.075,.028),(-.235,.040,.076,.028),
             (-.226,.040,.075,.027),(-.216,.037,.068,.020),(-.202,.034,.055,.014),
             (-.184,.030,.039,.004),(-.159,.029,.032,0),(-.133,.031,.034,-.004),
             (-.099,.036,.040,-.006),(-.080,.038,.040,-.006),(-.076,.039,.041,-.005),
             (-.069,.038,.040,-.005),(-.063,.032,.036,-.003),(-.044,.034,.041,-.001),
             (-.023,.036,.041,.003),(.015,.033,.038,.004)],
            lambda k,a:SOLE if k<2 or k==10 else RUBBER if k<12 else DENIM,14)
    m.save('spectator_boot')


def build():
    atlas()
    header=ROOT/'project/application/farm/data/FarmTourRig.h'
    header.write_text('#pragma once\n// Baked with the road meshes and static stage poses.\nnamespace farm::tour::rig {\n'
                      + ''.join(f'inline constexpr float {key}={value:.3f}f;\n' for key,value in
                                [('hip',HIP),('hipX',HIP_X),('shoulder',SHOULDER),('shoulderX',SHOULDER_X),('thighLength',THIGH)])
                      + '}\n',encoding='ascii')
    for i in range(3):
        m=Mesh(); torso(m,i); head(m,i); hat(m,i); m.save(f'spectator_{i}')
    for name,side in [('spectator_arm',-1),('spectator_arm_right',1)]:
        m=Mesh(); arm(m,side); m.save(name)
    legs()
