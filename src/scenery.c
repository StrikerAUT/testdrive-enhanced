/* The scenery of Test Drive II (scenery.h). Its files on the Amiga, big-endian:
 *
 * - "Rpck", u32 size: runs, n < 128: the next byte n + 1 times, else 256 - n bytes as they are.
 * - <course>_roaddata<stage>: the stage's 32 colours at 0xA6 (0RGB), the number of the sky's at 0x1A, the name of its
 *   pictures as "f<name>.shp".
 * - <course>_<name>.shp: "PPkc" (or a size), u16 count, 4 letters each, u32 offsets each. A picture is u16 width in
 *   bytes, height, s16 hot x, y, x, y, then 8 bytes: the planes that are 0, those that are 1 and, up to a 0, which ones
 *   each of the bitmaps that follow is for. The things beside the road are SM0, SM1, MD0, MD1, LG0, LG1, HG0..HG9, each
 *   in five sizes 0..4; mtn0.. is the horizon.
 * - <course>_vectorsigns<stage>: 20 offsets of signs: width, height, a letter's width, a line's height, the colours of
 *   text and board, one unused, the margins and the height of the posts, then the text.
 * - <course>_vectorfont: "VFNT", then the characters from the space on, each as strokes of 4 bytes and 4 times FF.
 *
 * What stands where is in the PC's stage file: the first units have a list of their own, codes 1C.. in the records place
 * a thing 68 units ahead, everything else is drawn by lot, by a density that codes 1A and 1B change. */
#include "scenery.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "course.h"

#define T_RECORDS     0x14
#define T_FIRST_TYPE  0x220
#define T_FIRST_SIDE  0x2A0
#define T_ZONES       0x33C
#define T_NO_MOUNTAIN 0x38E
#define T_PLACED_SIDE 0x38F
#define T_STREAM      0x6E7

#define THINGS   16                        /* SM0 .. HG9 */
#define SIGNS    20
#define SPR_REF  104.0                     /* the road's half-width in pixels that the largest pictures are made for */
#define MAX_UNITS 0x1800

static AmigaImage thing[THINGS], sign[SIGNS], horizon;
static Scenery kind[THINGS + SIGNS];
static double giant[THINGS];               /* the width of a giant tree's trunk */
static u8 what[MAX_UNITS];                 /* 0 = nothing, else kind + 1 */
static s8 where[MAX_UNITS];                /* eighths of the half-width, < 0: left */
static float skyline[MAX_UNITS];
static bool placed[MAX_UNITS];             /* put there by a code, not by lot */
static int units;
static u16 first;
static bool loaded;

static u16 be16(const u8 *p) { return (u16)(p[0] << 8 | p[1]); }
static u32 be32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
static u16 le16(const u8 *p) { return (u16)(p[0] | p[1] << 8); }

/* ---- files */

typedef struct { u8 *p; size_t n; } File;

static File unpack(File in)
{
    if (!in.p || in.n < 8 || memcmp(in.p, "Rpck", 4)) return in;
    File out = { NULL, be32(in.p + 4) };
    size_t o = 0, i = 8;
    if (out.n && out.n < 0x40000) out.p = malloc(out.n);
    while (out.p && o < out.n && i + 1 < in.n) {
        int c = in.p[i++];
        if (c < 128) {
            for (int k = 0; k <= c && o < out.n; k++) out.p[o++] = in.p[i];
            i++;
        } else {
            for (int k = 256 - c; k > 0 && o < out.n && i < in.n; k--) out.p[o++] = in.p[i++];
        }
    }
    free(in.p);
    if (o < out.n) { free(out.p); out.p = NULL; }
    if (!out.p) out.n = 0;
    return out;
}

static File read_path(const char *dir, const char *name)
{
    const char *base = SDL_GetBasePath();
    File f = { NULL, 0 };
    for (int k = 0; k < 4 && !f.p; k++) {
        char *path = NULL;
        if (course_td2_dir && k >= 2) break;
        if (SDL_asprintf(&path, "%s%s/Amiga/%s%s%s", course_td2_dir ? course_td2_dir : k < 2 && base ? base : "",
                         course_td2_dir ? "" : "Game TD2", k & 1 ? dir : "", k & 1 ? "/" : "", name) < 0) return f;
        size_t n = 0;
        u8 *raw = SDL_LoadFile(path, &n);
        SDL_free(path);
        if (!raw) continue;
        f.p = malloc(n + 1);
        if (f.p) { memcpy(f.p, raw, n); f.n = n; }
        SDL_free(raw);
    }
    return unpack(f);
}

