/* Enhanced renderer. Not bound by the faithful-port rules in ENGINE.md.
 *
 * The original frame (projection, road buffer, mirror, overlays, dashboard) still runs every frame, so
 * game state and the cockpit behave as before. This module renders the road window (rows 19..110) again
 * on the host side and lays it over the EGA frame through gfx_set_overlay():
 *   - 126 road rows instead of 40, using the original geometry (depth Z = 34 + 15 t, road half-width
 *     10125 / Z px, x = 120 + 150 X / Z, y = 70 - 180 Y / dist), with distance haze;
 *   - smooth motion: the car's progress inside the current road unit (DS:0912) moves the rows, and the
 *     lateral position and heading, which the simulation only updates per unit, are smoothed;
 *   - output at a multiple of 320x200 (gfx_output_scale), supersampled 2x2 (4x4 at scale 1), rendered in
 *     horizontal bands on the host worker pool; a depth buffer for sprite occlusion (crests, the cliff);
 *   - a sky with mountains and a valley floor below a lowered horizon on the open side, the original's
 *     slanted rock face on the other side and a hillside under the left road edge;
 *   - the original sprites decoded from their plane data and scaled with distance;
 *   - Test Drive II's distance and time readout (top right), 8 Hz emulation of the frame-counted gear-box
 *     delay, own crash sequence;
 *   - AMIGA (--amiga, ../amiga_opts.h): the Amiga release's projection, sky, cliffs, wide roads and signs, drawn
 *     by this renderer with the Amiga disk's art (../amiga/abridge.h).
 * Pixels that the original draws over the road window are left to the EGA image: the mirror, the
 * ticket and the status text (computed coverage) and anything drawn on screen after the road buffer
 * was presented (VRAM compared against a snapshot taken at that moment).
 */
#include "enhanced.h"
#include "enh_amiga_dash.h"
#include "enh_hood.h"
#include "jeep.h"
#include "police.h"
#include "rx7_driver.h"
#include "../amiga_opts.h"
#include "../amiga/abridge.h"
#include "../course.h"
#include "../crash_sound.h"
#include "../euro_truck.h"
#include "../audi.h"
#include "../opel_gt.h"
#include "../log_truck_ega.h"
#include "../scenery.h"
#include "../td2_cars.h"
#include "../host.h"
#include "../symbols.h"
#include "../game/game.h"
#include "../game/flow.h"
#include "../game/sim_amiga.h"
#include "../platform/gfx.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* The road window: rows 19..110 as the original's, or with the Amiga dashboards (AMIGA) the Amiga's 0..116 */
#define DOS_Y0    19
#define DOS_Y1    111
static int win_y0 = DOS_Y0, win_y1 = DOS_Y1;
#define WIN_Y0    win_y0
#define WIN_Y1    win_y1
#define WIN_H     (WIN_Y1 - WIN_Y0)
#define NROWS     126               /* road rows drawn (the original draws 40) */
#define EYE_ROW   (70.0 - fall_pitch)   /* eye level */
#define HORIZON   (EYE_ROW + horizon_down)   /* horizon row on the open side */
#define VALLEY_H  600.0             /* camera height above the valley floor, road Y units */
#define RIM_H     7.0               /* dark rim under the left road edge, road Y units */
#define HILL_LEAN (150.0 / 180.0)   /* hillside under the left edge: 1:1 slope, screen px per px */
#define CLIFF_LEAN (23.0 / 114.0)   /* slant of the rock face, screen px per px (the clfo sprite) */
#define CLIFF_JAG 2.5               /* deepest notch in the rock face's edge, screen px */
#define JAG_FOOT  6.0               /* notches fade in over this height from the road edge, screen px */
#define ROAD_HW   67.5              /* road half-width in X units (10125 / 150) */
#define Z_EPS     18.0f             /* sprite depth tolerance (a bit more than one road unit) */
#define Z_INF     1e30f
#define REC(b, k) DSB((u16)(0x2B70 + ((u16)(b) << 2) + (k)))   /* road record table */

enum { OP_COPY, OP_OR, OP_AND, OP_XOR };

static bool active, dirty;
/* Falling down the hillside on the left (fall_down): how far the car is off its place, in X units to the left, Y
 * units down and road units ahead, and the nose's dip in rows. */
static double fall_x, fall_y, fall_ahead, fall_pitch;
/* The horizon below the eye level: the road is high above a valley, or on level land (update_view). */
static double horizon_down = 12;
#define FALL_DOWN 33.0            /* the depth of the fall */

/* Resolution: output OK x (320 x WIN_H), rendered at SSF x SSF samples per output pixel, so Q internal
 * pixels per original pixel. Buffers are (re)allocated by ensure_buffers(). */
static int OK, SSF, Q, OW, OH, RW, RH;

static u32   *col;                  /* RW x RH */
static u8    *mat;                  /* 3-bit colour index the original would hold (for sprite ops) */
static float *zbuf;
static u8    *row_claimed;          /* RH: scanline already has its nearest road row, bits: left, right */
static int   *row_filled;           /* RH: pixels written on the scanline (each at most once) */
static int   *row_suffix;           /* RH: columns [row_suffix, RW) of the scanline are all written */
static u32   *sky;                  /* RH */
static double *cliff_jag, *hill_jag;   /* RH: notch depth of the rock face's / hillside's edge, screen px */
static float *far_top, *near_top, *snow;   /* RW: mountain outlines */
static u32   *valley, *soft, *out;  /* OW x OH */
static u8    cover[320 * 200];      /* 1 = show the EGA image */
static u8    vram_snap[4][40 * 200];     /* the EGA planes when the road buffer was presented */

/* ------------------------------------------------------------------------------------------------ */
/* colours                                                                                          */

typedef struct { float r, g, b; } Rgb;

static Rgb hex(u32 v) { return (Rgb){ (v >> 16 & 255) / 255.0f, (v >> 8 & 255) / 255.0f, (v & 255) / 255.0f }; }
static Rgb mix(Rgb a, Rgb b, float t) { return (Rgb){ a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t }; }
static u32 pack(Rgb c)
{
    int r = (int)(c.r * 255.0f + 0.5f), g = (int)(c.g * 255.0f + 0.5f), b = (int)(c.b * 255.0f + 0.5f);
    r = r < 0 ? 0 : r > 255 ? 255 : r;
    g = g < 0 ? 0 : g > 255 ? 255 : g;
    b = b < 0 ? 0 : b > 255 ? 255 : b;
    return (u32)(r << 16 | g << 8 | b);
}
static u32 blend(u32 a, u32 b, float t)
{
    int it = (int)(t * 256.0f);
    int ar = (int)(a >> 16 & 255), ag = (int)(a >> 8 & 255), ab = (int)(a & 255);
    int br = (int)(b >> 16 & 255), bg = (int)(b >> 8 & 255), bb = (int)(b & 255);
    return (u32)((ar + (((br - ar) * it) >> 8)) << 16 | (ag + (((bg - ag) * it) >> 8)) << 8
                 | (ab + (((bb - ab) * it) >> 8)));
}

static const u32 C_HAZE = 0xC6E2EC, C_SKY_TOP = 0x4E9BDE, C_SKY_LOW = 0xCBEAF4;
static const u32 C_MTN_FAR = 0x8FAAC2, C_MTN_NEAR = 0x6A8599;
static const u32 C_FIELD_A = 0x4F7A3A, C_FIELD_B = 0x7F9A4C, C_FIELD_C = 0x9A8E58, C_WOOD = 0x2F5530;
static const u32 C_RIM = 0x241C16, C_HILL_TOP = 0x4A4630, C_HILL = 0x5F6A3A;
static const u32 C_ROAD_A = 0x1E1E22, C_ROAD_B = 0x27272C, C_SHLD_A = 0x5C5C5C, C_SHLD_B = 0x4C4C4C;
static const u32 C_DASH = 0xF2F2F2;

#define ZLUT_STEP 4.0
#define ZLUT_N    512
static float haze_lut[ZLUT_N];
static u16   to_linear[256];              /* sRGB byte -> linear 0..4095 */
static u8    to_srgb[4096];

static void init_luts(void)
{
    for (int i = 0; i < ZLUT_N; i++) {
        double z = i * ZLUT_STEP, a = (z - 300.0) / 1700.0;
        a = a < 0 ? 0 : a > 1 ? 1 : a;
        haze_lut[i] = (float)(0.6 * pow(a, 0.9));
    }
    for (int i = 0; i < 256; i++) {
        double c = i / 255.0;
        c = c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
        to_linear[i] = (u16)(c * 4095.0 + 0.5);
    }
    for (int i = 0; i < 4096; i++) {
        double c = i / 4095.0;
        c = c <= 0.0031308 ? c * 12.92 : 1.055 * pow(c, 1.0 / 2.4) - 0.055;
        to_srgb[i] = (u8)(c * 255.0 + 0.5);
    }
}

static int zlut_idx(double z)
{
    int i = (int)(z / ZLUT_STEP);
    return i < 0 ? 0 : i >= ZLUT_N ? ZLUT_N - 1 : i;
}
static float haze_of(double z) { return haze_lut[zlut_idx(z)]; }

static u32 hazed(u32 c, double z) { return blend(c, C_HAZE, haze_of(z)); }
/* The road keeps more contrast in the distance than the scenery around it. */
static u32 road_hazed(u32 c, double z) { return blend(c, C_HAZE, 0.65f * haze_of(z)); }

/* ------------------------------------------------------------------------------------------------ */
/* noise                                                                                            */

static u32 hash32(u32 x)
{
    x ^= x >> 16; x *= 0x7FEB352Du;
    x ^= x >> 15; x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}
static double h01(u32 x) { return (hash32(x) & 0xFFFFFF) / 16777216.0; }
static double smooth(double t) { return t * t * (3.0 - 2.0 * t); }

/* 1-D value noise, periodic over `period` cells */
static double noise1(double u, long period, u32 seed)
{
    double fl = floor(u);
    long a = (((long)fl % period) + period) % period, b = (a + 1) % period;
    double t = smooth(u - fl);
    double va = h01((u32)a * 0x9E3779B1u + seed), vb = h01((u32)b * 0x9E3779B1u + seed);
    return va + (vb - va) * t;
}

static double noise2(double x, double y, u32 seed)
{
    double fx = floor(x), fy = floor(y);
    u32 ix = (u32)(s32)fx, iy = (u32)(s32)fy;
    double tx = smooth(x - fx), ty = smooth(y - fy);
    double v00 = h01((ix * 0x9E3779B1u) ^ (iy * 0x85EBCA77u) ^ seed);
    double v10 = h01(((ix + 1) * 0x9E3779B1u) ^ (iy * 0x85EBCA77u) ^ seed);
    double v01 = h01((ix * 0x9E3779B1u) ^ ((iy + 1) * 0x85EBCA77u) ^ seed);
    double v11 = h01(((ix + 1) * 0x9E3779B1u) ^ ((iy + 1) * 0x85EBCA77u) ^ seed);
    double a = v00 + (v10 - v00) * tx, b = v01 + (v11 - v01) * tx;
    return a + (b - a) * ty;
}

/* ------------------------------------------------------------------------------------------------ */
/* view state                                                                                       */

/* wr: the right half of the road as a multiple of the left (1 = the usual road; Amiga wide roads up to 2) */
/* tun: the road unit in front of the row lies in a tunnel; light: how bright it is there, 1 = daylight */
typedef struct { double Z, X, Y, sx, sy, hw, wr; u8 obj, cnt; bool tun; float light;
                 u8 side[2]; float rock[2], shore; } Row;         /* left, right of the unit in front (../course.h) */

static Row      rows[NROWS + 1];
static int      nrows = NROWS;             /* rows in use: the Amiga projection reaches the haze in fewer */
static double   frac;                      /* car progress through its road unit, 0..1 */
static u16      base_pos;                  /* road unit of row 0 */
static double   sm_carx, sm_head;          /* smoothed car_x/8 and view heading (deg*256) */
static bool     sm_valid;
static uint64_t last_ns;
static u16      world_pos;                 /* road unit up to which world_* is integrated */
static u16      stage_end;                 /* road unit at which the stage ends (sim_lookahead finds its 0xFF) */
static double   world_head;                /* road direction, degrees (loops; only used for scenery) */
static double   world_x, world_z;          /* road position in Z units */
static double   view_deg;                  /* camera direction, degrees */
static double   cam_x, cam_z;
static uint64_t emu_next_ns;
static bool     emu_frame;                 /* an emulated 8 Hz frame elapsed this frame */

typedef struct { u16 pos; uint64_t since; bool fade; } SlotFade;
static SlotFade fades[10];
static u32      car_id[10];                /* the car that fades[] and trk_car[] of the slot belong to */

/* Extrapolation between simulation steps. The simulation moves the car 12.5 times a second (sim.c: the
 * 100 Hz driving ISR steps on every eighth tick), so the snapshot the renderer reads only changes that
 * often; drawn straight, the road jumps once per step and stands still in between. Every moving thing is
 * therefore carried on from the last step by the fraction of a step that has elapsed, using the distance
 * it covered over the step before (step_alpha, Track.ds), and the jump is spread over the frames. */
#define SIM_STEP_NS 80000000.0                 /* one 12.5 Hz simulation step */

typedef struct { bool valid; u16 pos; s16 sub; double ds; } Track;   /* ds: units advanced last step */

static Track trk_player, trk_car[10], trk_cop;
static double step_alpha;                  /* progress through the current step, 0..1 */
static uint64_t step_ns;                   /* when the current step was first seen */
static double view_ahead;                  /* the camera's extrapolation, in units, against base_pos + frac
                                            * built from the raw snapshot (negative once a unit was carried) */
static int pos_carry;                      /* whole units the extrapolation is ahead of the simulation */

static void track_reset(void)
{
    trk_player.valid = false;
    trk_cop.valid = false;
    for (int j = 0; j < 10; j++) trk_car[j].valid = false;
    step_alpha = 0;
    step_ns = 0;
}

/* Advance of (pos, sub) over the last step, in road units (negative: `oncoming`). sub counts down from 89 within a unit. */
static void track_step(Track *k, u16 pos, s16 sub, bool oncoming)
{
    if (!k->valid) {
        *k = (Track){ true, pos, sub, 0.0 };
        return;
    }
    double d = (double)(s16)(u16)(pos - k->pos) + (k->sub - sub) / 90.0;
    if (oncoming) d = -d;
    if (d < 0 || d > 8) d = 0;               /* a reset: no extrapolation */
    k->ds = oncoming ? -d : d;
    k->pos = pos;
    k->sub = sub;
}

/* The sub-unit of the car in traffic slot j, counting as the player's: an oncoming car's (slots 0..4) counts down the other
 * way, towards the unit's near end. */
static s16 car_sub(int j)
{
    s16 sub = DSS((u16)(DS_r_traffic_slots + 8 * j + 2));
    return j < 5 ? (s16)(89 - sub) : sub;
}

/* A new car takes the first slot of its direction and the others move up: what is known of a car goes with it. */
static void follow_cars(void)
{
    if (memcmp(car_id, scene_car_id, sizeof car_id) == 0) return;
    SlotFade f[10] = { 0 };
    Track k[10] = { 0 };
    for (int j = 0; j < 10; j++)
        for (int i = 0; i < 10; i++)
            if (car_id[i] == scene_car_id[j]) { f[j] = fades[i]; k[j] = trk_car[i]; break; }
    memcpy(fades, f, sizeof fades);
    memcpy(trk_car, k, sizeof trk_car);
    memcpy(car_id, scene_car_id, sizeof car_id);
}

/* How far the thing tracked by k has moved since its step, in road units. */
static double track_ahead(const Track *k) { return k->valid ? step_alpha * k->ds : 0.0; }

typedef struct { s16 x0, y0, x1, y1; } Crack;
static Crack cracks[128];
static int   ncracks;

/* Road byte of unit p. End of stage (0xFF) and the original's end-of-road rule read as record 0. */
static u8 road_rec(u16 p, bool *ended)
{
    if (*ended) return 0;
    u8 b = DSB(p);
    if (b == 0xFF) { *ended = true; return 0; }
    if (DSB(DS_g_stageEvent) != 0 && !((s16)p < (s16)DSW(DS_stage_end_pos))) return 0;
    return b < 0x80 ? b : 0;                               /* the mountain road's end at 0x6D */
}

static double sin15(double acc)                /* 15 * sin of an 8.8 fixed degree accumulator */
{
    double deg = fmod(acc / 256.0 + 128.0, 256.0);
    if (deg < 0) deg += 256.0;
    return 15.0 * sin((deg - 128.0) * M_PI / 180.0);
}

static double depth_of(double t) { return 34.0 + 15.0 * t; }   /* original table for t >= 1 */

static void project(Row *r)
{
    double Z = r->Z < 1.0 ? 1.0 : r->Z;
    double sx = 120.0 + 150.0 * r->X / Z;
    r->sx = sx < -4000 ? -4000 : sx > 4000 ? 4000 : sx;
    r->hw = 10125.0 / Z;
    /* PORT: the original divides by sqrt(X^2 + Z^2); plain Z keeps road edges straight near the car */
    double sy = EYE_ROW - 180.0 * r->Y / Z;
    r->sy = sy < -600 ? -600 : sy > 900 ? 900 : sy;
}

static void update_view(void)
{
    uint64_t now = host_time_ns();
    double dt = last_ns ? (double)(now - last_ns) / 1e9 : 0.0;
    last_ns = now;
    if (dt > 0.25) dt = 0.25;

    double tx = DSS(DS_car_x) / 8.0 + fall_x, th = DSS(DS_view_heading);
    if (!sm_valid) { sm_carx = tx; sm_head = th; sm_valid = true; }
    double k = 1.0 - exp(-dt / 0.045);
    sm_carx += (tx - sm_carx) * k;
    sm_head += (th - sm_head) * k;

    follow_cars();
    base_pos = DSW(DS_r_road_ptr);
    s16 sub = DSS(DS_r_subpos);
    /* a snapshot that differs from the last one is a new simulation step: note when it arrived and how far
     * everything moved over the step before it */
    if (!trk_player.valid || base_pos != trk_player.pos || sub != trk_player.sub) {
        track_step(&trk_player, base_pos, sub, false);
        for (int j = 0; j < 10; j++) {
            u16 si = (u16)(DS_r_traffic_slots + 8 * j);
            u16 p = DSW(si);
            if (p == 0) trk_car[j].valid = false;
            else track_step(&trk_car[j], p, car_sub(j), j < 5);
        }
        u8 cst = DSB(DS_r_cop_state);
        if (cst == 0 || cst == 7) trk_cop.valid = false;
        else track_step(&trk_cop, DSW(DS_r_cop_pos), DSS(DS_r_cop_sub), false);
        step_ns = now;
    }
    step_alpha = step_ns && now > step_ns ? (double)(now - step_ns) / SIM_STEP_NS : 0.0;
    if (step_alpha > 1) step_alpha = 1;                    /* a late step: wait for it rather than overshoot */

    u16 raw_pos = base_pos;                                /* the unit the simulation is in */
    frac = (89.0 - sub) / 90.0 + track_ahead(&trk_player) + fall_ahead;
    view_ahead = track_ahead(&trk_player) + fall_ahead;
    pos_carry = 0;
    while (frac >= 1.0) {                                  /* the extrapolation crossed into the next unit */
        base_pos++;
        pos_carry++;
        frac -= 1.0;
        view_ahead -= 1.0;
    }
    if (frac < 0) frac = 0;
    if (frac > 0.999) frac = 0.999;

    /* World direction/position along the road, for scenery parallax. Only the simulation's own units are
     * integrated into world_*: a unit the extrapolation crossed is carried in the local copy below, because
     * the next step may still be in the unit before it and world_* must not walk backwards. */
    s16 adv = (s16)(u16)(raw_pos - world_pos);
    if (adv < 0 || adv > 400) world_pos = raw_pos;
    while (world_pos != raw_pos) {
        bool e = false;
        u8 b = road_rec(world_pos, &e);
        world_head += (s8)REC(b, 1) * 64.0 / 256.0;
        double a = world_head * M_PI / 180.0;
        world_x += 15.0 * sin(a);
        world_z += 15.0 * cos(a);
        world_pos++;
    }
    double head = world_head, wx = world_x, wz = world_z;
    for (int i = 0; i < pos_carry; i++) {
        bool e = false;
        u8 b = road_rec((u16)(raw_pos + i), &e);
        head += (s8)REC(b, 1) * 64.0 / 256.0;
        double a = head * M_PI / 180.0;
        wx += 15.0 * sin(a);
        wz += 15.0 * cos(a);
    }
    double low = course_height(base_pos), next = course_height((u16)(base_pos + 1));
    low += (next - low) * frac;
    horizon_down = 1.5 + 10.5 * low * low * (3 - 2 * low);
    bool e = false;
    u8 b1 = road_rec(base_pos, &e);
    double c1 = (s8)REC(b1, 1) * 64.0 / 256.0;
    double a = (head + frac * c1) * M_PI / 180.0;
    cam_x = wx + frac * 15.0 * sin(a);
    cam_z = wz + frac * 15.0 * cos(a);
    view_deg = head + frac * c1 - sm_head / 256.0;

    if (now >= emu_next_ns) {
        emu_frame = true;
        emu_next_ns = (emu_next_ns == 0 || now > emu_next_ns + 250000000ull) ? now + 125000000ull
                                                                             : emu_next_ns + 125000000ull;
    } else {
        emu_frame = false;
    }
}

/* AMIGA wide roads: the record's first byte (DOS "flag", unused there) is the Amiga's width code, hi nibble
 * left, lo nibble right, half-width 0x140 + 0x40 n; 0xFF keeps the width of the row before (drive_scene.md §4.3
 * row_widths). The shipped codes are 0x22..0x29: the left half is always 0x1C0, the right one 0x1C0..0x380. */
#define AMIGA_HALF_NORMAL 0x1C0
#define AMIGA_LANE_MARKS  0x224                /* right halves wider than this get lane marks (draw_lane_marks) */
static double width_of(u8 code) { return (0x140 + 0x40 * (code & 15)) / (double)AMIGA_HALF_NORMAL; }

/* The right half-width factor in force at unit p: the last width code at or before it (the simulation's). */
static double width_at(u16 p) { return amiga_road_width(p); }
static void row_sides(Row *r, u16 pos)
{
    for (int d = 0; d < 2; d++) {
        r->side[d] = (u8)course_side(pos, d ? 1 : -1);
        r->rock[d] = course_rock(pos, d ? 1 : -1);
    }
    r->shore = course_shore(pos);
    if (r->shore < NO_SEA) r->shore *= (float)(0.8 + 0.4 * noise1(pos / 9.0, 1L << 20, 0x5EA));   /* a winding coast */
}
static float light_at(u16 pos);              /* in a tunnel (below) */

/* AMIGA projection (drive_scene.md §4.3, the road walker 0x1E314). On the Amiga each row is 1/0.910 times as deep
 * as the one before (row_scale_step, 0xE8F5), and the slope gathers pitch * (0.28 - scale / 4) per row, clamped by
 * the row's slope_clamp (D:0B38), lifting the road by slope * scale / 4 px. In this renderer's terms a scale s is
 * the depth 24.3 / s (the Amiga's road at s = 1 is 448 px half-wide and 89 px below its horizon, this one's
 * 10125 / Z and 2160 / Z), so a row lifts the road by 0.03375 * slope Y units.
 *
 * Taken as it is, that can't be driven here: the Amiga's own simulation goes with its picture, but the car is the
 * DOS simulation's. The first 7 rows lie under the dashboard, so the road seen was that far ahead of the car, and
 * the rows near it are so close together (4 units of depth, the DOS road's are 15) that several bends at once
 * wind through the foreground. So the DOS road's depths are kept up to the one where its rows are as far apart as
 * the Amiga's (join below, 8.3 units ahead: 15 units of depth are 1/0.910 there, the two meet without a kink),
 * and the Amiga's are used beyond. Sideways the road runs as in walk_road, 2 sin(heading) X units per unit of
 * depth: up to there the two roads are the same, and so is the steering. */
#define AMIGA_ZSCALE  24.3                    /* the depth of scale 1 */
#define AMIGA_ZSTEP   (65536.0 / 0xE8F5)
#define AMIGA_ZMAX    292000.0                /* 88 units ahead, past the first sight of a car: the rows after it are not
                                               * walked */
static const u8 AMIGA_SLOPE_CLAMP[16] = { 0, 0, 1, 1, 2, 2, 3, 5, 8, 10, 15, 20, 25, 30, 35, 40 };

static double amiga_depth(double t)
{
    const double join = 15.0 / log(AMIGA_ZSTEP);
    double tj = (join - depth_of(0)) / 15.0;
    return t < tj ? depth_of(t) : join * pow(AMIGA_ZSTEP, t - tj);
}

