"""Makes src/opel_gt.h, the Opel GT of 1973 (American version) in the traffic of every course: make_opel_gt.py src/opel_gt.h [preview.png]

Drawn after a picture by StrikerAUT, with pixels as large as those of Test Drive II's cars; only the plates' text is finer. Below is the left half
of the front and of the back, a character per pixel, flush with the car's middle; the right half is its mirror image, and
what is on one side only is added. T is the tread of a tyre: it has blocks when the car stands, even grooves when it
drives. One drawing in two sets of colours: the Amiga's (12 bits) and the 16 of the EGA, there two that take turns."""
import sys
from pathlib import Path

HALF, H = 39, 46
W = 2 * HALF
COLOUR = {"K": (0x111111, 0, 0), "D": (0x333344, 8, 8), "T": (0x444444, 8, 8), "d": (0x666677, 8, 8), "G": (0x9999AA, 7, 7),
          "g": (0xBBBBCC, 7, 7), "w": (0xDDDDEE, 15, 15), "W": (0xFFFFFF, 15, 15), "O": (0xFFAA22, 14, 14), "o": (0xDD6611, 6, 6),
          "R": (0xDD2222, 12, 12), "r": (0x991111, 4, 4), "s": (0xEEBB88, 12, 12), "h": (0x553322, 6, 6), "B": (0x3366CC, 9, 9)}
TYRE = "KTTKTTKTTKK"
FRONT = ["g" + 13 * "W", "g" + 19 * "W", "gWW" + 19 * "K", "gWK" + 20 * "D", "gWK" + 21 * "D",
         "gWK" + 8 * "D" + 10 * "." + 4 * "d", "gWK" + 7 * "D" + 12 * "." + 4 * "d", "gWKDDD" + 8 * "d" + "D" + 11 * ".",
         "gWKDDD" + 11 * "d" + 10 * ".", "gWKDDDD" + 11 * "d" + 10 * ".", "gWKDDDD" + 11 * "d" + 10 * "D",
         "gWK" + 10 * "D" + 6 * "K" + 10 * "D", "gW" + 27 * "K",
         "gWWWWg" + 24 * "W", "gWWWWg" + 24 * "w", "gwwwwwg" + 24 * "W", "ggWWWWWWWwg" + 23 * "W", "gggWWWWWWWWWW" + 23 * "g",
         "ggw" + 33 * "W", "ggwWWWW" + 13 * "g" + 17 * "W", "gggwWWWg" + 13 * "w" + "g" + 16 * "W",
         "WgggwWWWg" + 13 * "w" + "g" + 14 * "W" + "dd", "WgggwWWWg" + 13 * "w" + "g" + 11 * "W" + "dddWd",
         "WwggwWWWWg" + 11 * "w" + "g" + 15 * "W" + "dd", "WwggwWWWWWgggwwwwwggg" + 5 * "W" + 11 * "K" + "WW",
         "KwggwWWWWWWWWggggg" + 7 * "W" + "g" + 11 * "K" + "WW", ".wgdoooo" + 16 * "W" + "g" + 12 * "w" + "WW",
         ".gdoOOOOod" + 29 * "W", "KgdoOOOoood" + 28 * "W", 39 * "d", "d" + 38 * "W", "Kd" + 37 * "g",
         ".KTTKggwwKKgOOOgKKKKKgD" + 16 * "K", ".KTTKKgwwKgOOOOOgKKKKgD" + 16 * "K", ".KTTKKKgwKgOWWOOgKKKKgD" + 16 * "K",
         ".KTTKKKgwKgOOOOOgKKKKgD" + 16 * "K", "gKTTKTKKgwKgoOogKKKKKgD" + 16 * "K", "gKTTKTTKKgg" + 28 * "w",
         ".KTTKTTKTKKK" + 27 * "g", ".KTTKTTKTTKKKKKK" + 23 * "G", "." + TYRE + 27 * "K",
         "." + TYRE + "KKK" + 24 * ".", "." + TYRE + "KKK" + 24 * ".", "." + TYRE + "K" + 26 * ".", "." + TYRE + 27 * ".",
         ".." + 9 * "K" + 28 * "."]