static File read_file(const char *course, const char *name)
{
    char full[80];
    SDL_snprintf(full, sizeof full, "%s_%s", course, name);
    return read_path("scen", full);
}

u8 *scenery_file(const char *dir, const char *name, size_t *n)
{
    File f = read_path(dir, name);
    *n = f.n;
    return f.p;
}

/* ---- pictures */

static void drop(AmigaImage *im)
{
    free(im->px);
    memset(im, 0, sizeof *im);
}

static bool blank(AmigaImage *im, int w, int h)
{
    memset(im, 0, sizeof *im);
    im->px = calloc((size_t)w * h, sizeof *im->px);
    if (!im->px) return false;
    im->w = w;
    im->h = h;
    return true;
}

/* The picture `name` of an archive; pixels of colour 0 and `sky` are clear. */
bool scenery_picture(const u8 *archive, size_t size, const char *name, const u32 *pal, int sky, AmigaImage *im)
{
    struct { const u8 *p; size_t n; } a = { archive, size };
    if (a.n < 6) return false;
    u32 n = be16(a.p + 4), data = 6 + 8 * n;
    if (data > a.n) return false;
    for (u32 i = 0; i < n; i++) {
        if (memcmp(a.p + 6 + 4 * i, name, 4)) continue;
        u32 off = be32(a.p + 6 + 4 * n + 4 * i);
        if (off > a.n || data + off + 20 > a.n) return false;
        const u8 *s = a.p + data + off, *end = a.p + a.n, *bits = s + 20;
        int wb = be16(s), h = be16(s + 2);
        if (wb < 1 || wb > 80 || h < 1 || h > 200 || !blank(im, wb * 8, h)) return false;
        im->hx = (s16)be16(s + 4);
        im->hy = (s16)be16(s + 6);
        im->x = (s16)be16(s + 8);
        im->y = (s16)be16(s + 10);
        u8 *idx = malloc((size_t)im->w * h);
        if (!idx) { drop(im); return false; }
        memset(idx, s[13], (size_t)im->w * h);
        for (int m = 14; m < 20 && s[m] && bits + wb * h <= end; m++, bits += wb * h)
            for (int y = 0; y < h; y++)
                for (int x = 0; x < im->w; x++)
                    if (bits[y * wb + (x >> 3)] & (0x80 >> (x & 7))) idx[y * im->w + x] |= s[m];
        for (int k = 0; k < im->w * h; k++)
            im->px[k] = idx[k] && (idx[k] & 31) != sky ? 0xFF000000u | pal[idx[k] & 31] : 0;
        free(idx);
        return true;
    }
    return false;
}

static bool picture(File a, const char *name, const u32 *pal, int sky, AmigaImage *im)
{
    return scenery_picture(a.p, a.n, name, pal, sky, im);
}

/* The giant trees of California are coast redwoods: in the original only their trunks are seen, up to the edge of the
 * window. Here they are seen from far away too, so they get the rest: a straight trunk that tapers slowly, bare for the
 * lower part, then a narrow crown, loose and uneven, wider below than above, with short branches that hang a little. */
static u32 dice;
static double chance(void)
{
    dice ^= dice << 13, dice ^= dice >> 17, dice ^= dice << 5;
    return (dice >> 8 & 0xFFFF) / 65536.0;
}

static u32 shade(u32 c, double f)
{
    u32 r = 0;
    for (int k = 0; k < 24; k += 8) {
        double v = (double)(c >> k & 255) * f;
        r |= (u32)(v > 255 ? 255 : v) << k;
    }
    return 0xFF000000u | r;
}

