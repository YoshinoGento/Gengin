"""Original arrival props/scenery; reuse the existing countryside OBJ export contract."""
from pathlib import Path
import argparse
import json
import math
import random
import struct
import tempfile
import wave
import generate_title_landscape as landscape
import generate_title_grass as grass
import farm_tour_land as tour
import farm_scenic_river as river
import farm_pier_path as trail
import farm_walk_foliage as foliage
import farm_meadow

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "project/Resources/farm/arrival"
Mesh = landscape.Mesh
TREE_POSITIONS = ((-13,22),(-22,36),(6,30),(18,25),(28,42))
GRASS_SEED = 71893
SHADOW_PATCHES = 60
GRASS_BOUNDS = (-40,40,-24,56)
GRASS_JITTER = .06
GRASS_SCALE = (.95,1.05)
# Runtime plot, two-track road, tool bench and close-up leaf, before wind/patch expansion.
PLOT_KEEPOUT = (-4,4,3.2,12.8)  # Maximum 5x6 farm plus a walking margin.
GRASS_KEEPOUTS = (PLOT_KEEPOUT,(7.1,8.95,-15,24),
                 (-5.65,-3.60,6.5,7.7),(-5.6,-4.35,2.35,3.25))


def build_grass_layout(rows=None):
    rows=river.sections() if rows is None else rows
    rng = random.Random(GRASS_SEED)
    patches = []
    cells = {}
    x0,x1,z0,z1 = GRASS_BOUNDS
    for zi in range(int((z1-z0)/grass.PATCH_SPACING)+1):
        for xi in range(int((x1-x0)/grass.PATCH_SPACING)+1):
            x = x0+xi*grass.PATCH_SPACING+rng.uniform(-GRASS_JITTER,GRASS_JITTER)
            z = z0+zi*grass.PATCH_SPACING+rng.uniform(-GRASS_JITTER,GRASS_JITTER)
            scale = rng.uniform(*GRASS_SCALE)
            west_core = -30.1<=x<=-14.9 and -14.1<=z<=46.1
            if not west_core and (abs(x)>33+3.4*math.sin(z*.19)+2.1*math.sin(z*.41) or
                                  z < -17+3.6*math.sin(x*.13) or z>49+3.8*math.cos(x*.22)):
                continue
            extent = (scale*(grass.PATCH_RADIUS+grass.MAX_LEAN+grass.MAX_WIDTH/2)
                      +grass.MAX_WIND*(grass.MAX_HEIGHT*scale)**2/grass.BEND_HEIGHT)
            if trail.too_close(x,z,extent) or tour.in_scenic_gap(x,z,extent) or river.overlaps_grass(x,z,extent,rows) or any(x+extent >= a and x-extent <= b and z+extent >= c and z-extent <= d
                   for a,b,c,d in GRASS_KEEPOUTS):
                continue
            patches.append({"position":[x,grass.terrain_height(x,z),z],"scale":scale,
                            "yaw":((xi+3*zi+xi*zi)%4)*math.pi/2,"tint":foliage.meadow_tint(x,z)})
            cells[xi,zi]=patches[-1]
    for (xi,zi),patch in cells.items():
        patch['exposedEdges']=sum(bit for dx,dz,bit in ((-1,0,1),(1,0,2),(0,-1,4),(0,1,8))
                                  if (xi+dx,zi+dz) not in cells)
    patches.sort(key=lambda p: math.hypot(p["position"][0],p["position"][2]-8))
    if not 0 < len(patches) <= grass.MAX_PATCHES:
        raise ValueError("Arrival grass instance budget exceeded")
    return {"version":1,"shadowCount":min(SHADOW_PATCHES,len(patches)),"patches":patches}


def write_asset_json(path,text):
    # Readers may still hold the previous asset; never truncate its backing file in place.
    with tempfile.NamedTemporaryFile(mode='w',encoding='ascii',dir=path.parent,delete=False) as out:
        temp=Path(out.name)
        out.write(text)
    try:
        temp.replace(path)
    finally:
        temp.unlink(missing_ok=True)


def save_grass():
    layout = build_grass_layout()
    farm_meadow.bake_land(ROOT/'project/Resources/title/countryside_atlas.png',OUT/'meadow_land.png')
    trail.bake_texture(OUT/'meadow_land.png',OUT/'pier_path.png')
    for far,name in ((False,'meadow_near'),(True,'meadow_far')):
        save(farm_meadow.build(far),name,raw_uv=True,indexed=True)
    write_asset_json(OUT/"grass_layout.json",json.dumps(layout))
    return len(layout["patches"])