BACK = ["g" + 14 * "W", "g" + 20 * "W", "gw" + 21 * "W", "gwWWWWWWWKKKKWKKKKWKKKKK", "gwWWWWW" + 18 * "K",
        "dgWWWWWKDDDDD" + 9 * "." + 4 * "d", "dKgWWWWKDDD" + 11 * "." + 4 * "d", "dKgWWWWKDD" + 8 * "d" + 9 * ".",
        "dKKgWWWWKD" + 11 * "d" + 7 * ".", "dKKgWWWWKD" + 11 * "d" + 7 * ".", "dKKggWWWWKD" + 11 * "d" + 7 * "D",
        "dKKgggWWWW" + 20 * "K", "ggggggWWWW" + 20 * "W", "gwgggWWWWg" + 20 * "W", "wwwgggWWWWg" + 18 * "W" + "dd",
        "gwWWWWwwWWWWWg" + 16 * "W" + "dgKK", "gw" + 31 * "W" + "dd", "gww" + 15 * "W" + 18 * "G", "gwwWWWWW" + 29 * "G",
        "gwwWWGG" + 30 * "g", "gwwwWGgggddddgggggdddd" + 16 * "g", "WgwwwWGggdOOOOdgggdRRRRd" + 15 * "g",
        "WgwwwWGgdOOOOOOdgdRRRRRRd" + 14 * "g", "WgrwwWGgdOOooOOdgdRRWWRRd" + 14 * "g", "WgrwwWGgdRrrrrRdgdRRWWRRd" + 14 * "g",
        "WgrwwWGgdRRRRRRdgdRRRRRRd" + 14 * "g", "WgrwwWGggdRRRRdgggdRRRRd" + 15 * "g", "KgwwwWGgggddddgggggdddd" + 16 * "g",
        "KgwwWdd" + 21 * "W" + "d" + 10 * "g", ".Kgwwd" + 21 * "g" + "d" + 11 * "g", ".KgwwG" + 15 * "d" + "KKKddd" + 12 * "g",
        ".KTgwwG" + 14 * "g" + "dKd" + 11 * "g" + "dWWW", ".KTKgwG" + 14 * "g" + "dKd" + 11 * "g" + "dddd",
        ".KTKKgwG" + 13 * "g" + "dKd" + 15 * "g", ".KTTKKgwG" + 12 * "G" + "dKd" + 15 * "G",
        "gKTTKKKgG" + 19 * "G" + 6 * "K" + 5 * "G", "gKTTKTKKK" + 19 * "K" + "KggggK" + 5 * "K",
        ".KTTKTTKK" + 19 * "K" + "KgKKgK" + 5 * "D", ".KTTKTTKTK" + 9 * "K" + 9 * "." + "KggggK" + 5 * "D",
        "." + TYRE + 7 * "K" + 12 * "." + 8 * "K", "." + TYRE + 5 * "K" + 22 * ".", "." + TYRE + 5 * "K" + 22 * ".",
        "." + TYRE + 27 * ".", "." + TYRE + 27 * ".", "." + TYRE + 27 * ".", ".." + 9 * "K" + 28 * "."]
# what isn't the same on both sides: x, y, rows, a space leaves what is there
DRIVER = (50, 5, [" hhhhh ", "hhhhhhh", "hsssssh", "hsKsKsh", " sssss ", " srrrs ", "BBsssBB"])
FRONT_MIRROR = (70, 10, [" ggg", "gWWgg", "ggggd", " ddd", " d", "d"])
BULGE = (21, 13, ["  gggggggg  ", " gWWWWWWWWg ", "gWWWWWWWWWWg"])
HEAD = (24, 5, [" hhhhh", "hhhhhhh", "hhhhhhh", "hhhhhhh"])
BACK_MIRROR = (3, 10, [" gggg", "gBwwg", "gwBwg", " gggd"])
LETTER = {"O": ("0110", "1001", "1001", "1001", "1001", "1001", "1001", "1001", "0110"), "P": ("1110", "1001", "1001", "1001", "1110", "1000", "1000", "1000", "1000"),
          "E": ("1111", "1000", "1000", "1000", "1110", "1000", "1000", "1000", "1111"), "L": ("1000",) * 8 + ("1111",),
          "G": ("0110", "1001", "1000", "1000", "1011", "1001", "1001", "1001", "0110"), "T": ("11111",) + ("00100",) * 8,
          "1": ("01", "11", "01", "01", "01", "01", "01", "01", "01"), "9": ("0110", "1001", "1001", "1001", "0111", "0001", "0001", "1001", "0110"),
          "0": ("0110", "1001", "1001", "1001", "1001", "1001", "1001", "1001", "0110"), " ": ("00",) * 9}