static double grow_redwood(AmigaImage *im, const u32 *pal, u32 seed)
{
    int left = im->w, right = 0;                           /* the trunk at the picture's upper edge */
    for (int x = 0; x < im->w; x++)
        if (im->px[x]) { if (x < left) left = x; right = x + 1; }
    if (left >= right) return 0;
    const int trunk = right - left, high = trunk < 40 ? 16 * trunk : 11 * trunk;
    const double reach = 0.17 * high, middle = (left + right) / 2.0;
    const int side = (int)reach + 12, bare = (int)(0.40 * high);
    AmigaImage t;
    if (high <= im->h || !blank(&t, 2 * side + im->w, high + 10)) return 0;
    const double axis = side + middle;
    dice = seed;
    int part = im->h / 3;
    for (int y = 0; y < high; y++) {                       /* y: up from the ground */
        int to = t.h - 1 - y;
        if (y < im->h) {
            memcpy(t.px + (size_t)to * t.w + side, im->px + (size_t)(im->h - 1 - y) * im->w, (size_t)im->w * sizeof *t.px);
            continue;
        }
        int up = y - im->h, from = up / part & 1 ? part - 1 - up % part : up % part;   /* there and back: no seam */
        double wide = trunk * (1 - 0.93 * pow((double)up / (high - im->h), 1.25));
        for (int x = (int)(axis - wide / 2); x <= (int)(axis + wide / 2); x++) {
            double u = (x + 0.5 - axis) / (wide < 1 ? 1 : wide) + 0.5;
            int sx = left + (int)(u * trunk);
            if (sx < left || sx >= right) continue;
            u32 p = im->px[(size_t)from * im->w + sx];
            if (p) t.px[to * t.w + x] = p;
        }
    }
    /* the branches, from below upwards, so that the upper ones lie over the lower */
    const u32 GREEN[4] = { shade(pal[6], 0.55), shade(pal[6], 0.8), shade(pal[6], 1.05), shade(pal[9], 0.88) };
    const double step = high / 125.0;
    double lean[2] = { 1, 1 };
    for (double y = bare * 0.62; y < high + 4; y += step * (0.6 + 0.6 * chance())) {
        double f = (y - bare) / (high - bare);
        for (int d = 0; d < 2; d++) {
            if (f < 0.05 && chance() < 0.45 - 1.6 * f) continue;   /* fewer and fewer below the crown */
            lean[d] += (0.6 + 0.65 * chance() - lean[d]) * 0.45;   /* branches of a height are about as long */
            double r = f < 0 ? reach * (0.34 + 0.7 * f) : reach * pow(1 - (f > 1 ? 1 : f), 0.8) * (f < 0.27 ? 0.36 + f * 2.4 : 1);
            double len = r * lean[d] + 2.5, fat = (f < 0 ? 0.5 : 1) * (1.6 + 0.085 * len) * high / 400;
            double rise = 0.10 + 0.10 * chance(), sink = 0.42 + 0.25 * chance();
            for (double s = 0; s < len; s += 0.5) {
                double u = s / len, cy = y + len * (rise * u - sink * u * u), h = fat * (1 - 0.75 * u) + 0.6;
                int x = (int)(axis + (d ? s : -s));
                for (int j = (int)-h - 1; j <= (int)(h * 0.6) + 1; j++) {
                    double e = j < 0 ? -j / h : j / (h * 0.6);
                    if (e > 1 || chance() < 0.12 + 0.55 * e * e) continue;       /* needles, not a surface */
                    int to = t.h - 1 - (int)(cy + j);
                    if (x < 0 || x >= t.w || to < 0 || to >= t.h) continue;
                    double light = 0.55 + 0.45 * j / h + (d ? -0.12 : 0.1) + 0.5 * (chance() - 0.5);
                    if (s < trunk * 0.4 && f < 0.75 && chance() < 0.45) continue;   /* the trunk shows through */
                    t.px[to * t.w + x] = GREEN[light < 0.25 ? 0 : light < 0.55 ? 1 : light < 0.85 ? 2 : 3];
                }
            }
        }
    }
    t.hx = side + im->hx;
    t.hy = t.h - (im->h - im->hy);
    drop(im);
    *im = t;
    return trunk;
}

static bool column_empty(const AmigaImage *im, int x)
{
    for (int y = 0; y < im->h; y++)
        if (im->px[y * im->w + x]) return false;
    return true;
}

