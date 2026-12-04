"""Farm HUD atlas: crop mesh thumbnails, shop packets and original utility art.

Run with --preview for the labeled 64/48px contact sheet, or --check to verify
existing outputs without writing. Cell order is the runtime UV contract below.
The atlas is straight-alpha RGBA with integer-grid art and a transparent gutter.
"""

from __future__ import annotations

import argparse
import os
import tempfile
from hashlib import sha256
from io import BytesIO
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont
from farm_item_icons import PARTS, PACKETS, item_icon, source_hashes
import json


ROOT = Path(__file__).resolve().parents[2]
ATLAS_PATH = ROOT / "project/Resources/ui/farm_hud_icons.png"
PREVIEW_PATH = ROOT / "generated/codex_checks/farm_item_icons_20261019/icons_preview.png"
MANIFEST_PATH = ATLAS_PATH.with_suffix(".sources.json")
CELL = 64
COLUMNS = 8
ROWS = 7  # Four legacy rows plus the bottle thumbnail and 192px counter illustration.
PADDING = 4
OUTLINE = 2

# One shared palette; coordinates below are authored in final 64px cell space.
INK = "#26383c"
PAPER = "#f2e8c9"
PAPER_SHADE = "#cbbc94"
WHITE = "#fff5dc"
METAL = "#91adb3"
METAL_SHADE = "#617e89"
METAL_LIGHT = "#d2e3df"
WOOD = "#bc804c"
WOOD_SHADE = "#855438"
WOOD_LIGHT = "#e0b16a"
GREEN = "#5e9d62"
GREEN_SHADE = "#356c55"
GREEN_LIGHT = "#a8cc78"
RED = "#df6354"
RED_SHADE = "#b44149"
RED_LIGHT = "#f59b76"
ORANGE = "#ee9d47"
ORANGE_SHADE = "#c77537"
ORANGE_LIGHT = "#ffd077"
BLUE = "#59b5cf"
BLUE_SHADE = "#337d9e"
BLUE_LIGHT = "#b6e9e8"
GOLD = "#e8bd55"
GOLD_SHADE = "#bb873d"
GOLD_LIGHT = "#ffe69a"
TRANSPARENT = (0, 0, 0, 0)


def polygon(draw, points, fill, outline=INK, width=OUTLINE):
    draw.polygon(points, fill=fill, outline=outline, width=width)


def rectangle(draw, box, fill, outline=INK, width=OUTLINE):
    draw.rectangle(box, fill=fill, outline=outline, width=width)


def ellipse(draw, box, fill, outline=INK, width=OUTLINE):
    draw.ellipse(box, fill=fill, outline=outline, width=width)


def line(draw, points, fill, width=OUTLINE):
    draw.line(points, fill=fill, width=width)


def hoe(draw):
    # A long shaft ends in one broad, downturned blade, never a two-ended pick.
    polygon(draw, [(12, 51), (16, 55), (43, 20), (38, 16)], WOOD)
    line(draw, [(16, 50), (38, 21)], WOOD_LIGHT)
    polygon(draw, [(34, 14), (39, 9), (53, 15), (55, 27), (44, 32),
                   (41, 23), (36, 21)], METAL)
    polygon(draw, [(43, 20), (52, 17), (53, 26), (45, 29)], METAL_SHADE, None)
    line(draw, [(39, 13), (49, 17)], METAL_LIGHT)
    line(draw, [(45, 29), (52, 26)], METAL_LIGHT)
    rectangle(draw, (34, 19, 40, 23), WOOD_SHADE)


