"""Assemble one observed Release replay. Takes are not interchangeable."""
import argparse
import io
from pathlib import Path
import subprocess
from itertools import combinations
from PIL import Image, ImageDraw, ImageFont

parser=argparse.ArgumentParser()
parser.add_argument("take",type=Path)
parser.add_argument("out",type=Path)
parser.add_argument("--times",type=float,nargs=5,required=True,
                    metavar=("DRY","FORECAST","FLOW","RECEIPT","LATER"))
parser.add_argument("--crop",type=int,nargs=4,required=True,metavar=("LEFT","TOP","RIGHT","BOTTOM"))
args=parser.parse_args()
if not all(x<y for x,y in zip(args.times,args.times[1:])): raise ValueError("Out-of-order source times")
rows=[l.split(",") for l in (args.take/"qa-receipt.csv").read_text().splitlines()]
if not rows or not any(float(r[3])>0 and int(r[5])==12 for r in rows) or any(float(r[4]) for r in rows):
    raise ValueError("Expected observed irrigation on crop 11 from ditch 12 and no rain")
args.out.mkdir(parents=True,exist_ok=True)
out=args.out
source=args.take/"raw.mp4"
fonts=Path("C:/Windows/Fonts")
def font(px,bold=False):
    return ImageFont.truetype(str(fonts/("meiryob.ttc" if bold else "meiryo.ttc")),px)

def still(t):
    buf=subprocess.check_output(["ffmpeg","-v","error","-ss",str(t),"-i",str(source),
         "-frames:v","1","-f","image2pipe","-c:v","png","-"])
    return Image.open(io.BytesIO(buf)).convert("RGB")

steps=[
 ("畝の水分を見る","畝にカーソルを合わせます。","内側の輪が土の水分です。"),
 ("水の通り道を決める","水源から畝の横まで、","水路を仮置きします。","まだ水は流れません。"),
 ("水を流す","「この変更を確定」を選んで","畑に戻ると、水が流れます。"),
 ("水は届いた？","さっきの畝に、もう一度","カーソルを合わせます。"),
 ("約10秒後","内側の輪が増えたら、","畝に水が届いた合図です。")]
atlas=Image.new("RGB",(2568,1176),(25,44,42))
confirm=still(args.times[1]).crop((28,644,324,688)).resize((200,30),Image.Resampling.LANCZOS)
frames=[]
for n in range(16):
    chapter=0 if n==0 else 1 if n==1 else 2 if n<14 else 3 if n==14 else 4
    t=args.times[chapter]+((n-2)/8 if chapter==2 else 0)
    img=still(t)
    if img.size!=(1280,720): raise ValueError(f"Verify take dimensions: {img.size}")
    frame=Image.new("RGB",(640,280),(24,47,44))
    p=ImageDraw.Draw(frame)
    p.text((12,6),"畝に水を引く",font=font(18,True),fill="#fff7df",stroke_width=0)
    p.text((545,8),f"{chapter+1}  /  5",font=font(16),fill="#bbd8c8")
    bounds=list(args.crop)
    if chapter==1:
        # The terrain preview has a bottom HUD, unlike the farm camera.
        bounds[3]=min(bounds[3],512)
    crop=img.crop(tuple(bounds))
    crop.thumbnail((392,184),Image.Resampling.LANCZOS)
    frame.paste(crop,(12+(392-crop.width)//2,39+(184-crop.height)//2))
    occupied=[]
    def caption(pos, text, face, color):
        occupied.append(p.textbbox(pos,text,font=face))
        p.text(pos,text,font=face,fill=color)
    caption((414,46),steps[chapter][0],font(18,True),"#ffe799")
    for i,s in enumerate(steps[chapter][1:]):
        caption((414,88+24*i),s,font(14),"#ffffff")
    if chapter in (0,3,4):
        # Magnify the original dial on the same crop; never redraw its value.
        detail=img.crop((553,315,615,376)).resize((70,70),Image.Resampling.LANCZOS)
        frame.paste(detail,(557,158))
        occupied.append((557,158,627,228))
        caption((416,184),"土の水分",font(12),"#d3e8dc")
    elif chapter==2:
        # Show the real confirm button only in the step that uses it.
        frame.paste(confirm,(414,179))
        occupied.append((414,179,614,209))
    for left,top,right,bottom in occupied:
        if not (410 <= left < right <= 635 and 39 <= top < bottom <= 231):
            raise ValueError(f"Caption outside its column in frame {n}: {(left,top,right,bottom)}")
    for a,b in combinations(occupied,2):
        if not (a[2]+8<=b[0] or b[2]+8<=a[0] or a[3]+8<=b[1] or b[3]+8<=a[1]):
            raise ValueError(f"Caption clearance below 8 pixels in frame {n}: {a}, {b}")
    p.rectangle((482,241,637,277),fill="#395951",outline="#b5c7ae")
    p.text((560,259),"ガイドに戻る",font=font(15,True),fill="#fffae5",anchor="mm")
    x=(n%4)*642
    y=(n//4)*282
    atlas.paste(frame,(x+1,y+1))
    for a,b,pos in [(0,1,(x+1,y)),(279,280,(x+1,y+281))]:
        atlas.paste(frame.crop((0,a,640,b)),pos)
    for a,b,pos in [(0,1,(x,y+1)),(639,640,(x+641,y+1))]:
        atlas.paste(frame.crop((a,0,b,280)),pos)
    frames.append(frame)

p=ImageDraw.Draw(atlas)
p.rectangle((1,1129,718,1174),fill="#375952",outline="#e8dcaa",width=2)
p.text((20,1133),"畝に水を引く　｜　お手本を見る",font=font(24,True),fill="#fffadd")
atlas.save(out/"water_demo.png")
durations=[2,2.5]+[.125]*12+[2,4]
cmd=["ffmpeg","-v","error","-y","-f","rawvideo","-pixel_format","rgb24","-video_size","640x280",
     "-framerate","24","-i","-","-an","-c:v","libx264","-pix_fmt","yuv420p","-crf","16",
     "-movflags","+faststart",str(out/"water-guide.mp4")]
with subprocess.Popen(cmd,stdin=subprocess.PIPE) as enc:
    for frame,d in zip(frames,durations):
        pixels=frame.tobytes()
        for _ in range(round(d*24)): enc.stdin.write(pixels)
    enc.stdin.close()
    if enc.wait(): raise RuntimeError("video encoding failed")