/* The pictures of the horizon side by side: a ring. */
static void make_horizon(File a, const u32 *pal, int sky)
{
    AmigaImage m[4];
    int from[4], width[4], n = 0, w = 0, h = 0;
    for (int k = 0; k < 4; k++) {
        char name[5] = { 'm', 't', 'n', (char)('0' + k), 0 };
        if (!picture(a, name, pal, sky, &m[n])) continue;
        int x0 = 0, x1 = m[n].w;
        while (x0 < x1 && column_empty(&m[n], x0)) x0++;
        while (x1 > x0 && column_empty(&m[n], x1 - 1)) x1--;
        if (x0 == x1) { drop(&m[n]); continue; }
        from[n] = x0;
        width[n] = x1 - x0;
        w += width[n] + (m[n].w < 160 ? 40 : 0);           /* single hills: room between them */
        if (m[n].h > h) h = m[n].h;
        n++;
    }
    if (n && blank(&horizon, w, h))
        for (int k = 0, x = 0; k < n; x += width[k] + (m[k].w < 160 ? 40 : 0), k++)
            for (int y = 0; y < m[k].h; y++)
                memcpy(horizon.px + (size_t)(h - m[k].h + y) * w + x, m[k].px + (size_t)y * m[k].w + from[k],
                       (size_t)width[k] * sizeof *horizon.px);
    for (int k = 0; k < n; k++) drop(&m[k]);
}

/* ---- signs: drawn in half of their own units */

static void box(AmigaImage *im, double x0, double y0, double x1, double y1, u32 c)
{
    for (int y = (int)y0; y < (int)y1; y++)
        for (int x = (int)x0; x < (int)x1; x++)
            if (x >= 0 && x < im->w && y >= 0 && y < im->h) im->px[y * im->w + x] = 0xFF000000u | c;
}

static void stroke(AmigaImage *im, double x0, double y0, double x1, double y1, u32 c)
{
    const double R = 2.2, dx = x1 - x0, dy = y1 - y0, len = dx * dx + dy * dy;
    int xa = (int)(SDL_min(x0, x1) - R), xb = (int)(SDL_max(x0, x1) + R + 1);
    int ya = (int)(SDL_min(y0, y1) - R), yb = (int)(SDL_max(y0, y1) + R + 1);
    for (int y = SDL_max(ya, 0); y <= yb && y < im->h; y++)
        for (int x = SDL_max(xa, 0); x <= xb && x < im->w; x++) {
            double t = len > 0 ? ((x - x0) * dx + (y - y0) * dy) / len : 0;
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            double ex = x - x0 - t * dx, ey = y - y0 - t * dy;
            if (ex * ex + ey * ey <= R * R) im->px[y * im->w + x] = 0xFF000000u | c;
        }
}

static void make_signs(File s, File font, const u32 *pal)
{
    const u8 *v = font.p;
    u32 glyph[65] = { 0 };                                 /* where each character's strokes begin, and the end */
    if (!s.p || s.n < 40) return;
    u32 at = 4;
    for (int c = 0; c < 64; c++, at += 4)
        for (glyph[c] = at; at + 4 <= font.n && v[at] != 0xFF; ) at += 4;
    for (int k = 0; k < SIGNS; k++) {
        u32 o = be16(s.p + 2 * k);
        if (!o || o + 21 > s.n) continue;
        const u8 *r = s.p + o;
        int w = be16(r), h = be16(r + 2), step = be16(r + 4), line = be16(r + 6), post = be16(r + 18);
        int mx = be16(r + 14), my = be16(r + 16);
        if (w < 40 || w > 1000 || h < 20 || h > 600 || post > 400 || !blank(&sign[k], w / 2, (h + post) / 2)) continue;
        AmigaImage *im = &sign[k];
        u32 text = pal[be16(r + 8) & 31], board = pal[be16(r + 10) & 31], grey = pal[26];
        box(im, w * 0.04, h / 2.0, w * 0.04 + 8, im->h, grey);
        box(im, w * 0.46 - 8, h / 2.0, w * 0.46, im->h, grey);
        box(im, 0, 0, w / 2.0, h / 2.0, text);
        box(im, 2, 2, w / 2.0 - 2, h / 2.0 - 2, board);
        im->hx = im->w / 2;
        im->hy = im->h - 1;
        for (u32 p = o + 20, n = 0, x = (u32)mx, y = (u32)my; p < s.n && n < 64; p++, n++) {
            u8 c = s.p[p];
            if (c == 10) { x = (u32)mx; y += (u32)line; continue; }
            if (c < 10 || c >= 0x80) break;
            for (u32 q = c >= 0x20 && c < 0x60 ? glyph[c - 0x20] : (u32)font.n; q + 4 <= font.n && v[q] != 0xFF; q += 4)
                stroke(im, (x + v[q]) / 2.0, (y + v[q + 1]) / 2.0, (x + v[q + 2]) / 2.0, (y + v[q + 3]) / 2.0, text);
            x += (u32)step;
        }
    }
}