def watering_can(draw):
    polygon(draw, [(13, 21), (8, 23), (6, 29), (7, 38), (13, 43),
                   (20, 40), (21, 24)], METAL)
    polygon(draw, [(13, 27), (11, 30), (12, 36), (16, 37), (16, 27)], TRANSPARENT)
    polygon(draw, [(36, 35), (43, 30), (49, 20), (54, 23), (49, 37),
                   (39, 44)], BLUE)
    polygon(draw, [(47, 18), (51, 15), (58, 22), (55, 27)], METAL)
    line(draw, [(51, 18), (55, 22)], METAL_LIGHT)
    polygon(draw, [(17, 24), (34, 24), (40, 31), (40, 48), (35, 53),
                   (17, 53), (13, 48), (13, 30)], BLUE)
    polygon(draw, [(33, 28), (38, 32), (38, 47), (34, 51), (29, 51)], BLUE_SHADE, None)
    line(draw, [(17, 32), (17, 45)], BLUE_LIGHT, 3)
    ellipse(draw, (18, 20, 34, 28), METAL)
    ellipse(draw, (22, 22, 30, 25), INK, None)


def seed_bag(draw):
    polygon(draw, [(23, 18), (20, 9), (29, 11), (35, 8), (43, 10),
                   (39, 19)], PAPER)
    polygon(draw, [(23, 21), (39, 21), (47, 33), (49, 47), (44, 54),
                   (20, 54), (15, 49), (16, 36)], PAPER)
    polygon(draw, [(39, 24), (44, 34), (47, 47), (42, 52), (37, 52)], PAPER_SHADE, None)
    rectangle(draw, (21, 18, 41, 23), WOOD)
    line(draw, [(25, 39), (32, 44), (38, 35)], GREEN_SHADE, 3)
    polygon(draw, [(32, 39), (24, 37), (22, 30), (30, 31), (33, 35)], GREEN)
    polygon(draw, [(33, 38), (34, 30), (41, 28), (40, 35)], GREEN_LIGHT)
    ellipse(draw, (21, 45, 25, 49), WOOD_SHADE, None)
    ellipse(draw, (29, 47, 33, 50), WOOD_SHADE, None)


def harvest_basket(draw):
    draw.arc((16, 8, 48, 43), 180, 360, fill=INK, width=6)
    draw.arc((18, 10, 46, 41), 180, 360, fill=WOOD_LIGHT, width=2)
    polygon(draw, [(16, 25), (13, 16), (19, 18), (22, 13), (25, 23)], GREEN)
    polygon(draw, [(15, 24), (24, 21), (33, 43), (23, 45)], ORANGE)
    line(draw, [(20, 28), (24, 27)], ORANGE_LIGHT)
    ellipse(draw, (27, 23, 48, 44), RED)
    polygon(draw, [(34, 27), (30, 23), (36, 23), (39, 18), (40, 24),
                   (46, 25), (40, 28)], GREEN_SHADE)
    rectangle(draw, (31, 30, 34, 33), RED_LIGHT, None)
    polygon(draw, [(40, 36), (45, 24), (54, 22), (51, 32)], GREEN_LIGHT)
    polygon(draw, [(10, 34), (54, 34), (49, 52), (45, 55), (18, 55),
                   (14, 51)], WOOD)
    polygon(draw, [(43, 38), (51, 38), (47, 51), (43, 53)], WOOD_SHADE, None)
    for x in (21, 30, 39):
        line(draw, [(x, 40), (x + 1, 51)], WOOD_LIGHT, 3)
    line(draw, [(16, 46), (48, 46)], WOOD_SHADE)
    rectangle(draw, (9, 33, 55, 39), WOOD_LIGHT)


def water_drop(draw):
    polygon(draw, [(32, 7), (40, 19), (48, 30), (52, 40), (50, 48),
                   (44, 54), (33, 57), (22, 54), (15, 47), (13, 39),
                   (17, 29), (26, 17)], BLUE)
    polygon(draw, [(42, 29), (49, 40), (47, 47), (41, 52), (31, 54),
                   (24, 51), (37, 48), (43, 41)], BLUE_SHADE, None)
    line(draw, [(27, 25), (22, 34), (21, 40)], BLUE_LIGHT, 4)
    rectangle(draw, (23, 44, 26, 47), BLUE_LIGHT, None)


