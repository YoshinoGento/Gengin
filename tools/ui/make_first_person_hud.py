"""Bake the six tool labels, field feedback, and four hand-held tools at native HUD scale."""
from pathlib import Path
import argparse
from PIL import Image, ImageDraw, ImageFont
from katyou_font import face
from framed_text import centered_ink, line_ink

root = Path(__file__).resolve().parents[2] / "project/Resources"
parser = argparse.ArgumentParser()
parser.add_argument("--design", action="store_true")
design = parser.parse_args().design
out = root / "farm/first_person"
out.mkdir(exist_ok=True)
atlas = Image.new("RGBA", (1024, 1968 if design else 832))
fonts = {size: face(size) for size in (16,17,21)}

for tool in range(4):
    im = Image.new("RGBA", (256,256))
    d = ImageDraw.Draw(im)
    def poly(coords, color): d.polygon(coords, fill=color)
    if tool == 0:
        poly([(59,48),(70,42),(206,227),(193,237)], "#79512f")
        poly([(59,48),(63,44),(200,231),(194,236)], "#d5ab73")
        poly([(39,55),(66,37),(109,53),(99,68),(68,54),(50,66)], "#7b9494")
        poly([(99,63),(110,51),(122,82),(106,103),(93,91)], "#334b50")
        poly([(106,96),(121,77),(122,84),(106,103),(99,98)], "#bccac2")
    elif tool == 1:
        poly([(147,106),(165,78),(189,79),(202,96),(199,128),(185,130),(185,103),(174,96),(163,119)], "#476565")
        poly([(115,123),(92,159),(52,108),(35,99),(44,86),(67,91)], "#748d87")
        poly([(32,101),(30,88),(51,71),(61,76),(62,83),(42,102)], "#476764")
        for a,b in [(38,88),(44,83),(51,79)]: d.ellipse((a,b,a+2,b+2), fill="#bccbc2")
        poly([(91,115),(144,97),(183,120),(179,176),(133,196),(96,169)], "#477c78")
        poly([(91,115),(144,97),(183,120),(134,139)], "#a4bdb1")
        poly([(110,116),(145,105),(163,117),(134,128)], "#3a5f5b")
        poly([(135,140),(183,120),(179,176),(135,195)], "#365f61")
    elif tool == 2:
        poly([(68,89),(146,66),(187,145),(108,174)], "#b39c65")
        poly([(68,85),(146,62),(182,142),(104,169)], "#efe3b1")
        poly([(68,85),(146,62),(150,72),(73,96)], "#668452")
        poly([(121,107),(136,102),(139,125),(125,145)], "#b27637")
        poly([(130,104),(117,96),(118,88),(129,94),(135,79),(139,79),(136,102)], "#557343")
    else:
        d.arc((62,67,169,186),176,364,fill="#6d4828",width=10)
        d.arc((64,69,168,187),178,360,fill="#b99259",width=5)
        poly([(39,142),(112,124),(189,143),(177,192),(109,209),(57,186)], "#9e723f")
        poly([(39,142),(110,122),(189,142),(113,168)], "#dbb47b")
        poly([(56,142),(111,130),(172,143),(112,158)], "#64472d")
        for j in range(3):
            d.line([(55+j*3,155+j*10),(111,176+j*10),(183-j*2,153+j*10)],fill="#d3aa70",width=3)
    # The same cuff places all four tools in the same right hand.
    poly([(143,156),(159,145),(175,147),(191,166),(189,187),(211,205),(194,221),(162,197),(148,193),(134,174)], "#a58158")
    poly([(139,153),(153,144),(174,147),(185,161),(180,170),(158,171),(150,184),(138,178),(133,164)], "#ead2a0")
    for j in range(3):
        d.line((144+j*7,151-j*2,153+j*7,162-j*2), fill="#bd9f72",width=2)
    poly([(173,197),(192,180),(256,222),(256,256),(222,256)], "#3c6254")
    poly([(172,195),(194,178),(204,184),(181,207)], "#709481")
    poly([(190,207),(201,195),(256,232),(256,255)], "#517963")
    atlas.paste(im,(256*tool,0))

