"""Check visible ink against the delivered sprite cells, not just text advance widths."""
from pathlib import Path
import re
from PIL import Image

root = Path(__file__).resolve().parents[2] / "project"
assets = root / "Resources"


def check(mask, name, margin_difference=1):
    box = mask.getbbox()
    assert box, name
    l,t,r,b = box
    assert max(abs(l+r-mask.width),abs(t+b-mask.height))<=margin_difference, (name,mask.size,box)


header = (root/"application/farm/ui/FarmRuntimeLabels.h").read_text(encoding="utf-8")
rows = header.split(" kLabels = {{",1)[1].split("}};",1)[0]
rects = re.findall(r"\{(\d+)\.0f, (\d+)\.0f, (\d+)\.0f, (\d+)\.0f\}",rows)
assert len(rects)==int(re.search(r"array<AtlasRect, (\d+)> kLabels",header)[1])
alpha = Image.open(assets/"ui/farm_runtime_menu.png").getchannel("A")
for i,row in enumerate(rects):
    x,y,w,h = map(int,row)
    check(alpha.crop((x,y,x+w,y+h)), i)

title = Image.open(assets/"title/audio_settings.png").getchannel("A")
for row,width in [(3,92),(4,140),(6,140)]:
    check(title.crop((0,row*40,width,(row+1)*40)),f"title row {row}")

def ink_on(img, background_green):
    return img.convert("RGB").getchannel("G").point(lambda g: 255 if g>background_green else 0)

tour = ink_on(Image.open(assets/"farm/farmer/tour_controls.png"),29)
for row in range(2):
    check(tour.crop((0,7+28*row,780,35+28*row)),f"tour row {row}")
fps = Image.open(assets/"farm/first_person/hud.png")
for row in range(6):
    y=256+48*row
    mask=ink_on(fps.crop((0,y,239,y+46)),62)
    mask.paste(0,(0,0,5,46))  # wood's gold accent, not type
    check(mask,f"tool {row}",2)  # thresholding antialiased RGB may drop one outer pixel
for row in range(15):
    y=256+32*row
    cell=fps.crop((260,y,620,y+32))
    check(ink_on(cell.crop(cell.getchannel("A").getbbox()),45),f"feedback {row}",2)
check(ink_on(fps.crop((0,740,685,773)),41),"controls")
print(f"PASS {len(rects)} Japanese label cells, title buttons, tour guide and first-person HUD")