static void walk_road_amiga(void)
{
    const double lstep = log(AMIGA_ZSTEP);
    bool ended = false, e0 = false;
    u8 phase = (u8)(DSB(DS_road_anim_counter) + pos_carry);
    u8 b1 = road_rec(base_pos, &e0);
    double wr = width_at(base_pos);
    /* the first row's own curve and pitch fade out as the car moves through its unit, as in walk_road */
    double head = sm_head - frac * (s8)REC(b1, 1) * 64.0;
    double h1 = head + (s8)REC(b1, 1) * 64.0;
    if (h1 < -0x4B00) h1 = -0x4B00;
    if (h1 > 0x4B00) h1 = 0x4B00;
    double slope = -frac * (s8)REC(b1, 2) * (0.28125 - AMIGA_ZSCALE / amiga_depth(1 - frac) / 4.0);
    rows[0] = (Row){ .Z = amiga_depth(-frac), .X = sm_carx - frac * 2.0 * sin15(h1), .Y = fall_y - 12.0, .wr = wr };
    project(&rows[0]);
    nrows = NROWS;
    for (int i = 1; i <= NROWS; i++) {
        u8 b = road_rec((u16)(base_pos + i - 1), &ended);
        Row *r = &rows[i], *p = &rows[i - 1];
        r->Z = amiga_depth(i - frac);
        double dz = r->Z - p->Z;
        head += (s8)REC(b, 1) * 64.0;
        if (head < -0x4B00) head = -0x4B00;
        if (head > 0x4B00) head = 0x4B00;
        slope += (s8)REC(b, 2) * (0.28125 - AMIGA_ZSCALE / r->Z / 4.0);
        int n = (int)(log(r->Z / AMIGA_ZSCALE) / lstep);   /* the Amiga's row of that depth */
        double clamp = n < 0 ? 0.0 : n < 16 ? AMIGA_SLOPE_CLAMP[n] : 40.0;
        if (slope < -clamp) slope = -clamp;
        if (slope > clamp) slope = clamp;
        r->X = p->X + 2.0 * sin15(head) * dz / 15.0;
        r->Y = p->Y + 0.03375 * slope * dz / (lstep * r->Z);   /* per row of the Amiga's */
        r->obj = course_object((u16)(base_pos + i - 1), REC(b, 3));
        r->cnt = (u8)(phase + i - 1);
        if (course_translated()) wr = width_at((u16)(base_pos + i - 1));
        else if (amiga.wide_roads && REC(b, 0) != 0xFF) wr = width_of(REC(b, 0));
        r->wr = wr;
        r->tun = course_tunnel((u16)(base_pos + i - 1));
        r->light = light_at((u16)(base_pos + i - 1));
        row_sides(r, (u16)(base_pos + i - 1));
        project(r);
        if (r->Z > AMIGA_ZMAX) {
            nrows = i;
            break;
        }
    }
}

/* Walks the road like 0x2054, but NROWS rows, continuous depth and float trigonometry. The first
 * record's contribution is faded out as the car moves through its unit, so that at frac = 1 row i
 * matches row i-1 of the next unit. */
static void walk_road(void)
{
    if (amiga.projection) {
        walk_road_amiga();
        return;
    }
    nrows = NROWS;
    double wr = width_at(base_pos);
    bool ended = false, e0 = false;
    /* The counter steps once per road unit (sim.c: sim_advance_unit), so a unit the extrapolation crossed
     * has to be added here; otherwise the dashes, poles and roadside pieces, which are keyed to it, would
     * sit one unit out until the simulation caught up and then snap back. */
    u8 phase = (u8)(DSB(DS_road_anim_counter) + pos_carry);
    u8 b1 = road_rec(base_pos, &e0);
    double head = sm_head - frac * (s8)REC(b1, 1) * 64.0;
    double slope = -frac * (s8)REC(b1, 2) * 4.0;

    /* row 0 lies one unit behind row 1 on the same depth line, below the window; the car (lateral
     * offset sm_carx, height -12) is at depth 0 between them */
    double h1 = head + (s8)REC(b1, 1) * 64.0;
    if (h1 < -0x4B00) h1 = -0x4B00;
    if (h1 > 0x4B00) h1 = 0x4B00;
    double dx1 = 2.0 * sin15(h1), dy1 = sin15(slope + (s8)REC(b1, 2) * 4.0);
    rows[0] = (Row){ .Z = depth_of(-frac), .X = sm_carx - frac * dx1, .Y = fall_y - 12.0 - frac * dy1, .wr = wr };
    project(&rows[0]);
    for (int i = 1; i <= NROWS; i++) {
        u8 b = road_rec((u16)(base_pos + i - 1), &ended);
        Row *r = &rows[i], *p = &rows[i - 1];
        slope += (s8)REC(b, 2) * 4.0;
        head += (s8)REC(b, 1) * 64.0;
        if (head < -0x4B00) head = -0x4B00;
        if (head > 0x4B00) head = 0x4B00;
        r->X = p->X + 2.0 * sin15(head);
        r->Y = p->Y + sin15(slope);
        r->Z = depth_of(i - frac);
        r->obj = course_object((u16)(base_pos + i - 1), REC(b, 3));
        r->cnt = (u8)(phase + i - 1);
        if (course_translated()) wr = width_at((u16)(base_pos + i - 1));
        else if (amiga.wide_roads && REC(b, 0) != 0xFF) wr = width_of(REC(b, 0));
        r->wr = wr;
        r->tun = course_tunnel((u16)(base_pos + i - 1));
        r->light = light_at((u16)(base_pos + i - 1));
        row_sides(r, (u16)(base_pos + i - 1));
        project(r);
    }
}

/* Interpolated road centre at depth d (row i has depth i - frac). */
static bool sample_road(double d, double *X, double *Y, double *Z)
{
    double u = d + frac;
    if (u < 0 || u >= nrows) return false;
    int i = (int)u;
    double s = u - i;
    const Row *a = &rows[i], *b = &rows[i + 1];
    *X = a->X + (b->X - a->X) * s;
    *Y = a->Y + (b->Y - a->Y) * s;
    *Z = a->Z + (b->Z - a->Z) * s;
    return true;
}

static double screen_x(double X, double Z) { return 120.0 + 150.0 * X / (Z < 1 ? 1 : Z); }
static double screen_y(double Y, double Z) { return EYE_ROW - 180.0 * Y / (Z < 1 ? 1 : Z); }

/* ------------------------------------------------------------------------------------------------ */
/* road: drawn near to far; a pixel is written once (zbuf == Z_INF means empty). All passes work on  */
/* a band of internal scanlines [b0, b1) so that bands can run in parallel.                         */

static int ss_col(double x) { return (int)ceil(x * Q - 0.5); }
static int ss_row(double y) { return (int)ceil((y - WIN_Y0) * Q - 0.5); }
static double row_y(int r) { return WIN_Y0 + (r + 0.5) / Q; }

static void clear_rows(int b0, int b1)
{
    for (size_t i = (size_t)b0 * RW; i < (size_t)b1 * RW; i++) zbuf[i] = Z_INF;
    for (int r = b0; r < b1; r++) {
        row_claimed[r] = 0;
        row_filled[r] = 0;
        row_suffix[r] = RW;
    }
}

static void put(int r, int x, u32 c, u8 m, float z)
{
    size_t p = (size_t)r * RW + x;
    col[p] = c;
    mat[p] = m;
    zbuf[p] = z;
    row_filled[r]++;
}

static u32 cliff_tab[ZLUT_N];              /* cliff colour per haze step */

/* The hole of the tunnel's portal: from outside, what is in the tunnel is seen through it only. NULL: no limit. */
typedef struct { double x, y, hw, wr, px; } Hole;          /* the middle of the road there; px: 180 / Z */
static _Thread_local const Hole *hole;

#define TUN_H     76.0              /* the tunnel's height, road Y units (the driver's eye is 12 up, the lorry with logs 67 high) */
#define TUN_BEND  50.0              /* above this its walls lean in, to TUN_TOP of their distance at the ceiling */
#define TUN_TOP   0.72
#define TUN_LAMPS 8                 /* a lamp every so many road units */
#define TUN_FRAME 9.0               /* the concrete around the portal, road Y units */

/* Its inside at screen row y, `more` units larger all round; false: above it */
static bool hole_span(const Hole *h, double y, double more, double *x0, double *x1)
{
    double up = (h->y - y) / h->px, k = 1.0;
    if (up > TUN_H + more) return false;
    if (up > TUN_BEND + more * 0.6) k = 1.0 - (1.0 - TUN_TOP) * (up - TUN_BEND - more * 0.6) / (TUN_H - TUN_BEND + more * 0.4);
    double m = more / ROAD_HW * h->hw;
    *x0 = h->x - (1.25 * h->hw + m) * k;
    *x1 = h->x + ((h->wr + 0.25) * h->hw + m) * k;
    return true;
}

static u32 lit(u32 c, float light)
{
    if (light >= 1) return c;
    u32 k = (u32)(light * 256);
    return ((c >> 16 & 255) * k >> 8) << 16 | ((c >> 8 & 255) * k >> 8) << 8 | (c & 255) * k >> 8;
}

/* Daylight reaches some way in from both ends; inside there are the lamps. */
static float light_at(u16 pos)
{
    if (!course_tunnel(pos)) return 1.0f;
    int d = 1;
    while (d < 20 && course_tunnel((u16)(pos - d)) && course_tunnel((u16)(pos + d))) d++;
    int lamp = pos % TUN_LAMPS;
    if (lamp > TUN_LAMPS / 2) lamp = TUN_LAMPS - lamp;
    double l = 0.46 + 0.10 * (lamp == 0) + 0.05 * (lamp == 1) + 0.5 * exp(-d / 4.0);
    return (float)(l > 1 ? 1 : l);
}

static bool row_full(int r)
 { return row_filled[r] >= RW; }

/* x range swept by an edge pair slanted by `lean` between scanlines r0 and r1 (for culling); the edges
 * may lie up to `slack` px further right */
static bool strip_offscreen(double ax, double ay, double bx, double by, double lean, double slack, int r0, int r1)
{
    double y0 = row_y(r0), y1 = row_y(r1 - 1);
    double v[4] = { ax + lean * (ay - y0), ax + lean * (ay - y1), bx + lean * (by - y0), bx + lean * (by - y1) };
    double lo = v[0], hi = v[0];
    for (int i = 1; i < 4; i++) { if (v[i] < lo) lo = v[i]; if (v[i] > hi) hi = v[i]; }
    return hi + slack < 0 || lo > 320;
}

static void span(int r, double x0, double x1, u32 c, u8 m, float z)
{
    if (hole) {
        double h0, h1;
        if (!hole_span(hole, row_y(r), 0, &h0, &h1)) return;
        if (x0 < h0) x0 = h0;
        if (x1 > h1) x1 = h1;
        if (x0 >= x1) return;
    }
    int a = ss_col(x0), b = ss_col(x1);
    if (a < 0) a = 0;
    if (b > RW) b = RW;
    if (a >= b) return;
    int end = b < row_suffix[r] ? b : row_suffix[r];
    const float *pz = zbuf + (size_t)r * RW;
    for (int i = a; i < end; i++)
        if (pz[i] == Z_INF) put(r, i, c, m, z);
    if (b >= row_suffix[r] && a < row_suffix[r]) row_suffix[r] = a;
}

/* Road surface between near row a and far row b (scanlines between their projections). As in the
 * original's scanline fill, everything right of the nearest road row on a scanline is cliff. AMIGA wide roads:
 * the right half is b->wr times as wide; where it is wider than 0x224 / 0x1C0 the original right edge gets a
 * dashed white lane mark and the centre line is drawn solid (draw_lane_marks, draw_centre_line). */
/* The open land's colours by the EGA colour that Test Drive II gives it: the ground in two shades, then the fields in
 * the distance (three) and the woods in them. */
typedef struct { u32 a, b, field[3], wood; } Land;
static const Land *land_of(int dir)
{
    static const Land GREEN = { 0x55903A, 0x4E8835, { 0x4F7A3A, 0x6C9242, 0x84964C }, 0x2F5530 };
    static const Land BROWN = { 0xB4884E, 0xAC8048, { 0xA47A47, 0xB88F56, 0xC6A46C }, 0x86683C };
    static const Land SAND  = { 0xE2C982, 0xDCC178, { 0xD8BD78, 0xE4CC8C, 0xEAD8A4 }, 0x9A9A58 };
    u8 c = course_ground(dir);
    return c == 2 ? &GREEN : c == 14 ? &SAND : &BROWN;
}

/* Water on a scanline from x0 to x1: patches of light on it that come and go. */
#define C_WATER 0x2F78AE
#define SAND_W  0.3                            /* the beach, in half-widths of the road */
static double water_time;                      /* seconds */
static void water(int r, double x0, double x1, double cx, double hw, double s, u16 pos, double z)
{
    float zf = (float)z;
    if (x0 >= x1) return;
    if (z < 1500) {
        double lens = sqrt(4 * s * (1 - s) + 1e-9);
        for (u32 k = 0; k < 7; k++) {
            u32 seed = pos * 16u + k + 0x3A7E0000u;
            double u = h01(seed) * 2 - 1, w = (0.1 + 0.5 * h01(seed ^ 0x5A5A00)) * lens * hw;
            double x = cx + hw * (u < 0 ? -1 : 1) * (1.2 + 16.0 * u * u), a = x - w, b = x + w;
            float on = (float)(0.5 + 0.5 * sin(water_time * (1.2 + h01(seed ^ 0x77)) + 6.28 * h01(seed ^ 0x1234)));
            if (a < x0) a = x0;
            if (b > x1) b = x1;
            if (a < b) span(r, a, b, hazed(blend(C_WATER, k & 1 ? 0x8FC4DE : 0x235F92, 0.25f + 0.45f * on), z), 1, zf);
        }
    }
    span(r, x0, x1, hazed(C_WATER, z), 1, zf);
}

/* Beside the road at a scanline, `out` the shoulder's edge: level ground with patches of darker and lighter growth, which
 * give it something that passes by. s: 1 at the near end of the unit, 0 at the far one. */
static void open_ground(int r, int dir, double out, double cx, double hw, double s, u8 cnt, u16 pos, double z, double shore)
{
    const Land *l = land_of(dir);
    float zf = (float)z;
    u32 base = (cnt >> 1) & 1 ? l->a : l->b;
    if (shore < NO_SEA && dir > 0) {                       /* the sea, its surf and the beach */
        double sea = out + shore * hw, surf = 0.05 * hw * (1 + 0.6 * sin(water_time * 0.9 + pos * 0.35));
        double beach = shore * 0.6 < SAND_W ? shore * 0.6 : SAND_W;
        water(r, sea, 1e6, cx, hw, s, pos, z);
        span(r, sea - surf, sea, hazed(0xEAF4F4, z), 1, zf);
        span(r, sea - beach * hw, sea, hazed((cnt >> 1) & 1 ? 0xDCC890 : 0xD4BF86, z), 1, zf);
    }
    if (z < 900) {
        double lens = sqrt(4 * s * (1 - s) + 1e-9);
        for (u32 k = 0; k < 4; k++) {
            u32 seed = pos * 16u + k * 2u + (dir > 0);
            double u = h01(seed), w = (0.06 + 0.35 * h01(seed ^ 0x5A5A00)) * lens;
            double x = cx + dir * hw * (1.5 + 11.0 * u * u + (dir > 0 ? (out - cx) / hw - 1.25 : 0));
            span(r, x - w * hw, x + w * hw, hazed(k & 1 ? blend(base, l->wood, 0.45f) : blend(base, l->field[2], 0.6f), z), 1, zf);
        }
    }
    u32 c = hazed(base, z);
    if (dir > 0) span(r, out, 1e6, c, 1, zf);
    else span(r, -1e6, out, c, 1, zf);
}

/* The deck of a bridge ends at the shoulders; the river lies below it, from side to side of the picture. */
#define RIVER_DOWN 14.0                        /* Y units */
static void river(const Row *a, const Row *b, u16 pos, int b0, int b1)
{
    double ya = a->sy + 180.0 * RIVER_DOWN / a->Z, yb = b->sy + 180.0 * RIVER_DOWN / b->Z;
    if (ya <= yb + 1e-9) return;
    int r0 = ss_row(yb), r1 = ss_row(ya);
    if (r0 < b0) r0 = b0;
    if (r1 > b1) r1 = b1;
    for (int r = r0; r < r1; r++) {
        if (row_full(r)) continue;
        double s = (row_y(r) - yb) / (ya - yb), z = 1.0 / (1.0 / b->Z + (1.0 / a->Z - 1.0 / b->Z) * s);
        water(r, -1e6, 1e6, b->sx + (a->sx - b->sx) * s, b->hw + (a->hw - b->hw) * s, s, pos, z);
    }
}

static void road_surface(const Row *a, const Row *b, u8 cnt, u16 pos, u32 cliff, int b0, int b1)
{
    if (a->sy <= b->sy + 1e-9) return;              /* seen from behind (past a crest) */
    int r0 = ss_row(b->sy), r1 = ss_row(a->sy);
    if (r0 < b0) r0 = b0;
    if (r1 > b1) r1 = b1;
    bool wide = b->wr > AMIGA_LANE_MARKS / (double)AMIGA_HALF_NORMAL;
    bool stop = course_translated() && (pos == course_stop_from() || pos == course_stop_to());   /* the station's lines */
    bool alt = (cnt >> 1) & 1, dash = !(cnt & 4) || wide, lane = wide && !(cnt & 4);
    for (int r = r0; r < r1; r++) {
        if (row_full(r)) continue;
        double yc = row_y(r);
        double s = (yc - b->sy) / (a->sy - b->sy);
        double cx = b->sx + (a->sx - b->sx) * s, hw = b->hw + (a->hw - b->hw) * s;
        double hr = hw * (b->wr + (a->wr - b->wr) * s);
        double z = 1.0 / (1.0 / b->Z + (1.0 / a->Z - 1.0 / b->Z) * s);
        float zf = (float)z;
        double dw = hw * 0.03;
        if (dw < 0.5 / Q) dw = 0.5 / Q;
        u32 mark = road_hazed(C_DASH, z), road = road_hazed(alt ? C_ROAD_B : C_ROAD_A, z);
        u32 shld = road_hazed(alt ? C_SHLD_B : C_SHLD_A, z);
        if (b->tun) {                               /* the lamps' light, and no haze */
            mark = lit(C_DASH, b->light + 0.2f);
            road = lit(alt ? 0x34332F : 0x3C3B36, b->light);
            shld = lit(alt ? C_SHLD_B : C_SHLD_A, b->light);
        }
        if (stop && (z - b->Z) / (a->Z - b->Z) < 0.5) span(r, cx - hw, cx + hr, mark, 7, zf);
        if (dash) span(r, cx - dw, cx + dw, mark, 7, zf);
        if (lane) span(r, cx + hw - dw, cx + hw + dw, mark, 7, zf);
        span(r, cx - 1.25 * hw, cx - hw, shld, 1, zf);
        span(r, cx - hw, cx + hr, road, 0, zf);
        span(r, cx + hr, cx + hr + 0.25 * hw, shld, 1, zf);
        if (b->tun) continue;
        if (b->side[1] == SIDE_OPEN) open_ground(r, 1, cx + hr + 0.25 * hw, cx, hw, s, cnt, pos, z, a->shore < NO_SEA && b->shore < NO_SEA ? b->shore + (a->shore - b->shore) * s : b->shore);
        else if (b->side[1] == SIDE_ROCK && !(row_claimed[r] & 2)) span(r, cx + hr + 0.25 * hw, 1e6, hazed(cliff, z), 2, zf);
        if (b->side[0] == SIDE_OPEN) open_ground(r, -1, cx - 1.25 * hw, cx, hw, s, cnt, pos, z, NO_SEA);
        else if (b->side[0] == SIDE_ROCK && !(row_claimed[r] & 1)) span(r, -1e6, cx - 1.25 * hw, hazed(cliff, z), 2, zf);
        row_claimed[r] = 3;
    }
}

/* Notch depth `jag` faded in over the first JAG_FOOT px away from the road edge (h px away) */
static double jag_at(double jag, double h)
{
    return h <= 0 ? 0 : h >= JAG_FOOT ? jag : jag * smooth(h / JAG_FOOT);
}

/* The rock face above the right road edge between rows a (near) and b (far): the original's plain
 * colour-2 side, slanted like its cliff-edge sprite, up to the top of the window. The nearest face
 * also covers everything to its right. Every row's edge is notched by the same cliff_jag[] of the
 * scanline (faded in above the road edge), so the outline is uneven like the sprite's and the strips
 * still meet without gaps. */
static double cliff_lean = CLIFF_LEAN;      /* AMIGA cliffs: the slant of clf0 */

/* The outer edge of the shoulder on the left (dir < 0) or the right. */
static double road_edge(const Row *r, int dir) { return dir < 0 ? r->sx - 1.25 * r->hw : r->sx + (r->wr + 0.25) * r->hw; }

/* The columns of a scanline that show the inside of a tunnel: nothing outside it is drawn there. */
static void hole_cols(double y, int *c0, int *c1)
{
    double x0, x1;
    *c0 = *c1 = 0;
    if (!hole || !hole_span(hole, y, 0, &x0, &x1)) return;
    *c0 = ss_col(x0);
    *c1 = ss_col(x1);
}

/* Rock of a limited height ha (at a) to hb: like cliff_face up to there, and the ground behind it rises in steps. Also
 * all rock on the left, where ROCK_HIGH ends above the window. */
static void low_rock(const Row *a, const Row *b, int dir, double ha, double hb, bool nearest, int b0, int b1)
{
    double ax = road_edge(a, dir), bx = road_edge(b, dir), iza = 1.0 / a->Z, izb = 1.0 / b->Z;
    double ta = ha >= ROCK_HIGH ? -1e6 : a->sy - 180.0 * ha / a->Z, tb = hb >= ROCK_HIGH ? -1e6 : b->sy - 180.0 * hb / b->Z;
    double top = ta < tb ? ta : tb;
    int rmax = ss_row(a->sy > b->sy ? a->sy : b->sy);
    if (rmax > b1) rmax = b1;
    for (int r = rmax - 1; r >= b0; r--) {
        double yc = row_y(r);
        if (yc < top) break;
        if (row_full(r)) continue;
        double up_a = a->sy - yc, up_b = b->sy - yc, jag = cliff_jag[r];
        double xa = ax + dir * (cliff_lean * up_a + jag_at(jag, up_a)), xb = bx + dir * (cliff_lean * up_b + jag_at(jag, up_b));
        bool behind = nearest || (yc >= tb && yc <= b->sy);     /* the rock goes on outwards at b */
        double x0 = xa < xb ? xa : xb, x1 = xa < xb ? xb : xa;
        if (behind && dir > 0) x1 = 1e6;
        if (behind && dir < 0) x0 = -1e6;
        int c0 = ss_col(x0 < -9 ? -9 : x0), c1 = ss_col(x1 > 329 ? 329 : x1);
        if (c0 < 0) c0 = 0;
        if (c1 > RW) c1 = RW;
        int h0, h1;
        hole_cols(yc, &h0, &h1);
        const float *pz = zbuf + (size_t)r * RW;
        double dx = xb - xa;
        for (int c = c0; c < c1; c++) {
            if (pz[c] != Z_INF || (c >= h0 && c < h1)) continue;
            double t = fabs(dx) < 1e-9 ? 1 : ((c + 0.5) / Q - xa) / dx;
            if (t < 0 && !nearest) t = 1;                       /* outwards: the step at b */
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            if (yc > a->sy + (b->sy - a->sy) * t || yc < ta + (tb - ta) * t) continue;
            double z = 1.0 / (iza + (izb - iza) * t);
            put(r, c, cliff_tab[zlut_idx(z)], 2, (float)z);
        }
    }
}

/* Where rock or land begins after a drop: its front, down into the valley, at row a. */
static void front_face(const Row *a, int dir, u32 c, int b0, int b1)
{
    int r0 = ss_row(a->sy);
    u32 h = hazed(c, a->Z);
    for (int r = r0 < b0 ? b0 : r0; r < b1; r++) {
        double x = road_edge(a, dir) - dir * jag_at(hill_jag[r], row_y(r) - a->sy);
        if (row_full(r)) continue;
        if (dir > 0) span(r, x, 1e6, h, 2, (float)a->Z);
        else span(r, -1e6, x, h, 2, (float)a->Z);
    }
}

static void cliff_face(const Row *a, const Row *b, bool nearest, int b0, int b1)
{
    double ax = a->sx + (a->wr + 0.25) * a->hw, bx = b->sx + (b->wr + 0.25) * b->hw;
    double iza = 1.0 / a->Z, izb = 1.0 / b->Z;
    int rmax = ss_row(a->sy > b->sy ? a->sy : b->sy);
    if (rmax > b1) rmax = b1;
    if (rmax <= b0 || (!nearest && strip_offscreen(ax, a->sy, bx, b->sy, cliff_lean, CLIFF_JAG, b0, rmax))) return;
    for (int r = rmax - 1; r >= b0; r--) {
        double yc = row_y(r);
        double ha = a->sy - yc, hb = b->sy - yc, jag = cliff_jag[r];
        double xa = ax + cliff_lean * ha + jag_at(jag, ha), xb = bx + cliff_lean * hb + jag_at(jag, hb);
        if (!nearest && xa > 320 && xb > 320) break;          /* only moves further right upwards */
        if (row_full(r)) continue;
        double dx = xb - xa;
        if (!nearest && fabs(dx) < 1e-9) continue;
        int c0 = ss_col(xa < xb ? xa : xb), c1 = nearest ? RW : ss_col(xa < xb ? xb : xa);
        if (c0 < 0) c0 = 0;
        if (c1 > RW) c1 = RW;
        int end = c1 < row_suffix[r] ? c1 : row_suffix[r];
        if (c0 >= end) continue;
        u32 *pc = col + (size_t)r * RW;
        u8 *pm = mat + (size_t)r * RW;
        float *pz = zbuf + (size_t)r * RW;
        bool all = true, low = yc > (a->sy < b->sy ? a->sy : b->sy);   /* the foot test can fail */
        double dt = fabs(dx) < 1e-9 ? 0.0 : 1.0 / (dx * Q);
        double t0 = (c0 + 0.5 - xa * Q) * dt;
        int filled = 0;
        for (int c = c0; c < end; c++) {
            if (pz[c] != Z_INF) continue;
            double t = t0 + (c - c0) * dt;
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            if (low && yc > a->sy + (b->sy - a->sy) * t) { all = false; continue; }   /* below the road edge */
            double z = 1.0 / (iza + (izb - iza) * t);
            pc[c] = cliff_tab[zlut_idx(z)];
            pm[c] = 2;
            pz[c] = (float)z;
            filled++;
        }
        row_filled[r] += filled;
        if (all && c1 >= row_suffix[r]) row_suffix[r] = c0;
    }
}

