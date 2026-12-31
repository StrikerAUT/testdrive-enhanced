"""The rear of the Jaguar XJ220 for the high scores (name entry and score table), drawn like the game's own cars: few
flat tones, clean edges, both halves alike. make_xj220.py makes the files of both versions from it.

The car is in the scale of the other cars' pictures: about 113 pixels to a metre across and 85 down (102 of the screen's,
whose pixels are 1.2 times as high as wide). The Jaguar is 2.01 m wide without the mirrors and 1.15 m high.

The large picture (240 x 98) is a list of areas in tones; the Amiga's palette and the EGA patterns follow from the tone.
The small one (66 x 26) is set pixel by pixel."""
import numpy as np
from PIL import Image, ImageDraw

W, H, K = 240, 98, 8                              # K: the areas are drawn this much larger

# tone: the Amiga's colour, the two EGA colours of the PC's chequered pattern
TONES = {
    ".": (0x000, 0, 0),
    "1": (0x234, 9, 0), "2": (0x456, 9, 9), "3": (0x678, 9, 6), "4": (0x89A, 6, 6), "5": (0xABC, 6, 15), "6": (0xDDE, 15, 15),
    "k": (0x123, 0, 0),
    "a": (0x111, 0, 0), "b": (0x222, 9, 0), "c": (0x333, 9, 9), "d": (0x555, 9, 9), "e": (0x777, 6, 6),
    "r": (0x500, 4, 0), "R": (0x811, 4, 4), "S": (0xB22, 13, 13), "o": (0xA40, 13, 13), "O": (0xD72, 7, 13),
    "w": (0x999, 6, 6), "W": (0xCCC, 15, 15), "p": (0xBBB, 15, 15), "q": (0x138, 0, 0),
}
KEYS = list(TONES)


def curve(points, n=12):
    """A smooth line through the points (Catmull-Rom)."""
    p = [points[0], *points, points[-1]]
    out = []
    for a, b, c, d in zip(p, p[1:], p[2:], p[3:]):
        for i in range(n):
            t = i / n
            out.append(tuple(.5 * (2 * b[j] + (c[j] - a[j]) * t + (2 * a[j] - 5 * b[j] + 4 * c[j] - d[j]) * t * t
                                   + (3 * b[j] - a[j] - 3 * c[j] + d[j]) * t ** 3) for j in (0, 1)))
    return out + [points[-1]]


def place(x, y):
    """The areas are traced from a picture that is too narrow and too high: from its half (112 x 122) to this one."""
    return W / 2 - (112 - x) * 1.07, float(np.interp(y, *DOWN))


DOWN = ([0, 1, 20, 21, 24, 34, 35, 44, 45, 72, 79, 100, 109, 121], [.2, 1, 16, 17, 20, 27, 28, 36, 37, 58, 63, 79, 87, 97])


