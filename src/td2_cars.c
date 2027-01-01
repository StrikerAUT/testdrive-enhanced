/* The cars of Test Drive II: see td2_cars.h.
 *
 * The PC version's archives (.PES, unpacked by course_td2_file) have this game's layout; a picture is
 *   u16 width in bytes, height, s16 hot x, hot y, x, y, u8[4] plane map, then the planes
 * where the low nibbles of the map say which colour bits each stored plane sets, the upper nibble of its byte 1 is set all
 * over and that of byte 2 marks the planes stored by columns. The colours are the EGA's own 16; this game has its own order.
 * The Amiga version's archives are the same, big-endian, with a map of eight bytes (byte 1: set all over, 2..: the planes).
 * The car's record (.BIN) is 847 bytes, little-endian:
 *   0x00 u8 gears         0x02 u16 rpm at which the engine blows, 0x04 red line, 0x06 / 0x08 shift up / down
 *   0x0C u32 grip         0x12 u16[7] ratios, as in this game     0x20 u16[16][2] the knob by gear, then by place in the
 *   gate (column * 3 + row), from the gate's picture              0x69 u8[9] the gear by the stick's direction
 *   0x60 u8[9] the place in the gate by the stick's direction
 *   0x73 u8[81] torque per 125 rpm      0xD3 u8[61][2] the mark on the wheel     0x14D 2: a digital speedometer
 *   0x175 u16[2] speedometer's pivot, 0x179 u8[104][2] its needle's tips per 2.5 mph, 0x249 / 0x24F the same for 125 rpm
 * all needles from the corner of the picture `inst`. The Amiga's (.b, 1670 bytes, big-endian) has the wheel's mark at 0x12,
 * the knob at 0x28, and from 0x2EC what this game's has from 0x16C, the needles' tips at 0x328 (mph) and 0x4D8 (64 rpm). */
#include "td2_cars.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "amiga_opts.h"
#include "amiga/abridge.h"
#include "course.h"
#include "own_cars.h"
#include "scenery.h"

#define W 320
#define H 200
#define SHOW_H 88                                 /* the showroom's picture; the data sheet is below */
#define PORSCHE_959 1                             /* their places in CAR */
#define RUF 6
#define CAMARO 7
#define MUSTANG 10
#define GTO 9
#define MIRROR_GLASS_Y 27                         /* the first row of the mirror's glass, 17 rows high */
#define GAS_PC_Y 85                               /* from the showroom to the petrol station */
#define GAS_AMIGA_Y 96

static const struct { const char *name, *pc, *amiga; bool turbo; } CAR[TD2_CARS] = {
    { "t2f40",  "F40",  "f40",      true  }, { "t2p959", "P959", "p959",  true  }, { "t2vett", "VETT", "vett", false },
    { "t2ross", "ROSS", "ross",     false }, { "t2coun", "COUN", "coun",  false }, { "t2lotu", "LOTU", "lotu", true  },
    { "t2ruf",  "RUF",  "ruf",      true  }, { "t2cama", "CAMA", "camo",  false }, { "t2dodg", "DODG", "dodge", false },
    { "t2goat", "GOAT", "gto",      false }, { "t2gt50", "GT50", "gt500", false }, { "t2stng", "STNG", "stingray", false },
};

/* This game's number for each of the EGA's colours (it has no light magenta, and no other black than 0). */
static const u8 EGA_TO_GAME[16] = { 0, 1, 2, 3, 4, 5, 10, 6, 9, 14, 11, 12, 13, 5, 7, 15 };

static int le(const u8 *p) { return p[0] | p[1] << 8; }
static int be(const u8 *p) { return p[0] << 8 | p[1]; }
static u32 rd32le(const u8 *p) { return (u32)le(p) | (u32)le(p + 2) << 16; }
static u32 rd32be(const u8 *p) { return (u32)be(p) << 16 | (u32)be(p + 2); }

const char *td2_car_name(int k) { return CAR[k].name; }

/* The car a file's or car's name begins with; *rest is what follows. */
static int find(const char *name, const char **rest)
{
    if (!SDL_strncasecmp(name, "cars/", 5)) name += 5;
    for (int k = 0; k < TD2_CARS; k++) {
        size_t n = strlen(CAR[k].name);
        if (SDL_strncasecmp(name, CAR[k].name, n)) continue;
        *rest = name + n;
        return k;
    }
    return -1;
}

int td2_car_index(const char *car)
{
    const char *rest;
    int k = find(car, &rest);
    return k >= 0 && (*rest == 0 || *rest == ' ') ? k : -1;   /* the PC's score table pads with blanks */
}

/* ---------------------------------------------------------------- reading */

typedef struct { u8 *p; size_t n; bool sdl; } File;

static void done(File *f)
{
    if (f->sdl) SDL_free(f->p); else free(f->p);
    f->p = NULL;
}

static File pc_archive(int k, const char *part)
{
    char name[24];
    snprintf(name, sizeof name, "%s%s.PES", CAR[k].pc, part);
    File f = { NULL, 0, true };
    f.p = course_td2_file(name, &f.n);
    return f;
}

static File pc_raw(int k, const char *ext)
{
    char name[24];
    snprintf(name, sizeof name, "%s.%s", CAR[k].pc, ext);
    File f = { NULL, 0, true };
    f.p = course_td2_raw(name, &f.n);
    return f;
}

static File am_file(int k, const char *part)
{
    char name[40];
    snprintf(name, sizeof name, "%s%s", CAR[k].amiga, part);
    File f = { NULL, 0, false };
    f.p = scenery_file("cars", name, &f.n);
    return f;
}

typedef struct { int w, h, hx, hy, x, y; u8 *px; } Pic;

/* A picture of an archive in colour numbers; px is NULL if it is not there or not sound. */
static Pic picture(File a, const char *name, bool amiga)
{
    Pic r = { 0 };
    int (*rd)(const u8 *) = amiga ? be : le;
    int count = a.p && a.n >= 6 ? rd(a.p + 4) : 0, head = amiga ? 20 : 16;
    size_t data = 6 + 8 * (size_t)count;
    if (data > a.n) return r;
    char key[5] = "    ";
    for (int i = 0; i < 4 && name[i]; i++) key[i] = name[i];
    for (int i = 0; i < count; i++) {
        const u8 *e = a.p + 6 + 4 * i;
        bool same = true;
        for (int c = 0; c < 4; c++) same &= e[c] == (u8)key[c] || (e[c] == 0 && key[c] == ' ');
        if (!same) continue;
        const u8 *o = a.p + 6 + 4 * count + 4 * i;
        size_t at = data + (amiga ? rd32be(o) : rd32le(o));
        if (at + (size_t)head > a.n) return r;
        const u8 *s = a.p + at, *map = s + 12, *bits = s + head, *end = a.p + a.n;
        int wb = rd(s), h = rd(s + 2);
        if (wb < 1 || wb > 80 || h < 1 || h > H) return r;
        r = (Pic){ wb * 8, h, (s16)rd(s + 4), (s16)rd(s + 6), (s16)rd(s + 8), (s16)rd(s + 10), malloc((size_t)wb * 8 * h) };
        if (!r.px) return r;
        memset(r.px, amiga ? map[1] : map[1] >> 4, (size_t)r.w * h);
        for (int m = 0; m < (amiga ? 6 : 4); m++, bits += wb * h) {
            int set = amiga ? map[2 + m] : map[m] & 15;
            bool columns = !amiga && (map[2] >> 4 >> m & 1);
            if (!set || bits + wb * h > end) break;
            for (int y = 0; y < h; y++)
                for (int x = 0; x < r.w; x++)
                    if (bits[columns ? (x >> 3) * h + y : y * wb + (x >> 3)] & (0x80 >> (x & 7))) r.px[y * r.w + x] |= (u8)set;
        }
        return r;
    }
    return r;
}

static Pic pc_pic(File a, const char *name) { return picture(a, name, false); }
static Pic am_pic(File a, const char *name) { return picture(a, name, true); }

/* The colours of a file's CMAP, 0RGB; those that it does not have stay. */
static void colours(File f, u16 *pal)
{
    for (size_t i = 0; f.p && i + 8 < f.n; i++) {
        if (memcmp(f.p + i, "CMAP", 4)) continue;
        const u8 *c = f.p + i + 8;
        for (int n = 0; n < 32 && c + 3 * n + 3 <= f.p + f.n; n++)
            pal[n] = (u16)((c[3 * n] >> 4) << 8 | (c[3 * n + 1] >> 4) << 4 | c[3 * n + 2] >> 4);
        return;
    }
}

