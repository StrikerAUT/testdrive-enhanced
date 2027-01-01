#!/usr/bin/env python3
"""Draws the cockpit of the Opel GT: assets/opelgt/source/cockpit_amiga.png and cockpit_pc.png, 320 x 200.

    python tools/opel_gt_cockpit.py [PREVIEW.png]         (needs Pillow and numpy)

The layout follows a picture by StrikerAUT; the sizes and places are reckoned from the real car. Measured on photographs of
the dash: the rev counter is on the LEFT (5 to 70, x 100 rpm, yellow before 60, red from there), the speedometer on the
right (10 to 150 mph, 30 due left, 130 due right, so 1.8 degrees a mph), then ammeter over oil pressure, temperature over
fuel, and the clock. The steering wheel has 350 mm and three plain steel spokes.

The view: a driver's eye straight behind the wheel, 560 mm from it and 730 mm from the instruments. 350 mm of wheel are
175 columns, so a column is 2 mm at the wheel and 2.6 mm at the dash. A pixel is 1.2 times as high as wide.
"""
import functools
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

OUT = Path(__file__).resolve().parent.parent / "assets" / "opelgt" / "source"
S = 8                                                              # drawn 8 times as large
W, H, ASPECT = 320, 200, 1.2

F = 175 * 560 / 350                                                # columns x mm of distance a mm
AT_WHEEL, AT_DASH = F / 560, F / 730                               # columns a mm
WHEEL, RIM = (122.0, 183.5), 350 / 2 * AT_WHEEL                    # the top of the rim is in row 111
RIM_IN = RIM - 27 * AT_WHEEL
HUB, BADGE = 102 / 2 * AT_WHEEL, 42 / 2 * AT_WHEEL
DIAL, SMALL = 118 / 2 * AT_DASH, 58 / 2 * AT_DASH
TACH, SPEEDO = (122 - 33.5, 148.5), (122 + 33.5, 148.5)            # 175 mm apart
GAUGES = [(213.0, 142.5), (244.5, 142.5), (276.0, 142.5)]
SPOKE_UP = 10                                                      # degrees above the horizontal

CREAM, RED, NEEDLE = (226, 206, 178), (214, 40, 34), (255, 92, 40)
yy, xx = np.mgrid[0:H * S, 0:W * S]
X, Y = (xx + .5) / S, (yy + .5) / S

FONT = {"0": ("###", "#.#", "#.#", "#.#", "###"), "1": ("#", "#", "#", "#", "#"), "2": ("###", "..#", "###", "#..", "###"),
        "3": ("###", "..#", ".##", "..#", "###"), "4": ("#.#", "#.#", "###", "..#", "..#"), "5": ("###", "#..", "###", "..#", "###"),
        "6": ("###", "#..", "###", "#.#", "###"), "7": ("###", "..#", "..#", ".#.", ".#."), "8": ("###", "#.#", "###", "#.#", "###"),
        "9": ("###", "#.#", "###", "..#", "###"), "M": ("#...#", "##.##", "#.#.#", "#...#", "#...#"), "P": ("###", "#.#", "###", "#..", "#.."),
        "H": ("#.#", "#.#", "###", "#.#", "#.#"), "R": ("##.", "#.#", "##.", "#.#", "#.#"), "O": ("###", "#.#", "#.#", "#.#", "###"),
        "E": ("###", "#..", "##.", "#..", "###"), "L": ("#..", "#..", "#..", "#..", "###"), "G": ("####", "#...", "#.##", "#..#", "####"),
        "T": ("###", ".#.", ".#.", ".#.", ".#."), " ": ("..",) * 5}


def angle(tach, v):
    """Degrees clockwise from straight down: of 100 rpm, or of mph."""
    return 38.2 + 3.754 * v if tach else 36 + 1.8 * v


def at(c, r, deg):
    a = math.radians(deg)
    return c[0] - r * math.sin(a), c[1] + r * math.cos(a) / ASPECT