/* The colour of the hillside below a road: on the stages of Test Drive II that of the land, in the shade. */
static u32 hill_colour(int dir) { return course_translated() ? blend(land_of(dir)->a, C_HILL_TOP, 0.45f) : C_HILL; }

/* A side of the road that goes down (dir < 0: the left). Below the road's edge: a dark rim straight
 * down, then the hillside falling away outwards to the
 * bottom of the window. On a straight road the hillside stays under the road; on left bends it
 * carries the far road. The hillside's outer edge is notched like the rock face (hill_jag[]). */
static void drop_side(const Row *a, const Row *b, int dir, int b0, int b1)
{
    const u32 hill = hill_colour(dir);
    double ax = road_edge(a, dir), bx = road_edge(b, dir);
    double iza = 1.0 / a->Z, izb = 1.0 / b->Z;
    int r0 = ss_row(a->sy < b->sy ? a->sy : b->sy);
    if (r0 < b0) r0 = b0;
    if (r0 >= b1 || strip_offscreen(ax, a->sy, bx, b->sy, -dir * HILL_LEAN, CLIFF_JAG, r0, b1)) return;
    double zmin = a->Z < b->Z ? a->Z : b->Z;
    int rim_end = ss_row((a->sy > b->sy ? a->sy : b->sy) + 180.0 * RIM_H / zmin) + 1;
    for (int r = r0; r < b1; r++) {
        double yc = row_y(r);
        double ha = yc - a->sy, hb = yc - b->sy, jag = hill_jag[r];
        double xa = ax + dir * HILL_LEAN * ha, xb = bx + dir * HILL_LEAN * hb;
        bool rim = r < rim_end && fabs(bx - ax) > 1e-9;
        /* it only moves further out downwards */
        if (!rim && (dir < 0 ? xa + CLIFF_JAG < 0 && xb + CLIFF_JAG < 0 : xa - CLIFF_JAG > 320 && xb - CLIFF_JAG > 320)) break;
        xa -= dir * jag_at(jag, ha);
        xb -= dir * jag_at(jag, hb);
        if (row_full(r)) continue;
        const float *pz = zbuf + (size_t)r * RW;
        int h0, h1;
        hole_cols(yc, &h0, &h1);
        /* rim: vertical, between the unslanted edge points */
        double dx = bx - ax;
        if (rim) {
            int c0 = ss_col(ax < bx ? ax : bx), c1 = ss_col(ax < bx ? bx : ax);
            if (c0 < 0) c0 = 0;
            if (c1 > RW) c1 = RW;
            for (int c = c0; c < c1; c++) {
                if (pz[c] != Z_INF || (c >= h0 && c < h1)) continue;
                double t = ((c + 0.5) / Q - ax) / dx;
                double foot = a->sy + (b->sy - a->sy) * t;
                double z = 1.0 / (iza + (izb - iza) * t);
                double v = (yc - foot) * z / 180.0;
                if (v < 0 || v > RIM_H) continue;
                put(r, c, hazed(C_RIM, z), 2, (float)z);
            }
        }
        /* hillside: slanted outwards, starting below the rim */
        dx = xb - xa;
        if (fabs(dx) < 1e-9) continue;
        int c0 = ss_col(xa < xb ? xa : xb), c1 = ss_col(xa < xb ? xb : xa);
        if (c0 < 0) c0 = 0;
        if (c1 > RW) c1 = RW;
        for (int c = c0; c < c1; c++) {
            if (pz[c] != Z_INF || (c >= h0 && c < h1)) continue;
            double t = ((c + 0.5) / Q - xa) / dx;
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            double foot = a->sy + (b->sy - a->sy) * t;
            if (yc < foot) continue;
            double z = 1.0 / (iza + (izb - iza) * t);
            double v = (yc - foot) * z / 180.0;
            u32 c2 = v < RIM_H ? C_RIM : blend(C_HILL_TOP, hill, (float)(v > 60.0 ? 1.0 : v / 60.0));
            put(r, c, hazed(c2, z), 2, (float)z);
        }
    }
}

static u32 cliff_colour;

/* ---- tunnels (../course.h: Test Drive II's stages have them) */

typedef struct { double x, y, iz; } Corner;                /* on the screen; iz = 1 / Z, linear there on a plane */

/* A flat piece with four corners in order, filled where nothing nearer is. */
static void flat_piece(const Corner q[4], u32 c, int b0, int b1)
{
    double top = q[0].y, bot = q[0].y;
    for (int i = 1; i < 4; i++) { if (q[i].y < top) top = q[i].y; if (q[i].y > bot) bot = q[i].y; }
    if (top > WIN_Y1 || bot < WIN_Y0) return;
    int r0 = ss_row(top), r1 = ss_row(bot);
    if (r0 < b0) r0 = b0;
    if (r1 > b1) r1 = b1;
    for (int r = r0; r < r1; r++) {
        if (row_full(r)) continue;
        double y = row_y(r), xl = 1e9, xr = -1e9, zl = 0, zr = 0;
        for (int i = 0; i < 4; i++) {
            const Corner *a = &q[i], *b = &q[(i + 1) & 3];
            if ((a->y <= y) == (b->y <= y)) continue;
            double t = (y - a->y) / (b->y - a->y), x = a->x + (b->x - a->x) * t, iz = a->iz + (b->iz - a->iz) * t;
            if (x < xl) { xl = x; zl = iz; }
            if (x > xr) { xr = x; zr = iz; }
        }
        if (xl >= xr) continue;
        if (hole) {
            double h0, h1, w = xr - xl, z0 = zl, dz = (zr - zl) / w, x0 = xl;
            if (!hole_span(hole, y, 0, &h0, &h1)) continue;
            if (xl < h0) { xl = h0; zl = z0 + dz * (xl - x0); }
            if (xr > h1) { xr = h1; zr = z0 + dz * (xr - x0); }
            if (xl >= xr) continue;
        }
        int c0 = ss_col(xl), c1 = ss_col(xr);
        if (c0 < 0) c0 = 0;
        if (c1 > RW) c1 = RW;
        const float *pz = zbuf + (size_t)r * RW;
        double dz = (zr - zl) / ((xr - xl) * Q);
        for (int x = c0; x < c1; x++)
            if (pz[x] == Z_INF) put(r, x, c, 5, (float)(1.0 / (zl + dz * (x + 0.5 - xl * Q))));
    }
}

/* A bridge's railing between the rows a (near) and b (far): two rails on posts, a pillar at each end. */
#define RAIL_H 8.0
static void upright(const Row *w, double x, double half, double top, u32 c, int b0, int b1)
{
    double iz = 1.0 / w->Z, dx = 150.0 * half * iz, y0 = w->sy + 180.0 * 2 * iz, y1 = w->sy - 180.0 * top * iz;
    Corner q[4] = { { x - dx, y0, iz }, { x - dx, y1, iz }, { x + dx, y1, iz }, { x + dx, y0, iz } };
    flat_piece(q, hazed(c, w->Z), b0, b1);
}

static void railing(const Row *a, const Row *b, bool begins, bool ends, int b0, int b1)
{
    static const struct { double lo, hi; u32 c; } BAR[3] = {
        { RAIL_H - 1.2, RAIL_H, 0xE3E6E4 }, { RAIL_H / 2 - 0.5, RAIL_H / 2 + 0.5, 0xB9BEBD }, { -2.5, 0.8, 0x8F8B82 },
    };
    for (int d = 0; d < 2; d++) {
        double xa = road_edge(a, d ? 1 : -1), xb = road_edge(b, d ? 1 : -1), za = 180.0 / a->Z, zb = 180.0 / b->Z;
        if (begins) upright(a, xa, 3, RAIL_H + 2.5, 0xA8A398, b0, b1);
        for (int i = 0; i < 3; i++) {
            Corner q[4] = { { xa, a->sy - BAR[i].lo * za, 1 / a->Z }, { xa, a->sy - BAR[i].hi * za, 1 / a->Z },
                            { xb, b->sy - BAR[i].hi * zb, 1 / b->Z }, { xb, b->sy - BAR[i].lo * zb, 1 / b->Z } };
            flat_piece(q, hazed(BAR[i].c, b->Z), b0, b1);
        }
        upright(b, xb, ends ? 3 : 0.8, ends ? RAIL_H + 2.5 : RAIL_H, ends ? 0xA8A398 : 0xCDD1CF, b0, b1);
    }
}

/* Walls, leaning walls, ceiling and lamp between the rows a (near) and b (far). */
static void tunnel_shell(const Row *a, const Row *b, u16 pos, int b0, int b1)
{
    static const struct { double k, up; } SHAPE[8] = {     /* once round, from the left wall's foot */
        { -1, 0 }, { -1, 14 }, { -1, TUN_BEND }, { -TUN_TOP, TUN_H }, { TUN_TOP, TUN_H }, { 1, TUN_BEND }, { 1, 14 }, { 1, 0 },
    };
    static const u32 PAINT[7] = { 0x6E675A, 0xA79F8C, 0x857D6D, 0x6A6458, 0x857D6D, 0xA79F8C, 0x6E675A };
    const Row *e[2] = { a, b };
    Corner c[2][8];
    for (int s = 0; s < 2; s++)
        for (int i = 0; i < 8; i++) {
            const Row *w = e[s];
            c[s][i] = (Corner){ w->sx + SHAPE[i].k * (SHAPE[i].k < 0 ? 1.25 : w->wr + 0.25) * w->hw,
                                w->sy - 180.0 * SHAPE[i].up / w->Z, 1.0 / w->Z };
        }
    if (pos % TUN_LAMPS == 0) {                            /* first: it hangs a little below the ceiling */
        Corner q[4];
        for (int i = 0; i < 4; i++) {
            const Row *w = e[i >> 1];
            q[i] = (Corner){ w->sx + ((i == 1 || i == 2) ? 0.16 : -0.16) * w->hw, w->sy - 180.0 * (TUN_H - 1) / w->Z, 1.0 / w->Z };
        }
        flat_piece(q, 0xFFE9B0, b0, b1);
    }
    float seam = pos & 1 ? 0.94f : 1.0f;                   /* the segments it is built of */
    for (int i = 0; i < 7; i++) {
        Corner q[4] = { c[0][i], c[0][i + 1], c[1][i + 1], c[1][i] };
        flat_piece(q, lit(PAINT[i], b->light * seam), b0, b1);
    }
}

/* The mountain the tunnel goes into, at row p: rock on to the cliff beside the road or else down a slope, and the
 * concrete around the opening, which stays free. */
static void tunnel_portal(const Row *p, const Hole *h, const u8 side[2], int b0, int b1)
{
    float zf = (float)p->Z;
    for (int r = b0; r < b1; r++) {
        if (row_full(r)) continue;
        double y = row_y(r), up = p->sy - y, x0, x1, f0, f1, jag = jag_at(cliff_jag[r], fabs(up));
        double from = p->sx - 3.4 * p->hw + 0.8 * up + jag, to = p->sx + (p->wr + 2.4) * p->hw - 0.8 * up - jag;
        double wall0 = road_edge(p, -1) - cliff_lean * up, wall1 = road_edge(p, 1) + cliff_lean * up;
        if (side[1] == SIDE_ROCK && up > 0 && from > wall1) from = wall1;   /* above the slope only the cliff goes on */
        if (side[0] == SIDE_ROCK && up > 0 && to < wall0) to = wall0;
        if (side[0] == SIDE_ROCK) from = -9;
        if (side[1] == SIDE_ROCK) to = 329;
        from = from < -9 ? -9 : from > 329 ? 329 : from;
        to = to < -9 ? -9 : to > 329 ? 329 : to;
        bool open = up > 0 && hole_span(h, y, 0, &x0, &x1), frame = up > 0 && hole_span(h, y, TUN_FRAME, &f0, &f1);
        u32 rock = cliff_tab[zlut_idx(p->Z)];
        int c0 = ss_col(from), c1 = ss_col(to);
        if (c0 < 0) c0 = 0;
        if (c1 > RW) c1 = RW;
        const float *pz = zbuf + (size_t)r * RW;
        for (int c = c0; c < c1; c++) {
            if (pz[c] != Z_INF) continue;
            double x = (c + 0.5) / Q;
            if (open && x >= x0 && x < x1) continue;
            if (frame && x >= f0 && x < f1) {
                put(r, c, hazed(0x9C968A, p->Z), 5, zf);
                continue;
            }
            double n = noise2((x - p->sx) / p->hw * 5.0, up / p->hw * 9.0, 77);   /* strata, fixed to the rock */
            put(r, c, blend(rock, 0x2A1A10, (float)(n > 0.55 ? (n - 0.55) * 0.5 : 0)), 2, zf);
        }
    }
}

/* The mountain around a tunnel from outside, where the road in it bends out from behind the portal: on a side without a
 * cliff the rock stands at the road's edge and leans back over the tunnel; below it the hillside goes down. */
static void tunnel_outside(const Row *a, const Row *b, int b0, int b1)
{
    for (int d = 0; d < 2; d++) {
        if (b->side[d] == SIDE_ROCK) continue;
        int dir = d ? 1 : -1;
        Row n = *a, f = *b;                                /* low_rock's edge on the other side comes to lie on this one */
        n.sx += road_edge(a, dir) - road_edge(a, -dir);
        f.sx += road_edge(b, dir) - road_edge(b, -dir);
        low_rock(&n, &f, -dir, ROCK_HIGH, ROCK_HIGH, false, b0, b1);
        if (b->side[d] == SIDE_DROP) drop_side(a, b, dir, b0, b1);
    }
}

static Hole hole_at(const Row *r) { return (Hole){ r->sx, r->sy, r->hw, r->wr, 180.0 / r->Z }; }

/* AMIGA: the art of Pics/Road.Shp in the road palette (drive_scene.md §4.11), fetched at stage start. */
#define ROAD_SHP "Pics/Road.Shp"
#define PIC_LOGS      20
#define PIC_AUDI      22
#define PIC_OPEL      24
#define PIC_TD2       26
static const AmigaImage *am_clf0, *am_cloud[4], *am_pol[5], *am_pst[4], *am_sign[16][5], *am_car[PIC_TD2 + 2 * SCENERY_CARS];
static u32 am_cliff_rgb;
/* Pixels of am_car per pixel of the DOS game's largest picture. 10, 11: the yellow RX-7's front and back; from
 * CAR_COP the police car's back (+ 1: lights flashing, + 2: braking), from CAR_COP_FRONT its front (+ 1: flashing);
 * PIC_JEEP the Jeep's front, + 1: its back; PIC_LOGS our own lorry with logs, PIC_AUDI our Audi 100, PIC_OPEL our Opel GT, the same; from PIC_TD2 the traffic of Test Drive II, front and back. */
static double am_car_detail[PIC_TD2 + 2 * SCENERY_CARS];
#define CAR_COP       12
#define CAR_COP_FRONT 16
#define PIC_JEEP      18

/* The yellow RX-7 is the Amiga's own picture (its front and back) in other colours; the back's lamps stay red. */
static u32 rx7_yellow(u32 c, int x, int y, bool back)
{
    static const u32 MAP[5][2] = { { 0xFFFF6666, 0xFFFFE851 }, { 0xFFEE0000, 0xFFF8CA06 }, { 0xFFDD3322, 0xFFF8C807 },
                                   { 0xFF882211, 0xFFC69102 }, { 0xFFBB3322, 0xFFDEAC05 } };
    if (back && (y == 15 || (y >= 20 && y <= 22 && x >= 7 && x <= 78))) return c;
    if (back && c == 0xFFBB3322) return 0xFFF4C302;
    for (int i = 0; i < 5; i++)
        if (c == MAP[i][0]) return MAP[i][1];
    return c;
}

/* The Amiga's RX-7 with a driver at the wheel (rx7_driver.h) in place of the empty seat, at RX7_DETAIL times the
 * resolution, or its back as it is, in red or yellow. Made once and kept; NULL if there is no memory. */
static const AmigaImage *rx7_make(const AmigaImage *rx7, bool back, bool yellow)
{
    enum { SEAT_X0 = 48, SEAT_X1 = 63, SEAT_Y0 = 7, SEAT_Y1 = 13, MIRROR_X = 39, MIRROR_Y = 4,
           DRIVER_X = 50 * RX7_DETAIL, DRIVER_Y = 4 * RX7_DETAIL - 1 };
    static AmigaImage made[2][2];
    AmigaImage *im = &made[back][yellow];
    if (im->px) return im;
    if (!rx7 || rx7->w < DRIVER_X / RX7_DETAIL + (RX7_DRIVER_W + RX7_DETAIL - 1) / RX7_DETAIL || rx7->h < SEAT_Y1) return NULL;
    int D = back ? 1 : RX7_DETAIL, w = rx7->w * D;
    u32 *px = malloc((size_t)w * rx7->h * D * sizeof *px);
    if (!px) return NULL;
    for (int y = 0; y < rx7->h * D; y++)
        for (int x = 0; x < w; x++) {
            int sx = x / D, sy = y / D;
            u32 c = rx7->px[sy * rx7->w + sx];
            if (yellow) c = rx7_yellow(c, sx, sy, back);
            if (!back && sx >= SEAT_X0 && sx < SEAT_X1 && sy >= SEAT_Y0 && sy < SEAT_Y1) c = 0;
            px[y * w + x] = c;
        }
    if (!back) {
        if (yellow)
            for (int y = 0; y < RX7_MIRROR_H; y++)
                memcpy(&px[(MIRROR_Y * D + y) * w + MIRROR_X * D], RX7_MIRROR[y], sizeof RX7_MIRROR[y]);
        const u32 (*driver)[RX7_DRIVER_W] = yellow ? RX7_DRIVER_2 : RX7_DRIVER;
        for (int y = 0; y < RX7_DRIVER_H; y++)
            for (int x = 0; x < RX7_DRIVER_W; x++)
                if (driver[y][x]) px[(DRIVER_Y + y) * w + DRIVER_X + x] = driver[y][x];
    }
    *im = (AmigaImage){ .w = w, .h = rx7->h * D, .hx = rx7->hx * D, .hy = rx7->hy * D, .px = px };
    return im;
}

/* The Jeep (jeep.h). Its pixels are square: each becomes 6 x 5 here, so that it isn't stretched by the 320 x 200
 * screen's. Made once and kept; NULL if there is no memory. */
#define JEEP_PX     6
#define JEEP_PY     5
#define JEEP_DETAIL (JEEP_W * JEEP_PX / 94.0)               /* 94 px wide with its mirrors, the Amiga's sedan is 96 */
/* The colour character of a pixel, with the tyres rolling: the blocks of their tread are blurred into the grooves along
 * them. Drawn as they are, always in the same place, the car would seem to float over the road; so they are drawn only
 * when it stands (enh_cars_stand). */
static int jeep_pixel(bool back, int x, int y)
{
    static const char GROOVES[] = "&\')\'$\')\'$\')\'&&";      /* from the outside of a tyre to its inside */
    int left = x - 4, right = (back ? 102 : 103) - x, in = left < right ? left : right, wide;
    if (back) wide = y < 84 ? 0 : left < right ? 14 : 13;
    else wide = y < 72 ? 0 : y < 76 ? 3 : y == 76 ? 5 : y == 77 ? 10 : y == 78 ? 11 : 13;       /* the bumper is in front of the upper part */
    return in >= 0 && in < wide && y < JEEP_H - 1 ? GROOVES[in] : JEEP[back][y][x];
}

/* The lorry with logs of the PC version, in the 16 colours of the EGA. */
static const AmigaImage *ega_logs_make(bool back)
{
    static AmigaImage made[2];
    AmigaImage *im = &made[back];
    if (im->px) return im;
    const int w = back ? LOG_EGA_BACK_W : LOG_EGA_FRONT_W;
    u32 *px = malloc((size_t)w * LOG_EGA_H * sizeof *px);
    if (!px) return NULL;
    for (int y = 0; y < LOG_EGA_H; y++)
        for (int x = 0; x < w; x++) {
            char c = back ? LOG_EGA_BACK[y][x] : LOG_EGA_FRONT[y][x];
            px[y * w + x] = c == '.' ? 0 : 0xFF000000u | ega_rgb[c <= '9' ? c - '0' : c - 'A' + 10];
        }
    *im = (AmigaImage){ .w = w, .h = LOG_EGA_H, .hx = w / 2, .hy = LOG_EGA_H - 1, .px = px };
    return im;
}

/* A drawing of ours in the colours of either version: back and ega choose one of the four pictures of made. */
static const AmigaImage *drawing_make(AmigaImage made[2][2], bool back, bool ega, int w, int h, const char *rows,
                                      const char *chars, const Drawn *rgb)
{
    AmigaImage *im = &made[ega][back];
    if (im->px) return im;
    u32 *px = malloc((size_t)w * h * sizeof *px);
    if (!px) return NULL;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            char c = rows[y * (w + 1) + x];
            int k = c == '.' ? -1 : (int)(strchr(chars, c) - chars);
            px[y * w + x] = k < 0 ? 0 : 0xFF000000u | (ega ? ega_rgb[rgb[k].ega[(x + y) & 1]] : rgb[k].amiga);
        }
    *im = (AmigaImage){ .w = w, .h = h, .hx = w / 2, .hy = h - 1, .px = px };
    return im;
}

/* The European one. */
static const AmigaImage *euro_logs_make(bool back, bool ega)
{
    static AmigaImage made[2][2];
    return drawing_make(made, back, ega, EURO_TRUCK_W, EURO_TRUCK_H, EURO_TRUCK[back][0], EURO_TRUCK_CHARS, EURO_TRUCK_RGB);
}

/* Its tyres roll like the Jeep's (jeep_pixel). */
static const AmigaImage *audi_make(bool back, bool ega, bool stands)
{
    static AmigaImage made[2][2][2];
    AmigaImage *im = &made[stands][ega][back];
    if (im->px) return im;
    const int w = AUDI_W * AUDI_PX, h = AUDI_H * AUDI_PY;
    u32 *px = malloc((size_t)w * h * sizeof *px);
    if (!px) return NULL;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int ax = x / AUDI_PX, ay = y / AUDI_PY;
            char c = AUDI[stands][back][ay][ax];
            const Drawn *d = c == '.' ? NULL : &AUDI_RGB[strchr(AUDI_CHARS, c) - AUDI_CHARS];
            px[y * w + x] = !d ? 0 : 0xFF000000u | (ega ? ega_rgb[d->ega[(ax / AUDI_CELL + ay / AUDI_CELL) & 1]] : d->amiga);
        }
    *im = (AmigaImage){ .w = w, .h = h, .hx = w / 2, .hy = (int)(h - AUDI_DETAIL), .px = px };
    return im;
}

/* The Opel GT; its tyres roll as well. */
static const AmigaImage *opel_make(bool back, bool ega, bool stands)
{
    static AmigaImage made[2][2][2];
    return drawing_make(made[stands], back, ega, OPEL_W, OPEL_H, OPEL[stands][back][0], OPEL_CHARS, OPEL_RGB);
}

static const AmigaImage *jeep_make(bool back, bool stands)
{
    static AmigaImage made[2][2];
    AmigaImage *im = &made[stands][back];
    if (im->px) return im;
    int w = JEEP_W * JEEP_PX, h = JEEP_H * JEEP_PY;
    u32 *px = malloc((size_t)w * h * sizeof *px);
    if (!px) return NULL;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int jx = x / JEEP_PX, jy = y / JEEP_PY, c = stands ? JEEP[back][jy][jx] : jeep_pixel(back, jx, jy);
            px[y * w + x] = c == '.' ? 0 : 0xFF000000u | JEEP_RGB[c - '#' - (c > '.') - (c > '?') - (c > '\\')];
        }
    *im = (AmigaImage){ .w = w, .h = h, .hx = w / 2, .hy = (int)(h - JEEP_DETAIL), .px = px };
    return im;
}

/* An Amiga picture with another one XORed over it at its hot spot (the lights of the police car). NULL: none. */
static const AmigaImage *xor_make(AmigaImage *im, const AmigaImage *base, const AmigaImage *over, const AmigaImage *over2)
{
    if (im->px) return im;
    if (!base || !over) return NULL;
    size_t n = (size_t)base->w * base->h;
    u8 *idx = malloc(n);
    u32 *px = malloc(n * sizeof *px);
    if (!idx || !px) { free(idx); free(px); return NULL; }
    memcpy(idx, base->idx, n);
    for (int k = 0; k < 2; k++, over = over2) {
        if (!over) break;
        for (int y = 0; y < over->h; y++)
            for (int x = 0; x < over->w; x++) {
                int bx = x - over->hx + base->hx, by = y - over->hy + base->hy;
                if (bx >= 0 && bx < base->w && by >= 0 && by < base->h) idx[by * base->w + bx] ^= over->idx[y * over->w + x];
            }
    }
    for (size_t i = 0; i < n; i++) px[i] = idx[i] ? 0xFF000000u | amiga_rgb(AMIGA_ROAD_PALETTE[idx[i]]) : 0;
    *im = *base;
    im->idx = idx;
    im->px = px;
    return im;
}