/* The colour numbers of an ILBM of 320 x 200, or the upper part of a longer one. */
static bool ilbm_read(File f, u8 *out)
{
    memset(out, 0, W * H);
    if (!f.p || f.n < 12 || memcmp(f.p, "FORM", 4) || memcmp(f.p + 8, "ILBM", 4)) return false;
    int w = 0, h = 0, planes = 0, mask = 0, packed = 0;
    for (size_t p = 12; p + 8 <= f.n; ) {
        size_t len = rd32be(f.p + p + 4);
        const u8 *c = f.p + p + 8, *end = f.p + f.n;
        if (!memcmp(f.p + p, "BMHD", 4) && p + 8 + 20 <= f.n) {
            w = be(c); h = be(c + 2); planes = c[8]; mask = c[9] == 1; packed = c[10];
        } else if (!memcmp(f.p + p, "BODY", 4)) {
            int rb = (w + 15) / 16 * 2;
            u8 row[256];
            if (rb < 1 || rb > (int)sizeof row || planes < 1 || planes > 8) return false;
            for (int y = 0; y < h && y < H; y++)
                for (int k = 0; k < planes + mask; k++) {
                    int n = 0;
                    while (n < rb && c < end) {
                        if (!packed) { row[n++] = *c++; continue; }
                        int r = *c++;
                        if (r < 128) { for (r++; r > 0 && c < end; r--, c++) if (n < rb) row[n++] = *c; }
                        else if (r > 128 && c < end) { for (r = 257 - r; r > 0; r--) if (n < rb) row[n++] = *c; c++; }
                    }
                    if (n < rb) return y > 0;
                    if (k < planes)
                        for (int x = 0; x < w && x < W; x++) if (row[x >> 3] & (0x80 >> (x & 7))) out[y * W + x] |= (u8)(1 << k);
                }
            return true;
        }
        p += 8 + len + (len & 1);
    }
    return false;
}

/* ---------------------------------------------------------------- drawing: canvases of 320 x 200 colour numbers */

enum { COPY, OVER, AND, OR, XOR };                /* OVER: colour 0 is clear */

static void put(u8 *cv, const Pic *s, int x0, int y0, int op)
{
    for (int j = 0; s->px && j < s->h; j++)
        for (int i = 0; i < s->w; i++) {
            int x = x0 + i, y = y0 + j;
            u8 v = s->px[j * s->w + i];
            if (x < 0 || x >= W || y < 0 || y >= H) continue;
            u8 *d = &cv[y * W + x];
            switch (op) {
            case COPY: *d = v; break;
            case OVER: if (v) *d = v; break;
            case AND: *d &= v; break;
            case OR: *d |= v; break;
            default: *d ^= v; break;
            }
        }
}

static void put_free(u8 *cv, Pic s, int x0, int y0, int op) { put(cv, &s, x0, y0, op); free(s.px); }

/* A part of a canvas, its sides on whole `unit`s of columns. */
static Pic cut(const u8 *cv, int x, int y, int w, int h, int unit)
{
    int x1 = x + w, y1 = y + h;
    x = x < 0 ? 0 : x / unit * unit;
    x1 = x1 > W ? W : (x1 + unit - 1) / unit * unit;
    y = y < 0 ? 0 : y;
    y1 = y1 > H ? H : y1;
    Pic r = { .w = x1 - x, .h = y1 - y, .x = x, .y = y };
    if (r.w <= 0 || r.h <= 0 || !(r.px = malloc((size_t)r.w * r.h))) { r.w = r.h = 0; return r; }
    for (int j = 0; j < r.h; j++) memcpy(r.px + j * r.w, cv + (y + j) * W + x, (size_t)r.w);
    return r;
}

static Pic game_colours(Pic s)
{
    for (int i = 0; s.px && i < s.w * s.h; i++) s.px[i] = EGA_TO_GAME[s.px[i] & 15];
    return s;
}

/* ---------------------------------------------------------------- writing */

typedef struct { u8 *p; size_t n, cap; bool failed; } Out;

static void add(Out *o, const void *d, size_t n)
{
    if (o->n + n > o->cap) {
        size_t cap = (o->n + n) * 2 + 1024;
        u8 *more = o->failed ? NULL : realloc(o->p, cap);
        if (!more) { o->failed = true; return; }
        o->p = more;
        o->cap = cap;
    }
    if (d) memcpy(o->p + o->n, d, n); else memset(o->p + o->n, 0, n);
    o->n += n;
}

static void add16(Out *o, int v, bool big)
{
    u8 b[2] = { (u8)(big ? v >> 8 : v), (u8)(big ? v : v >> 8) };
    add(o, b, 2);
}

static void add32(Out *o, u32 v, bool big)
{
    add16(o, (int)(big ? v >> 16 : v & 0xFFFF), big);
    add16(o, (int)(big ? v & 0xFFFF : v >> 16), big);
}

static void add_plane(Out *o, const Pic *s, int bit)
{
    for (int y = 0; y < s->h; y++)
        for (int x = 0; x < s->w; x += 8) {
            u8 b = 0;
            for (int i = 0; i < 8; i++) b = (u8)(b << 1 | (s->px[y * s->w + x + i] >> bit & 1));
            add(o, &b, 1);
        }
}

typedef struct { char name[5]; size_t at; } Item;
typedef struct { Item item[64]; int n; Out data; bool amiga; } Archive;

/* Adds a picture and frees it. A PC picture that is a mask for the road's buffer has one plane for all three. */
static void add_pic_as(Archive *a, const char *name, Pic s, bool road_mask)
{
    if (!s.px || a->n == (int)SDL_arraysize(a->item)) { free(s.px); a->data.failed = true; return; }
    Item *it = &a->item[a->n++];
    snprintf(it->name, sizeof it->name, "%-4.4s", name);
    it->at = a->data.n;
    const int head[6] = { s.w / 8, s.h, s.hx, s.hy, s.x, s.y };
    for (int i = 0; i < 6; i++) add16(&a->data, head[i], a->amiga);
    if (a->amiga) {
        add16(&a->data, 5, true);
        add16(&a->data, s.w / 8 * s.h, true);
        for (int p = 0; p < 5; p++) add_plane(&a->data, &s, p);
    } else if (road_mask) {
        add(&a->data, "\x87\0\0\0", 4);
        add_plane(&a->data, &s, 0);
    } else {
        /* As small as the original's, whose memory they share: a plane that is clear or set all over is only named in the
         * map (the upper nibbles of its first two bytes), and equal ones are stored once. */
        u8 map[4] = { 0 }, first[4];
        int stored = 0;
        for (int p = 0; p < 4; p++) {
            bool clear = true, set = true;
            for (int i = 0; i < s.w * s.h; i++) if (s.px[i] >> p & 1) clear = false; else set = false;
            if (clear || set) { map[set] |= (u8)(0x10 << p); continue; }
            int q = 0;
            for (; q < stored; q++) {
                bool same = true;
                for (int i = 0; same && i < s.w * s.h; i++) same = (s.px[i] >> p & 1) == (s.px[i] >> first[q] & 1);
                if (same) break;
            }
            if (q == stored) first[stored++] = (u8)p;
            map[q] |= (u8)(1 << p);
        }
        add(&a->data, map, 4);
        for (int q = 0; q < stored; q++) add_plane(&a->data, &s, first[q]);
    }
    if (a->data.n & 1) add(&a->data, NULL, 1);
    free(s.px);
}

static void add_pic(Archive *a, const char *name, Pic s) { add_pic_as(a, name, s, false); }

static int by_name(const void *a, const void *b) { return memcmp(((const Item *)a)->name, ((const Item *)b)->name, 4); }

/* The archive as a file, for the PC in the wrapping of a packed one; NULL if a picture was missing. */
static u8 *finish(Archive *a, size_t *size)
{
    Out o = { 0 };
    bool ok = !a->data.failed;
    if (a->amiga) qsort(a->item, (size_t)a->n, sizeof a->item[0], by_name);    /* that search stops at a higher name */
    u32 total = (u32)(6 + 8 * (size_t)a->n + a->data.n);
    if (!a->amiga) {
        add(&o, "Pckd", 4);
        add32(&o, total, false);
        add32(&o, total, false);
        add16(&o, 2, false);                      /* stored */
        add16(&o, 0, false);                      /* the sum, which nobody checks */
    }
    add32(&o, total, a->amiga);
    add16(&o, a->n, a->amiga);
    for (int i = 0; i < a->n; i++) add(&o, a->item[i].name, 4);
    for (int i = 0; i < a->n; i++) add32(&o, (u32)a->item[i].at, a->amiga);
    if (ok) add(&o, a->data.p, a->data.n);
    free(a->data.p);
    if (!ok || o.failed) { free(o.p); return NULL; }
    *size = o.n;
    return o.p;
}

