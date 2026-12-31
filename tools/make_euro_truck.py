"""Draws the lorry with logs of the European Challenge, a Mercedes-Benz 1320, front and back (src/euro_truck.h).

One drawing of its own in two sets of colours: the Amiga's (12 bits) and the 16 of the EGA, there with a pattern of two
colours for each, like the fields of a chessboard.

usage: python tools/make_euro_truck.py [preview.png]
"""
import math
import random
import sys
from pathlib import Path

from PIL import Image, ImageDraw

W, H = 112, 123
K, BL, GR, RD, BR, LG, DG, LB, CY, LR, YL, WH = 0, 1, 2, 4, 6, 7, 8, 9, 11, 12, 14, 15
# name: the Amiga's colour, the EGA's two
COLOUR = {
    "black": (0x222233, K, K), "dark": (0x333344, K, DG), "frame": (0x444455, DG, DG), "flap": (0x555566, DG, DG),
    "steel": (0x777788, LG, DG), "grey": (0x9999AA, LG, LG), "light": (0xCCCCDD, WH, LG), "white": (0xFFFFFF, WH, WH),
    "bark": (0xCC6644, BR, BR), "ring": (0xEE9911, BR, BR), "wood": (0x9999AA, YL, YL), "pink": (0xFF9977, YL, YL),
    "deep": (0xAA6633, BR, K), "shadow": (0x884433, K, BR), "rope": (0x777788, WH, WH), "ropeshade": (0x444455, K, K),
    "night": (0x223377, BL, BL), "blue": (0x3355BB, BL, LB), "sky": (0x5577DD, LB, LB), "shine": (0x88AAFF, LB, LG),
    "pane": (0x445566, K, BL), "pane2": (0x667788, BL, DG), "gleam": (0x99AABB, CY, BL), "skin": (0xEEAA77, LR, LR), "skinshade": (0xBB7744, BR, BR),
    "hair": (0x553322, BR, K), "mouth": (0xAA4433, RD, RD), "cap": (0xCC2222, RD, RD), "capshade": (0x771111, RD, K),
    "shirt": (0xCCCCDD, LG, LG), "shirtshade": (0x8888AA, DG, LG), "red": (0xCC2222, RD, RD), "bright": (0xFF6666, LR, LR), "amber": (0xFF9911, YL, LR),
    "yellow": (0xFFDD33, YL, YL), "glass": (0x33BBFF, CY, CY), "dim": (0x9999AA, DG, DG), "pale": (0xDDDDEE, LG, LG),
}
NAMES = list(COLOUR)
EGA = [0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
       0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF]
CLEAR = 255
rnd = random.Random(1320)
DIGIT = {"S": ("111", "100", "111", "001", "111"), "1": ("010", "110", "010", "010", "111"),
         "3": ("111", "001", "011", "001", "111"), "2": ("111", "001", "111", "100", "111"),
         "0": ("111", "101", "101", "101", "111"), " ": ("0", "0", "0", "0", "0")}


PAINT = {"c": "cap", "C": "capshade", "y": "yellow", "h": "hair", "s": "skin", "k": "skinshade", "w": "white", "b": "black",
         "m": "mouth", "S": "shirt", "T": "shirtshade", "n": "night", "B": "black", "1": "flap", "2": "dim", "3": "pale", "4": "white"}
DRIVER = ["....ccccccc....",
          "...cccyyyccc...",
          "...ccccccccc...",
          "..CCCCCCCCCCC..",
          "...hsssssssh...",
          "...hhhssshhh...",
          "..kswbssswbsk..",
          "..ksssskssssk..",
          "...sssskssss...",
          "...sshhhhhss...",
          "...kssmmmssk...",
          "....ksssssk....",
          ".....kkkkk.....",
          "...SSTkskTSS...",
          ".SSnSSTkTSSnSS.",
          "SSSnSSSTSSSnSSS",
          "SSSnSSSTSSSnSSS"]


