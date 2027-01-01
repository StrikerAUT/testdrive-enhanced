"""Makes assets/police/officer/*.bmp and assets/police/ega/officer/*.bmp, the policemen at the road blocks of the European
Challenge: make_police_officers.py [preview.png]

Drawn from scratch, in the manner of Test Drive II's: one arm points to the side of the road, the other one waves the
driver there. One file a country, four pictures side by side in the order in which they follow each other: the arm up, before
the face, before the chest, down. 32 bits, with alpha. The uniforms are roughly those of the late 1980s: their colours, not
their badges. Every pixel has the colour that covers most of it, so there are no mixed edges."""
import os, sys
import numpy as np
from PIL import Image, ImageDraw

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'police')
W, H, OX, S = 124, 122, 54, 8                  # a cell; the column of the man's middle; the drawing's finer grid
EGA = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170), (170, 85, 0), (170, 170, 170),
       (85, 85, 85), (85, 85, 255), (85, 255, 85), (85, 255, 255), (255, 85, 85), (255, 85, 255), (255, 255, 85), (255, 255, 255)]

WHITE = ((168, 176, 190), (222, 226, 232), (250, 250, 250))
BLACK = ((12, 12, 16), (26, 26, 32), (62, 62, 72))
NAVY = ((16, 20, 44), (30, 38, 76), (54, 66, 112))
SKY = ((96, 132, 176), (140, 178, 216), (182, 210, 238))
E_WHITE, E_BLACK, E_NAVY, E_SKY = (7, 15, 15), (0, 0, 8), (0, 1, 1), (9, 11, 15)
# what each wears: (dark, middle, light) in true colour and in the EGA's numbers; a pair is a chequered pattern
# t the jacket or shirt, c its collar, n the tie, h the trousers, s their stripe, m the cap, o its top, b its band,
# w the belt, g the gloves, e the badges and buttons, u the cuffs
GOLD, E_GOLD = ((150, 112, 30), (222, 180, 60), (250, 224, 120)), (6, 14, 14)
SILVER, E_SILVER = ((120, 126, 136), (186, 192, 200), (236, 240, 244)), (8, 7, 15)
def look(t, c, n, h, m, o, b, w, g, e, s=None, u=None, **more):
    return dict(t=t, c=c, n=n, h=h, m=m, o=o, b=b, w=w, g=g, e=e, s=s, u=u or t, **more)
W2, K2, N2, B2 = (WHITE, E_WHITE), (BLACK, E_BLACK), (NAVY, E_NAVY), (SKY, E_SKY)
G2, S2 = (GOLD, E_GOLD), (SILVER, E_SILVER)
ORANGE = (((176, 60, 16), (238, 96, 30), (255, 146, 84)), (4, 12, 12))
COUNTRY = {
    # the white jackets of the Porsche patrols
    'netherlands': look(W2, B2, K2, N2, N2, N2, S2, K2, W2, S2, u=ORANGE, sash=ORANGE),
    # moss green and beige, as in our BMW
    'germany': look((((18, 62, 42), (36, 96, 64), (74, 138, 98)), (0, 2, (2, 10))),
                    (((150, 136, 92), (204, 190, 138), (228, 216, 170)), (6, 14, 14)),
                    (((10, 40, 28), (20, 62, 44), (36, 92, 64)), (0, 0, 2)),
                    (((96, 84, 58), (142, 126, 88), (176, 160, 116)), ((0, 6), 6, (6, 7))),
                    (((18, 62, 42), (30, 84, 56), (74, 138, 98)), (0, 2, 10)),
                    (((18, 62, 42), (36, 96, 64), (74, 138, 98)), (0, 2, 10)), K2, K2, W2, S2, u=W2),
    # blue-grey, with white belt and cap
    'switzerland': look((((58, 70, 92), (92, 108, 134), (130, 146, 172)), (8, (8, 9), 7)), W2, K2,
                        (((34, 42, 60), (54, 66, 90), (82, 96, 122)), (0, 8, 8)), K2, W2, K2, W2, W2, G2, u=W2,
                        s=(((120, 20, 24), (190, 34, 38), (220, 60, 60)), (4, 4, 12))),
    # dark blue jacket, grey-blue trousers with a crimson stripe, white belt and strap
    'italy': look(N2, B2, N2, (((84, 104, 140), (120, 142, 178), (156, 176, 206)), (8, 9, (7, 9))), N2, N2,
                  (((110, 10, 40), (168, 20, 62), (200, 50, 90)), (4, 4, 12)), W2, W2, G2,
                  s=(((110, 10, 40), (168, 20, 62), (200, 50, 90)), (4, 4, 12)), strap=W2),
    # the kepi, sky blue shirt, dark blue trousers with a black stripe
    'france': look(B2, B2, N2, N2, N2, (((70, 110, 170), (104, 150, 206), (150, 188, 230)), (1, 9, 11)), S2, K2, W2, S2, s=K2,
                   kepi=True),
    # the blue of their cars
    'spain': look((((22, 46, 110), (40, 78, 162), (84, 122, 200)), (1, (1, 9), 9)), W2, K2, N2, N2, N2,
                  (((150, 24, 28), (206, 40, 44), (230, 90, 90)), (4, 12, 12)), K2, W2, S2),
}
SKIN = (((150, 96, 68), (212, 154, 116), (238, 190, 152)), (7, 15, 15))
HAIR = (((34, 22, 16), (58, 38, 26), (84, 58, 40)), (0, 0, 6))
GLASS = (((10, 10, 14), (22, 22, 30), (120, 140, 170)), (0, 0, 7))
MOUTH = (((90, 26, 26), (120, 36, 36), (150, 60, 60)), (8, 8, 8))