def smooth(shape):
    """A rounded outline through the points (Chaikin)."""
    p = [tuple(q) for q in shape]
    for _ in range(3):
        p = [q for a, b in zip(p, p[1:] + p[:1])
             for q in ((a[0] * .75 + b[0] * .25, a[1] * .75 + b[1] * .25), (a[0] * .25 + b[0] * .75, a[1] * .25 + b[1] * .75))]
    return p


class Canvas:
    def __init__(self):
        self.a = np.zeros((H * S, W * S, 3), float)

    def mask(self, points):
        im = Image.new("1", (W * S, H * S))
        ImageDraw.Draw(im).polygon([(x * S, y * S) for x, y in points], fill=1)
        return np.array(im)

    def put(self, mask, colour):
        c = np.asarray(colour, float)
        self.a[mask] = c[mask] if c.ndim == 3 else c

    def grey(self, mask, level):
        """A level (number or field) in the grey of black plastic and steel."""
        v = np.broadcast_to(np.asarray(level, float), mask.shape)[mask]
        self.a[mask] = np.stack([v, v, v], -1)

    def shape(self, points, colour):
        self.put(self.mask(points), colour)

    def line(self, a, b, width, colour):
        m = width / 2 + 1                                              # only the part of the picture round it
        box = (slice(max(int((min(a[1], b[1]) - m) * S), 0), max(int((max(a[1], b[1]) + m) * S), 0)),
               slice(max(int((min(a[0], b[0]) - m) * S), 0), max(int((max(a[0], b[0]) + m) * S), 0)))
        x, y = X[box] - a[0], (Y[box] - a[1]) * ASPECT
        dx, dy = b[0] - a[0], (b[1] - a[1]) * ASPECT
        t = np.clip((x * dx + y * dy) / (dx * dx + dy * dy + 1e-9), 0, 1)
        self.a[box][np.hypot(x - t * dx, y - t * dy) < width / 2] = colour

    def small(self):
        return self.a.reshape(H, S, W, S, 3).mean((1, 3))


def rho(c):
    return np.hypot(X - c[0], (Y - c[1]) * ASPECT)


def dial(k, c, r):
    """The well in the panel, the chrome ring, the black face."""
    d = rho(c)
    k.grey(d < r + 3.2, 8)
    well = (d < r + 3.2) & (d > r + .2) & (Y > c[1])
    k.grey(well, 22 + 26 * np.clip((Y - c[1]) * ASPECT / r, 0, 1))
    k.grey((d < r) & (d > r - 1.1), 70 + 95 * np.clip(.5 - (Y - c[1]) * ASPECT / r * .6 - (X - c[0]) / r * .2, 0, 1))
    k.grey(d <= r - 1.1, 10)


def text(a, s, cx, cy, colour):
    """Small letters set pixel by pixel, centred."""
    w = sum(len(FONT[c][0]) + 1 for c in s) - 1
    x, y = int(round(cx - w / 2)), int(round(cy - 2.5))
    for c in s:
        for j, row in enumerate(FONT[c]):
            for i, p in enumerate(row):
                if p == "#":
                    a[y + j, x + i] = colour
        x += len(FONT[c][0]) + 1


