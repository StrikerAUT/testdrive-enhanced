"""Makes assets/police/ega/*.bmp, the police cars of the PC version in the 16 colours of the EGA, from those of
make_police.py: make_police_ega.py [preview.png]

Each pixel takes the nearest of the EGA's colours or, on the larger areas, a chequered pattern of two of them. The light
of the lamps has no soft edge here: a pixel is a car's or it isn't."""
import glob, os, sys
import numpy as np
from PIL import Image

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'police')
EGA = np.array([(r * 170 + i * 85, (g * 170 + i * 85) if (r, g, b, i) != (1, 1, 0, 0) else 85, b * 170 + i * 85)
                for i in (0, 1) for r in (0, 1) for g in (0, 1) for b in (0, 1)], float)


def lab(c):
    """Colours as the eye tells them apart (Oklab)."""
    c = np.asarray(c, float) / 255
    c = np.where(c > 0.04045, ((c + 0.055) / 1.055) ** 2.4, c / 12.92)
    m = np.cbrt(c @ np.array([(0.4122, 0.2119, 0.0883), (0.5363, 0.6807, 0.2817), (0.0515, 0.1074, 0.6300)]))
    return m @ np.array([(0.2105, 1.9780, 0.0259), (0.7936, -2.4286, 0.7828), (-0.0041, 0.4506, -0.8087)])


# the patterns: pairs of colours close enough to each other; a colour with itself is a plain area
LAB = lab(EGA)
PAIRS = [(a, b) for a in range(16) for b in range(a, 16)
         if a == b or (a, b) in ((0, 1), (0, 4), (0, 8), (7, 8), (7, 15), (1, 9), (4, 12), (12, 14), (9, 11), (2, 10), (0, 2))]
MIX = np.array([lab((EGA[a] + EGA[b]) / 2) if a != b else LAB[a] for a, b in PAIRS])
COST = np.array([0.0 if a == b else 0.0035 for a, b in PAIRS])


def calm(rgb, solid):
    """Without the noise of the picture: the mean of the neighbours of about the same colour."""
    h, w = solid.shape
    total, n = rgb.copy(), np.ones((h, w, 1))
    p, s = np.pad(rgb, ((2, 2), (2, 2), (0, 0))), np.pad(solid, 2)
    for dy in range(-2, 3):
        for dx in range(-2, 3):
            q, t = p[2 + dy:2 + dy + h, 2 + dx:2 + dx + w], s[2 + dy:2 + dy + h, 2 + dx:2 + dx + w]
            near = (t & (np.abs(q - rgb).max(2) < 34))[..., None]
            total += q * near
            n += near
    return total / n


def convert(a, name, back):
    """The numbers of the colours, and where the car is."""
    raw, solid = a[..., :3].astype(float), a[..., 3] >= 150
    rgb = calm(calm(raw, solid), solid)
    r, g, b = [rgb[..., k] for k in range(3)]
    d = lab(rgb)[:, :, None] - MIX
    cost = d[..., 0] ** 2 + 2.2 * (d[..., 1] ** 2 + d[..., 2] ** 2) + COST
    light = (b > g * 1.05) & (b > r * 1.2) & (name == 'italy')
    cost[~light] += np.array([10.0 * (11 in p) for p in PAIRS])                # cyan only for its light blue
    pick = cost.argmin(2)
    h, w = solid.shape
    yy, xx = np.mgrid[0:h, 0:w]
    odd = ((yy + xx) & 1).astype(bool)
    idx = np.array(PAIRS)[pick, odd.astype(int)]
    red = (r > 75) & (r > 1.9 * g) & (r > 1.7 * b)
    idx[red] = np.where(r[red] > 200, 12, 4)
    amber = (r > 175) & (g > 112) & (g <= 160) & (b < 100) & (r > 1.4 * g)
    idx[amber] = np.where(odd[amber], 14, 12)
    idx[(r > 160) & (g > 140) & (b < 0.72 * g)] = 14                           # yellow plates and fog lamps
    words = np.zeros((h, w), bool)
    if name == 'italy' and back: words[62:74, 32:74] = words[77:87, 62:101] = True
    dark = (raw[..., 2] > 90) & (raw[..., 2] > 1.45 * raw[..., 0]) & (raw[..., 2] > 1.25 * raw[..., 1])
    idx[words] = np.where(dark[words] & (raw[words].sum(1) < 480), 1, np.where(raw[words].sum(1) > 560, 15, 7))
    if name != 'italy': idx[dark & (raw.sum(2) < 520) & (raw[..., 2] > 100)] = 1
    left, right = np.nonzero(solid.any(0))[0][[0, -1]]
    mirror = solid & (yy > h * 0.4) & (yy < h * 0.6) & ((xx < left + 12) | (xx > right - 12)) & (rgb.max(2) > 125)
    idx[mirror & (b > r + 34)] = 11
    q, t = raw, raw.sum(2) / 3                                                 # faces: from the picture as it is
    skin = (q[..., 0] > 80) & (q[..., 0] > q[..., 1] * 1.14) & (q[..., 1] > q[..., 2] * 1.03) & (q[..., 0] - q[..., 2] > 24) \
        & (yy > h * 0.36) & (yy < h * 0.6) & (xx > w * 0.6) & (xx < w * 0.78) & ~red & ~amber
    if skin.any():
        m = np.percentile(t[skin], 60)
        idx[skin] = np.where(t[skin] > 0.88 * m, 12, np.where(t[skin] > 0.6 * m, 6, 0))
    return idx, solid