class Draw:
    """A canvas of numbers 3 * part + tone + 1."""
    def __init__(self):
        self.parts = []
        self.im = Image.new('L', (W * S, H * S))
        self.d = ImageDraw.Draw(self.im)

    def key(self, part, tone):
        if part not in self.parts: self.parts.append(part)
        return 3 * self.parts.index(part) + tone + 1

    def at(self, pts): return [((x + OX) * S, y * S) for x, y in pts]
    def poly(self, part, tone, *pts): self.d.polygon(self.at(pts), fill=self.key(part, tone))
    def oval(self, part, tone, x0, y0, x1, y1): self.d.ellipse([c for p in self.at([(x0, y0), (x1, y1)]) for c in p], fill=self.key(part, tone))
    def box(self, part, tone, x0, y0, x1, y1): self.poly(part, tone, (x0, y0), (x1, y0), (x1, y1), (x0, y1))

    def limb(self, part, a, b, ra, rb, light=True):
        """A limb from a to b, its radii there, lit from above and the left."""
        (ax, ay), (bx, by) = a, b
        n = np.hypot(bx - ax, by - ay)
        nx, ny = (by - ay) / n, -(bx - ax) / n
        if nx + 1.5 * ny > 0: nx, ny = -nx, -ny                                # towards the light
        for tone, o0, o1 in ((0, -1, 1), (1, -0.5, 1), (2, 0.45, 0.85)) if light else ((0, -1, 1), (1, -0.5, 1)):
            self.poly(part, tone, (ax + nx * ra * o0, ay + ny * ra * o0), (bx + nx * rb * o0, by + ny * rb * o0),
                      (bx + nx * rb * o1, by + ny * rb * o1), (ax + nx * ra * o1, ay + ny * ra * o1))
            if tone < 2:
                for (x, y), r in (((ax, ay), ra), ((bx, by), rb)):
                    k = 0 if tone == 0 else 0.25 * r
                    self.oval(part, tone, x - r + k * nx + (k > 0) * 0.25 * r, y - r + k * ny + (k > 0) * 0.25 * r,
                              x + r + k * nx - (k > 0) * 0.25 * r, y + r + k * ny - (k > 0) * 0.25 * r)

    def pixels(self):
        a = np.asarray(self.im).reshape(H, S, W, S).transpose(0, 2, 1, 3).reshape(H, W, -1)
        n = 3 * len(self.parts) + 1
        return np.stack([(a == k).sum(2) for k in range(n)], 2).argmax(2)


