"""Makes assets/police/*.bmp, the police cars of the European Challenge, from a picture that shows six cars from the
front and the back on a plain ground: make_police.py picture.jpg [preview.png]

One file a country, six pictures side by side as enhanced.c wants them: the back with its first and second light on, the
same while braking, the front with its first and second light on. 32 bits, with alpha."""
import os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

SRC = np.asarray(Image.open(sys.argv[1]).convert('RGB')).astype(float)
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'police')
PAD, W, H = 12, 164, 124                       # the cell; the car stands on its lower edge, in the middle
FONT = 'arialbd.ttf'

# top and bottom row of the country's cars; lettering: (box, text, colour) and the brake lights, in the picture's pixels
def box4(ox, oy, x0, y0, x1, y1): return (ox + x0 / 4, oy + y0 / 4, ox + x1 / 4, oy + y1 / 4)
A = lambda *b: box4(470, 75, *b)
B = lambda *b: box4(470, 410, *b)
WHITE, BLUE = (246, 248, 246), (40, 84, 170)
CARS = [
    ('netherlands', 79, 184, [], [A(1112, 270, 1200, 300), A(1380, 270, 1468, 300)]),
    ('germany', 192, 296, [(A(200, 646, 470, 676), 'POLIZEI', WHITE), (A(1190, 652, 1370, 688), 'POLIZEI', WHITE)],
     [A(1028, 720, 1176, 748), A(1386, 720, 1534, 748)]),
    ('switzerland', 300, 408, [((530, 348, 577, 358), 'POLIZEI', (16, 16, 18), (254, 254, 254), 0.84)], [A(1028, 1112, 1076, 1202), A(1482, 1112, 1532, 1202)]),
    ('italy', 411, 520, [(B(1086, 198, 1244, 232), 'POLIZIA', BLUE), (B(1204, 254, 1352, 284), 'POLIZIA', BLUE, WHITE)],
     [B(1050, 246, 1146, 288), B(1412, 246, 1510, 288)]),
    ('france', 523, 632, [(B(206, 668, 464, 704), '', WHITE)], [B(1034, 682, 1162, 706), B(1398, 682, 1530, 706)]),
    ('spain', 639, 744, [(B(218, 1108, 452, 1142), 'POLICIA', BLUE, None, 0.94)], [B(1034, 1156, 1158, 1186), B(1404, 1156, 1528, 1186)]),
]
DRIVER = {'netherlands': (579, 107, (30, 40, 90), (52, 60, 96)), 'germany': (580, 221, (36, 92, 58), (150, 136, 92)),
          'italy': (580, 445, (28, 40, 96), (60, 84, 150))}
# number plates, made up in the manner of the late 1980s: (left, top, width, height) at the front and the back, text
PLATES = {
    'netherlands': ((536, 164, 36, 7), (772, 154, 37, 7), 'PX-47-RD'),
    'germany': ((536, 269, 36, 7), (772, 253, 36, 6), 'K-3127'),
    'switzerland': ((536, 384, 36, 6), (772, 359, 36, 7), 'ZH 34172'),
    'italy': ((542, 491, 24, 6), None, 'POLIZIA'),                             # the back has it already
    'france': ((536, 602, 36, 7), (772, 584, 36, 7), '2872 0416'),
    'spain': ((536, 717, 36, 6), (772, 697, 36, 6), 'DGP 4127'),
}
SMALL = {                                      # 3 x 5 pixels, rows from the top
    '0': '111 101 101 101 111', '1': '010 110 010 010 111', '2': '111 001 111 100 111', '3': '111 001 111 001 111',
    '4': '101 101 111 001 001', '6': '111 100 111 101 111', '7': '111 001 001 010 010', '8': '111 101 111 101 111',
    'A': '010 101 111 101 101', 'D': '110 101 101 101 110', 'G': '111 100 101 101 111', 'H': '101 101 111 101 101',
    'I': '1 1 1 1 1', 'K': '101 101 110 101 101', 'L': '100 100 100 100 111', 'O': '111 101 101 101 111',
    'P': '111 101 111 100 100', 'R': '110 101 110 101 101', 'X': '101 101 010 101 101', 'Z': '111 001 010 100 111',
    '-': '00 00 11 00 00', ' ': '0 0 0 0 0'}
SIDES = {'front': (478, 632), 'back': (716, 866)}