static u8 *ilbm_write(const u8 *cv, const u16 *pal, size_t *size)
{
    const int rows = H * 5 * (1 + W / 8);
    Out o = { 0 };
    add(&o, "FORM", 4);
    add32(&o, (u32)(4 + 28 + 8 + 96 + 8 + rows), true);
    add(&o, "ILBMBMHD", 8);
    add32(&o, 20, true);
    add16(&o, W, true);
    add16(&o, H, true);
    add32(&o, 0, true);
    add(&o, "\5\0\1\0\0\0\12\13", 8);             /* five planes, ByteRun1 */
    add16(&o, W, true);
    add16(&o, H, true);
    add(&o, "CMAP", 4);
    add32(&o, 96, true);
    for (int i = 0; i < 32; i++) {
        u8 c[3] = { (u8)((pal[i] >> 8 & 15) << 4), (u8)((pal[i] >> 4 & 15) << 4), (u8)((pal[i] & 15) << 4) };
        add(&o, c, 3);
    }
    add(&o, "BODY", 4);
    add32(&o, (u32)rows, true);
    for (int y = 0; y < H; y++)
        for (int p = 0; p < 5; p++) {
            Pic row = { .w = W, .h = 1, .px = (u8 *)cv + y * W };
            u8 n = W / 8 - 1;
            add(&o, &n, 1);
            add_plane(&o, &row, p);
        }
    if (o.failed) { free(o.p); return NULL; }
    *size = o.n;
    return o.p;
}

/* ---------------------------------------------------------------- the PC's files */

static void w16(u8 *r, int at, int v, bool big) { r[at + big] = (u8)v; r[at + !big] = (u8)(v >> 8); }

/* The gate for a stick with a clutch (this game's key O): nodes column * 4 + row, and where each push leads. */
static void gate(u8 *r, const u8 *b, const int gx, const int gy)
{
    static const s8 DX[9] = { 0, 0, 1, 1, 1, 0, -1, -1, -1 }, DY[9] = { 0, -1, -1, 0, 1, 1, 1, 0, -1 };
    u8 gear[9] = { 0 };
    int columns = b[0] > 4 ? 3 : 2;
    for (int d = 1; d < 9; d++) if (b[0x60 + d] < 9 && b[0x69 + d]) gear[b[0x60 + d]] = b[0x69 + d];
    for (int n = 0; n < 3 * columns; n++) {
        const u8 *xy = b + 0x20 + 4 * (7 + n);
        int node = n / 3 * 4 + n % 3;
        w16(r, 0x3C + 4 * node, gx + le(xy), false);
        w16(r, 0x3E + 4 * node, gy + le(xy + 2), false);
        r[0x10C + node] = gear[n];
        for (int d = 0; d < 9; d++) {
            int c = n / 3, row = n % 3;
            if (row != 1) {                                         /* in a gear: only back to the middle */
                if (DY[d] == (row ? -1 : 1)) row = 1;
            } else {
                c += DX[d];
                c = c < 0 ? 0 : c >= columns ? columns - 1 : c;
                if (DY[d] && gear[c * 3 + 1 + DY[d]]) row += DY[d];
            }
            r[0x7C + 16 * d + node] = (u8)(c * 4 + row);
        }
    }
}

/* A coordinate of a needle's tip at `at` / `unit` entries of a table of n. */
static int tip(const u8 *t, int n, int c, int at, int unit)
{
    int i = at / unit, part = at % unit;
    if (i >= n - 1) return t[2 * (n - 1) + c];
    return (t[2 * i + c] * (unit - part) + t[2 * i + 2 + c] * part + unit / 2) / unit;
}

static u8 *make_bin(int k, size_t *size)
{
    File bin = pc_raw(k, "BIN"), dash = pc_archive(k, "DASH");
    Pic inst = pc_pic(dash, "inst"), gbox = pc_pic(dash, "gbox");
    u8 *r = bin.p && bin.n >= 0x34F && inst.px && gbox.px ? calloc(1, 0x4D6) : NULL;
    if (r) {
        const u8 *b = bin.p;
        w16(r, 0x00, b[0], false);
        w16(r, 0x02, 15000, false);
        w16(r, 0x04, le(b + 2), false);
        w16(r, 0x06, CAR[k].turbo, false);
        w16(r, 0x08, (int)(rd32le(b + 0x0C) / 3034), false);        /* 0.87 g are 5009 here, 15.2 million there */
        w16(r, 0x0A, (s16)le(b + 0x10), false);                     /* the view swings out; in the 959 (-10) the other way */
        w16(r, 0x0C, b[0xD3 + 60], false);
        w16(r, 0x0E, b[0xD3 + 61] + 90, false);
        w16(r, 0x10, 90, false);
        for (int i = 0; i < 7; i++) {
            w16(r, 0x12 + 2 * i, le(b + 0x12 + 2 * i), false);
            const u8 *xy = b + 0x20 + 4 * i;
            if (i <= b[0]) {
                w16(r, 0x20 + 4 * i, gbox.x + le(xy), false);
                w16(r, 0x22 + 4 * i, gbox.y + le(xy + 2), false);
            }
        }
        gate(r, b, gbox.x, gbox.y);
        memcpy(r + 0x11C, b + 0x73, 80);                            /* the torque, 128 rpm each; the rest is in sim.c, td2() */
        w16(r, 0x16C, 1, false);
        const int piv[4] = { le(b + 0x175), le(b + 0x177), le(b + 0x249), le(b + 0x24B) };
        for (int i = 0; i < 4; i++) r[0x16E + i] = (u8)(piv[i] + (i & 1 ? inst.y : inst.x));
        for (int i = 0; i < 215; i++) {
            for (int c = 0; c < 2; c++) {
                int from = c ? inst.y : inst.x;
                r[0x17A + 2 * i + c] = (u8)(from + tip(b + 0x179, 104, c, i * 2, 5));       /* mph */
                r[0x328 + 2 * i + c] = (u8)(from + tip(b + 0x24F, 128, c, SDL_min(i * 64, le(b + 2)), 125));    /* 64 rpm; the GTO's are wrong above the limit */
            }
        }
        *size = 0x4D6;
    }
    free(inst.px);
    free(gbox.px);
    done(&bin);
    done(&dash);
    return r;
}

/* The mirror's frame of the Amiga's cars hangs higher, up to 7 rows: its glass comes to where this game draws the road behind. The stem of
 * the older cars' reaches the roof as before. */
static void hang_mirror(Pic *s)
{
    const int mid = 64;                                             /* a column of the glass, beside the stem */
    int top = 0, glass, lead = 0;
    if (s->w <= mid) return;
    while (top < s->h && !s->px[top * s->w + mid]) top++;
    for (glass = top; glass < s->h && s->px[glass * s->w + mid]; ) glass++;
    int down = MIRROR_GLASS_Y - (s->y + glass);
    if (glass >= s->h || down <= 0) return;
    if (top) lead = down;                                           /* it begins with the stem */
    u8 *px = lead ? malloc((size_t)s->w * (s->h + lead)) : NULL;
    if (px) {
        for (int y = 0; y < s->h + lead; y++) memcpy(px + y * s->w, s->px + (y < lead ? 0 : y - lead) * s->w, (size_t)s->w);
        free(s->px);
        s->px = px;
        s->h += lead;
    } else s->y += down;
}

/* The PC's frame under the Amiga's: black dots of it would stick out. What the glass covers (x from 240) stays,
 * and the black holder on the windscreen of the 959 and the RUF, which the Amiga's pictures do not have. */
static void under_amiga_mirror(int k, Pic *pc)
{
    File f = am_file(k, "dash.shp");
    Pic s = am_pic(f, "mirr");
    done(&f);
    if (!s.px || !pc->px) { free(s.px); return; }
    hang_mirror(&s);
    for (int y = 0; y < pc->h; y++) {
        int row = pc->y + y, at = row - s.y, first = W, last = -1;
        if ((k == PORSCHE_959 || k == RUF) && at < 0) continue;
        for (int x = 0; at >= 0 && at < s.h && x < s.w; x++)
            if (s.px[at * s.w + x]) { last = (s.x & ~15) + x; if (first == W) first = last; }
        bool glass = row >= MIRROR_GLASS_Y && row < MIRROR_GLASS_Y + 17;
        for (int x = 0; x < pc->w; x++) {
            int sx = pc->x + x;
            if ((sx < first || sx > last) && !(glass && sx >= 240)) pc->px[y * pc->w + x] = 15;
        }
    }
    free(s.px);
}