def save(mesh, name, raw_uv=False, out=OUT, indexed=False):
    lines = ["# Original geometry: tools/title/generate_farm_arrival.py", "s off"]
    tables=({}, {}, {}) if indexed else None
    faces=[]
    def intern(table,line):
        if line not in table:
            table[line]=len(table)+1
            lines.append(line)
        return table[line]
    for points, uv, normal, material, _ in mesh.triangles:
        face=[]
        n=f"vn {-normal[0]:.6f} {normal[1]:.6f} {normal[2]:.6f}"
        for i in (0, 2, 1):
            p = points[i]
            position=f"v {-p[0]:.6f} {p[1]:.6f} {p[2]:.6f}"
            u, v = uv[i]
            if not raw_uv:
                u = (material % 3 + .025 + u * .95) / 3
                v = (material // 3 + .025 + v * .95) / 2
            texcoord=f"vt {u:.6f} {1-v:.6f}"
            if tables is None:
                lines.extend((position,texcoord))
            else:
                face.append('/'.join(str(intern(t,line)) for t,line in zip(tables,(position,texcoord,n))))
        if tables is None:
            lines.append(n)
        else:
            faces.append("f "+" ".join(face))
    if tables is None:
        for i in range(len(mesh.triangles)):
            lines.append("f " + " ".join(f"{3*i+j+1}/{3*i+j+1}/{i+1}" for j in range(3)))
    else:
        lines.extend(faces)
    (out / (name + ".obj")).write_text("\n".join(lines) + "\n", encoding="ascii")
    return len(mesh.triangles)


def cylinder(mesh, start, end, radius, material, section, segments=12):
    direction = tuple(end[i]-start[i] for i in range(3))
    length = math.sqrt(sum(v*v for v in direction))
    axis = tuple(v/length for v in direction)
    helper = (1,0,0) if abs(axis[0]) < .8 else (0,1,0)
    cross = lambda a,b: (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])
    u = cross(axis,helper)
    norm = math.sqrt(sum(v*v for v in u))
    u = tuple(v/norm for v in u)
    v = cross(axis,u)
    def ring(center, i):
        a = math.tau*i/segments
        return tuple(center[j]+radius*(u[j]*math.cos(a)+v[j]*math.sin(a)) for j in range(3))
    for i in range(segments):
        mesh.quad((ring(start,i),ring(end,i),ring(end,i+1),ring(start,i+1)),material,section)
        mesh.triangle((start,ring(start,i+1),ring(start,i)),((.5,.5),(0,0),(1,1)),material,section)
        mesh.triangle((end,ring(end,i),ring(end,i+1)),((.5,.5),(0,0),(1,1)),material,section)


def build_scenery(crowns=None, water_out=None, rows=None):
    mesh = Mesh()
    mesh.ground()
    tour.horizon(mesh)
    # Below all legal terrain levels (minimum=0); replaces only the flat ground draw.
    mesh.rectangle(*PLOT_KEEPOUT,-.225,landscape.DIRT,"under_plot",2)
    rows=river.sections() if rows is None else rows
    water=tour.shoreline(mesh,river.INLET)
    tour.pier(mesh)
    if water_out is not None:
        water_out.append(water)
    for index,(x,z) in enumerate(TREE_POSITIONS):
        crown = Mesh()
        pivot = foliage.tree(mesh,crown,x,z,20261041+index)
        if crowns is not None:
            crowns.append((pivot,crown))
    river.add_channel(mesh,water,rows)
    trail.append_verge(mesh)
    return mesh


