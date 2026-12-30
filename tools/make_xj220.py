#!/usr/bin/env python3
"""Builds the game files of the Jaguar XJ220 from the pictures in assets/xj220/source.

    python tools/make_xj220.py [PREVIEW_DIR]         (needs Pillow and numpy)

The car is not in the original game, so its files are shipped with the program, in the game's own formats:
    assets/xj220/pc/     XJ220.PES .BIN .SS, XJ220SB.PES, XJ220LL.PES (name entry), XJ220SL.PES (score table)
    assets/xj220/amiga/  XJ220.B .SS .ST .ST.Shp .SB, XJ220Dash(.Shp), XJ220Logo(.Shp .Pal), XJ220GasCar
The formats: ENGINE.md and FORMATS.md of test-drive-sdl3. The pictures are 320 x 200 (cockpit, showroom) and
224 x 128 (rear), each in an EGA and an Amiga version that lie exactly over each other.
"""
import math
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent / "assets" / "xj220"
SRC, PC, AM = ROOT / "source", ROOT / "pc", ROOT / "amiga"

EGA = np.array([(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170), (170, 170, 170),
                (255, 255, 85), (0, 0, 0), (85, 85, 85), (170, 85, 0), (85, 255, 85), (85, 255, 255),
                (255, 85, 85), (85, 85, 255), (255, 255, 255)], int)
ROAD = [0x000, 0x00F, 0x673, 0x853, 0x3BF, 0xEE2, 0x743, 0x48F, 0xD32, 0x1D6, 0x686, 0x00F, 0xAAA, 0x999, 0x00B, 0x009,
        0xE00, 0x000, 0x111, 0x222, 0x333, 0x444, 0x555, 0x666, 0x777, 0x888, 0x999, 0xCCC, 0xFFF, 0x821, 0xB32, 0xF66]
BLACK, GREY, LIGHT, WHITE, RED = 0, 9, 6, 15, 13
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]])

# ---------------------------------------------------------------------------------------------- the car's data

# Geometry of the cockpit picture (both versions)
SPEEDO, TACH = (65, 167), (113, 167)
WHEEL, RX, RY = (115, 205), 98.0, 86.0             # the steering wheel's centre and outer radii
INST = (40, 143, 96, 46)                           # the instruments: x, y, width, height
NEEDLE = 19

GEARS, RPM_LIMIT, GRIP, DRIFT = 5, 8400, 4650, 14
# rpm = ratio x mph / 256. The car's own gears (3.00 1.95 1.42 1.09 0.85) with 217 mph at 7900 rpm in fifth.
RATIOS = [0, 33000, 21400, 15600, 11960, 9325, 0]
TORQUE = [(0, 110), (1000, 110), (2000, 122), (3000, 160), (3800, 192), (4500, 205), (5500, 200), (6500, 190),
          (7200, 178), (7900, 162), (8400, 140), (9000, 90), (10240, 20)]
# the shift gate: 1 up left, 2 down left, 3 up, 4 down, 5 up right
KNOBS = [(272, 168), (272, 156), (272, 180), (284, 156), (284, 180), (296, 156), (0, 0)]
NODES = {0: (272, 156), 1: (272, 168), 2: (272, 180), 4: (284, 156), 5: (284, 168), 6: (284, 180), 8: (296, 156), 9: (296, 168)}
NODE_GEAR = {0: 1, 2: 2, 4: 3, 6: 4, 8: 5}
# direction of the stick (0 none, 1 up, then clockwise) x node -> next node
TRANS = [
    [0] * 16,
    [0, 0, 5, 0, 4, 4, 5, 0, 8, 8] + [0] * 6, [0, 4, 5, 0, 4, 8, 9, 0, 8, 8] + [0] * 6,
    [0, 5, 2, 0, 4, 9, 6, 0, 8, 9] + [0] * 6, [5, 6, 2, 0, 9, 6, 6, 0, 9, 9] + [0] * 6,
    [1, 2, 2, 0, 5, 6, 6, 0, 9, 6] + [0] * 6, [1, 2, 2, 0, 1, 2, 6, 0, 5, 6] + [0] * 6,
    [0, 1, 2, 0, 4, 1, 6, 0, 8, 5] + [0] * 6, [0, 0, 1, 0, 4, 0, 1, 0, 8, 4] + [0] * 6]


def interp(points, x):
    for (a, b), (c, d) in zip(points, points[1:]):
        if a <= x <= c:
            return b + (d - b) * (x - a) / (c - a)
    return points[-1][1]


def tip(pivot, degrees):
    """The needle's tip; degrees clockwise from straight down."""
    a = math.radians(degrees)
    return round(pivot[0] - NEEDLE * math.sin(a)), round(pivot[1] + NEEDLE * math.cos(a))


def car_record(amiga):
    e = ">" if amiga else "<"
    r = bytearray(1238)

    def w(o, *v):
        struct.pack_into(f"{e}{len(v)}H", r, o, *v)
    w(0, GEARS, 15000, RPM_LIMIT, 1, round(GRIP / 72.6) if amiga else GRIP, DRIFT)
    w(0x0C, *((110, 208, 90) if amiga else (112, 211, 90)))        # the wheel marker's circle
    w(0x12, *RATIOS)
    w(0x20, *[c for k in KNOBS for c in k])
    w(0x3C, *[c for i in range(16) for c in NODES.get(i, (0, 0))])
    for i, row in enumerate(TRANS):
        r[0x7C + 16 * i:0x7C + 16 * i + 16] = bytes(row)
    r[0x10C:0x11C] = bytes(NODE_GEAR.get(i, 0) for i in range(16))
    r[0x11C:0x16C] = bytes(round(interp(TORQUE, i * 128)) for i in range(80))
    w(0x16C, 1)
    r[0x16E:0x172] = bytes(SPEEDO + TACH)
    w(0x172, INST[0], INST[1], INST[0] + 48, INST[1])              # the needle boxes (Amiga)
    for mph in range(215):                                         # the dial is in km/h, 0..360
        r[0x17A + 2 * mph:0x17C + 2 * mph] = bytes(tip(SPEEDO, 47.5 + 270.5 * min(mph * 1.609344, 366) / 360))
    for i in range(215):
        r[0x328 + 2 * i:0x32A + 2 * i] = bytes(tip(TACH, 46 + 268 * min(i * 64, 8700) / 8000))
    return bytes(r)