/* The cockpit. This game draws the instruments again with their needles, then the rim of the wheel over them in the three
 * poses (ina, inl); Test Drive II's rim (inl) is a change of the picture `inst`. */
static u8 *make_dash(int k, size_t *size)
{
    static u8 own[W * H], pose[3][W * H], cv[W * H];
    File f = pc_archive(k, "DASH");
    Archive a = { 0 };
    memset(own, 0, sizeof own);
    put_free(own, pc_pic(f, "dash"), 0, 111, COPY);
    Pic inst = pc_pic(f, "inst");
    char name[5];
    for (int s = 0; s < 3; s++) {
        memcpy(pose[s], own, sizeof own);
        if (s != 1) {
            Pic w = pc_pic(f, s ? "whl3" : "whl1");
            put_free(pose[s], w, w.x, w.y, XOR);
        }
        for (int i = 0; i < W * H; i++) pose[s][i] = EGA_TO_GAME[pose[s][i] & 15];
    }
    memset(cv, 0, sizeof cv);
    put(cv, &inst, inst.x, inst.y, COPY);
    for (int i = 0; i < W * H; i++) cv[i] = EGA_TO_GAME[cv[i] & 15];
    add_pic(&a, "dash", cut(pose[1], 0, 111, W, 89, 8));
    add_pic(&a, "inst", cut(cv, inst.x, inst.y, inst.w, inst.h, 8));
    for (int s = 0; s < 3 && inst.px; s++) {
        Pic rim = cut(pose[s], inst.x, inst.y, inst.w, inst.h, 8), keep = cut(cv, inst.x, inst.y, inst.w, inst.h, 8);
        for (int i = 0; rim.px && keep.px && i < rim.w * rim.h; i++) {
            bool same = rim.px[i] == keep.px[i];
            keep.px[i] = same ? 15 : 0;
            if (same) rim.px[i] = 0;
        }
        rim.x = rim.y = keep.x = keep.y = 0;
        snprintf(name, sizeof name, "inl%c", (char)('1' + s));
        add_pic(&a, name, rim);
        snprintf(name, sizeof name, "ina%c", (char)('1' + s));
        add_pic(&a, name, keep);
    }
    for (int s = 0; s < 3; s += 2) {
        for (int i = 0; i < W * H; i++) cv[i] = pose[s][i] ^ pose[1][i];
        Pic w = pc_pic(f, s ? "whl3" : "whl1");
        free(w.px);
        add_pic(&a, s ? "whl3" : "whl1", cut(cv, w.x, w.y, w.w, w.h, 8));
    }
    static const char *const SAME[] = { "gbox", "gbo0", "gnob", "dot", "roof", "rad0", "rad1", "rad2", "rad3", "rad4", "rad5", "radb" };
    for (size_t i = 0; i < SDL_arraysize(SAME); i++) {
        Pic s = game_colours(pc_pic(f, SAME[i]));
        if (strcmp(SAME[i], "gnob") && strcmp(SAME[i], "dot")) s.hx = s.hy = 0;   /* this game draws them at their hot spot */
        add_pic(&a, SAME[i], s);
    }
    add_pic(&a, "gnab", pc_pic(f, "gnab"));
    add_pic(&a, "dota", pc_pic(f, "dota"));
    Pic mirror = pc_pic(f, "mirr");
    mirror.hx = mirror.hy = 0;
    mirror.y += 19;                                                 /* its window begins there */
    if (amiga.dashboards) under_amiga_mirror(k, &mirror);
    add_pic_as(&a, "mirr", mirror, true);
    for (int d = 0; d < 10 && td2_car_digits(k); d++) {
        snprintf(name, sizeof name, "dgt%d", d);
        add_pic(&a, name, game_colours(pc_pic(f, name)));
    }
    free(inst.px);
    done(&f);
    return finish(&a, size);
}

/* The names in a car's list of the showroom's pictures: "frames in_place ticks names". */
static int pc_animation(int k, char names[20][5], int *stay, int *ticks)
{
    File f = pc_raw(k, "SS");
    int n = 0, count = 0;
    char text[200] = "";
    if (f.p) snprintf(text, sizeof text, "%.*s", (int)(f.n > 190 ? 190 : f.n), (const char *)f.p);
    done(&f);
    int at = 0;
    if (sscanf(text, "%d %d %d %n", &count, stay, ticks, &at) < 3) return 0;
    for (const char *p = text + at; n < count && n < 20 && strlen(p) >= 4; p += 4) snprintf(names[n++], 5, "%.4s", p);
    return n;
}

int td2_car_ticks(int k)
{
    char names[20][5];
    int stay = 0, ticks = 0;
    return pc_animation(k, names, &stay, &ticks) && ticks > 0 ? ticks : 30;
}

static u8 *make_ss(int k, size_t *size)
{
    char names[20][5], text[200];
    int stay = 0, ticks = 0, n = pc_animation(k, names, &stay, &ticks);
    if (!n) return NULL;
    int at = snprintf(text, sizeof text, "%d %d\r\nfrm0frm1frm2\r\nrrm0rrm1rrm2\r\n", n, stay);
    for (int i = 0; i < n; i++) at += snprintf(text + at, sizeof text - (size_t)at, "%s", names[i]);
    at += snprintf(text + at, sizeof text - (size_t)at, "\r\n");
    u8 *out = malloc((size_t)at);
    if (out) memcpy(out, text, (size_t)at);
    *size = (size_t)at;
    return out;
}

/* The showroom's pictures hang by their hot spots on the point (160, 80). */
static void at_hot(u8 *cv, Pic s, int op) { put_free(cv, s, 160 - s.hx, 80 - s.hy, op); }

static u8 *make_sb(int k, size_t *size)
{
    static u8 room[W * H], cv[W * H], gas[W * H], outside[W * H];
    File f = pc_archive(k, "ST");
    Archive a = { 0 };
    memset(room, 0, sizeof room);
    memset(room, 1, W * SHOW_H);
    memset(outside, 15, sizeof outside);
    at_hot(outside, pc_pic(f, "carM"), AND);
    at_hot(room, pc_pic(f, "carM"), AND);
    at_hot(room, pc_pic(f, "carS"), OR);
    add_pic(&a, "car", game_colours(cut(room, 0, 0, W, SHOW_H, 8)));
    memcpy(cv, room, sizeof cv);
    Pic logo = pc_pic(f, "logo");
    put_free(cv, logo, logo.x, logo.y, OVER);
    add_pic(&a, "name", game_colours(cut(cv, 0, 0, W, SHOW_H, 8)));
    Pic stat = game_colours(pc_pic(f, "stat"));
    add_pic(&a, "stat", stat);
    char names[26][5] = { "frm0", "frm1", "frm2", "rrm0", "rrm1", "rrm2" };
    int stay, ticks, n = 6 + pc_animation(k, names + 6, &stay, &ticks);
    for (int i = 0; i < n; i++) {
        bool again = false;
        for (int j = 0; j < i; j++) again |= !strcmp(names[i], names[j]);
        if (again) continue;
        Pic s = pc_pic(f, names[i]);
        memcpy(cv, room, sizeof cv);
        put(cv, &s, 160 - s.hx, 80 - s.hy, COPY);
        for (int p = 0; p < W * SHOW_H; p++) if (!cv[p] && outside[p]) cv[p] = room[p];   /* nothing there: the backdrop */
        Pic part = cut(cv, 160 - s.hx, 80 - s.hy, s.w, s.h, 8);
        if (part.y + part.h > SHOW_H) part.h = SHOW_H - part.y;
        add_pic(&a, names[i], game_colours(part));
        free(s.px);
    }
    /* the petrol station: the car, and a mask for the station round it */
    memset(cv, 15, sizeof cv);
    memset(gas, 0, sizeof gas);
    Pic m = pc_pic(f, "carM"), s = pc_pic(f, "carS");
    put_free(gas, s, 160 - s.hx, 80 - s.hy + GAS_PC_Y, OR);
    put_free(cv, m, 160 - m.hx, 80 - m.hy + GAS_PC_Y, AND);
    for (int i = 0; i < W * H; i++) cv[i] = cv[i] && !gas[i] ? 15 : 0;     /* the Shelby's lacks the stripe on the bonnet */
    add_pic(&a, "gcar", game_colours(cut(gas, 0, GAS_PC_Y, W, SHOW_H, 8)));
    add_pic(&a, "gmsk", cut(cv, 0, GAS_PC_Y, W, SHOW_H, 8));
    done(&f);
    return finish(&a, size);
}

