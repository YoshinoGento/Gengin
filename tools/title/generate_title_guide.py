"""Bake the exhibition note once; gameplay never has to lay out Japanese glyphs."""
from PIL import Image, ImageDraw, ImageFont
from title_text_raster import ROOT, save_asset

image = Image.new("RGBA", (880,396))
draw = ImageDraw.Draw(image)
paper, ink, gold, muted = "#20372f", "#fffaf0", "#f3d697", "#a5b7a2"

def words(x, y, text, size, color, anchor="lt"):
    face = ImageFont.truetype("C:/Windows/Fonts/meiryo.ttc", size)
    bounds = draw.textbbox((x,y),text,font=face,anchor=anchor)
    assert 0 <= bounds[0] and bounds[2] <= image.width and bounds[3] <= image.height, (text,bounds)
    draw.text((x,y),text,font=face,fill=color,anchor=anchor)

heading = "やる前にこれを見てください"
draw.rounded_rectangle((0,0,879,347), radius=7, fill=paper, outline=gold, width=2)
words(40,31,heading,30,gold)
draw.line((40,84,839,84),fill=muted)
draw.rounded_rectangle((808,16,859,63),radius=5,fill="#344d42",outline=muted)
words(834,40,"×",29,ink,"mm")
for y, line in [
    (109,"このゲームでプレイヤー操作というものを追求した結果が"),
    (146,"「畑デザインモード」です。"),
    (197,"通常のプレイモードもできるのでやりたい方はやってもらえると嬉しいです。"),
    (238,"なお、この畑デザインモードは試作品で追加するかは検討中です。"),
    (303,"※これを読んでもらうためにやり終わったらタイトルに戻ってほしい。"),
]:
    words(40,y,line,21,ink if y!=303 else gold)
draw.line((40,282,839,282),fill=muted)
draw.rounded_rectangle((0,348,343,395),radius=5,fill=paper,outline=gold,width=2)
words(172,372,heading,21,ink,"mm")
save_asset(image, ROOT / "project/Resources/title/before_play.png")
