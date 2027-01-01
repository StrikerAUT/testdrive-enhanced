#!/usr/bin/env python3
"""Builds the game files of the Opel GT one can drive, and its bonnet for the renderer.

    python tools/make_opel_gt_car.py [PREVIEW_DIR]         (needs Pillow and numpy)

    assets/opelgt/pc/     OPELGT.PES .BIN .SS, OPELGTSB.PES, OPELGTLL.PES (name entry), OPELGTSL.PES (score table)
    assets/opelgt/amiga/  OPELGT.B .SS .ST .ST.Shp .SB, OPELGTDash(.Shp), OPELGTLogo(.Shp .Pal), OPELGTGasCar
    src/enhanced/opel_hood.h

The file formats are those of make_xj220.py, which see. The cockpit and the bonnet are drawn in opel_gt_cockpit.py; the side
and the rear are pictures by StrikerAUT (assets/opelgt/source/side.png, rear.png). The frame of the windscreen, the mirror
and the radar detector are the XJ220's.
"""
import math
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

import make_xj220 as x
import opel_gt_cockpit as c

BASE = Path(__file__).resolve().parent.parent
PC, AM = BASE / "assets/opelgt/pc", BASE / "assets/opelgt/amiga"
YY, XX = x.YY, x.XX

# ---------------------------------------------------------------------------------------------- how it drives

# The 1900 with 90 PS (66 kW) at 5100 rpm and 146 Nm at 2500, gears 3.43 2.16 1.37 1.00, 19.6 mph for 1000 rpm in fourth. The
# scale gives 0-60 mph in 10.8 s by the game's formula, as in Road & Track's test of 1969. REAL is the real car's curve, which ends
# at 115 mph (185 km/h): the data sheet's diagram is drawn from it. NM is what it drives with: the same up to 5100 rpm, but
# StrikerAUT wants 205 km/h on long straights, as an owner measured by GPS. So it climbs on and breaks off at 6528 rpm, 127.4 mph
# in fourth, just below the revs at which the engine blows; the ratios are 0.4 % shorter than reckoned to meet that speed.
REAL = [(0, 90), (800, 104), (1500, 128), (2500, 146), (3400, 143), (4200, 135), (5100, 124), (5600, 112), (6000, 100), (6250, 88),
        (6600, 30), (10240, 10)]
NM = REAL[:7] + [(5600, 135), (6144, 150), (6400, 150), (6528, 60), (6600, 30), (10240, 10)]
SCALE = .435
REAL_RATIOS, RATIOS = ([0] + [round(n * g) for g in (3.43, 2.16, 1.37, 1.00)] + [0, 0] for n in (13060, 13117))
RPM_LIMIT, GRIP, DRIFT = 6600, 4500, 18
KNOBS = [(274, 168), (274, 156), (274, 180), (292, 156), (292, 180), (0, 0), (0, 0)]
NODES = {0: KNOBS[1], 1: KNOBS[0], 2: KNOBS[2], 4: KNOBS[3], 5: (292, 168), 6: KNOBS[4]}
NODE_GEAR = {0: 1, 2: 2, 4: 3, 6: 4}
DOT = (122, 206, 90)                                               # the mark's circle: along the top of the rim
SPEED_BOX, TACH_BOX, BOX_W, BOX_Y, BOX_H = 128, 64, 48, 131, 36    # the needles, in columns of 16


def tip(pivot, tach, v):
    px, py = c.at(pivot, c.DIAL - 4, c.angle(tach, v))
    return round(px), round(py)


def torque(i, curve=NM):
    return round(x.interp(curve, i * 128) * SCALE)


def car_record(amiga):
    e = ">" if amiga else "<"
    r = bytearray(1238)

    def w(o, *v):
        struct.pack_into(f"{e}{len(v)}H", r, o, *v)
    w(0, 4, 15000, RPM_LIMIT, 0, round(GRIP / 72.6) if amiga else GRIP, DRIFT)
    w(0x0C, *((DOT[0] - 2, DOT[1] - 2, DOT[2]) if amiga else DOT))
    w(0x12, *RATIOS)
    w(0x20, *[v for k in KNOBS for v in k])
    w(0x3C, *[v for i in range(16) for v in NODES.get(i, (0, 0))])
    for i, row in enumerate(x.TRANS):                              # no fifth: its column is the one of third and fourth
        r[0x7C + 16 * i:0x8C + 16 * i] = bytes({8: 4, 9: 5}.get(v, v) for v in row[:8]) + bytes(8)
    r[0x10C:0x11C] = bytes(NODE_GEAR.get(i, 0) for i in range(16))
    r[0x11C:0x16C] = bytes(torque(i) for i in range(80))
    w(0x16C, 1)
    r[0x16E:0x172] = bytes(int(v) for v in c.SPEEDO + c.TACH)
    w(0x172, SPEED_BOX, BOX_Y, TACH_BOX, BOX_Y)
    for mph in range(215):
        r[0x17A + 2 * mph:0x17C + 2 * mph] = bytes(tip(c.SPEEDO, False, min(mph, 155)))
    for i in range(215):
        r[0x328 + 2 * i:0x32A + 2 * i] = bytes(tip(c.TACH, True, min(i * .64, 70)))
    return bytes(r)


def drive():
    """[(seconds, mph)] and the shifts at full throttle of the real car by the game's formula, for the data sheet's diagram."""
    drag = [0, 0, 0, 0, 0, 1, 1, 2, 2, 3, 4, 5, 6, 7, 8, 10, 11, 13, 14, 16, 18, 20, 22, 24, 26, 28, 30, 33, 35, 38, 40, 43]
    v, gear, t, out, shifts = 0, 1, 0.0, [(0, 0)], []
    while t < 40 and v < 100 * 256:
        rpm = max(REAL_RATIOS[gear] * v >> 16, 800)
        if gear < 4 and rpm > 5700:
            shifts.append((t, v / 256))
            gear += 1
            t += .32
        else:
            f = torque(min(rpm >> 7, 79), REAL) * ((REAL_RATIOS[gear] >> 8) + (REAL_RATIOS[gear] >> 7 & 1))
            v += (f + (f >> 1 if gear == 1 else 0) - (drag[v >> 10] << 6)) >> 6
            t += .08
        out.append((t, v / 256))
    return out, shifts