/* The car from behind: large for the entry of a name, small for the table. */
static u8 *make_rear(int k, bool large, size_t *size)
{
    File f = pc_archive(k, "REAR");
    Archive a = { 0 };
    Pic s = game_colours(pc_pic(f, large ? "logL" : "logS"));
    if (!large) {                                         /* the table puts the middle at x 0x22: the widest stay on it */
        s.x = s.y = 0;
        s.hx = s.w / 2 > 0x22 ? 0x22 : s.w / 2;
        s.hy = s.h / 2;
    }
    add_pic(&a, CAR[k].name, s);
    done(&f);
    return finish(&a, size);
}

u8 *td2_car_pc_file(const char *name, size_t *size)
{
    const char *part;
    if (!SDL_strncasecmp(name, "cars/", 5)) return NULL;
    int k = find(name, &part);
    if (k < 0) return NULL;
    if (!SDL_strcasecmp(part, ".bin")) return make_bin(k, size);
    if (!SDL_strcasecmp(part, ".pes")) return make_dash(k, size);
    if (!SDL_strcasecmp(part, ".ss")) return make_ss(k, size);
    if (!SDL_strcasecmp(part, "sb.pes")) return make_sb(k, size);
    if (!SDL_strcasecmp(part, "ll.pes")) return make_rear(k, true, size);
    if (!SDL_strcasecmp(part, "sl.pes")) return make_rear(k, false, size);
    return NULL;
}

/* ---------------------------------------------------------------- the Amiga's files */

/* The parts of the window come in the road's colours of Test Drive II; the nearest of this game's. */
static void window_colours(u8 map[32])
{
    size_t n = 0;
    u8 *road = scenery_file("scen", "sc1_roaddata0", &n);
    for (int i = 0; i < 32; i++) {
        map[i] = (u8)i;
        if (!road || n < 0xA6 + 64 || !i) continue;
        int c = be(road + 0xA6 + 2 * i), best = 1 << 30;
        for (int j = 1; j < 32; j++) {
            int o = AMIGA_ROAD_PALETTE[j], r = (c >> 8 & 15) - (o >> 8), g = (c >> 4 & 15) - (o >> 4 & 15), b = (c & 15) - (o & 15);
            int d = 3 * r * r + 5 * g * g + 2 * b * b;
            if (d < best) { best = d; map[i] = (u8)j; }
        }
    }
    free(road);
}

/* The bonnet's last row, 116, still has the road's colours, but two cars have the dash's number for the dash's edge there:
 * the GTO's blue came out green, the Camaro's grey red. */
static void mend_seam(int k, Pic *s)
{
    int from = k == GTO ? 9 : 30, to = k == GTO ? 15 : 21, y = 116 - s->y;
    if ((k != GTO && k != CAMARO) || y < 0 || y >= s->h) return;
    for (int x = 0; x < s->w; x++)
        if (s->px[y * s->w + x] == from) s->px[y * s->w + x] = (u8)to;
}

static u8 *make_amiga_dash(int k, size_t *size)
{
    File f = am_file(k, "dash.shp");
    Archive a = { .amiga = true };
    u8 map[32];
    window_colours(map);
    /* TD1 name, TD2 name; the wheel has two turned poses there, four here */
    static const char *const PART[][2] = {
        { "hood", "hood" }, { "roof", "roof" }, { "post", "post" }, { "mirr", "mirr" }, { "rad0", "rad0" }, { "rad1", "rad1" },
        { "rad2", "rad2" }, { "rad3", "rad3" }, { "rad4", "rad4" }, { "rad5", "rad5" }, { "hdcr", "hdcr" }, { "gbox", "gbox" }, { "gnob", "gnob" },
        { "whl0", "whl0" }, { "whl1", "whl0" }, { "whl2", "whl1" }, { "whl3", "whl1" }, { "tcm0", "tcm0" }, { "tcm1", "tcm0" },
        { "tcmC", "tcmC" }, { "tcm2", "tcm1" }, { "tcm3", "tcm1" }, { "spm0", "spm0" }, { "spm1", "spm0" }, { "spmC", "spmC" },
        { "spm2", "spm1" }, { "spm3", "spm1" }, { "inst", "inst" }, { "dgt0", "dgt0" }, { "dgt1", "dgt1" }, { "dgt2", "dgt2" },
        { "dgt3", "dgt3" }, { "dgt4", "dgt4" }, { "dgt5", "dgt5" }, { "dgt6", "dgt6" }, { "dgt7", "dgt7" }, { "dgt8", "dgt8" },
        { "dgt9", "dgt9" },
    };
    for (size_t i = 0; i < SDL_arraysize(PART); i++) {
        Pic s = am_pic(f, PART[i][1]);
        if (!s.px) {
            if (i >= 17) continue;                                  /* not every car has all of the rest */
            a.data.failed = true;
            break;
        }
        if (!strcmp(PART[i][0], "mirr")) hang_mirror(&s);
        if (!strcmp(PART[i][0], "hood") || !strcmp(PART[i][0], "hdcr")) mend_seam(k, &s);
        for (int p = 0; p < s.w * s.h; p++) s.px[p] = i < 11 ? map[s.px[p] & 31] : s.px[p] & 31;
        if (s.w & 15) {                                             /* whole words */
            Pic wide = { s.w + 8, s.h, s.hx, s.hy, s.x, s.y, calloc((size_t)(s.w + 8) * s.h, 1) };
            for (int y = 0; wide.px && y < s.h; y++) memcpy(wide.px + y * wide.w, s.px + y * s.w, (size_t)s.w);
            free(s.px);
            s = wide;
        }
        add_pic(&a, PART[i][0], s);
    }
    done(&f);
    return finish(&a, size);
}

/* The 215 tips of a needle on its pivot `p`, for a dial that begins and ends as far from its lowest point. The Amiga's tables
 * run on past the end, back to 0 and round again: there the needle stays at the last mark, as in the PC version's. */
static void dial(u8 *t, const u8 *p)
{
    float first = 0;
    for (int i = 0; i < 215; i++) {
        float a = SDL_atan2f((float)(p[0] - t[2 * i]), 1.2f * (float)(t[2 * i + 1] - p[1]));    /* 0: down, clockwise */
        if (a < 0) a += 2 * SDL_PI_F;
        if (i == 0) first = a;
        if (a <= 2 * SDL_PI_F - first) continue;
        for (; i < 215; i++) memcpy(t + 2 * i, t + 2 * i - 2, 2);
    }
}

static u8 *make_amiga_record(int k, size_t *size)
{
    File f = am_file(k, ".b");
    u8 *r = f.p && f.n >= 0x686 ? calloc(1, 0x4D6) : NULL;
    if (r) {
        memcpy(r, f.p, 2);                                          /* gears */
        w16(r, 0x02, 15000, true);
        memcpy(r + 0x04, f.p + 0x08, 2);
        w16(r, 0x06, 1, true);                                      /* all of them there: the whistle is in the sample */
        memcpy(r + 0x0C, f.p + 0x12, 6);
        memcpy(r + 0x16C, f.p + 0x2EC, 14);
        memcpy(r + 0x17A, f.p + 0x328, 430);
        memcpy(r + 0x328, f.p + 0x4D8, 430);
        if (!td2_car_digits(k)) {
            memcpy(r + 0x17A, r + 0x17C, 2);                        /* none for 0 mph (0, 0): the first one's */
            dial(r + 0x17A, r + 0x16E);
        }
        dial(r + 0x328, r + 0x170);
        if (td2_car_digits(k)) memcpy(r + 0x4D6 - 12, f.p + 0x2FA, 12);   /* its numbers' places; no needle goes there */
        *size = 0x4D6;
    }
    done(&f);
    return r;
}