@functools.lru_cache
def dash():
    """Everything behind the steering wheel, without the needles."""
    k = Canvas()
    k.grey(np.ones(X.shape, bool), 7)
    # the padded top: light falls on it from the windscreen
    top = 110.5 + 3.5 * ((X - 165) / 165) ** 2
    pad = np.clip((Y - top) / 11, 0, 1)
    k.grey(Y >= 109, 74 - 46 * pad)
    k.grey((Y > top + 1.2) & (Y < top + 2.6), 104)
    # left of the instruments: the shoulder with the air vent
    k.grey(k.mask(smooth([(-9, 124), (26, 122), (44, 127), (46, 178), (30, 186), (-9, 190)])), 30 + 26 * np.clip((140 - Y) / 18, 0, 1))
    k.grey(k.mask(smooth([(16, 148), (32, 146), (33, 174), (20, 176)])), 12)
    for i in range(4):
        k.line((20, 152.5 + 6 * i), (30, 151.5 + 6 * i), 1.5, (74, 74, 80))
        k.line((20, 154.5 + 6 * i), (30, 153.5 + 6 * i), 1.5, (34, 34, 38))
    k.grey(k.mask([(0, 178), (20, 183), (34, 200), (0, 200)]), 24)                 # the door
    k.line((0, 181), (20, 186), 1.2, (96, 96, 102))
    # right of it: the shelf in front of the passenger, and the slanting edge of the middle panel
    k.grey(k.mask([(296, 119), (320, 121), (320, 178), (284, 178)]), 34 + 16 * np.clip((135 - Y) / 14, 0, 1))
    k.grey(k.mask(smooth([(301, 126), (326, 127), (326, 137), (301, 136)])), 10)
    k.grey(k.mask([(284, 178), (320, 178), (320, 200), (277, 200)]), 9)
    # the rim of the panel: thick, rounded, in one piece round the instruments and down to the console
    rim = smooth([(48, 124), (60, 117.5), (170, 116), (288, 117), (302, 121), (303, 134), (294, 166), (286, 206), (192, 206), (192, 187), (60, 187), (47, 181)])
    k.grey(k.mask(rim), 48 - 22 * np.clip((Y - 118) / 40, 0, 1) + 62 * np.clip((120.5 - Y) / 3, 0, 1) + 16 * np.clip((X - 284) / 12, 0, 1))
    panel = smooth([(55, 127), (66, 121.5), (170, 120.5), (284, 121), (295, 125), (295, 136), (287, 168), (279, 206), (198, 206), (198, 181), (66, 181), (55, 175)])
    k.grey(k.mask(panel), 17 + 9 * np.clip((Y - 121) / 50, 0, 1))
    for c in (TACH, SPEEDO):
        dial(k, c, DIAL)
    for c in GAUGES:
        dial(k, c, SMALL)
    # the warning lamps between the dials
    k.shape([(109.5, 124), (134.5, 124), (131, 133.5), (113, 133.5)], (8, 8, 10))
    for x, y in ((115.5, 126.6), (122, 126.6), (128.5, 126.6), (118.7, 130.8), (125.3, 130.8)):
        k.grey(rho((x, y)) < 1.9, 42)
    k.put(rho((122, 139.5)) < 2.6, (20, 20, 24))
    k.put(rho((122, 139.5)) < 1.8, (40, 70, 210))
    # scales
    for t in range(2, 141):                                                            # every 50 rpm
        v = t / 2
        if t % 5 and not (v >= 58 and t % 2 == 0):
            continue
        col = RED if v >= 60 else (222, 170, 40) if v >= 58 else CREAM
        k.line(at(TACH, DIAL - 2.1, angle(True, v)), at(TACH, DIAL - (5 if t % 10 == 0 else 3.6), angle(True, v)), 1.5 if v >= 58 else .9, col)
    for v in range(5, 156, 5):
        k.line(at(SPEEDO, DIAL - 2.1, angle(False, v)), at(SPEEDO, DIAL - (4.8 if v % 10 == 0 else 3.4), angle(False, v)), .9, CREAM)
    x, y = SPEEDO
    k.shape([(x - 7.5, y - 6.4), (x + 7.5, y - 6.4), (x + 7.5, y - 2.4), (x - 7.5, y - 2.4)], (34, 32, 34))
    for i in range(6):
        k.shape([(x - 6.9 + 2.4 * i, y - 5.8), (x - 5.4 + 2.4 * i, y - 5.8), (x - 5.4 + 2.4 * i, y - 3), (x - 6.9 + 2.4 * i, y - 3)], RED if i == 5 else (136, 132, 128))
    # the small instruments: two in one, with their needles at rest (the car is warm and the tank is full)
    for n, (x, y) in enumerate(GAUGES[:2]):
        k.line((x - 9, y), (x + 9, y), .8, (44, 42, 46))
        for i in range(5):
            k.line((x - 5.6 + 2.8 * i, y - 1.6), (x - 7 + 3.5 * i, y - 4.2), .9, RED if n and i == 4 else CREAM)
            k.line((x - 5.6 + 2.8 * i, y + 1.6), (x - 7 + 3.5 * i, y + 4.2), .9, RED if n and i == 0 else CREAM)
        k.line((x, y - .9), (x + (0.6 if not n else -1), y - 6.8), 1.2, NEEDLE)
        k.line((x, y + .9), (x + (2.4 if not n else 5), y + 6.2), 1.2, NEEDLE)
    c = GAUGES[2]
    for i in range(12):
        k.line(at(c, SMALL - 1.9, 30 * i), at(c, SMALL - (4.6 if i % 3 == 0 else 3.4), 30 * i), 1 if i % 3 == 0 else .8, CREAM)
    k.line(c, at(c, 4.6, 180 + 308), 1.3, NEEDLE)                                     # ten past ten
    k.line(c, at(c, 7.4, 180 + 60), 1.0, NEEDLE)
    k.grey(rho(c) < 1.3, 110)
    # the radio with its chrome frame and two knobs, the switches, the heater
    k.shape([(210, 159), (277, 159), (273, 175.5), (210, 175.5)], (126, 126, 132))
    k.shape([(211, 158), (276, 158), (272, 174.5), (211, 174.5)], (13, 13, 15))
    k.shape([(224, 161), (262, 161), (262, 170.5), (224, 170.5)], (150, 150, 156))
    k.shape([(225, 161.9), (261, 161.9), (261, 166.9), (225, 166.9)], (28, 34, 32))
    k.shape([(225, 167.6), (261, 167.6), (261, 169.7), (225, 169.7)], (52, 52, 56))
    for i in range(9):
        k.line((228 + 3.8 * i, 163.2), (228 + 3.8 * i, 164.6), .9, (176, 184, 168))
    k.line((246, 162.2), (246, 166.7), 1, RED)
    for x in (217.4, 268):
        d = rho((x, 166))
        k.grey(d < 5, 40 + 130 * np.clip(.5 - (Y - 166) / 7, 0, 1))
        k.grey(d < 2.6, 96 + 110 * np.clip(.5 - (Y - 166) / 4, 0, 1))
    for i in range(4):
        x = 213 + 13 * i
        k.shape([(x, 180), (x + 10.5, 180), (x + 10.3, 187), (x, 187)], (66, 66, 72))
        k.shape([(x + .8, 181), (x + 10, 181), (x + 9.6, 187), (x + .8, 187)], (24, 24, 27))
        k.line((x + 3.2, 184), (x + 7.4, 184), 1.1, (190, 60, 40) if i == 0 else (150, 150, 152))
    k.shape([(211, 191), (270, 191), (268, 202), (211, 202)], (56, 56, 62))
    k.shape([(212, 192), (269, 192), (267, 202), (212, 202)], (12, 12, 14))
    for y, x in ((194.6, 231), (198.4, 248)):
        k.line((217, y), (262, y), .8, (84, 84, 90))
        k.shape([(x, y - 1.7), (x + 4, y - 1.7), (x + 4, y + 1.7), (x, y + 1.7)], (168, 168, 174))
    # under the panel: the knee pad, then the dark of the footwell
    k.grey(k.mask([(52, 180), (192, 180), (193, 186), (54, 187)]), 54 - 30 * np.clip((Y - 180) / 7, 0, 1))
    k.grey(k.mask([(36, 187.5), (192, 186.5), (192, 200), (36, 200)]), 5)
    k.line((52, 176.5), (98, 178), 3.0, (64, 64, 70))                                 # the stalk
    k.line((52, 175.7), (98, 177.2), .9, (128, 128, 134))
    a = k.small()
    # grained leather and plastic: every other pixel a shade lighter, where it is plain and dark
    v = a.mean(-1)
    plain = (v > 15) & (v < 90) & (np.abs(v - np.roll(v, 1, 1)) < 3) & (np.abs(v - np.roll(v, 1, 0)) < 5)
    gy, gx = np.mgrid[0:H, 0:W]
    a[plain & ((gx + gy) % 2 == 0)] += 7
    for v in range(10, 71, 10):
        x, y = at(TACH, DIAL - 9, angle(True, v))
        text(a, str(v), x + {30: -1, 40: 1}.get(v, 0), y, CREAM)                      # a gap between the two at the top
    for v in (10, 30, 50, 70, 90, 110, 130, 150):
        x, y = at(SPEEDO, DIAL - (9 if v < 100 else 8.8), angle(False, v))
        text(a, str(v), x + {70: -1, 90: 1}.get(v, 0), y, CREAM)
    text(a, "RPM", TACH[0] + .5, TACH[1] + 12, (150, 138, 122))
    text(a, "MPH", SPEEDO[0] + .5, SPEEDO[1] + 12, (150, 138, 122))
    text(a, "GT", 311, 155, (176, 176, 182))
    return a