def star():
    """The star in its ring, 20 x 16 pixels, each a fifth higher than wide; the edges are smoothed, and the right half is
    the mirror image of the left one."""
    n, rows = 12, []
    for y in range(16):
        half = ""
        for x in range(10):
            hits = 0
            for k in range(n * n):
                px, py = x + (k % n + 0.5) / n - 10, (y + (k // n + 0.5) / n - 8) * 1.2
                d = math.hypot(px, py)
                on = 8.5 <= d <= 9.6
                for a in (-90, 30, 150):                                # an arm: from the middle to the ring, ever thinner
                    ux, uy = math.cos(math.radians(a)), math.sin(math.radians(a))
                    along, off = px * ux + py * uy, abs(py * ux - px * uy)
                    on = on or (0 <= along <= 9 and off <= 1.9 - 0.13 * along)
                hits += on
            q = hits / (n * n)
            half += " " if math.hypot(x - 9.5, (y - 7.5) * 1.2) > 10 and q < 0.15 else "B1234"[min(4, int(q * 4.6))]
        rows.append(half + half[::-1])
    return rows


class Picture:
    def __init__(self):
        self.im = Image.new("P", (W, H), CLEAR)
        self.d = ImageDraw.Draw(self.im)

    def box(self, x0, y0, x1, y1, c):
        self.d.rectangle((x0, y0, x1, y1), fill=NAMES.index(c))

    def both(self, x0, y0, x1, y1, c):
        """The same on the left and on the right."""
        self.box(x0, y0, x1, y1, c)
        self.box(W - 1 - x1, y0, W - 1 - x0, y1, c)

    def poly(self, points, c):
        self.d.polygon(points, fill=NAMES.index(c))

    def both_poly(self, points, c):
        self.poly(points, c)
        self.poly([(W - 1 - x, y) for x, y in points], c)

    def dot(self, x, y, c):
        if 0 <= x < W and 0 <= y < H:
            self.im.putpixel((x, y), NAMES.index(c))

    def pixels(self, x0, y0, rows, paint):
        for y, row in enumerate(rows):
            for x, c in enumerate(row):
                if c in paint:
                    self.dot(x0 + x, y0 + y, paint[c])

    def text(self, x, y, s, c):
        for ch in s:
            for r, row in enumerate(DIGIT[ch]):
                for k, bit in enumerate(row):
                    if bit == "1":
                        self.dot(x + k, y + r, c)
            x += len(DIGIT[ch][0]) + 1

    def log(self, cx, cy, rx, ry, deep=False):
        """The cut end of a trunk: bark, then rings around a heart that isn't quite in the middle. deep: further in."""
        into = {"bark": "shadow", "ring": "deep", "wood": "shadow", "pink": "deep", "shadow": "dark"}
        p1, p2, hx, hy = rnd.uniform(0, 6), rnd.uniform(0, 6), rnd.uniform(-2, 2), rnd.uniform(-1.5, 1.5)
        for y in range(int(cy - ry) - 2, int(cy + ry) + 3):
            for x in range(int(cx - rx) - 2, int(cx + rx) + 3):
                dx, dy = (x - cx) / rx, (y - cy) / ry
                a = math.atan2(dy, dx)
                r = math.hypot(dx, dy) / (1 + 0.035 * math.sin(3 * a + p1) + 0.025 * math.sin(5 * a + p2))
                if r > 1:
                    continue
                edge = 2.2 / rx
                if r > 1 - edge:
                    c = "bark" if dy < 0.55 or r < 1 - edge / 2 else "shadow"
                elif r > 1 - 1.6 * edge:
                    c = "ring"
                else:
                    q = math.hypot(x - cx - hx * (1 - r), (y - cy - hy * (1 - r)) * 1.2)
                    c = "bark" if q < 1.5 else "pink" if rnd.random() < 0.13 else "ring" if int(q) % 2 else "wood"
                self.dot(x, y, into[c] if deep else c)

    def load(self):
        """The logs, their stakes and the ropes over the lower ones: two layers of thinner trunks than in America."""
        self.poly([(12, 50), (26, 34), (40, 26), (80, 30), (90, 38), (99, 50), (99, 84), (12, 84)], "black")
        for t in ((40, 40, 10, 8), (71, 41, 10, 8), (27, 56, 9, 8), (84, 57, 9, 8), (55, 60, 9, 8)):
            self.log(*t, deep=True)
        for t in ((22, 73, 11, 9.5), (45, 74, 12, 9.5), (68, 73, 11.5, 10), (90, 73, 11, 9.5),
                  (23, 47, 12, 12), (47, 55, 12, 10), (71, 56, 11.5, 9.5), (89, 47, 11.5, 12),
                  (36, 27, 13.5, 12), (62, 32, 12, 11), (84, 27, 11.5, 10.5), (51, 15, 12.5, 10.5)):
            self.log(*t)
        for a, b in (((11, 36), (34, 82)), ((W - 12, 36), (W - 35, 82))):
            self.d.line((a[0], a[1] + 1, b[0], b[1] + 1), fill=NAMES.index("ropeshade"))
            self.d.line(a + b, fill=NAMES.index("rope"))
        self.both(6, 17, 11, 84, "frame")
        self.both(6, 17, 6, 84, "dark")
        self.both(11, 17, 11, 84, "steel")
        self.both(7, 14, 10, 16, "grey")

    def plate(self, x, y):
        self.box(x, y, x + 26, y + 8, "black")
        self.box(x + 1, y + 1, x + 25, y + 7, "white")
        self.text(x + 3, y + 2, "S 1320", "black")


# ---- the front
f = Picture()
f.load()
f.both(13, 100, 32, 120, "black")                                       # the tyres
f.both(15, 121, 30, 122, "black")
for px in (15, 19, 23, 27, 30):
    f.both(px, 106, px, 120, "frame")
f.box(33, 104, 78, 114, "black")                                        # the axle
f.box(33, 108, 78, 110, "frame")
f.box(48, 106, 60, 113, "frame")

f.poly([(18, 34), (22, 30), (89, 30), (93, 34), (97, 62), (97, 95), (14, 95), (14, 62)], "blue")        # the cab
f.poly([(22, 30), (89, 30), (92, 33), (19, 33)], "sky")
f.box(24, 30, 87, 30, "shine")
f.both_poly([(18, 34), (20, 34), (16, 62), (16, 95), (14, 95), (14, 62)], "night")
f.both(25, 28, 29, 30, "amber")                                         # the lamps on its roof
f.poly([(23, 36), (88, 36), (93, 63), (18, 63)], "black")               # the windscreen in its rubber
f.poly([(25, 38), (86, 38), (90, 61), (21, 61)], "pane")
f.poly([(27, 38), (40, 38), (30, 61), (21, 61)], "pane2")
f.poly([(30, 38), (34, 38), (25, 58), (22, 58)], "gleam")
f.poly([(56, 38), (59, 38), (51, 58), (48, 58)], "pane2")
f.pixels(65, 40, DRIVER, PAINT)                                         # the driver
f.box(64, 57, 80, 61, "shirtshade")
f.box(66, 57, 78, 61, "shirt")
f.box(64, 58, 79, 59, "black")                                          # the wheel in their hands
f.box(65, 57, 67, 59, "skin")
f.box(77, 57, 79, 59, "skin")
f.d.line((30, 62, 47, 59), fill=NAMES.index("black"))                   # the wipers
f.d.line((61, 62, 80, 57), fill=NAMES.index("black"))
f.box(16, 64, 95, 65, "sky")                                            # the panel, the light stripe, the model
f.box(16, 72, 95, 74, "white")
f.box(16, 75, 95, 75, "light")
f.box(16, 76, 95, 76, "night")
f.text(77, 66, "1320", "white")
f.box(18, 78, 93, 93, "black")                                          # the grille with the star
f.box(18, 78, 93, 78, "steel")
for gy in range(80, 93, 3):
    f.box(20, gy, 91, gy, "frame")
f.pixels(46, 78, star(), PAINT)

f.box(11, 95, 100, 111, "frame")                                        # the bumper
f.box(11, 95, 100, 96, "steel")
f.box(11, 110, 100, 111, "dark")
f.box(30, 97, 81, 98, "dark")
f.both(12, 98, 16, 105, "amber")
f.both(17, 98, 30, 105, "black")
f.both(18, 99, 29, 104, "white")
f.both(20, 102, 28, 104, "light")
f.both(23, 100, 24, 101, "glass")
f.both(18, 107, 27, 109, "yellow")
f.plate(43, 100)

f.both(8, 38, 21, 39, "black")                                          # the mirrors, one above the other
f.both(1, 36, 9, 52, "black")
f.both(2, 37, 8, 51, "frame")
f.both(1, 54, 9, 61, "black")
f.both(2, 55, 8, 60, "frame")
f.both(2, 37, 3, 51, "steel")

# ---- the back
b = Picture()
b.load()
b.both(9, 98, 34, 121, "black")                                         # the double tyres
b.both(10, 122, 20, 122, "black")
b.both(23, 122, 33, 122, "black")
for px in (11, 14, 17, 24, 27, 30):
    b.both(px, 108, px + 1, 121, "frame" if px in (14, 27) else "dark")
b.box(35, 92, 76, 112, "black")                                         # the frame, the axle, the spare parts of light
b.both(38, 92, 42, 113, "frame")
b.box(35, 103, 76, 106, "frame")
b.box(35, 103, 76, 103, "steel")
b.d.ellipse((47, 97, 64, 111), fill=NAMES.index("frame"))
b.d.ellipse((51, 100, 60, 108), fill=NAMES.index("flap"))
b.d.ellipse((54, 102, 57, 106), fill=NAMES.index("steel"))
b.box(5, 84, 106, 91, "blue")                                           # the end of the platform
b.box(5, 84, 106, 84, "shine")
b.box(5, 85, 106, 85, "sky")
b.box(5, 90, 106, 91, "night")
b.both(8, 92, 35, 106, "dark")                                          # the mud flaps
b.both(10, 93, 34, 105, "flap")
b.box(9, 96, 102, 104, "steel")                                         # the bar that keeps cars from going under it
b.box(9, 96, 102, 96, "light")
b.box(9, 104, 102, 104, "frame")
b.both(10, 95, 30, 105, "black")                                        # the lamps with three chambers
b.both(11, 96, 16, 104, "amber")
b.both(17, 96, 24, 104, "red")
b.both(18, 97, 20, 99, "bright")
b.both(25, 96, 29, 104, "light")
b.plate(43, 96)
b.both(13, 86, 41, 89, "red")                                           # the plates of a long or heavy vehicle in Europe
b.both(14, 87, 40, 88, "yellow")
b.both(1, 42, 5, 57, "black")                                           # the mirrors of the cab
b.both(2, 43, 5, 52, "glass")
b.both(2, 53, 5, 56, "grey")

CHARS = "".join(chr(c) for c in range(35, 127) if chr(c) not in '."\\?')[:len(NAMES)]
out = ["#pragma once",
       "/* The lorry with logs of the European Challenge, a Mercedes-Benz 1320, front and back. Made by",
       " * tools/make_euro_truck.py. A character per pixel, '.' = transparent; its colour on the Amiga and the two EGA colours",
       " * that take turns there like the fields of a chessboard. */",
       '#include "drawn.h"', "", f"#define EURO_TRUCK_W {W}", f"#define EURO_TRUCK_H {H}",
       f'#define EURO_TRUCK_CHARS "{CHARS}"', "",
       f"static const Drawn EURO_TRUCK_RGB[{len(NAMES)}] = {{"]
for n in NAMES:
    out.append("    { 0x%06X, { %d, %d } }," % COLOUR[n])
out += ["};", "", "static const char EURO_TRUCK[2][EURO_TRUCK_H][EURO_TRUCK_W + 1] = {"]
for p in (f, b):
    out.append("    {")
    for y in range(H):
        row = "".join("." if q == CLEAR else CHARS[q] for q in (p.im.getpixel((x, y)) for x in range(W)))
        out.append(f'        "{row}",')
    out.append("    },")
out.append("};")
(Path(__file__).resolve().parent.parent / "src" / "euro_truck.h").write_text("\n".join(out) + "\n", newline="\n")

if len(sys.argv) > 1:
    sheet = Image.new("RGB", (4 * W + 30, H), (90, 140, 200))
    for i in range(4):
        p = (f, b)[i % 2]
        for y in range(H):
            for x in range(W):
                q = p.im.getpixel((x, y))
                if q != CLEAR:
                    amiga, *ega = COLOUR[NAMES[q]]
                    c = amiga if i < 2 else EGA[ega[(x + y) & 1]]
                    sheet.putpixel((i * (W + 10) + x, y), (c >> 16, c >> 8 & 255, c & 255))
    sheet.resize((sheet.width * 4, H * 4), 0).save(sys.argv[1])