/* The showroom without the car's name in the corner; the colours 29..31 are the backdrop, as here. */
static bool amiga_room(int k, u8 *cv, u16 *pal, File side)
{
    size_t n = 0;
    File back = { NULL, 0, false }, p = am_file(k, ".st.p");
    back.p = scenery_file("pics", "bluestat", &n);
    back.n = n;
    bool ok = ilbm_read(back, cv) && p.p;
    memset(cv + SHOW_H * W, 0, (H - SHOW_H) * W);
    colours(p, pal);
    done(&back);
    done(&p);
    Pic car = am_pic(side, "gcar");
    ok &= car.px != NULL;
    put_free(cv, car, car.x, car.y, OVER);
    return ok;
}

static u8 *make_amiga_room(int k, size_t *size)
{
    static u8 cv[W * H];
    u16 pal[32] = { 0 };
    File side = am_file(k, ".sideview.shp");
    bool ok = amiga_room(k, cv, pal, side);
    Pic logo = am_pic(side, "logo");
    put_free(cv, logo, logo.x, logo.y, OVER);
    done(&side);
    return ok ? ilbm_write(cv, pal, size) : NULL;
}

static int amiga_animation(int k, char names[64][5], int *stay)
{
    File f = am_file(k, ".ss");
    int n = 0;
    *stay = f.p && f.n > 2 ? f.p[1] : 0;
    for (size_t i = 2; f.p && i + 4 <= f.n && n < f.p[0] && n < 64; ) {
        if (f.p[i] <= ' ') { i++; continue; }
        memcpy(names[n], f.p + i, 4);
        names[n++][4] = 0;
        i += 4;
    }
    done(&f);
    return n;
}

static u8 *make_amiga_moves(int k, size_t *size)
{
    static u8 room[W * H], cv[W * H];
    u16 pal[32];
    File side = am_file(k, ".sideview.shp"), f = am_file(k, ".anim.shp");
    Archive a = { .amiga = true };
    if (!amiga_room(k, room, pal, side)) a.data.failed = true;
    Pic logo = am_pic(side, "logo");
    memset(cv, 0, sizeof cv);
    if (logo.px) add_pic(&a, "logo", cut(cv, logo.x, logo.y, logo.w, logo.h, 16));    /* wipes the name away */
    free(logo.px);
    char names[70][5] = { "frm0", "frm1", "frm2", "rrm0", "rrm1", "rrm2" };
    int stay, n = 6 + amiga_animation(k, names + 6, &stay);
    for (int i = 0; i < n; i++) {
        bool again = false;
        for (int j = 0; j < i; j++) again |= !strcmp(names[i], names[j]);
        if (again) continue;
        Pic s = am_pic(f, names[i]);
        memcpy(cv, room, sizeof cv);
        put(cv, &s, s.x, s.y, OVER);
        add_pic(&a, names[i], cut(cv, s.x, s.y, s.w, s.h, 16));
        free(s.px);
    }
    done(&f);
    done(&side);
    return finish(&a, size);
}

static u8 *make_amiga_ss(int k, size_t *size)
{
    char names[64][5], text[600];
    int stay, n = amiga_animation(k, names, &stay);
    if (!n) return NULL;
    int at = snprintf(text, sizeof text, "%d\n%d\nfrm0\nfrm1\nfrm2\nrrm0\nrrm1\nrrm2\nlogo\nlogo\n", n + 9, stay + 8);
    for (int i = 0; i < n; i++) at += snprintf(text + at, sizeof text - (size_t)at, "%s\n", names[i]);
    at += snprintf(text + at, sizeof text - (size_t)at, "%s\n\n", names[n - 1]);   /* twice, as the wiping: into both views */
    u8 *out = malloc((size_t)at + 1);
    if (out) memcpy(out, text, (size_t)at + 1);
    *size = (size_t)at;
    return out;
}

static int apart(u16 a, u16 b)
{
    int r = (a >> 8) - (b >> 8), g = (a >> 4 & 15) - (b >> 4 & 15), l = (a & 15) - (b & 15);
    return 3 * r * r + 5 * g * g + 2 * l * l;
}

/* ---------------------------------------------------------------- the Opel GT's driver */

#define FACES 11                                  /* his pictures: the window goes down, he smiles and looks ahead */
#define OPENING 6                                 /* the steps in which it goes down */
static const struct { int open; const char *pc, *amiga; } FACE[FACES] = {
    { 0, "wndI", "wnd8" }, { 1, "wndI", "wnd8" }, { 2, "wndI", "wnd8" }, { 3, "wndI", "wnd8" }, { 4, "wndI", "wnd8" },
    { 5, "wndI", "wnd8" }, { 6, "wndI", "wnd8" }, { 6, "wndJ", "wnd9" }, { 6, "wndK", "fac3" }, { 6, "wndL", "fac5" },
    { 6, "wndM", "fac6" },
};

/* The head alone out of the Mustang's window; NONE where it is not. */
enum { NONE = 255 };
static bool head(const char *name, bool amiga, const u8 *room, const u16 *pal, File f, u8 *out)
{
    static u8 cv[W * H];
    const int x0 = amiga ? 162 : 169, x1 = amiga ? 176 : 188, y0 = amiga ? 16 : 20, y1 = amiga ? 30 : 34;
    Pic s = amiga ? am_pic(f, name) : pc_pic(f, name);
    memcpy(cv, room, sizeof cv);
    memset(out, NONE, W * H);
    if (!s.px) return false;
    put(cv, &s, amiga ? s.x : 160 - s.hx, amiga ? s.y : 80 - s.hy, amiga ? OVER : COPY);
    free(s.px);
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            u8 v = cv[y * W + x];
            bool there = v != room[y * W + x];
            if (!amiga) there = v && !(x >= 182 && (v == 7 || v == 8));     /* not the seat behind him */
            else if (y == y1 - 1) there &= pal[v & 31] != 0;                          /* nor the edge of the door */
            if (there) out[y * W + x] = v;
        }
    for (int y = y0; y < y1; y++)                                           /* what looks like the window within the head */
        for (int x = x0; x < x1; x++) {
            bool l = false, r = false, u = false, d = y == y1 - 1;
            if (out[y * W + x] != NONE) continue;
            for (int i = x0; i < x; i++) l |= out[y * W + i] != NONE;
            for (int i = x + 1; i < x1; i++) r |= out[y * W + i] != NONE;
            for (int i = y0; i < y; i++) u |= out[i * W + x] != NONE;
            for (int i = y + 1; i < y1; i++) d |= out[i * W + x] != NONE;
            if (l && r && u && d) cv[y * W + x] |= 0x40;
        }
    for (int i = 0; i < W * H; i++) if (cv[i] & 0x40) out[i] = cv[i] & 0x3F;
    return true;
}

/* A picture of this game's own format, which on the Amiga has no map of its planes: five of them, one after the other. */
static Pic own_pic(File a, const char *name, bool amiga)
{
    if (!amiga) return pc_pic(a, name);
    Pic r = { 0 };
    int count = be(a.p + 4);
    for (int i = 0; i < count && 6 + 8 * (size_t)count <= a.n; i++) {
        if (memcmp(a.p + 6 + 4 * i, name, 4)) continue;
        size_t at = 6 + 8 * (size_t)count + rd32be(a.p + 6 + 4 * count + 4 * i);
        if (at + 16 > a.n) return r;
        const u8 *s = a.p + at;
        int wb = be(s), h = be(s + 2);
        if (wb < 1 || wb > 40 || h < 1 || h > H || at + 16 + 5 * (size_t)wb * h > a.n) return r;
        r = (Pic){ .w = wb * 8, .h = h, .x = (s16)be(s + 8), .y = (s16)be(s + 10), .px = calloc((size_t)wb * 8, (size_t)h) };
        for (int p = 0; r.px && p < 5; p++)
            for (int k = 0; k < wb * 8 * h; k++)
                if (s[16 + p * wb * h + k / 8] & (0x80 >> (k & 7))) r.px[k] |= (u8)(1 << p);
        return r;
    }
    return r;
}

static u8 *driver_list(u8 *file, size_t *size, bool amiga)
{
    int count = 0, stay = 0, at = 0;
    char text[400], *out = malloc(*size + 200);
    snprintf(text, sizeof text, "%.*s", (int)*size, (const char *)file);
    if (!out || sscanf(text, "%d %d%n", &count, &stay, &at) < 2) { free(out); return file; }
    size_t end = strlen(text);
    while (end && (u8)text[end - 1] <= ' ') text[--end] = 0;
    count += FACES + amiga;                                  /* the Amiga's last one twice: into both views */
    size_t n = (size_t)snprintf(out, *size + 200, amiga ? "%d\n%d%s\n" : "%d %d%s", count, count - 1, text + at);
    for (int i = 0; i < FACES + amiga; i++)
        n += (size_t)snprintf(out + n, *size + 200 - n, amiga ? "dr%02d\n" : "dr%02d", i < FACES ? i : FACES - 1);
    n += (size_t)snprintf(out + n, *size + 200 - n, amiga ? "\n" : "\r\n");
    free(file);
    *size = n;
    return (u8 *)out;
}