def sprout(draw):
    polygon(draw, [(13, 48), (22, 43), (43, 43), (53, 49), (51, 54),
                   (12, 54), (9, 51)], WOOD)
    line(draw, [(18, 49), (26, 48)], WOOD_LIGHT)
    line(draw, [(32, 46), (32, 25)], INK, 6)
    line(draw, [(32, 45), (32, 25)], GREEN_SHADE)
    polygon(draw, [(30, 34), (20, 33), (12, 26), (10, 17), (20, 18),
                   (29, 24), (32, 30)], GREEN)
    polygon(draw, [(33, 28), (34, 17), (42, 11), (54, 10), (52, 21),
                   (44, 28)], GREEN_LIGHT)
    line(draw, [(17, 24), (28, 30)], GREEN_LIGHT)
    line(draw, [(37, 24), (46, 17)], GREEN_SHADE)


def calendar(draw):
    polygon(draw, [(12, 13), (51, 13), (54, 16), (54, 52), (51, 55),
                   (12, 55), (9, 52), (9, 16)], PAPER)
    rectangle(draw, (10, 14, 53, 26), RED)
    line(draw, [(13, 28), (50, 28)], PAPER_SHADE)
    rectangle(draw, (18, 8, 23, 19), METAL_LIGHT)
    rectangle(draw, (40, 8, 45, 19), METAL_LIGHT)
    for x, y in ((17, 33), (28, 33), (39, 33), (17, 44), (28, 44)):
        rectangle(draw, (x, y, x + 5, y + 5), METAL_SHADE, None)
    rectangle(draw, (38, 43, 47, 51), GREEN)


def coin(draw):
    polygon(draw, [(23, 9), (40, 9), (51, 19), (55, 31), (52, 45),
                   (41, 55), (24, 55), (13, 47), (8, 33), (12, 19)], GOLD_SHADE)
    polygon(draw, [(23, 10), (38, 10), (48, 18), (52, 30), (48, 42),
                   (38, 51), (23, 51), (13, 42), (9, 30), (13, 18)], GOLD)
    ellipse(draw, (16, 16, 45, 45), GOLD, GOLD_SHADE)
    polygon(draw, [(31, 20), (40, 30), (31, 41), (22, 30)], GOLD_LIGHT)
    line(draw, [(16, 19), (22, 14), (34, 14)], GOLD_LIGHT, 3)
    line(draw, [(45, 47), (48, 44)], GOLD_LIGHT)


def terrain_steps(draw):
    polygon(draw, [(8, 43), (23, 43), (23, 29), (38, 29), (38, 15),
                   (55, 15), (55, 54), (8, 54)], WOOD)
    rectangle(draw, (8, 41, 23, 46), GREEN)
    rectangle(draw, (23, 27, 38, 32), GREEN)
    rectangle(draw, (38, 13, 55, 18), GREEN_LIGHT)
    line(draw, [(25, 35), (25, 51)], WOOD_SHADE)
    line(draw, [(40, 22), (40, 51)], WOOD_SHADE)
    line(draw, [(12, 50), (18, 50)], WOOD_LIGHT)
    line(draw, [(29, 38), (34, 38)], WOOD_LIGHT)
    line(draw, [(45, 25), (50, 25)], WOOD_LIGHT)


def pause(draw):
    rectangle(draw, (14, 11, 27, 53), GOLD)
    rectangle(draw, (37, 11, 50, 53), GOLD)
    line(draw, [(18, 15), (18, 48)], GOLD_LIGHT, 3)
    line(draw, [(41, 15), (41, 48)], GOLD_LIGHT, 3)


def play(draw):
    polygon(draw, [(17, 9), (54, 30), (54, 34), (17, 55), (13, 53),
                   (13, 11)], GREEN)
    line(draw, [(18, 16), (18, 45)], GREEN_LIGHT, 3)
    line(draw, [(23, 47), (47, 33)], GREEN_SHADE, 3)