# ---------------------------------------------------------------------------------------------- the pictures

# The side in the showroom and the rear are pictures by StrikerAUT in the game's own 320 x 200 pixels, 3.6 x 4.32 of the file's
# for each. They are taken over pixel for pixel, each from its middle. Everything below is in the file's pixels.
CELL = (3.6, 4.32)
HUBS = ((268, 268), (833, 268))
OUTLINE = [(62, 234), (76, 222), (88, 220), (112, 204), (140, 190), (170, 176), (200, 163), (232, 152), (260, 148), (300, 146), (320, 141),
           (415, 141), (417, 132), (425, 124), (440, 121), (540, 66), (555, 57), (575, 55), (690, 56), (715, 61), (760, 72),
           (800, 86), (860, 113), (900, 125), (925, 135), (950, 143), (952, 138), (962, 136), (978, 143), (982, 150), (994, 153),
           (1000, 170), (1000, 191), (998, 216), (994, 224), (1006, 226), (1006, 241), (988, 256), (988, 276), (945, 278), (914, 277),
           (880, 291), (352, 291), (183, 287), (135, 284), (118, 276), (112, 270), (92, 269), (80, 254), (66, 240)]


def cells(a):
    """The file's picture in the game's pixels."""
    return a[((np.arange(200) + .5) * CELL[1]).astype(int)][:, ((np.arange(320) + .5) * CELL[0]).astype(int)]


def ega(a):
    """Colour indices. The white paint's shades lie round the middle between two of the EGA's: parted where the picture parts them."""
    out = x.ega(a)
    flat = (a.max(-1) - a.min(-1) < 16) & (a.mean(-1) > 150)
    out[flat] = np.where(a.mean(-1) > 228, x.WHITE, x.LIGHT)[flat]
    lum = np.pad(a.mean(-1), 2, mode="edge")                       # thin lines: the door, the lettering
    near = np.median([lum[2 + j:lum.shape[0] - 2 + j, 2 + i:lum.shape[1] - 2 + i] for j in range(-2, 3) for i in range(-2, 3)], axis=0)
    out[flat & (a.mean(-1) < near - 16) & (a.mean(-1) < 205)] = x.GREY
    return out


def area(size, q):
    m = Image.new("1", size)
    ImageDraw.Draw(m).polygon(q, fill=1)
    return np.array(m)


def side(turn=None, lamps=0.0, lit=False):
    """(picture, cover): the car; its wheels on their way, turned by degrees (their four slots larger, or nobody would see
    them turn at this size), or at rest; the lamps turned out from 0 to 1. What is behind the car
    shows through its windows."""
    im = Image.open(c.OUT / "side.png").convert("RGB")
    for hx, hy in HUBS if turn is not None else ():
        r = 46
        box = (hx - r, hy - r, hx + r, hy + r)
        disc = Image.new("L", (2 * r, 2 * r))
        ImageDraw.Draw(disc).ellipse((0, 0, 2 * r - 1, 2 * r - 1), fill=255)
        rim = im.crop(box)
        d = ImageDraw.Draw(rim)
        d.ellipse((r - 35, r - 35, r + 35, r + 35), fill=(196, 196, 200))
        for q in range(4):
            d.pieslice((r - 35, r - 35, r + 35, r + 35), 90 * q + 22, 90 * q + 68, fill=(12, 12, 14))
        d.ellipse((r - 17, r - 17, r + 17, r + 17), fill=(196, 196, 200))
        d.ellipse((r - 6, r - 6, r + 6, r + 6), fill=(70, 70, 76))
        im.paste(rim.rotate(turn, Image.BICUBIC), box[:2], disc)
    a = np.asarray(im).astype(float)
    yy, xx = np.mgrid[:a.shape[0], :a.shape[1]]
    wheels = np.zeros(yy.shape, bool)
    for hx, hy in HUBS:
        wheels |= ((xx - hx) / 70) ** 2 + ((yy - hy) / 66) ** 2 < 1
    blue = (a[..., 2] - a[..., 0] > 9) & (a.sum(-1) < 260)         # the showroom behind it
    cover = (area(im.size, OUTLINE) & ~blue) | wheels
    cover0 = cover.copy()
    if lamps:
        # Measured on photos: they turn in the wing about an axis along the car. Open, the glass looks ahead above the rear end
        # of the indicator, in a flat hood of the car's colour that runs out into the wing; little of it stands above the wing.
        def top(q):                                                # the heights above the closed wing's line, as far as turned
            return [(px, py + (wing(px) - py) * (1 - math.sin(lamps * math.pi / 2))) for px, py in q]

        def wing(px):
            return float(np.interp(px, [p[0] for p in OUTLINE[:9]], [p[1] for p in OUTLINE[:9]]))
        hood = [(150, 172), (157, 164), (168, 157), (182, 154), (196, 154), (214, 159)]
        low = [(214, 176), (180, 190), (150, 196)]
        for q, v in ((top(hood) + low, (226, 226, 230)), (top([(x0, y0 + 6) for x0, y0 in hood[2:]]) + low[:2] + [(162, 190)], (212, 212, 216)),
                     (top([(150, 172), (157, 164), (160, 162), (158, 192)]) + [(150, 196)], (70, 70, 76)),
                     (top([(146, 176), (150, 171), (153, 169)]) + [(152, 194), (145, 194)] if lamps > .6 else None,
                      (255, 250, 190) if lit else (176, 180, 190))):
            if q is None:
                continue
            m = area(im.size, q) & ~cover0
            a[m] = v
            cover |= m
    return cells(a), cells(cover)


LAMPS = [(0, False), (.25, False), (.5, False), (.75, False), (1, False), (1, True), (1, True), (1, True)]
FRONT_BOX, REAR_BOX, LAMP_BOX = (48, 47, 48, 30), (208, 47, 48, 30), (32, 26, 48, 21)
SHADOW = ((XX - 152) / 122) ** 2 + ((YY - 75.4) / 2.6) ** 2 < .97


