"""Bake the walking cast, static stage poses and tour HUD textures."""
from tour_farmer_sculpt import OUT, HIP, HIP_X, SHOULDER, SHOULDER_X, THIGH, Mesh, arm, build
from PIL import Image, ImageDraw, ImageFont
from pathlib import Path
import json
import math

build()

# The two voices have fixed identities. Reuse their road costumes on stage,
# baking the applause pose so each judge costs one static draw per pass.
def stage_pose(index, side):
    lines=['# Baked from the walking spectator, in OBJ coordinates.']
    offsets=[0,0,0]
    for name,x,y,tilt in ((f'spectator_{index}',0,0,0),('spectator_thigh',-HIP_X,HIP,0),('spectator_thigh',HIP_X,HIP,0),
                          ('spectator_boot',-HIP_X,HIP-THIGH,0),('spectator_boot',HIP_X,HIP-THIGH,0),
                          ('spectator_arm',-SHOULDER_X,SHOULDER,-1.28 if side<0 else -.22),
                          ('spectator_arm_right',SHOULDER_X,SHOULDER,-1.28 if side>0 else -.22)):
        counts=[0,0,0]
        if name==('spectator_arm' if side<0 else 'spectator_arm_right'):
            lifted=Mesh()
            arm(lifted,side,raised=True)
            source=lifted.obj_lines()
        else:
            source=(OUT/(name+'.obj')).read_text(encoding='ascii').splitlines()
        for line in source:
            tag,*args=line.split()
            if tag in ('v','vn'):
                a,b,c=map(float,args)
                b,c=b*math.cos(tilt)-c*math.sin(tilt),b*math.sin(tilt)+c*math.cos(tilt)
                if tag=='v': a-=x; b+=y
                lines.append(f'{tag} {a:.5f} {b:.5f} {c:.5f}')
                counts[0 if tag=='v' else 2]+=1
            elif tag=='vt':
                lines.append(line); counts[1]+=1
            elif tag=='f':
                lines.append('f '+' '.join('/'.join(str(int(k)+off) for k,off in zip(vertex.split('/'),offsets)) for vertex in args))
        offsets=[a+b for a,b in zip(offsets,counts)]
    (OUT/f'judge_{index}.obj').write_text('\n'.join(lines)+'\n',encoding='ascii')

stage_pose(0,-1)
stage_pose(1,1)

image=Image.new('RGBA',(780,70),(18,29,28,218))
draw=ImageDraw.Draw(image)
font=ImageFont.truetype('C:/Windows/Fonts/meiryo.ttc',18)
draw.text((14,7),'農場散策　WASD 移動　マウス 視点　Shift 加速　Tab 離陸／着地　Space 上昇　Ctrl 下降',font=font)
draw.text((14,35),'R 道を変更　 T 光を変更　 J 野菜の掛け声展示　 H 案内　 Esc 農場に戻る',font=font)
image.save(OUT/'tour_controls.png')

def bake_talk():
    groups=json.loads(Path(__file__).with_name('farm_tour_lines.json').read_text(encoding='utf-8'))
    assert len(groups)==3 and all(len(group)==4 for group in groups)
    assert len({tuple(pair) for group in groups for pair in group})==12
    width,height=272,76
    atlas=Image.new('RGBA',(width,height*12))
    text_font=ImageFont.truetype(str(OUT.parents[1]/'fonts/NotoSansJP-VF.ttf'),19)
    text_font.set_variation_by_axes([590])
    outline=(60,52,37,255); paper=(255,251,231,255)
    for i,lines in enumerate(pair for group in groups for pair in group):
        panel=Image.new('RGBA',(width,height)); pen=ImageDraw.Draw(panel)
        pen.polygon([(124,57),(136,74),(145,57)],fill=outline)
        pen.rounded_rectangle((2,1,width-3,62),radius=13,fill=paper,outline=outline,width=2)
        pen.polygon([(128,58),(136,70),(142,58)],fill=paper)
        for y,line in zip((18,43),lines,strict=True):
            if pen.textlength(line,font=text_font)>width-22: raise ValueError(line)
            pen.text((width/2,y),line,font=text_font,anchor='mm',fill=(42,38,30))
        atlas.paste(panel,(0,height*i))
    atlas.save(OUT/'tour_talk.png')

bake_talk()