def overview_camera(draw):
    polygon(draw, [(9, 47), (31, 37), (55, 47), (33, 57)], GREEN)
    line(draw, [(19, 43), (42, 53)], GREEN_LIGHT)
    line(draw, [(42, 42), (20, 52)], GREEN_SHADE)
    line(draw, [(22, 33), (16, 42)], METAL_SHADE)
    line(draw, [(42, 33), (48, 42)], METAL_SHADE)
    polygon(draw, [(12, 15), (21, 15), (24, 10), (36, 10), (40, 15),
                   (51, 15), (53, 18), (53, 32), (50, 35), (13, 35),
                   (10, 32), (10, 18)], METAL)
    ellipse(draw, (23, 16, 41, 33), METAL_SHADE)
    ellipse(draw, (27, 20, 37, 30), BLUE)
    rectangle(draw, (29, 22, 32, 24), BLUE_LIGHT, None)
    rectangle(draw, (15, 19, 19, 22), PAPER, None)


def follow_person(draw):
    # Corner brackets express target-follow; the camera icon instead shows land.
    for points in ([(17, 23), (9, 23), (9, 13), (17, 13)],
                   [(47, 13), (55, 13), (55, 23), (47, 23)],
                   [(9, 43), (9, 53), (18, 53)],
                   [(46, 53), (55, 53), (55, 43)]):
        line(draw, points, INK, 5)
        line(draw, points, GOLD, 2)
    ellipse(draw, (25, 10, 39, 24), PAPER)
    polygon(draw, [(25, 28), (38, 28), (44, 38), (40, 42), (37, 36),
                   (37, 43), (42, 54), (34, 54), (31, 45), (28, 54),
                   (21, 54), (26, 41), (25, 36), (21, 42), (16, 38)], BLUE)
    line(draw, [(29, 31), (34, 31)], BLUE_LIGHT)


def menu(draw):
    for y in (13, 28, 43):
        rectangle(draw, (10, y, 16, y + 7), GOLD)
        rectangle(draw, (22, y, 54, y + 7), PAPER)
        line(draw, [(25, y + 2), (50, y + 2)], WHITE)


def shop(draw):
    # The packet and striped canopy must each read at the 40px HUD size.
    rectangle(draw, (10, 20, 53, 55), GREEN_SHADE)
    rectangle(draw, (10, 21, 16, 54), WOOD)
    rectangle(draw, (47, 21, 53, 54), WOOD)
    polygon(draw, [(16, 6), (48, 6), (58, 18), (58, 23), (55, 26),
                   (49, 26), (46, 23), (42, 26), (36, 26), (32, 23),
                   (28, 26), (22, 26), (18, 23), (15, 26), (9, 26),
                   (5, 23), (5, 18)], RED)
    polygon(draw, [(23, 8), (29, 8), (28, 22), (25, 24), (22, 24),
                   (20, 21), (20, 18)], WHITE, None)
    polygon(draw, [(35, 8), (41, 8), (44, 18), (44, 21), (41, 24),
                   (38, 24), (36, 22)], WHITE, None)
    line(draw, [(9, 18), (54, 18)], RED_SHADE, 1)
    polygon(draw, [(17, 26), (42, 23), (46, 50), (20, 53)], WHITE)
    polygon(draw, [(19, 28), (40, 25), (41, 29), (20, 32)], ORANGE, None)
    polygon(draw, [(30, 41), (24, 39), (22, 34), (28, 34), (32, 38)], GREEN_SHADE, None)
    polygon(draw, [(31, 39), (33, 32), (40, 30), (39, 36), (34, 40)], GREEN_SHADE, None)
    line(draw, [(32, 38), (32, 44)], GREEN_SHADE, 2)
    polygon(draw, [(26, 48), (27, 44), (32, 41), (37, 41), (36, 46),
                   (32, 49), (28, 50)], ORANGE, WOOD_SHADE, 1)
    rectangle(draw, (7, 51, 56, 57), WOOD)
    line(draw, [(10, 53), (53, 53)], WOOD_LIGHT, 2)


