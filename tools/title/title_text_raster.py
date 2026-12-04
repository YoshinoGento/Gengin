from pathlib import Path
import sys
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from ui.katyou_font import face as katyou_face
SUPERSAMPLE = 4


def text_mask(canvas_size, position, text, size, anchor="lt"):
    face = katyou_face(size * SUPERSAMPLE)
    high = Image.new("L", tuple(value * SUPERSAMPLE for value in canvas_size))
    draw = ImageDraw.Draw(high)
    pos = tuple(value * SUPERSAMPLE for value in position)
    bounds = draw.textbbox(pos, text, font=face, anchor=anchor)
    assert 0 <= bounds[0] < bounds[2] <= high.width
    assert 0 <= bounds[1] < bounds[3] <= high.height
    draw.text(pos, text, font=face, fill=255, anchor=anchor)
    return high


def label(image, position, text, size, fill, anchor="lt", outline=True):
    high = text_mask(image.size, position, text, size, anchor)
    if outline:
        border = high.filter(ImageFilter.MaxFilter(17)).resize(image.size, Image.Resampling.LANCZOS)
        image.paste((18, 32, 27, 230), (0, 0), border)
    mask = high.resize(image.size, Image.Resampling.LANCZOS)
    image.paste(fill, (0, 0), mask)
    return mask


def save_asset(image, path):
    if path.exists():
        with Image.open(path) as current:
            if current.size == image.size and current.convert("RGBA").tobytes() == image.tobytes():
                return
    temporary = path.with_suffix(".tmp.png")
    image.save(temporary, format="PNG")
    temporary.replace(path)