class Half:
    """The left half; the right one is its mirror image. The areas and lines are placed, the rest is in pixels."""
    def __init__(self):
        self.im = Image.new("L", (W // 2 * K, H * K))
        self.d = ImageDraw.Draw(self.im)

    def area(self, tone, *points):
        self.d.polygon([(x * K, y * K) for x, y in (place(*q) for q in points)], fill=KEYS.index(tone))

    def box(self, tone, x0, y0, x1, y1):           # whole pixels, both ends included
        self.d.rectangle((x0 * K, y0 * K, x1 * K + K - 1, y1 * K + K - 1), fill=KEYS.index(tone))

    def line(self, tone, width, *points):
        for x, y in curve([place(*q) for q in points], 60):
            r = width / 2
            self.d.ellipse(((x - r) * K, (y - r) * K, (x + r) * K, (y + r) * K), fill=KEYS.index(tone))

    def disc(self, tone, x, y, r):                 # round on the screen
        self.d.ellipse(((x - r) * K, (y - r / 1.2) * K, (x + r) * K, (y + r / 1.2) * K), fill=KEYS.index(tone))


INNER = [(20, 99), (22, 90), (24, 80), (25.5, 70), (26.5, 62), (28, 55), (31, 50), (35, 47), (41, 45.5), (50, 45)]
OUTER = [(40, 21.5), (30, 22), (23, 24), (17, 28.5), (12, 35), (8, 43), (6, 51), (5.5, 60), (6, 70), (7.5, 82), (9, 92), (11, 99), (15, 103.5)]
RIDGE = [(24, 32.5), (20, 37), (18, 44), (17, 52), (16.8, 62), (16.5, 72), (15.5, 82), (13.5, 91), (11, 99)]


def draw():
    h = Half()
    # the tyre: rows of blocks, as on the other cars
    for y in range(78, 97):
        for x in range(7, 52):
            if x % 5 != 4 and (y + x // 5 % 2) % 3 != 2:
                h.box("c", x, y, x, y)
    for x0, x1, y in ((0, 7, 91), (0, 8, 94), (0, 10, 95), (0, 12, 96), (51, 52, 94), (50, 52, 95), (48, 52, 96)):
        h.box(".", x0, y, x1, 97)

    # below the bumper
    h.area("a", (18, 100), (27, 72), (112, 72), (112, 109), (50, 109), (46, 111), (22, 109))
    h.area(".", (49, 81), (112, 81), (112, 106), (52, 106), (49, 104))
    h.area("b", (25, 79), (47, 79), (47, 106), (43, 108), (21, 107))
    h.box("d", 48, 66, 48, 82)
    h.box("c", 49, 64, 49, 84)
    h.box("c", 56, 85, 97, 85)
    h.box("d", 56, 86, 96, 86)
    h.box("b", 97, 72, 97, 85)
    h.area("b", (108.5, 87), (112, 87), (112, 109), (98, 109), (104, 101), (107, 94))
    h.box("d", 118, 72, 119, 86)
    h.disc("d", 36, 73.5, 8.8)
    h.disc("c", 36, 73, 8.5)
    h.disc(".", 36, 73, 7.2)
    h.disc("d", 36, 73, 4.8)
    h.disc(".", 36, 73, 3.6)

    # the mirror
    h.area("3", *curve([(5, 26), (12, 24.5), (17, 28), (15, 34), (7, 34), (4, 30.5), (5, 26)]))
    h.area("5", *curve([(4.4, 28), (5.5, 25.8), (12, 24.5), (16.5, 27.8)]))
    h.area("1", (5, 32.5), (15, 32.5), (15, 36), (8, 35.5))

    # the roof
    h.area("3", *curve([(39, 22), (44, 16.5), (51, 10), (60, 4)]), (58, 12), (56, 22))
    h.area("2", *curve([(39, 22), (44, 16.5), (51, 10), (60, 4)]), (55, 10), (48, 17), (45, 22))
    h.area("2", *curve([(59, 5), (66, 2.8), (76, 1.6), (92, 1.1), (112, 1.1)]), (112, 21), (55, 21))
    h.area("a", *curve([(61, 5.5), (67, 3.8), (77, 3), (92, 3), (112, 3)]), (112, 21), (56, 21))
    h.area(".", *curve([(63, 7), (69, 5.6), (79, 5), (92, 5), (112, 5)]), (112, 19), (58, 19))
    h.area("b", *curve([(69, 19), (70, 13), (73, 9.5), (81, 9), (88, 9.5), (91, 13), (92, 19)]))      # the seats
    h.area("c", *curve([(74, 10.8), (77, 9), (84, 9), (87, 10.8)]))
    h.box("c", 114, 5, 119, 6)                                                                          # the inside mirror
    h.line("6", 1.1, (59.6, 5), (57.5, 11), (55.6, 20.5))

    # the body
    h.area("4", *curve(OUTER), *curve(INNER), (112, 45), (112, 21), (40, 21))
    h.area("2", *curve([(24, 24), (17, 28.5), (12, 35), (8, 43), (6, 51), (5.5, 60), (6, 70), (7.5, 82), (9, 92), (11, 99)]), *curve(RIDGE)[::-1])
    h.area("1", *curve([(13, 33), (8, 43), (6, 51), (5.5, 60), (6, 70), (7.5, 82), (9, 92), (11, 99)]),
           *curve([(11, 99), (11, 90), (9.5, 80), (8.5, 70), (8, 60), (8.5, 51), (10.5, 43), (14, 35)]))
    h.area("3", *curve([(24, 32.5), (20, 37), (18, 44), (17, 52)]), *curve([(20, 52), (21.5, 44), (25, 37.5), (31, 33)]))
    h.area("3", (16, 77), (23.4, 85), (22, 90), (20, 99), (15, 104), (11, 99), (13.5, 91))
    h.area("2", (13.5, 90), (20.6, 97), (20, 99), (15, 104), (11, 99))
    h.line("5", 1.3, *RIDGE[1:8])
    h.line("6", 1.3, *[(x - .9, y - .7) for x, y in INNER[3:]])
    h.line("5", 1.3, *[(x - .9, y) for x, y in INNER[1:4]])
    # the wing over the rear wheel, up to the seam
    h.area("3", *curve([(40, 21.5), (30, 22), (23, 24), (17, 28.5)]), (21, 32), (24, 32), *curve([(24, 32), (31, 27.5), (36, 25), (44, 23.5)]))
    h.line("5", 1.3, (18, 28.6), (23.5, 24.8), (30, 22.8), (40, 22.2))
    h.line("k", 1.2, (20, 32), (24, 32), (31, 27.5), (36, 25), (44, 23.6))
    h.line("5", 1.2, (25, 33.2), (31.5, 28.8), (36.5, 26.4), (41, 25.6))
    # the light on the side
    h.box("5", 6, 45, 15, 45)
    h.box("6", 6, 46, 15, 46)
    h.box("1", 7, 47, 15, 47)

    # the spoiler
    h.box("6", 44, 17, 119, 17)
    h.box("5", 43, 18, 119, 18)
    h.box("2", 47, 19, 119, 19)
    h.area("4", (43, 24), (112, 24), (112, 35), (54, 35), (48, 31))
    h.box("5", 65, 20, 119, 22)
    h.box("6", 65, 23, 119, 25)
    h.box("5", 65, 26, 119, 26)
    h.area("5", (46, 25), (60, 24), (60, 33), (54, 31))
    h.area("2", *curve([(43, 26), (48, 28.5), (54, 32), (60, 34)]), (60, 35), *curve([(56, 35), (50, 33.5), (46, 30.5), (43, 26)]))
    h.line("6", 1.2, (42, 26), (45.2, 31), (50, 34.8), (56, 36))
    h.box("2", 62, 27, 119, 27)
    h.box("5", 60, 28, 119, 29)
    h.box("3", 66, 36, 119, 36)
    h.box("3", 71, 20, 73, 26)
    h.box("2", 71, 20, 71, 26)
    h.box("k", 64, 20, 64, 36)
    # J A G
    for x, rows in ((85, ("..#", "..#", "..#", "#.#", ".#.")), (98, (".#.", "#.#", "###", "#.#", "#.#")), (111, (".##", "#..", "#.#", "#.#", ".##"))):
        for y, row in enumerate(rows):
            for i, c in enumerate(row):
                if c == "#":
                    h.box("k", x + i, 31 + y, x + i, 31 + y)

    # the grille with the lamps behind it
    h.area(".", *curve([(x + .6, y + .6) for x, y in INNER[3:]]), (112, 45), (112, 72), (25, 72))
    lamp = curve([(29.4, 56), (32, 51.5), (36, 48.6), (41, 47.6)])
    h.area("o", *lamp, (44, 47.3), (44, 56))
    h.area("O", (33, 50.5), (44, 50.5), (44, 53), (31.6, 53))
    h.area("R", (30, 57), (55, 57), (55, 67), (28.6, 67))
    h.area("r", (30, 57), (36, 57), (36, 67), (28.6, 67))
    h.box("w", 48, 39, 58, 45)
    h.box("W", 49, 40, 57, 41)
    h.box("W", 49, 43, 57, 44)
    h.box(".", 47, 38, 47, 45)
    h.box(".", 41, 38, 58, 38)
    h.box(".", 31, 46, 58, 46)
    for y0, y1 in ((47, 48), (50, 51), (53, 53)):
        h.box("S", 40, y0, 58, y1)
    h.box("R", 40, 49, 58, 49)
    h.box("R", 40, 52, 58, 52)
    h.box("r", 50, 47, 50, 53)
    h.box(".", 28, 54, 60, 54)
    for y in range(40, 58, 3):
        h.box("c", 62, y, 119, y)
    h.box("c", 29, 56, 61, 56)
    h.box("b", 61, 38, 61, 57)
    h.box("c", 62, 38, 62, 57)
    h.box("d", 119, 38, 119, 57)

    # the bumper and the number plate
    h.area("2", *curve([(26, 79), (27, 75), (30.5, 72)]), (81, 72), (82, 83), (77, 81), (73, 79))
    h.area("3", (29, 73), (81, 73), (81, 76), (27, 76))
    h.box("5", 34, 58, 88, 58)
    h.box("4", 33, 59, 88, 59)
    h.box("1", 30, 62, 78, 62)
    h.box("c", 89, 59, 90, 69)
    h.box("e", 91, 58, 119, 71)
    h.box("d", 91, 71, 119, 71)
    h.box("d", 92, 59, 119, 70)
    h.box("p", 93, 60, 119, 69)
    return np.asarray(h.im)


GLYPH = {"X": ("##..##", "##..##", ".####.", "..##..", "..##..", ".####.", "##..##", "##..##"),
         "J": ("....##", "....##", "....##", "....##", "....##", "##..##", "##..##", ".####."),
         "2": (".####.", "##..##", "....##", "...##.", "..##..", ".##...", "##....", "######"),
         "0": (".####.", "##..##", "##..##", "##..##", "##..##", "##..##", "##..##", ".####.")}
UAR = (("#.#", "#.#", "#.#", "#.#", "###"), (".#.", "#.#", "###", "#.#", "#.#"), ("##.", "#.#", "##.", "#.#", "#.#"))


def letters(put):
    for i, c in enumerate("XJ220"):
        for y, row in enumerate(GLYPH[c]):
            for x, v in enumerate(row):
                if v == "#":
                    put("q", 99 + i * 9 + x, 61 + y)
    for i, rows in enumerate(UAR):                 # the half has the first three letters
        for y, row in enumerate(rows):
            for x, v in enumerate(row):
                put("k" if v == "#" else "4", (126, 139, 152)[i] + x, 31 + y)


def large():
    """The tones of both halves, K times as large; the mirrored lettering is replaced."""
    left = draw()
    a = np.concatenate([left, left[:, ::-1]], axis=1).copy()
    cell = lambda t, x0, y0, x1, y1: a.__setitem__((slice(y0 * K, y1 * K + K), slice(x0 * K, x1 * K + K)), KEYS.index(t))
    cell("4", 120, 30, 160, 35)
    letters(lambda t, x, y: cell(t, x, y, x, y))
    return a


# The left half of the small picture
SMALL = """
................22222222222222222
.............2226................
...........22336...bbbbb.........
........2333336...bbbbbbb........
33.344556666666666666666666666666
123423kk4455k55555555555555555555
.123334422455k3666666666666666666
.123444444225k5555555555555555555
.123544444444k2222222222222222222
.123544444444444444444444k44k44k4
.12354444466663333333333333333333
.1235446OOOOowW..cccccccccccccccc
.123546.OOOOowW..................
.662546..........cccccccccccccccc
.112546.RSSSRSS..................
.112546.RSSSRSS..cccccccccccccccc
.112546..........................
.112546.555555555555555eeeeeeeeee
.11254.3333333333333333eppppppppp
.11244.bbbbbbb......222epqqpqpqqp
..1244.bcccccb.........dddddddddd
..1243.c.....c..............bbbdd
..1233.bcccccb..............bbbdd
cc.2bbbbbbbbbbccccccccccccccbbbdd
cc.cc.cc.cc.cc...................
.c.cc.cc.cc.c....................
""".split()


def amiga_colours():
    return sorted({c for c, _, _ in TONES.values()} - {0}, key=lambda c: (c >> 8) + (c >> 4 & 15) + (c & 15))


def rgb(c):
    return np.array([(c >> 8) * 17, (c >> 4 & 15) * 17, (c & 15) * 17], float)


def index(tones, palette):
    return np.array([palette.index(TONES[k][0]) for k in KEYS])[tones]


def small():
    half = np.array([[KEYS.index(c) for c in row] for row in SMALL])
    return np.concatenate([half, half[:, ::-1]], axis=1)


def amiga(palette):
    """Colour indices of `palette`: the edges of the areas are smoothed with the tones there are."""
    col = np.array([rgb(TONES[k][0]) for k in KEYS])
    px = col[large()].reshape(H, K, W, K, 3).mean((1, 3))
    p = np.array([rgb(c) for c in palette])
    return ((px[..., None, :] - p) ** 2 @ np.array([3, 5, 2])).argmin(-1)


def ega(tones):
    pair = np.array([TONES[k][1:] for k in KEYS])
    h, w = tones.shape
    yy, xx = np.mgrid[0:h, 0:w]
    return pair[tones, (np.minimum(xx, w - 1 - xx) + yy) % 2]          # the pattern is mirrored too


def pc():
    return ega(large()[K // 2::K, K // 2::K])


if __name__ == "__main__":
    import sys
    pal = [0, 0xCCC] + amiga_colours()
    a = np.array([rgb(c) for c in pal])[amiga(pal)].astype(np.uint8)
    EGA = np.array([(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170), (170, 170, 170), (255, 255, 85),
                    (0, 0, 0), (85, 85, 85), (170, 85, 0), (85, 255, 85), (85, 255, 255), (255, 85, 85), (85, 85, 255), (255, 255, 255)], np.uint8)
    s = np.concatenate([a, EGA[pc()]])
    Image.fromarray(s).resize((W * 6, H * 2 * 7), 0).save(sys.argv[1])
    t = np.concatenate([np.array([rgb(c) for c in pal])[index(small(), pal)].astype(np.uint8), EGA[ega(small())]], axis=1)
    Image.fromarray(t).resize((132 * 10, 26 * 12), 0).save(sys.argv[2])
    print(len(pal), "colours")