def rank_rosette(draw):
    polygon(draw, [(20, 33), (31, 39), (25, 57), (20, 51), (13, 52)], RED)
    polygon(draw, [(33, 39), (43, 33), (51, 52), (43, 51), (38, 57)], RED)
    polygon(draw, [(32, 7), (38, 11), (45, 11), (47, 18), (53, 23),
                   (49, 30), (49, 37), (42, 40), (37, 46), (30, 43),
                   (23, 46), (18, 40), (11, 37), (12, 30), (9, 23),
                   (15, 18), (17, 11), (24, 11)], GOLD)
    ellipse(draw, (18, 14, 44, 40), GOLD_SHADE)
    polygon(draw, [(31, 18), (35, 24), (41, 25), (36, 30), (37, 36),
                   (31, 33), (25, 36), (26, 30), (21, 25), (28, 24)], GOLD_LIGHT)


def canal(draw):
    polygon(draw, [(10, 12), (52, 12), (56, 16), (56, 51), (51, 55),
                   (12, 55), (8, 51), (8, 16)], WOOD)
    polygon(draw, [(25, 13), (41, 13), (41, 28), (37, 33), (37, 54),
                   (21, 54), (21, 32), (25, 27)], BLUE)
    polygon(draw, [(35, 15), (39, 15), (39, 27), (35, 32), (35, 52),
                   (30, 52), (30, 32), (35, 26)], BLUE_SHADE, None)
    line(draw, [(29, 18), (29, 27), (26, 31), (26, 46)], BLUE_LIGHT)
    line(draw, [(12, 19), (20, 19)], GREEN_LIGHT, 3)
    line(draw, [(44, 43), (52, 43)], GREEN_LIGHT, 3)
    line(draw, [(12, 34), (18, 34)], WOOD_LIGHT)


def water_source(draw):
    polygon(draw, [(9, 48), (15, 43), (47, 43), (55, 48), (53, 54),
                   (42, 57), (19, 56), (9, 53)], BLUE)
    polygon(draw, [(11, 41), (14, 24), (21, 19), (26, 10), (37, 8),
                   (46, 18), (51, 32), (50, 43), (42, 47), (18, 47)], METAL)
    polygon(draw, [(37, 12), (44, 20), (48, 33), (47, 43), (38, 45),
                   (35, 31), (39, 24)], METAL_SHADE, None)
    line(draw, [(20, 25), (29, 21), (30, 15)], METAL_LIGHT, 3)
    polygon(draw, [(26, 30), (33, 27), (39, 31), (39, 39), (25, 39)], INK)
    polygon(draw, [(29, 33), (36, 33), (37, 44), (43, 50), (39, 54),
                   (26, 54), (22, 50), (28, 44)], BLUE)
    line(draw, [(32, 35), (32, 45), (29, 49)], BLUE_LIGHT, 3)
    line(draw, [(13, 51), (19, 51)], BLUE_LIGHT)


def back(draw):
    polygon(draw, [(29, 12), (9, 30), (9, 34), (29, 52), (33, 48),
                   (33, 40), (54, 40), (54, 24), (33, 24), (33, 16)], PAPER)
    line(draw, [(17, 31), (28, 21)], WHITE, 3)
    line(draw, [(35, 36), (50, 36)], PAPER_SHADE, 3)


def check(draw):
    polygon(draw, [(8, 32), (14, 25), (25, 36), (47, 12), (55, 19),
                   (25, 53)], GREEN)
    line(draw, [(13, 31), (25, 43), (48, 19)], GREEN_LIGHT, 3)