def man(c, pose):
    d = Draw()
    # legs and shoes
    for side in (-1, 1):
        x = 6.6 * side
        d.poly('h', 1, (side * 0.4, 62), (side * 13, 60), (side * 12.8, 74), (x + 5.2 * side, 92), (x + 4.9 * side, 114), (x - 3.6 * side, 114), (x - 4.2 * side, 92))
        inner = (side * 0.4, 62), (side * 4.6, 64), (x - 1.2 * side, 90), (x - 0.8 * side, 114), (x - 3.6 * side, 114), (x - 4.2 * side, 92)
        d.poly('h', 0, *(inner if side < 0 else ((side * 13, 60), (side * 12.8, 74), (x + 5.2, 92), (x + 4.9, 114), (x + 1.8, 114), (x + 2.2, 92), (x + 2.6, 74))))
        d.poly('h', 2, (x - 0.6, 68), (x + 0.9, 68), (x + 0.5, 108), (x - 0.6, 108))
        d.poly('h', 0, (x - 3.5, 91), (x + 3.5, 89.5), (x + 3.5, 90.8), (x - 3.5, 92.4))
        if c['s']: d.poly('s', 1, (side * 11.3, 62), (side * 13.1, 62), (side * 12.9, 74), (x + 5.3 * side, 92), (x + 5.0 * side, 114), (x + 3.4 * side, 114), (x + 3.7 * side, 92), (side * 11.1, 74))
        d.poly('shoe', 1, (x - 4.2, 113.4), (x + 4.2, 113.4), (x + 5.8 + side, 119), (x + 5.6 + side, 121.4), (x - 5.6 + side, 121.4), (x - 5.8 + side, 119))
        d.poly('shoe', 2, (x - 2.4 + side, 116), (x + 0.6 + side, 116), (x + 0.6 + side, 117.4), (x - 2.9 + side, 117.4))
    d.poly('h', 0, (-0.7, 62), (0.9, 62), (0.7, 74), (-0.4, 74))
    # the waving arm behind the body when it hangs
    if pose == 3: wave(d, (-15.2, 30), (-20.5, 45), (-20, 57.5))
    # jacket
    d.poly('t', 1, (-6, 22.5), (6, 22.5), (14.5, 26), (17.2, 30), (14.2, 44), (13.2, 57), (13.9, 65), (-13.9, 65), (-13.2, 57), (-14.2, 44), (-17.2, 30), (-14.5, 26))
    d.poly('t', 0, (9.4, 30), (14.5, 31), (14.2, 44), (13.2, 57), (13.9, 65), (8.6, 65), (8.8, 50))
    d.poly('t', 2, (-12.5, 27), (-8, 25.5), (-8.8, 40), (-9.6, 53), (-11.6, 53), (-11.9, 42))
    d.poly('t', 0, (-9, 47), (-3, 51), (-3, 52), (-9.4, 48.6))
    d.poly('t', 0, (0.4, 42), (1.6, 42), (1.6, 65), (0.4, 65))
    # collar, tie, lapels
    d.poly('c', 1, (-5.2, 21.5), (5.2, 21.5), (4.4, 30), (0.6, 41), (-0.6, 41), (-4.4, 30))
    d.poly('c', 0, (1.6, 27), (4.8, 25), (4.4, 30), (0.8, 40))
    d.poly('n', 1, (-1.8, 25), (1.8, 25), (1.3, 28), (2.3, 37), (0, 41.5), (-2.3, 37), (-1.3, 28))
    d.poly('n', 2, (-1.2, 28.5), (-0.1, 28.5), (-0.3, 36), (-1.5, 36))
    d.poly('t', 2, (-5.6, 22.3), (-4.4, 23), (-3.2, 31), (-0.6, 41.5), (-2.2, 41.5), (-7.6, 31.5))
    d.poly('t', 0, (5.6, 22.3), (4.4, 23), (3.2, 31), (0.6, 41.5), (1.9, 41.5), (7.6, 31.5))
    # pockets, buttons, badge, shoulder straps
    for side in (-1, 1):
        d.box('t', 0, side * 8.3 - 3.4, 39, side * 8.3 + 3.4, 40.1)
        d.poly('e', 1, (side * 8, 24.4), (side * 14.6, 26.8), (side * 14.2, 28.3), (side * 8, 25.9))
    for y in (45.5, 51): d.oval('e', 2, -0.8, y, 0.9, y + 1.7)
    d.poly('e', 2, (6.2, 33), (10.4, 33), (10, 36.6), (8.3, 38), (6.6, 36.6))
    d.poly('e', 0, (8.3, 34.2), (9.6, 34.2), (9.2, 36.4), (8.3, 36.9))
    if 'sash' in c:
        d.box('sash', 1, -14.1, 47, 14, 51.5); d.box('sash', 0, 8.8, 47, 14, 51.5)
    # belt, strap, holster
    if 'strap' in c: d.poly('strap', 1, (9.6, 24.6), (12.6, 25.6), (-9.6, 57), (-13, 57), (-13.2, 55.4))
    d.box('w', 1, -13.4, 56.4, 13.4, 60.2)
    d.box('w', 0, 8, 56.4, 13.4, 60.2)
    d.box('e', 1, -2.2, 56.2, 2.4, 60.4)
    d.box('e', 0, -0.9, 57.4, 1.1, 59.2)
    d.poly('holster', 1, (11, 59), (15.6, 59), (15.9, 70), (12.4, 71))
    d.poly('holster', 2, (11.6, 60), (13, 60), (13.4, 68), (12.6, 68))
    # the arm that points to the roadside
    d.limb('t', (14.2, 30), (30, 34.5), 5.0, 4.2)
    d.limb('t', (30, 34.5), (43.5, 36.2), 4.2, 3.4)
    d.poly('t', 0, (28.6, 34.5), (30, 32.5), (31, 36), (30, 38.5))
    d.limb('u', (43.2, 36.2), (47, 36.6), 3.5, 3.4)
    d.poly('g', 1, (48.6, 33.6), (54, 33.2), (57.6, 34), (65, 34.1), (66, 35.4), (65, 36.9), (58, 37.2), (57.4, 41), (51.5, 41.4), (48.6, 39.8))
    d.poly('g', 0, (51, 39.2), (57.5, 38.8), (57.4, 41), (51.5, 41.4))
    d.box('g', 0, 53, 36.9, 58, 37.6)
    d.poly('g', 2, (51, 31), (53.5, 30.4), (56, 34.4), (52, 35))
    # head
    d.box('skin', 0, -3.8, 17, 3.8, 24)
    d.oval('skin', 0, -7.4, 10.6, -4.6, 16); d.oval('skin', 0, 4.6, 10.6, 7.4, 16)
    d.poly('skin', 1, (-6, 6), (6, 6), (6.1, 14), (4.9, 19), (2.2, 22), (-2.2, 22), (-4.9, 19), (-6.1, 14))
    d.poly('skin', 0, (3.6, 6), (6, 6), (6.1, 14), (4.9, 19), (2.2, 22), (0.6, 22), (3.4, 18))
    d.poly('skin', 2, (-4.9, 14), (-2, 14.6), (-2.4, 17), (-4, 17))
    d.poly('hair', 1, (-6.3, 7), (-5, 7), (-5, 12), (-6.2, 12.6)); d.poly('hair', 1, (6.3, 7), (5, 7), (5, 12), (6.2, 12.6))
    d.poly('glass', 1, (-5.4, 10.3), (5.4, 10.3), (5, 13.4), (1.6, 14), (0.5, 11.9), (-0.5, 11.9), (-1.6, 14), (-5, 13.4))
    d.poly('glass', 2, (-4.3, 11), (-2.9, 11), (-3.6, 12.6), (-4.4, 12.6)); d.poly('glass', 2, (2, 11), (3.3, 11), (2.6, 12.6), (1.9, 12.6))
    d.poly('skin', 2, (-0.7, 12.4), (0.6, 12.4), (1.1, 15.9), (-1, 15.9))
    d.box('skin', 0, -1, 15.6, 1.6, 16.5)
    if c.get('beard'): d.poly('hair', 1, (-3.2, 16.6), (3.2, 16.6), (3.6, 18.2), (-3.6, 18.2))
    if pose in (0, 2): d.oval('mouth', 1, -1.9, 17.6, 1.9, 20.2)
    else: d.box('mouth', 1, -2.3, 18.2, 2.3, 19.3)
    # cap
    if 'kepi' in c:
        d.poly('m', 1, (-6.9, 8.6), (-6.3, 1.4), (6.3, 1.4), (6.9, 8.6)); d.poly('m', 0, (3.4, 1.4), (6.3, 1.4), (6.9, 8.6), (3.6, 8.6))
        d.poly('m', 2, (-5.6, 2.6), (-4.2, 2.6), (-4.6, 7), (-5.9, 7))
        d.poly('o', 1, (-6.5, 2.9), (-5.9, 0.2), (5.9, 0.2), (6.5, 2.9))
        d.poly('b', 1, (-6.9, 7.2), (6.9, 7.2), (7, 8.5), (-7, 8.5))
    else:
        d.poly('o', 1, (-6.6, 6), (-10.6, 3), (-8.6, 0.9), (0, -0.2), (8.6, 0.9), (10.6, 3), (6.6, 6)); d.poly('o', 0, (4, 0.4), (8.6, 0.9), (10.6, 3), (6.6, 6), (4, 6))
        d.poly('o', 2, (-8.2, 2), (-3, 0.9), (-3, 2.2), (-7.4, 3.4))
        d.poly('m', 0, (-10.6, 3), (-6.6, 4.9), (6.6, 4.9), (10.6, 3), (6.9, 6), (-6.9, 6))
        d.poly('b', 1, (-6.8, 5.5), (6.8, 5.5), (6.9, 8.4), (-6.9, 8.4)); d.poly('b', 0, (3.8, 5.5), (6.8, 5.5), (6.9, 8.4), (3.8, 8.4))
    d.oval('e', 2, -1.7, 2.6, 1.8, 6.4); d.oval('e', 0, -0.6, 3.7, 0.8, 5.3)
    d.poly('peak', 1, (-7, 8.2), (7, 8.2), (6, 10.6), (2.6, 11.2), (-2.6, 11.2), (-6, 10.6)); d.poly('peak', 2, (-5.4, 8.6), (-1.6, 8.6), (-2, 9.6), (-5, 9.5))
    # the waving arm before the body
    if pose == 0: wave(d, (-14.4, 30), (-25.5, 33), (-31, 19))
    if pose == 1: wave(d, (-14.4, 30), (-22.5, 41.5), (-13.5, 27.5))
    if pose == 2: wave(d, (-14.4, 30), (-19, 44.5), (-4, 43))
    return d