/* The largest police pictures: the back (road) and the front (mirror), scaled to the width of the DOS game's. */
static void amiga_cop_load(void)
{
    static AmigaImage made[6];
    const AmigaImage *back = amiga_image(ROAD_SHP, "cpr4", NULL), *front = amiga_image(ROAD_SHP, "cop2", NULL);
    const AmigaImage *flash = amiga_image(ROAD_SHP, "clr4", NULL), *brake = amiga_image(ROAD_SHP, "cpb4", NULL);
    const AmigaImage *pic[6] = { back, xor_make(&made[1], back, flash, NULL), xor_make(&made[2], back, brake, NULL),
                                 xor_make(&made[3], back, flash, brake), front,
                                 xor_make(&made[5], front, amiga_image(ROAD_SHP, "cpl2", NULL), NULL) };
    for (int i = 0; i < 6; i++)
        if (!pic[i]) return;                               /* all or none */
    for (int i = 0; i < 6; i++) {
        am_car[CAR_COP + i] = pic[i];
        am_car_detail[CAR_COP + i] = i < 4 ? 116.0 / 92.0 : 48.0 / 92.0;
    }
}

bool enh_traffic_pictures(void) { return am_car[PIC_OPEL] != NULL; }           /* the Opel GT is on every course */

bool enh_cop_amiga(void) { return am_car[CAR_COP] && (police_country() != POLICE_US || sim_amiga_cop_art() == CAR_AMIGA); }

/* The picture (index into am_car) of a car of a type with a CAR_ART look; -1: the EGA one. */
static int car_picture(int type, int art)
{
    if (type == MIRROR_COP || type == MIRROR_COP + 1) return am_car[CAR_COP] ? CAR_COP_FRONT + type - MIRROR_COP : -1;
    if (type <= 9 && art >= CAR_TD2 && art < CAR_TD2 + scenery_cars()) return PIC_TD2 + 2 * (art - CAR_TD2) + type / 5;
    if (type <= 9 && art == CAR_LOGS) return am_car[PIC_LOGS + type / 5] ? PIC_LOGS + type / 5 : -1;
    if (type <= 9 && art == CAR_AUDI) return am_car[PIC_AUDI + type / 5] ? PIC_AUDI + type / 5 : -1;
    if (type <= 9 && art == CAR_OPEL) return am_car[PIC_OPEL + type / 5] ? PIC_OPEL + type / 5 : -1;
    if (!amiga.vehicles || art == CAR_EGA || type > 9) return -1;
    if (art == CAR_JEEP && am_car[PIC_JEEP + type / 5]) return PIC_JEEP + type / 5;
    if (art == CAR_YELLOW && type % 5 == 1 && am_car[10 + type / 5]) return 10 + type / 5;
    return am_car[type] ? type : -1;
}

static void amiga_art_load(void)
{
    bool europe = police_stage_begin() != POLICE_US;
    am_clf0 = NULL;
    memset(am_cloud, 0, sizeof am_cloud);
    memset(am_pol, 0, sizeof am_pol);
    memset(am_pst, 0, sizeof am_pst);
    memset(am_sign, 0, sizeof am_sign);
    memset(am_car, 0, sizeof am_car);
    for (int i = 0; i < 2 * scenery_cars(); i++) {         /* Test Drive II's courses have their own cars */
        am_car[PIC_TD2 + i] = scenery_car(i / 2, i & 1);
        am_car_detail[PIC_TD2 + i] = 0.9;
    }
    for (int i = 0; i < 2 && (course_own_logs() || course_rare_logs(DSS(DS_g_stage))); i++) {
        am_car[PIC_LOGS + i] = course_euro_logs() ? euro_logs_make(i, !amiga.vehicles) : ega_logs_make(i);
        am_car_detail[PIC_LOGS + i] = 0.9;
    }
    for (int i = 0; i < 2 && course_audi(); i++) {
        am_car[PIC_AUDI + i] = audi_make(i, !amiga.vehicles, false);
        am_car_detail[PIC_AUDI + i] = AUDI_DETAIL;
    }
    for (int i = 0; i < 2; i++) {
        am_car[PIC_OPEL + i] = opel_make(i, !amiga.vehicles, false);
        am_car_detail[PIC_OPEL + i] = OPEL_DETAIL;
    }
    for (int i = 0; i < POLICE_PICS && europe; i++) {      /* the police of its countries */
        am_car[CAR_COP + i] = police_picture(i);
        am_car_detail[CAR_COP + i] = POLICE_DETAIL;
    }
    if (!amiga_ready()) return;
    char n[5];
    if (amiga.cliffs) {
        am_clf0 = amiga_image(ROAD_SHP, "clf0", NULL);
        am_cliff_rgb = amiga_rgb(AMIGA_ROAD_PALETTE[6]);   /* colour 6: 0x743 */
        cliff_lean = CLIFF_LEAN;
        if (am_clf0 && am_clf0->h > 1) {                   /* the slant of clf0's left edge */
            int top = -1, bot = -1;
            for (int x = 0; x < am_clf0->w && (top < 0 || bot < 0); x++) {
                if (top < 0 && am_clf0->px[x] >> 24) top = x;
                if (bot < 0 && am_clf0->px[(am_clf0->h - 1) * am_clf0->w + x] >> 24) bot = x;
            }
            if (top >= 0 && bot >= 0) cliff_lean = (double)(top - bot) / (am_clf0->h - 1);
        }
    }
    if (amiga.sky) {
        static const char *const CLOUDS[4] = { "cldA", "cldB", "cld0", "cld1" };
        for (int i = 0; i < 4; i++) am_cloud[i] = amiga_image(ROAD_SHP, CLOUDS[i], NULL);
    }
    if (amiga.vehicles) {                                  /* the largest fronts and backs, by the DOS game's type */
        static const char *const CARS[10] = { "rig4", "rx74", "vnf4", "sed4", "sed4",
                                              "trk4", "x7r4", "vnr4", "sdr4", "sdr4" };
        for (int i = 0; i < 10; i++) {
            am_car[i] = amiga_image(ROAD_SHP, CARS[i], NULL);
            am_car_detail[i] = 1;
        }
        am_car[10] = rx7_make(am_car[1], false, true);
        am_car[11] = rx7_make(am_car[6], true, true);
        am_car_detail[10] = RX7_DETAIL;
        am_car_detail[11] = 1;
        const AmigaImage *red = rx7_make(am_car[1], false, false);
        if (red) { am_car[1] = red; am_car_detail[1] = RX7_DETAIL; }
        for (int i = 0; i < 2; i++) {
            am_car[PIC_JEEP + i] = jeep_make(i, false);
            am_car_detail[PIC_JEEP + i] = JEEP_DETAIL;
        }
        if (!europe) amiga_cop_load();
    }
    if (amiga.signs) {
        static const char *const SIGNS[16] = { NULL, NULL, "rtn", "ltn", "twt", "sp3", "sp5", "sp6",
                                               "gas", "gas", "gas", "gas", "gas", "pas", "mrg", NULL };
        for (int k = 0; k < 5; k++) {
            snprintf(n, sizeof n, "pol%d", k);
            am_pol[k] = amiga_image(ROAD_SHP, n, NULL);
            if (k > 0) { snprintf(n, sizeof n, "pst%d", k); am_pst[k - 1] = amiga_image(ROAD_SHP, n, NULL); }
            for (int c = 0; c < 16; c++)
                if (SIGNS[c]) { snprintf(n, sizeof n, "%s%d", SIGNS[c], k); am_sign[c][k] = amiga_image(ROAD_SHP, n, NULL); }
        }
    }
}

static void prepare_road(void)
{
    cliff_colour = amiga.cliffs ? am_cliff_rgb : gfx_palette_rgb(10);   /* colour 2 of the road buffer on screen */
    for (int i = 0; i < ZLUT_N; i++) cliff_tab[i] = blend(cliff_colour, C_HAZE, haze_lut[i]);
    /* Notches of the rock face's and the hillside's edges: small bumps with slight roughness in them,
     * fixed to the screen like a distant outline. */
    for (int r = 0; r < RH; r++) {
        double y = row_y(r);
        long n = 1L << 20;
        cliff_jag[r] = CLIFF_JAG * (0.8 * noise1(y / 5.0, n, 0xC11FF) + 0.2 * noise1(y / 2.0, n, 0x5CA12));
        hill_jag[r] = CLIFF_JAG * (0.85 * noise1(y / 12.0, n, 0x1B0A7) + 0.15 * noise1(y / 5.0, n, 0x7E3D5));
    }
}

static void road_sides(const Row *a, const Row *b, bool nearest, int b0, int b1)
{
    for (int d = 1; d >= 0; d--) {
        int dir = d ? 1 : -1;
        if (b->side[d] == SIDE_DROP) drop_side(a, b, dir, b0, b1);
        if (b->side[d] != SIDE_ROCK) continue;
        double hb = b->rock[d], ha = nearest ? hb : a->tun && !b->tun ? hb : a->side[d] == SIDE_ROCK ? a->rock[d] : 0;
        if (d && ha >= ROCK_HIGH && hb >= ROCK_HIGH) cliff_face(a, b, nearest, b0, b1);
        else low_rock(a, b, dir, ha, hb, nearest, b0, b1);
    }
}

static void draw_road(int b0, int b1)
{
    if (fall_y > 0) {                          /* beside the road its part next to the car is in view as well */
        Row near = rows[0];
        near.Z = 3;                            /* projected as in project(), whose limits would bend the edge */
        double slope = near.Y + 14.0 * fall_y / FALL_DOWN;   /* the slope stays beside the car */
        int dir = DSS(DS_car_x) < 0 ? 1 : -1;
        if (dir < 0 && near.X < 1.25 * ROAD_HW + slope) near.X = 1.25 * ROAD_HW + slope;
        if (dir > 0 && near.X > -(near.wr + 0.25) * ROAD_HW - slope) near.X = -(near.wr + 0.25) * ROAD_HW - slope;
        near.sx = 120.0 + 150.0 * near.X / near.Z;
        near.sy = EYE_ROW - 180.0 * near.Y / near.Z;
        near.hw = 10125.0 / near.Z;
        Row here = rows[0];
        row_sides(&here, base_pos);
        here.tun = false;
        road_surface(&near, &here, here.cnt, base_pos, cliff_colour, b0, b1);
        road_sides(&near, &here, true, b0, b1);
    }
    Hole h;
    bool in = rows[1].tun;
    if (in) {                                  /* the part of the tunnel beside the car */
        Row near = rows[0];
        near.Z = 3;
        near.sx = 120.0 + 150.0 * near.X / near.Z;
        near.sy = EYE_ROW - 180.0 * near.Y / near.Z;
        near.hw = 10125.0 / near.Z;
        Row here = rows[0];
        here.light = rows[1].light;
        tunnel_shell(&near, &here, base_pos, b0, b1);
    }
    for (int i = 0; i < nrows; i++) {
        const Row *a = &rows[i], *b = &rows[i + 1];
        if (b->tun) {
            if (!in) {
                h = hole_at(a);
                tunnel_portal(a, &h, b->side, b0, b1);
                hole = &h;
            }
            in = true;
            road_surface(a, b, b->cnt, (u16)(base_pos + i), cliff_colour, b0, b1);
            tunnel_shell(a, b, (u16)(base_pos + i), b0, b1);
            if (hole) tunnel_outside(a, b, b0, b1);        /* else the car is in it */
            continue;
        }
        in = false;
        hole = NULL;
        bool rail = b->side[0] == SIDE_RAIL;
        if (rail) railing(a, b, a->side[0] != SIDE_RAIL, i + 2 <= nrows && b[1].side[0] != SIDE_RAIL, b0, b1);
        road_surface(a, b, b->cnt, (u16)(base_pos + i), cliff_colour, b0, b1);
        if (rail) river(a, b, (u16)(base_pos + i), b0, b1);
        for (int d = 0; d < 2; d++)
            if (i > 0 && !a->tun && a->side[d] >= SIDE_DROP && b->side[d] < SIDE_DROP)
                front_face(a, d ? 1 : -1, b->side[d] == SIDE_ROCK ? cliff_colour : hill_colour(d ? 1 : -1), b0, b1);
        road_sides(a, b, i == 0, b0, b1);
    }
    hole = NULL;
}

/* ------------------------------------------------------------------------------------------------ */
/* background where nothing was drawn: sky, mountains, valley                                       */

static double bg_sv, bg_cv;                 /* view direction for the valley floor */

/* AMIGA sky (drive_scene.md §4.6 draw_clouds): colour 4 (0x3BF) and the clouds cldA, cldB, cld0, cld1, 17, 20, 35
 * and 38 px above the horizon. They drift right by 0.061, 0.076, 0.092 and 0.107 px a frame at the Amiga's 12
 * frames a second, and move against the view's turns by 5 px (the first two) or 6 px a degree; x wraps over
 * -400..400. */
static const double CLOUD_DY[4] = { 0x11, 0x14, 0x23, 0x26 };
static const double CLOUD_DRIFT[4] = { 0xFA0 * 12.0 / 65536, 0x1388 * 12.0 / 65536, 0x1770 * 12.0 / 65536,
                                       0x1B58 * 12.0 / 65536 };   /* px a second */
static double cloud_x[4] = { 0x1E, 0x78, 0x32, 0x15E };
static double cloud_view = 1e9;             /* view_deg at the last frame; 1e9 = none yet */
static uint64_t cloud_ns;

static void move_clouds(void)
{
    uint64_t now = host_time_ns();
    double dt = cloud_ns ? (double)(now - cloud_ns) / 1e9 : 0.0;
    if (dt > 0.25) dt = 0.25;
    cloud_ns = now;
    double d = cloud_view > 1e8 ? 0.0 : view_deg - cloud_view;
    cloud_view = view_deg;
    d = fmod(d + 540.0, 360.0) - 180.0;
    for (int i = 0; i < 4; i++) {
        cloud_x[i] += CLOUD_DRIFT[i] * dt - (i < 2 ? 5.0 : 6.0) * d;
        while (cloud_x[i] >= 400.0) cloud_x[i] -= 800.0;
        while (cloud_x[i] < -400.0) cloud_x[i] += 800.0;
    }
}

/* The cloud colour over the sky at (x, y), or 0 where no cloud is (clouds are opaque pixel art). */
static u32 cloud_at(double x, double y)
{
    for (int i = 3; i >= 0; i--) {
        const AmigaImage *c = am_cloud[i];
        if (!c) continue;
        int ix = (int)floor(x - (cloud_x[i] - c->hx)), iy = (int)floor(y - (HORIZON - CLOUD_DY[i] - c->hy));
        if (ix < 0 || iy < 0 || ix >= c->w || iy >= c->h) continue;
        u32 p = c->px[iy * c->w + ix];
        if (p >> 24) return p & 0xFFFFFF;
    }
    return 0;
}
static float *mist;                         /* RH: ground-mist weight above the horizon */

#define HORIZON_HAZE 0.6f                   /* haze where the valley floor meets the mountains */
#define MIST_ROWS    5.0                    /* mist falloff above the horizon, in game rows */

/* The row a scenery's horizon stands on: the valley's horizon, or the edge of the open land where that is higher
 * because the road climbs. */
static double skyline_y;

static void prepare_skyline(void)
{
    water_time = fmod((double)host_time_ns() / 1e9, 3600.0);
    static uint64_t then;
    static u16 at;
    uint64_t now = host_time_ns();
    double want = HORIZON, dt = (double)(now - then) / 1e9;
    for (int i = 1; i < nrows && !rows[i].tun; i++)
        if (rows[i].side[0] == SIDE_OPEN && rows[i].side[1] == SIDE_OPEN && rows[i].sy < want) want = rows[i].sy;
    if (dt > 0.5 || (u16)(base_pos - at + 100) > 200) skyline_y = want;          /* another place */
    else skyline_y += (want - skyline_y) * (1 - exp(-dt / 0.12));
    then = now;
    at = base_pos;
}

static void prepare_background(void)
{
    prepare_skyline();
    double va = view_deg * M_PI / 180.0;
    bg_sv = sin(va);
    bg_cv = cos(va);

    if (amiga.sky) move_clouds();
    /* mountain heights per internal column */
    for (int c = 0; c < RW; c++) {
        if (amiga.sky || !course_has_mountains() || scenery_horizon()) {   /* AMIGA sky: no mountains */
            far_top[c] = near_top[c] = (float)HORIZON;
            snow[c] = -1e9f;
            continue;
        }
        double xc = (c + 0.5) / Q;
        double th = view_deg + atan((xc - 120.0) / 150.0) * 180.0 / M_PI;
        double u = th / 360.0;
        double big = noise1(u * 26.0, 26, 101);
        double hf = 3.0 + 12.0 * big * big + 3.0 * noise1(u * 110.0, 110, 102) + noise1(u * 420.0, 420, 103);
        double hn = 16.0 * (noise1(u * 14.0, 14, 201) - 0.45) + 2.5 * noise1(u * 90.0, 90, 202)
                    + 0.8 * noise1(u * 360.0, 360, 203);
        far_top[c] = (float)(HORIZON - hf);
        near_top[c] = (float)(HORIZON - (hn > 0 ? hn : 0));
        snow[c] = hf > 12.5 ? (float)(HORIZON - hf + (hf - 12.5) * 0.45) : -1e9f;   /* snow line */
    }
    for (int r = 0; r < RH; r++) {
        float t = (float)((row_y(r) - WIN_Y0) / (HORIZON - WIN_Y0));
        sky[r] = amiga.sky ? amiga_rgb(AMIGA_ROAD_PALETTE[4])
                           : pack(mix(hex(C_SKY_TOP), hex(C_SKY_LOW), t > 1 ? 1 : t * t * (2.0f - t)));
        double h = HORIZON - row_y(r);      /* rows above the horizon: ground mist thins out over a few rows */
        mist[r] = h > 0 ? (float)exp(-h / MIST_ROWS) : 1.0f;
    }
}

/* Valley floor for output row oy (output resolution). */
static void valley_row(int oy)
{
    u32 *dst = valley + (size_t)oy * OW;
    double y = WIN_Y0 + (oy + 0.5) / OK;
    double dy = y - HORIZON;
    if (dy <= 0) return;
    double D = 180.0 * VALLEY_H / dy;
    /* approaches HORIZON_HAZE at the horizon, the same amount the mountain feet get, so there is no seam */
    float hz = (float)(HORIZON_HAZE * (1.0 - exp(-D / 45000.0)));
    double contrast = exp(-D / 30000.0);
    Rgb fa = hex(C_FIELD_A), fb = hex(C_FIELD_B), fc = hex(C_FIELD_C), wood = hex(C_WOOD), hazec = hex(C_HAZE);
    if (course_translated()) {
        const Land *l = land_of(-1);
        fa = hex(l->field[0]);
        fb = hex(l->field[1]);
        fc = hex(l->field[2]);
        wood = hex(l->wood);
    }
    for (int x = 0; x < OW; x++) {
        double lat = ((x + 0.5) / OK - 120.0) * D / 150.0;
        double wx = cam_x + D * bg_sv + lat * bg_cv, wz = cam_z + D * bg_cv - lat * bg_sv;
        double n = 0.6 * noise2(wx / 2600.0, wz / 2600.0, 11) + 0.4 * noise2(wx / 800.0, wz / 800.0, 23);
        n = 0.5 + (n - 0.5) * contrast;
        Rgb c = n < 0.5 ? mix(fa, fb, (float)(n * 2.0)) : mix(fb, fc, (float)((n - 0.5) * 2.0));
        double w = (noise2(wx / 420.0, wz / 420.0, 37) - 0.62) * 3.0 * contrast;
        if (w > 0) c = mix(c, wood, (float)(w > 1 ? 1 : w));
        dst[x] = pack(mix(c, hazec, hz));
    }
}

/* The horizon of a Test Drive II scenery: its ring of pictures stands on the horizon and turns with the road. */
static u32 skyline_at(const AmigaImage *im, double x, double up, u32 behind, float strength)
{
    int row = im->h - 1 - (int)up;
    if (up < 0 || row < 0) return behind;
    double u = fmod(x - 120.0 + view_deg * (150.0 * M_PI / 180.0), im->w);
    int cx = (int)(u < 0 ? u + im->w : u);
    u32 p = im->px[row * im->w + (cx < im->w ? cx : im->w - 1)];
    return p >> 24 ? blend(behind, p & 0xFFFFFF, strength) : behind;
}

static void draw_background(int b0, int b1)
{
    for (int oy = b0 / SSF; oy < b1 / SSF; oy++) valley_row(oy);
    u32 mf = blend(C_MTN_FAR, C_HAZE, 0.2f), mn = C_MTN_NEAR, sn = 0xEAF1F6;
    const AmigaImage *line = scenery_horizon();
    float strength = line ? scenery_horizon_at(base_pos) * (amiga.sky ? 1.0f : 0.88f) : 0;
    for (int r = b0; r < b1; r++) {
        if (row_full(r)) continue;
        double yc = row_y(r);
        u32 *pc = col + (size_t)r * RW;
        u8 *pm = mat + (size_t)r * RW;
        const float *pz = zbuf + (size_t)r * RW;
        int oy = r / SSF;
        const u32 *vr = WIN_Y0 + (oy + 0.5) / OK > HORIZON ? valley + (size_t)oy * OW : NULL;
        for (int c = 0; c < RW; c++) {
            if (pz[c] != Z_INF) continue;
            pm[c] = 4;                              /* the original's open side is colour 4 */
            if (vr) {
                pc[c] = vr[c / SSF];
            } else if (yc >= near_top[c]) {
                pc[c] = blend(mn, C_HAZE, 0.05f + (HORIZON_HAZE - 0.05f) * mist[r]);
            } else if (yc >= far_top[c]) {
                /* mf already carries 0.2 haze: 1 - 0.8 * (1 - 0.5) = HORIZON_HAZE at the foot */
                pc[c] = blend(yc < snow[c] ? sn : mf, C_HAZE, 0.05f + 0.45f * mist[r]);
            } else {
                u32 cl = amiga.sky ? cloud_at((c + 0.5) / Q, yc) : 0;
                pc[c] = cl ? cl : sky[r];
                if (strength > 0) pc[c] = skyline_at(line, (c + 0.5) / Q, skyline_y - yc, pc[c], strength);
            }
        }
    }
}

/* ------------------------------------------------------------------------------------------------ */
/* sprites                                                                                          */

#define SPR_MIPS 6

typedef struct {
    u16 seg, off;
    int w, h, hx, hy, ox, oy;
    u8 pm[4], nst;
    u8 *bits;                              /* per pixel: bit k = stored plane k */
    /* reduced copies for strong downscaling: level L (1..nmip) has texels of 2^L x 2^L source pixels, each
     * the most frequent pattern that changes something under op and the share of such pixels (0..255) */
    int nmip;
    int mip_w[SPR_MIPS + 1], mip_h[SPR_MIPS + 1], mip_off[SPR_MIPS + 1];
    u8 *mip[4];                            /* [op]: pattern, coverage pairs of all levels */
} Spr;

#define SPR_CACHE 400
static Spr cache[SPR_CACHE];
static int ncache;

static void cache_clear(void)
{
    for (int i = 0; i < ncache; i++) {
        free(cache[i].bits);
        for (int op = 0; op < 4; op++) free(cache[i].mip[op]);
    }
    ncache = 0;
}

static void build_mips(Spr *s);

static const Spr *spr_get(FarPtr p)
{
    for (int i = 0; i < ncache; i++)
        if (cache[i].seg == p.seg && cache[i].off == p.off) return &cache[i];
    if ((p.seg == 0 && p.off == 0) || ncache == SPR_CACHE) return NULL;
    u16 wb = rd16(p.seg, p.off), h = rd16(p.seg, (u16)(p.off + 2));
    if (wb == 0 || h == 0 || wb > 40 || h > 200) return NULL;
    Spr *s = &cache[ncache];
    s->seg = p.seg; s->off = p.off;
    s->w = wb * 8; s->h = h;
    s->hx = (s16)rd16(p.seg, (u16)(p.off + 4));
    s->hy = (s16)rd16(p.seg, (u16)(p.off + 6));
    s->ox = (s16)rd16(p.seg, (u16)(p.off + 8)) & ~3;
    s->oy = (s16)rd16(p.seg, (u16)(p.off + 10));
    for (int k = 0; k < 4; k++) s->pm[k] = rd8(p.seg, (u16)(p.off + 12 + k));
    s->nst = 0;
    while (s->nst < 4 && (s->pm[s->nst] & 0x0F)) s->nst++;
    u16 block = (u16)(h * wb + (s->pm[3] >> 4));
    s->bits = calloc((size_t)s->w * h, 1);
    s->nmip = 0;
    for (int op = 0; op < 4; op++) s->mip[op] = NULL;
    if (!s->bits) return NULL;
    for (int k = 0; k < s->nst; k++) {
        u16 src = (u16)(p.off + 0x10 + k * block);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < s->w; x++)
                if (rd8(p.seg, (u16)(src + y * wb + (x >> 3))) & (0x80 >> (x & 7)))
                    s->bits[y * s->w + x] |= (u8)(1 << k);
    }
    build_mips(s);
    ncache++;
    return s;
}

typedef struct { u8 a, o, x, touch; } Lut;