def perspective(w, h, far):
    """Where a point of the picture comes from, if its upper edge shrinks to `far`: 8 numbers for PIL."""
    d = w * (1 - far) / 2
    a, b = [], []
    for (x, y), (u, v) in zip([(d, 0), (w - d, 0), (w, h), (0, h)], [(0, 0), (w, 0), (w, h), (0, h)]):
        a += [[x, y, 1, 0, 0, 0, -u * x, -u * y], [0, 0, 0, x, y, 1, -v * x, -v * y]]
        b += [u, v]
    return tuple(np.linalg.solve(np.array(a, float), np.array(b, float)))


def letter(im, box, text, colour, plate=None, far=1, gap=0, font=FONT):
    """The lettering anew: the ground is what is left and right of it. It lies on a bonnet if its upper edge, which is
    further away, is only `far` times as wide as the lower one. `gap`: more room between the letters, in 160ths of
    their size."""
    x0, y0, x1, y1 = [int(round(v)) for v in box]
    for y in range(y0, y1):
        l, r = np.median(im[y, x0 - 3:x0], 0), np.median(im[y, x1:x1 + 3], 0)
        t = np.linspace(0, 1, x1 - x0)[:, None]
        im[y, x0:x1] = l + (r - l) * t if plate is None else plate
    f = ImageFont.truetype(font, 160)
    b = f.getbbox(text)
    m = Image.new('L', (b[2] - b[0] + gap * (len(text) - 1), b[3] - b[1]))
    for k in range(len(text) if gap else 1):
        at = f.getlength(text[:k]) + gap * k - b[0] if gap else -b[0]
        ImageDraw.Draw(m).text((at, -b[1]), text[k] if gap else text, 255, f)
    if far < 1:
        w, h = m.size
        m = m.transform(m.size, Image.PERSPECTIVE, perspective(w, h, far), Image.BICUBIC)
    m = np.asarray(m.resize((x1 - x0 - 2, y1 - y0 - 1), Image.BOX)).astype(float)[..., None] / 255
    im[y0:y1 - 1, x0 + 1:x1 - 1] = im[y0:y1 - 1, x0 + 1:x1 - 1] * (1 - m) + np.array(colour) * m


def driver(im, cx, cy, cap, collar):
    """A driver's head and shoulders anew: three of the picture's have white faces."""
    n, w, h = 8, 20, 22                        # drawn eight times as large; (cx, cy) is the middle of the face
    d = Image.new('RGBA', (w * n, h * n), (0, 0, 0, 0))
    g = ImageDraw.Draw(d)
    at = lambda *v: [int(q * n) for q in v]
    g.rounded_rectangle(at(1.5, 15, 18.5, 23), 3 * n, collar)                  # shoulders
    g.rectangle(at(8, 13.5, 12, 17), (196, 142, 108))                          # neck
    g.ellipse(at(4.6, 3, 15.4, 16), (228, 176, 140))                           # face
    g.pieslice(at(4.6, 3, 15.4, 16), 300, 60, (212, 158, 122))                 # its far side in the shade
    g.ellipse(at(5.4, 3.4, 14.4, 15.8), (228, 176, 140))
    g.rectangle(at(6.6, 8, 8.2, 9.2), (46, 32, 26))                            # eyes
    g.rectangle(at(11.8, 8, 13.4, 9.2), (46, 32, 26))
    g.rectangle(at(9.5, 9.4, 10.5, 11.4), (200, 144, 110))                     # nose
    g.rectangle(at(7.8, 12.8, 12.2, 13.6), (160, 84, 72))                      # mouth
    g.pieslice(at(4, 0.4, 16, 11.4), 180, 360, cap)                            # cap and its peak
    g.rectangle(at(4, 5.6, 16, 6.9), (24, 24, 30))
    a = np.asarray(d.resize((w, h), Image.BOX)).astype(float)
    x0, y0 = int(cx) - w // 2, int(cy) - 10
    m = a[..., 3:] / 255
    old = im[y0:y0 + 17, x0:x0 + w]
    old[old.min(2) > 130] = (58, 58, 60)                                       # what shows of the white one: the seat
    im[y0:y0 + h, x0:x0 + w] = im[y0:y0 + h, x0:x0 + w] * (1 - m) + a[..., :3] * m


def pixels(im, box, text, font, colour):
    """Pixel lettering in the middle of (left, top, width, height)."""
    rows = [np.array([[int(c) for c in row] for row in font[ch].split()]) for ch in text]
    gap = np.zeros((rows[0].shape[0], 1), int)
    m = np.hstack([q for r in rows for q in (r, gap)][:-1]).astype(bool)
    h, w = m.shape
    x, y = box[0] + (box[2] - w) // 2, box[1] + (box[3] - h) // 2
    assert w <= box[2] and h <= box[3], (text, w, h)
    im[y:y + h, x:x + w][m] = colour