def turn_arrow(draw, mirror):
    def points(vertices):
        return [(CELL - 1 - x, y) if mirror else (x, y) for x, y in vertices]

    polygon(draw, points([(26, 9), (8, 25), (26, 40), (26, 30), (38, 30),
                          (44, 34), (46, 39), (44, 44), (36, 48), (39, 55),
                          (49, 51), (55, 44), (56, 35), (52, 27), (44, 21),
                          (26, 20)]), METAL)
    line(draw, points([(16, 25), (23, 19)]), METAL_LIGHT, 3)
    line(draw, points([(31, 24), (42, 24), (48, 29)]), METAL_LIGHT, 3)
    line(draw, points([(49, 39), (47, 46), (42, 49)]), METAL_SHADE, 3)


def undo(draw):
    turn_arrow(draw, mirror=False)


def redo(draw):
    turn_arrow(draw, mirror=True)


def plus(draw):
    polygon(draw, [(25, 10), (39, 10), (39, 25), (54, 25), (54, 39),
                   (39, 39), (39, 54), (25, 54), (25, 39), (10, 39),
                   (10, 25), (25, 25)], GREEN)
    line(draw, [(29, 15), (29, 29), (15, 29)], GREEN_LIGHT, 3)


def minus(draw):
    rectangle(draw, (10, 25, 54, 39), GOLD)
    line(draw, [(15, 29), (49, 29)], GOLD_LIGHT, 3)


def close(draw):
    polygon(draw, [(18, 10), (32, 24), (46, 10), (54, 18), (40, 32),
                   (54, 46), (46, 54), (32, 40), (18, 54), (10, 46),
                   (24, 32), (10, 18)], RED)
    line(draw, [(17, 17), (30, 30)], RED_LIGHT, 3)
    line(draw, [(46, 17), (36, 27)], RED_LIGHT, 3)


def inventory_crate(draw):
    polygon(draw, [(9, 19), (31, 9), (55, 19), (55, 48), (32, 57),
                   (9, 47)], WOOD)
    polygon(draw, [(9, 19), (31, 9), (55, 19), (32, 29)], WOOD_LIGHT)
    polygon(draw, [(32, 29), (55, 19), (55, 48), (32, 57)], WOOD_SHADE)
    line(draw, [(13, 29), (29, 36)], WOOD_SHADE)
    line(draw, [(13, 39), (29, 46)], WOOD_SHADE)
    line(draw, [(36, 36), (51, 30)], WOOD_LIGHT)
    line(draw, [(36, 46), (51, 40)], WOOD_LIGHT)
    polygon(draw, [(13, 24), (18, 26), (28, 48), (28, 52), (23, 50),
                   (13, 29)], WOOD_LIGHT)
    line(draw, [(22, 14), (44, 24)], WOOD_SHADE)
    line(draw, [(18, 20), (28, 24), (45, 17)], PAPER)