/* Per stored-bit-pattern effect on a 3-plane colour index: new = ((old & a) | o) ^ x. Mirrors the
 * blitters' plane map handling (clear/set nibbles, data planes) for the road buffer's planes 0..2. */
static void make_lut(const Spr *s, int op, Lut lut[16])
{
    u8 clr = (s->pm[0] >> 4) & 7, set = (s->pm[1] >> 4) & 7, has = 0;
    for (int k = 0; k < s->nst; k++) has |= s->pm[k] & 7;
    for (int v = 0; v < 16; v++) {
        u8 d_or = 0, d_and = 7, d_xor = 0, d_first = 0, got = 0;
        for (int k = 0; k < s->nst; k++) {
            u8 planes = s->pm[k] & 7;
            bool bit = (v >> k) & 1;
            if (bit) { d_or |= planes; d_xor ^= planes; }
            else d_and &= (u8)~planes;
            d_first |= (u8)((bit ? planes : 0) & ~got);
            got |= planes;
        }
        Lut L = { 7, 0, 0, 0 };
        switch (op) {
        case OP_AND:  L.a = (u8)(d_and & ~clr & 7); break;
        case OP_OR:   L.o = (u8)(d_or | set); break;
        case OP_XOR:  L.x = (u8)(d_xor ^ set); break;
        default:      L.a = (u8)(~(clr | set | has) & 7); L.o = (u8)((set & ~has) | d_first); break;
        }
        L.touch = L.a != 7 || L.o || L.x;
        lut[v] = L;
    }
}

/* Reduced copies of a sprite for each operation (the samples hold colour indices for the operations that
 * follow, so texels cannot be averaged): a texel of level L covers 2^L x 2^L source pixels and holds the
 * most frequent of their patterns that change something under the operation, and the share of such pixels.
 * Drawn with that share as a dithered coverage, a sprite scaled far down keeps its average shape and colour
 * from frame to frame instead of sparkling between the source pixels a sample happens to hit. */
static void build_mips(Spr *s)
{
    int n = 0, off = 0;
    for (int L = 1; L <= SPR_MIPS; L++) {
        int w = (s->w + (1 << L) - 1) >> L, h = (s->h + (1 << L) - 1) >> L;
        s->mip_w[L] = w;
        s->mip_h[L] = h;
        s->mip_off[L] = off;
        off += w * h;
        n = L;
        if (w <= 1 && h <= 1) break;
    }
    s->nmip = n;
    for (int op = 0; op < 4; op++) {
        u8 *m = malloc((size_t)off * 2);
        s->mip[op] = m;
        if (!m) { s->nmip = 0; continue; }
        Lut lut[16];
        make_lut(s, op, lut);
        for (int L = 1; L <= n; L++) {
            int bs = 1 << L;
            for (int ty = 0; ty < s->mip_h[L]; ty++)
                for (int tx = 0; tx < s->mip_w[L]; tx++) {
                    int cnt[16] = { 0 }, area = 0, hit = 0;
                    for (int y = ty * bs; y < ty * bs + bs && y < s->h; y++)
                        for (int x = tx * bs; x < tx * bs + bs && x < s->w; x++) {
                            u8 v = s->bits[y * s->w + x];
                            area++;
                            if (lut[v].touch) { cnt[v]++; hit++; }
                        }
                    int best = 0;
                    for (int v = 1; v < 16; v++) if (cnt[v] > cnt[best]) best = v;
                    u8 *t = m + 2 * (s->mip_off[L] + ty * s->mip_w[L] + tx);
                    t[0] = (u8)(hit ? best : 0);
                    t[1] = (u8)(area ? (hit * 255 + area / 2) / area : 0);
                }
        }
    }
}

static const u8 BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };

static bool dither_pass(float cov, int c, int r) { return (float)BAYER[r & 3][c & 3] + 0.5f < cov * 16.0f; }

/* AMIGA: an Amiga image with reduced copies for strong downscaling, premultiplied ARGB (level L averages
 * 2^L x 2^L pixels), like the sprites' (build_mips). */
typedef struct {
    const AmigaImage *img;
    int nmip;
    int mip_w[SPR_MIPS + 1], mip_h[SPR_MIPS + 1];
    u32 *mip[SPR_MIPS + 1];                /* [0] = the image premultiplied */
} AmImg;

#define AMIMG_CACHE 256
static AmImg amimg[AMIMG_CACHE];
static int namimg;

static void amimg_clear(void)
{
    for (int i = 0; i < namimg; i++)
        for (int L = 0; L <= amimg[i].nmip; L++) free(amimg[i].mip[L]);
    namimg = 0;
}

static const AmImg *amimg_get(const AmigaImage *img)
{
    if (!img) return NULL;
    for (int i = 0; i < namimg; i++)
        if (amimg[i].img == img) return &amimg[i];
    if (namimg == AMIMG_CACHE) return NULL;
    AmImg *a = &amimg[namimg];
    memset(a, 0, sizeof *a);
    a->img = img;
    a->mip_w[0] = img->w;
    a->mip_h[0] = img->h;
    a->mip[0] = malloc((size_t)img->w * img->h * sizeof(u32));
    if (!a->mip[0]) return NULL;
    memcpy(a->mip[0], img->px, (size_t)img->w * img->h * sizeof(u32));   /* alpha is 0 or 255: premultiplied */
    for (int L = 1; L <= SPR_MIPS; L++) {
        int pw = a->mip_w[L - 1], ph = a->mip_h[L - 1], w = (pw + 1) / 2, h = (ph + 1) / 2;
        u32 *m = malloc((size_t)w * h * sizeof(u32));
        if (!m) break;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                u32 acc[4] = { 0 };
                for (int j = 0; j < 2; j++)
                    for (int i = 0; i < 2; i++) {
                        int sx = 2 * x + i < pw ? 2 * x + i : pw - 1, sy = 2 * y + j < ph ? 2 * y + j : ph - 1;
                        u32 p = a->mip[L - 1][sy * pw + sx];
                        for (int k = 0; k < 4; k++) acc[k] += p >> (8 * k) & 255;
                    }
                m[y * w + x] = (acc[3] / 4) << 24 | (acc[2] / 4) << 16 | (acc[1] / 4) << 8 | acc[0] / 4;
            }
        a->mip[L] = m;
        a->mip_w[L] = w;
        a->mip_h[L] = h;
        a->nmip = L;
        if (w <= 1 && h <= 1) break;
    }
    namimg++;
    return a;
}

typedef struct {
    const Spr *s;
    const AmImg *am;                       /* AMIGA: an Amiga image (s is NULL), clipped below y = clip */
    int op, prio, sub, seq;
    bool raw;                              /* position is the top-left corner (no hotspot) */
    double x, y, k, z;
    float alpha;
    int base;                              /* XOR pieces: colour index they are applied to (-1: the pixel's) */
    double clip;
    Lut lut[16];
    u32 pal[8];
    double haze_z;                         /* the depth its haze is taken from */
    float light;
    bool flip;                             /* mirrored about its hot spot: pieces on the wall on the left */
    float far_z;                           /* pieces on a wall: what lies beyond this is another one (0: no limit) */
} Item;

#define MAX_ITEMS 768
static Item items[MAX_ITEMS];
static int nitems;
static float item_light = 1;               /* of the next items: in a tunnel they are darker */

static Item *add_item(u16 handle_addr, int op, int prio, int sub, bool raw, double x, double y, double k,
                      double z, float alpha)
{
    if (nitems == MAX_ITEMS) return NULL;
    const Spr *spr = spr_get(far_rd(DGROUP, handle_addr));   /* decoded here, not on the worker threads */
    if (!spr) return NULL;
    Item *it = &items[nitems];
    *it = (Item){ spr, NULL, op, prio, sub, nitems, raw, x, y, k, z, alpha, -1, 0, { { 0 } }, { 0 }, z, item_light, false, 0 };
    make_lut(spr, op, it->lut);
    for (int m = 0; m < 8; m++) it->pal[m] = lit(hazed(gfx_palette_rgb((u8)(m | 8)), z), item_light);
    nitems++;
    return it;
}

/* AMIGA: an Amiga image at (x, y) (its hot spot), k times its size, at depth z, nothing of it below y = clip
 * (each Amiga object is clipped at its own base line) */
static Item *add_image(const AmigaImage *img, int prio, int sub, double x, double y, double k, double z, double clip)
{
    if (nitems == MAX_ITEMS) return NULL;
    const AmImg *a = amimg_get(img);                         /* built here, not on the worker threads */
    if (!a) return NULL;
    Item *it = &items[nitems];
    *it = (Item){ NULL, a, OP_OR, prio, sub, nitems, false, x, y, k, z, 1.0f, -1, clip, { { 0 } }, { 0 }, z, item_light, false, 0 };
    nitems++;
    return it;
}

static void draw_image(const Item *it, int b0, int b1)
{
    const AmImg *a = it->am;
    const AmigaImage *img = a->img;
    double k = it->k;
    if (img->h * k * Q < 0.75) return;
    double x0 = it->x - img->hx * k, y0 = it->y - img->hy * k;
    int c0 = ss_col(x0), c1 = ss_col(x0 + img->w * k), r0 = ss_row(y0), r1 = ss_row(y0 + img->h * k);
    int rc = ss_row(it->clip);
    if (c0 < 0) c0 = 0;
    if (c1 > RW) c1 = RW;
    if (r0 < b0) r0 = b0;
    if (r1 > b1) r1 = b1;
    if (r1 > rc) r1 = rc;
    if (c0 >= c1 || r0 >= r1) return;
    float zt = (float)it->z - Z_EPS, hz = haze_of(it->haze_z);
    double inv = 1.0 / (k * Q);
    int L = 0;
    for (double px = 1.0 / (k * OK); L < a->nmip && px >= (double)(2 << L); ) L++;
    const u32 *m = a->mip[L];
    int mw = a->mip_w[L], mh = a->mip_h[L];
    u32 hazec = C_HAZE;
    for (int r = r0; r < r1; r++) {
        int sy = (int)floor((r + 0.5 + (WIN_Y0 - y0) * Q) * inv);
        sy = (sy < 0 ? 0 : sy >= img->h ? img->h - 1 : sy) >> L;
        const u32 *mrow = m + (size_t)(sy < mh ? sy : mh - 1) * mw;
        size_t row = (size_t)r * RW;
        for (int c = c0; c < c1; c++) {
            size_t p = row + c;
            if (zbuf[p] < zt) continue;
            int sx = (int)floor((c + 0.5 - x0 * Q) * inv);
            sx = (sx < 0 ? 0 : sx >= img->w ? img->w - 1 : sx) >> L;
            u32 v = mrow[sx < mw ? sx : mw - 1];
            u32 al = v >> 24;
            if (!al) continue;
            u32 rgb = al == 255 ? v & 0xFFFFFF
                                : (u32)((v >> 16 & 255) * 255 / al) << 16 | (u32)((v >> 8 & 255) * 255 / al) << 8
                                  | (u32)((v & 255) * 255 / al);
            rgb = lit(blend(rgb, hazec, hz), it->light);
            col[p] = al == 255 && it->alpha >= 1.0f ? rgb : blend(col[p], rgb, al / 255.0f * it->alpha);
            mat[p] = 7;
        }
    }
}

static int item_cmp(const void *pa, const void *pb)
{
    const Item *a = pa, *b = pb;
    if (a->prio != b->prio) return a->prio - b->prio;
    if (a->z != b->z) return a->z > b->z ? -1 : 1;          /* far first */
    if (a->sub != b->sub) return a->sub - b->sub;
    return a->seq - b->seq;
}

static void draw_item(const Item *it, int b0, int b1)
{
    if (it->am) {
        draw_image(it, b0, b1);
        return;
    }
    const Spr *s = it->s;
    double k = it->k;
    if (s->h * k * Q < 0.75) return;
    double x0 = it->x - (it->raw ? 0 : (it->flip ? s->w - s->hx : s->hx) * k), y0 = it->y - (it->raw ? 0 : s->hy * k);
    int c0 = ss_col(x0), c1 = ss_col(x0 + s->w * k), r0 = ss_row(y0), r1 = ss_row(y0 + s->h * k);
    if (c0 < 0) c0 = 0;
    if (c1 > RW) c1 = RW;
    if (r0 < b0) r0 = b0;
    if (r1 > b1) r1 = b1;
    if (c0 >= c1 || r0 >= r1) return;

    float zt = (float)it->z - Z_EPS, zfar = it->far_z > 0 ? it->far_z : INFINITY;
    float zwall = it->flip ? (float)it->z * 0.7f - Z_EPS : zt;   /* the wall itself comes nearer beside it */
    double inv = 1.0 / (k * Q);
    /* source pixels per output pixel: from two on, the reduced copy whose texels are about that size */
    int L = 0;
    for (double px = 1.0 / (k * OK); L < s->nmip && px >= (double)(2 << L); ) L++;
    if (L > 0 && s->mip[it->op]) {
        const u8 *m = s->mip[it->op] + 2 * s->mip_off[L];
        int mw = s->mip_w[L], mh = s->mip_h[L];
        for (int r = r0; r < r1; r++) {
            int sy = (int)floor((r + 0.5 + (WIN_Y0 - y0) * Q) * inv);
            sy = (sy < 0 ? 0 : sy >= s->h ? s->h - 1 : sy) >> L;
            const u8 *mrow = m + 2 * (size_t)(sy < mh ? sy : mh - 1) * mw;
            size_t row = (size_t)r * RW;
            for (int c = c0; c < c1; c++) {
                size_t p = row + c;
                if (zbuf[p] < (mat[p] == 2 ? zwall : zt) || zbuf[p] > zfar) continue;
                int sx = (int)floor((c + 0.5 - x0 * Q) * inv);
                sx = sx < 0 ? 0 : sx >= s->w ? s->w - 1 : sx;
                sx = (it->flip ? s->w - 1 - sx : sx) >> L;
                const u8 *e = mrow + 2 * (sx < mw ? sx : mw - 1);
                if (!e[1] || (e[1] < 255 && !dither_pass(e[1] * (1.0f / 255.0f), c, r))) continue;
                const Lut *T = &it->lut[e[0]];
                if (it->base >= 0 && mat[p] == 4) continue;
                u8 m2 = (u8)((((it->base < 0 ? mat[p] : (u8)it->base) & T->a) | T->o) ^ T->x);
                mat[p] = m2;
                col[p] = it->alpha >= 1.0f ? it->pal[m2] : blend(col[p], it->pal[m2], it->alpha);
            }
        }
        return;
    }
    for (int r = r0; r < r1; r++) {
        int sy = (int)floor((r + 0.5 + (WIN_Y0 - y0) * Q) * inv);
        if (sy < 0) sy = 0;
        if (sy >= s->h) sy = s->h - 1;
        const u8 *srow = s->bits + sy * s->w;
        size_t row = (size_t)r * RW;
        for (int c = c0; c < c1; c++) {
            size_t p = row + c;
            if (zbuf[p] < (mat[p] == 2 ? zwall : zt) || zbuf[p] > zfar) continue;
            int sx = (int)floor((c + 0.5 - x0 * Q) * inv);
            if (sx < 0) sx = 0;
            if (sx >= s->w) sx = s->w - 1;
            if (it->flip) sx = s->w - 1 - sx;
            const Lut *L = &it->lut[srow[sx]];
            if (!L->touch) continue;
            if (it->base >= 0 && mat[p] == 4) continue;        /* cliff-foot pieces stay off the sky and valley */
            u8 m = (u8)((((it->base < 0 ? mat[p] : (u8)it->base) & L->a) | L->o) ^ L->x);
            mat[p] = m;
            col[p] = it->alpha >= 1.0f ? it->pal[m] : blend(col[p], it->pal[m], it->alpha);
        }
    }
}

/* Size classes (W = quarter-pixel road half-width at the object). Poles, posts, signs and roadside
 * pieces come in 4 scales drawn for W = 128 * (idx + 1); traffic comes in 5 scales (table offsets
 * 0, 8, .. 32) drawn for the half-widths in TRAFFIC_W. The original picks the scale from the row. With
 * --sprite-detail max every object uses its largest, most detailed scale at every distance, scaled down
 * from the reduced copies (build_mips). With auto the most detailed scale is used that is still drawn at
 * LOD_MIN_K of its size or larger, so the smaller sprites give way to the larger ones further away, and
 * sprites are mostly scaled down; traffic never uses its smallest scale (offset 0). */
#define LOD_MIN_K 0.5

bool enh_sprite_detail_max = true;

static int small_idx(double W)
{
    if (enh_sprite_detail_max) return 3;
    for (int idx = 3; idx > 0; idx--)
        if (128.0 * (idx + 1) * LOD_MIN_K <= W) return idx;
    return 0;
}
static double small_k(double W, int idx)
{
    double k = W / (128.0 * (idx + 1));
    return k > 1.6 ? 1.6 : k;
}
static const double TRAFFIC_W[5] = { 65, 129, 198, 300, 461 };
#define TRAFFIC_TOP 32                         /* table offset of the largest traffic scale */

/* The Amiga projection's far road is so small that a car would be less than a pixel from 55 units on: it is never drawn
 * smaller than about 5 pixels wide, and never paler than at AMIGA_CAR_HAZE_Z, so that it is seen coming. */
#define AMIGA_CAR_HAZE_Z 940.0
#define AMIGA_CAR_MIN_W 24.0                   /* in units of TRAFFIC_W */

static double traffic_k(double Z, u8 ts)
{
    double W = 10125.0 * 4.0 / Z;
    if (amiga.projection && W < AMIGA_CAR_MIN_W) W = AMIGA_CAR_MIN_W;
    double k = W / TRAFFIC_W[ts / 8];
    return k > 1.35 ? 1.35 : k;
}

static u8 traffic_scale(double Z)
{
    if (enh_sprite_detail_max) return TRAFFIC_TOP;
    double W = 10125.0 * 4.0 / Z;
    for (int l = 4; l > 1; l--)
        if (TRAFFIC_W[l] * LOD_MIN_K <= W) return (u8)(l * 8);
    return 8;                                  /* the smallest scale's heavy outline stands out too much */
}

static void car_clear(Item *it)
{
    if (!it || !amiga.projection || it->z <= AMIGA_CAR_HAZE_Z) return;
    it->haze_z = AMIGA_CAR_HAZE_Z;
    for (int m = 0; m < 8; m++) it->pal[m] = hazed(gfx_palette_rgb((u8)(m | 8)), it->haze_z);
}

static float fade_alpha(int j, u16 pos, double t, uint64_t now)
{
    SlotFade *f = &fades[j];
    if (f->pos == 0) { f->since = now; f->fade = t > 25.0; }
    f->pos = pos;
    if (!f->fade) return 1.0f;
    double a = (double)(now - f->since) / 0.35e9;
    return a >= 1.0 ? 1.0f : (float)a;
}

/* AMIGA wide roads: the right half's factor at depth t (rows), interpolated like sample_road */
static double lane_wr(double t)
{
    double u = t + frac;
    if (u < 0) u = 0;
    if (u >= nrows) u = nrows - 1e-6;
    int i = (int)u;
    return rows[i].wr + (rows[i + 1].wr - rows[i].wr) * (u - i);
}

/* AMIGA road signs (drive_scene.md §4.3, §4.5): signs 2..0xE on pol poles at the road's edges (bit 7: the left
 * one), the sign 90 * s px above the row and in front of its pole, whose top is behind the middle of the sign, and
 * posts pst every 16 units at the left edge, 35 * s px up. The largest pictures are drawn at about s = 0.45
 * (scale_index5/4: the nearest size from s = 0.34 or 0.375); s is the Amiga row scale, the half-width over 448 px. */
static void amiga_row_objects(const Row *r)
{
    double s = r->hw / 448.0, k = s / 0.45;
    if (!(r->cnt & 0x0F) && am_pst[3] && r->side[0] == SIDE_DROP)
        add_image(am_pst[3], 1, 6, r->sx - r->hw, r->sy - 35.0 * s, k, r->Z, r->sy);
    u8 code = r->obj & 0x3F;
    if (code < 2 || code > 0x0E || !am_sign[code][4]) return;
    double x = (r->obj & 0x80) ? r->sx - r->hw : r->sx + r->wr * r->hw, y = r->sy - 90.0 * s;
    if (am_pol[4]) add_image(am_pol[4], 1, 4, x, y, k, r->Z, r->sy);
    add_image(am_sign[code][4], 1, 5, x, y, k, r->Z, r->sy);
}

static void plan_graffiti(uint64_t now);

/* A little brighter than the walls: they have lights of their own. */
static float object_light(u16 pos)
{
    float l = light_at(pos) + 0.2f;
    return l > 1 ? 1 : l;
}