d=ImageDraw.Draw(atlas)
for i,label in enumerate(["1   鍬","3   じょうろ","2   ニンジンの種","2   トマトの種","2   かぼちゃの種","4   収穫かご"]):
    y=256+i*48
    d.rounded_rectangle((0,y,238,y+45),radius=4,fill="#203e35")
    d.rectangle((0,y+4,4,y+41),fill="#d4b268")
    centered_ink(atlas,(0,y,239,46),line_ink(fonts[21],label),"#fff4d6")
messages=["畑に近づいて土か作物を狙う","草地　・　鍬で耕せる","耕した土　・　種をまける","生育中","収穫どき",
          "土を耕した","種をまいた","水をやった","収穫してかごに入れた","まだ育っている","種の在庫がない","この道具はここでは使えない","水は十分",
          "クリックで収穫　・　長押しで葉をつかむ","離して抜く"]
for i,msg in enumerate(messages):
    y=256+i*32
    ink=line_ink(fonts[17],msg)
    width=ink.width+18
    assert width <= 360, msg
    d.rounded_rectangle((260,y,260+width-1,y+30),radius=3,fill=(22,45,35,222))
    centered_ink(atlas,(260,y,width,31),ink,"#fff4d6")
y=740
d.rounded_rectangle((0,y,684,y+32),radius=4,fill=(19,41,35,230))
controls = ("WASD 移動　左 作業　右 種　V 視点　Tab 飛行編集　F6 俯瞰　F7 桟橋" if design
            else "WASD 移動　左クリック 作業　ホイール 道具　右クリック 種　F6 見下ろし")
centered_ink(atlas,(0,y,685,33),line_ink(fonts[16],controls),"#fff4d6")
for i,c in enumerate(["#efebdc","#f8dda0","#aaf6b5"]):
    x=730+i*40+16
    for w,ink in [(5,"#27382f"),(2,c)]:
        for dx,dy in [(1,0),(-1,0),(0,1),(0,-1)]:
            d.line((x+dx*5,y+16+dy*5,x+dx*10,y+16+dy*10), fill=ink,width=w)
    d.ellipse((x-1,y+15,x+1,y+17),fill=c)
