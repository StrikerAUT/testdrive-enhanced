"""Draws the back of Test Drive II's lorry with logs in the size of its front (src/log_truck.h).

The original has the front in 110 x 123 pixels, the back only in 48 x 49: too coarse for a car that is overtaken. This is
a new drawing of the same things in the same places and colours.

For the PC version, which has no such lorry, it draws front and back in the 16 colours of the EGA (src/log_truck_ega.h):
the front is a drawing of its own, the back is the one above with a pattern of EGA colours for each of its colours.

usage: python tools/make_log_truck.py [preview.png]
"""
import math
import random
import sys
from pathlib import Path

from PIL import Image, ImageDraw

W, H = 110, 123
BLACK, DARK, FRAME, FLAP, STEEL = (34, 34, 51), (51, 51, 68), (68, 68, 85), (85, 85, 102), (102, 102, 119)
GREY, PALE, LIGHT, WHITE = (136, 136, 153), (153, 153, 170), (204, 204, 221), (255, 255, 255)
BARK, WOOD, ORANGE, PINK = (204, 102, 68), (221, 136, 85), (238, 153, 17), (255, 153, 119)
RED, BRIGHT, GLASS = (187, 51, 34), (255, 102, 102), (51, 187, 255)
SHADOW = (136, 68, 51)

im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
d = ImageDraw.Draw(im)
rnd = random.Random(1989)


def box(x0, y0, x1, y1, c):
    d.rectangle((x0, y0, x1, y1), fill=c)


def both(x0, y0, x1, y1, c):
    """The same on the left and on the right."""
    box(x0, y0, x1, y1, c)
    box(W - 1 - x1, y0, W - 1 - x0, y1, c)


DEEP = {BARK: SHADOW, ORANGE: (170, 102, 51), PALE: SHADOW, PINK: (170, 102, 51), SHADOW: DARK}


def log(cx, cy, rx, ry, deep=False):
    """The cut end of a trunk: bark, then rings around a heart that isn't quite in the middle. deep: it lies further in."""
    p1, p2, hx, hy = rnd.uniform(0, 6), rnd.uniform(0, 6), rnd.uniform(-2, 2), rnd.uniform(-1.5, 1.5)
    for y in range(int(cy - ry) - 2, int(cy + ry) + 3):
        for x in range(int(cx - rx) - 2, int(cx + rx) + 3):
            if not (0 <= x < W and 0 <= y < H):
                continue
            dx, dy = (x - cx) / rx, (y - cy) / ry
            a = math.atan2(dy, dx)
            r = math.hypot(dx, dy) / (1 + 0.035 * math.sin(3 * a + p1) + 0.025 * math.sin(5 * a + p2))
            if r > 1:
                continue
            edge = 2.4 / rx
            if r > 1 - edge:
                c = BARK if dy < 0.55 or r < 1 - edge / 2 else SHADOW
            elif r > 1 - 1.6 * edge:
                c = ORANGE
            else:
                q = math.hypot(x - cx - hx * (1 - r), (y - cy - hy * (1 - r)) * 1.2)
                c = ORANGE if int(q) % 2 else PALE
                if rnd.random() < 0.13:
                    c = PINK
                if q < 1.5:
                    c = BARK
            im.putpixel((x, y), (DEEP[c] if deep else c) + (255,))


# what is seen between the logs
d.polygon([(16, 30), (50, 14), (62, 14), (94, 30), (95, 80), (15, 80)], fill=BLACK)
for l in ((55, 32, 13, 11), (28, 50, 13, 10), (81, 51, 12, 10), (41, 74, 9, 7), (68, 75, 9, 7)):
    log(*l, deep=True)
for l in ((54, 72, 13, 10), (28, 66, 16, 13), (82, 67, 16, 12.5), (55, 52, 13.5, 11.5), (30, 31, 19, 16),
          (80, 32, 19.5, 16.5), (55.5, 12, 15.5, 12)):
    log(*l)

# the stakes and the bolster that hold them
both(6, 16, 12, 74, FRAME)
both(6, 16, 7, 74, DARK)
both(11, 16, 12, 70, STEEL)
both(7, 13, 11, 15, GREY)
for x, s in ((6, 1), (W - 7, -1)):
    d.polygon([(x, 72), (x + 7 * s, 72), (x + 14 * s, 80), (x + 14 * s, 87), (x + 9 * s, 87), (x, 79)], fill=FRAME)