GLASS_BOX, REAR_GLASS_BOX = (144, 17, 48, 18), (194, 17, 40, 18)


def glass(a, box=GLASS_BOX, seed=(170, 26)):
    """A side window with what is behind it: one piece of dark picture."""
    dark = a.mean(-1) < 110
    seen = np.zeros_like(dark)
    seen[seed[1], seed[0]] = True
    bx, y, w, h = box
    inside = np.zeros_like(dark)
    inside[y:y + h, bx:bx + w] = True
    for _ in range(80):
        g = np.pad(seen, 1)
        seen = (g[1:-1, 1:-1] | g[:-2, 1:-1] | g[2:, 1:-1] | g[1:-1, :-2] | g[1:-1, 2:]) & dark & inside
    return seen


def pane(a):
    """(where, how light from 1 to 0): the closed, tinted panes of the door and behind it, light above and dark below."""
    return glass(a) | glass(a, REAR_GLASS_BOX, (209, 27)), np.clip((34.5 - YY) / 15, 0, 1)


def screen(cover):
    """(where, its front edge, how light): the glass of the windscreen, seen from the side. The picture has only its edge and a
    glint there, and what is behind the car showed through."""
    left = 148 - (YY - 16) * 27 / 14                               # the front edge: from the roof down to the bonnet
    right = np.interp(YY, [16, 17, 19, 21, 22, 24, 26, 28, 30, 31], [150, 152, 151, 148, 147, 144, 141, 141, 138, 137])
    rows = (YY >= 16) & (YY <= 31)
    edge = rows & (XX >= left - 1) & (XX < left + 1)
    return rows & (XX >= left + 1) & (XX < right) & ((YY < 30) | ~cover), edge, np.clip((33 - YY) / 15, 0, 1) * .65 + .31


def glazed(a, cover):
    """The car of the showroom: with its windscreen, and a chrome frame round the window behind the door."""
    a, cover = a.copy(), cover.copy()
    where, edge, light = screen(cover)
    a[where] = (48 + 115 * np.round(light * 7) / 7)[where][:, None]
    a[edge] = 176
    a[chrome(a)] = 168
    return a, cover | where | edge


def chrome(a):
    g = np.pad(glass(a, REAR_GLASS_BOX, (209, 27)), 1)
    return (g[:-2, 1:-1] | g[2:, 1:-1] | g[1:-1, :-2] | g[1:-1, 2:]) & ~g[1:-1, 1:-1]


def rubber(a):
    """The dark seal between that frame and the glass: without it the chrome is lost on white paint."""
    p = glass(a, REAR_GLASS_BOX, (209, 27))
    g = np.pad(p, 1)
    return p & ~(g[:-2, 1:-1] & g[2:, 1:-1] & g[1:-1, :-2] & g[1:-1, 2:])


def seat(a):
    """The back of the seat in the door's window: the picture has it, in a grey as dark as the glass."""
    grey = (a.mean(-1) > 28) & (a.max(-1) - a.min(-1) < 24)
    return glass(a) & grey & (XX >= 183) & (XX <= 191) & (YY >= 24)


def pane_ega(light):
    odd = (XX + YY) % 2 == 1
    return np.select([light > .84, light > .62, light > .3, light > .1], [x.LIGHT, np.where(odd, x.LIGHT, x.GREY), x.GREY,
                     np.where(odd, x.GREY, x.BLACK)], x.BLACK)


def name_plate():
    """The name in the corner."""
    a = cells(np.asarray(Image.open(c.OUT / "side.png").convert("RGB")).astype(float))
    return (a.sum(-1) > 330) & (XX > 12) & (XX < 79) & (YY > 2) & (YY < 29)


def rear():
    """The back for the name entry: (picture, cover)."""
    a = cells(np.asarray(Image.open(c.OUT / "rear.png").convert("RGB")).astype(float))
    return a, (a.sum(-1) > 36) & (YY < 137)


def small_rear(big, cover):
    """The same for the score table: 48 x 28, by the real cars' widths and heights beside the others there."""
    box = (53, 3, 273, 136)
    a = np.dstack([big * cover[..., None], cover * 255.]).clip(0, 255).astype(np.uint8)
    b = np.asarray(Image.fromarray(a, "RGBA").resize((48, 28), Image.BOX, box)).astype(float)
    m = b[..., 3] > 100
    return np.where(m[..., None], (b[..., :3] * 255 / np.maximum(b[..., 3:], 1)).clip(0, 255), 0), m


# In 16 colours the little rear is set by hand: its outline is the scaled picture's, its lights are those of the GT in the traffic.
# The left half; the right one mirrors it. l, d: light and dark grey, r, R: dark and light red, o: brown.
SMALL = """............WWWWlllWWWWW ..........WlWWWWWWlWWlll .........WlWdddddddddddd ........WlWd............
           .......dlWld............ .......dlWld............ .......lWlWd............ ......WWWlWdWWWWWWdlllll
           ......lddlWddddllWWWWWWW ....lllWllWWWWWWWWWWWWll ..WlWWWWWWWWWWWWWWWWWWld ..lWWWWWWlllllllllllllll
           .Wlllllldddddddddddddddd Wlllllllllllllllllllllll WRllllRYYllRrrdlllllllll .RdlllRoooloWRdlllllllll
           .ldlllorrdlorrdlllllllll .llllldddlldddllllllllll .Wllllllllllllllllllllll .Wldllllllllldllllllllll
           ..dllllllllllddlllllllll .d.dlllllllldldlllllllll ddd.dddddddddddddddddddd .dddddd.........ldlddddd
           .dddddd................. .dddddd................. .dddddd................. .d.d...................."""
MIRROR = [(7, 3, "W"), (8, 2, "Wdd"), (9, 3, "ld")]
PLATE = ["WWWWWWWWWWWWWW", "WddWdWdWddWddW", "WdWWdWdWdWWddW", "WWWWWWWWWWWWWW"]      # the number plate with a hint of its letters
PLATE_AT = (14, 17)