def spray_bottle(size):
    # One original drawing for both viewing distances. The negative space below
    # the nozzle and the curved trigger distinguish a sprayer from a seed packet.
    s = 6
    art = Image.new("RGBA", (64*s, 64*s))
    d = ImageDraw.Draw(art)

    def poly(points, color):
        d.polygon([(x*s, y*s) for x, y in points], fill=color)

    def path(points, color, width):
        d.line([(x*s, y*s) for x, y in points], fill=color, width=round(width*s), joint="curve")

    deep, teal, mint = "#19454a", "#227a75", "#71b6a5"
    # Blow-moulded bottle: narrow indented grip, sloping shoulders and a broad foot.
    shell=[(34,17),(44,17),(44,25),(42,27),(43,32),(49,37),(51,41),(51,54),
           (49,58),(45,59),(23,59),(20,57),(19,54),(20,42),(22,38),
           (27,34),(31,30),(33,25)]
    poly(shell,INK)
    poly([(35,19),(42,19),(42,25),(40,27),(41,33),(48,39),(49,42),(49,54),
          (47,56),(44,57),(24,57),(22,55),(22,42),(25,38),(32,32),(35,26)],"#e6eee5")
    poly([(40,26),(42,25),(40,29),(42,33),(48,39),(49,42),(49,54),
          (46,57),(25,57),(23,55),(41,54),(45,52),(45,41),(37,34)],"#adbfba")
    path([(24,42),(25,39),(32,33)],"#ffffff",1.4)
    # Wrap label with a shield and a single white leaf; no brand or copied lettering.
    poly([(21,40),(46,39),(50,41),(50,52),(45,54),(21,54)],teal)
    poly([(44,39),(50,41),(50,52),(45,54)],deep)
    path([(22,52),(44,52),(49,51)],"#f4c566",1.2)
    poly([(27,42),(33,40),(39,42),(38,47),(34,51),(29,49)],"#f4ead0")
    poly([(29,47),(31,43),(36,42),(35,46),(32,48)],teal)
    # Pump with rear palm rest, adjustable nozzle and amber finger lever.
    poly([(22,12),(32,12),(32,16),(28,17),(25,22),(20,24),(18,22),(22,18)],INK)
    poly([(24,14),(30,14),(27,16),(24,21),(20,22),(24,17)],"#e6aa4f")
    poly([(13,8),(22,8),(28,6),(40,5),(46,6),(49,9),(50,14),(44,13),
          (42,18),(33,18),(31,13),(24,13),(20,15),(13,15)],deep)
    poly([(19,9),(29,8),(39,6.5),(44,7.5),(47,9),(48,12),(42,11),(40,15),
          (35,15),(33,11),(23,11),(20,13)],teal)
    path([(24,9),(37,7.5),(42,7.5)],mint,1.1)
    poly([(12,8),(18,8),(18,15),(12,15)],INK)
    poly([(13,9),(16,9),(16,14),(13,14)],"#e8ad57")
    poly([(32,17),(44,17),(44,22),(32,22)],deep)
    path([(33,18),(43,18)],mint,1)
    for x in (34,37,40):
        path([(x,19),(x,21)],teal,1)
    return art.resize((size,size),Image.Resampling.LANCZOS)


# Append/reorder only with a coordinated runtime index change.
ICONS = (
    ("hoe", hoe),
    ("watering_can", watering_can),
    ("seed_bag", seed_bag),
    ("harvest_basket", harvest_basket),
    ("carrot", None),
    ("tomato", None),
    ("pumpkin", None),
    ("water_drop", water_drop),
    ("sprout", sprout),
    ("calendar", calendar),
    ("coin", coin),
    ("terrain_steps", terrain_steps),
    ("pause", pause),
    ("play", play),
    ("overview_camera", overview_camera),
    ("follow_person", follow_person),
    ("menu", menu),
    ("shop", shop),
    ("seed_carrot", None),
    ("seed_tomato", None),
    ("seed_pumpkin", None),
    ("rank_rosette", rank_rosette),
    ("canal", canal),
    ("water_source", water_source),
    ("back", back),
    ("check", check),
    ("undo", undo),
    ("redo", redo),
    ("plus", plus),
    ("minus", minus),
    ("close", close),
    ("inventory_crate", inventory_crate),
    ("fungicide", None),
)