def flood(free, seeds):
    seen, todo = np.zeros_like(free), [s for s in seeds if free[s]]
    for s in todo: seen[s] = True
    while todo:
        y, x = todo.pop()
        for a, b in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
            if 0 <= a < free.shape[0] and 0 <= b < free.shape[1] and free[a, b] and not seen[a, b]:
                seen[a, b] = True
                todo.append((a, b))
    return seen


def cut(im, x0, x1, y0, y1):
    """The car with alpha: the ground outside and in the windows is clear, its edge is worked out from the mix."""
    p = im[y0:y1, x0:x1]
    h, w = p.shape[:2]
    rim = np.concatenate([p[0], p[-1], p[:, 0], p[:, -1]])
    ground = np.median(rim, 0)
    free = np.abs(p - ground).max(2) < 20
    clear = flood(free, [(y, x) for y in range(h) for x in range(w) if y in (0, h - 1) or x in (0, w - 1)])
    rest = free & ~clear                                                       # windows: larger pieces only
    while rest.any():
        s = tuple(np.argwhere(rest)[0])
        piece = flood(rest, [s])
        if piece.sum() >= 12: clear |= piece
        rest &= ~piece
    solid = ~clear
    near = lambda m: np.pad(m, 1)[:-2, 1:-1] | np.pad(m, 1)[2:, 1:-1] | np.pad(m, 1)[1:-1, :-2] | np.pad(m, 1)[1:-1, 2:]
    edge = solid & near(clear)
    inner = solid & ~edge
    rgb, alpha = p.copy(), solid.astype(float)
    for y, x in np.argwhere(edge):
        ys, xs = slice(max(y - 1, 0), y + 2), slice(max(x - 1, 0), x + 2)
        n = p[ys, xs][inner[ys, xs]]
        if not len(n): continue
        full = n[np.argmax(np.abs(n - ground).sum(1))]
        d = full - ground
        t = float(np.dot(p[y, x] - ground, d) / max(np.dot(d, d), 1))
        if t < 0.92:
            alpha[y, x] = min(max(t, 0), 1)
            rgb[y, x] = full
    alpha[alpha < 0.12] = 0
    return np.dstack([rgb, alpha * 255])


def over(dst, colour, a):
    """Light on the picture and, beyond the car, in the air."""
    c, old = np.array(colour, float), dst[..., 3:] / 255
    a = a[..., None]
    new = a + old * (1 - a)
    dst[..., :3] = np.where(new > 0, (c * a + dst[..., :3] * old * (1 - a)) / np.maximum(new, 1e-6), 0)
    dst[..., 3:] = new * 255


def glow(dst, mask, colour, reach, strength):
    ys, xs = np.nonzero(mask)
    if not len(ys): return
    yy, xx = np.mgrid[0:dst.shape[0], 0:dst.shape[1]]
    cy, cx, ry, rx = ys.mean(), xs.mean(), (ys.max() - ys.min() + 1) / 2, (xs.max() - xs.min() + 1) / 2
    dy, dx = np.maximum(np.abs(yy - cy) - ry, 0), np.maximum(np.abs(xx - cx) - rx, 0)
    d = np.sqrt(dx * dx + dy * dy) / reach
    over(dst, colour, np.clip(1 - d, 0, 1) ** 2 * strength * ~mask)


def shine(dst, mask, dark, mid, core):
    """The lamp itself, brightest in the middle."""
    ys, xs = np.nonzero(mask)
    if not len(ys): return
    cy, cx, ry, rx = ys.mean(), xs.mean(), (ys.max() - ys.min()) / 2 + 1, (xs.max() - xs.min()) / 2 + 1
    d = np.clip(np.sqrt(((ys - cy) / ry) ** 2 + ((xs - cx) / rx) ** 2), 0, 1)[:, None]
    dst[ys, xs, :3] = np.where(d < 0.5, np.array(core) + (np.array(mid) - core) * d * 2, np.array(mid) + (np.array(dark) - mid) * (d * 2 - 1))


def cell(car):
    """On the cell's lower edge, its wheels in the middle."""
    a = car[..., 3] > 128
    ys = np.nonzero(a.any(1))[0]
    bottom = ys.max()
    xs = np.nonzero(a[bottom - 4:bottom + 1].any(0))[0]
    cx = (xs.min() + xs.max() + 1) // 2
    c = np.zeros((H, W, 4))
    for y in range(car.shape[0]):
        ty = y - bottom + H - 1
        for x in range(car.shape[1]):
            tx = x - cx + W // 2
            if 0 <= ty < H and 0 <= tx < W: c[ty, tx] = car[y, x]
    return c, cx - W // 2, bottom - H + 1


