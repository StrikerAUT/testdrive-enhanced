/* The dented bonnet: after a crash against a car, the police or the rock face the bonnet of the car driven stands
 * folded up in the lower part of the windscreen, in 320 x 200 pixels like the cockpit. It is a sheet of facets over
 * a grid of bent points, lit from the upper left; the shades between a car's colours are dithered. The colours are
 * those of the car's body in the showroom: the Amiga's (Cars/<car>.ST) or the EGA version's (<car>SB.PES). */
#include "enh_hood.h"

#include <math.h>
#include <string.h>

#define SHADES 7
#define COLS   9
#define ROWS   4

static const u32 AMIGA_RAMP[5][SHADES] = {                 /* dark to light */
    { 0x330000, 0x660000, 0x881100, 0xBB1111, 0xEE2222, 0xFF5544, 0xFF9988 },   /* Countach: red */
    { 0x001111, 0x111122, 0x112233, 0x223344, 0x334455, 0x446677, 0x7799AA },   /* Lotus: dark steel blue */
    { 0x112211, 0x224433, 0x447766, 0x558877, 0x77AA99, 0x99CCBB, 0xDDFFEE },   /* Porsche: mint green */
    { 0x330000, 0x660000, 0x881100, 0xAA1111, 0xCC4433, 0xDD7766, 0xFFBBAA },   /* Testarossa: red */
    { 0x330000, 0x660000, 0x881100, 0xBB1111, 0xEE2222, 0xFF5544, 0xFF9988 },   /* Corvette: red */
};
static const u32 EGA_RAMP[5][SHADES] = {
    { 0x000000, 0xAA0000, 0xAA0000, 0xAA0000, 0xFF5555, 0xFF5555, 0xFFFFFF },
    { 0x000000, 0x000000, 0x0000AA, 0x0000AA, 0x0000AA, 0x5555FF, 0xFFFFFF },
    { 0x000000, 0x000000, 0x00AA00, 0x00AA00, 0x00AA00, 0x55FF55, 0xFFFFFF },
    { 0x000000, 0xAA0000, 0xAA0000, 0xAA0000, 0xFF5555, 0xFF5555, 0xFFFFFF },
    { 0x000000, 0xAA0000, 0xAA0000, 0xAA0000, 0xFF5555, 0xFF5555, 0xFFFFFF },
};

/* The sheet's points for a blow on the left: x and height above the window's edge in pixels, depth. Row 0 is the
 * torn front edge behind the fold, row 1 the fold, row 2 a crease in the side towards the driver, row 3 its
 * hinge at the windscreen. */
typedef struct { s16 x, h, z; } Pt;
static const Pt SHEET[ROWS][COLS] = {
    { { 38, 9, 60 }, { 60, 25, 62 }, { 86, 31, 58 }, { 116, 36, 64 }, { 154, 29, 60 }, { 190, 32, 64 }, { 222, 21, 60 },
      { 252, 22, 62 }, { 282, 8, 60 } },
    { { 24, 12, 40 }, { 50, 23, 46 }, { 80, 41, 38 }, { 114, 31, 50 }, { 150, 37, 40 }, { 188, 25, 48 }, { 226, 28, 40 },
      { 260, 17, 46 }, { 294, 11, 40 } },
    { { 10, 8, 20 }, { 42, 13, 18 }, { 88, 21, 24 }, { 110, 12, 15 }, { 146, 19, 24 }, { 194, 12, 17 }, { 224, 14, 22 },
      { 268, 8, 18 }, { 308, 7, 20 } },
    { { -6, 1, 0 }, { 34, 1, 0 }, { 74, 1, 0 }, { 112, 1, 0 }, { 152, 1, 0 }, { 196, 1, 0 }, { 236, 1, 0 },
      { 280, 1, 0 }, { 326, 1, 0 } },
};
/* The wings beside it, hardly bent. */
static const Pt WING[2][4] = {
    { { -30, 9, 40 }, { 26, 9, 44 }, { -40, -2, 0 }, { -4, -2, 0 } },
    { { 292, 8, 44 }, { 350, 7, 40 }, { 324, -2, 0 }, { 360, -2, 0 } },
};

static u32 layer[320 * 200];
static bool shown;

void hood_clear(void) { shown = false; }
const u32 *hood_layer(void) { return shown ? layer : NULL; }

typedef struct { double x, y, z; } P3;