box(17, 80, W - 18, 87, FRAME)
box(17, 80, W - 18, 80, STEEL)
box(17, 86, W - 18, 87, DARK)
d.line((11, 40, 28, 81), fill=STEEL)                                    # the ropes over the lower logs
d.line((W - 12, 40, W - 29, 81), fill=STEEL)

# the mirrors of the cab
both(0, 43, 6, 60, LIGHT)
both(1, 45, 5, 53, GLASS)
both(1, 54, 5, 58, GREY)
both(0, 43, 6, 43, WHITE)

# the frame, the axle and the springs
box(33, 88, 76, 113, BLACK)
box(33, 88, 76, 91, FLAP)
box(33, 88, 76, 88, STEEL)
both(34, 92, 39, 112, DARK)
both(40, 95, 44, 111, FRAME)
for y in range(96, 111, 3):
    both(40, y, 44, y, STEEL)
box(33, 101, 76, 105, FRAME)
box(33, 101, 76, 101, STEEL)
d.ellipse((47, 95, 62, 110), fill=FRAME)
d.ellipse((50, 98, 59, 107), fill=FLAP)
d.ellipse((53, 101, 56, 104), fill=STEEL)
box(45, 92, 64, 93, DARK)

# the double tyres, their grooves, and the mud flaps in front of them
both(4, 108, 31, 121, BLACK)
both(5, 122, 15, 122, BLACK)
both(20, 122, 30, 122, BLACK)
for x in (5, 8, 11, 14, 20, 23, 26, 29):
    both(x, 110, x + 1, 121, FRAME if x in (8, 11, 23, 26) else DARK)
both(16, 114, 18, 122, DARK)
both(16, 119, 18, 122, BLACK)
both(4, 87, 32, 112, DARK)
both(6, 91, 31, 110, FLAP)
both(6, 91, 31, 91, STEEL)
both(8, 105, 29, 107, FRAME)
for x in range(9, 29, 4):
    both(x, 106, x + 1, 106, GREY)

# the lamps
both(18, 90, 32, 98, DARK)
for x in (19, 26):
    both(x, 91, x + 5, 97, RED)
    both(x + 1, 92, x + 3, 93, BRIGHT)
box(48, 89, 50, 90, RED)
box(54, 89, 56, 90, RED)
box(60, 89, 62, 90, RED)

colours = sorted({p[:3] for p in (im.getpixel((x, y)) for y in range(H) for x in range(W)) if p[3]})
CHARS = "#$%&'()*+,-/0123456789"
out = ["#pragma once",
       "/* The back of Test Drive II's lorry with logs, in the size of its front; the original's is less than half of that.",
       " * Made by tools/make_log_truck.py. A character per pixel, '.' = transparent. */",
       '#include "types.h"', "",
       f"#define LOG_TRUCK_W {W}", f"#define LOG_TRUCK_H {H}",
       f'#define LOG_TRUCK_CHARS "{CHARS[:len(colours)]}"', "",
       f"static const u32 LOG_TRUCK_RGB[{len(colours)}] = {{"]
for i in range(0, len(colours), 10):
    out.append("    " + " ".join("0x%02X%02X%02X," % c for c in colours[i:i + 10]))
out += ["};", "", "static const char LOG_TRUCK[LOG_TRUCK_H][LOG_TRUCK_W + 1] = {"]
for y in range(H):
    row = "".join(CHARS[colours.index(p[:3])] if p[3] else "." for p in (im.getpixel((x, y)) for x in range(W)))
    out.append(f'    "{row}",')
out.append("};")
SRC = Path(__file__).resolve().parent.parent / "src"
(SRC / "log_truck.h").write_text("\n".join(out) + "\n", newline="\n")

# ---- in the 16 colours of the EGA

EGA = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170), (170, 85, 0), (170, 170, 170),
       (85, 85, 85), (85, 85, 255), (85, 255, 85), (85, 255, 255), (255, 85, 85), (255, 85, 255), (255, 255, 85),
       (255, 255, 255)]
K, BL, RD, BR, LG, DG, CY, LR, YL, WH = 0, 1, 4, 6, 7, 8, 11, 12, 14, 15
DEEP_WOOD = (170, 102, 51)
# the pattern of each colour of the back: the two take turns like the fields of a chessboard
BACK = {BLACK: (K, K), DARK: (K, DG), FRAME: (DG, DG), FLAP: (DG, DG), STEEL: (LG, DG), GREY: (LG, LG), LIGHT: (WH, WH),
        WHITE: (WH, WH), BARK: (BR, BR), ORANGE: (BR, BR), PALE: (YL, YL), PINK: (YL, YL), DEEP_WOOD: (BR, K),
        SHADOW: (K, BR), RED: (RD, RD), BRIGHT: (LR, LR), GLASS: (CY, CY)}