if design:
    from generate_farm_hud_icons import ATLAS_PATH, CELL, COLUMNS, ICONS
    with Image.open(ATLAS_PATH) as shared:
        shared=shared.convert("RGBA")
    keyface=ImageFont.load_default(size=17)
    def badge(x,y,w,h,key,name,label,active):
        if name=="footpath":
            art=Image.new("RGBA",(48,48))
            tile=ImageDraw.Draw(art)
            tile.polygon([(3,29),(24,17),(46,27),(25,42)],fill="#748357",outline="#b5b987")
            tile.line([(9,32),(22,30),(24,24),(36,23)],fill="#dbc492",width=7)
            art=art.resize((h-6,h-6),Image.Resampling.LANCZOS)
        else:
            index=next(i for i,(icon,_) in enumerate(ICONS) if icon==name)
            u,v=index%COLUMNS*CELL,index//COLUMNS*CELL
            art=shared.crop((u,v,u+CELL,v+CELL)).resize((h-6,h-6),Image.Resampling.LANCZOS)
        d.rounded_rectangle((x,y,x+w-3,y+h-3),radius=4,
                            fill="#375a49" if active else "#203a31",
                            outline="#f9da89" if active else "#608174",width=3 if active else 1)
        atlas.alpha_composite(art,(x+3,y+2))
        ky=y+(h-22)//2
        d.rounded_rectangle((x+h,ky,x+h+17,ky+19),radius=3,fill="#192f27")
        centered_ink(atlas,(x+h,ky,18,20),line_ink(keyface,str(key)),"#fff4d6")
        ink=line_ink(fonts[16],label)
        assert ink.width+23 <= w-h, label
        centered_ink(atlas,(x+h+19,y,w-h-23,h-3),ink,"#fff4d6")
    ground=[("hoe","鍬"),("watering_can","じょうろ"),("seed_carrot","ニンジン"),
            ("seed_tomato","トマト"),("seed_pumpkin","かぼちゃ"),("harvest_basket","収穫")]
    for slot in range(6):
        seed=2<=slot<=4
        selected=(0,2,1,1,1,3)[slot]
        for k,item in enumerate((ground[0],ground[slot] if seed else ("seed_bag","種"),ground[1],ground[5])):
            badge(152*k,1080+48*slot,152,48,k+1,*item,k==selected)
    def strip(x,y,w,h,label):
        ink=line_ink(fonts[17],label)
        assert ink.width+16 <= w, label
        d.rounded_rectangle((x,y,x+w-1,y+h-2),radius=4,fill=(19,41,35,230))
        centered_ink(atlas,(x,y,w,h-1),ink,"#fff4d6")
    strip(0,832,960,36,"飛行編集　 WASD 移動　 Space 上昇　 Ctrl 下降　 Tab 着地　 Z 戻す　 Y やり直し　 F7 桟橋")
    for i,label in enumerate(("左で上げる・右で下げる","左で引く・右で埋める","左で置く・右で外す")):
        y=872+36*i
        for k,(name,tool) in enumerate((("terrain_steps","整地"),("canal","水路"),("water_source","取水口"))):
            badge(120*k,y,120,36,k+1,name,tool,k==i)
        strip(362,y,308,36,label)
    strip(680,872,250,28,"畑に照準を合わせる")
    for height in range(6):
        y=872+28*(height+1)
        strip(680,y,198,28,"照準のマス　高さ")
        d.rounded_rectangle((880,y,929,y+26),radius=3,fill="#203e35")
        centered_ink(atlas,(880,y,50,27),line_ink(keyface,str(height)),"#fff4d6")
    strip(0,1368,960,36,"草地づくり・飛行　 WASD 移動　 Space 上昇　 Ctrl 下降　 Tab 着地　 Z 戻す　 Y やり直す")
    strip(0,1408,960,36,"草地づくり・徒歩　 WASD 移動　 Tab 飛行　 Z 戻す　 Y やり直す　 F7 桟橋")
    meadow=[("terrain_steps","盛り土"),("canal","水路"),("water_source","取水口"),("hoe","畑"),("footpath","小径")]
    for i,hint in enumerate(("左：上げる　右：下げる","左ドラッグ：掘る　右：埋める","左：通水を始める　右：外す","左ドラッグ：耕す　右：草地へ","左ドラッグ：敷く　右：草地へ")):
        y=1448+36*i
        for k,(name,tool) in enumerate(meadow):
            badge(120*k,y,120,36,k+1,name,tool,k==i)
        strip(604,y,346,36,hint)
    strip(0,1640,960,36,"水路農業　｜　飛行　 WASD 移動　 Space・Ctrl 上下　 Shift 微調整　 Tab 着地　 Z・Y 戻す／やり直す　 F7 桟橋")
    strip(0,1676,960,36,"水路農業　｜　徒歩　 WASD 移動　 Shift 微調整　 Tab 飛行　 Z・Y 戻す／やり直す　 F7 桟橋")
    for i,line in enumerate(("最初のひと掘り　｜　左クリックで目の前の土を掘り、水路をつなぐ",
                             "段々畑の途中に土が一マス。道具 2 の水路で掘ってみよう",
                             "水路がつながった。水が下の段に届くまで見てみよう",
                             "下の段まで水が届いた！　畑を広げよう。F7 で桟橋から眺める",
                             "自由に造ろう　｜　取水口から、同じ高さか低い水路へ水が流れる",
                             "段々畑の周りの草地に照準を合わせよう。池・桟橋・元の畑はそのまま",
                             "今の編集を破棄して最初から？　3秒以内にもう一度 F8 で決定")):
        strip(0,1712+36*i,660,36,line)
atlas.save(out/("design_hud.png" if design else "hud.png"),optimize=True)