def lamps(c):
    """The blue lights: the blue above the roof, left and right (or the only one twice)."""
    r, g, b, a = [c[..., k] for k in range(4)]
    m = (b > 120) & (b > 1.5 * r) & (b > 1.5 * g) & (a > 128)
    top = np.nonzero(m.any(1))[0].min()
    m[top + 12:] = False
    m |= flood_fill_holes(m)
    xs = np.nonzero(m.any(0))[0]
    if xs.max() - xs.min() < 24: return [m]
    mid = (xs.min() + xs.max()) // 2
    l, q = m.copy(), m.copy()
    l[:, mid:] = False
    q[:, :mid] = False
    return [l, q]


def flood_fill_holes(m):
    h, w = m.shape
    return ~flood(~m, [(0, 0), (h - 1, 0)])


def lights(c, on, lamp):
    """The picture with light `on` (0, 1) on: two take turns, a single one goes on and off."""
    d = c.copy()
    for k, m in enumerate(lamp):
        if (len(lamp) == 1 and on) or (len(lamp) == 2 and k == on):
            shine(d, m, (40, 90, 255), (110, 180, 255), (244, 252, 255))
            glow(d, m, (70, 130, 255), 11, 0.75)
        else:
            d[m, :3] = d[m, :3] * 0.62
    return d


sheets = []
os.makedirs(OUT, exist_ok=True)
for name, y0, y1, words, tails in CARS:
    im = SRC.copy()
    for w in words: letter(im, *w)
    if name == 'france': letter(im, (514, 576, 594, 587), 'GENDARMERIE', WHITE, None, 0.84, 14, 'verdanab.ttf')
    for b in PLATES[name][:2]:
        if b: pixels(im, b, PLATES[name][2], SMALL, BLUE if name == 'italy' else (24, 24, 28))
    if name in DRIVER: driver(im, *DRIVER[name])
    car = {}
    for side, (x0, x1) in SIDES.items():
        car[side] = cell(cut(im, x0, x1, y0, y1)) + (x0, y0)
    front, back = car['front'][0], car['back'][0]
    lf = lamps(front)
    if name == 'italy':                        # the picture has only an aerial there: the light of the front, and the aerial beside it
        ys = np.nonzero((back[..., 3] > 60).sum(1) > 20)[0].min()
        aerial = back[:ys].copy()
        back[:ys] = 0
        back[:ys, 22:] += aerial[:, :-22]
        fy = np.nonzero((front[..., 3] > 60).sum(1) > 20)[0].min()
        lamp = front[:fy + 1].copy()
        n = min(ys, fy)
        keep = lamp[fy - n:fy, :, 3] > 0
        back[ys - n:ys][keep] = lamp[fy - n:fy][keep]
    lb = lamps(back)
    red = np.zeros((H, W), bool)
    stops = []
    for b in tails:
        c, dx, dy, x0, sy = car['back']
        bx = [int(round(v)) for v in (b[0] - x0 - dx, b[1] - sy - dy, b[2] - x0 - dx, b[3] - sy - dy)]
        m = np.zeros((H, W), bool)
        m[bx[1]:bx[3], bx[0]:bx[2]] = True
        m &= (back[..., 0] > 90) & (back[..., 0] > 1.7 * back[..., 1]) & (back[..., 0] > 1.7 * back[..., 2]) & (back[..., 3] > 128)
        if name in ('netherlands', 'switzerland'): m &= back[..., 1] < 60      # not the orange of the stripes
        stops.append(m)
    pics = []
    for brake in (0, 1):
        for on in (0, 1):
            p = lights(back, on, lb)
            if brake:
                for m in stops:
                    p[m, :3] = np.clip(p[m, :3] * 0.25 + np.array((255, 70, 50)) * 0.85, 0, 255)
                    glow(p, m, (255, 50, 30), 6, 0.55)
            pics.append(p)
    pics += [lights(front, on, lf) for on in (0, 1)]
    s = np.clip(np.hstack(pics) + 0.5, 0, 255).astype(np.uint8)
    Image.fromarray(s, 'RGBA').save(os.path.join(OUT, name + '.bmp'))
    sheets.append(s)
    print(name, 'lamps', len(lf), len(lb), 'brake', [int(m.sum()) for m in stops])

if len(sys.argv) > 2:
    s = Image.fromarray(np.vstack(sheets), 'RGBA')
    g = Image.new('RGBA', s.size, (70, 110, 70, 255))
    g.alpha_composite(s)
    g.convert('RGB').resize((s.width * 2, s.height * 2), 0).save(sys.argv[2])
