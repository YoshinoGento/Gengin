"""Generate only the free-design edition's standalone scenery and Japanese HUD."""
import sys
from pathlib import Path
from PIL import Image, ImageFont, ImageDraw
import generate_farm_arrival as arrival
import generate_landscape_nature as nature

out = arrival.ROOT / "project/Resources/farm/design"
out.mkdir(parents=True, exist_ok=True)
if "--hud-only" not in sys.argv:
    trunk, crown, horizon = (arrival.Mesh() for _ in range(3))
    _, pivot, _ = arrival.foliage.tree(trunk, crown, 0, 0, 20261041)
    base = pivot - 2
    tree = arrival.Mesh()
    for mesh, offset in ((trunk, -base), (crown, 2)):
        for pts, uv, normal, material, section in mesh.triangles:
            tree.triangles.append(([(x,y+offset,z) for x,y,z in pts],uv,normal,material,section))
    arrival.save(tree, "tree", out=out, indexed=True)
    nature.bake(out)
    arrival.tour.horizon(horizon)
    arrival.save(horizon, "horizon", out=out, indexed=True)

atlas = Image.new("RGBA",(1024,1024))
draw = ImageDraw.Draw(atlas)
font = ImageFont.truetype("C:/Windows/Fonts/meiryo.ttc",17)
def label(x,y,w,h,s,active=False):
    draw.rounded_rectangle((x+1,y+1,x+w-2,y+h-2),radius=4,fill=(65,84,60,240) if active else (24,41,36,225),
                           outline=(241,204,122,255) if active else (116,139,120,230),width=2 if active else 1)
    draw.text((x+w/2,y+h/2),s,anchor="mm",font=font,fill=(255,229,159) if active else (242,245,232))
for i,name in enumerate(("地形","川床","水源","畑土","小径","樹木","農道","桟橋","草")):
    for state in range(2): label(i*112,state*44,112,44,f"{i+1}  {name}",state)
for i,s in enumerate(("畑デザイン   /   飛行","畑デザイン   /   歩行","保存しました","読み込みました","保存・読込ができません","桟橋がありません")):
    label(0,96+36*i,234,36,s)
for i,s in enumerate(("左：盛る　右：掘る","左：川床を掘る　右：埋める","左：水源を置く　右：川床に戻す","左：畑土にする　右：草地に戻す",
                      "左：小径を描く　右：消す","左：木を植える　右：抜く","左：農家の道を引く　右：消す","左：板を架ける　右：外す")):
    label(248,96+36*i,360,36,s)
label(248,980,360,36,"左：草を植える　右：刈る")
for i,s in enumerate(("幅 1 マス","幅 3 マス","幅 5 マス","木：小","木：中","木：大")): label(620,96+36*i,140,36,s)
for i,s in enumerate(("WASD 移動　マウス 視点　Tab 飛行／歩行　H 操作一覧",
                      "飛行：Space 上昇 ／ Ctrl 下降　　Shift 高速移動",
                      "1～9・ホイール 道具　　Q / E 大きさ　　左・右ドラッグで連続編集",
                      "PageUp / PageDown 高さ上限　　Z 戻す ／ Y やり直す",
                      "F5 庭を保存 ／ F9 読込　　F7 桟橋へ ／ 元の視点へ",
                      "川床と水源をつなぐと、同じ高さか低い方に水が流れます。")):
    label(0,398+36*i,720,36,s)
for n in range(33):
    for k,name in enumerate(("上限","高さ")):
        label((n%8)*114,620+((n//8)*2+k)*36,114,36,f"{name}  {n}")
draw.ellipse((966,400,974,408),fill="white",outline=(52,63,53),width=2)
atlas.save(out/"hud.png",optimize=True)