def wave(d, a, b, e):
    n = np.hypot(e[0] - b[0], e[1] - b[1]); u = ((e[0] - b[0]) / n, (e[1] - b[1]) / n); v = (-u[1], u[0])
    d.limb('t', a, b, 5.0, 4.3)
    d.limb('t', b, e, 4.3, 3.5)
    c1 = (e[0] + 3 * u[0], e[1] + 3 * u[1])
    d.limb('u', e, c1, 3.6, 3.5)
    p = lambda f, s: (c1[0] + u[0] * f + v[0] * s, c1[1] + u[1] * f + v[1] * s)
    d.poly('g', 1, p(1.5, -3.2), p(1.5, 3.2), p(8, 3.9), p(13.6, 2.4), p(14.2, 0), p(13.4, -2.2), p(8, -3.6))
    d.poly('g', 0, p(1.5, 1.6), p(1.5, 3.2), p(8, 3.9), p(13.6, 2.4), p(13, 1.5), p(8, 2.2))
    for s in (-1.1, 0.9): d.poly('g', 0, p(8.8, s - 0.3), p(13.6, s - 0.3), p(13.6, s + 0.35), p(8.8, s + 0.35))
    d.poly('g', 2, p(3.4, -3), p(6.4, -6.6), p(8.2, -5.8), p(6.6, -2.6))