def picture(idx, solid):
    out = np.zeros(solid.shape + (4,), np.uint8)
    out[..., :3] = EGA[idx]
    out[..., 3] = 255
    out[~solid] = 0
    return out


def car(cells, name):
    """The six pictures of a car: what changes from one to the other are only the lamps."""
    out = []
    for first, sides in ((0, (0, 1, 2, 3)), (4, (4, 5))):
        a, b = cells[first], cells[first + 1]
        dark = np.where((a[..., :3].sum(2) + a[..., 3] <= b[..., :3].sum(2) + b[..., 3])[..., None], a, b)
        idx, solid = convert(dark, name, first == 0)
        yy, xx = np.mgrid[0:solid.shape[0], 0:solid.shape[1]]
        c = dark.astype(float)
        lamp = solid & (yy < 45) & (c[..., 2] > 70) & (c[..., 2] > 1.5 * c[..., 0]) & (c[..., 2] > 1.5 * c[..., 1])
        lamp[np.nonzero(lamp.any(1))[0][0] + 13:] = False
        n = np.pad(lamp, 1).astype(int)
        lamp |= solid & (sum(n[1 + y:1 + y + lamp.shape[0], 1 + x:1 + x + lamp.shape[1]] for y in (-1, 0, 1) for x in (-1, 0, 1)) >= 5)
        idx[lamp] = 1
        for k in sides:
            p, q = cells[k].astype(float), idx.copy()
            xs = np.nonzero(lamp.any(0))[0]
            middle = (xs[0] + xs[-1]) / 2 if np.ptp(xs) > 24 else -1               # two lamps or one
            for part in (lamp & (xx < middle), lamp & (xx >= middle)):
                if not part.any() or np.median(p[..., 2][part]) < 200: continue
                ys, xs = np.nonzero(part)
                u = np.hypot((ys - ys.mean()) / (np.ptp(ys) / 2 + 1), (xs - xs.mean()) / (np.ptp(xs) / 2 + 1))
                q[ys, xs] = np.where(u < 0.45, 15, np.where(u < 0.8, 11, 9))
            if k in (2, 3):                                                    # braking
                stop = np.isin(idx, (4, 6, 0)) & solid & (p[..., 0] > 200) & (p[..., 1] < 150) & (c[..., 0] > 60) \
                    & (p[..., 0] - c[..., 0] > 40) & (c[..., 0] > 1.6 * c[..., 1])
                q[stop] = 12
            out.append(picture(q, solid))
    return out


os.makedirs(os.path.join(HERE, 'ega'), exist_ok=True)
sheets = []
for f in sorted(glob.glob(os.path.join(HERE, '*.bmp'))):
    raw = open(f, 'rb').read()
    at, w, h = (int.from_bytes(raw[k:k + 4], 'little') for k in (10, 18, 22))
    a = np.frombuffer(raw[at:at + 4 * w * h], np.uint8).reshape(h, w, 4)[::-1][..., [2, 1, 0, 3]]
    n = w // 6
    out = np.hstack(car([a[:, k * n:(k + 1) * n] for k in range(6)], os.path.basename(f)[:-4]))
    Image.fromarray(out, 'RGBA').save(os.path.join(HERE, 'ega', os.path.basename(f)))
    sheets.append(out)
if len(sys.argv) > 1:
    s = Image.fromarray(np.vstack([q[:, [*range(0, 164), *range(492, 656), *range(656, 820)]] for q in sheets]), 'RGBA')
    g = Image.new('RGBA', s.size, (92, 110, 142, 255))
    g.alpha_composite(s)
    g.convert('RGB').resize((s.width * 3, s.height * 3), 0).save(sys.argv[1])
