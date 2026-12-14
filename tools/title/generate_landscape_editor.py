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

atlas = Image.new("RGBA",(1024,1712))
draw = ImageDraw.Draw(atlas)
font = ImageFont.truetype("C:/Windows/Fonts/meiryo.ttc",17)
def label(x,y,w,h,s,active=False):
    draw.rounded_rectangle((x+1,y+1,x+w-2,y+h-2),radius=4,fill=(65,84,60,240) if active else (24,41,36,225),
                           outline=(241,204,122,255) if active else (116,139,120,230),width=2 if active else 1)
    draw.text((x+w/2,y+h/2),s,anchor="mm",font=font,fill=(255,229,159) if active else (242,245,232))
for i,name in enumerate(("地形","川床","水源","畑土","小径","樹木","農道","桟橋","草")):
    for state in range(2): label(i*112,state*44,112,44,f"{i+1}  {name}",state)
for state in range(2): label(640,1024+state*44,112,44,"0  更地",state)
label(320,1120,360,36,"左：更地にする　右：高さも0に戻す")
for i,s in enumerate(("畑デザイン   /   飛行","畑デザイン   /   歩行","保存しました","読み込みました","保存・読込ができません","桟橋がありません")):
    label(0,96+36*i,234,36,s)
for i,s in enumerate(("左：盛る　右：掘る","左：川床を掘る　右：埋める","左：水源を置く　右：川床に戻す","左：畑土にする　右：草地に戻す",
                      "左：小径を描く　右：消す","左：木を植える　右：抜く","左：農家の道を引く　右：消す","左：板を架ける　右：外す")):
    label(248,96+36*i,360,36,s)
label(248,980,360,36,"左：草を植える　右：刈る")
label(776,96,234,36,"保存した土地はありません")
label(776,168,234,36,"新規保存は99件まで")
for i,s in enumerate(("畑デザイン　土地を選ぶ","1　更地から作る","2　池のある土地から作る","3　保存した土地の一覧")):
    label(0,1024+i*48,304,48,s,i==0)
for i,s in enumerate(("幅 1 マス","幅 3 マス","幅 5 マス","木：小","木：中","木：大")): label(620,96+36*i,140,36,s)
for i,s in enumerate(("WASD 移動　Tab 飛行／歩行　F5 地形保存　F9 保存一覧　H 操作一覧",
                      "飛行：Space 上昇 ／ Ctrl 下降　　Shift 高速移動",
                      "数字・ホイール 道具　　Q / E 大きさ　　左・右ドラッグで連続編集",
                      "PageUp / PageDown 高さ上限　　Z 戻す ／ Y やり直す",
                      "Shift＋F5 別の土地として保存　　F7 桟橋を往復　　Esc 終了メニュー",
                      "川床と水源をつなぐと、同じ高さか低い方に水が流れます。")):
    label(0,398+36*i,720,36,s)
for i,n in enumerate(range(-10,31)):
    label((i%8)*114,620+(i//8)*36,114,36,f"高さ  {n:+d}" if n else "高さ  0")
for n in range(31):
    label((n%8)*114,836+(n//8)*36,114,36,f"上限  +{n}")
draw.ellipse((966,400,974,408),fill="white",outline=(52,63,53),width=2)
draw.rounded_rectangle((1,1217,558,1302),radius=4,fill=(24,41,36,250),outline=(241,204,122))
draw.text((280,1241),"タイトルに戻りますか？",font=font,fill=(255,229,159),anchor="mm")
draw.text((280,1277),"保存していない変更は失われます。地形を残すには編集に戻って F5。",font=font,fill="white",anchor="mm")
label(0,1304,304,48,"タイトルに戻る")
label(304,1304,248,48,"編集を続ける",True)
label(552,1304,248,48,"タイトルに戻る")
label(0,1352,252,36,"終了：Esc ／ 中クリック")
label(0,1392,568,62,"保存した土地　／　更新が新しい順",True)
for y, name in [(1454,"土地"),(1502,"以前の土地")]:
    label(0,y,568,48,"")
    draw.text((20,y+24),name,font=font,anchor="lm",fill="white")
    for x,s in ((176,"更新"),(297,"/"),(339,"/"),(453,":")):
        draw.text((x,y+24),s,font=font,anchor="mm",fill=(200,214,203))
for i,s in enumerate(("前のページ","戻る","次のページ")):label(i*164,1550,164,44,s)
label(0,1594,568,42,"未保存の変更があります。同じ土地をもう一度選ぶと読み込みます。")
for n in range(100):
    draw.text((640+(n%10)*28+14,1392+(n//10)*32+16),f"{n:02d}",
              font=font,anchor="mm",fill=(250,247,225))
from title_text_raster import save_asset
save_asset(atlas,out/"hud.png")
