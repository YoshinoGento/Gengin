"""Place a single line by its visible ink, independently of the font bearings."""
from PIL import Image


def line_ink(font, text):
    mask, _ = font.getmask2(text, mode="L")
    ink = Image.frombytes("L", mask.size, bytes(mask))
    return ink.crop(ink.getbbox())


def centered_ink(image, box, ink, color):
    x, y, w, h = box
    if not (0 < ink.width <= w and 0 < ink.height <= h):
        raise ValueError(f"Line {ink.size} does not fit {box}")
    image.paste(color, (x + (w - ink.width)//2, y + (h - ink.height)//2), ink)
