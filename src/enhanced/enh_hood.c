/* The bonnet: while driving, a strip of it shows above the dashboard, a few pixels high and in each car's own shape
 * (hood_flat). The original shows none.
 *
 * The dented bonnet: after a crash against a car, the police or the rock face the bonnet of the car driven stands
 * folded up in the lower part of the windscreen, in 320 x 200 pixels like the cockpit. It is a sheet of facets over
 * a grid of bent points, lit from the upper left; the shades between a car's colours are dithered. The colours are
 * those of the car's body in the showroom: the Amiga's (Cars/<car>.ST) or the EGA version's (<car>SB.PES).
 *
 * The cars of Test Drive II (number TD2_HOOD + k) have pictures of their dented bonnet (td2_car_dent); only the strip is
 * made here, in the paint of those pictures. */
#include "enh_hood.h"
#include "../td2_cars.h"
#include "opel_hood.h"

#include <math.h>
#include <string.h>

#define SHADES 7
#define RAMPS  11
#define COLS   9
#define ROWS   4

static const u32 AMIGA_RAMP[RAMPS][SHADES] = {                 /* dark to light */
    { 0x330000, 0x660000, 0x881100, 0xBB1111, 0xEE2222, 0xFF5544, 0xFF9988 },   /* Countach: red */
    { 0x001111, 0x111122, 0x112233, 0x223344, 0x334455, 0x446677, 0x7799AA },   /* Lotus: dark steel blue */
    { 0x112211, 0x224433, 0x447766, 0x558877, 0x77AA99, 0x99CCBB, 0xDDFFEE },   /* Porsche: mint green */
    { 0x330000, 0x660000, 0x881100, 0xAA1111, 0xBB2211, 0xDD5544, 0xFFBBAA },   /* Testarossa: red */
    { 0x330000, 0x660000, 0x881100, 0xBB1111, 0xEE2222, 0xFF5544, 0xFF9988 },   /* Corvette: red */
    { 0x222222, 0x444455, 0x666677, 0x888899, 0xAAAABB, 0xCCCCDD, 0xFFFFFF },   /* XJ220: silver */
    { 0x222233, 0x666677, 0xAAAABB, 0xBBBBCC, 0xDDDDEE, 0xEEEEFF, 0xFFFFFF },   /* Opel GT, Test Drive II: white */
    { 0x000000, 0x111122, 0x222233, 0x333344, 0x444455, 0x666677, 0x9999AA },   /* black */
    { 0x663300, 0xAA6600, 0xDD9900, 0xFFBB00, 0xFFDD11, 0xFFEE33, 0xFFFFAA },   /* yellow */
    { 0x000044, 0x000088, 0x0000BB, 0x0000EE, 0x2222FF, 0x5555FF, 0xAAAAFF },   /* blue */
    { 0x000022, 0x000055, 0x000088, 0x0000AA, 0x0000CC, 0x2222FF, 0x7777FF },   /* dark blue */
};
static const u32 EGA_RAMP[RAMPS][SHADES] = {
    { 0x000000, 0xAA0000, 0xAA0000, 0xAA0000, 0xFF5555, 0xFF5555, 0xFFFFFF },
    { 0x000000, 0x000000, 0x0000AA, 0x0000AA, 0x0000AA, 0x0000AA, 0x5555FF },
    { 0x000000, 0x000000, 0x00AA00, 0x00AA00, 0x00AA00, 0x00AA00, 0x55FF55 },
    { 0x000000, 0xAA0000, 0xAA0000, 0xAA0000, 0xFF5555, 0xFF5555, 0xFFFFFF },
    { 0x000000, 0xAA0000, 0xAA0000, 0xAA0000, 0xFF5555, 0xFF5555, 0xFFFFFF },
    { 0x000000, 0x555555, 0x555555, 0xAAAAAA, 0xAAAAAA, 0xAAAAAA, 0xFFFFFF },
    { 0x000000, 0x555555, 0xAAAAAA, 0xAAAAAA, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF },
    { 0x000000, 0x000000, 0x000000, 0x555555, 0x555555, 0x555555, 0xAAAAAA },
    { 0x000000, 0xAA5500, 0xAA5500, 0xFFFF55, 0xFFFF55, 0xFFFF55, 0xFFFFFF },
    { 0x000000, 0x0000AA, 0x0000AA, 0x5555FF, 0x5555FF, 0x5555FF, 0x55FFFF },
    { 0x000000, 0x000000, 0x0000AA, 0x0000AA, 0x0000AA, 0x0000AA, 0x5555FF },
};

