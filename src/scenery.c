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

#include "amiga_opts.h"
#include "course.h"
#include "log_truck.h"
#include "td2_files.h"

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
static struct { AmigaImage im[2]; int model; } car[SCENERY_CARS];
static int cars;
/* From pics/road.shp: the petrol station, the signs of the passing lane (for the PC's signs, which have none); and the
 * banner over the last finish. */
enum { X_STATION = THINGS + SIGNS, X_BANNER, X_PASSING, X_LANE_ENDS, KINDS };
static AmigaImage extra[KINDS - X_STATION], sprayed[GRAFFITI];
static Scenery kind[KINDS];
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
    File f = { NULL, 0 };
    for (int place = 0; place < TD2_PLACES && !f.p; place++) {
        f.p = td2_amiga_file(place, dir, name, &f.n);
        f = unpack(f);                                     /* a damaged one: the next place's */
    }
    return f;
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

/* The finish of the last stage in the same units: two posts at the road's edges and a board, the word in strokes. */
static void make_banner(const u32 *pal)
{
    static const s16 LINE[][4] = {
        {0,40,170,40},{0,40,0,290},{0,155,130,155}, {245,40,460,40},{350,40,350,290},{245,290,460,290},
        {520,290,520,40},{520,40,685,290},{685,290,685,40}, {745,40,970,40},{850,40,850,290},{745,290,970,290},
        {1200,40,1050,40},{1050,40,1050,165},{1050,165,1200,165},{1200,165,1200,290},{1200,290,1050,290},
        {1270,40,1270,290},{1270,165,1415,165},{1415,40,1415,290} };
    AmigaImage *im = &extra[X_BANNER - X_STATION];
    if (!blank(im, 520, 200)) return;
    u32 board = pal[24], text = pal[0];
    box(im, 0, 60, 8, 200, board);
    box(im, 512, 60, 520, 200, board);
    box(im, 0, 0, 520, 68, board);
    for (size_t k = 0; k < sizeof LINE / sizeof *LINE; k++)
        for (int d = -1; d <= 1; d++)                      /* thick strokes */
            stroke(im, 48 + d + LINE[k][0] * 0.3, 2 + LINE[k][1] * 0.19, 48 + d + LINE[k][2] * 0.3, 2 + LINE[k][3] * 0.19, text);
    im->hx = 260;
    im->hy = 199;
}

/* The station of the second largest size: the largest lacks its right end. Its wall goes on to the right, up to the door,
 * which only the next smaller picture has. ENH: there the picture ends at the door's edge; behind it comes some more wall,
 * and the roof stands out beyond the wall. */
static void make_station(File f, const u32 *pal)
{
    AmigaImage a, b, *im = &extra[X_STATION - X_STATION];
    if (!picture(f, "gst3", pal, -1, &a)) return;
    if (picture(f, "gst2", pal, -1, &b)) {
        enum { WALL = 14, EAVES = 7, ROOF = 11 };          /* columns behind the door, of the roof alone; the roof's rows */
        const double by = (double)a.hy / b.hy;
        int house = (int)(b.w * by) + WALL, w = house + EAVES, from = a.w - 1;
        if (w > a.w && blank(im, w, a.h)) {
            for (int y = 0; y < a.h; y++)
                for (int x = 0; x < w; x++) {
                    int bx = (int)((x + 0.5) / by), v = (int)((y + 0.5 - a.hy) / by + b.hy);
                    u32 c = a.px[y * a.w + (x < from ? x : from)];
                    if (bx >= 88 && bx < b.w && v >= 14 && v < b.h && y < a.h - 2 && x >= from) c = b.px[v * b.w + bx];
                    im->px[y * w + x] = x < house || y < ROOF ? c : 0;
                }
            im->hx = a.hx;
            im->hy = a.hy;
        }
        drop(&b);
    }
    if (im->px) drop(&a);
    else *im = a;
}

/* A sign on its pole */
static void make_road_sign(File f, const char *name, const u32 *pal, AmigaImage *im)
{
    AmigaImage s;
    if (!picture(f, name, pal, -1, &s)) return;
    if (blank(im, s.w, s.h + 26)) {
        box(im, s.w / 2 - 1, s.h / 2, s.w / 2 + 1, im->h, 0x888888);
        for (int k = 0; k < s.w * s.h; k++) if (s.px[k]) im->px[k] = s.px[k];
        im->hx = s.w / 2;
        im->hy = im->h - 1;
    }
    drop(&s);
}