def put(a, x, y, rows):
    for j, row in enumerate(rows):
        for i, c in enumerate(row):
            if c != " ":
                a[y + j][x + i] = c


def fine(a, y, text):
    """Each pixel as 2 x 2, so that the text of the plate, whose white begins in row y, can be finer than the car."""
    put(a, 29, y - 1, ["d" * 20] + ["d" + "W" * 18 + "d"] * 7 + ["d" * 20])
    a = [[c for c in row for _ in range(2)] for row in a for _ in range(2)]
    x = W - (sum(len(LETTER[ch][0]) + 1 for ch in text) - 1) // 2
    for ch in text:
        put(a, x, 2 * y + 3, [row.replace("0", " ").replace("1", "K") for row in LETTER[ch]])
        x += len(LETTER[ch][0]) + 1
    return a


def whole(rows):
    assert len(rows) == H, len(rows)
    out = []
    for y, row in enumerate(rows):
        assert len(row) <= HALF, (y, len(row))
        row = row.rjust(HALF, ".")
        out.append(list(row + row[::-1]))
    return out


def tyres(a, stands):
    """T becomes a groove's side, or, where the car stands, also the gaps between the blocks."""
    return ["".join("K" if c == "T" and stands and (y + min(x, W - 1 - x) // 3) % 3 == 0 else c for x, c in enumerate(row))
            for y, row in enumerate(a)]


front, back = whole(FRONT), whole(BACK)
for part in (DRIVER, FRONT_MIRROR, BULGE):
    put(front, *part)
for part in (HEAD, BACK_MIRROR):
    put(back, *part)
pictures = [[fine([list(row) for row in tyres(p, stands)], y, text) for p, y, text in ((front, 33, "OPEL GT"), (back, 21, "GT 1900"))]
            for stands in (False, True)]
CHARS = "".join(COLOUR)
out = ["#pragma once",
       "/* The Opel GT of 1973, the American version, in the traffic, driving and standing, front and back. Made by tools/make_opel_gt.py.",
       " * A character per pixel, '.' = transparent; its colour on the Amiga and the two EGA colours that take turns there. */",
       '#include "drawn.h"', "", f"#define OPEL_W {2 * W}", f"#define OPEL_H {2 * H}", "#define OPEL_DETAIL 1.8", f'#define OPEL_CHARS "{CHARS}"', "",
       f"static const Drawn OPEL_RGB[{len(COLOUR)}] = {{"]
out += ["    { 0x%06X, { %d, %d } }," % c for c in COLOUR.values()]
out += ["};", "", "static const char OPEL[2][2][OPEL_H][OPEL_W + 1] = {"]
for pair in pictures:
    out.append("    {")
    for p in pair:
        out += ["        {"] + [f'            "{"".join(row)}",' for row in p] + ["        },"]
    out.append("    },")
out.append("};")
if __name__ == "__main__":
    Path(sys.argv[1]).write_text("\n".join(out) + "\n", newline="\n")

    if len(sys.argv) > 2:
        from PIL import Image
        EGA = [0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
               0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF]
        sheet = Image.new("RGB", (4 * W + 12, 6 * H + 16), (111, 130, 111))
        for k, (stands, ega) in enumerate(((0, 0), (0, 1), (1, 0))):
            for b in range(2):
                for y, row in enumerate(pictures[stands][b]):
                    for x, c in enumerate(row):
                        if c != ".":
                            v = EGA[COLOUR[c][1 + (x + y) % 2]] if ega else COLOUR[c][0]
                            sheet.putpixel((4 + b * (2 * W + 4) + x, 4 + k * (2 * H + 4) + y), (v >> 16, v >> 8 & 255, v & 255))
        sheet.resize((sheet.width * 4, sheet.height * 9 // 2), 0).save(sys.argv[2])