/* ---- what stands where */

static void place(const u8 *img, u32 seed)
{
    int density = 0x20, line = img[T_NO_MOUNTAIN] ? 0 : 1;
    float up = (float)line;
    memset(what, 0, sizeof what);
    memset(placed, 0, sizeof placed);
#define RANDOM (seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5, seed >> 8 & 0xFF)
    for (int u = 0; u < units; u++) {
        int type = 0xFF, side = -1;
        if (u <= 70) {
            type = img[T_FIRST_TYPE + u];
            side = (s8)img[T_FIRST_SIDE + u];
        } else {
            u8 code = img[T_RECORDS + (img[T_STREAM + u - 69] & 0x7F) * 4 + 3];
            if (code == 0x1A) density = (density + 0x10) & 0xFF;
            if (code == 0x1B) density = (density - 0x10) & 0xFF;
            if ((int)RANDOM < density) {
                int r = RANDOM & 15;
                if (r != 15 && r != 7) {
                    side = r - 7;
                    do type = RANDOM & 7; while (type >= 6);
                    type = thing[type].px ? type * 5 : 0xFF;    /* a scenery without this one: the place stays empty */
                }
            }
        }
        if (type != 0xFF && u + first < 0x10000) {         /* only on open land, and not in the water */
            if (course_side((u16)(first + u), side) != SIDE_OPEN || course_tunnel((u16)(first + u))) type = 0xFF;
            for (int z = 0; z < 10 && side > 0 && le16(img + T_ZONES + 8 * z); z++)
                if (u + 29 >= le16(img + T_ZONES + 8 * z) && u + 29 <= le16(img + T_ZONES + 8 * z + 2)) type = 0xFF;
        }
        if (u >= 68) {
            u8 code = img[T_RECORDS + (img[T_STREAM + u - 68] & 0x7F) * 4 + 3];
            if (code >= 0x1C && code <= 0x2F) {
                type = (code - 0x16) * 5;
                side = (s8)img[T_PLACED_SIDE + code - 0x1C];
                placed[u] = true;
            }
        }
        if (type != 0xFF && u < units - 12) {
            int t = type / 5;
            if (t < THINGS && thing[t].px) {
                what[u] = (u8)(t + 1);
                where[u] = (s8)(side < 0 ? side - 2 : side + 2);
            } else if (t >= 6 && t - 6 < SIGNS && (sign[t - 6].px || sign[0].px)) {
                what[u] = (u8)(THINGS + (sign[t - 6].px ? t - 6 : 0) + 1);
                where[u] = (s8)side;
            }
        }
        if (img[T_RECORDS + (img[T_STREAM + u] & 0x7F) * 4 + 3] == 0x19) line ^= 1;
        up += line ? 1 / 25.0f : -1 / 25.0f;
        up = up < 0 ? 0 : up > 1 ? 1 : up;
        skyline[u] = up;
    }
    for (int u = 0; u < units; u++)                        /* nothing in front of a sign or a building */
        for (int k = 1; k <= 16 && what[u] && placed[u] && k <= u; k++)
            if (what[u - k] && !placed[u - k] && (where[u - k] < 0) == (where[u] < 0)) what[u - k] = 0;
#undef RANDOM
}

static void make_kinds(void)
{
    for (int k = 0; k < THINGS + SIGNS; k++) {
        const AmigaImage *im = k < THINGS ? &thing[k] : &sign[k - THINGS];
        Scenery *s = &kind[k];
        memset(s, 0, sizeof *s);
        if (!im->px) continue;
        s->img = im;
        s->size = k < THINGS ? 1 / SPR_REF : 2 / 512.0;
        if (k < 2) continue;                               /* bushes */
        s->solid = 0.1;                                    /* a tree's trunk */
        if (k < THINGS && giant[k] > 0) {
            s->solid = 0.55 * giant[k] * s->size;
        } else if (k >= 6) {
            s->solid = 0.45 * im->w * s->size;
            s->solid_at = (im->w / 2.0 - im->hx) * s->size;
        }
    }
}