/* The paint and the shape (FLAT) of Test Drive II's cars, in the order of td2_cars.c. */
static const struct { u8 paint, shape; } TD2[TD2_CARS] = {
    { 0, 0 }, { 6, 2 }, { 0, 4 }, { 3, 3 }, { 0, 0 }, { 7, 1 }, { 8, 2 }, { 0, 6 }, { 9, 6 }, { 10, 6 }, { 5, 6 }, { 0, 6 },
};
#define TD2_GT500  10                                      /* white with a blue stripe before the passenger */
#define STRIPE_X   224

static const u32 *ramp_of(int car, bool amiga_colours)
{
    return (amiga_colours ? AMIGA_RAMP : EGA_RAMP)[car >= TD2_HOOD ? TD2[car - TD2_HOOD].paint : car];
}

u32 hood_colour(int car, bool amiga_colours, int shade) { return ramp_of(car, amiga_colours)[shade]; }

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

/* The bonnet as it is: its far edge as heights in pixels above the dashboard, seen from the driver's seat on the left;
 * the wings rise on both sides. `lines` are creases, x at the far edge (0: none). */
#define FLAT_PTS 12
static const struct { struct { s16 x; double h; } p[FLAT_PTS]; s16 lines[4]; } FLAT[7] = {
    /* Countach: a flat wedge with sharp edges */
    { { { -20, 2 }, { 8, 5 }, { 30, 6 }, { 48, 4 }, { 120, 4.6 }, { 175, 5 }, { 230, 4.6 }, { 268, 4 }, { 286, 6 }, { 304, 5 },
        { 330, 2 }, { 360, 1 } }, { 46, 128, 222, 270 } },
    /* Lotus: the lowest and flattest */
    { { { -20, 2 }, { 6, 4 }, { 24, 4.4 }, { 60, 4 }, { 120, 4.4 }, { 175, 4.8 }, { 230, 4.4 }, { 272, 4 }, { 296, 4.4 },
        { 312, 4 }, { 330, 2 }, { 360, 1 } }, { 58, 274, 0, 0 } },
    /* Porsche: the round wings with the headlamps stand high beside the low, straight lid, the same on both sides */
    { { { -24, 4.6 }, { 26, 9 }, { 76, 4.6 }, { 244, 4.6 }, { 294, 9 }, { 344, 4.6 }, { 400, 4.6 }, { 410, 4.6 }, { 420, 4.6 },
        { 430, 4.6 }, { 440, 4.6 }, { 450, 4.6 } }, { 0 } },
    /* Testarossa: wide, hardly curved */
    { { { -20, 3 }, { 4, 5.4 }, { 24, 6.4 }, { 46, 6 }, { 72, 5 }, { 120, 5 }, { 175, 5.4 }, { 230, 5 }, { 274, 5.2 }, { 294, 6.4 },
        { 312, 5.6 }, { 340, 3 } }, { 70, 262, 0, 0 } },
    /* Corvette: a straight lid between two gently arched wings, the same on both sides */
    { { { -40, 5 }, { 24, 7 }, { 84, 5 }, { 236, 5 }, { 296, 7 }, { 360, 5 }, { 400, 5 }, { 410, 5 }, { 420, 5 }, { 430, 5 },
        { 440, 5 }, { 450, 5 } }, { 0 } },
    /* XJ220: the long nose drops out of sight: a low, straight lid whose corners are bevelled towards the driver */
    { { { -20, 0.4 }, { 4, 0.4 }, { 30, 3.2 }, { 160, 3.4 }, { 290, 3.2 }, { 316, 0.4 }, { 340, 0.4 }, { 350, 0.4 }, { 360, 0.4 },
        { 370, 0.4 }, { 380, 0.4 }, { 390, 0.4 } }, { 0 } },
    /* the Muscle Cars of Test Drive II: a high, long lid with a bulge in the middle */
    { { { -40, 5.6 }, { 18, 6.6 }, { 52, 5.6 }, { 108, 5.6 }, { 128, 7 }, { 212, 7 }, { 232, 5.6 }, { 284, 5.6 }, { 312, 6.6 },
        { 360, 5.6 }, { 370, 5.6 }, { 380, 5.6 } }, { 0 } },
};
static u32 flat[320 * 200];
static bool flat_on;