/* ---- what stands where */

static void put(int u, int k, int side)
{
    if (u < 0 || u >= units || !kind[k].img) return;
    what[u] = (u8)(k + 1);
    where[u] = (s8)side;
    placed[u] = true;
}

/* The station 12 units before the finish; on the last stage the banner over the road as well. */
static void place_finish(const u8 *img, int finish, bool last)
{
    for (int u = 0; u < finish; u++) {
        u8 code = img[T_RECORDS + (img[T_STREAM + u] & 0x7F) * 4 + 3];
        if ((code != 8 && code != 9) || amiga.signs) continue;
        put(u, code == 8 ? X_PASSING : X_LANE_ENDS, 1);
        put(u + 1, code == 8 ? X_PASSING : X_LANE_ENDS, -1);
    }
    if (kind[X_STATION].img)
        for (int u = finish - 45; u < finish + 12; u++) if (where[u] >= 0) what[u] = 0;
    put(finish - 12, X_STATION, 8);
    if (last) put(finish - 21, X_BANNER, 0);
}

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
    for (int k = 0; k < KINDS; k++) {
        const AmigaImage *im = k < THINGS ? &thing[k] : k < X_STATION ? &sign[k - THINGS] : &extra[k - X_STATION];
        Scenery *s = &kind[k];
        memset(s, 0, sizeof *s);
        if (!im->px) continue;
        s->img = im;
        s->size = k < THINGS ? 1 / SPR_REF : 2 / 512.0;
        if (k >= X_STATION) {
            if (k == X_STATION) {
                s->size = 1 / 90.0;
                s->solid = (im->w - 26) / 2.0 * s->size;   /* the pumps and the house, not the concrete before them */
                s->solid_at = ((im->w + 26) / 2.0 - im->hx) * s->size;
            }
            if (k >= X_PASSING) s->size = 1 / 140.0;
            continue;
        }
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

/* The cars of all the sceneries: their files are named after California's cars, but in the others they hold others. Each
 * drives as this game's car of about its size. More of them come from other paint: the body's colours, in the shade of
 * each, but not where the lamps, plates and people are. */
enum { RED, BLUE, PALE };                  /* the paint of the original */
typedef struct { s16 x0, y0, x1, y1; } Keep;
static const struct { const char *course[2], *file[2]; int type, paint; Keep keep[2][3]; u32 colour[4]; } MODEL[] = {
    { { "rock", "euro" }, { "truck.shp", "truck.shp" }, 0, RED, { { { 0 } } }, { 0 } },                      /* a lorry with logs */
    { { "euro", NULL }, { "mercedes.shp", NULL }, 0, RED, { { { 8, 5, 71, 18 } } },                   /* a cattle lorry */
      { 0, 0x2F62C8, 0x2E8A4A } },
    { { "rock", "sc1" }, { "van.shp", "van.shp" }, 2, PALE, { { { 0, 34, 95, 43 }, { 0, 50, 95, 64 } },
      { { 0, 26, 11, 40 }, { 79, 26, 95, 40 }, { 53, 35, 71, 43 } } }, { 0, 0x3A66B8, 0xE8BC2C, 0xB83A30 } },
    { { "euro", "ger" }, { "van.shp", "truck.shp" }, 3, RED, { { { 15, 2, 56, 11 } }, { { 18, 2, 50, 11 }, { 3, 19, 15, 27 }, { 57, 19, 70, 27 } } },
      { 0, 0xF0C020, 0x58A8E0, 0x3C9A50 } },                                                /* a Beetle */
    { { "rock", "sc1" }, { "mercedes.shp", "mercedes.shp" }, 3, RED, { { { 0 } }, { { 0, 18, 79, 24 } } },
      { 0, 0xDCCB9C, 0xB4B8C4, 0x2C4C8C } },
    { { "rock", "sc1" }, { "thunderbird.shp", "thunderbird.shp" }, 1, BLUE, { { { 0 } } }, { 0, 0xD82820, 0x505864, 0xE0A020 } },
    { { "euro", "ger" }, { "thunderbird.shp", "mercedes.shp" }, 4, PALE, { { { 0, 23, 79, 44 }, { 14, 2, 64, 11 } }, { { 0, 26, 79, 44 }, { 14, 2, 64, 11 } } },
      { 0, 0x2C7A54, 0xA02838, 0xE0D8B8 } },                                                /* a Saab */
};
#define MODELS ((int)SDL_arraysize(MODEL))

/* How bright a colour of the paint is, 0: none of it. */
static double paint_shade(int paint, u32 c)
{
    static const struct { u32 c; double f; } SHADE[3][5] = {
        { { 0xFF6666, 1.3 }, { 0xDD3322, 1 }, { 0xDD0000, 0.95 }, { 0xBB3322, 0.8 }, { 0x882211, 0.58 } },
        { { 0x0000FF, 1 }, { 0x0000BB, 0.75 }, { 0x000099, 0.6 } },
        { { 0xFFFFFF, 1.12 }, { 0xCCCCDD, 0.95 }, { 0xAAAABB, 0.82 }, { 0x888899, 0.66 } },
    };
    for (int i = 0; i < 5; i++)
        if (SHADE[paint][i].f > 0 && (c & 0xFFFFFF) == SHADE[paint][i].c) return SHADE[paint][i].f;
    return 0;
}

static void repaint(AmigaImage *im, int m, int back, u32 colour)
{
    for (int y = 0; y < im->h; y++)
        for (int x = 0; x < im->w; x++) {
            u32 *p = &im->px[y * im->w + x], c = 0xFF000000;
            double f = *p >> 24 ? paint_shade(MODEL[m].paint, *p) : 0;
            for (int k = 0; k < 3 && f > 0; k++) {
                const Keep *r = &MODEL[m].keep[back][k];
                if (r->x1 && x >= r->x0 && x <= r->x1 && y >= r->y0 && y <= r->y1) f = 0;
            }
            if (f <= 0) continue;
            for (int s = 0; s < 24; s += 8) {
                double v = colour >> s & 255;
                v = f > 1 ? v + (255 - v) * (f - 1) : v * f;
                c |= (u32)(v + 0.5) << s;
            }
            *p = c;
        }
}

/* The lorry with logs: the original has its back only in a small size, for afar. This one can be overtaken. */
static void log_truck_back(AmigaImage im[2])
{
    AmigaImage t;
    if (!blank(&t, LOG_TRUCK_W, LOG_TRUCK_H)) return;
    for (int i = 0; i < t.w * t.h; i++) {
        char c = LOG_TRUCK[i / t.w][i % t.w];
        t.px[i] = c == '.' ? 0 : 0xFF000000u | LOG_TRUCK_RGB[strchr(LOG_TRUCK_CHARS, c) - LOG_TRUCK_CHARS];
    }
    t.hx = t.w / 2;
    t.hy = t.h - (im[0].h - im[0].hy);                     /* its wheels where the front has them */
    drop(&im[1]);
    im[1] = t;
}

static bool load_car(File f, const u32 *pal, AmigaImage im[2])
{
    bool ok[2] = { false, false };
    for (int back = 0; back < 2; back++)
        for (int size = 7; size >= 0 && !ok[back]; size--) {
            char key[5];
            SDL_snprintf(key, sizeof key, "%ccr%d", back ? 'r' : 'f', size);
            ok[back] = picture(f, key, pal, -1, &im[back]);
        }
    if (!ok[0] || !ok[1]) { drop(&im[0]); drop(&im[1]); return false; }
    return true;
}

static void load_cars(const u32 *pal, int models)
{
    for (int m = 0; m < MODELS; m++) {
        File f = { NULL, 0 };
        if (!(models >> m & 1)) continue;
        for (int i = 0; i < 2 && !f.p && MODEL[m].course[i]; i++) f = read_file(MODEL[m].course[i], MODEL[m].file[i]);
        for (int c = 0; f.p && c < 4 && (c == 0 || MODEL[m].colour[c]); c++) {
            if (!load_car(f, pal, car[cars].im)) break;
            if (m == SCENERY_LOG_TRUCK) log_truck_back(car[cars].im);
            if (c) for (int back = 0; back < 2; back++) repaint(&car[cars].im[back], m, back, MODEL[m].colour[c]);
            car[cars++].model = m;
        }
        free(f.p);
    }
}

/* The same cars in the PC version's archives, unpacked: u32 size, u16 count, 4 letters each, u32 offsets each,
 * little-endian. A picture is u16 width in bytes, height, s16 hot x, y, x, y, then 4 bytes: in the lower half which planes
 * each of the bitmaps that follow is for, up to a 0; in the upper half of the second the planes that are 1, in that of the
 * third which bitmaps are stored by columns. fcr7 is the front, rcr7 the back; fc7M and rc7M are 0 where the car is.
 * There is no lorry with logs. Other paint: two colours for the two of the original. */
const u32 ega_rgb[16] = { 0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
                          0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF };
static const struct { const char *file[2]; Keep keep[2][3]; u8 paint[4][2]; } PC_MODEL[] = {
    { { NULL }, { { { 0 } } }, { { 0 } } },
    { { "EC_CAR3.PES", NULL }, { { { 0 } } }, { { 12, 4 }, { 9, 1 }, { 10, 2 } } },
    { { "TDS2CAR3.PES", "CCCCAR3.PES" }, { { { 0, 34, 95, 43 }, { 0, 50, 95, 64 }, { 24, 5, 72, 19 } },
      { { 0, 26, 11, 40 }, { 79, 26, 95, 40 }, { 53, 35, 71, 43 } } }, { { 15, 7 }, { 9, 1 }, { 14, 6 }, { 12, 4 } } },
    { { "EC_CAR1.PES", NULL }, { { { 0 } } }, { { 12, 4 }, { 14, 6 }, { 11, 3 }, { 10, 2 } } },
    { { "TDS2CAR1.PES", "CCCCAR1.PES" }, { { { 45, 5, 60, 12 } }, { { 0, 18, 79, 24 } } }, { { 12, 4 }, { 14, 6 }, { 7, 8 }, { 9, 1 } } },
    { { "TDS2CAR2.PES", "CCCCAR2.PES" }, { { { 0 } } }, { { 9, 1 }, { 12, 4 }, { 7, 8 }, { 14, 6 } } },
    { { "EC_CAR2.PES", NULL }, { { { 0, 24, 79, 44 }, { 19, 4, 58, 12 } }, { { 0, 26, 79, 44 } } }, { { 7, 7 }, { 2, 2 }, { 4, 4 }, { 15, 15 } } },
};
SDL_COMPILE_TIME_ASSERT(pc_models, SDL_arraysize(PC_MODEL) == SDL_arraysize(MODEL));

/* The colour numbers of a picture in idx (w x h of them, free it); im gets all but the pixels. */
static u8 *pc_picture(const u8 *a, size_t size, const char *name, AmigaImage *im)
{
    const u32 n = size < 6 ? 0 : le16(a + 4), data = 6 + 8 * n;
    if (data > size) return NULL;
    for (u32 i = 0; i < n; i++) {
        if (memcmp(a + 6 + 4 * i, name, 4)) continue;
        const u8 *o = a + 6 + 4 * n + 4 * i;
        const size_t off = data + (size_t)(le16(o) | (u32)le16(o + 2) << 16);
        if (off + 16 > size) return NULL;
        const u8 *s = a + off, *pm = s + 12, *bits = s + 16, *end = a + size;
        const int wb = le16(s), h = le16(s + 2);
        if (wb < 1 || wb > 40 || h < 1 || h > 200) return NULL;
        *im = (AmigaImage){ .w = wb * 8, .h = h, .hx = (s16)le16(s + 4), .hy = (s16)le16(s + 6) };
        u8 *idx = malloc((size_t)im->w * h);
        if (!idx) return NULL;
        memset(idx, pm[1] >> 4, (size_t)im->w * h);
        for (int m = 0; m < 4 && pm[m] & 15 && bits + wb * h <= end; m++, bits += wb * h)
            for (int y = 0; y < h; y++)
                for (int x = 0; x < im->w; x++)
                    if (bits[pm[2] >> 4 >> m & 1 ? (x >> 3) * h + y : y * wb + (x >> 3)] & (0x80 >> (x & 7)))
                        idx[y * im->w + x] |= pm[m] & 15;
        return idx;
    }
    return NULL;
}

static bool pc_car(const u8 *a, size_t size, int m, int paint, bool back, AmigaImage *out)
{
    AmigaImage im = { 0 }, hole = { 0 };
    u8 *idx = pc_picture(a, size, back ? "rcr7" : "fcr7", &im), *mask = pc_picture(a, size, back ? "rc7M" : "fc7M", &hole);
    bool ok = idx && mask && blank(out, im.w, im.h);
    if (ok) { out->hx = im.hx; out->hy = im.hy; }
    for (int k = 0; ok && k < im.w * im.h; k++) {
        const int x = k % im.w, y = k / im.w, mx = x - im.hx + hole.hx, my = y - im.hy + hole.hy;
        if (mx < 0 || mx >= hole.w || my < 0 || my >= hole.h || mask[my * hole.w + mx]) continue;
        int c = idx[k];
        bool keep = false;
        for (int i = 0; i < 3; i++) {
            const Keep *r = &PC_MODEL[m].keep[back][i];
            if (r->x1 && x >= r->x0 && x <= r->x1 && y >= r->y0 && y <= r->y1) keep = true;
        }
        for (int i = 0; i < 2 && !keep; i++)
            if (idx[k] == PC_MODEL[m].paint[0][i]) c = PC_MODEL[m].paint[paint][i];
        out->px[k] = 0xFF000000u | ega_rgb[c];
    }
    free(idx);
    free(mask);
    return ok;
}

static void load_pc_cars(int models)
{
    for (int m = 0; m < MODELS; m++) {
        u8 *a = NULL;
        size_t size = 0;
        if (!(models >> m & 1)) continue;
        for (int i = 0; i < 2 && !a && PC_MODEL[m].file[i]; i++) a = course_td2_file(PC_MODEL[m].file[i], &size);
        for (int c = 0; a && c < 4 && PC_MODEL[m].paint[c][0]; c++) {
            AmigaImage *im = car[cars].im;
            if (!pc_car(a, size, m, c, false, &im[0]) || !pc_car(a, size, m, c, true, &im[1])) {
                drop(&im[0]);
                drop(&im[1]);
                break;
            }
            car[cars++].model = m;
        }
        SDL_free(a);
    }
}

void scenery_mountain_cars(void)
{
    const int models = 1 << SCENERY_LOG_TRUCK | 1 << SCENERY_VAN | 1 << SCENERY_MERCEDES;
    if (!amiga.vehicles) { load_pc_cars(models); return; }
    File road = read_file("rock", "roaddata0");            /* the colours */
    u32 pal[32];
    for (int k = 0; k < 32 && road.n >= 0x100; k++) pal[k] = amiga_rgb(be16(road.p + 0xA6 + 2 * k));
    if (road.n >= 0x100) load_cars(pal, models);
    free(road.p);
}

static AmigaImage officer[OFFICER_PICS];
static const char *const WAVE[OFFICER_PICS] = { "cp7c", "cp7a", "cp7b", "cp7d" };

static void load_pc_officer(void)
{
    size_t size = 0;
    u8 *a = course_td2_file("COP.PES", &size);
    for (int i = 0; a && i < OFFICER_PICS; i++) {          /* the mask has the same name in small letters */
        char key[5] = { 'C', 'P', WAVE[i][2], WAVE[i][3], 0 };
        AmigaImage im = { 0 }, hole = { 0 };
        u8 *idx = pc_picture(a, size, key, &im), *mask = pc_picture(a, size, WAVE[i], &hole);
        if (idx && mask && hole.w == im.w && hole.h == im.h && blank(&officer[i], im.w, im.h)) {
            officer[i].hx = im.hx;
            officer[i].hy = im.hy - 1;
            for (int k = 0; k < im.w * im.h; k++)
                if (!mask[k] || idx[k]) officer[i].px[k] = 0xFF000000u | ega_rgb[idx[k]];
        }
        free(idx);
        free(mask);
    }
    SDL_free(a);
}

const AmigaImage *scenery_officer(int i) { return officer[i].px ? &officer[i] : NULL; }

int scenery_cars(void) { return cars; }
const AmigaImage *scenery_car(int n, bool back) { return &car[n].im[back]; }
int scenery_car_type(int n) { return MODEL[car[n].model].type; }
int scenery_car_model(int n) { return car[n].model; }

void scenery_stage_none(void)

{
    for (int k = 0; k < THINGS; k++) { drop(&thing[k]); giant[k] = 0; }
    for (int k = 0; k < SIGNS; k++) drop(&sign[k]);
    for (int k = 0; k < KINDS - X_STATION; k++) drop(&extra[k]);
    for (int k = 0; k < GRAFFITI; k++) drop(&sprayed[k]);
    drop(&horizon);
    for (int k = 0; k < OFFICER_PICS; k++) drop(&officer[k]);
    while (cars) { cars--; drop(&car[cars].im[0]); drop(&car[cars].im[1]); }
    loaded = false;
}

static bool load_graffiti(File f, const u32 *pal)
{
    static const char NAME[GRAFFITI][5] = { "grfD", "grfH", "grfL" };
    bool ok = f.p != NULL;
    for (int k = 0; k < GRAFFITI && ok; k++) ok = picture(f, NAME[k], pal, -1, &sprayed[k]);
    return ok;
}

const AmigaImage *scenery_graffiti(int k) { return loaded && sprayed[k].px ? &sprayed[k] : NULL; }

void scenery_stage_begin(int course, int stage, const u8 *img, int length, int finish, u16 start)
{
    static const char *const PREFIX[5] = { "", "sc1", "rock", "euro", "ger" };
    static const char SIZE[6][4] = { "SM0", "SM1", "MD0", "MD1", "LG0", "LG1" };
    char name[48];
    scenery_stage_none();
    if (course < 1 || course > 4 || length > MAX_UNITS) return;
    if (!amiga.vehicles) load_pc_cars(~0);
    load_pc_officer();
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
    for (int k = 0; horizon.px && k < horizon.w * horizon.h; k++) {        /* the sea there as it is beside the road */
        u32 c = horizon.px[k];
        if (c >> 24 && (c & 0xFF) > 0xD0 && (c >> 8 & 0xFF) < 0x40 && (c >> 16 & 0xFF) < 0x40) horizon.px[k] = 0xFF4C8CBC;
    }
    if (amiga.vehicles) load_cars(pal, ~0);
    if (!load_graffiti(shapes, pal)) {                     /* a scenery without them: those of another one */
        File other = read_file(pre, "redwood.shp");
        if (!other.p) other = read_file(pre, "treesmountain.shp");
        load_graffiti(other, pal);
        free(other.p);
    }
    free(shapes.p);
    File signs = read_path("pics", "road.shp");
    for (int i = 0; amiga.vehicles && signs.p && i < OFFICER_PICS; i++) {
        AmigaImage im;
        if (!picture(signs, WAVE[i], pal, -1, &im)) continue;
        drop(&officer[i]);
        officer[i] = im;
    }
    if (signs.p) {
        make_station(signs, pal);
        make_road_sign(signs, "pas4", pal, &extra[X_PASSING - X_STATION]);
        make_road_sign(signs, "mrg4", pal, &extra[X_LANE_ENDS - X_STATION]);
    }
    free(signs.p);
    bool last = course_is_last(stage);
    if (last) make_banner(pal);
    SDL_snprintf(name, sizeof name, "vectorsigns%d", course == 1 && stage == 0 ? 1 : stage);
    File texts = read_file(pre, name), font = read_file(pre, "vectorfont");
    make_signs(texts, font, pal);
    free(texts.p);
    free(font.p);
    units = length;
    first = start;
    make_kinds();
    place(img, 0x1D2E3F4Au + (u32)(course * 16 + stage) * 0x9E3779B1u);
    place_finish(img, finish, last);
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
    if (what[u] - 1 == X_BANNER) s.out = -1;               /* over the middle of the road */
    if (what[u] > THINGS && what[u] <= X_STATION) {                                /* a sign's near post stays off the shoulder */
        double least = 0.35 + s.img->w * s.size / 2;
        if (s.out < least) s.out = least;
    }
    if (s.dir > 0 && s.out >= 0 && course_width(pos) > 1) {                         /* no branches over a passing lane */
        double least = (s.img->hx + 1) * s.size;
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
