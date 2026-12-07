from pathlib import Path
from PIL import Image, ImageDraw, ImageFont


def bake_controls(out):
    image = Image.new('RGBA', (780, 70), (18, 29, 28, 218))
    draw = ImageDraw.Draw(image)
    font = ImageFont.truetype('C:/Windows/Fonts/meiryo.ttc', 18)
    lines = ('WASD 移動　マウス 視点　Shift 加速　Space ジャンプ　Tab 飛行／着地',
             '飛行中：Space 上昇・Ctrl 下降　 R 道　 T 光　 J 展示　 H 案内　 Esc 畑へ')
    for y, line in zip((7, 35), lines):
        assert draw.textlength(line, font=font) <= image.width - 28
        draw.text((14, y), line, font=font)
    image.save(out / 'tour_controls.png')


if __name__ == '__main__':
    bake_controls(Path(__file__).resolve().parents[2] / 'project/Resources/farm/farmer')