ROPES = [((11, 40), (28, 81)), ((W - 12, 40), (W - 29, 81))]

back = Image.new("P", (W, H), 255)
for y in range(H):
    for x in range(W):
        q = im.getpixel((x, y))
        if q[3]:
            back.putpixel((x, y), BACK[q[:3]][(x + y) & 1])
bd = ImageDraw.Draw(back)
for a, b in ROPES:
    bd.line(a + b, fill=WH)
    bd.line((a[0], a[1] + 1, b[0], b[1] + 1), fill=K)

FW = 112
front = Image.new("P", (FW, H), 255)
fd = ImageDraw.Draw(front)


def fill(shape, a, b=None):
    """A shape (a function that draws it) in one colour, or in the pattern of two."""
    m = Image.new("1", (FW, H))
    shape(ImageDraw.Draw(m))
    for y in range(H):
        for x in range(FW):
            if m.getpixel((x, y)):
                front.putpixel((x, y), a if b is None or (x + y) & 1 else b)


def rect(x0, y0, x1, y1, a, b=None):
    fill(lambda q: q.rectangle((x0, y0, x1, y1), fill=1), a, b)


def poly(points, a, b=None):
    fill(lambda q: q.polygon(points, fill=1), a, b)


def two(x0, y0, x1, y1, a, b=None):
    rect(x0, y0, x1, y1, a, b)
    rect(FW - 1 - x1, y0, FW - 1 - x0, y1, a, b)


def two_poly(points, a, b=None):
    poly(points, a, b)
    poly([(FW - 1 - x, y) for x, y in points], a, b)


def cut(cx, cy, rx, ry):
    """The other end of a trunk of the load, as on the back."""
    p1, hx = rnd.uniform(0, 6), rnd.uniform(-2, 2)
    for y in range(max(0, int(cy - ry) - 1), int(cy + ry) + 2):
        for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
            dx, dy = (x - cx) / rx, (y - cy) / ry
            t = math.hypot(dx, dy) / (1 + 0.04 * math.sin(3 * math.atan2(dy, dx) + p1))
            if t > 1:
                continue
            q = math.hypot(x - cx - hx * (1 - t), (y - cy) * 1.2)
            c = BR if t > 1 - 2.2 / rx or q < 1.5 else YL if int(q) % 2 == 0 else BR
            front.putpixel((x, y), c)


# the load, its stakes and the bolster
poly([(14, 28), (56, 10), (98, 28), (99, 72), (13, 72)], K)
for t in ((27, 63, 14, 12), (84, 63, 14, 12), (31, 32, 18, 16), (81, 31, 18, 16.5), (56, 12, 15, 12)):
    cut(*t)
two(8, 17, 13, 76, DG)
two(8, 17, 8, 76, K)
two(13, 17, 13, 74, LG, DG)
two(9, 14, 12, 16, LG)
two_poly([(8, 70), (14, 74), (22, 82), (22, 90), (8, 84)], DG, K)

# the tyres, in front of the double ones of the trailer
two(6, 88, 24, 120, K)
two(9, 121, 23, 122, K)
for x in (7, 10, 13, 16, 19, 22):
    two(x, 98, x, 120, DG)

# the rack behind the cab and the exhausts
rect(25, 28, 86, 38, K)
rect(25, 28, 86, 29, DG)
for x in range(29, 85, 6):
    rect(x, 30, x + 2, 38, DG)
two(22, 17, 25, 78, LG)
two(22, 17, 22, 78, WH)
two(25, 17, 25, 78, DG)
two(21, 15, 26, 17, K)
for y in range(40, 70, 3):
    two(23, y, 24, y, DG)

# the cab: roof, lamps, windscreen
poly([(28, 40), (32, 37), (79, 37), (83, 40), (86, 57), (25, 57)], WH)
rect(32, 37, 79, 37, LG)
for x in (33, 44, 55, 66, 77):
    rect(x - 1, 35, x + 1, 36, YL)
