from PIL import Image
from title_text_raster import ROOT, label, save_asset

image = Image.new("RGBA", (640, 400))
def row_label(row, text, width, center):
    tile = Image.new("RGBA", (width,40))
    label(tile, (4,4), text, 28, (240,247,232,255), outline=False)
    ink = tile.crop(tile.getchannel("A").getbbox())
    image.paste(ink, ((width-ink.width)//2 if center else 0, row*40+(40-ink.height)//2))

for row, (text,width) in enumerate(zip(["音量設定", "環境音", "水音", "戻る", "音設定", "保存できません", "初期値"], [280,176,176,92,140,280,140])):
    row_label(row, text, width, row in (3,4,6))
for column, text in enumerate("0123456789%"):
    label(image, (column*24+1, 283), text, 24, (240,247,232,255), outline=False)
row_label(8, "審査音", 176, False)
row_label(9, "畑デザイン  G", 200, True)
save_asset(image, ROOT / "project/Resources/title/audio_settings.png")
print("PASS smooth title sound settings labels and percent glyphs")