def small_ega():
    """The little rear in EGA colours, 48 x 28, 0 where there is none."""
    rows = [list(h + h[::-1]) for h in SMALL.split()]
    for y, i, t in MIRROR + [(PLATE_AT[0] + n, PLATE_AT[1], t) for n, t in enumerate(PLATE)]:
        rows[y][i:i + len(t)] = t
    rows[PLATE_AT[0] + len(PLATE)][PLATE_AT[1]:PLATE_AT[1] + 14] = "d" * 14        # its shadow
    rgb = {".": 0, "W": 0xFFFFFF, "l": 0xAAAAAA, "d": 0x555555, "r": 0xAA0000, "R": 0xFF5555, "o": 0xAA5500, "Y": 0xFFFF55}
    a = np.array([[[rgb[c] >> n & 255 for n in (16, 8, 0)] for c in row] for row in rows])
    return np.where(a.any(-1), x.ega(a), 0)


def plate(a):
    """The same number plate on the scaled picture, for the Amiga."""
    a = a.copy()
    (y, i), tone = PLATE_AT, {"W": 0xFF, "d": 0x66}
    a[y:y + 4, i:i + 14] = np.array([[tone[c] for c in row] for row in PLATE])[..., None]
    a[y + 4, i:i + 14] = 0x88
    return a


# ---------------------------------------------------------------------------------------------- the data sheet

KNOWN = {0: ("Layout:mid engine/reardrive", "Approximate Price :"), 1: ("Engine type:twin-turbo dohc 90'V-6", "$470,000"),
         2: ("Displacement:3498cc", ""), 3: ("Compression ratio:8.3:1", "0-60mph:3.6s"), 4: ("Bhp @ rpm, SAE net:542 @ 7200", "0-100mph:7.8s"),
         5: ("Torque @ rpm, lb-ft:475 @ 4500", "1/4 mile:11.7s"), 6: ("Transmission:5 sp manual", "@ 125mph"),
         7: ("Braking from 80mph:225ft.", "Top speed:217mph"), 8: ("Tires:Bridgestone Expedia S-01,", "lb/Bhp:5.98"),
         9: ("255/45ZR-17 (f)", "Lateral Accel: 0.96g"), 10: ("345/35ZR-18 (r)", "")}
LEFT, RIGHT = (3, 137), (141, 219)
# The 1900 with 90 PS: power, torque and compression by auto motor und sport, 0-60 mph by Road & Track (June 1969), the top speed
# is the works' 185 km/h, lb/Bhp from 940 kg. The quarter mile is reckoned by the game's formula; no source gives one, nor the
# braking distance and lateral acceleration.
# The American cars had this engine only until 1970; that the sheet says 1973 all the same is StrikerAUT's decision.
SHEET = [(0, "Layout:", "front engine/reardrive", "Approximate Price:", ""), (1, "Engine type:", "Inline-4, CIH", "", "$3,712"),
         (2, "Displacement:", "116 cu.in.", "Year:", "1973"), (3, "Compression ratio:", "9.0:1", "0-60mph:", "10.8s"),
         (4, "PS (66 kW) @ rpm:", "90 @ 5100", "1/4 mile:", "17.8s"), (5, "Torque @ rpm, lb-ft:", "108 @ 2500", "", "@ 77mph"),
         (6, "Transmission:", "4 sp manual", "Top speed:", "115mph"), (7, "Tires:", "165HR-13", "lb/Bhp:", "23.3")]


# those that touch their neighbours there
LETTERS = {"H": "#.#/#.#/#.#/###/#.#/#.#/#.#/...", "C": ".##/#.#/#../#../#../#.#/.##/...", "L": "#../#../#../#../#../#../###/...",
           "v": ".../.../#.#/#.#/#.#/#.#/.#./...", "y": ".../.../#.#/#.#/#.#/.##/..#/##.", "6": "#../#../#../###/#.#/#.#/###/...",
           "I": "###/.#./.#./.#./.#./.#./###/...", "Y": "#.#/#.#/#.#/.#./.#./.#./.#./...",
           "k": "#../#../#.#/#.#/##./#.#/#.#/...", "W": "#...#/#...#/#...#/#.#.#/#.#.#/##.##/#...#/.....", "$": "..#./.###/#.../.##./...#/###./.#../...."}


def glyphs(ix):
    """The sheet's letters, cut out of the XJ220's."""
    font = {".": np.array([[i == 6] for i in range(8)]), " ": np.zeros((8, 2), bool)}
    for n, pair in KNOWN.items():
        for (x0, x1), s in zip((LEFT, RIGHT), pair):
            a = ix[90 + 10 * n:98 + 10 * n, x0:x1 + 1] == x.GREY
            cols, parts, i = a.any(0), [], 0
            while i < len(cols):
                j = i
                while j < len(cols) and cols[j]:
                    j += 1
                if j > i:
                    g = a[:, i:j]
                    if not (g.sum() == 1 and g[6].any()):
                        parts.append(g)
                i = max(j, i + 1)
            want = s.replace(" ", "").replace(".", "")
            if len(parts) != len(want):
                continue                                           # some letters touch there
            for ch, g in zip(want, parts):
                font.setdefault(ch, g)
    return font