static u8 *driver_pictures(u8 *file, size_t *size, bool amiga)
{
    static u8 room[W * H], cv[W * H], face[W * H];
    u16 from[32] = { 0 }, to[32] = { 0 };
    u8 map[32];
    const size_t skip = amiga ? 0 : 16;                      /* the wrapping of a packed archive: ours is stored */
    if (*size < skip + 6) return file;
    File own = { file + skip, *size - skip, false };
    File f = amiga ? am_file(MUSTANG, ".anim.shp") : pc_archive(MUSTANG, "ST");
    int (*rd)(const u8 *) = amiga ? be : le;
    const int count = rd(own.p + 4);
    const size_t data = 6 + 8 * (size_t)count;
    Archive a = { .amiga = amiga };
    Pic glass = own_pic(own, "glas", amiga), wind = own_pic(own, "wind", amiga);
    Pic shut = own_pic(own, "shut", amiga), shad = own_pic(own, "shad", amiga);   /* the closed window, and his shadow on it */
    bool ok = f.p && glass.px && wind.px && shut.px && shad.px && data <= own.n && count + FACES <= (int)SDL_arraysize(a.item);
    memset(room, 0, sizeof room);
    for (int i = 0; i < 32; i++) map[i] = amiga ? 0 : EGA_TO_GAME[i & 15];
    if (ok && amiga) {
        File side = am_file(MUSTANG, ".sideview.shp"), st = { NULL, 0, true };
        char *path = own_car_path("cars/opelgt.ST");
        ok = amiga_room(MUSTANG, room, from, side);
        st.p = path ? SDL_LoadFile(path, &st.n) : NULL;
        ok &= st.p != NULL;
        colours(st, to);
        for (int i = 1; i < 32; i++)
            for (int j = 1; j < 29; j++) if (!map[i] || apart(from[i], to[j]) < apart(from[i], to[map[i]])) map[i] = (u8)j;
        done(&side);
        done(&st);
        SDL_free(path);
    }
    if (ok) {
        add(&a.data, own.p + data, own.n - data);
        for (int i = 0; i < count; i++) {
            Item *it = &a.item[a.n++];
            memcpy(it->name, own.p + 6 + 4 * i, 4);
            const u8 *o = own.p + 6 + 4 * count + 4 * i;
            it->at = amiga ? rd32be(o) : rd32le(o);
        }
        if (a.data.n & 1) add(&a.data, NULL, 1);
    }
    for (int n = 0; ok && n < FACES; n++) {
        const int dx = amiga ? 9 : 2, dy = amiga ? 4 : 0;
        ok = head(amiga ? FACE[n].amiga : FACE[n].pc, amiga, room, from, f, face);
        /* black hair in front of a black window: its outline brown, as the PC version has it */
        if (amiga)
            for (int y = 1; y < H - 1; y++)
                for (int x = 1; x < W - 1; x++) {
                    const u8 *p = &face[y * W + x];
                    bool edge = p[-1] == NONE || p[1] == NONE || p[-W] == NONE;
                    cv[y * W + x] = *p == NONE ? NONE : from[*p & 31] == 0 && edge ? 32 : *p;
                }
        else memcpy(cv, face, sizeof cv);
        int brown = 1, edge = amiga ? 1 : 6;                 /* the pane's upper edge is light */
        for (int j = 1; amiga && j < 29; j++) {
            if (apart(0x742, to[j]) < apart(0x742, to[brown])) brown = j;
            if (apart(0xBBB, to[j]) < apart(0xBBB, to[edge])) edge = j;
        }
        Pic s = wind;
        s.px = malloc((size_t)s.w * s.h);
        ok &= s.px != NULL;
        if (!ok) { free(s.px); break; }
        memcpy(s.px, wind.px, (size_t)s.w * s.h);
        for (int j = 0; j < s.h; j++)
            for (int i = 0; i < s.w; i++) {
                int x = s.x + i - dx, y = s.y + j - dy;
                if (x < 1 || y < 1 || !glass.px[j * s.w + i]) continue;
                u8 v = cv[y * W + x];
                const int down = FACE[n].open * s.h / OPENING;
                if (j >= down) s.px[j * s.w + i] = j == down && down ? (u8)edge : (v != NONE ? shad : shut).px[j * s.w + i];
                else if (v != NONE) s.px[j * s.w + i] = v == 32 ? (u8)brown : map[v & 31];
            }
        char name[5];
        snprintf(name, sizeof name, "dr%02d", n);
        add_pic(&a, name, s);
    }
    done(&f);
    free(glass.px);
    free(wind.px);
    free(shut.px);
    free(shad.px);
    u8 *out = ok ? finish(&a, size) : NULL;
    if (!ok) free(a.data.p);
    if (!out) return file;
    free(file);
    return out;
}

u8 *td2_driver(const char *name, u8 *file, size_t *size)
{
    bool amiga = !SDL_strncasecmp(name, "cars/", 5);
    const char *part = name + (amiga ? 5 : 0);
    if (!file || SDL_strncasecmp(part, "opelgt", 6)) return file;
    part += 6;
    bool list = !SDL_strcasecmp(part, ".ss");
    if (!list && SDL_strcasecmp(part, amiga ? ".ST.Shp" : "sb.pes")) return file;
    File f = amiga ? am_file(MUSTANG, ".anim.shp") : pc_archive(MUSTANG, "ST");
    bool there = f.p != NULL;
    done(&f);
    if (!there) return file;
    return list ? driver_list(file, size, amiga) : driver_pictures(file, size, amiga);
}

/* At most `most` colours besides 0: the ones least missed go to the nearest of the others. */
static void fewer_colours(u8 *cv, const u16 *pal, int most)
{
    int count[32] = { 0 };
    for (int i = 0; i < W * H; i++) count[cv[i] & 31]++;
    for (;;) {
        int used = 0, from = 0, to = 0;
        double best = 1e18;
        for (int i = 1; i < 32; i++) {
            used += count[i] > 0;
            for (int j = 1; j < 32; j++) {
                if (i == j || !count[i] || !count[j]) continue;
                double cost = (double)apart(pal[i], pal[j]) * count[i];
                if (cost < best) { best = cost; from = i; to = j; }
            }
        }
        if (used <= most || !from) return;
        for (int i = 0; i < W * H; i++) if ((cv[i] & 31) == from) cv[i] = (u8)to;
        count[to] += count[from];
        count[from] = 0;
    }
}

static u8 *make_amiga_gas(int k, size_t *size)
{
    static u8 cv[W * H];
    u16 pal[32] = { 0 };
    File side = am_file(k, ".sideview.shp"), p = am_file(k, ".st.p");
    Pic car = am_pic(side, "gcar");
    colours(p, pal);
    memset(cv, 0, sizeof cv);
    bool ok = car.px && p.p;
    put_free(cv, car, car.x, car.y + GAS_AMIGA_Y, OVER);
    done(&side);
    done(&p);
    fewer_colours(cv, pal, 13);
    return ok ? ilbm_write(cv, pal, size) : NULL;
}

/* The texts of the high scores are in colour 1: it becomes light, and the car does without it. */
static void free_colour_1(u8 *px, int n, u16 *pal)
{
    int to = 2;
    for (int i = 3; i < 32; i++) if (apart(pal[1], pal[i]) < apart(pal[1], pal[to])) to = i;
    for (int i = 0; i < n; i++) if (px[i] == 1) px[i] = (u8)to;
    pal[0] = 0;
    pal[1] = 0xCCC;
}

static u8 *make_amiga_rear(int k, size_t *size)
{
    static u8 cv[W * H];
    u16 pal[32] = { 0 };
    File f = am_file(k, ".rear"), p = am_file(k, ".rear.p");
    bool ok = ilbm_read(f, cv) && p.p;
    colours(p, pal);
    done(&f);
    done(&p);
    if (!ok) return NULL;
    /* "Please enter your name" is the picture's lowest line there: this game writes its own text */
    int low = H - 1, top;
    bool any = false;
    for (; low > 0; low--) {
        for (int x = 0; x < W; x++) any |= cv[low * W + x] != 0;
        if (any) break;
    }
    for (top = low; top > 0; top--) {
        any = false;
        for (int x = 0; x < W; x++) any |= cv[top * W + x] != 0;
        if (!any) break;
    }
    if (low - top <= 14) memset(cv + top * W, 0, (size_t)(H - top) * W);
    free_colour_1(cv, W * H, pal);
    return ilbm_write(cv, pal, size);
}