def generate_atlas():
    if len(ICONS) != 33 or len({name for name, _ in ICONS}) != len(ICONS):
        raise ValueError("Icon order or shelf-art region changed")
    atlas = Image.new("RGBA", (COLUMNS * CELL, ROWS * CELL))
    for index, (name, paint) in enumerate(ICONS):
        cell = Image.new("RGBA", (CELL, CELL))
        if name == "fungicide":
            cell = spray_bottle(CELL)
            # Remove invisible resampling tails at the edge of the cell.
            cell.putalpha(cell.getchannel("A").point(lambda a: 0 if a < 8 else a))
        elif name in PARTS or name in PACKETS:
            cell = item_icon(name)
        else:
            if paint is None:
                raise ValueError(f"Missing icon painter: {name}")
            paint(ImageDraw.Draw(cell))
        bounds = cell.getchannel("A").getbbox()
        if bounds is None or not (
            PADDING <= bounds[0] < bounds[2] <= CELL - PADDING
            and PADDING <= bounds[1] < bounds[3] <= CELL - PADDING
        ):
            raise ValueError(f"{index}:{name} violates the transparent gutter: {bounds}")
        atlas.paste(cell, (index % COLUMNS * CELL, index // COLUMNS * CELL))
    atlas.paste(spray_bottle(3*CELL), (CELL,4*CELL))
    return atlas


def generate_preview(atlas):
    # Built-in bitmap font avoids machine-specific font discovery/rasterization.
    font = ImageFont.load_default_imagefont()
    margin, tile_width, tile_height, header = 20, 146, 122, 52
    width = margin * 2 + COLUMNS * tile_width
    section_height = ((len(ICONS)+COLUMNS-1)//COLUMNS) * tile_height + header
    preview = Image.new("RGB", (width, section_height * 2), "#26383c")
    draw = ImageDraw.Draw(preview)
    for section, (background, foreground) in enumerate(
        (("#26383c", "#f2e8c9"), ("#e5e9df", "#26383c"))
    ):
        top = section * section_height
        draw.rectangle((0, top, width - 1, top + section_height - 1), fill=background)
        draw.text((margin, top + 17), "ITEM-DERIVED FARM HUD | 64px / 48px | fixed indices 00-32",
                  fill=foreground, font=font)
        for index, (name, _) in enumerate(ICONS):
            x = margin + index % COLUMNS * tile_width
            y = top + header + index // COLUMNS * tile_height
            source = (index % COLUMNS * CELL, index // COLUMNS * CELL)
            cell = atlas.crop((*source, source[0] + CELL, source[1] + CELL))
            preview.paste(cell, (x, y), cell)
            small = cell.resize((48, 48), Image.Resampling.LANCZOS)
            preview.paste(small, (x + 76, y + 8), small)
            draw.text((x + 1, y + 72), f"{index:02d} {name}", fill=foreground, font=font)
    return preview


def png_bytes(image):
    output = BytesIO()
    image.save(output, format="PNG", optimize=False, compress_level=9)
    return output.getvalue()


def emit(path, image, check):
    data = png_bytes(image)
    if check:
        if not path.is_file() or path.read_bytes() != data:
            raise SystemExit(f"FAIL: missing or stale output: {path}")
    else:
        path.parent.mkdir(parents=True, exist_ok=True)
        # A failed write must leave the last usable runtime texture intact.
        with tempfile.NamedTemporaryFile(dir=path.parent, suffix=".tmp", delete=False) as temp:
            temporary = Path(temp.name)
            temp.write(data)
        try:
            os.replace(temporary, path)
        finally:
            temporary.unlink(missing_ok=True)
    print(f"{'PASS' if check else 'WROTE'} {path} | {len(data)} bytes | SHA256 {sha256(data).hexdigest()}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--preview", action="store_true", help="Include the labeled 64/48px contact sheet")
    parser.add_argument("--check", action="store_true", help="Verify exact PNG bytes without writing")
    args = parser.parse_args()
    atlas = generate_atlas()
    emit(ATLAS_PATH, atlas, args.check)
    provenance = json.dumps({
        "method": "offline orthographic mesh thumbnails and exact shop packet fronts",
        "sources": source_hashes(),
        "atlas_sha256": sha256(png_bytes(atlas)).hexdigest(),
        "unchanged_tool_art": ["hoe", "watering_can", "seed_bag", "harvest_basket"],
    }, indent=2) + "\n"
    if args.check:
        if not MANIFEST_PATH.is_file() or MANIFEST_PATH.read_text(encoding="utf-8") != provenance:
            raise SystemExit("FAIL: missing or stale item-icon provenance")
    else:
        MANIFEST_PATH.write_text(provenance, encoding="utf-8")
    if args.preview:
        emit(PREVIEW_PATH, generate_preview(atlas), args.check)
    print(f"PASS: {len(ICONS)} icons and shelf art, {atlas.width}x{atlas.height} RGBA")


if __name__ == "__main__":
    main()