def paint(d, c, ega):
    k = d.pixels()
    out = np.zeros((H, W, 4), np.uint8)
    colours = {'skin': SKIN, 'hair': HAIR, 'glass': GLASS, 'mouth': MOUTH, 'shoe': K2, 'holster': K2, 'peak': K2, **c}
    yy, xx = np.mgrid[0:H, 0:W]
    for i, part in enumerate(d.parts):
        for tone in range(3):
            m = k == 3 * i + tone + 1
            v = colours[part][1 if ega else 0][tone]
            if not ega: out[m, :3] = v
            elif isinstance(v, tuple): out[m, :3] = np.where((((xx + yy) & 1) == 0)[..., None], EGA[v[0]], EGA[v[1]])[m]
            else: out[m, :3] = EGA[v]
            out[m, 3] = 255
    return out


sheet = []
COUNTRY['italy']['beard'] = COUNTRY['spain']['beard'] = True
for name, c in COUNTRY.items():
    poses = [man(c, p) for p in range(4)]
    for ega in (False, True):
        a = np.concatenate([paint(d, c, ega) for d in poses], 1)
        folder = os.path.join(OUT, 'ega' if ega else '', 'officer')
        os.makedirs(folder, exist_ok=True)
        im = Image.fromarray(a, 'RGBA')
        im.save(os.path.join(folder, name + '.bmp'))
        sheet.append(im)
if len(sys.argv) > 1:
    o = Image.new('RGB', (W * 8, H * 6), (120, 150, 110))
    for i, im in enumerate(sheet): o.paste(im, (i % 2 * W * 4, i // 2 * H), im)
    o.resize((o.width * 2, o.height * 2), 0).save(sys.argv[1])
