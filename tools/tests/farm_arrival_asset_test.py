"""Bounds, topology, texture availability and audio checks for the staged opening."""
import json
import math
import sys
import unittest
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'project/Resources/farm/arrival'
sys.path.insert(0,str(ROOT/'tools/title'))
import generate_farm_arrival as arrival
import generate_title_grass as grass
import generate_title_landscape as landscape


class ArrivalAssets(unittest.TestCase):
    def test_pier_walk_surface_matches_export(self):
        pier=arrival.tour
        mesh=landscape.Mesh()
        pier.pier(mesh)
        tops=[t for t in mesh.triangles if t[4]=='pier_plank']
        self.assertEqual(len(tops),32)
        vertices={tuple(map(float,line.split()[1:])) for line in
                  (OUT/'scenery.obj').read_text().splitlines() if line.startswith('v ')}
        for points,_,normal,material,_ in tops:
            self.assertGreater(normal[1],.95)
            self.assertEqual(material,landscape.WOOD)
            for x,y,z in points:
                self.assertAlmostEqual(abs(x-pier.PIER_X),pier.PIER_HALF)
                self.assertAlmostEqual(y,landscape.GROUND_Y+min(1,max(0,(z-pier.PIER_START)/pier.PIER_RAMP))*pier.PIER_RISE)
                self.assertIn(tuple(round(v,6) for v in (-x,y,z)),vertices)
        for points,_,_,_,kind in arrival.build_scenery().triangles:
            if kind=='rush':
                self.assertFalse(any(abs(x-pier.PIER_X)<=pier.PIER_HALF and
                                     pier.PIER_START<=z<=pier.PIER_END for x,_,z in points))

    def test_crowns_reassemble_at_rest(self):
        crowns = []
        static = arrival.build_scenery(crowns)
        self.assertFalse(any(tri[3]==landscape.FOLIAGE and tri[4] not in ('rush','lily','sedge','path_grass','path_rosette') for tri in static.triangles))
        manifest = json.loads((OUT/'manifest.json').read_text())
        self.assertEqual(manifest["crownPivots"],[list(p) for p,_ in crowns])
        for i,((x,z),(pivot,crown)) in enumerate(zip(arrival.TREE_POSITIONS,crowns,strict=True)):
            shape=arrival.foliage.make_tree_shape(arrival.foliage.TREE_HEIGHT,arrival.foliage.TREE_SPREAD,20261041+i)
            self.assertEqual(pivot,(x,landscape.ground_height(x,z)+2,z))
            self.assertEqual(len(crown.triangles),manifest['triangles'][f'crown_{i}'])
            self.assertLessEqual(len(crown.triangles),arrival.foliage.MAX_CROWN_TRIANGLES)
            # Independent OBJ indices must restore the same corners, UVs and shading normals.
            rows=[line.split() for line in (OUT/f'crown_{i}.obj').read_text().splitlines()]
            attrs=[[tuple(map(float,r[1:])) for r in rows if r[0]==tag] for tag in ('v','vt','vn')]
            faces=[r[1:] for r in rows if r[0]=='f']
            self.assertLess(len(attrs[0]),len(faces)*2)
            for n in (*range(0,len(faces),113),len(faces)-1):
                pts,uv,normal,mat,_=crown.triangles[n]
                for token,k in zip(faces[n],(0,2,1)):
                    px,py,pz=pts[k];u,v=uv[k]
                    expected=((-px,py,pz),((mat%3+.025+.95*u)/3,1-(mat//3+.025+.95*v)/2),
                              (-normal[0],normal[1],normal[2]))
                    for idx,table,want in zip(map(int,token.split('/')),attrs,expected):
                        self.assertGreater(idx,0)
                        self.assertLess(math.dist(table[idx-1],want),1e-6)
            leaves=[t for t in crown.triangles if t[4]=='leaf']
            fans=len(shape.canopies)*arrival.foliage.SPRAYS*arrival.foliage.FANS
            self.assertEqual(len(leaves),fans*10)
            self.assertEqual(sum(t[4]=='inner_leaf' for t in crown.triangles),fans*(arrival.foliage.LEAVES-1)*4)
            for j in range(0,len(leaves),10):
                self.assertGreater(leaves[j][2][1],0)
                self.assertLess(leaves[j+6][2][1],0)
            twigs=[t for t in crown.triangles if t[4]=='twig']
            reference=landscape.Mesh()
            arrival.foliage.tree(reference,landscape.Mesh(),x,z,20261041+i)
            for j,(tip,_) in enumerate(shape.canopies):
                idx=next(k for k,b in enumerate(shape.branches) if b[1]==tip)
                ring=[reference.triangles[idx*28+14+2*k][0][0] for k in range(7)]
                a=tuple(sum(v)/7 for v in zip(*ring))
                b=(x+tip[0],landscape.ground_height(x,z)+tip[1],z+tip[2])
                for spray in range(arrival.foliage.SPRAYS):
                    start=(j*arrival.foliage.SPRAYS+spray)*12
                    ring=[twigs[start+2*k][0][0] for k in range(3)]
                    center=tuple(sum(v)/3+p for v,p in zip(zip(*ring),pivot))
                    self.assertAlmostEqual(math.dist(a,center)+math.dist(center,b),math.dist(a,b),places=8)

    def test_rooted_leaf_no_backward_hook(self):
        vertices=[]
        for line in (OUT/'leaf.obj').read_text().splitlines():
            if line.startswith('v '):
                x,y,z=map(float,line.split()[1:])
                vertices.append((-x,y,z)) # Match runtime handedness.
        self.assertGreaterEqual(min(p[1] for p in vertices),0)
        self.assertLessEqual(max(p[1] for p in vertices),.912)
        self.assertTrue(any(math.dist(p,(.64,.8,0))<.001 for p in vertices))
        previous=-1.0
        for section in range(16):
            segment=vertices[section*6:(section+1)*6]
            lower=(segment[0][0]+segment[4][0])*.5
            self.assertGreaterEqual(lower,previous-.00001)
            previous=(segment[1][0]+segment[2][0])*.5
        normals=[tuple(map(float,line.split()[1:])) for line in (OUT/'leaf.obj').read_text().splitlines() if line.startswith('vn ')]
        self.assertTrue(all(abs(n[2])>.99 for n in normals[:32]))
        self.assertTrue(all(n[2]*normals[0][2]>.99 for n in normals[:32]))
        # Each of six blades reaches the same ground plane; none is detached.
        for blade in range(6):
            base=vertices[blade*96:blade*96+6]
            self.assertTrue(any(abs(p[1])<.00001 for p in base))

    def test_meshes_are_bounded_finite_triangles(self):
        manifest = json.loads((OUT/'manifest.json').read_text())
        for name, count in manifest['triangles'].items():
            vertices, faces = [], []
            for line in (OUT/(name+'.obj')).read_text().splitlines():
                if line.startswith('v '):
                    v=tuple(map(float,line.split()[1:]))
                    self.assertTrue(all(math.isfinite(x) and abs(x)<200 for x in v))
                    vertices.append(v)
                elif line.startswith('f '):
                    faces.append([int(x.split('/')[0])-1 for x in line.split()[1:]])
            self.assertEqual(count,len(faces))
            limit=arrival.foliage.MAX_CROWN_TRIANGLES if name.startswith('crown_') else 9999
            self.assertLessEqual(count,limit)
            for face in faces:
                self.assertEqual(len(face),3)
                self.assertTrue(all(0<=i<len(vertices) for i in face))
                a,b,c=(vertices[i] for i in face)
                u,v=tuple(b[i]-a[i] for i in range(3)),tuple(c[i]-a[i] for i in range(3))
                cross=(u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0])
                self.assertGreater(sum(x*x for x in cross),1e-14)

    def test_grass_excludes_plot_road_and_props(self):
        self.assertEqual(tuple(json.loads((OUT/'manifest.json').read_text())['plotKeepout']), arrival.PLOT_KEEPOUT)
        a,b,c,d=arrival.PLOT_KEEPOUT
        self.assertLess(a,-5*1.43/2)
        self.assertGreater(b,5*1.43/2)
        self.assertLess(c,8-6*1.43/2)
        self.assertGreater(d,8+6*1.43/2)
        layout=json.loads((OUT/'grass_layout.json').read_text())
        generated=arrival.build_grass_layout()
        self.assertEqual(layout,generated)
        self.assertEqual(generated,arrival.build_grass_layout())
        self.assertEqual(len(layout['patches']),json.loads((OUT/'manifest.json').read_text())['grassInstances'])
        self.assertGreater(len(layout['patches']),400)
        self.assertLessEqual(len(layout['patches']),1024)
        self.assertEqual(layout['shadowCount'],60)
        self.assertGreater(len({tuple(p['tint']) for p in layout['patches']}),100)
        previous_distance = -1
        for patch in layout['patches']:
            x,y,z=patch['position']
            scale=patch['scale']
            self.assertTrue(all(math.isfinite(v) for v in (*patch['position'],scale,*patch['tint'])))
            self.assertTrue(.95<=scale<=1.05)
            self.assertIn(patch['yaw'],[j*math.pi/2 for j in range(4)])
            self.assertAlmostEqual(y,grass.terrain_height(x,z))
            extent=scale*(grass.PATCH_RADIUS+grass.MAX_LEAN+grass.MAX_WIDTH/2)+grass.MAX_WIND*(grass.MAX_HEIGHT*scale)**2/grass.BEND_HEIGHT
            self.assertFalse(arrival.trail.too_close(x,z,extent))
            self.assertTrue(-50<x-extent<x+extent<50 and -74<z-extent<z+extent<86)
            for a,b,c,d in arrival.GRASS_KEEPOUTS:
                self.assertFalse(x+extent>=a and x-extent<=b and z+extent>=c and z-extent<=d)
            distance=math.hypot(x,z-8)
            self.assertGreaterEqual(distance,previous_distance)
            previous_distance=distance

    def test_grass_contiguous_background_rows(self):
        patches=arrival.build_grass_layout()['patches']
        uncut=arrival.build_grass_layout(rows=[])['patches']
        kept={tuple(p['position']) for p in patches}
        channel=arrival.river.sections()
        for p in uncut:
            x,_,z=p['position']
            sc=p['scale']
            radius=sc*(grass.PATCH_RADIUS+grass.MAX_LEAN+grass.MAX_WIDTH/2)+grass.MAX_WIND*(grass.MAX_HEIGHT*sc)**2/grass.BEND_HEIGHT
            self.assertEqual(tuple(p['position']) not in kept,arrival.river.overlaps_grass(x,z,radius,channel))
        # The underlying meadow has no missing cells; only the authored river may interrupt it.
        for zi in range(25):
            z=-14+zi*2.5
            row=sorted(p['position'][0] for p in uncut if abs(p['position'][2]-z)<.061 and p['position'][0]<-15)
            self.assertGreaterEqual(len(row),6)
            for a,b in zip(row,row[1:]):
                self.assertLessEqual(b-a,2.62)

    def test_ground_shared_edges_sample_identical_uvs(self):
        mesh=landscape.Mesh()
        mesh.ground()
        self.assertEqual(len(mesh.triangles),1280)
        edges={}
        for points,uv,normal,material,section in mesh.triangles:
            self.assertEqual((material,section),(landscape.GRASS,'ground'))
            self.assertGreater(normal[1],.99)
            for point in points:
                self.assertEqual(point[1],landscape.ground_height(point[0],point[2]))
            for i,j in ((0,1),(1,2),(2,0)):
                key=tuple(sorted((points[i],points[j])))
                samples=dict(zip((points[i],points[j]),(uv[i],uv[j])))
                if key in edges:
                    self.assertEqual(edges[key],samples)
                else:
                    edges[key]=samples
        self.assertEqual(mesh.triangles,[t for t in arrival.build_scenery().triangles if t[4]=='ground'])
        # Check exported UVs too, including rounding and the Model loader's winding conversion.
        for path,digits in ((OUT/'scenery.obj',6),(ROOT/'project/Resources/title/countryside.obj',7)):
            exported=[tuple(map(float,line.split()[1:])) for line in path.read_text().splitlines() if line.startswith('vt ')]
            expected_mesh=landscape.Mesh()
            expected_mesh.ground()
            if path.name=='scenery.obj':
                patch=arrival.trail.split_ground(expected_mesh)
                self.assertEqual(len(patch.triangles),30)
            for i,(_,uv,_,_,_) in enumerate(expected_mesh.triangles):
                for j,k in enumerate((0,2,1)):
                    expected=((.025+uv[k][0]*.95)/3,1-(.025+uv[k][1]*.95)/2)
                    for a,b in zip(exported[i*3+j],expected):
                        self.assertAlmostEqual(a,b,places=digits-1)

    def test_private_audio_is_short_pcm(self):
        for name,maximum in [('dew',.3),('morning',16.01)]:
            with wave.open(str(OUT/(name+'.wav'))) as audio:
                self.assertEqual(audio.getsampwidth(),2)
                self.assertGreater(audio.getnframes(),0)
                self.assertLessEqual(audio.getnframes()/audio.getframerate(),maximum)

    def test_shared_textures_exist(self):
        for path in ['title/countryside_atlas.png','title/sky.png','ui/farm_seed_packets.png','ui/farm_seed_packets_formal.png']:
            self.assertTrue((ROOT/'project/Resources'/path).is_file())


if __name__=='__main__':
    unittest.main()