poly([(30, 43), (81, 43), (83, 56), (28, 56)], K)
poly([(31, 44), (53, 44), (53, 55), (29, 55)], BL, K)
poly([(58, 44), (80, 44), (82, 55), (58, 55)], BL, K)
poly([(33, 44), (39, 44), (34, 55), (29, 55)], CY, BL)
poly([(60, 44), (64, 44), (60, 53), (58, 53)], CY, BL)
rect(66, 46, 74, 48, LG, DG)                                            # the driver, with a cap
rect(64, 48, 75, 48, DG)
rect(67, 49, 73, 52, BR, LR)
rect(64, 53, 77, 55, BL)
rect(54, 43, 57, 56, WH)
rect(57, 43, 57, 56, LG)
two(24, 57, 28, 79, LG)
rect(28, 57, 83, 60, WH)
rect(36, 58, 75, 59, RD)
rect(36, 58, 75, 58, LR)

# the bonnet and the wings
poly([(28, 61), (83, 61), (88, 78), (88, 97), (23, 97), (23, 78)], WH)
two_poly([(28, 61), (30, 61), (27, 78), (27, 97), (23, 97), (23, 78)], LG, WH)
two_poly([(24, 77), (17, 80), (12, 85), (11, 98), (34, 98), (34, 77)], WH)
two_poly([(12, 88), (15, 84), (15, 98), (11, 98)], LG)
two(28, 76, 34, 77, LG, WH)

# the grille
rect(36, 61, 75, 96, LG)
rect(36, 61, 36, 96, DG)
rect(75, 61, 75, 96, DG)
rect(37, 61, 74, 62, WH)
rect(39, 64, 72, 95, K)
for x in range(40, 73, 3):
    rect(x, 64, x, 95, DG)
    rect(x + 1, 64, x + 1, 95, LG, DG)
rect(52, 62, 59, 65, RD)
rect(53, 63, 58, 63, WH)

# the lamps
two(14, 85, 33, 94, DG)
two(15, 86, 23, 91, WH)
two(25, 86, 32, 91, WH)
two(16, 89, 22, 91, CY, WH)
two(26, 89, 31, 91, CY, WH)
two(15, 93, 32, 93, YL)

# the bumper
rect(9, 97, 102, 109, LG)
rect(9, 97, 102, 98, WH)
rect(9, 107, 102, 109, DG, LG)
rect(28, 110, 83, 112, DG)
rect(46, 101, 65, 106, WH)
rect(46, 101, 65, 101, BL)
for x in (48, 51, 54, 57, 60, 63):
    rect(x, 103, x + 1, 105, K)
two(24, 100, 32, 106, K)
two(26, 101, 30, 105, YL, LG)
two(26, 110, 30, 113, BR, YL)

# the mirrors on their arms
for y in (45, 57):
    two(9, y, 27, y, LG)
two(1, 41, 9, 61, K)
two(1, 41, 8, 60, WH)
two(6, 42, 8, 59, LG)

line = "0123456789ABCDEF"
ega = ["#pragma once",
       "/* The lorry with logs for the PC version, front and back, in the 16 colours of the EGA. Made by",
       " * tools/make_log_truck.py. A hexadecimal digit per pixel, '.' = transparent. */",
       "", f"#define LOG_EGA_FRONT_W {FW}", f"#define LOG_EGA_BACK_W {W}", f"#define LOG_EGA_H {H}"]
for name, q in (("FRONT", front), ("BACK", back)):
    ega += ["", f"static const char LOG_EGA_{name}[LOG_EGA_H][LOG_EGA_{name}_W + 1] = {{"]
    for y in range(H):
        row = "".join("." if c == 255 else line[c] for c in (q.getpixel((x, y)) for x in range(q.width)))
        ega.append(f'    "{row}",')
    ega.append("};")
(SRC / "log_truck_ega.h").write_text("\n".join(ega) + "\n", newline="\n")

if len(sys.argv) > 1:                                                   # the EGA front, the EGA back and the other one
    sheet = Image.new("RGBA", (FW + 2 * W + 20, H), (90, 140, 200, 255))
    for x0, q in ((0, front), (FW + 10, back)):
        for y in range(H):
            for x in range(q.width):
                if q.getpixel((x, y)) != 255:
                    sheet.putpixel((x0 + x, y), EGA[q.getpixel((x, y))] + (255,))
    sheet.alpha_composite(im, (FW + W + 20, 0))
    sheet.resize((sheet.width * 4, H * 4), 0).save(sys.argv[1])