/* A facet in one shade (0..SHADES - 1), the fraction dithered; lighter towards its top. */
static void facet(const P3 *a, const P3 *b, const P3 *c, const u32 *ramp, int base)
{
    static const u8 BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    double ux = b->x - a->x, uy = b->y - a->y, uz = b->z - a->z, vx = c->x - a->x, vy = c->y - a->y, vz = c->z - a->z;
    double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx, len = sqrt(nx * nx + ny * ny + nz * nz);
    double area = ux * vy - uy * vx;
    if (len < 1e-6 || fabs(area) < 1e-6) return;
    if (nz > 0) { nx = -nx; ny = -ny; nz = -nz; }          /* towards the driver (depth grows away) */
    double lit = (-0.55 * nx + 0.70 * ny - 0.46 * nz) / len;    /* y is the height here */
    double shade = -0.9 + 6.6 * (lit < 0 ? 0 : lit);
    double top = a->y > b->y ? a->y : b->y, low = a->y < b->y ? a->y : b->y;
    if (c->y > top) top = c->y;
    if (c->y < low) low = c->y;
    int y0 = (int)floor(low), y1 = (int)ceil(top);
    for (int h = y0 < 0 ? 0 : y0; h <= y1; h++) {
        int y = base - 1 - h;
        if (y < 0 || y >= 200) continue;
        for (int x = 0; x < 320; x++) {
            double px = x + 0.5 - a->x, py = h + 0.5 - a->y;
            double s = (px * vy - py * vx) / area, t = (ux * py - uy * px) / area;
            if (s < -1e-9 || t < -1e-9 || s + t > 1 + 1e-9) continue;
            double v = shade + 0.9 * ((h + 0.5 - low) / (top - low) - 0.5);
            int i = (int)floor(v + (BAYER[y & 3][x & 3] + 0.5) / 16.0);
            layer[y * 320 + x] = 0xFF000000u | ramp[i < 0 ? 0 : i >= SHADES ? SHADES - 1 : i];
        }
    }
}

/* A line of pixels between two points of the sheet; every `gap`th pixel is left out (0: none). */
static void line(const P3 *a, const P3 *b, u32 c, int gap, int base)
{
    int n = (int)ceil(fmax(fabs(b->x - a->x), fabs(b->y - a->y)));
    for (int i = 0; i <= n; i++) {
        double t = n ? (double)i / n : 0;
        int x = (int)floor(a->x + (b->x - a->x) * t), y = base - 1 - (int)floor(a->y + (b->y - a->y) * t);
        if (x < 0 || x >= 320 || y < 0 || y >= base || (gap && x % gap == 0)) continue;
        layer[y * 320 + x] = 0xFF000000u | c;
    }
}

void hood_make(int car, bool amiga_colours, bool left, double up, int base)
{
    if (car < 0 || car > 4) car = 0;
    const u32 *ramp = (amiga_colours ? AMIGA_RAMP : EGA_RAMP)[car];
    P3 p[ROWS][COLS];
    memset(layer, 0, sizeof layer);
    for (int w = 0; w < 2; w++) {
        P3 q[4];
        for (int i = 0; i < 4; i++) q[i] = (P3){ left ? WING[w][i].x : 320 - WING[w][i].x, WING[w][i].h, WING[w][i].z };
        facet(&q[0], &q[1], &q[3], ramp, base);
        facet(&q[0], &q[3], &q[2], ramp, base);
        line(&q[0], &q[1], ramp[SHADES - 2], 0, base);
    }
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++) {
            const Pt *s = &SHEET[r][c];
            p[r][c] = (P3){ left ? s->x : 320 - s->x, r == ROWS - 1 ? s->h : 7 + (s->h - 7) * up, s->z };
        }
    for (int r = 0; r < ROWS - 1; r++) {                   /* far to near */
        for (int c = 0; c < COLS - 1; c++) {
            const P3 *a = &p[r][c], *b = &p[r][c + 1], *d = &p[r + 1][c], *e = &p[r + 1][c + 1];
            if (c & 1) { facet(a, b, d, ramp, base); facet(b, e, d, ramp, base); }
            else { facet(a, b, e, ramp, base); facet(a, e, d, ramp, base); }
        }
        if (r == 0)
            for (int c = 0; c < COLS - 1; c++) line(&p[0][c], &p[0][c + 1], ramp[0], 0, base);
    }
    for (int c = 0; c < COLS - 1; c++) {
        line(&p[1][c], &p[1][c + 1], ramp[SHADES - 1], 0, base);            /* light on the fold's edge */
        if (c % 3 != 2) line(&p[2][c], &p[2][c + 1], ramp[0], 0, base);     /* creases */
    }
    line(&p[1][2], &p[2][2], ramp[SHADES - 1], 0, base);
    line(&p[1][3], &p[2][3], ramp[0], 0, base);
    line(&p[2][3], &p[3][4], ramp[0], 0, base);
    line(&p[1][5], &p[2][5], ramp[0], 0, base);
    for (int r = 0; r < ROWS - 1; r++) {                   /* the gaps to the wings and to the windscreen */
        line(&p[r][0], &p[r + 1][0], 0x101010, 0, base);
        line(&p[r][COLS - 1], &p[r + 1][COLS - 1], 0x101010, 0, base);
    }
    for (int x = 0; x < 320; x++) layer[(base - 1) * 320 + x] = 0xFF101010u;
    shown = true;
}
