"""Makes src/audi.h, the Audi 100 of 1985 that takes the place of the limousine in Europe, from a picture that shows it
from the front and the back on a plain ground: make_audi.py picture.png src/audi.h [preview.png]

The picture's own pixels are 5.25 of the file's wide; each becomes a cell of 2 x 2 here, so that the rings, the plates and the
badge can be drawn finer. One drawing in two sets of colours: the Amiga's (12 bits) and the 16 of the EGA, there with a
pattern of two colours, like the fields of a chessboard."""
import sys
from pathlib import Path

import numpy as np
from PIL import Image

SRC = np.asarray(Image.open(sys.argv[1]).convert("RGB")).astype(float)
# the left and upper edge of the first pixel of the car, front and back; the car is 80 x 56 pixels
GRID = (((5.255, 4.9, 35), (5.26, 4.5, 51)), ((5.255, 4.4, 139), (5.255, 4.9, 51)))
CW, CH = 80, 56
W, H = 2 * CW, 2 * CH
K, BL, RD, BR, LG, DG, CY, LR, YL, WH = 0, 1, 4, 6, 7, 8, 11, 12, 14, 15
EGA = [0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
       0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF]
# the colours of the picture: what it is like there, the Amiga's colour, the EGA's two
GREY = [(0, 0x111111, K, K), (40, 0x333333, DG, DG), (64, 0x444444, DG, DG), (92, 0x666666, DG, DG), (112, 0x777777, DG, DG),
        (142, 0x999999, LG, LG), (174, 0xBBBBBB, LG, LG), (200, 0xDDDDDD, WH, WH), (225, 0xEEEEEE, WH, WH)]
BRIGHT = [((252, 170, 48), 0xFFBB33, YL, YL), ((236, 138, 28), 0xFF9922, YL, YL), ((218, 120, 26), 0xEE8811, LR, LR), ((190, 92, 24), 0xCC6611, BR, BR),
          ((150, 60, 16), 0xAA4411, BR, BR), ((250, 60, 44), 0xFF4433, LR, LR), ((205, 36, 34), 0xDD2222, RD, RD), ((172, 28, 32), 0xBB2222, RD, RD), ((120, 20, 18), 0x881111, RD, RD),
          ((100, 56, 44), 0x553322, K, K), ((160, 106, 80), 0xAA6644, BR, BR), ((224, 170, 134), 0xEEBB88, LR, LR), ((64, 66, 116), 0x334488, BL, BL)]
GLASS = (0x99BBEE, CY, LG)
LETTER = {"I": ("1",) * 7, "N": ("10001", "11001", "10101", "10101", "10011", "10001", "10001"),
          "A": ("0110", "1001", "1001", "1111", "1001", "1001", "1001"), "1": ("01", "11", "01", "01", "01", "01", "01"),
          "0": ("0110", "1001", "1001", "1001", "1001", "1001", "0110"), "-": ("00", "00", "00", "11", "00", "00", "00"),
          " ": ("00",) * 7}
BADGE = {"A": ("00100", "01010", "01010", "10001", "11111", "10001", "10001"),
         "u": ("0000", "0000", "1001", "1001", "1001", "1001", "0111"),
         "d": ("0001", "0001", "0111", "1001", "1001", "1001", "0111"),
         "i": ("1", "0", "1", "1", "1", "1", "1"), " ": ("00",) * 7, "1": LETTER["1"], "0": LETTER["0"]}
RING = ("00111100", "01000010", "10000001", "10000001", "10000001", "10000001", "01000010", "00111100")
DRIVER = ("....hhhhhh....", "..hhhhhhhhhh..", ".hhhhhhhhhhhh.", ".hhhhhhhhhhhh.", ".hhsssssssshh.", ".hssssssssssh.",
          ".hsbbbssbbbsh.", ".kswwbsswwbsk.", ".kssssskssssk.", ".ksssskkssssk.", "..sshhhhhhss..", "..sshmmmmhss..",
          "..kssssssssk..", "...kssssssk...", "....kkkkkk....", "..SSwkkkkwSS..", ".SSSSwkkwSSSS.", "SSSSSSwwSSSSSS",
          "SSSSSSSSSSSSSS")