def save_scenery():
    tour.bake_roads(save,ROOT)
    crowns = []
    water=[]
    rows=river.sections()
    scenery=build_scenery(crowns,water,rows)
    patch=trail.split_ground(scenery)
    counts = {"scenery":save(scenery,"scenery"),"pier_path":save(patch,"pier_path",True),
              "tour_pool":save(water[0],"tour_pool",raw_uv=True)}
    for route in range(2):
        counts[f'tour_road_{route}']=6*((tour.NORTH-tour.SOUTH)//tour.STEP)
    for i,(_,mesh) in enumerate(crowns):
        name = f"crown_{i}"
        counts[name] = save(mesh,name,indexed=True)
    return counts,[p for p,_ in crowns],river.bank_data(rows)


def closed_rings(mesh,rings,material,section):
    n=len(rings[0])
    for a,b in zip(rings,rings[1:]):
        for i in range(n):
            j=(i+1)%n
            mesh.quad((a[i],b[i],b[j],a[j]),material,section)
    for ring,reverse in ((rings[0],False),(rings[-1],True)):
        center=tuple(sum(p[k] for p in ring)/n for k in range(3))
        for i in range(n):
            a,b=ring[i],ring[(i+1)%n]
            mesh.triangle((center,b,a) if reverse else (center,a,b),
                          ((.5,.5),(0,0),(1,1)),material,section)


def bent_pipe(mesh,profile,sides,section):
    rings=[]
    for i,(x,y,z,r) in enumerate(profile):
        a,b=profile[max(0,i-1)],profile[min(i+1,len(profile)-1)]
        dx,dy=b[0]-a[0],b[1]-a[1]
        length=math.hypot(dx,dy)
        rings.append([(x+r*dy/length*math.cos(t),y-r*dx/length*math.cos(t),z+r*math.sin(t))
                      for t in (j*math.tau/sides for j in range(sides))])
    closed_rings(mesh,rings,0,section)


def tool_models():
    wood,metal=Mesh(),Mesh()
    for z in (-.266,0,.266):
        wood.box(0,.075,z,.85,.065,.129,landscape.WOOD,"bench_board")
    for x in (-.68,.68):
        wood.box(x,.002,0,.061,.041,.38,landscape.WOOD,"crossrail")
        for z in (-.26,.26):
            wood.box(x,-.105,z,.052,.116,.052,landscape.WOOD,"leg")
    cylinder(wood,(-.68,.212,-.24),(-.68,1.26,.07),.030,landscape.WOOD,"hoe_handle")
    cylinder(metal,(-.68,.208,-.246),(-.68,.331,-.206),.041,0,"socket")
    # A slightly dished blade widens toward its thin cutting edge.
    blade=[]
    for z,y,w,t in [(-.22,.207,.060,.016),(-.30,.175,.133,.015),(-.385,.145,.178,.005)]:
        dish=t*.6
        blade.append([(-.68-w,y+t,z),(-.68,y+t-dish,z),(-.68+w,y+t,z),
                      (-.68+w,y-t,z),(-.68,y-t-dish,z),(-.68-w,y-t,z)])
    closed_rings(metal,[list(reversed(r)) for r in blade],0,"hoe_blade")
    # Rolled upper lip returns into a recessed opening instead of a closed cylindrical lid.
    can=[]
    for y,rx,rz in [(.149,.207,.151),(.169,.240,.171),(.196,.239,.170),(.425,.217,.153),
                    (.467,.187,.135),(.476,.192,.138),(.476,.166,.114),(.413,.163,.110)]:
        can.append([(.35+rx*math.cos(j*math.tau/18),y,.03+rz*math.sin(j*math.tau/18)) for j in range(18)])
    closed_rings(metal,can,0,"watering_can")
    bent_pipe(metal,[(.506,.245,.03,.074),(.622,.263,.03,.065),(.730,.346,.03,.050),
                     (.842,.461,.03,.038),(.901,.495,.03,.034),(.944,.527,.03,.083),
                     (.954,.535,.03,.078)],12,"spout_and_rose")
    arc=[(.35+.160*math.cos(a),.45+.204*math.sin(a),.03,.016)
         for a in (math.pi*i/12 for i in range(13))]
    bent_pipe(metal,arc,8,"bail")
    return wood,metal


def save_hand_can(metal):
    hand = Mesh()
    for points, uv, normal, material, section in metal.triangles:
        if section in ("watering_can", "spout_and_rose", "bail"):
            local = tuple((x-.35, y-.315, z-.03) for x,y,z in points)
            hand.triangles.append((local, uv, normal, material, section))
    return save(hand, "hand_can", True)


def save_hand_hoe(wood, metal):
    # Share a grip pivot; the lower centre of the cutting lip lands at (-.385,-.883,0).
    for source, sections, name in ((wood, ("hoe_handle",), "hoe_handle"),
                                   (metal, ("hoe_blade", "socket"), "hoe_blade")):
        hand = Mesh()
        for points, uv, (nx,ny,nz), material, section in source.triangles:
            if section in sections:
                local = tuple((z, y-1.02, -(x+.68)) for x,y,z in points)
                hand.triangles.append((local, uv, (nz,ny,-nx), material, section))
        save(hand, name, True)


def save_tools():
    wood,metal=tool_models()
    save_hand_can(metal)
    save_hand_hoe(wood,metal)
    return {"tools_wood":save(wood,"tools_wood"),"tools_metal":save(metal,"tools_metal",True)}


def build():
    OUT.mkdir(parents=True, exist_ok=True)
    counts,pivots,banks = save_scenery()

    leaf = Mesh()
    # All blades grow upward from one rooted clump. The hero tip droops without folding back in X.
    def blade(height, reach, yaw, root=(0,0,0), hero=False):
        def section(t, side):
            x=reach*t**1.6
            y=height*(3*t-2*t*t if hero else 1.55*t-.55*t*t)
            width=max(.0005,(.018+.032*math.sin(math.pi*t))*(1-t))
            # A curve-normal ribbon keeps its width and winding through the drooping tip.
            dx=1.6*reach*t**.6
            dy=height*(3-4*t if hero else 1.55-1.1*t)
            length=math.hypot(dx,dy)
            x+=side*width*dy/length
            y-=side*width*dx/length
            return (root[0]+x*math.cos(yaw),root[1]+y,root[2]+x*math.sin(yaw))
        for i in range(16):
            a,b=i/16,(i+1)/16
            leaf.quad((section(a,-1),section(b,-1),section(b,1),section(a,1)),landscape.FOLIAGE,"blade")
    blade(.8,.64,0,hero=True)
    for height,reach,yaw in ((.46,.22,1.7),(.58,.27,2.7),(.38,.31,3.8),(.51,.20,4.8),(.32,.22,5.6)):
        blade(height,reach,yaw)
    counts["leaf"] = save(leaf,"leaf")

    drop = Mesh()
    rings=((-1,.05),(-.75,.65),(-.25,1),(.25,.90),(.7,.52),(1.35,.025))
    for (ya,ra),(yb,rb) in zip(rings,rings[1:]):
        def p(y,r,i):
            a=math.tau*i/20
            return (r*math.cos(a),y,r*math.sin(a))
        for i in range(20):
            drop.quad((p(ya,ra,i),p(yb,rb,i),p(yb,rb,i+1),p(ya,ra,i+1)),0,"dew")
    counts["drop"]=save(drop,"drop",True)
    wet=Mesh()
    for i in range(32):
        a,b=math.tau*i/32,math.tau*(i+1)/32
        wet.triangle(((0,0,0),(math.cos(a),0,math.sin(a)),(math.cos(b),0,math.sin(b))),
                     ((.5,.5),(0,0),(1,1)),0,"wet")
    counts["wet"]=save(wet,"wet",True)

    counts.update(save_tools())
    for name,slot in (("packet_carrot",1),("packet_tomato",0),("packet_pumpkin",1)):
        packet=Mesh()
        packet.quad(((-.14,0,0),(-.14,.38,0),(.14,.38,0),(.14,0,0)),0,"packet",
                    ((slot*.5,1),(slot*.5,0),((slot+1)*.5,0),((slot+1)*.5,1)))
        counts[name]=save(packet,name,True)

    grass_count = save_grass()
    # Authored, quiet damp impact: no external sound acquisition or redistribution.
    rate=48000
    noise=random.Random(32)
    samples=[]
    for i in range(int(.28*rate)):
        t=i/rate
        envelope=(1-math.exp(-t*900))*math.exp(-t*35)
        value=.18*envelope*(.65*math.sin(math.tau*(740*t-650*t*t))+.35*noise.uniform(-1,1))
        samples.append(struct.pack('<h',int(max(-1,min(1,value))*32767)))
    with wave.open(str(OUT/"dew.wav"),'wb') as audio:
        audio.setparams((1,2,rate,0,'NONE','not compressed'))
        audio.writeframes(b''.join(samples))
    with wave.open(str(ROOT/'project/Resources/title/audio/morning.wav'),'rb') as source:
        with wave.open(str(OUT/'morning.wav'),'wb') as target:
            target.setparams(source.getparams())
            target.writeframes(source.readframes(source.getframerate()*16))
    (OUT/"manifest.json").write_text(json.dumps({"triangles":counts,"crownPivots":pivots,"grassInstances":grass_count,"riverBanks":banks,
        "plotKeepout":PLOT_KEEPOUT,"authorship":"Original procedural geometry and impact sound; existing project countryside/packet textures and grass models reused."},indent=2)+'\n',encoding="ascii")
    print(json.dumps(counts),grass_count,"grass instances")


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--scenery-only', action='store_true')
    group.add_argument('--grass-only', action='store_true')
    group.add_argument('--tools-only', action='store_true')
    args = parser.parse_args()
    if args.scenery_only:
        counts,pivots,banks = save_scenery()
        path = OUT/'manifest.json'
        manifest = json.loads(path.read_text(encoding='ascii'))
        manifest['triangles'].update(counts)
        manifest['crownPivots'] = pivots
        manifest['plotKeepout'] = PLOT_KEEPOUT
        manifest.update(riverBanks=banks,grassInstances=save_grass())
        write_asset_json(path,json.dumps(manifest,indent=2)+'\n')
        print(f'PASS arrival scenery: {counts}')
    elif args.tools_only:
        path=OUT/'manifest.json'
        manifest=json.loads(path.read_text(encoding='ascii'))
        manifest['triangles'].update(save_tools())
        path.write_text(json.dumps(manifest,indent=2)+'\n',encoding='ascii')
    elif args.grass_only:
        count = save_grass()
        path = OUT/'manifest.json'
        manifest = json.loads(path.read_text(encoding='ascii'))
        manifest['grassInstances'] = count
        path.write_text(json.dumps(manifest,indent=2)+'\n',encoding='ascii')
        print(f'PASS arrival grass: {count} instances; meadow meshes, turf and path texture baked')
    else:
        build()