def hubs(a):
    """The needles' hubs, always there."""
    for c in (TACH, SPEEDO):
        x, y = int(c[0]), int(c[1])
        a[y - 1:y + 2, x - 1:x + 2] = (84, 84, 88)
        a[y - 1, x - 1:x + 1] = (150, 150, 154)
    return a


def needle(a, c, deg):
    """As the game draws it: a line of pixels."""
    im = Image.fromarray(a.round().astype(np.uint8))
    tip = at(c, DIAL - 4, deg)
    ImageDraw.Draw(im).line([int(c[0]), int(c[1]), round(tip[0]), round(tip[1])], fill=NEEDLE)
    return np.asarray(im).astype(float)


def wheel(turn=0):
    """(picture, cover 0..1) of the steering wheel, turned clockwise by `turn` degrees."""
    k = Canvas()
    t = math.radians(turn)
    u, v = X - WHEEL[0], (Y - WHEEL[1]) * ASPECT                       # round
    d = np.hypot(u, v)
    p, q = u * math.cos(t) + v * math.sin(t), -u * math.sin(t) + v * math.cos(t)   # turned back
    cover = np.zeros(X.shape, bool)
    # the spokes: left and right a little upwards, one down
    for side, deg in ((1, -SPOKE_UP), (-1, 180 + SPOKE_UP), (1, 90)):
        s = math.radians(deg)
        along, across = p * math.cos(s) + q * math.sin(s), (-p * math.sin(s) + q * math.cos(s)) * side
        f = np.clip((along - HUB) / (RIM_IN - HUB), 0, 1)
        half = 10.5 - 4.6 * np.sin(np.minimum(f, .8) / .8 * math.pi / 2) + 5 * np.clip((f - .86) / .14, 0, 1) ** 2
        m = (along > HUB - 4) & (d < RIM_IN + 3) & (np.abs(across) < half)
        cover |= m
        e = across / half
        grain = 5 * np.sin(across * 9.1) + 3 * np.sin(across * 23 + 1)               # brushed along
        level = 172 - 34 * e + grain - 30 * np.clip(1 - f * 5, 0, 1) - 26 * np.clip((f - .84) / .16, 0, 1)
        k.grey(m, np.where(e < -.86, 226, np.where(e > .86, 84, level)))
    # the rim: a tube in black leather, lit from the windscreen
    w = (RIM - RIM_IN) / 2
    e = np.clip((d - RIM_IN - w) / w, -1, 1)
    up, side = -v / np.maximum(d, 1), -u / np.maximum(d, 1)
    light = .74 * e * up + .22 * e * side + .62 * np.sqrt(1 - e * e)
    m = (d <= RIM) & (d >= RIM_IN)
    cover |= m
    k.grey(m, 14 + 52 * np.clip(light, 0, 1) + 92 * np.clip(light, 0, 1) ** 9)
    # the boss, and the badge in it
    m = d < HUB
    cover |= m
    e = d / HUB
    light = .8 * e * up + .25 * e * side + .6 * np.sqrt(np.clip(1 - e * e, 0, 1))
    k.grey(m, 16 + 34 * np.clip(light, 0, 1) + 60 * np.clip(light, 0, 1) ** 8)
    k.grey(m & (d > HUB - 1.3) & (v > 0), 14)
    k.grey(d < BADGE + 1, 120 + 90 * np.clip(-v / BADGE, -1, 1))
    k.grey(d < BADGE, 9)
    ring = np.hypot(p, q)
    k.grey((ring < 6.6) & (ring > 5), 206)
    bolt = (np.abs(p) < 8.6) & (np.abs(q + np.where(p < 0, -.55, .55) * (1 - np.abs(p) / 8.6) * 1.6) < 1.15 * (1.1 - np.abs(p) / 9.5))
    k.grey(bolt, 216)
    c = cover.reshape(H, S, W, S).mean((1, 3))
    full = np.where(cover[..., None], k.a, 0).reshape(H, S, W, S, 3).mean((1, 3))
    return full, c


