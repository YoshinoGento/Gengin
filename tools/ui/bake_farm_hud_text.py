"""Bake the detailed HUD with the player UI face; retain its authored colours and shadow."""
import json
from pathlib import Path
from PIL import Image, ImageDraw
from katyou_font import check_glyphs, face, HUD_STROKE

PROJECT = Path(__file__).resolve().parents[2] / "project"


def rgba(values):
    return tuple(round(value * 255) for value in values)


def main():
    table = json.loads((PROJECT / "Resources/text_textures.json").read_text(encoding="utf-8"))
    labels = [row for row in table["textTextures"] if row["id"].startswith("hud_")]
    check_glyphs("".join(row["text"] for row in labels))
    for row in labels:
        text = row["text"]
        font = face(row["fontSize"])
        px, py = row["padding"]
        dx, dy = row.get("shadowOffset", (4, 4))
        left, top, right, bottom = font.getbbox(text, anchor="ls")
        size = (right-left+2*px+abs(dx), bottom-top+2*py+abs(dy))
        image = Image.new("RGBA", size)
        pen = ImageDraw.Draw(image)
        x, y = px-left-min(0, dx), py-top-min(0, dy)
        for ox, oy, color in [(dx, dy, row.get("shadowColor", (0,0,0,.6))),
                              (0, 0, row.get("color", (1,1,1,1)))]:
            pen.text((x+ox, y+oy), text, font=font, anchor="ls", fill=rgba(color), stroke_width=HUD_STROKE)
        image.save(PROJECT / row["output"])
    print(f"Baked {len(labels)} HUD labels")


if __name__ == "__main__":
    main()