static u8 *make_amiga_small(int k, bool palette, size_t *size)
{
    u16 pal[32] = { 0 };
    File f = am_file(k, "logo.shp"), p = am_file(k, ".rear.p");
    Archive a = { .amiga = true };
    Pic s = am_pic(f, "logo");
    colours(p, pal);
    s.x = s.y = s.hx = s.hy = 0;
    free_colour_1(s.px, s.px ? s.w * s.h : 0, pal);
    done(&f);
    done(&p);
    if (!palette) {
        add_pic(&a, "logo", s);
        return finish(&a, size);
    }
    free(s.px);
    u8 *out = malloc(32 * 4 + 1);
    for (int i = 0; out && i < 32; i++) snprintf((char *)out + 4 * i, 5, "%03X\n", pal[i] & 0xFFFu);
    *size = 32 * 4;
    return out;
}

u8 *td2_car_amiga_file(const char *name, u32 *size)
{
    const char *part;
    if (SDL_strncasecmp(name, "cars/", 5)) return NULL;
    int k = find(name, &part);
    if (k < 0) return NULL;
    u8 *out = NULL;
    size_t n = 0;
    if (!SDL_strcasecmp(part, "Dash") || !SDL_strcasecmp(part, ".SB")) {
        File f = am_file(k, part[0] == '.' ? ".sb" : "dash");
        out = f.p;
        n = f.n;
    }
    else if (!SDL_strcasecmp(part, "Dash.Shp")) out = make_amiga_dash(k, &n);
    else if (!SDL_strcasecmp(part, ".B")) out = make_amiga_record(k, &n);
    else if (!SDL_strcasecmp(part, ".ST")) out = make_amiga_room(k, &n);
    else if (!SDL_strcasecmp(part, ".ST.Shp")) out = make_amiga_moves(k, &n);
    else if (!SDL_strcasecmp(part, ".SS")) out = make_amiga_ss(k, &n);
    else if (!SDL_strcasecmp(part, "Engine") || !SDL_strcasecmp(part, "Turbo")) {
        File f = am_file(k, (part[0] | 0x20) == 'e' ? "engine" : "turbo");
        out = f.p;
        n = f.n;
    }
    else if (!SDL_strcasecmp(part, "GasCar")) out = make_amiga_gas(k, &n);
    else if (!SDL_strcasecmp(part, "Logo")) out = make_amiga_rear(k, &n);
    else if (!SDL_strcasecmp(part, "Logo.Shp")) out = make_amiga_small(k, false, &n);
    else if (!SDL_strcasecmp(part, "Logo.Pal")) out = make_amiga_small(k, true, &n);
    *size = (u32)n;
    return out;
}

/* ---------------------------------------------------------------- the drive */

bool td2_car_digits(int k) { return k == 2; }

/* A car's record of the PC version; read again only for another car. */
static const u8 *record(int k)
{
    static File f;
    static int of = -1;
    if (of != k) {
        if (of >= 0) done(&f);
        f = pc_raw(k, "BIN");
        of = k;
    }
    return f.p && f.n >= 0x34F ? f.p : NULL;
}

bool td2_car_dent(int k, u32 *rgb)
{
    static const u32 EGA[16] = { 0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
                                 0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF };
    File f = pc_archive(k, "DASH");
    Pic lid = pc_pic(f, "hdcr"), mask = pc_pic(f, "hdcM");           /* the mask is white where the road stays */
    memset(rgb, 0, W * H * sizeof *rgb);
    for (int y = 0; lid.px && mask.px && y < mask.h; y++)
        for (int x = 0; x < mask.w && x < W; x++) {
            int sy = 19 + mask.y + y;                                /* there from the window's top */
            if (mask.px[y * mask.w + x] || sy < 0 || sy >= H) continue;
            rgb[sy * W + x] = 0xFF000000u | EGA[y < lid.h && x < lid.w ? lid.px[y * lid.w + x] & 15 : 0];
        }
    bool ok = lid.px && mask.px;
    free(lid.px);
    free(mask.px);
    done(&f);
    return ok;
}

int td2_car_rpm(int k, bool red)
{
    const u8 *b = record(k);
    return b ? le(b + (red ? 4 : 6)) : 30000;
}

bool td2_car_readout(int k, bool amiga_version, int at[8])
{
    static struct { bool read, ok; int at[8]; } cars[TD2_CARS][2];
    if (k < 0 || k >= TD2_CARS) return false;
    if (!cars[k][amiga_version].read) {
        File f = amiga_version ? am_file(k, ".b") : pc_raw(k, "BIN");
        bool ok = f.p && f.n >= 0xD8;
        int *to = cars[k][amiga_version].at;
        for (int i = 0; ok && i < 8; i++) {
            if (!amiga_version) to[i] = le(f.p + 0xC3 + 2 * i);
            else to[i] = i == 1 ? -1 : be(f.p + 0xCA + 2 * (i - (i > 1)));
            ok = i == 0 ? to[i] < 16 : to[i] < W - 5;
        }
        done(&f);
        cars[k][amiga_version].read = true;
        cars[k][amiga_version].ok = ok;
    }
    if (cars[k][amiga_version].ok) memcpy(at, cars[k][amiga_version].at, sizeof cars[k][amiga_version].at);
    return cars[k][amiga_version].ok;
}

void td2_car_marker(int k, int steer, int *x, int *y)
{
    const u8 *b = record(k);
    int i = 30 - steer / 128;
    i = i < 0 ? 0 : i > 60 ? 60 : i;
    if (b) { *x = b[0xD3 + 2 * i]; *y = b[0xD4 + 2 * i]; }
}

/* From one of the PC's three columns (or rows) to the next as on the Amiga. */
static int follow(int v, const int *pc, const int *am)
{
    int i = v < pc[1] ? 0 : 1, run = pc[i + 1] - pc[i];
    return run ? am[i] + (v - pc[i]) * (am[i + 1] - am[i]) / run : am[i];
}

void td2_car_amiga_knob(int k, int *x, int *y)
{
    static int of = -1, px[3], py[3], ax[3], ay[3];
    const u8 *b = record(k);
    if (of != k) {
        File f = am_file(k, ".b"), dash = pc_archive(k, "DASH");
        Pic gbox = pc_pic(dash, "gbox");
        bool ok = b && f.p && f.n >= 0x68 && gbox.px;
        for (int i = 0; ok && i < 3; i++) {
            const u8 *p = b + 0x20 + 4 * 7, *a = f.p + 0x28 + 4 * 7;     /* column * 3 + row; the middle has all of them */
            px[i] = gbox.x + le(p + 4 * (3 * i + 1));
            ax[i] = be(a + 4 * (3 * i + 1));
            py[i] = gbox.y + le(p + 4 * (3 + i) + 2);
            ay[i] = be(a + 4 * (3 + i) + 2);
        }
        free(gbox.px);
        done(&f);
        done(&dash);
        if (!ok) return;
        of = k;
    }
    *x = follow(*x, px, ax);
    *y = follow(*y, py, ay);
}

/* ---------------------------------------------------------------- the list */

static bool there(File f)
{
    bool ok = f.p != NULL;
    done(&f);
    return ok;
}

bool td2_car_available(int k)
{
    static s8 known[TD2_CARS];                                      /* 0: not looked for yet */
    if (known[k]) return known[k] > 0;
    bool ok = there(pc_raw(k, "BIN")) && there(pc_raw(k, "SS")) && there(pc_archive(k, "DASH")) && there(pc_archive(k, "ST"))
        && there(pc_archive(k, "REAR"));
    if (ok && (amiga.menu || amiga.dashboards)) {
        static const char *const PART[] = { "dash", "dash.shp", ".b", ".ss", ".sb", ".st.p", ".sideview.shp", ".anim.shp",
                                            ".rear", ".rear.p", "logo.shp" };
        for (size_t i = 0; ok && i < SDL_arraysize(PART); i++) ok = there(am_file(k, PART[i]));
    }
    known[k] = ok ? 1 : -1;
    return ok;
}