def data_sheet():
    """The sheet in EGA colours, rows 88..199."""
    art = x.load("showroom_pc.png")
    x.sheet_margins(art)
    ix = x.ega(art)
    font = glyphs(ix)
    for ch, rows in LETTERS.items():
        font[ch] = np.array([[v == "#" for v in r] for r in rows.split("/")])
    ix[88:200, :221] = x.WHITE

    def width(s):
        return sum(font[ch].shape[1] + 1 for ch in s) - 1

    def write(s, px, y):
        for ch in s:
            g = font[ch]
            ix[y:y + 8, px:px + g.shape[1]][g] = x.GREY
            px += g.shape[1] + 1
        return px
    for n, *cells in SHEET:
        for (x0, x1), a, b in zip((LEFT, RIGHT), cells[::2], cells[1::2]):
            if not a and not b:
                continue
            y = 90 + 10 * n
            end = write(a, x0, y) if a else x0
            start = x1 + 1 - width(b) if b else x1 + 1
            write(b, start, y)
            for i in range(end + 1, start - 1, 2):
                ix[y + 6, i] = 14
    # the diagram: the other car's curve out, this one's in
    cols, rows = ix[177, :] == x.WHITE, ix[:, 311] == x.WHITE
    for y in range(93, 192):
        for i in range(236, 314):
            if ix[y, i] == 14 or (ix[y, i] == x.GREY and 244 <= i < 268 and (96 <= y < 110 or 128 <= y < 140)):
                ix[y, i] = x.WHITE if cols[i] or rows[y] else x.LIGHT
    for y in range(183, 193):                                      # its beginning lies on the axis with its marks
        if ix[y, 235] == 14:
            ix[y, 235] = x.LIGHT if y % 2 and y < 191 else x.WHITE
    ix[152, 239] = x.WHITE
    way, shifts = drive()
    im = Image.fromarray(ix.astype(np.uint8))
    place = lambda t, v: (round(235 + t * 1.975), round(192 - v * .99))
    ImageDraw.Draw(im).line([place(*q) for q in way], fill=14)
    bare, ix = ix, np.asarray(im).astype(int).copy()
    first = ix[:191, 235] == 14                                    # beside the axis, and not down into the 0 below it
    first[:88] = False
    ix[88:193, 235] = bare[88:193, 235]
    ix[191:193, 236:] = bare[191:193, 236:]
    ix[:191, 236][first] = 14
    for part in (ix[90:192, 222:235], ix[193:198, 222:]):          # a wrong pixel in each of the two 40
        part[part == x.GREY] = 14
    for n, (t, v) in enumerate(shifts):
        px, y = place(t, v)
        write(f"-{n + 1}-{n + 2}", px + 2, max(y - 3, 94))
    return ix


# ---------------------------------------------------------------------------------------------- the cockpit's parts

def gate(shades, dx=0, dy=0):
    """The open gear box, 64 x 56 at (248,139): a plate with the slots of four gears."""
    g = np.ones((56, 64), int)
    g[0], g[:, 0], g[-1], g[:, -1] = 3, 3, 2, 2
    g[1, 1:-1] = g[1:-1, 1] = 2
    ox, oy = 248 - dx, 139 - dy
    lines = [(274, 156, 274, 180), (292, 156, 292, 180), (274, 168, 292, 168)]
    for grow, v in ((2, 2), (1, 0)):
        for x0, y0, x1, y1 in lines:
            g[y0 - oy - grow:y1 - oy + grow + 1, x0 - ox - grow:x1 - ox + grow + 1] = v
    for n, (kx, ky) in enumerate(KNOBS[1:5]):
        for j, row in enumerate(c.FONT[str(n + 1)]):
            for i, ch in enumerate(row):
                if ch == "#":
                    g[ky - oy + (-9 if ky == 156 else 4 if dy else 5) + j, kx - ox - 1 + i] = 4
    return np.array(shades)[g]


def poses(angles):
    """{pose: (picture, what covers the instruments)}, and the dash without the wheel's boss and spokes."""
    bare = c.hubs(c.dash().copy())
    out = {}
    for n, deg in angles.items():
        w, cov = c.wheel(deg)
        out[n] = bare * (1 - cov[..., None]) + w, cov > .03
    return bare, out


def box_of(changed, step):
    """The box round what differs, its columns on multiples of `step`: x, y, w, h."""
    ys, xs = np.nonzero(changed)
    x0, x1 = xs.min() // step * step, (xs.max() // step + 1) * step
    return int(x0), int(ys.min()), int(x1 - x0), int(ys.max() + 1 - ys.min())


def cut(ix, box):
    bx, y, w, h = box
    return ix[y:y + h, bx:bx + w]


