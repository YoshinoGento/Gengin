from pathlib import Path
import sys
from PIL import Image, ImageFont
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from ui.framed_text import centered_ink, line_ink


def bake_controls(out):
    image = Image.new('RGBA', (780, 70), (18, 29, 28, 218))
    font = ImageFont.truetype('C:/Windows/Fonts/meiryo.ttc', 18)
    lines = ('WASD 移動　マウス 視点　Shift 加速　Space ジャンプ　Tab 飛行／着地',
             '飛行：Space 上昇・Ctrl 下降　G 畑の景色　R 道　T 光　J 展示　H 案内　Esc 畑へ')
    for row, line in enumerate(lines):
        centered_ink(image, (0, 7 + row*28, image.width, 28), line_ink(font, line), "white")
    image.save(out / 'tour_controls.png')


if __name__ == '__main__':
    bake_controls(Path(__file__).resolve().parents[2] / 'project/Resources/farm/farmer')