PASSENGER = (".....yyyyyy.....", "...yyyyyyyyyy...", "..yyyyyyyyyyyy..", ".yyyyyyyyyyyyyy.",
             ".yyyyyssssyyyyy.", ".yyyyssssssyyyy.", ".yyyssssssssyyy.", "yyyshhhsshhhsyyy",
             "yyyswwbsswwbsyyy", "yYysssssksssyyyY", "yYyssssskkssyyYy", "yYYysssssssyyYYy",
             "yYYyssrrrrssyYYy", ".YYyyssrrssyyYY.", ".YYYykssssskYYY.", ".YYYYYkkkkYYYYY.",
             "..PPPYkssskYPPP.", ".PPPPPPssPPPPPP.", "PPPPPPPPPPPPPPPP", "PPPPPPPPPPPPPPPP")
colours = []


def colour(amiga, a, b):
    c = (amiga, a, b)
    if c not in colours:
        colours.append(c)
    return colours.index(c)


def grey(v):
    return colour(*min(GREY, key=lambda g: abs(g[0] - v))[1:])


def cells(n):
    """The picture's own pixels as numbers of colours, -1: nothing there."""
    (pw, x0, i0), (ph, y0, j0) = GRID[n]
    out = np.zeros((CH, CW), int)
    for j in range(CH):
        for i in range(CW):
            x, y = x0 + (i0 + i) * pw, y0 + (j0 + j) * ph
            r, g, b = np.median(SRC[int(y + 2):int(y + ph - .8) + 1, int(x + 2):int(x + pw - .8) + 1].reshape(-1, 3), 0)
            v, wide = (r + g + b) / 3, max(r, g, b) - min(r, g, b)
            mirror = n and 15 <= j <= 17 and (1 <= i <= 6 or CW - 7 <= i <= CW - 2)
            if mirror and b - r > 20:
                out[j, i] = colour(*GLASS)
            elif b - r > 20 and v > 84:
                out[j, i] = -1
            elif wide < 32 or (b > r and v < 84 and not (n == 0 and j > 11 and 48 < i < 62)):
                out[j, i] = grey(v)
            else:
                out[j, i] = colour(*min(BRIGHT, key=lambda c: sum((p - q) ** 2 for p, q in zip(c[0], (r, g, b))))[1:])
    level = [grey(g[0]) for g in GREY]                                  # the picture's grey isn't quite even: smooth it
    old = out.copy()
    for j in range(18, 46):
        for i in range(CW):
            if old[j, i] in level and not (n == 0 and j > 25 and (i < 21 or i > 58)) and not (n and 37 < i < 43):
                k = level.index(old[j, i])
                near = [level.index(q) for q in old[j, max(i - 5, 0):i + 6] if q in level and abs(level.index(q) - k) < 2]
                out[j, i] = level[max(sorted(set(near)), key=near.count)]
    return out


def write(a, x, y, s, font, c):
    for ch in s:
        for r, row in enumerate(font[ch]):
            for k, bit in enumerate(row):
                if bit == "1":
                    a[y + r, x + k] = c
        x += len(font[ch][0]) + 1


def roll(a):
    """The tyres of the car as it drives: their blocks run together to even grooves from top to bottom."""
    a = a.copy()
    for i in list(range(4, 16)) + list(range(CW - 16, CW - 4)):
        rows = slice(48 if min(i, CW - 1 - i) < 7 else 50, 55)
        column = a[rows, i]
        if (column >= 0).all() and len(set(column)) > 1:
            a[rows, i] = colour(0x222222, K, K) if list(column).count(grey(0)) > 1 else grey(40)
    return a


def fine(a):
    return a.repeat(2, 0).repeat(2, 1)


INK, WHITE = grey(0), grey(230)
f = cells(0)
for j in range(27, CH):                                                 # the right half is the mirror image of the left one
    f[j, 40:] = f[j, 39::-1]
standing = [f.copy()]
f = fine(roll(f))
PEOPLE = {"h": colour(0x553322, K, K), "s": colour(0xEEBB88, LR, LR), "k": colour(0xBB7755, BR, BR), "b": INK, "w": WHITE,
          "m": colour(0x993333, RD, RD), "S": colour(0x334488, BL, BL), "y": colour(0xFFDD66, YL, YL),
          "Y": colour(0xDDAA33, BR, YL), "r": colour(0xDD2233, RD, RD), "P": colour(0xBB2255, RD, RD)}