static void collect_objects(void)
{
    nitems = 0;
    item_light = 1;
    uint64_t now = host_time_ns();
    plan_graffiti(now);

    /* rows: poles, signs, roadside pieces */
    for (int i = 1; i < nrows; i++) {
        const Row *r = &rows[i];
        if (r->tun) continue;                                    /* nothing stands in a tunnel */
        double W = r->hw * 4.0;
        int idx = small_idx(W);
        double k = small_k(W, idx);
        if (r->side[1] == SIDE_DROP && !(r->cnt & 0x0F)) {       /* the poles stand where it goes down */
            u16 e = (u16)(0x0FA7 + 4 * idx);
            const Spr *pol = spr_get(far_rd(DGROUP, (u16)(e + 0x10)));
            double top = r->sy - (pol ? pol->h : 8) * k, x = road_edge(r, 1);
            add_item(e, OP_AND, 1, 6, false, x, top, k, r->Z, 1.0f);
            add_item((u16)(e + 0x10), OP_OR, 1, 7, false, x, top, k, r->Z, 1.0f);
        }
        if (amiga.signs) {                                       /* AMIGA road signs and posts */
            amiga_row_objects(r);
        } else if (!(r->cnt & 0x0F) && r->side[0] == SIDE_DROP) {   /* pole every 16 units, left shoulder */
            u16 e = (u16)(0x0FA7 + 4 * idx);
            const Spr *pol = spr_get(far_rd(DGROUP, (u16)(e + 0x10)));
            double top = r->sy - (pol ? pol->h : 8) * k;
            add_item(e, OP_AND, 1, 6, false, r->sx - 1.25 * r->hw, top, k, r->Z, 1.0f);
            add_item((u16)(e + 0x10), OP_OR, 1, 7, false, r->sx - 1.25 * r->hw, top, k, r->Z, 1.0f);
        }
        u8 t = (u8)((r->obj & 0x3F) - 2);
        if (t <= 6 && !amiga.signs) {                            /* signs with post */
            double x = (r->obj & 0x80) ? r->sx - r->hw : r->sx + r->wr * r->hw;
            u16 post = (u16)(0x1123 + 4 * idx);
            u16 img = (u16)(0x1043 + (t << 5) + 8 * idx);
            const Spr *ps = spr_get(far_rd(DGROUP, post));
            double top = r->sy - (ps ? ps->h : 8) * k;
            add_item((u16)(img + 4), OP_AND, 1, 4, false, x, top, k, r->Z, 1.0f);
            add_item(img, OP_OR, 1, 4, false, x, top, k, r->Z, 1.0f);
            add_item(post, OP_OR, 1, 5, true, x - (ps ? ps->hx : 0) * k, top, k, r->Z, 1.0f);
        }
        const Scenery *th = scenery_at((u16)(base_pos + i));     /* trees, buildings and signs of Test Drive II */
        if (th) {
            double x = th->dir < 0 ? r->sx - (1 + th->out) * r->hw : r->sx + (r->wr + th->out) * r->hw;
            add_image(th->img, 1, 3, x, r->sy, th->size * r->hw, r->Z, r->sy + 1);
        }
        if (i < 55) {                                            /* cliff-foot pieces, XOR as the original */
            for (int d = 0; d < 2; d++) {
            if (r->side[d] == SIDE_DROP) continue;
            bool open = r->side[d] == SIDE_OPEN;                 /* there only the mounds, further out as well */
            if (open ? scenery_loaded() : r->rock[d] < 60) continue;
            u16 pe = DSW((u16)(DS_roadside_pattern + (((u8)((r->cnt + (d ? 0 : 5)) << 1)) & 0x1E)));
            u8 type = (u8)pe, cnt = (u8)(pe >> 8);
            double out = open ? 0.15 + 5.0 * h01((base_pos + i) * 2u + (u32)d) : 0;
            if (type < (open ? 2 : 6)) {
                double s = W / 16.0 > 31 ? 31 : W / 16.0;
                double y = r->sy - floor(s / 2.0) * cnt;
                Item *it = add_item((u16)(0x0FC7 + (type << 4) + 4 * idx), OP_XOR, 0, 0, false,
                                    road_edge(r, d ? 1 : -1) + (d ? out : -out) * r->hw, y, k, r->Z, 1.0f);   /* at the wall */
                /* The original XORs them onto whatever lies below, so the grass mounds (rck*, types 0-1)
                 * straddling the shoulder edge came out half green, half black. Apply each type to one
                 * backdrop: mounds to the shoulder (green), tufts and cracks to the cliff. */
                if (!it) continue;
                it->base = type < 2 ? 1 : 2;
                /* They are drawn for a wall on the right, whose tufts and cracks begin 16 px beside the road's edge:
                 * on the left the same way outwards, or they hang in the air in front of it, and as far back as the
                 * wall leans at their height. */
                it->flip = !d && !open;
                if (it->flip) {
                    it->x -= cliff_lean * (r->sy - y);
                    it->far_z = (float)(r->Z * 1.1 + Z_EPS);
                }
            }
            }
        }
    }

    /* traffic */
    s16 subpos = DSS(DS_r_subpos);
    for (int j = 0; j < 10; j++) {
        u16 si = (u16)(DS_r_traffic_slots + 8 * j);
        u16 pos = DSW(si);
        if (pos == 0) { fades[j].pos = 0; continue; }
        double t = (s16)(u16)(pos - base_pos) + (subpos - car_sub(j)) / 90.0
                   + track_ahead(&trk_car[j]) - view_ahead;      /* both carried on from the last step */
        double X, Y, Z;
        if (t < 0.4 || !sample_road(t, &X, &Y, &Z)) continue;
        /* AMIGA wide roads: the cars going our way keep to the outer lane (queue_slot_car: right edge - 0xE0) */
        double Xl = X + (j < 5 ? -ROAD_HW / 2 : ROAD_HW * (lane_wr(t) - 0.5));
        u8 ts = traffic_scale(Z);
        u16 e = (u16)(ts + DSW((u16)(si + 6)));
        item_light = object_light(pos);
        double k = traffic_k(Z, ts);
        float alpha = fade_alpha(j, pos, t, now);
        double x = screen_x(Xl, Z), y = screen_y(Y, Z);
        /* AMIGA vehicles: the Amiga's largest pictures are the size of the DOS ones, their hot spot a row higher */
        u16 type = (u16)(DSW((u16)(si + 6)) / 40);
        int pic = car_picture(type, DSW((u16)(si + CAR_ART)));
        if (pic >= 0) {
            double ka = traffic_k(Z, TRAFFIC_TOP);
            Item *it = add_image(am_car[pic], 1, 3, x, y - ka, ka / am_car_detail[pic], Z, y);
            if (it) it->alpha = alpha;
            car_clear(it);
            continue;
        }
        car_clear(add_item((u16)(0x1177 + e), OP_AND, 1, 3, false, x, y, k, Z, alpha));
        car_clear(add_item((u16)(0x1173 + e), OP_OR, 1, 3, false, x, y, k, Z, alpha));
    }

    /* police car ahead */
    u8 cs = DSB(DS_r_cop_state);
    bool parked = scene_block.pos && cs == 0;              /* ENH: Test Drive II's road block (sim.c) */
    u16 cop_pos = parked ? scene_block.pos : DSW(DS_r_cop_pos);
    if (scene_block.officer && (parked || cs != 7)) {
        static const double NEARER = 1.0, US_DETAIL = 97 / 92.0;      /* units; Test Drive II's police car is 97 wide */
        double t = (s16)(u16)(scene_block.pos - base_pos) + subpos / 90.0 - view_ahead - NEARER, X, Y, Z;
        bool own = police_country() != POLICE_US;
        int i = scene_block.steps / 4 % OFFICER_PICS;
        const AmigaImage *im = own ? police_officer(i) : scenery_officer(i);
        if (im && t >= 0.4 && sample_road(t, &X, &Y, &Z)) {
            item_light = object_light(scene_block.pos);
            double ka = traffic_k(Z, TRAFFIC_TOP), y = screen_y(Y, Z);
            add_image(im, 1, 3, screen_x(X + sim_block_x(scene_block.pos) - 4, Z), y - ka, ka / (own ? POLICE_DETAIL : US_DETAIL), Z, y);
        }
    }
    if (parked || (cs != 0 && cs != 7)) {
        /* cop_sub counts down within the unit like the player's sub_unit (sim.c: cop_adv), so the
         * sub-unit term has the same sign as the traffic cars' above */
        double t = (s16)(u16)(cop_pos - base_pos) + (subpos - (parked ? 0 : DSS(DS_r_cop_sub))) / 90.0
                   + (parked ? 0 : track_ahead(&trk_cop)) - view_ahead;
        double X, Y, Z;
        if (t >= 0.4 && sample_road(t, &X, &Y, &Z)) {
            item_light = object_light(cop_pos);
            double lane = ROAD_HW / 2 - (parked ? 0 : DSS(DS_r_cop_lane)) * ROAD_HW / 16.0;
            if (scene_block.pos) lane += (sim_block_x(scene_block.pos) - lane) * scene_block.side;
            double Xc = X + lane;
            u8 ts = traffic_scale(Z);
            u16 e = (u16)(0x132B + ts);
            double k = traffic_k(Z, ts);
            double x = screen_x(Xc, Z), y = screen_y(Y, Z);
            if (enh_cop_amiga()) {                         /* AMIGA vehicles, or the police of Europe */
                double ka = traffic_k(Z, TRAFFIC_TOP);
                bool flash = !(DSB(DS_g_stageTime) & 8), waits = DSB(DS_cop_timer) != 0;
                bool brake = (cs == 5 && !waits) || (cs == 6 && waits);      /* slowing down, or stopped */
                int pic = CAR_COP + flash + 2 * brake;
                add_image(am_car[pic], 1, 0, x, y - ka, ka / am_car_detail[pic], Z, y);
            } else {
            add_item((u16)(e + 4), OP_AND, 1, 0, false, x, y, k, Z, 1.0f);
            add_item(e, OP_OR, 1, 0, false, x, y, k, Z, 1.0f);
            if (!(DSB(DS_g_stageTime) & 8)) {
                add_item((u16)(e + 0x2C), OP_AND, 1, 1, false, x, y, k, Z, 1.0f);
                add_item((u16)(e + 0x28), OP_OR, 1, 1, false, x, y, k, Z, 1.0f);
            }
            if (ts == TRAFFIC_TOP) {           /* the original adds it to the largest scale (always, with max) */
                add_item(0x137F, OP_AND, 1, 2, false, x, y, k, Z, 1.0f);
                add_item(0x137B, OP_OR, 1, 2, false, x, y, k, Z, 1.0f);
            }
            }
        }
    }

    /* hazard (slot 12) */
    u16 hp = DSW(DS_r_hazard_slot);
    s16 hr = (s16)(u16)(hp - base_pos);
    if (hp != 0 && hr >= 1 && hr < nrows) {
        double X, Y, Z;
        if (sample_road(hr - frac, &X, &Y, &Z)) {
            item_light = object_light(hp);
            u16 w6 = DSW((u16)(DS_r_hazard_slot + 6));
            double Xh = X + (ROAD_HW / 4.0) * (0.5 + (w6 >> 8));       /* lane quarters right of centre */
            double W = 10125.0 * 4.0 / Z;
            int idx = small_idx(W);
            add_item((u16)(0x1133 + 4 * idx + (w6 & 0xFF)), OP_OR, 0, 0, false,
                     screen_x(Xh, Z), screen_y(Y, Z), small_k(W, idx), Z, 1.0f);
        }
    }
}

/* AMIGA vehicles in the mirror: a layer over the mirror's glass at output resolution, premultiplied ARGB. The
 * original draws the mirror into the EGA picture; an Amiga car goes here instead, and what the original draws
 * over it later cuts it out again. */
#define MIR_X0 240
#define MIR_X1 320
#define MIR_Y0 0x1B
#define MIR_Y1 0x2C
#define MIR_W  (MIR_X1 - MIR_X0)
#define MIR_H  (MIR_Y1 - MIR_Y0)
#define MIR_K  8                               /* the largest output scale */
static u32 mir[MIR_W * MIR_K * MIR_H * MIR_K];
static int mir_k;                              /* the scale it is drawn at */
static bool mir_used;                          /* a car is on it */
static u8 mir_frame[MIR_W * MIR_H];            /* the mirror's frame, drawn over it */

void enh_mirror_begin(void)
{
    if (mir_used || mir_k != OK) memset(mir, 0, sizeof mir);
    mir_used = false;
    mir_k = OK;
}

bool enh_mirror_car(int type, int art, int size, s16 x, s16 y, u16 clip_x, u16 clip_y)
{
    if (mir_k < 1 || mir_k > MIR_K || size > 4) return false;
    int pic = car_picture(type, art);
    const AmImg *a = pic >= 0 ? amimg_get(am_car[pic]) : NULL;
    if (!a) return false;
    const AmigaImage *img = a->img;
    double s = TRAFFIC_W[size] / TRAFFIC_W[TRAFFIC_TOP / 8] * mir_k / am_car_detail[pic];   /* output pixels per pixel of the image */
    double x0 = (x - MIR_X0) * mir_k - img->hx * s, y0 = (y - MIR_Y0) * mir_k - (img->hy + am_car_detail[pic]) * s;
    int c1 = (clip_x * 8 < MIR_X1 ? clip_x * 8 - MIR_X0 : MIR_W) * mir_k;
    int r1 = (clip_y < MIR_Y1 ? clip_y - MIR_Y0 : MIR_H) * mir_k;
    int L = 0;
    while (L < a->nmip && 1.0 / s >= 1.5 * (1 << L)) L++;
    int mw = a->mip_w[L], mh = a->mip_h[L];
    for (int r = y0 > 0 ? (int)y0 : 0; r < r1 && r < y0 + img->h * s; r++) {
        int sy = (int)floor((r + 0.5 - y0) / s);
        if (sy < 0 || sy >= img->h) continue;
        const u32 *row = a->mip[L] + (size_t)((sy >> L) < mh ? sy >> L : mh - 1) * mw;
        for (int c = x0 > 0 ? (int)x0 : 0; c < c1 && c < x0 + img->w * s; c++) {
            int sx = (int)floor((c + 0.5 - x0) / s);
            if (sx < 0 || sx >= img->w) continue;
            u32 v = row[(sx >> L) < mw ? sx >> L : mw - 1], keep = 255 - (v >> 24);
            u32 *d = &mir[r * MIR_W * mir_k + c], o = 0;
            for (int sh = 0; sh < 32; sh += 8) o |= ((v >> sh & 255) + (*d >> sh & 255) * keep / 255) << sh;
            *d = o;
        }
    }
    mir_used = true;
    return true;
}

static void mirror_cut(FarPtr p, int op, s16 x, s16 y, u16 clip_x, u16 clip_y)
{
    const Spr *s = spr_get(p);
    if (!s) return;
    Lut lut[16];
    make_lut(s, op, lut);
    for (int j = 0; j < s->h; j++) {
        int yy = y - s->hy + j;
        if (yy < MIR_Y0 || yy >= MIR_Y1 || yy >= clip_y) continue;
        for (int i = 0; i < s->w; i++) {
            int xx = x - s->hx + i;
            if (xx < MIR_X0 || xx >= MIR_X1 || xx >= clip_x * 8 || !lut[s->bits[j * s->w + i]].touch) continue;
            for (int r = 0; r < mir_k; r++)
                memset(&mir[((yy - MIR_Y0) * mir_k + r) * MIR_W * mir_k + (xx - MIR_X0) * mir_k], 0, (size_t)mir_k * sizeof *mir);
        }
    }
}

void enh_mirror_sprite(FarPtr and_mask, FarPtr or_image, s16 x, s16 y, u16 clip_x, u16 clip_y)
{
    if (!mir_used) return;
    mirror_cut(and_mask, OP_AND, x, y, clip_x, clip_y);
    mirror_cut(or_image, OP_OR, x, y, clip_x, clip_y);
}

/* Paint sprayed on the rock face, not in the original games: a smiley, which is in some players' memory, once on the
 * second and once on the last stage, and some writing, with a snail on the first stage an arrow the way the cars go on
 * the third, a speed camera on the fourth and a chequered flag near the finish. They are somewhere else each time (enh_stage_begin). */
#define GRAF_PX    26                       /* pixels across and down */
#define TEXT_W     74
#define TEXT_H     20
#define GRANDMA_W  78
#define GRANDMA_H  21
#define WAY_W      82
#define WAY_H      22
#define WIMPS_W    67
#define WIMPS_H    22
static const char SMILEY[GRAF_PX][GRAF_PX + 1] = {
    ".........########.........",
    "......#####....#####......",
    "....####..........####....",
    "...###..............###...",
    "..###................###..",
    "..##..................##..",
    ".##.....##......##.....##.",
    ".##.....##......##.....##.",
    "##......##......##......##",
    "##......##......##......##",
    "##......##......##......##",
    "#........................#",
    "#........................#",
    "#....#..............#....#",
    "##...##............##...##",
    "##....##..........##....##",
    ".##....##........##....##.",
    ".##.....###....###.....##.",
    "..##......######......##..",
    "..###......#...#.....###..",
    "...###.....#........###...",
    "....####...#......####....",
    "....#.#####....#####......",
    "....#....########..#......",
    "....#..............#......",
    "...................#......",
};
static const char WRITING[TEXT_H][TEXT_W + 1] = {      /* Bad Schoenau rules! */
    "...................##......#####........##................................",
    ".#####.............##.....##............##.....##..##.....................",
    ".##..##..####...#####.....##............#####.........#####...####........",
    ".##..##.....##.##.###......####...#####.###.##..####..###.##.....##.##..##",
    ".#####...#####.##..##.........##.##.....##..##.##..##.##..##..#####.##..##",
    ".##..##.##..##.##..##.........##.##.....##..##.##..##.##..##.##..##.##..##",
    ".##..##.##.###.##.###.........##.##.....##..##.##..##.##..##.##.###.##..##",
    ".##..##..#####..#####.....#####..##.....##..##.##..##.##..##..#####.##.###",
    ".#####............................#####.........####.................#####",
    "...#..................................#...............................#...",
    "...#..................................#...............................#...",
    "...#..................................####..................##............",
    "........................................##..................##............",
    ".........................#####..........##.....####.........##............",
    ".........................###.##.##..##..##....##..##..#####.##............",
    ".........................##.....##..##..##....######.##.....##............",
    ".........................##.....##..##..##....##......####................",
    ".........................##.....##..##..##.##.##..##.....##.##............",
    ".........................##.....##.###...###...####......##.##............",
    ".................................#####...............#####................",
};
static const char GRANDMA[GRANDMA_H][GRANDMA_W + 1] = {   /* Grandma was faster! and a snail */
    "..#####...........................##..........................................",
    ".##...##..........................##..........................................",
    ".##......##.###..####..#####...#####.#######...####.....##....##..####...#####",
    ".##......###.##.....##.##..##.##..##.##.##.##.....##....##.##.##.....##.##....",
    ".##..###.##......#####.##..##.##..##.##.##.##..#####....##.##.##..#####..####.",
    ".##...##.##.....##..##.##..##.##..##.##.##.##.##..##....##.##.##.##..##.....##",
    ".##...##.##.....##.###.##..##.##.###.##.##.##.##.###.....######..##.###.....##",
    "..#####..##......#####.##..##..#####.##.##.##..#####.....##..##...#####.#####.",
    ".......................................................................#......",
    "..............................................................#######.........",
    "....###................##.................##......#....#....###.....###.......",
    "...##..................##.................##.......#..#....##..#####..##......",
    "..#####..####...#####.#####..####..##.###.##.......####....##.##...##..##.....",
    "...##.......##.##......##...##..##.###.##.##......##.###...##.##.#.##..##.....",
    "...##....#####..####...##...######.##.....##......######...##.##.###...##.....",
    "...##...##..##.....##..##...##.....##..............#####....##.##.....##......",
    "...##...##.###.....##..##...##..##.##.....##........####.....###.######.......",
    "...##....#####.#####....###..####..##.....##........######################....",
    "................#...............#....................######################...",
    "................#...............#......................#......................",
    "................#......................................#......................",
};
static const char WAY[WAY_H][WAY_W + 1] = {   /* <- Stage 4? That way! */
    "..............#####...##...............................##...####..................",
    ".............##...##..##..............................###..##..##.................",
    ".............##......#####..####...#####..####.......####......##.................",
    "..............#####...##.......##.##..##.##..##.....##.##.....##..................",
    "..................##..##....#####.##..##.######....##..##....##...................",
    "..................##..##...##..##.##..##.##........#######........................",
    ".............##...##..##...##.###.##.###.##..##........##....##...................",
    "..............#####....###..#####..#####..####.........##....##...................",
    "......................................##..........................................",
    "..................................#####...........................................",
    "..................................................................................",
    "........................########.##.............##.............................##.",
    "......##...................##....##.............##.............................##.",
    "....####...................##....#####...####..#####....##....##..####..##..##.##.",
    "..##################.......##....##..##.....##..##......##.##.##.....##.##..##.##.",
    "####################.......##....##..##..#####..##......##.##.##..#####.##..##.##.",
    "..##################.......##....##..##.##..##..##......##.##.##.##..##.##..##....",
    "....####...................##....##..##.##.###..##.......######..##.###.##.###.##.",
    "......##...................##....##..##..#####...###.....##..##...#####..#####.##.",
    "......#....................#.............................#..................##....",
    "......#....................#............................................#####.....",
    "..................................................................................",
};
static const char WIMPS[WIMPS_H][WIMPS_W + 1] = {   /* Brakes are for wimps! */
    "######................##...........................................",
    "##...##...............##...........................................",
    "##...##.##.###..####..##..##..####...#####.....####..##.###..####..",
    "######..###.##.....##.##.##..##..##.##............##.###.##.##..##.",
    "##...##.##......#####.####...######..####......#####.##.....######.",
    "##...##.##.....##..##.####...##.........##....##..##.##.....##.....",
    "##...##.##.....##.###.##.##..##..##.....##....##.###.##.....##..##.",
    "######..##......#####.##..##..####..#####......#####.##......####..",
    "...................................................................",
    "...................................................................",
    "...................................................................",
    "......###...........................##........................##...",
    ".....##.......................................................##...",
    "....#####..####..##.###....##....##.##.#######..#####...#####.##...",
    ".....##...##..##.###.##....##.##.##.##.##.##.##.##..##.##.....##...",
    ".....##...##..##.##........##.##.##.##.##.##.##.##..##..####..##...",
    ".....##...##..##.##........##.##.##.##.##.##.##.##..##.....##......",
    ".....##...##..##.##.........######..##.##.##.##.##..##.....##.##...",
    ".....##....####..##.........##..##..##.##.##.##.#####..#####..##...",
    "......#.........................................##.......#.........",
    "......#.........................................##.......#.........",
    "...................................................................",
};
#define SMILE_W    90
#define SMILE_H    22
static const char SMILE[SMILE_H][SMILE_W + 1] = {   /* Smile! and a speed camera that flashes */
    ".......................................................................#.....#.....#.....#",
    "........................................................................#....#.....#....#.",
    ".........................................................................#...#.....#...#..",
    "...########.......................####...##....................##.........................",
    ".############.....................####..####..................####.....##...#########...##",
    ".####....#####..........................####..................####..........#########.....",
    "####.......###..........................####..................####........................",
    "####.............############......##...####.......######.....####......#################.",
    ".####...........###############...####..####.....##########...####.....###################",
    ".##########.....####..####..###...####..####.....###....###...####.....####...####..######",
    "...##########...####..####..####..####..####....####....####..####.....###..#..###..######",
    ".........####...####..####..####..####..####....############..####.....##..###..##########",
    "..........####..####..####..####..####..####....###########....##......##..###..##########",
    "..........####..####..####..####..####..####....#####..................###..#..###########",
    "..........####..####..####..####..####..####....####...................####...############",
    "###.......####..####..####..####..####..####....####.....###...##.......#################.",
    "#####....####...####..####..####..####...####....####..#####..####............#####.......",
    ".############...####..####..####..####...#####...##########...####.............###........",
    "...########......##....##....##....##......###.....######......##..............###........",
    "........#..........................#...........................................###........",
    "........#..........................#...........................................###........",
    "...................................#..........................................#####.......",
};
#define SEEYOU_W    70
#define SEEYOU_H    22
static const char SEEYOU[SEEYOU_H][SEEYOU_W + 1] = {   /* See you 1987 in 2027 */
    "...........#####......................................................",
    "..........##...##.....................................................",
    "..........##.......####...####.....##..##..####..##..##...............",
    "...........#####..##..##.##..##....##..##.##..##.##..##...............",
    "...............##.######.######....##..##.##..##.##..##...............",
    "...............##.##.....##........##..##.##..##.##..##...............",
    "..........##...##.##..##.##..##....##.###.##..##.##.###...............",
    "...........#####...####...####......#####..####...#####...............",
    ".......................................##.............................",
    "...................................#####..............................",
    "......................................................................",
    "..##...####...####..######....##............####...####...####..######",
    ".###..##..##.##..##.....##.................##..##.##..##.##..##.....##",
    "####..##..##.##..##.....##....##.#####.........##.##.###.....##.....##",
    "..##..##..##..####.....##.....##.##..##.......##..######....##.....##.",
    "..##...#####.##..##....##.....##.##..##......##...###.##...##......##.",
    "..##......##.##..##...##......##.##..##.....##....##..##..##......##..",
    "..##..##..##.##..##...##......##.##..##....##.....##..##.##.......##..",
    "#####..####...####....##......##.##..##....######..####..######...##..",
    "......................#........#..................................#...",
    "......................#...........................................#...",
    "......................................................................",
};
#define FLAG_W    48
#define FLAG_H    26
static const char FLAG[FLAG_H][FLAG_W + 1] = {   /* the chequered flag; o is black */
    ".#####..........................................",
    "..###..........................####ooo..........",
    "..###.....................ooo######oooooo#......",
    "..#####................oooooo######oooooo####...",
    "..#########........####oooooo######oooooo######.",
    "..#########oooooo######oooooo##oooo###ooo######.",
    "..#########oooooo######ooo###oooooo######o#####.",
    "..###oo####oooooo############oooooo######oooo##.",
    "..###oooooooooooo##oooo######oooooo######oooooo.",
    "..###oooooo######oooooo######oo####ooo###oooooo.",
    "..###oooooo######oooooo###ooo######oooooo#ooooo.",
    "..#####oooo######oooooooooooo######oooooo####oo.",
    "..###############oo####oooooo######oooooo######.",
    "..#########oooooo######oooooo##oooo###ooo######.",
    "..#########oooooo######ooo###oooooo######o#####.",
    "..###oo####oooooo############oooooo######oooo##.",
    "..###oooooooooooo##oooo######oooooo######oooooo.",
    "..###oooooo######oooooo######oo..o....###oooooo.",
    "..###oooooo######oooooo###.......o........ooooo.",
    "..###..oooo######oooooo..........o...........oo.",
    "..###......######oo.o...........................",
    "..###...............o...........................",
    "..###...........................................",
    "..###...........................................",
    "..###...........................................",
    "..###...........................................",
};
typedef struct {
    const char *px;                         /* h rows of w + 1 characters, # is paint, o black paint */
    int w, h;
    double size;                            /* its height on the wall, in units (30 are about 2.7 m) */
    double wide;                            /* how much it is drawn out along the wall for good: it is read from afar, and
                                             * what depends on the distance would seem to slide along the wall */
    double foot;                            /* its lower edge above the road */
    double slack;                           /* px it may be behind a bend and still be drawn, at the wall's end in sight */
    double least;                           /* the height in px it is never smaller than */
    double aspect;                          /* the part of its true width it is at least seen with, if there is room */
    u32 paint;
    bool left;                              /* on the wall on the left */
    u16 unit;                               /* where it is; 0: nowhere */
    /* for the frame being drawn (plan_graffiti) */
    bool drawn;
    double u0, u1, flat, tall, x0, x1;      /* 1 / depth of its near and far edge; 0: as it lies on the wall .. 1: facing
                                             * the car; height in px; the part of the screen it can be on */
    float alpha, shown;                     /* shown: 0..1, how far it has faded in */
} Graffiti;
enum { GRAF_SMILEY, GRAF_WRITING, GRAF_GRANDMA, GRAF_WAY, GRAF_WIMPS, GRAF_SMILE, GRAF_SEEYOU, GRAF_FLAG,
       GRAF_TD2, GRAF_N = GRAF_TD2 + GRAFFITI };      /* the last: those of Test Drive II, on its courses */
static Graffiti graf[GRAF_N] = {
    { .px = SMILEY[0], .w = GRAF_PX, .h = GRAF_PX, .size = 30.0, .wide = 1.0, .foot = 8.0, .slack = 3.0, .least = 5.0, .aspect = 0.55, .paint = 0xF2D21B },
    { .px = WRITING[0], .w = TEXT_W, .h = TEXT_H, .size = 34.0, .wide = 1.8, .foot = 8.0, .slack = 1.0, .least = 6.0, .aspect = 0.3, .paint = 0x0C0C0C },
    { .px = GRANDMA[0], .w = GRANDMA_W, .h = GRANDMA_H, .size = 30.0, .wide = 1.8, .foot = 8.0, .slack = 1.0, .least = 6.0, .aspect = 0.3, .paint = 0xF2D21B },
    { .px = WAY[0], .w = WAY_W, .h = WAY_H, .size = 32.0, .wide = 1.8, .foot = 8.0, .slack = 1.0, .least = 6.0, .aspect = 0.3, .paint = 0x4DF0E0 },
    { .px = WIMPS[0], .w = WIMPS_W, .h = WIMPS_H, .size = 32.0, .wide = 1.8, .foot = 8.0, .slack = 1.0, .least = 6.0, .aspect = 0.3, .paint = 0xFFC4EC },
    { .px = SMILE[0], .w = SMILE_W, .h = SMILE_H, .size = 30.0, .wide = 1.8, .foot = 8.0, .slack = 1.0, .least = 6.0, .aspect = 0.3, .paint = 0xF4F4F4 },
    { .px = SEEYOU[0], .w = SEEYOU_W, .h = SEEYOU_H, .size = 32.0, .wide = 1.8, .foot = 8.0, .slack = 1.0, .least = 6.0, .aspect = 0.3, .paint = 0xB4FF3C },
    { .px = FLAG[0], .w = FLAG_W, .h = FLAG_H, .size = 40.0, .wide = 1.8, .foot = 8.0, .slack = 1.0, .least = 6.0, .aspect = 0.3, .paint = 0xF4F4F4 },
};
#define GRAF_LOPSIDED 2.0                   /* px */
#define GRAF_FAR   70                       /* seen from so many units away (235 m) at most */
static u32 own_seed;

