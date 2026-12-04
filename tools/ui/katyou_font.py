"""Authoring input only. The game reads the baked images, never the font archive."""
from functools import lru_cache
from io import BytesIO
import os
from pathlib import Path
from zipfile import ZipFile
from PIL import ImageFont

# A half-pixel ink edge keeps small Katyou figures legible on the pale farm boards.
HUD_STROKE = 0.5


@lru_cache(maxsize=1)
def _font_bytes():
    path = Path(os.environ.get("FARM_KATYOU_ZIP", Path.home() / "Downloads/katyou.zip"))
    if not path.is_file():
        raise FileNotFoundError("Set FARM_KATYOU_ZIP to the original katyou.zip to rebuild UI lettering.")
    with ZipFile(path) as archive:
        fonts = [e for e in archive.infolist() if e.filename.lower().endswith(".ttf")]
        if len(fonts) != 1 or fonts[0].file_size > 16 * 1024 * 1024:
            raise ValueError("Expected one Katyou TrueType face.")
        data = archive.read(fonts[0])
    if ImageFont.truetype(BytesIO(data), 24).getname()[0] not in ("katyou", "花鳥風月"):
        raise ValueError("Unexpected typeface in katyou.zip")
    return data


@lru_cache(maxsize=32)
def face(size):
    return ImageFont.truetype(BytesIO(_font_bytes()), size)


def check_glyphs(text):
    font = face(32)
    missing = bytes(font.getmask(chr(0x10ffff)))
    for char in set(text):
        if not char.isspace():
            mask = bytes(font.getmask(char))
            if not any(mask) or mask == missing:
                raise ValueError(f"Missing UI glyph: {char!r} (U+{ord(char):04X})")