def cockpit(turn=0, rpm=8, mph=0, needles=True):
    a = hubs(dash().copy())
    if needles:
        a = needle(a, TACH, angle(True, rpm))
        a = needle(a, SPEEDO, angle(False, mph))
    w, c = wheel(turn)
    return a * (1 - c[..., None]) + w


# ---------------------------------------------------------------------------------------------- the EGA version

BAYER = (np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) + .5) / 16


def ega(a):
    """Greys become black, dark, light grey and white in an even pattern; what has a colour gets its own."""
    steps = np.array([0, 85, 170, 255.])
    v = a @ np.array([.3, .5, .2])
    v = np.interp(v, [0, 27, 50, 85, 130, 176, 215, 255], [0, 8, 64, 92, 140, 176, 255, 255])
    lo = np.clip((v // 85).astype(int), 0, 2)
    f = (v - steps[lo]) / 85
    f = np.where(f < .2, 0, np.where(f > .8, 1, f))                       # no lonely dots
    g = steps[lo + (f > np.tile(BAYER, (H // 4, W // 4)))]
    out = np.repeat(g[..., None], 3, 2)
    r, gr, b = a[..., 0], a[..., 1], a[..., 2]
    hot = (r > 120) & (r > 1.9 * gr) & (r > 1.9 * b)
    out[hot] = (255, 85, 85)
    out[(r > 130) & (gr > 130) & (b < .5 * gr)] = (255, 255, 85)
    out[(b > 110) & (b > 1.8 * r)] = (85, 85, 255)
    out[(np.abs(a - np.array(CREAM)).sum(-1) < 60)] = 255
    return out


# ---------------------------------------------------------------------------------------------- the bonnet

# One drawing for both versions, in the rows above the dash; only the colours differ: white, as the car's pictures. They are
# the white of enh_hood.c, which paints the bonnet in the game.
BASE = 111
AMIGA_PAINT = [((c >> 8) * 17, (c >> 4 & 15) * 17, (c & 15) * 17) for c in (0x223, 0x667, 0xAAB, 0xBBC, 0xDDE, 0xEEF, 0xFFF)]
EGA_PAINT = [(c, c) for c in ((0, 0, 0), (85, 85, 85), (170, 170, 170), (170, 170, 170)) + 3 * ((255, 255, 255),)]
# the far edge: x and height above the dash. Round wings over the wheels as on the Porsche, and between them a lid whose
# front edge is dead straight: no bulge, and nothing stands out above it
EDGE = [(-24, 7), (26, 12), (76, 7), (244, 7), (294, 12), (344, 7)]
# The wipers, measured on photographs of three cars of 1969: the arms turn against each other, one pivot before the driver
# and one before the passenger, and the blades overlap in the middle, the passenger's above. Each blade is a strip of rubber
# held by a sprung metal bridge, the paint showing between them; the driver's arm carries a plate against the wind. All of
# it stays below the lid's straight edge. Blade: x from, x to, row of the bridge; arm: from the pivot to the blade's middle
WIPERS = [((122, 222, 105), [(270, 109), (230, 105), (172, 105)]), ((66, 166, 107), [(48, 109), (70, 107), (116, 107)])]
PLATE = (76, 106, 98, 107)


def edge_height(x):
    for (x0, h0), (x1, h1) in zip(EDGE, EDGE[1:]):
        if x <= x1:
            t = (x - x0) / (x1 - x0)
            return h0 + (h1 - h0) * t * t * (3 - 2 * t)
    return EDGE[-1][1]


def bonnet(pc):
    """(picture, cover) of 320 x 200: the paint and the wipers."""
    a, cover = np.zeros((H, W, 3)), np.zeros((H, W), bool)
    paint = [(c, c) for c in AMIGA_PAINT] if not pc else EGA_PAINT
    for x in range(W):
        h = edge_height(x + .5)
        slope = edge_height(x + 2.5) - edge_height(x - 1.5)
        slope = slope if x < 160 else -slope                                   # the wings are lit alike
        top = BASE - int(h + .5)
        for y in range(top, BASE):
            v = 2.0 + 2.4 * (BASE - .5 - y) / h + 1.5 * slope
            n = int(v + (BAYER[y % 4, (x if x < 160 else 319 - x) % 4] if not pc else .5))
            n = min(max(n, 1), 5)
            if y == top:
                n = 4 if slope < -.5 else 6                                   # the light on the edge
            a[y, x], cover[y, x] = paint[n][(x + y) % 2], True
    im = Image.fromarray(a.astype(np.uint8))
    dark, light = ((34, 34, 34), (102, 102, 102)) if not pc else ((0, 0, 0), (85, 85, 85))
    d = ImageDraw.Draw(im)
    for (x0, x1, y), arm in WIPERS:
        d.line([x0, y + 2, x1, y + 2], fill=dark)                              # the rubber
        for a0, a1 in ((x0 + 6, x0 + 9), (x0 + 17, x0 + 20), (x1 - 20, x1 - 17), (x1 - 9, x1 - 6)):                  # the claws
            d.line([a0, y + 1, a1, y + 1], fill=dark)
        d.line([x0 + 8, y, x1 - 8, y], fill=light)                           # the bridge over them
        d.rectangle([(x0 + x1) // 2 - 3, y, (x0 + x1) // 2 + 3, y + 1], fill=dark)
        d.line(arm[:2], fill=dark)
        d.line(arm[1:], fill=light)
        d.rectangle([arm[0][0] - 2, arm[0][1] - 1, arm[0][0] + 2, arm[0][1]], fill=dark)
    d.rectangle(PLATE, fill=dark)
    d.line([PLATE[0], PLATE[1], PLATE[2], PLATE[1]], fill=light)
    return np.asarray(im).astype(float), cover


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    a = cockpit()
    for name, pic in (("cockpit_amiga.png", a), ("cockpit_pc.png", ega(a))):
        pic = pic.copy()
        lid, cover = bonnet("pc" in name)
        pic[:BASE] = np.where(cover[:BASE, :, None], lid[:BASE], 0)
        Image.fromarray(pic.round().clip(0, 255).astype(np.uint8)).save(OUT / name)
    if len(sys.argv) > 1:
        b = cockpit(14, 55, 72)
        row = lambda p: np.concatenate([p[108:], ega(p)[108:]], 1)
        sheet = np.concatenate([row(a), row(b)]).round().clip(0, 255).astype(np.uint8)
        im = Image.fromarray(sheet)
        im.resize((im.width * 3, round(im.height * 3.6)), 0).save(sys.argv[1])


if __name__ == "__main__":
    main()