hands = f.copy()
for x0, y0, who in ((101, 13, DRIVER), (43, 12, PASSENGER)):            # a man drives, a woman sits beside him
    for y, row in enumerate(who):
        for x, c in enumerate(row):
            if c in PEOPLE:
                f[y0 + y, x0 + x] = PEOPLE[c]
f[28:32, 95:122] = np.where(np.isin(hands[28:32, 95:122], [-1] + [grey(v) for v in (64, 92)]), f[28:32, 95:122], hands[28:32, 95:122])
f[58:66, 66:94] = INK                                                   # the four rings, linked
for k in range(4):
    write(f, 67 + 6 * k, 58, "o", {"o": RING}, grey(200))
f[76:86, 58:102] = INK                                                  # the number plate
f[77:85, 59:101] = WHITE
write(f, 65, 78, "IN-A 100", LETTER, INK)

b = cells(1)
b[25:33, 40:] = b[25:33, 39::-1]
b[22, 12:21] = b[21, 12]                                                # the badge, as dark as the plate's letters
standing.append(b.copy())
b = fine(roll(b))
b[53:63, 61:99] = INK
b[54:62, 62:98] = WHITE
write(b, 65, 55, "IN-A 100", LETTER, INK)
write(b, 26, 40, "Audi 100", BADGE, INK)


def stands(p, cell):
    """The same picture with the tyres as they are drawn, for the car that stands."""
    p = p.copy()
    change = fine(roll(cell)) != fine(cell)
    p[change] = fine(cell)[change]
    return p


pictures = ((f, b), (stands(f, standing[0]), stands(b, standing[1])))
CHARS = "".join(chr(c) for c in range(35, 127) if chr(c) not in '."\\?')[:len(colours)]
out = ["#pragma once",
       "/* The Audi 100 of 1985 that drives in Europe instead of the limousine, driving and standing, front and back. Made by tools/make_audi.py.",
       " * A character per pixel, '.' = transparent; its colour on the Amiga and the two EGA colours that take turns there, one",
       " * for AUDI_CELL x AUDI_CELL pixels, like the fields of a chessboard. A pixel is AUDI_PX x AUDI_PY of the picture's. */",
       '#include "drawn.h"', "", f"#define AUDI_W {W}", f"#define AUDI_H {H}", "#define AUDI_PX 4", "#define AUDI_PY 3",
       "#define AUDI_CELL 2", "#define AUDI_DETAIL 6.76", f'#define AUDI_CHARS "{CHARS}"', "",
       f"static const Drawn AUDI_RGB[{len(colours)}] = {{"]
out += ["    { 0x%06X, { %d, %d } }," % c for c in colours]
out += ["};", "", "static const char AUDI[2][2][AUDI_H][AUDI_W + 1] = {"]
for p in (f, b, *pictures[1]):
    out += ["    { {" if p is f or p is pictures[1][0] else "    {"] + ['        "' + "".join("." if q < 0 else CHARS[q] for q in row) + '",' for row in p] + ["    } }," if p is b or p is pictures[1][1] else "    },"]
out.append("};")
if len(sys.argv) > 2:
    Path(sys.argv[2]).write_text("\n".join(out) + "\n", newline="\n")


def picture(p, ega):
    im = Image.new("RGBA", (W, H))
    for y in range(H):
        for x in range(W):
            if p[y, x] >= 0:
                c = colours[p[y, x]]
                c = EGA[c[1 + (x // 2 + y // 2) % 2]] if ega else c[0]
                im.putpixel((x, y), (c >> 16, c >> 8 & 255, c & 255, 255))
    return im


if len(sys.argv) > 3:
    sheet = Image.new("RGB", (2 * W * 5 + 60, 2 * H * 5 + 60), (92, 110, 142))
    for i in range(4):
        im = picture((f, b)[i % 2], i > 1).resize((W * 5, H * 5), 0)
        sheet.paste(im, (20 + i % 2 * (W * 5 + 20), 20 + i // 2 * (H * 5 + 20)), im)
    sheet.save(sys.argv[3])