def make_pc(view, art):
    bare, pose = poses({0: -12, 1: 0, 2: 12})
    bx = x.ega(c.ega(bare))
    px = {n: np.where(cov, x.ega(c.ega(a)), bx) for n, (a, cov) in pose.items()}
    ix = px[1]
    inst = (TACH_BOX, BOX_Y, SPEED_BOX + BOX_W - TACH_BOX, BOX_H)
    items = [("dash", x.sprite(ix[111:200], 0, 111))]
    dot = np.zeros((4, 8), int)
    dot[:, 3:7] = x.RED
    dot[0, 3] = dot[0, 6] = dot[3, 3] = dot[3, 6] = 0
    items += [("dot", x.sprite(dot, 0, 0, (5, 2))), ("dota", x.mask(dot == 0, 0, 0, (5, 2)))]
    items += [("gbo0", x.sprite(x.patch(ix, 248, 139, 64, 56), 248, 139)),
              ("gbox", x.sprite(gate([x.BLACK, x.GREY, x.LIGHT, x.WHITE, x.WHITE]), 248, 139))]
    k, km = np.zeros((21, 32), int), np.ones((21, 32), bool)
    for j, row in enumerate(x.KNOB):
        for i, ch in enumerate(row):
            if ch == "." and (j in (0, 11) or (i < 2 or i > 10) and j in (1, 2, 3, 8, 9, 10)):
                continue
            km[4 + j, 7 + i] = False
            k[4 + j, 7 + i] = {"#": x.BLACK, "o": x.GREY, "x": x.LIGHT, "W": x.WHITE, ".": x.BLACK}[ch]
    items += [("gnob", x.sprite(k, 0, 0, (13, 10))), ("gnab", x.mask(km, 0, 0, (13, 10)))]
    for s in range(3):
        m = cut(pose[s][1], inst)
        items += [(f"inl{s + 1}", x.sprite(np.where(m, cut(px[s], inst), 0), 0, 0)), (f"ina{s + 1}", x.mask(~m, 0, 0))]
    items += [("inst", x.sprite(cut(bx, inst), inst[0], inst[1]))]
    # index 8 is black as well: compare what the planes hold
    flat = {n: np.where(a == 8, 0, a) for n, a in px.items()}
    for s, name in ((0, "whl1"), (2, "whl3")):
        d = flat[s] ^ flat[1]
        b = box_of(d, 8)
        items += [(name, x.sprite(cut(d, b), b[0], b[1]))]
    top = x.ega(x.load("cockpit_pc.png"))                          # the XJ220's frame
    top[:8, 244:320] = top[:8, 150:226]
    top[:, 0] = top[:, 1]
    top[18] = top[17]
    items += [("roof", x.sprite(top[:19], 0, 0))]
    fr = x.mirror_frame()
    items += [("mirr", x.road_mask(~fr, 232, 21))]
    disp = top[8:16, 32:80].copy()
    off = np.where(disp == x.LIGHT, x.GREY, disp)
    items += [("rad0", x.sprite(disp, 32, 8)), ("radb", x.sprite(off, 32, 8))]
    for n in range(1, 6):
        d = off.copy()
        for i in range(2 * n - 1):
            d[1:4, 1 + 5 * i:4 + 5 * i] = x.RED if n > 2 else 7
        items += [(f"rad{n}", x.sprite(d, 32, 8))]
    PC.mkdir(parents=True, exist_ok=True)
    (PC / "OPELGT.PES").write_bytes(x.archive(items))
    (PC / "OPELGT.BIN").write_bytes(car_record(False))

    # ---- the showroom, in front of the XJ220's blue
    was = x.ega(x.load("showroom_pc.png"))
    noise = np.random.default_rng(1968).random((200, 320))
    back = np.where(YY >= 66, 14, np.where(noise < x.backdrop((was == 14) * 1.), 14, np.where(noise < x.backdrop((was != 0) * 1.), 1, 0)))
    plate = name_plate()

    def car(a, m):
        return np.where(m, ega(a), np.where(SHADOW, 0, back))
    plain, plain_cover = art["side"]
    side_, cover = glazed(plain, plain_cover)
    see, edge, sky = screen(plain_cover)
    full = car(side_, cover)
    only = np.where(cover, ega(side_), 0)
    for a in (full, only):
        a[see], a[edge | chrome(plain)] = pane_ega(sky)[see], x.LIGHT
    wound = only.copy()                                            # with the door's window down
    for a in (full, only):                                         # the badge: too fine for a threshold
        for j, row in enumerate(("##.###", "#...#.", "#.#.#.", "##..#.")):
            a[48 + j, 111:117] = [x.GREY if v == "#" else x.LIGHT for v in row]
    full[plate] = x.WHITE
    full[79:], only[79:] = 0, 0
    where, light = pane(side_)
    shut, shade = pane_ega(light), np.where((XX + YY) % 2 == 1, x.GREY, x.BLACK)
    shut[seat(plain) | rubber(plain)] = x.BLACK
    full[where], only[where] = shut[where], shut[where]
    sheet = data_sheet()
    sb = [("car", x.sprite(only[:80], 0, 0)), ("name", x.sprite(full[:80], 0, 0)), ("stat", x.sprite(sheet[88:200], 0, 88))]
    on_black = lambda a, m: np.where(m, ega(a), 0)
    for i, (a, m) in enumerate(art["spin"]):
        for nm, b in (("frm", FRONT_BOX), ("rrm", REAR_BOX)):
            sb += [(f"{nm}{'ABC'[i]}", x.sprite(cut(on_black(a, m), b), b[0], b[1]))]
    names = []
    for i, (a, m) in enumerate(art["lamps"]):
        names.append(f"wnd{chr(65 + i)}")
        sb += [(names[-1], x.sprite(cut(on_black(a, m), LAMP_BOX), LAMP_BOX[0], LAMP_BOX[1]))]
    sb += [("glas", x.sprite(np.where(cut(glass(side_), GLASS_BOX), 15, 0), *GLASS_BOX[:2])),     # for the driver (td2_cars.c)
           ("wind", x.sprite(cut(wound, GLASS_BOX), *GLASS_BOX[:2])),
           ("shut", x.sprite(cut(only, GLASS_BOX), *GLASS_BOX[:2])),
           ("shad", x.sprite(cut(shade, GLASS_BOX), *GLASS_BOX[:2]))]
    sb += [("gcar", x.sprite(only[13:79], 0, 101)), ("gmsk", x.mask(~(cover | where | SHADOW)[13:79], 0, 101))]
    (PC / "OPELGTSB.PES").write_bytes(x.archive(sb))
    (PC / "OPELGT.SS").write_bytes(f"{len(names)} {len(names)}\r\nfrmAfrmBfrmC\r\nrrmArrmBrrmC\r\n{''.join(names)}\r\n".encode())

    # ---- the high scores
    a, m = art["rear"]
    big = np.where(m, ega(a), 0)[2:138, 40:280]
    (PC / "OPELGTLL.PES").write_bytes(x.archive([("opel", x.sprite(big, 40, 2))]))
    out = np.zeros((28, 72), int)
    out[:, 12:60] = small_ega()
    (PC / "OPELGTSL.PES").write_bytes(x.archive([("opel", x.sprite(out, 0, 0, (36, 14)))]))
    if view:
        o = np.zeros((600, 640), int)
        o[:200, :320], o[:200, 320:] = np.where(YY > 110, px[0], top * (YY < 19)), np.where(YY > 110, px[2], 0)
        o[139:195, 568:632] = gate([x.BLACK, x.GREY, x.LIGHT, x.WHITE, x.WHITE])
        o[200:400, :320] = np.where(YY < 88, full, sheet)
        o[200:280, 320:] = on_black(*art["lamps"][-1])[:80]
        o[280:360, 320:] = bx[111:191]
        o[400:536, :240], o[400:428, 250:322] = big, out
        Image.fromarray(x.EGA[o].astype(np.uint8)).resize((1280, 1440), 0).save(view / "gt_pc.png")
    return sheet