void hood_clear(void) { shown = false; }
void hood_flat_off(void) { flat_on = false; }
const u32 *hood_layer(void) { return shown ? layer : flat_on ? flat : NULL; }

static double flat_height(int car, double x)
{
    int i = 0;
    while (i < FLAT_PTS - 2 && x > FLAT[car].p[i + 1].x) i++;
    double x0 = FLAT[car].p[i].x, x1 = FLAT[car].p[i + 1].x, t = (x - x0) / (x1 - x0);
    if (t > 1) t = 1;
    if (car != 0 && car != 5) t = t * t * (3 - 2 * t);     /* the Countach and the XJ220 have straight edges */
    return FLAT[car].p[i].h + (FLAT[car].p[i + 1].h - FLAT[car].p[i].h) * t;
}

void hood_flat(int car, bool amiga_colours, int base, int bottom)
{
    static const u8 BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    if (car < 0 || car >= TD2_HOOD + TD2_CARS) car = 0;
    const u32 *ramp = ramp_of(car, amiga_colours), *stripe = car == TD2_HOOD + TD2_GT500 ? EGA_RAMP[10] : NULL;
    bool td2 = car >= TD2_HOOD;                            /* its shape 6 is the Muscle Cars' */
    if (td2) car = TD2[car - TD2_HOOD].shape;
    if (car == OPEL_HOOD_CAR && !td2) {                    /* with its wipers (tools/opel_gt_cockpit.py) */
        memset(flat, 0, sizeof flat);
        for (int y = base - OPEL_HOOD_H; y < bottom; y++)
            for (int x = 0; x < 320; x++) {
                char c = y < base ? OPEL_HOOD[y - base + OPEL_HOOD_H][x] : '1';
                if (c == '.') continue;
                flat[y * 320 + x] = 0xFF000000u | (c == 'd' ? (amiga_colours ? 0x222222 : 0) : c == 'l' ? (amiga_colours ? 0x666666 : 0x555555)
                                                   : ramp[c - '0']);
            }
        flat_on = true;
        return;
    }
    int edge = !amiga_colours && ramp[SHADES - 1] != 0xFFFFFF ? SHADES - 1 : SHADES - 2;    /* the light on the edge */
    memset(flat, 0, sizeof flat);
    for (int x = 0; x < 320; x++) {
        double h = flat_height(car, x + 0.5), slope = car >= 4 ? 0 : flat_height(car, x + 2.5) - flat_height(car, x - 1.5);
        if (car == 2 && x >= 160) slope = -slope;          /* the Porsche's wings are lit alike */
        int top = (int)floor(h + 0.5);
        for (int y = base - top; y < bottom; y++) {
            double up = (base - 0.5 - y) / h;              /* 0 at the dashboard .. 1 at the far edge */
            double v = 2.1 + 2.0 * (up < 0 ? 0 : up) + 1.4 * slope;    /* the light comes from the upper left; the
                                                                        * Corvette's and the XJ220's are even, for a smooth lid */
            int i = (int)floor(v + (BAYER[y & 3][(car == 2 && x >= 160 ? 319 - x : x) & 3] + 0.5) / 16.0);
            i = i < 1 ? 1 : i > SHADES - 2 ? SHADES - 2 : i;
            if (y == base - top) i = slope < -0.5 ? SHADES - 3 : edge;
            flat[y * 320 + x] = 0xFF000000u | (stripe && x >= STRIPE_X ? stripe : ramp)[i];
        }
    }
    for (int l = 0; l < 4 && FLAT[car].lines[l]; l++) {    /* they run towards the vanishing point, about (112, 72) */
        double x = FLAT[car].lines[l], dx = (x - 112) / (base - 72.0);
        int top = (int)floor(flat_height(car, x) + 0.5);
        for (int k = 1; k < top; k++) {
            int px = (int)floor(x + dx * k), y = base - top + k;
            if (px >= 0 && px < 320) flat[y * 320 + px] = 0xFF000000u | ramp[1];
        }
    }
    flat_on = true;
}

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
    if (car >= TD2_HOOD) {
        shown = td2_car_dent(car - TD2_HOOD, layer);
        return;
    }
    if (car < 0 || car > OPEL_HOOD_CAR) car = 0;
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