void scenery_stage_none(void)
{
    for (int k = 0; k < THINGS; k++) { drop(&thing[k]); giant[k] = 0; }
    for (int k = 0; k < SIGNS; k++) drop(&sign[k]);
    drop(&horizon);
    loaded = false;
}

void scenery_stage_begin(int course, int stage, const u8 *img, int length, u16 start)
{
    static const char *const PREFIX[5] = { "", "sc1", "rock", "euro", "ger" };
    static const char SIZE[6][4] = { "SM0", "SM1", "MD0", "MD1", "LG0", "LG1" };
    char name[48];
    scenery_stage_none();
    if (course < 1 || course > 4 || length > MAX_UNITS) return;
    const char *pre = PREFIX[course];
    SDL_snprintf(name, sizeof name, "roaddata%d", stage);
    File road = read_file(pre, name);
    if (road.n < 0x100) { free(road.p); return; }
    u32 pal[32];
    for (int k = 0; k < 32; k++) pal[k] = amiga_rgb(be16(road.p + 0xA6 + 2 * k));
    int sky = be16(road.p + 0x1A) & 31;
    name[0] = 0;
    for (size_t i = 0; i + 5 < road.n && !name[0]; i++)
        if (road.p[i] == 'f') {
            size_t n = 0;
            while (i + 1 + n < road.n && n < 30 && (SDL_isalnum(road.p[i + 1 + n]) || road.p[i + 1 + n] == '_')) n++;
            if (n && i + 1 + n + 4 <= road.n && !memcmp(road.p + i + 1 + n, ".shp", 4))
                SDL_snprintf(name, sizeof name, "%.*s.shp", (int)n, (const char *)road.p + i + 1);
        }
    free(road.p);
    File shapes = name[0] ? read_file(pre, name) : (File){ NULL, 0 };
    if (!shapes.p) return;
    for (int t = 0; t < THINGS; t++) {
        char key[5];
        if (t < 6) SDL_snprintf(key, sizeof key, "%s4", SIZE[t]);
        else SDL_snprintf(key, sizeof key, "HG%d4", t - 6);
        if (!picture(shapes, key, pal, -1, &thing[t])) continue;
        AmigaImage small;
        key[3] = '0';
        if (picture(shapes, key, pal, -1, &small)) {       /* as high from afar as it is near: a giant tree */
            if (small.h >= 90) giant[t] = grow_redwood(&thing[t], pal, 0x5EED1234u + (u32)t * 977u);
            drop(&small);
        }
    }
    make_horizon(shapes, pal, sky);
    free(shapes.p);
    SDL_snprintf(name, sizeof name, "vectorsigns%d", course == 1 && stage == 0 ? 1 : stage);
    File texts = read_file(pre, name), font = read_file(pre, "vectorfont");
    make_signs(texts, font, pal);
    free(texts.p);
    free(font.p);
    units = length;
    first = start;
    make_kinds();
    place(img, 0x1D2E3F4Au + (u32)(course * 16 + stage) * 0x9E3779B1u);
    loaded = true;
}

bool scenery_loaded(void) { return loaded; }

const Scenery *scenery_at(u16 pos)
{
    int u = (int)pos - first;
    if (!loaded || u < 0 || u >= units || !what[u]) return NULL;
    static Scenery s;                                      /* the drawing collects them on one thread */
    s = kind[what[u] - 1];
    s.dir = where[u] < 0 ? -1 : 1;
    s.out = SDL_abs(where[u]) / 8.0;
    if (what[u] > THINGS) {                                /* a sign's near post stays off the shoulder */
        double least = 0.35 + s.img->w * s.size / 2;
        if (s.out < least) s.out = least;
    }
    return &s;
}

const AmigaImage *scenery_horizon(void) { return loaded && horizon.px ? &horizon : NULL; }

float scenery_horizon_at(u16 pos)
{
    int u = (int)pos - first;
    return skyline[u < 0 ? 0 : u >= units ? units - 1 : u];
}

bool scenery_hit(u16 pos, double x, double road_right)
{
    const Scenery *s = scenery_at(pos);
    if (!s || s->solid <= 0) return false;
    double at = (s->dir < 0 ? -1 - s->out : road_right + s->out) + s->solid_at;
    return SDL_fabs(x - at) < s->solid + 0.12;
}