# ---------------------------------------------------------------------------------------------- file formats

def crc16(data):
    c = 0
    for b in data:
        c ^= b
        for _ in range(8):
            c = c >> 1 ^ (0xA001 if c & 1 else 0)
    return c


def archive(items, amiga=False):
    e = ">" if amiga else "<"
    if amiga:                                                      # the game stops searching at the first higher name
        items = sorted(items, key=lambda i: i[0].ljust(4).encode())
    data, offs = b"", []
    for _, blob in items:
        offs.append(len(data))
        data += blob + (b"\0" if len(blob) & 1 else b"")
    head = b"".join(n.ljust(4).encode() for n, _ in items) + struct.pack(f"{e}{len(offs)}I", *offs)
    raw = struct.pack(f"{e}IH", 6 + len(head) + len(data), len(items)) + head + data
    return raw if amiga else b"Pckd" + struct.pack("<IIHH", len(raw), len(raw), 2, crc16(raw)) + raw


def bits(plane):
    return np.packbits(plane.astype(np.uint8), axis=1).tobytes()


def sprite(ix, x, y, hot=(0, 0)):
    h, w = ix.shape
    assert w % 8 == 0
    ix = np.where(ix == 8, 0, ix)
    return struct.pack("<HHHHhh4B", w // 8, h, *hot, x, y, 1, 2, 4, 8) + b"".join(bits(ix >> p & 1) for p in range(4))


def mask(keep, x, y, hot=(0, 0)):
    """An AND mask: `keep` True leaves the picture as it is."""
    return sprite(np.where(keep, 15, 0), x, y, hot)


def road_mask(keep, x, y):
    """An AND mask for the road buffer, which has the planes 0..2 only: one stored plane for all three."""
    h, w = keep.shape
    return struct.pack("<HHHHhh4B", w // 8, h, 0, 0, x, y, 0x87, 0, 0, 0) + bits(keep)


def shape(ix, x, y, planes=5):
    h, w = ix.shape
    assert w % 16 == 0
    return struct.pack(">HHhhhhHH", w // 8, h, 0, 0, x, y, planes, w // 8 * h) + b"".join(bits(ix >> p & 1) for p in range(planes))


def byterun(row):
    out, i = bytearray(), 0
    while i < len(row):
        n = 1
        while i + n < len(row) and n < 128 and row[i + n] == row[i]:
            n += 1
        if n >= 3:
            out += bytes([257 - n, row[i]])
            i += n
            continue
        j = i
        while j < len(row) and j - i < 128 and not (j + 2 < len(row) and row[j] == row[j + 1] == row[j + 2]):
            j += 1
        out += bytes([j - i - 1]) + row[i:j]
        i = j
    return bytes(out)


def ilbm(ix, palette, planes=5):
    h, w = ix.shape

    def chunk(name, d):
        return name + struct.pack(">I", len(d)) + d + (b"\0" if len(d) & 1 else b"")
    body = b"".join(byterun(np.packbits((ix[y] >> p & 1).astype(np.uint8)).tobytes()) for y in range(h) for p in range(planes))
    cmap = b"".join(bytes(((c >> 8) << 4, (c >> 4 & 15) << 4, (c & 15) << 4)) for c in palette)
    d = b"ILBM" + chunk(b"BMHD", struct.pack(">HHhhBBBBHBBhh", w, h, 0, 0, planes, 0, 1, 0, 0, 10, 11, w, h))
    return b"FORM" + struct.pack(">I", len(d) + len(chunk(b"CMAP", cmap)) + len(chunk(b"BODY", body))) + d + chunk(b"CMAP", cmap) + chunk(b"BODY", body)


# ---------------------------------------------------------------------------------------------- pictures

def load(name):
    return np.asarray(Image.open(SRC / name).convert("RGB")).astype(int)


def ega(rgb):
    d = ((rgb[..., None, :] - EGA) ** 2).sum(-1)
    d[..., 8] = 1 << 30
    return d.argmin(-1)


def rgb12(palette):
    return np.array([((c >> 8) * 17, (c >> 4 & 15) * 17, (c & 15) * 17) for c in palette], int)


def nearest(rgb, palette, allowed=None):
    """Colour indices of `palette` (12-bit), only those in `allowed`."""
    allowed = list(range(len(palette))) if allowed is None else list(allowed)
    p = rgb12([palette[i] for i in allowed])
    out = np.zeros(rgb.shape[:-1], int)
    for y in range(rgb.shape[0]):
        out[y] = np.array(allowed)[((rgb[y, ..., None, :] - p) ** 2 @ np.array([3, 5, 2])).argmin(-1)]
    return out


def quantise(pixels, n, fixed=()):
    """n 12-bit colours for the pixels (k-means), beside the fixed ones."""
    px, count = np.unique((pixels.reshape(-1, 3) + 8) // 17, axis=0, return_counts=True)
    px, weight = px.astype(float), count ** 0.6
    fix = np.array([(c >> 8, c >> 4 & 15, c & 15) for c in fixed], float).reshape(-1, 3)
    cent = px[[count.argmax()]]
    while len(cent) < min(n, len(px)):
        every = np.concatenate([cent, fix])
        d = ((px[:, None] - every) ** 2).sum(-1).min(1)
        cent = np.concatenate([cent, px[[(d * weight).argmax()]]])
    for _ in range(25):
        lab = ((px[:, None] - np.concatenate([cent, fix])) ** 2).sum(-1).argmin(1)
        for k in range(len(cent)):
            if (lab == k).any():
                cent[k] = np.average(px[lab == k], axis=0, weights=weight[lab == k])
    c = sorted({tuple(int(round(v)) for v in t) for t in cent}, key=sum)
    c = [r << 8 | g << 4 | b for r, g, b in c]
    return c + [0] * (n - len(c))


def poly(points, size=(320, 200)):
    im = Image.new("1", size)
    ImageDraw.Draw(im).polygon(points, fill=1, outline=1)
    return np.array(im)


YY, XX = np.mgrid[0:200, 0:320]


# ---------------------------------------------------------------------------------------------- the cockpit

def clean_dash(a, pc):
    """The dash without needles, wheel marker and what belongs to the picture's own frame."""
    a = a.copy()
    black, white = (0, 0, 0), (255, 255, 255) if pc else (232, 232, 238)
    hub, edge = ((85, 85, 85), (170, 170, 170)) if pc else ((68, 68, 72), (140, 140, 146))
    # speedometer: the 2 of 240 like the one of 120, the odometer's digit like its neighbour
    for x, y in [(72, y) for y in range(146, 158)] + [(71, y) for y in range(149, 158)] + [(73, y) for y in range(147, 153)] + \
            [(70, y) for y in range(152, 159)] + [(68, y) for y in range(153, 159)] + [(69, y) for y in range(152, 159)] + \
            [(x, y) for y in range(158, 159) for x in range(66, 73)] + [(x, y) for y in range(162, 171) for x in range(61, 70)]:
        a[y, x] = black
    a[153:158, 69:72] = a[153:158, 54:57]
    a[159:162, 65:70] = a[159:162, 61:66]
    a[145, 73] = a[146, 73] = a[147, 72] = white
    # tachometer
    for y in range(162, 178):
        for x in range(110, 131):
            t = min(max(((x - 113) * 15 + (y - 167) * 9) / 306, -.2), 1)
            if math.hypot(x - 113 - 15 * t, y - 167 - 9 * t) < 1.9 and not (x >= 127 and y <= 171) and not (x <= 118 and y >= 172):
                a[y, x] = black
    for cx in (SPEEDO[0], TACH[0]):
        for y, x0, x1 in ((164, 64, 66), (165, 63, 67), (166, 62, 67), (167, 62, 67), (168, 63, 67), (169, 64, 65)):
            a[y, cx - 65 + x0:cx - 65 + x1 + 1] = hub
        a[166:168, cx - 3] = a[168, cx - 2] = edge
        a[169, cx - 1:cx + 1] = edge
    a[116:125, 108:116] = a[116:125, 100:108][:, ::-1]            # the marker on the wheel
    a[:, 0] = a[:, 1]
    a[199] = a[198]
    a[111:139, 315:] = a[111:139, 310:315][:, ::-1]
    return a


RIM = np.hypot((XX + .5 - WHEEL[0]) / RX, (YY + .5 - WHEEL[1]) / RY)
# the wheel's boss and spokes: below the light line under the instruments
CONTOUR = [(36, 180), (36, 188), (39, 191), (46, 193), (64, 193), (73, 192), (82, 190), (91, 188), (100, 186), (103, 185), (112, 183),
           (117, 183), (122, 185), (127, 187), (135, 189), (145, 191), (152, 192), (160, 193), (185, 193), (192, 191), (194, 189), (194, 184)]


def cockpit(a, pc):
    """(the dash with the wheel straight, turned pictures by angle, what covers the instruments by angle, the dash
    without the wheel's boss)"""
    panel = np.array((85, 85, 85)) if pc else a[189, 80:88].mean(0).astype(int)
    boss = (poly(CONTOUR + [(204, 184), (212, 199), (18, 199), (26, 180)]) | (a.sum(2) > 330) & (YY >= 182) & (YY <= 194) &
            poly([(34, 180), (40, 189), (60, 191), (112, 181), (170, 191), (192, 189), (196, 180), (200, 199), (30, 199)])) & (RIM < .9)
    bare = a.copy()
    bare[boss] = panel
    dial = np.hypot(XX - 112.5, YY - 165.5) < 23
    bare[dial & boss] = 0
    inside = RIM < .9

    def turned(deg):
        if not deg:
            return a, boss
        t = math.radians(deg)                                       # clockwise
        x, y = XX + .5 - WHEEL[0], (YY + .5 - WHEEL[1]) * RX / RY
        sx = np.floor(x * math.cos(t) + y * math.sin(t) + WHEEL[0]).astype(int)
        sy = np.floor((-x * math.sin(t) + y * math.cos(t)) * RY / RX + WHEEL[1]).astype(int)
        sy = np.where(sy > 199, 199 - (sy & 1), sy)               # below the picture: as its last rows
        sx, sy = sx.clip(20, 210), sy.clip(150, 199)
        cov = boss[sy, sx] & inside
        pix = a[sy, sx]
        if pc:                                                      # dither the shades again: chequers do not turn
            on = np.pad((a.sum(2) > 0).astype(int), 1, mode="edge")
            tone = sum(on[1 + j:201 + j, 1 + i:321 + i] for j in (-1, 0, 1) for i in (-1, 0, 1))[sy, sx]
            lit = np.where(tone > 7, 85, np.where((tone > 1) & ((XX + YY) & 1 == 1), 85, 0))
            pix = np.where((pix[..., 0] == 170)[..., None], pix, lit[..., None])
        out = np.where(cov[..., None], pix, bare)
        return np.where(inside[..., None], out, a), cov
    return bare, turned, inside


def patch(ix, x, y, w, h):
    return ix[y:y + h, x:x + w]


def gate(ix_of, dx=0, dy=0):
    """The open gear box, 64 x 56 at (248,139): a plate with the slots of the shift gate. Values: 0..4 shades."""
    g = np.ones((56, 64), int)
    g[0], g[:, 0], g[-1], g[:, -1] = 3, 3, 2, 2
    g[1, 1:-1] = g[1:-1, 1] = 2
    ox, oy = 248 - dx, 139 - dy

    def slot(x0, y0, x1, y1):
        g[y0 - oy - 2:y1 - oy + 3, x0 - ox - 2:x1 - ox + 3] = np.maximum(g[y0 - oy - 2:y1 - oy + 3, x0 - ox - 2:x1 - ox + 3], 2)
    lines = [(272, 156, 272, 180), (284, 156, 284, 180), (296, 156, 296, 168), (272, 168, 296, 168)]
    for s in lines:
        slot(*s)
    for x0, y0, x1, y1 in lines:
        g[y0 - oy - 1:y1 - oy + 2, x0 - ox - 1:x1 - ox + 2] = 0
    digits = {1: ["#", "#", "#", "#", "#"], 2: ["###", "..#", "###", "#..", "###"], 3: ["###", "..#", "###", "..#", "###"],
              4: ["#.#", "#.#", "###", "..#", "..#"], 5: ["###", "#..", "###", "..#", "###"]}
    for n, (x, y) in {1: (272, 156), 2: (272, 180), 3: (284, 156), 4: (284, 180), 5: (296, 156)}.items():
        up = y == 156
        for j, row in enumerate(digits[n]):
            for i, c in enumerate(row):
                if c == "#":
                    g[y - oy + (-9 if up else 4 if dy else 5) + j, x - ox - 1 + i] = 4
    return np.array(ix_of)[g]


KNOB = ["....#####....", "..##ooooo##..", ".#ooxxxxooo#.", ".#oxxWWxxoo#.", "#ooxWWxxoooo#", "#ooxxxxooooo#", "#oooxxoooooo#",
        "#oooooooooo.#", ".#oooooooo.#.", ".#ooooooo..#.", "..##.....##..", "....#####...."]


# ---------------------------------------------------------------------------------------------- the car's side

BODY = [(22, 55), (26, 49), (40, 43), (58, 35), (72, 31), (88, 30), (97, 25), (108, 21), (122, 16), (134, 14), (168, 14), (182, 16), (196, 19),
        (212, 23), (230, 26), (246, 27), (274, 26), (274, 48), (271, 53), (264, 62), (252, 67), (240, 69), (238, 73), (228, 76), (207, 76),
        (198, 72), (194, 71), (94, 71), (91, 74), (82, 76), (63, 76), (54, 72), (52, 70), (24, 69), (22, 66)]
SHADOW = [(26, 71), (264, 71), (258, 76), (34, 76)]
FRONT, REAR = (72.5, 59.0), (217.5, 59.0)
GLASS = {21: (128, 156), 22: (127, 156), 23: (126, 157), 24: (125, 157), 25: (124, 157), 26: (124, 157), 27: (123, 158), 28: (123, 158),
         29: (122, 158), 30: (121, 159), 31: (121, 150), 32: (121, 141)}
# The driver to the car's scale (1.15 m high): the head is 11 pixels high and just under the low roof.
DRIVER = ["....HHHHHH......", "...HHHHHHHH.....", "..HHHHHHHHHH....", "..SSSHHHHHHH....", "..SSSSHHSHHH....", "..GGGGGGSHHH....",
          ".SSGGSSSsHH.....", "SSSSSSSSsHH.....", "..SSSSSSsH......", "..SssSSSs.......", "...SSSSssTTTT...", ".TTTTTTTTTTTTTT."]
DRIVER_X = 132
# V for victory: two fingers, the others folded under the thumb, and the cuff. (Dark dots there would make it a rabbit.)
HAND = ["..S...S", "..SS.SS", "...S.S.", "..SSSS.", ".SSsss.", ".SSSSS.", "..SSSs.", "..TTTt.", ".TTTTt."]
# The window's pictures: pixels rolled down, and how far the hand is below its place (None: at the wheel). The hand goes
# up once and stays there; xj220_greeting_ms() in src/xj220.c has the times from picture 9 on.
WINDOW = [(s, None) for s in (0, 1, 2, 4, 5, 7, 8, 10, 12)] + [(12, h) for h in (4, 2, 0, 0, 0)]


def sheet_margins(art):
    """The data sheet where the other cars have it: the text from (3,90) on, plain paper to the edges, and the same
    margin before the diagram as on the left. The Amiga picture's own dark frame and its corner marks are left out."""
    src = art[88:198].copy()
    paper = src[32, 137].copy()
    level = src.sum(2)
    marks = np.zeros(level.shape, bool)
    for x0, x1, top in ((0, 7, False), (216, 221, True), (216, 221, False), (223, 228, False), (312, 317, True)):
        marks[(slice(0, 4) if top else slice(105, 109)), x0:x1] = True
    src[marks & (level > 330) & (level < 560)] = paper
    art[88:] = paper
    art[89:199, 3:139] = src[:, 1:137]
    art[89:199, 141:220] = src[:, 141:220]
    art[89:199, 222:319] = src[:, 220:317]


def side_mask(amiga):
    """The car without its background: the outline, and near it only what is not backdrop."""
    outline = poly(BODY)
    r, g, b = (amiga[..., i] for i in range(3))
    back = ((b - r > 26) & (b > 1.5 * g) | (amiga.sum(2) < 26) & (YY < 50)) & (YY < 64)
    m = outline.copy()
    for _ in range(4):                                             # peel the backdrop off from outside
        near = np.zeros_like(m)
        near[1:] |= ~m[:-1]
        near[:-1] |= ~m[1:]
        near[:, 1:] |= ~m[:, :-1]
        near[:, :-1] |= ~m[:, 1:]
        m &= ~(near & back)
    m[31:34, 72:90] = m[30, 77:90] = m[29, 82:90] = True           # the black below the windscreen is the car's
    return m


# The picture's car is too short for its height, and its wheels are round in pixels. The game's pixels are 1.2 times as
# high as wide, and the original cars are drawn for that: rims of 16 inches are 28 x 24 pixels. So in the showroom the
# picture is drawn out, to the scale of the Testarossa: 4.93 m are 300 columns, 57 % of them between the axles, and
# the rims (17 inches in front, 18 behind) 31 and 32: (column in the picture, column on the screen). The side window only
# moves, so everything else here is in the picture's columns, and showroom_car() comes last.
LONG = [(0, 0), (22, 12), (52.5, 54.4), (92.5, 101.6), (120, 134), (161, 175), (196.5, 224), (238.5, 274), (274, 312), (320, 320)]
LOGO = (8, 1)                                                     # the name's distance from the corner


def long(a):
    """The columns of a mask or an RGB picture drawn out; dithered pixels keep their pattern."""
    at = np.interp(np.arange(320) + .5, [k[1] for k in LONG], [k[0] for k in LONG])
    src = np.floor(at).astype(int).clip(0, 319)
    if a.ndim == 2:
        return a[:, src]
    v = a.astype(int)

    def off(n):
        return np.abs(v - np.roll(v, n, 1)).sum(-1)
    dither = (off(1) > 18) & (off(-1) > 18) & ((off(2) < 14) | (off(-2) < 14))
    other = (src + np.where(at - src > .5, 1, -1)).clip(0, 319)
    use = dither[:, src] & dither[:, other] & ((src - np.arange(320)) % 2 != 0)
    return np.where(use[..., None], v[:, other], v[:, src])


def showroom_car(rgb):
    """The car as the showroom has it: drawn out, with the window behind the pillar swept back to a point."""
    a = long(rgb)
    glass, body = showroom_car.glass, a[:, 223].copy()             # shaded like the door's window
    for x in range(178, 227):
        top = int(np.interp(x, [178, 198, 206, 214, 222, 226], [21, 21, 22, 23, 24, 25]))
        end = int(round(np.interp(x, [178, 190, 200, 210, 218, 226], [29, 29, 28, 27, 26, 25])))
        for y in range(top, 33):                                   # the old window's rest
            if a[y, x].sum() < 450:
                a[y, x] = body[max(y, 24)]
        a[top - 1, x] = a[end, x] = glass[-1]                      # the frame
        for y in range(top, end):
            a[y, x] = glass[(y - top) * 8 // max(end - top, 1)]
    return a


def moved(a):
    """The name moved away from the corner."""
    return np.roll(a, LOGO[::-1], (0, 1))


def backdrop(level):
    """A picture's rows of blue without the car, from the free columns at the right."""
    rows = level[:64, 284:314].mean(1)
    rows = np.convolve(np.pad(rows, 2, mode="edge"), np.ones(5) / 5, "valid")
    out = np.zeros((200, 320))
    out[:64] = np.maximum.accumulate(rows)[:, None]
    return out


def spin(a, centre, deg):
    """The wheel's inside turned counter-clockwise."""
    t = math.radians(deg)
    x, y = XX + .5 - centre[0] - .5, YY + .5 - centre[1] - .5
    inside = np.hypot(x, y) < 12.6
    sx = np.rint(x * math.cos(t) - y * math.sin(t) + centre[0]).astype(int).clip(0, 319)
    sy = np.rint(x * math.sin(t) + y * math.cos(t) + centre[1]).astype(int).clip(0, 199)
    return np.where(inside[..., None], a[sy, sx], a)


def window(a, step, colours, hand=None):
    """The side window rolled down by `step` pixels, the driver behind it."""
    a = a.copy()
    inside = np.zeros((200, 320), bool)
    for y, (x0, x1) in GLASS.items():
        inside[y, x0:x1 + 1] = True
    room = np.zeros_like(a)
    room[:] = colours["back"]
    room[23:33, 145:152] = colours["seat"]
    room[22, 146:151] = colours["seat"]
    for y in range(25, 33) if hand is None else ():                # the steering wheel
        room[y, 124 + (y - 25) // 3] = colours["rim"]
    for j, row in enumerate(DRIVER):
        for i, c in enumerate(row):
            if c != ".":
                room[21 + j, DRIVER_X + i] = colours[c]
    if hand is not None:
        for j, row in enumerate(HAND):
            for i, c in enumerate(row):
                if c != ".":
                    room[24 + hand + j, 124 + i] = colours[c]
    else:
        room[31, 127:135] = colours["T"]
        room[29:31, 125:128] = colours["S"]
    top = 21 + step
    show = inside & (YY < top)
    a[show] = room[show]
    line = inside & (YY == top)
    a[line] = colours["edge"]
    down = inside & (YY > top) & (YY - step >= 21)                 # the glass goes down
    src = np.where(YY - step >= 21, YY - step, YY)
    a[down] = a[src, XX][down] if step == 0 else window.glass[src, XX][down]
    return a


# ---------------------------------------------------------------------------------------------- the car from behind

REARLINE = [(56, 10), (62, 4), (70, 1), (110, 0), (150, 1), (166, 4), (172, 12), (186, 22), (204, 24), (213, 31), (218, 42), (220, 56), (220, 60),
            (216, 62), (216, 95), (215, 103), (214, 118), (208, 121), (180, 121), (176, 112), (172, 107), (48, 107), (45, 118), (38, 121),
            (12, 121), (8, 114), (7, 90), (6, 62), (4, 59), (4, 55), (6, 45), (8, 33), (8, 26), (14, 24), (30, 22), (42, 21)]
PLATE = (85, 73, 56, 13)


def plate_picture(w, h):
    """The badge (source/plate.png) on a white number plate."""
    im = Image.open(SRC / "plate.png").convert("RGBA")
    white = Image.new("RGBA", im.size, (255, 255, 255, 255))
    white.alpha_composite(im)
    g = white.convert("L").crop((18, 190, 430, 256)).resize((w - 4, h - 4), Image.Resampling.BOX)
    out = np.full((h, w), 255.)
    out[2:-2, 2:-2] = np.asarray(g)
    out[0] = out[-1] = out[:, 0] = out[:, -1] = 85
    return np.repeat(out[..., None], 3, axis=2)


def rear(name, pc):
    a = load(name).astype(float)
    m = poly(REARLINE, (224, 128))
    x, y, w, h = PLATE
    p = plate_picture(w, h)
    a[y:y + h, x:x + w] = p
    a[~m] = 0
    return a.astype(int), m


# ---------------------------------------------------------------------------------------------- the PC's files

def mirror_frame():
    """The mirror's frame round the glass at (240,27)..(319,43), 88 x 25 at (232,21)."""
    dark = ega(load("cockpit_pc.png"))[21:46, 232:320] == 0
    fr = dark & poly([(9, 0), (87, 0), (87, 24), (3, 24), (0, 18), (2, 8)], (88, 25))
    fr[4:24, :8] |= poly([(9, 3), (5, 5), (1, 17), (3, 22), (9, 23)], (88, 25))[4:24, :8]
    fr[6:22, 12:78] = False                                         # the traffic in the glass
    return fr


def make_pc(view):
    raw = load("cockpit_pc.png")
    a = clean_dash(raw, True)
    bare, turned, inside = cockpit(a, True)
    ix, bx = ega(a), ega(bare)
    pose = {}
    for s, deg in ((0, -12), (1, 0), (2, 12)):
        rgb, cov = turned(deg)
        pose[s] = ega(rgb), cov | ~inside
    x, y, w, h = INST
    items = [("dash", sprite(ix[111:200], 0, 111))]
    dot = np.zeros((4, 8), int)
    dot[:, 3:7] = RED
    dot[0, 3] = dot[0, 6] = dot[3, 3] = dot[3, 6] = 0
    items += [("dot", sprite(dot, 0, 0, (5, 2))), ("dota", mask(dot == 0, 0, 0, (5, 2)))]
    items += [("gbo0", sprite(patch(ix, 248, 139, 64, 56), 248, 139)), ("gbox", sprite(gate([BLACK, GREY, LIGHT, WHITE, WHITE]), 248, 139))]
    k, km = np.zeros((21, 32), int), np.ones((21, 32), bool)
    for j, row in enumerate(KNOB):
        for i, c in enumerate(row):
            if (j in (0, 11) and c == ".") or (c == "." and (i < 2 or i > 10) and j in (1, 2, 3, 8, 9, 10)):
                continue
            km[4 + j, 7 + i] = False
            k[4 + j, 7 + i] = {"#": BLACK, "o": GREY, "x": LIGHT, "W": WHITE, ".": BLACK}[c]
    items += [("gnob", sprite(k, 0, 0, (13, 10))), ("gnab", mask(km, 0, 0, (13, 10)))]
    for s in range(3):
        pix, cov = pose[s]
        c = patch(cov, x, y, w, h)
        items += [(f"inl{s + 1}", sprite(np.where(c, patch(pix, x, y, w, h), 0), 0, 0)), (f"ina{s + 1}", mask(~c, 0, 0))]
    items += [("inst", sprite(patch(bx, x, y, w, h), x, y))]
    # the straight dash as the instruments are drawn again
    assert (np.where(patch(pose[1][1], x, y, w, h), patch(pose[1][0], x, y, w, h), patch(bx, x, y, w, h)) == patch(ix, x, y, w, h)).all()
    whl = {s: sprite((pose[s][0] ^ pose[1][0])[160:200, 16:216], 16, 160) for s in (0, 2)}
    items += [("whl1", whl[0]), ("whl3", whl[2])]
    # above the windscreen: the picture's own display is the game's (time and miles)
    top = ega(raw)
    top[:8, 244:320] = top[:8, 150:226]
    top[:, 0] = top[:, 1]
    top[18] = top[17]
    items += [("roof", sprite(top[:19], 0, 0))]
    fr = mirror_frame()
    items += [("mirr", road_mask(~fr, 232, 21))]
    # the radar detector's display: the picture's three bars at rest, red ones for a trap ahead
    disp = top[8:16, 32:80].copy()
    off = np.where(disp == LIGHT, GREY, disp)
    items += [("rad0", sprite(disp, 32, 8)), ("radb", sprite(off, 32, 8))]
    for n in range(1, 6):
        d = off.copy()
        for i in range(2 * n - 1):
            d[1:4, 1 + 5 * i:4 + 5 * i] = RED if n > 2 else 7
        items += [(f"rad{n}", sprite(d, 32, 8))]
    PC.mkdir(exist_ok=True)
    (PC / "XJ220.PES").write_bytes(archive(items))
    (PC / "XJ220.BIN").write_bytes(car_record(False))

    # ---- the showroom
    art = load("showroom_pc.png")
    car = side_mask(load("showroom_amiga.png"))
    art[:88, 0] = art[:88, 1]
    art[:88, 316:] = art[:88, 312:316][:, ::-1]
    art[81:87] = 0
    art[87, :] = 255
    art[88:, 319] = art[88:, 318] = 255
    art[197:, 312:] = 255
    sheet_margins(art)
    was = ega(art)
    name = (YY < 22) & (XX < 52) & (was != 0)
    art[car & np.isin(was, (1, 14))] = 0                            # backdrop at the outline
    sx = ega(art)
    rgb = np.where(car[..., None], art, 0)
    lcar = long(car)
    showroom_car.glass = long(rgb)[22:31, 166].copy()
    only = ega(showroom_car(rgb))
    noise = np.random.default_rng(220).random((200, 320))
    full = np.where(YY >= 64, ega(long(EGA[was])), np.where(noise < backdrop((was == 14) * 1.), 14, np.where(noise < backdrop((was != 0) * 1.), 1, 0)))
    full = np.where(moved(name), moved(was), np.where(lcar, only, full))[:80]
    window.glass = rgb.copy()
    col = {"back": EGA[0], "seat": EGA[9], "rim": EGA[9], "H": EGA[10], "S": EGA[13], "s": EGA[10], "G": EGA[0], "T": EGA[15], "t": EGA[6],
           "edge": EGA[6]}
    sb = [("car", sprite(only[:80], 0, 0)), ("name", sprite(full, 0, 0)), ("stat", sprite(sx[88:200], 0, 88))]
    for i in range(3):
        f, r = ega(showroom_car(spin(rgb, FRONT, 24 * i))), ega(showroom_car(spin(rgb, REAR, 24 * i)))
        sb += [(f"frm{'ABC'[i]}", sprite(f[44:76, 56:104], 56, 44)), (f"rrm{'ABC'[i]}", sprite(r[44:76, 224:272], 224, 44))]
    names = []
    for i, (step, hand) in enumerate(WINDOW):
        w_ = ega(showroom_car(window(rgb, step, col, hand))) if step else only
        names.append(f"wnd{chr(65 + i)}")
        sb += [(names[-1], sprite(w_[18:36, 128:176], 128, 18))]
    # the petrol station: the showroom's car as mask and picture, since the station's picture is the game's
    gm = lcar | long(poly(SHADOW))
    g = np.where(lcar, only, 0)[13:77]
    sb += [("gcar", sprite(g, 0, 101)), ("gmsk", mask(~gm[13:77], 0, 101))]
    (PC / "XJ220SB.PES").write_bytes(archive(sb))
    # the car stands until the greeting is over, as on the Amiga
    (PC / "XJ220.SS").write_bytes(f"{len(names)} {len(names)}\r\nfrmAfrmBfrmC\r\nrrmArrmBrrmC\r\n{''.join(names)}\r\n".encode())

    # ---- the high scores
    r, _ = rear("rear_pc.png", True)
    big = ega(r)
    lamp = r[..., 0] - r[..., 1] > 45
    big[lamp] = np.where(r[..., 0] > 195, RED, 4)[lamp]
    (PC / "XJ220LL.PES").write_bytes(archive([("xj22", sprite(big[:122], 48, 14))]))
    s, _ = rear("rear_amiga.png", False)
    s = np.concatenate([s[:124], np.zeros((0, 224, 3), int)])
    im = Image.fromarray(s.astype(np.uint8)).resize((56, 31), Image.Resampling.BOX)
    v = np.asarray(im).astype(float)
    small = ega((v * 1.25).clip(0, 255).astype(int))
    grey = np.abs(v.max(2) - v.min(2)) < 60
    small[grey] = np.array([0, 9, 6, 15])[np.digitize(v.mean(2) * 1.25, [38, 115, 205])][grey]
    out = np.zeros((31, 64), int)
    out[:, 4:60] = small
    (PC / "XJ220SL.PES").write_bytes(archive([("xj22", sprite(out, 0, 0, (32, 15)))]))

    if view:
        sheet = np.zeros((600, 640), int)
        sheet[:200, :320] = np.where(YY >= 111, pose[0][0], np.where(YY < 18, top, 12))
        sheet[:200, 320:] = np.where(YY >= 111, pose[2][0], np.where(YY < 18, top, 12))
        sheet[200:400, :320] = np.where(YY >= 111, bx, 12)
        sheet[21 + 200:46 + 200, 232:320][fr] = 0
        sheet[339:395, 248:312] = gate([BLACK, GREY, LIGHT, WHITE, WHITE])
        sheet[200:280, 320:] = ega(window(rgb, 12, col, 0))[:80]
        sheet[300:320, 320:368] = ega(window(rgb, 5, col))[18:38, 120:168]
        sheet[320:384, 320:] = np.where(gm[13:77], g, 3)
        sheet[400:522, 0:224] = big[:122]
        sheet[400:431, 240:304] = out
        Image.fromarray(EGA[sheet].astype(np.uint8)).resize((1280, 1200), 0).save(view / "pc.png")


# ---------------------------------------------------------------------------------------------- the Amiga's files

def make_amiga(view):
    AM.mkdir(exist_ok=True)
    raw = load("cockpit_amiga.png")
    a = clean_dash(raw, False)
    bare, turned, inside = cockpit(a, False)
    needle = 0xF73
    fixed = {0: 0x000, 1: 0x111, 17: needle, 21: needle, 31: 0xF22}
    rest = quantise(a[117:], 27, fixed.values())
    pal = [fixed[i] if i in fixed else None for i in range(32)]
    dark, bright = rest[:27 - 13], rest[27 - 13:]                   # 16 and up hold the lighter ones, for the knob
    slots = [i for i in range(2, 16)] + [i for i in range(16, 31) if i not in fixed]
    for i, c in zip(slots, dark + bright):
        pal[i] = c
    use = [i for i in range(32) if i not in (17, 21)]
    ix = nearest(a, pal, use)
    bx = nearest(bare, pal, use)
    poses = {p: turned(deg) for p, deg in ((0, -16), (1, -8), (2, 0), (3, 8), (4, 16))}
    px = {p: nearest(rgb, pal, use) for p, (rgb, _) in poses.items()}
    dash_pal = pal
    (AM / "XJ220Dash").write_bytes(ilbm(np.where(YY >= 117, ix, 0), pal))
    items = [("whl" + str(n), shape((px[p] ^ px[2])[160:200, 16:224], 16, 160)) for n, p in enumerate((0, 1, 3, 4))]
    for n, p in zip("01C23", range(5)):
        shown = (~(poses[p][1] | ~inside)).astype(int)
        items += [(f"spm{n}", shape(shown[143:189, 40:88], 40, 143, 5)), (f"tcm{n}", shape(shown[143:189, 88:136], 88, 143, 5))]

    def pick(*c):
        return [int(nearest(np.array([[v]]), pal, use)[0, 0]) for v in c]
    plate = pick((0, 0, 0), (40, 40, 46), (92, 92, 98), (150, 150, 156), (225, 225, 232))
    g = ix[139:195, 240:320].copy()
    g[:, 8:72] = gate(plate, 6, 5)                            # the knob's corner is at the gate's point here
    open_box = g
    items += [("gbox", shape(g ^ ix[139:195, 240:320], 240, 139))]
    kn = np.zeros((24, 32), int)
    lights = [i for i in range(18, 31) if i != 21]

    def shade(v):
        return min(lights, key=lambda i: abs(int(rgb12([pal[i]])[0].sum()) - 3 * v)) - 16
    for j, row in enumerate(KNOB):
        for i, c in enumerate(row):
            if c == "." and (i < 2 or i > 10):
                continue
            kn[j, i] = {"#": shade(30), "o": shade(80), "x": shade(150), "W": shade(240), ".": shade(40)}[c]
    items += [("gnob", shape(kn, 0, 0, 5))]
    # the window's parts in the road palette, colour 0 transparent
    greys = list(range(17, 29))
    top = raw.copy()
    top[:8, 244:320] = top[:8, 150:226]
    top[:, 0] = top[:, 1]
    w = nearest(top, ROAD, greys + [9])
    w[(w == 9) & ~((YY < 17) & (XX > 30) & (XX < 82))] = 20
    w[18] = w[17]
    clean = nearest(clean_dash(raw, False), ROAD, greys)
    items += [("hood", shape(clean[110:117], 0, 110)), ("roof", shape(w[:19], 0, 0))]
    fr = np.zeros((25, 96), int)
    pcm = mirror_frame()
    fr[:, 8:] = np.where(pcm, w[21:46, 232:320], 0)
    fr[:, 8:][pcm & (fr[:, 8:] > 21)] = 19
    items += [("mirr", shape(fr, 224, 21))]
    disp = w[8:16, 32:80]
    rest_ = np.where(disp == 9, 18, disp)
    items += [("rad0", shape(disp ^ disp, 32, 8))]
    for n in range(1, 6):
        d = rest_.copy()
        for i in range(2 * n - 1):
            d[1:4, 1 + 5 * i:4 + 5 * i] = 16 if n > 2 else 5
        items += [(f"rad{n}", shape(d ^ disp, 32, 8))]
    (AM / "XJ220Dash.Shp").write_bytes(archive(items, True))
    (AM / "XJ220.B").write_bytes(car_record(True))

    # ---- the showroom: colours 29..31 are the backdrop, which is faded out before the car drives off
    art = load("showroom_amiga.png")
    car = side_mask(art)
    art[:88, 0] = art[:88, 1]
    sheet_margins(art)
    name = (YY < 22) & (XX < 52) & ((art.sum(2) > 330) | (art[..., 1] > 70))
    people = [0xEB9, 0xC86, 0x742, 0xEEE, 0xAAB]
    back = [0x222, 0x118, 0x22C]
    cols = quantise(np.concatenate([art[car], art[name]]), 28 - 5, [0] + people)
    pal = [0] + cols + people + back
    sx = nearest(art, pal, range(29))
    level = backdrop(art[..., 2]) / 17.0
    t = (BAYER[YY & 3, XX & 3] + .5) / 16
    blue = np.where(level > 8, np.where((level - 8) / 4 > t, 31, 30), np.where(level / 8 > t, 30, 0))
    floor = np.where(long(art).sum(2) / 3 / 34 > t * .8 + .1, 29, 0)
    rgb = np.where(car[..., None], art, 0)
    lcar = long(car)
    showroom_car.glass = long(rgb)[22:31, 166].copy()
    pic = np.where(lcar, nearest(showroom_car(rgb), pal, range(29)), np.where(YY >= 64, floor, blue))
    pic = np.where(moved(name), moved(sx), pic)
    pic[81:] = 0
    (AM / "XJ220.ST").write_bytes(ilbm(pic, pal))
    window.glass = rgb.copy()
    p12 = {"back": 0x111, "seat": 0x334, "rim": 0x555, "H": 0x742, "S": 0xEB9, "s": 0xC86, "G": 0x000, "T": 0xEEE, "t": 0xAAB, "edge": 0xAAB}
    col = {k: rgb12([v])[0] for k, v in p12.items()}

    def cut(b, x, y, w, h):
        i = nearest(showroom_car(b)[y:y + h, x:x + w], pal, range(29))
        return shape(np.where(lcar[y:y + h, x:x + w], i, pic[y:y + h, x:x + w]), x, y)
    items = []
    for i in range(3):
        items += [(f"frm{i}", cut(spin(rgb, FRONT, 24 * i), 48, 46, 64, 28)), (f"rrm{i}", cut(spin(rgb, REAR, 24 * i), 224, 46, 48, 28))]
    items += [("logo", shape(np.zeros((22, 64), int), 0, 0))]
    order = ["frm0", "frm1", "frm2", "rrm0", "rrm1", "rrm2"] + ["logo"] * 5
    for i, (step, hand) in enumerate(WINDOW[1:]):
        items += [(f"wn{i:02d}", cut(window(rgb, step, col, hand), 128, 18, 48, 18))]
        order.append(f"wn{i:02d}")
    (AM / "XJ220.ST.Shp").write_bytes(archive(items, True))
    (AM / "XJ220.SS").write_bytes(f"{len(order)}\n{len(order) - 2}\n{chr(10).join(order)}\n\n".encode())
    # the data sheet: 640 x 200 in four colours
    sheet = [0x222, 0xDDC, 0x998, 0x44A]
    s = nearest(art, sheet)
    text = (s == 3) & (art[..., 2] - art[..., 0] < 40)
    s[text] = np.where(art.sum(2) < 300, 0, 2)[text]
    s[:88] = 0
    (AM / "XJ220.SB").write_bytes(ilbm(np.repeat(s, 2, axis=1), sheet, 2))

    # ---- the petrol station: only the car; the station comes from the disk (amiga/xj220.c)
    side = showroom_car(rgb)                                       # the showroom's
    gcols = quantise(side[lcar], 12, [0x000])
    gpal = [0, 0x000] + gcols
    g = np.zeros((200, 320), int)
    body = np.where(lcar, nearest(side, gpal, range(1, 14)), np.where(long(poly(SHADOW)), 1, 0))
    g[112:176] = body[13:77]
    (AM / "XJ220GasCar").write_bytes(ilbm(g, gpal + [0] * (32 - len(gpal))))

    # ---- the high scores
    r, m = rear("rear_amiga.png", False)
    pal2 = [0, 0xCCC] + quantise(r[m], 30, [0, 0xCCC])
    big = np.zeros((200, 320), int)
    big[12:134, 48:272] = np.where(m, nearest(r, pal2), 0)[:122]
    (AM / "XJ220Logo").write_bytes(ilbm(big, pal2))
    v = np.asarray(Image.fromarray(r.astype(np.uint8)).crop((0, 0, 224, 124)).resize((56, 31), Image.Resampling.BOX)).astype(int)
    pal3 = [0, 0xCCC] + quantise(v, 30, [0, 0xCCC])
    small = np.zeros((31, 64), int)
    small[:, 4:60] = nearest(v, pal3)
    (AM / "XJ220Logo.Shp").write_bytes(archive([("logo", shape(small, 0, 0))], True))
    (AM / "XJ220Logo.Pal").write_text("".join(f"{c:03X}\n" for c in pal3), newline="\n")

    if view:
        sheet_ = np.zeros((600, 640, 3), int)
        dpal = rgb12(dash_pal)
        for k, p in enumerate((0, 4)):
            q = dpal[px[p]]
            q[:117] = (85, 160, 255)
            q[110:117] = rgb12(ROAD)[clean[110:117]]
            q[:18] = rgb12(ROAD)[w[:18]]
            sheet_[:200, 320 * k:320 * k + 320] = q
        q = sheet_[:200, 320:]
        q[21:46, 224:320][fr > 0] = rgb12(ROAD)[fr[fr > 0]]
        q[139:195, 240:320] = dpal[open_box]
        sheet_[200:400, :320] = np.where((YY < 88)[..., None], rgb12(pal)[pic], rgb12(sheet)[s])
        w1 = nearest(window(rgb, 12, col, 0), pal, range(29))
        sheet_[200:290, 320:] = rgb12(pal)[np.where(car, w1, 0)][:90]
        sheet_[290:400, 320:] = np.where((g > 0)[..., None], rgb12(gpal)[g], (90, 120, 90))[90:200]
        sheet_[400:600, :320] = rgb12(pal2)[big]
        sheet_[400:431, 340:404] = rgb12(pal3)[small]
        Image.fromarray(sheet_.astype(np.uint8)).resize((1280, 1200), 0).save(view / "amiga.png")


if __name__ == "__main__":
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else None
    make_pc(out)
    make_amiga(out)
    for f in sorted([*PC.iterdir(), *AM.iterdir()]):
        print(f"{f.stat().st_size:7d}  {f.relative_to(ROOT).as_posix()}")