/* The renderer's own random numbers: the simulation's (rand8) must not change. */
static u32 own_rand(void)
{
    own_seed = own_seed * 1103515245u + 12345u;
    return own_seed >> 16 & 0x7FFF;
}

/* A place on the stage's longest stretch with three lanes (the Amiga's wide roads; the PC's road has the same records),
 * where the wall is far enough from the car for a good look at it. It starts a little later: where the road becomes
 * wide the wall steps back and hides what comes next. 0: there is no such stretch. */
static u16 wide_place(u16 from, u16 to)
{
    int start = 0, best = 0, blen = 0;
    bool wide = false;
    for (int u = from; u <= to; u++) {
        u8 b = DSB((u16)u);
        if (b < 0x6E && REC(b, 0) != 0xFF) {
            bool w = (REC(b, 0) & 15) >= 9;                /* twice the usual right half */
            if (w && !wide) start = u;
            wide = w;
        }
        if (wide && u - start > blen) { best = start; blen = u - start; }
    }
    return blen < 100 ? 0 : (u16)(best + 50 + own_rand() % (u32)(blen - 65));
}

/* A place in the stage's longest gentle left bend, or in one of them if there are several: there the wall turns towards
 * the car, while in a right bend it hides its own far part, and in a sharp left one the place comes into view late. Not
 * far into the bend, or it would be left of the screen at first. 0: there is no such bend. */
static u16 left_bend_place(u16 from, u16 to)
{
    int best[16], n = 0, blen = 60, start = 0, last = 0, sum = 0;
    for (int u = from; u <= to + 1; u++) {
        u8 b = u <= to ? DSB((u16)u) : 0xFF;
        int turn = b < 0x6E ? (s8)REC(b, 1) : 0;                  /* quarters of a degree, < 0 to the left */
        if (start && (turn > 0 || u - last > 12 || u > to)) {     /* a short straight does not end it */
            int len = last - start;
            if (-sum <= 4 * len && len >= blen) {                 /* a degree a unit at most */
                if (len > blen) n = 0;
                blen = len;
                if (n < 16) best[n++] = start;
            }
            start = 0;
        }
        if (turn >= 0) continue;
        if (!start) { start = u; sum = 0; }
        last = u;
        sum += turn;
    }
    if (!n) return 0;
    int at = best[own_rand() % (u32)n];
    return (u16)(at + 35 + own_rand() % 21u);
}

/* A place shortly before the stage's first radar trap that is there on every drive (sim_spawn_object: the trap is 0x28
 * units behind its record, which holds the odds; it measures over the last 8 units before it). 0: there is none. */
static u16 radar_place(u16 from, u16 to)
{
    for (int u = from + 60; u + 0x28 <= to; u++) {
        u8 b = DSB((u16)u);
        if (b < 0x6E && REC(b, 3) == 1) return (u16)(u + 0x28 - 20 - own_rand() % 5u);
    }
    return 0;
}

/* Test Drive II's own graffiti, a smiley, a heart and "Sore heads", on the rocks of its courses: each once, where there
 * is wall enough and the road does not turn towards it before, and one at a time in view. In the original
 * they are drawn there too; where exactly is not known. */
static void spray_td2(u16 from, u16 to)
{
    static char dots[GRAFFITI][32 * 65];
    static const struct { double size, wide; u32 paint; } LOOK[GRAFFITI] = {
        { 30, 1.4, 0xFFDC22 }, { 28, 1.8, 0xF06450 }, { 30, 1.8, 0xD8D8E8 } };
    static s32 spot[2 * 0x1800];                           /* < 0: on the left */
    int n = 0, first = (int)(own_rand() % GRAFFITI);
    for (int d = -1; d <= 1; d += 2)
    for (int u = from + 100; u < to - 150 && n < 2 * 0x1800; u++) {
        int turn = 0;
        bool ok = true;
        for (int k = u + 12; k >= u - 45 && ok; k--) {
            ok = course_side((u16)k, d) == SIDE_ROCK && course_rock((u16)k, d) >= 45 && !course_tunnel((u16)k);
            if (k > u) continue;
            turn += d * (s8)REC(DSB((u16)k), 1);           /* the wall between would hide it, also where it steps back */
            ok = ok && turn <= 8 && turn > -300 && (d < 0 || course_width((u16)k) >= course_width((u16)u) - 0.05);
        }
        if (ok) spot[n++] = d * u;
    }
    for (int i = 0; i < GRAFFITI; i++) {
        int k = (first + i) % GRAFFITI;
        const AmigaImage *im = scenery_graffiti(k);
        if (!im || im->w > 64 || im->h > 32 || !n) continue;
        int x0 = im->w, x1 = 0, y0 = im->h, y1 = 0;        /* without the empty edge */
        for (int y = 0; y < im->h; y++)
            for (int x = 0; x < im->w; x++)
                if (im->px[y * im->w + x]) {
                    x0 = x < x0 ? x : x0, x1 = x + 1 > x1 ? x + 1 : x1;
                    y0 = y < y0 ? y : y0, y1 = y + 1;
                }
        if (x0 >= x1) continue;
        int w = x1 - x0, h = y1 - y0;
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) dots[k][y * (w + 1) + x] = im->px[(y + y0) * im->w + x + x0] ? '#' : '.';
            dots[k][y * (w + 1) + w] = 0;
        }
        Graffiti *g = &graf[GRAF_TD2 + k];
        *g = (Graffiti){ .px = dots[k], .w = w, .h = h, .size = LOOK[k].size, .wide = LOOK[k].wide, .foot = 8.0, .slack = 1.0,
                         .least = 6.0, .aspect = k ? 0.3 : 0.55, .paint = LOOK[k].paint };
        for (int tries = 0; tries < 60 && !g->unit; tries++) {
            s32 at = spot[own_rand() % (u32)n];
            u16 u = (u16)abs(at);
            bool alone = true;
            for (int j = 0; j < GRAFFITI; j++)
                if (j != k && graf[GRAF_TD2 + j].unit && abs((s16)(u16)(graf[GRAF_TD2 + j].unit - u)) < 90) alone = false;
            if (alone) g->unit = u, g->left = at < 0;
        }
        if (getenv("TD_ENH_STATS")) fprintf(stderr, "graffito %d %s at unit %d of %d places\n", k, g->left ? "left" : "right", g->unit ? g->unit - from : -1, n);
    }
}

/* The screen x of the rock face's foot at depth z. */
static double wall_x(double z, bool left)
{
    int n = 0;
    while (n + 2 < nrows && rows[n + 1].Z < z) n++;
    const Row *a = &rows[n], *b = &rows[n + 1];
    double t = (1 / a->Z - 1 / z) / (1 / a->Z - 1 / b->Z);
    double xa = road_edge(a, left ? -1 : 1), xb = road_edge(b, left ? -1 : 1);
    return xa + (xb - xa) * t;
}

/* Beside the road the wall is seen almost edge on: a picture 55 units ahead would be half a pixel wide. So it is drawn
 * out along the wall as far as it takes to be recognized, like the writing on a road, and gets its own shape back as
 * the car comes closer. */
static void plan_graffito(Graffiti *g, double dt)
{
    int i = (s16)(u16)(g->unit - base_pos), last = nrows - 2 < GRAF_FAR ? nrows - 2 : GRAF_FAR;
    g->drawn = false;
    if (!g->unit || i < 1 || i >= last) { g->shown = 0; return; }
    double zc = rows[i].Z, half = g->size * g->wide * g->w / g->h / 2, uc = 1 / zc;
    g->tall = g->size * 180.0 / zc;
    if (g->tall < g->least) g->tall = g->least;
    double u0 = 1 / (zc - half < 20 ? 20 : zc - half), u1 = 1 / (zc + half), near = 1 / rows[8].Z;
    /* in a right bend the wall hides its own far part: the last row in sight, and whether the picture's place is */
    int seen = 1;
    double edge = 1e9;
    for (int n = 1; n < nrows - 1; n++) {
        double x = g->left ? -road_edge(&rows[n], -1) : road_edge(&rows[n], 1);      /* the left as in a mirror */
        if (x >= edge) break;
        edge = x;
        seen = n;
    }
    bool hidden = i > seen && (g->left ? -1 : 1) * wall_x(zc, g->left) > edge + g->slack;
    double far = 1 / rows[seen].Z;
    if (!hidden && uc < far) {
        double d = u0 - u1;
        u1 = uc = far;
        u0 = far + d;
    }
    double want = g->aspect * g->tall * g->w / g->h;
    g->flat = 0;
    if (!hidden && u0 < near && fabs(wall_x(1 / u0, g->left) - wall_x(1 / u1, g->left)) < want) {
        double natural = u0 - u1, step = natural * 0.1;
        for (int k = 0; k < 400 && u0 < near && fabs(wall_x(1 / u0, g->left) - wall_x(1 / u1, g->left)) < want; k++) {
            /* the same to both sides, so that its middle stays where it is on the wall; where the wall ends behind
             * it, no further to the front than a pixel or two */
            if (u1 <= far && fabs(wall_x(1 / u0, g->left) - wall_x(zc, g->left)) >= fabs(wall_x(1 / u1, g->left) - wall_x(zc, g->left)) + GRAF_LOPSIDED) break;
            u0 += step;
            if (u1 > far) u1 = u1 - step > far ? u1 - step : far;
            step *= 1.03;
        }
        if (u1 < far && far < uc) u1 = far;
        if (u0 > near) u0 = near;
        g->flat = (u0 - u1) / natural - 1;
        g->flat = g->flat > 1 ? 1 : g->flat < 0 ? 0 : g->flat;
    }
    g->shown = hidden ? 0 : g->shown + dt / 0.5 > 1 ? 1 : g->shown + (float)(dt / 0.5);
    g->alpha = 0.88f * g->shown;
    g->u0 = u0;
    g->u1 = u1;
    double lo = 1e9, hi = -1e9;
    for (int k = 0; k <= 16; k++) {
        double x = wall_x(1 / (u1 + (u0 - u1) * k / 16), g->left);
        if (x < lo) lo = x;
        if (x > hi) hi = x;
    }
    double lean = 0.5 * (g->size + g->foot) * 180.0 * u0 + 8;     /* the face leans, and its edge is uneven */
    g->x0 = lo - lean;
    g->x1 = hi + lean;
    g->drawn = g->alpha > 0;
}

static void plan_graffiti(uint64_t now)
{
    static uint64_t last;
    double dt = (double)(now - last) / 1e9;
    last = now;
    for (int k = 0; k < GRAF_N; k++) plan_graffito(&graf[k], dt);
}

static void draw_graffito(const Graffiti *g, int b0, int b1)
{
    int i = (s16)(u16)(g->unit - base_pos);
    double z0 = 1 / g->u0, z1 = 1 / g->u1;
    int c0 = g->x0 < 0 ? 0 : ss_col(g->x0), c1 = g->x1 > 319 ? RW : ss_col(g->x1);
    for (int r = b0; r < b1; r++) {
        double y = row_y(r);
        for (int c = c0; c < c1; c++) {
            size_t p = (size_t)r * RW + c;
            double z = zbuf[p];
            if (mat[p] != 2 || z <= z0 || z >= z1 || z <= rows[0].Z + 0.01) continue;
            int n = i;                                     /* the road's height beside this piece of wall */
            while (n > 0 && rows[n].Z > z) n--;
            while (n + 1 < nrows - 1 && rows[n + 1].Z <= z) n++;
            const Row *a = &rows[n], *b = &rows[n + 1];
            double t = (1 / a->Z - 1 / z) / (1 / a->Z - 1 / b->Z);
            double high = g->size * 180.0 / z;             /* px: by its depth, or the same all over */
            high += (g->tall - high) * g->flat;
            if (high < g->least) high = g->least;
            double up = (a->sy + (b->sy - a->sy) * t - y) / high - g->foot / g->size;
            double along = (z1 - z) / (z1 - z0);
            along += ((1 / z - g->u1) / (g->u0 - g->u1) - along) * g->flat;
            if (g->left) along = 1 - along;                /* there its beginning is the nearer end */
            int gx = (int)(along * g->w), gy = (int)floor((1 - up) * g->h);
            if (gx < 0 || gx >= g->w || gy < 0 || gy >= g->h) continue;
            char dot = g->px[gy * (g->w + 1) + gx];
            if (dot == '.') continue;
            col[p] = blend(col[p], blend(dot == 'o' ? 0x0C0C0C : g->paint, C_HAZE, 0.4f * haze_of(z)), g->alpha);
        }
    }
}

static void draw_graffiti(int b0, int b1)
{
    for (int k = 0; k < GRAF_N; k++) if (graf[k].drawn) draw_graffito(&graf[k], b0, b1);
}

static void sort_objects(void) { qsort(items, (size_t)nitems, sizeof items[0], item_cmp); }

static void draw_objects(int b0, int b1)
{
    for (int i = 0; i < nitems; i++) draw_item(&items[i], b0, b1);
}

/* ------------------------------------------------------------------------------------------------ */
/* output, coverage, overlay                                                                        */

static float sharpen = 0.4f;               /* unsharp mask amount after the resolve */

/* Output rows [o0, o1): average SSF x SSF samples in linear light. */
static void resolve_rows(int o0, int o1)
{
    u32 n = (u32)(SSF * SSF), h = n / 2;
    for (int y = o0; y < o1; y++) {
        u32 *dst = soft + (size_t)y * OW;
        for (int x = 0; x < OW; x++) {
            u32 r = 0, g = 0, b = 0;
            for (int j = 0; j < SSF; j++) {
                const u32 *p = col + (size_t)(y * SSF + j) * RW + (size_t)x * SSF;
                for (int i = 0; i < SSF; i++) {
                    r += to_linear[p[i] >> 16 & 255];
                    g += to_linear[p[i] >> 8 & 255];
                    b += to_linear[p[i] & 255];
                }
            }
            dst[x] = (u32)to_srgb[(r + h) / n] << 16 | (u32)to_srgb[(g + h) / n] << 8 | to_srgb[(b + h) / n];
        }
    }
}

/* Output rows [o0, o1): unsharp mask from the resolved image (reads the neighbouring rows). */
static void sharpen_rows(int o0, int o1)
{
    int amt = (int)(sharpen * 256.0f);
    for (int y = o0; y < o1; y++) {
        const u32 *up = soft + (size_t)(y > 0 ? y - 1 : y) * OW, *cur = soft + (size_t)y * OW;
        const u32 *dn = soft + (size_t)(y < OH - 1 ? y + 1 : y) * OW;
        u32 *dst = out + (size_t)y * OW;
        for (int x = 0; x < OW; x++) {
            int xl = x > 0 ? x - 1 : x, xr = x < OW - 1 ? x + 1 : x;
            u32 v = 0;
            for (int sh = 0; sh <= 16; sh += 8) {
                int c = (int)(cur[x] >> sh & 255);
                int nb = (int)(up[x] >> sh & 255) + (int)(dn[x] >> sh & 255)
                         + (int)(cur[xl] >> sh & 255) + (int)(cur[xr] >> sh & 255);
                int o = c + ((c * 4 - nb) * amt >> 10);
                v |= (u32)(o < 0 ? 0 : o > 255 ? 255 : o) << sh;
            }
            dst[x] = v;
        }
    }
}

/* ------------------------------------------------------------------------------------------------ */
/* frame orchestration                                                                              */

/* TD_ENH_STATS=1: render and overlay times on stderr every STATS_EVERY frames, with the rate the frames
 * were actually produced at (the stage loop asks for --frame-rate, but a frame that takes longer than its
 * period pushes the next one back). */
#define STATS_EVERY 300

static bool stats_on;
static int stats_frames;
static double stats_render_ms, stats_render_max, stats_overlay_ms;
static uint64_t stats_since_ns;

static void stats_add(double *acc, uint64_t t0)
{
    if (stats_on) *acc += (double)(host_time_ns() - t0) / 1e6;
}

static void stats_report(void)
{
    uint64_t now = host_time_ns();
    if (!stats_since_ns) stats_since_ns = now;
    if (++stats_frames < STATS_EVERY) return;
    double secs = (double)(now - stats_since_ns) / 1e9;
    fprintf(stderr, "enh: render %.1f ms avg, %.1f ms max; overlay %.1f ms avg; %d frames in %.1f s = %.1f fps\n",
            stats_render_ms / stats_frames, stats_render_max, stats_overlay_ms / stats_frames, stats_frames,
            secs, secs > 0 ? stats_frames / secs : 0.0);
    stats_frames = 0;
    stats_render_ms = stats_render_max = stats_overlay_ms = 0;
    stats_since_ns = now;
}

static void *xrealloc(void *p, size_t n)
{
    void *q = realloc(p, n ? n : 1);
    if (!q) { free(p); return NULL; }
    return q;
}

static int buf_h;                          /* WIN_H the buffers were made for */

static bool ensure_buffers(void)
{
    int k = gfx_output_scale();
    if (k == OK && col && buf_h == WIN_H) return true;
    buf_h = WIN_H;
    OK = k;
    SSF = k == 1 ? 4 : 2;
    Q = OK * SSF;
    OW = 320 * OK;
    OH = WIN_H * OK;
    RW = 320 * Q;
    RH = WIN_H * Q;
    sharpen = k == 1 ? 0.4f : 0.25f;
    size_t rp = (size_t)RW * RH, op = (size_t)OW * OH;
    col = xrealloc(col, rp * sizeof *col);
    mat = xrealloc(mat, rp * sizeof *mat);
    zbuf = xrealloc(zbuf, rp * sizeof *zbuf);
    row_claimed = xrealloc(row_claimed, (size_t)RH * sizeof *row_claimed);
    row_filled = xrealloc(row_filled, (size_t)RH * sizeof *row_filled);
    row_suffix = xrealloc(row_suffix, (size_t)RH * sizeof *row_suffix);
    sky = xrealloc(sky, (size_t)RH * sizeof *sky);
    cliff_jag = xrealloc(cliff_jag, (size_t)RH * sizeof *cliff_jag);
    hill_jag = xrealloc(hill_jag, (size_t)RH * sizeof *hill_jag);
    mist = xrealloc(mist, (size_t)RH * sizeof *mist);
    far_top = xrealloc(far_top, (size_t)RW * sizeof *far_top);
    near_top = xrealloc(near_top, (size_t)RW * sizeof *near_top);
    snow = xrealloc(snow, (size_t)RW * sizeof *snow);
    valley = xrealloc(valley, op * sizeof *valley);
    soft = xrealloc(soft, op * sizeof *soft);
    out = xrealloc(out, op * sizeof *out);
    if (!col || !mat || !zbuf || !row_claimed || !row_filled || !row_suffix || !sky || !cliff_jag || !hill_jag
        || !far_top
        || !near_top || !snow || !valley || !soft || !out) {
        OK = 0;
        return false;
    }
    return true;
}

#define MAX_BANDS 64
static int nbands, band_edge[MAX_BANDS + 1];   /* output rows */

static void plan_bands(void)
{
    nbands = OH / 8 < 24 ? OH / 8 : 24;
    if (nbands < 1) nbands = 1;
    for (int i = 0; i <= nbands; i++) band_edge[i] = OH * i / nbands;
}

static void render_band(int i, void *ctx)
{
    (void)ctx;
    int o0 = band_edge[i], o1 = band_edge[i + 1], b0 = o0 * SSF, b1 = o1 * SSF;
    clear_rows(b0, b1);
    draw_road(b0, b1);
    draw_background(b0, b1);
    draw_graffiti(b0, b1);
    draw_objects(b0, b1);
    resolve_rows(o0, o1);
}

static void sharpen_band(int i, void *ctx)
{
    (void)ctx;
    sharpen_rows(band_edge[i], band_edge[i + 1]);
}

static void cover_rect(int x0, int y0, int w, int h)
{
    for (int y = y0; y < y0 + h; y++) {
        if (y < 0 || y >= 200) continue;
        for (int x = x0; x < x0 + w; x++)
            if (x >= 0 && x < 320) cover[y * 320 + x] = 1;
    }
}

static void cover_mask(FarPtr p, int x, int y, int op)
{
    const Spr *s = spr_get(p);
    if (!s) return;
    Lut lut[16];
    make_lut(s, op, lut);
    for (int j = 0; j < s->h; j++) {
        int yy = y + j;
        if (yy < 0 || yy >= 200) continue;
        for (int i = 0; i < s->w; i++) {
            int xx = x + i;
            if (xx < 0 || xx >= 320) continue;
            const Lut *L = &lut[s->bits[j * s->w + i]];
            if (op == OP_COPY || L->a != 7 || L->o) cover[yy * 320 + xx] = 1;
        }
    }
}

/* What draw_buffer_overlays (0x349D) puts into the road buffer. */
static void update_cover(void)
{
    memset(cover, 0, sizeof cover);
    cover_rect(240, 0x1B, 80, 0x2C - 0x1B);                       /* mirror */
    const Spr *m = spr_get(far_rd(DGROUP, DS_spr_mirr));
    if (m) cover_mask(far_rd(DGROUP, DS_spr_mirr), m->ox, m->oy, OP_AND);
    if (enh_traffic_pictures() && m) {
        Lut lut[16];
        make_lut(m, OP_AND, lut);
        memset(mir_frame, 0, sizeof mir_frame);
        for (int y = MIR_Y0; y < MIR_Y1; y++)
            for (int x = MIR_X0; x < MIR_X1; x++) {
                int i = x - m->ox, j = y - m->oy;
                if (i >= 0 && i < m->w && j >= 0 && j < m->h && lut[m->bits[j * m->w + i]].touch)
                    mir_frame[(y - MIR_Y0) * MIR_W + x - MIR_X0] = 1;
            }
    }
    if (DSB(DS_cop_state) == 6 && DSB(DS_cop_timer) == 0) {
        const Spr *t = spr_get(far_rd(DGROUP, DS_spr_tick));
        if (t) cover_rect(t->ox, t->oy, t->w, t->h);
    }
    if (DSB(DS_g_stageEvent) == 2 && (!course_is_last(DSS(DS_g_stage)) || DSB(DS_ending_shown) != 1)) {
        const char *s = stage_end_text();
        int len = s ? (int)strlen(s) : 0;
        cover_rect((0xA0 - 4 * len) & ~7, 0x50, 8 * len, DSW(DS_text_glyph_h));   /* text is drawn on whole bytes */
    }
    for (int k = 0; k < 4; k++) memcpy(vram_snap[k], gfx_ega_plane(k), sizeof vram_snap[k]);
}

/* Test Drive II's distance and time readout (its ROAD.PES dgt0..9 and <car>DASH.PES "time" sprites, at the
 * positions most of its cars' .BIN files give): miles to the end of the stage in tenths and the stage clock,
 * light blue, "MILES" and the separators light green, in a red frame on black. */
static const u8 TD2_DIGITS[10][5] = {
    { 0xF, 0x9, 0x9, 0x9, 0xF }, { 0x1, 0x1, 0x1, 0x1, 0x1 }, { 0xF, 0x1, 0xF, 0x8, 0xF },
    { 0xF, 0x1, 0xF, 0x1, 0xF }, { 0x9, 0x9, 0xF, 0x1, 0x1 }, { 0xF, 0x8, 0xF, 0x1, 0xF },
    { 0x8, 0x8, 0xF, 0x9, 0xF }, { 0xF, 0x1, 0x1, 0x1, 0x1 }, { 0xF, 0x9, 0xF, 0x9, 0xF },
    { 0xF, 0x9, 0xF, 0x1, 0x1 },
};
static const char *const TD2_TIME[5] = {                  /* the "time" sprite at (248, 3) */
    "                      ##### # #   ### ###                 ",
    "                      # # # # #   #   #                  #",
    "                      # # # # #   ### ###                 ",
    "                      # # # # #   #     #                #",
    "              #       # # # # ### ### ###                 ",
};
#define TD2_UNITS_PER_TENTH 48                            /* 480 road units a mile (the results' 0x5A / 12 Hz) */

/* k x k block at original coordinates (x, y) */
static void block(u32 *px, int k, int x, int y, u32 c)
{
    for (int j = 0; j < k; j++)
        for (int i = 0; i < k; i++) px[(size_t)(y * k + j) * 320 * k + x * k + i] = c;
}

static void td2_digit(u32 *px, int k, int x, int y0, int d, u32 c)
{
    for (int y = 0; y < 5; y++)
        for (int i = 0; i < 4; i++)
            if (TD2_DIGITS[d][y] & (8 >> i)) block(px, k, x + 1 + i, y0 + y, c);
}

/* On the courses of Test Drive II its cars show their own readout, which is part of the roof's picture: only the digits are
 * missing there. The Amiga version's is yellow on dark grey, for the other cars too. */