def make_amiga(view, art, sheet):
    AM.mkdir(parents=True, exist_ok=True)
    bare, pose = poses({0: -16, 1: -8, 2: 0, 3: 8, 4: 16})
    needle = 0xF52
    fixed = {0: 0x000, 1: 0x111, 17: needle, 21: needle, 31: 0xF22}
    rest = x.quantise(np.concatenate([pose[2][0][117:], bare[117:]]), 27, fixed.values())
    pal = [fixed.get(i) for i in range(32)]
    for i, v in zip([i for i in range(32) if i not in fixed], rest):
        pal[i] = v
    use = [i for i in range(32) if i not in (17, 21)]
    bx = x.nearest(bare, pal, use)
    px = {n: np.where(cov, x.nearest(a, pal, use), bx) for n, (a, cov) in pose.items()}
    ix = px[2]
    (AM / "OPELGTDash").write_bytes(x.ilbm(np.where(YY >= 117, ix, 0), pal))
    items = []
    for n, s in enumerate((0, 1, 3, 4)):
        d = np.where(YY >= 117, px[s] ^ ix, 0)
        b = box_of(d, 16)
        items += [(f"whl{n}", x.shape(cut(d, b), b[0], b[1]))]
    for n, s in zip("01C23", range(5)):
        shown = (~pose[s][1]).astype(int)
        for nm, x0 in (("spm", SPEED_BOX), ("tcm", TACH_BOX)):
            items += [(nm + n, x.shape(cut(shown, (x0, BOX_Y, BOX_W, BOX_H)), x0, BOX_Y))]

    def pick(*v):
        return [int(x.nearest(np.array([[q]]), pal, use)[0, 0]) for q in v]
    g = ix[139:195, 240:320].copy()
    g[:, 8:72] = gate(pick((0, 0, 0), (40, 40, 44), (92, 92, 98), (150, 150, 156), (225, 225, 230)), 6, 5)
    items += [("gbox", x.shape(g ^ ix[139:195, 240:320], 240, 139))]
    kn = np.zeros((24, 32), int)
    lights = [i for i in range(17, 32) if max(x.rgb12([pal[i]])[0]) - min(x.rgb12([pal[i]])[0]) < 40]

    def shade(v):
        return min(lights, key=lambda i: abs(int(x.rgb12([pal[i]])[0].sum()) - 3 * v)) - 16
    for j, row in enumerate(x.KNOB):
        for i, ch in enumerate(row):
            if ch == "." and (i < 2 or i > 10):
                continue
            kn[j, i] = {"#": shade(30), "o": shade(80), "x": shade(150), "W": shade(240), ".": shade(40)}[ch]
    items += [("gnob", x.shape(kn, 0, 0))]
    greys = list(range(17, 29))
    top = x.load("cockpit_amiga.png")
    top[:8, 244:320] = top[:8, 150:226]
    top[:, 0] = top[:, 1]
    w = x.nearest(top, x.ROAD, greys + [9])
    w[(w == 9) & ~((YY < 17) & (XX > 30) & (XX < 82))] = 20
    w[18] = w[17]
    pad = np.zeros((7, 320), int)                                  # the dash's first rows; the bonnet is the renderer's
    pad[1:] = x.nearest(pose[2][0], x.ROAD, greys)[111:117]
    items += [("hood", x.shape(pad, 0, 110)), ("roof", x.shape(w[:19], 0, 0))]
    fr = np.zeros((25, 96), int)
    pcm = x.mirror_frame()
    fr[:, 8:] = np.where(pcm, w[21:46, 232:320], 0)
    fr[:, 8:][pcm & (fr[:, 8:] > 21)] = 19
    items += [("mirr", x.shape(fr, 224, 21))]
    disp = w[8:16, 32:80]
    rest_ = np.where(disp == 9, 18, disp)
    items += [("rad0", x.shape(disp ^ disp, 32, 8))]
    for n in range(1, 6):
        d = rest_.copy()
        for i in range(2 * n - 1):
            d[1:4, 1 + 5 * i:4 + 5 * i] = 16 if n > 2 else 5
        items += [(f"rad{n}", x.shape(d ^ disp, 32, 8))]
    (AM / "OPELGTDash.Shp").write_bytes(x.archive(items, True))
    (AM / "OPELGT.B").write_bytes(car_record(True))

    # ---- the showroom, in front of a blue as deep as that of the other Muscle Cars, those of Test Drive II
    plain, plain_cover = art["side"]
    side_, cover = glazed(plain, plain_cover)
    lit, lit_cover = art["lamps"][-1]
    back = [0x002, 0x004, 0x006]
    cols = x.quantise(np.concatenate([side_[cover], lit[lit_cover]]), 23, [0x000, 0xEEE])
    spal = [0] + cols + [0x742, 0x954, 0xC75] + [0xEEE, 0x111] + back       # three for the driver's face
    noise = np.random.default_rng(1968).random((200, 320))
    blue = np.where((YY - 17) / 27 > noise, 30, 29)
    blue = np.where((YY - 43) / 27 > noise, 31, blue)
    blue[(YY == 1) | (XX == 0) | (XX == 319)] = 31
    blue[0] = 0
    blue[SHADOW] = 0

    def paint(a, m):
        return np.where(m, x.nearest(a, spal, range(29)), blue)
    pic = paint(side_, cover)
    where, light = pane(side_)
    grey = lambda v: x.nearest(np.repeat(v[..., None], 3, axis=2), spal, range(29))
    steps = np.round(light * 7) / 7                                # in bands, as on the other cars
    shut, shade = grey(48. + 115 * steps), grey(30. + 62 * steps)
    shut[seat(plain) | rubber(plain)] = grey(np.full((1, 1), 26.))[0, 0]
    pic[where] = shut[where]
    pic[name_plate()] = 27
    pic[83:] = 0
    (AM / "OPELGT.ST").write_bytes(x.ilbm(pic, spal))
    items = []
    for i, (a, m) in enumerate(art["spin"]):
        for nm, b in (("frm", FRONT_BOX), ("rrm", REAR_BOX)):
            items += [(f"{nm}{i}", x.shape(cut(paint(a, m), b), b[0], b[1]))]
    lx, ly, lw, lh = box_of(name_plate(), 16)                      # wipes the name away
    items += [("logo", x.shape(np.zeros((lh, lw), int), lx, ly)),
              ("glas", x.shape(cut(glass(side_), GLASS_BOX).astype(int), *GLASS_BOX[:2])),      # for the driver (td2_cars.c)
              ("wind", x.shape(cut(paint(side_, cover), GLASS_BOX), *GLASS_BOX[:2])),
              ("shut", x.shape(cut(pic, GLASS_BOX), *GLASS_BOX[:2])),
              ("shad", x.shape(cut(shade, GLASS_BOX), *GLASS_BOX[:2]))]
    order = ["frm0", "frm1", "frm2", "rrm0", "rrm1", "rrm2"] + ["logo"] * 5
    for i, (a, m) in enumerate(art["lamps"][1:]):
        items += [(f"wn{i:02d}", x.shape(cut(paint(a, m), LAMP_BOX), LAMP_BOX[0], LAMP_BOX[1]))]
        order.append(f"wn{i:02d}")
    (AM / "OPELGT.ST.Shp").write_bytes(x.archive(items, True))
    (AM / "OPELGT.SS").write_bytes(f"{len(order)}\n{len(order) - 2}\n{chr(10).join(order)}\n\n".encode())
    shades = np.zeros(16, int)
    shades[[x.GREY, x.WHITE, x.LIGHT, 14]] = 0, 1, 2, 3
    s = shades[sheet]
    s[(s == 3) & ((XX < 235) | (YY > 190))] = 2                                   # only the curve is blue on their sheets
    s[:88] = 0
    (AM / "OPELGT.SB").write_bytes(x.ilbm(np.repeat(s, 2, axis=1), [0x000, 0xCCD, 0x99A, 0x00F], 2))

    # ---- the petrol station
    on, gas = cover | where, x.rgb12(spal)[pic]                    # with its panes, as in the showroom
    gpal = [0, 0x000] + x.quantise(gas[on], 12, [0x000])
    g = np.zeros((200, 320), int)
    g[109:175] = np.where(on, x.nearest(gas, gpal, range(1, 14)), np.where(SHADOW, 1, 0))[13:79]
    (AM / "OPELGTGasCar").write_bytes(x.ilbm(g, gpal + [0] * 18))

    # ---- the high scores
    (a, m), (b, mb) = art["rear"], art["small"]
    rpal = [0, 0xCCC] + [int(v) for v in x.quantise(np.concatenate([a[m], b[mb]]), 29, [0xCCC])]
    rpal += [0] * (32 - len(rpal))
    big = np.where(m, x.nearest(a, rpal, range(1, 31)), 0)
    (AM / "OPELGTLogo").write_bytes(x.ilbm(big, rpal))
    small = np.zeros((28, 80), int)
    small[:, 10:58] = np.where(mb, x.nearest(plate(b), rpal, range(1, 31)), 0)
    (AM / "OPELGTLogo.Shp").write_bytes(x.archive([("logo", x.shape(small, 0, 0))], True))
    (AM / "OPELGTLogo.Pal").write_text("".join(f"{v:03X}\n" for v in rpal), newline="\n")
    if view:
        o = np.zeros((600, 640, 3), int)
        o[:200, :320], o[:200, 320:] = x.rgb12(pal)[px[0]], x.rgb12(pal)[px[4]]
        o[139:195, 560:640] = x.rgb12(pal)[ix[139:195, 240:320]]
        gb = ix[139:195, 240:320].copy()
        o[200:400, :320] = np.where((YY < 88)[..., None], x.rgb12(spal)[pic], x.rgb12([0x000, 0xCCD, 0x99A, 0x00F])[s])
        o[200:280, 320:] = x.rgb12(spal)[paint(lit, lit_cover)][:80]
        o[290:400, 320:] = np.where((g > 0)[..., None], x.rgb12(gpal)[np.minimum(g, 13)], (90, 120, 90))[90:200]
        o[400:600, :320] = x.rgb12(rpal)[big]
        o[400:428, 340:420] = x.rgb12(rpal)[small]
        Image.fromarray(o.astype(np.uint8)).resize((1280, 1440), 0).save(view / "gt_amiga.png")