static void draw_timer(u32 *px, int k)
{
    int at[8] = { 3, 251, 256, 263, 294, 299, 306, 311 };
    bool td2 = course_translated(), yellow = td2 && amiga_dash_active();
    bool own = td2 && td2_car_readout(td2_car_index(flow_car_name(DSS(DS_g_selectedCar))), yellow, at);
    u32 digits = yellow ? 0xEEEE22 : 0x5555FF;
    if (!own) {
        for (int y = 0; y <= 10; y++)
            for (int x = 246; x <= 319; x++) {
                bool frame = x >= 247 && x <= 318 && y >= 1 && y <= 9 && (x == 247 || x == 318 || y == 1 || y == 9);
                block(px, k, x, y, yellow ? (frame ? 0x333333 : 0x222222) : frame ? 0xAA0000 : 0x000000);
            }
        for (int y = 0; y < 5; y++)
            for (int x = 0; TD2_TIME[y][x]; x++)
                if (TD2_TIME[y][x] == '#') block(px, k, 248 + x, 3 + y, yellow ? digits : 0x55FF55);
    }

    int left = (int)stage_end - (int)DSW(DS_road_pos);
    int tenths = left > 0 ? left / TD2_UNITS_PER_TENTH : 0;
    if (tenths > 999) tenths = 999;
    if (at[1] < 0) at[1] = at[2] - 5;
    if (!yellow || tenths >= 100) td2_digit(px, k, at[1], at[0], tenths / 100, digits);
    td2_digit(px, k, at[2], at[0], tenths / 10 % 10, digits);
    td2_digit(px, k, at[3], at[0], tenths % 10, digits);

    int secs = DSW(DS_g_stageTime) / 12;                  /* the results screen's seconds */
    int mm = secs / 60 > 99 ? 99 : secs / 60;
    td2_digit(px, k, at[4], at[0], mm / 10, digits);
    td2_digit(px, k, at[5], at[0], mm % 10, digits);
    td2_digit(px, k, at[6], at[0], secs % 60 / 10, digits);
    td2_digit(px, k, at[7], at[0], secs % 60 % 10, digits);
}

static int hood_car(void);

/* Crack lines at output resolution, about half an original pixel wide, on the windscreen only: they end at the mirror
 * and, with the AMIGA dashboards, at the Amiga's cockpit, which it draws over them (0x1FBD8). */
static void draw_cracks(u32 *px, int k)
{
    static u8 off[320 * 200];                             /* 1 = not the windscreen */
    if (!ncracks) return;
    memcpy(off, cover, sizeof off);
    for (int i = 320; i < 320 * 199; i++) off[i] |= cover[i - 320] & cover[i + 320];    /* the XJ220's gap in the mirror */
    if (amiga_dash_active())
        for (int y = WIN_Y0, car = hood_car(); y < WIN_Y1; y++)
            for (int x = 0; x < 320; x++) off[y * 320 + x] |= amiga_dash_covers(car, x, y);
    u32 c = gfx_palette_rgb(15);
    int w = k / 2 > 1 ? k / 2 : 1, ow = 320 * k;
    for (int i = 0; i < ncracks; i++) {
        int x0 = cracks[i].x0 * k + k / 2, y0 = cracks[i].y0 * k + k / 2;
        int x1 = cracks[i].x1 * k + k / 2, y1 = cracks[i].y1 * k + k / 2;
        int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
        for (;;) {
            for (int j = 0; j < w; j++)
                for (int m = 0; m < w; m++) {
                    int x = x0 + m - w / 2, y = y0 + j - w / 2;
                    if (x < 0 || x >= ow || y < WIN_Y0 * k || y >= WIN_Y1 * k || off[(y / k) * 320 + x / k]) continue;
                    px[(size_t)y * ow + x] = c;
                }
            if (x0 == x1 && y0 == y1) break;
            int e2 = 2 * err;
            if (e2 >= dy) { err += dy; x0 += sx; }
            if (e2 <= dx) { err += dx; y0 += sy; }
        }
    }
}

/* The last picture of the drive (enhanced.h). */
#define KEEP_FADE_NS 700000000ull
static u32 *kept;                                         /* OW x OH */
static int keep_k;                                        /* its scale; 0: none */
static bool keep_mask;
static uint64_t keep_fade_from;

void enh_keep_off(void)
{
    if (keep_k) dirty = true;
    keep_k = 0;
}

void enh_keep(void)
{
    enh_keep_off();
    if (!active) return;
    u32 *p = realloc(kept, (size_t)OW * (size_t)(200 * OK) * sizeof *kept);
    if (!p) return;
    kept = p;
    dirty = true;
    if (!gfx_compose(kept)) return;
    keep_k = OK;
    keep_mask = false;
    keep_fade_from = 0;
}

void enh_keep_dissolve(void)
{
    if (!keep_k) return;
    gfx_clear_screen(15);
    keep_mask = true;
}

void enh_keep_fade(void) { keep_fade_from = host_time_ns(); }
bool enh_keep_dark(void) { return !keep_k || host_time_ns() - keep_fade_from >= KEEP_FADE_NS; }

static void keep_draw(u32 *px)
{
    u32 left = 256;
    if (keep_fade_from) {
        uint64_t t = host_time_ns() - keep_fade_from;
        left = t >= KEEP_FADE_NS ? 0 : (u32)(256 - t * 256 / KEEP_FADE_NS);
    }
    for (int y = 0; y < 200; y++)
        for (int x = 0; x < 320; x++) {
            int b = y * 40 + (x >> 3);
            if (keep_mask && !(gfx_ega_plane(0)[b] & gfx_ega_plane(1)[b] & gfx_ega_plane(2)[b] & gfx_ega_plane(3)[b] & 0x80 >> (x & 7))) continue;
            for (int j = 0; j < keep_k; j++) {
                size_t at = (size_t)(y * keep_k + j) * (size_t)(320 * keep_k) + (size_t)(x * keep_k);
                for (int i = 0; i < keep_k; i++) {
                    u32 c = kept[at + (size_t)i];
                    px[at + (size_t)i] = ((c & 0xFF00FF) * left >> 8 & 0xFF00FF) | ((c & 0xFF00) * left >> 8 & 0xFF00);
                }
            }
        }
}

static bool ov_dirty(void)
{
    bool d = dirty || (keep_k && keep_fade_from);
    dirty = false;
    return d;
}

/* The mirror's picture has one colour for the rock and the ground, brown: on stages without rock it gets the land's. */
static void mirror_ground(u32 *px, int k)
{
    if (course_has_rock()) return;
    const u32 brown = gfx_palette_rgb(10) & 0xFFFFFF, land[2] = { land_of(-1)->a, course_shore(DSW(DS_road_pos)) < 1.5f ? C_WATER : land_of(1)->a };
    for (int y = MIR_Y0; y < MIR_Y1; y++)
        for (int x = MIR_X0, side = 0; x < MIR_X1; x++) {
            u32 *d = px + (size_t)(y * k) * OW + (size_t)x * k;
            if ((*d & 0xFFFFFF) != brown) {
                if (x > MIR_X0 && (d[-1] & 0xFFFFFF) == land[0]) side = 1;      /* over the road */
                continue;
            }
            for (int j = 0; j < k; j++)
                for (int i = 0; i < k; i++) d[(size_t)j * OW + i] = land[side];
        }
}

/* The Amiga cars in the mirror, except under its frame and where the EGA picture changed after the frame. */
static void draw_mirror_cars(u32 *px, int k)
{
    if (!mir_used || mir_k != k) return;
    for (int y = MIR_Y0; y < MIR_Y1; y++)
        for (int x = MIR_X0; x < MIR_X1; x++) {
            if (mir_frame[(y - MIR_Y0) * MIR_W + x - MIR_X0]) continue;
            int b = y * 40 + (x >> 3);
            u8 changed = 0;
            for (int p = 0; p < 4; p++) changed |= gfx_ega_plane(p)[b] ^ vram_snap[p][b];
            if (changed & (0x80 >> (x & 7))) continue;
            for (int j = 0; j < k; j++) {
                const u32 *s = &mir[((y - MIR_Y0) * k + j) * MIR_W * k + (x - MIR_X0) * k];
                u32 *d = px + (size_t)(y * k + j) * OW + (size_t)x * k;
                for (int i = 0; i < k; i++) {
                    u32 keep = 255 - (s[i] >> 24), o = 0;
                    if (keep == 255) continue;
                    for (int sh = 0; sh < 24; sh += 8) o |= ((s[i] >> sh & 255) + (d[i] >> sh & 255) * keep / 255) << sh;
                    d[i] = o;
                }
            }
        }
}

/* AMIGA dashboards: insects on the windscreen, as the Amiga's draw_bugs (0x1E7D2) has them. From 85 mph on, one comes
 * with a chance of 1 in 1024 a drive frame (12 a second); it is a dark speck for five frames and then one of four
 * splats, which stay until the car is changed. */
#define MAX_BUGS 30
static struct { int x, y, left; const AmigaImage *img; } bugs[MAX_BUGS];
static int nbugs;
static u16 bug_time;
static u32 bug_px[200 * 320];               /* what is on the glass, 0xFFRRGGBB; 0: nothing */

static void bugs_clear(void)
{
    nbugs = 0;
    memset(bug_px, 0, sizeof bug_px);
}

static void bugs_step(void)
{
    if (!amiga_dash_active() || DSW(DS_g_stageTime) == bug_time) return;
    bug_time = DSW(DS_g_stageTime);
    bool changed = false;
    const AmigaImage *fly = amiga_image(ROAD_SHP, "bug1", NULL);
    if (fly && nbugs < MAX_BUGS && DSB(DS_g_carSpeedFixed + 1) >= 85 && (own_rand() & 0x3FF) == 0) {
        bugs[nbugs].x = (int)(own_rand() & 0xFF) + 0x20;
        bugs[nbugs].y = (int)(own_rand() & 0x7F);
        bugs[nbugs].left = 5;
        bugs[nbugs++].img = fly;
        changed = true;
    }
    for (int i = 0; i < nbugs; i++) {
        if (!bugs[i].left) continue;
        bugs[i].y -= 2;
        if (--bugs[i].left == 0) {                         /* the splat */
            char n[5] = "bugA";
            n[3] = (char)('A' + (own_rand() & 3));
            bugs[i].img = amiga_image(ROAD_SHP, n, NULL);
        }
        changed = true;
    }
    if (!changed) return;
    memset(bug_px, 0, sizeof bug_px);
    for (int i = 0; i < nbugs; i++) {
        const AmigaImage *im = bugs[i].img;
        for (int y = 0; im && y < im->h; y++)
            for (int x = 0; x < im->w; x++) {
                int sx = bugs[i].x + x, sy = bugs[i].y + y;
                if (im->px[y * im->w + x] && sx < 320 && sy >= WIN_Y0 && sy < WIN_Y1) bug_px[sy * 320 + sx] = im->px[y * im->w + x];
            }
    }
}

static void ov_draw(u32 *px, int k)
{
    if (keep_k && keep_k == k) { keep_draw(px); return; }
    if (!active || k != OK) return;
    uint64_t t0 = host_time_ns();
    const u32 *hood = hood_layer();
    for (int y = WIN_Y0; y < WIN_Y1; y++) {
        const u8 *p0 = gfx_ega_plane(0) + y * 40, *p1 = gfx_ega_plane(1) + y * 40;
        const u8 *p2 = gfx_ega_plane(2) + y * 40, *p3 = gfx_ega_plane(3) + y * 40;
        const u8 *s0 = vram_snap[0] + y * 40, *s1 = vram_snap[1] + y * 40;
        const u8 *s2 = vram_snap[2] + y * 40, *s3 = vram_snap[3] + y * 40;
        /* AMIGA dashboards: outside the original's window the EGA image is its roof and dash: never shown */
        bool ega = y >= DOS_Y0 && y < DOS_Y1;
        for (int bx = 0; bx < 40; bx++) {
            u8 changed = (u8)((p0[bx] ^ s0[bx]) | (p1[bx] ^ s1[bx]) | (p2[bx] ^ s2[bx]) | (p3[bx] ^ s3[bx]));
            if (!ega) changed = 0;
            for (int b = 0; b < 8; b++) {
                int x = bx * 8 + b;
                if ((ega && cover[y * 320 + x]) || (changed & (0x80 >> b))) continue;
                for (int j = 0; j < k; j++) {
                    u32 *d = px + (size_t)(y * k + j) * OW + (size_t)x * k;
                    const u32 *s = out + (size_t)((y - WIN_Y0) * k + j) * OW + (size_t)x * k;
                    u32 bug = bug_px[y * 320 + x];
                    if (bug) for (int i = 0; i < k; i++) d[i] = bug & 0xFFFFFF;
                    else if (hood && hood[y * 320 + x]) for (int i = 0; i < k; i++) d[i] = hood[y * 320 + x] & 0xFFFFFF;
                    else for (int i = 0; i < k; i++) d[i] = s[i];
                }
            }
        }
    }
    mirror_ground(px, k);
    draw_mirror_cars(px, k);
    const u32 *dash = amiga_dash_layer();              /* AMIGA dashboards: the cockpit over everything */
    if (dash)
        for (int y = 0; y < 200; y++)
            for (int x = 0; x < 320; x++) {
                u32 c = dash[y * 320 + x];
                if (!(c >> 24)) continue;
                for (int j = 0; j < k; j++) {
                    u32 *d = px + (size_t)(y * k + j) * OW + (size_t)x * k;
                    for (int i = 0; i < k; i++) d[i] = c & 0xFFFFFF;
                }
            }
    draw_cracks(px, k);
    draw_timer(px, k);
    stats_add(&stats_overlay_ms, t0);
}

/* ------------------------------------------------------------------------------------------------ */
/* public                                                                                           */

void enh_init(void)
{
    init_luts();
    stats_on = getenv("TD_ENH_STATS") != NULL;
    gfx_set_overlay(ov_dirty, ov_draw);
}

static void crash_clear(void)
{
    ncracks = 0;
    hood_clear();
    amiga_dash_dent(false);
    fall_x = fall_y = fall_ahead = fall_pitch = 0;
}

/* The car's number for hood_make: CARS.TXT's order can be changed, so by the name. */
static int hood_car(void)
{
    static const char FIRST[] = "clprvxo";                 /* counta, lotus, p911t, rossa, vette, xj220, opelgt */
    const char *n = flow_car_name(DSS(DS_g_selectedCar));
    if (td2_car_index(n) >= 0) return TD2_HOOD + td2_car_index(n);
    const char *p = *n ? strchr(FIRST, *n | 0x20) : NULL;
    return p ? (int)(p - FIRST) : 3;
}

u32 enh_car_colour(int shade) { return hood_colour(hood_car(), amiga_dash_active(), shade); }

/* Where the Amiga's dashboards begin beside the steering wheel (the EGA ones all at the window's edge). */
static const u8 AMIGA_DASH_ROW[7] = { 112, 111, 115, 111, 108, 110, 111 };

void enh_stage_begin(void)
{
    enh_keep_off();
    cache_clear();
    amimg_clear();
    amiga_art_load();
    mir_used = false;
    mir_k = 0;                                            /* empty the layer at the first mirror */
    bool dash = amiga.dashboards && amiga_dash_begin();   /* AMIGA dashboards: the Amiga's road window */
    win_y0 = dash ? 0 : DOS_Y0;
    win_y1 = dash ? 117 : DOS_Y1;
    cloud_view = 1e9;
    cloud_ns = 0;
    active = false;
    sm_valid = false;
    last_ns = 0;
    world_pos = DSW(DS_road_pos);
    stage_end = world_pos;                                /* the first end marker 0x28 units ahead, as 0x4241 */
    for (u32 u = (u32)world_pos + 0x28; u <= 0xFFFF; u++)
        if (DSB((u16)u) == 0xFF) { stage_end = (u16)(u - 0x28); break; }
    if (course_translated()) stage_end = (u16)(course_stop_to() - 11);      /* the station */
    world_head = world_x = world_z = 0;
    emu_next_ns = 0;
    track_reset();
    crash_clear();
    if (hood_car() >= TD2_HOOD && dash) hood_flat_off();   /* it is in the cockpit's pictures */
    else hood_flat(hood_car(), dash, dash ? AMIGA_DASH_ROW[hood_car()] : WIN_Y1, WIN_Y1);
    memset(fades, 0, sizeof fades);
    bugs_clear();
    own_seed ^= (u32)host_time_ns();
    int len = (int)stage_end - (int)world_pos;            /* the graffiti: not right at the start or the end */
    static const s8 SPRAYED[5][2] = {                     /* by stage; -1: none */
        { GRAF_GRANDMA, -1 }, { GRAF_SMILEY, GRAF_WRITING }, { GRAF_WAY, -1 }, { GRAF_SMILE, -1 }, { GRAF_SMILEY, GRAF_WIMPS } };
    for (int k = 0; k < GRAF_N; k++) graf[k].unit = 0;
    if (course_translated()) spray_td2(world_pos, stage_end);
    if (len > 600 && !course_translated()) {
        const s8 *on = SPRAYED[DSW(DS_g_stage)];
        if (on[0] >= 0) graf[on[0]].unit = (u16)(world_pos + 200 + own_rand() % (u32)(len - 400));
        if (on[1] >= 0)
            do graf[on[1]].unit = (u16)(world_pos + 200 + own_rand() % (u32)(len - 400));
            while (abs((s16)(u16)(graf[on[1]].unit - graf[on[0]].unit)) < (len > 760 ? 120 : 60));   /* one at a time in view */
        if (graf[GRAF_WRITING].unit && len > 2800) {       /* a good mile before the end, where a left bend begins */
            graf[GRAF_WRITING].unit = (u16)(world_pos + 2275 + own_rand() % 16u);
            while (abs((s16)(u16)(graf[GRAF_SMILEY].unit - graf[GRAF_WRITING].unit)) < 120)
                graf[GRAF_SMILEY].unit = (u16)(world_pos + 200 + own_rand() % (u32)(len - 400));
        }
        u16 u = graf[GRAF_GRANDMA].unit ? wide_place(world_pos, stage_end) : 0;
        if (u) graf[GRAF_GRANDMA].unit = u;
        u = graf[GRAF_WAY].unit ? left_bend_place(world_pos, stage_end) : 0;
        if (u) graf[GRAF_WAY].unit = u;
        if (graf[GRAF_SMILE].unit) graf[GRAF_SMILE].unit = radar_place(world_pos, stage_end);   /* or none: it would lie */
        u = graf[GRAF_WIMPS].unit ? left_bend_place(world_pos, stage_end) : 0;
        if (u) {
            graf[GRAF_WIMPS].unit = u;
            if (len > 3200) {                              /* places on this stage's road that are in sight from afar */
                graf[GRAF_SEEYOU].unit = (u16)(world_pos + 2549 + own_rand() % 31u);     /* the last straight */
                graf[GRAF_FLAG].unit = (u16)(world_pos + 3174 + own_rand() % 5u);        /* the last left bend */
            }
            for (int k = GRAF_WIMPS; k < GRAF_N; k++)      /* the smiley keeps away from all of them */
                if (graf[k].unit && abs((s16)(u16)(graf[GRAF_SMILEY].unit - graf[k].unit)) < (len > 760 ? 120 : 60)) {
                    graf[GRAF_SMILEY].unit = (u16)(world_pos + 200 + own_rand() % (u32)(len - 400));
                    k = GRAF_WIMPS - 1;
                }
        }
    }
    dirty = true;
}

void enh_stage_end(void)
{
    active = false;
    amiga_dash_end();
    crash_clear();
    bugs_clear();
    for (int k = 0; k < GRAF_N; k++) graf[k].unit = 0;
    hood_flat_off();
    cache_clear();
    amimg_clear();
    dirty = true;
}

void enh_life_reset(void)
{
    sm_valid = false;
    crash_clear();
    bugs_clear();                                         /* a new car */
    memset(fades, 0, sizeof fades);
    track_reset();
}

void enh_frame(void)
{
    if (!ensure_buffers()) return;
    uint64_t t0 = host_time_ns();
    update_view();
    walk_road();
    prepare_road();
    prepare_background();
    bugs_step();
    collect_objects();
    sort_objects();
    plan_bands();
    host_parallel_for(nbands, render_band, NULL);
    host_parallel_for(nbands, sharpen_band, NULL);
    update_cover();
    active = true;
    dirty = true;
    if (stats_on) {
        double ms = (double)(host_time_ns() - t0) / 1e6;
        stats_render_ms += ms;
        if (ms > stats_render_max) stats_render_max = ms;
        stats_report();
    }
}

/* The cars of the last picture stand still from now on, until the next enh_frame(): their tyres don't roll. */
void enh_cars_stand(void)
{
    bool any = false;
    if (!active) return;
    for (int i = 0; i < nitems; i++)
        for (int back = 0; back < 2; back++) {
            if (!items[i].am) continue;
            bool jeep = am_car[PIC_JEEP + back] && items[i].am->img == am_car[PIC_JEEP + back];
            bool audi = am_car[PIC_AUDI + back] && items[i].am->img == am_car[PIC_AUDI + back];
            bool opel = am_car[PIC_OPEL + back] && items[i].am->img == am_car[PIC_OPEL + back];
            if (!jeep && !audi && !opel) continue;
            const AmImg *a = amimg_get(jeep ? jeep_make(back, true) : opel ? opel_make(back, !amiga.vehicles, true) : audi_make(back, !amiga.vehicles, true));
            if (!a) continue;
            items[i].am = a;
            any = true;
            break;
        }
    if (!any) return;
    host_parallel_for(nbands, render_band, NULL);
    host_parallel_for(nbands, sharpen_band, NULL);
    dirty = true;
}

void enh_gear_box(void)
{
    u8 dt = DSB(DS_dash_timer);
    draw_gear_box();
    if (!emu_frame && dt > 1 && DSB(DS_dash_timer) == (u8)(dt - 1)) DSB(DS_dash_timer) = dt;
}

static void add_crack(u16 a, u16 b)
{
    if (ncracks == (int)(sizeof cracks / sizeof cracks[0])) return;
    cracks[ncracks++] = (Crack){ (s16)(DSB(a) << 1), DSB((u16)(a + 1)), (s16)(DSB(b) << 1), DSB((u16)(b + 1)) };
}

/* Over the left edge: the car flies on, outwards over the hillside, its nose dipping, and hits the slope about 3 m
 * further down (the driver's eye, 12 units up, is 1.1 m above the road). */
#define FALL_NS   780000000.0                   /* 3 m of free fall */
static void fall_down(void)
{
    uint64_t t0 = host_time_ns();
    double out0 = 1.25 * ROAD_HW + FALL_DOWN - DSS(DS_car_x) / 8.0;   /* to where the slope is that low */
    if (out0 < 0) out0 = 0;                                /* it was beside the road on open land already */
    if (DSS(DS_car_x) < 0)                                 /* on the right, on some courses */
        out0 = -((amiga_road_width(DSW(DS_road_pos)) + 0.25) * ROAD_HW + FALL_DOWN + DSS(DS_car_x) / 8.0);
    if (DSS(DS_car_x) < 0 && out0 > 0) out0 = 0;
    for (double t = 0; t < 1; ) {
        host_frame_begin();
        double ns = (double)(host_time_ns() - t0);
        t = ns < FALL_NS ? ns / FALL_NS : 1;
        fall_x = out0 * t;
        fall_y = FALL_DOWN * t * t;
        fall_pitch = 26.0 * t * t;
        fall_ahead = 0.8 * trk_player.ds * t * FALL_NS / SIM_STEP_NS;
        enh_frame();
    }
}

/* 0x392C with the road left as rendered: the seven crack sets appear at the original 8 Hz. */
void enh_crash_sequence(void)
{
    /* What happened (sim.c): the engine revved too high, the car left the road on the left, where it goes down,
     * or it hit something: another car, the police or the rock face. */
    bool blown = DSW(DS_rpm) > sim_rpm_limit(), down = !blown && (DSS(DS_car_x) > 0x264 || DSS(DS_car_x) < -0x236 - sim_amiga_extra_right())
        && !course_tunnel(DSW(DS_road_pos)) && course_side(DSW(DS_road_pos), DSS(DS_car_x) > 0 ? -1 : 1) == SIDE_DROP;
    crash_clear();
    if (down) fall_down();
    enh_cars_stand();
    int fr = host_frame_rate();
    host_set_frame_rate(8);
    crash_sound_play();
    for (u16 set = 0; set < 7; set++) {
        host_frame_begin();
        u16 bx = DSW((u16)(DS_crack_ptrs + (set << 1)));
        u8 cnt = DSB((u16)(DS_crack_counts + set));
        u16 si = set == 0 ? 2 : 0;
        do {
            if (set == 0) { add_crack(bx, (u16)(bx + si)); si = (u16)(si + 2); }
            else { add_crack((u16)(bx + si), (u16)(bx + si + 2)); si = (u16)(si + 4); }
        } while (--cnt != 0);
        draw_mirror_background();
        draw_road_mirror();
        draw_buffer_overlays();
        present_road_buffer();
        update_cover();
        if (hood_car() >= TD2_HOOD) {                      /* there after a fall as well, at once */
            if (!blown && amiga_dash_active()) amiga_dash_dent(true);
            else if (!blown && set == 0) hood_make(hood_car(), false, false, 1, WIN_Y1);
        }
        else if (!blown && !down && set < 3)                                  /* the bonnet folds up in the first three frames */
            hood_make(hood_car(), amiga_dash_active(), DSS(DS_car_x) > 0, (set + 1) / 3.0, WIN_Y1);
        dirty = true;
    }
    host_set_frame_rate(fr);
    /* the original's wait for the fire button is lives_wait(), in run_stage */
}

void enh_cover_sprite(FarPtr mask)
{
    const Spr *s = spr_get(mask);
    if (s) cover_mask(mask, s->ox, s->oy, OP_AND);
    dirty = true;
}