def make_hood():
    """The bonnet as rows of characters: 1..6 a shade of the paint, d and l the wipers' two greys."""
    a, cover = c.bonnet(False)
    of = {v: str(i) for i, v in enumerate(c.AMIGA_PAINT)} | {(34, 34, 34): "d", (102, 102, 102): "l"}
    top = int(np.nonzero(cover)[0].min())
    rows = ["".join(of[tuple(int(v) for v in a[y, i])] if cover[y, i] else "." for i in range(320)) for y in range(top, c.BASE)]
    text = ["#pragma once", "/* The bonnet of the Opel GT with its wipers, the rows above the dashboard. Made by tools/make_opel_gt_car.py.",
            " * '.': nothing there; 1 to 6: the paint, dark to light; d, l: the wipers. */", f"#define OPEL_HOOD_H {len(rows)}", "",
            "static const char OPEL_HOOD[OPEL_HOOD_H][321] = {"]
    (BASE / "src/enhanced/opel_hood.h").write_text("\n".join(text + [f'    "{r}",' for r in rows] + ["};", ""]), encoding="utf-8", newline="\n")


def main():
    view = Path(sys.argv[1]) if len(sys.argv) > 1 else None
    art = {"side": side(), "spin": [side(30 * i) for i in range(3)], "lamps": [side(0, *v) for v in LAMPS[:6]]}
    art["lamps"] += [art["lamps"][-1]] * 2
    art["rear"] = rear()
    art["small"] = small_rear(*art["rear"])
    make_hood()
    sheet = make_pc(view, art)
    make_amiga(view, art, sheet)
    way, shifts = drive()
    print("0-60:", next(round(t, 1) for t, v in way if v >= 60), "s, shifts", [(round(t, 1), round(v)) for t, v in shifts])
    for f in sorted([*PC.iterdir(), *AM.iterdir()]):
        print(f"{f.stat().st_size:7d}  {f.relative_to(BASE).as_posix()}")


if __name__ == "__main__":
    main()
