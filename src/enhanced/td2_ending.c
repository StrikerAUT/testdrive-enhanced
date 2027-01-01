/* The end of Test Drive II as its Amiga version shows it (`duel`, 0x3768..0x3B84), at the last petrol station:
 *   - scen/<course>_gasstation, with the stage's sign from <course>_gasstation.shp if it has one;
 *   - the car in front of it, its lowest row at 180: here the car of this game, cut out of its own petrol station;
 *   - pics/endgame.shp: `guy0` and `gal0`, and over them pairs of pictures, one every few vertical blanks. The driver
 *     turns to us and she winks; or, if the police were left behind or were still after the car at the end, she puts
 *     the handcuffs on him and the sentence is read.
 * The rows from 103 on have the palette cars/<car>.gas.p.
 * Between two stages it shows the station without the two, and like the original the figures of the stage and of the
 * course so far; they follow the end as well. */
#include "td2_ending.h"
#include "enhanced.h"

#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define font8_row am_font8_row                       /* its name in the program (amiga/anames.h) */
#include "../amiga/font8.h"
#include "../amiga/abridge.h"
#include "../amiga_opts.h"
#include "../course.h"
#include "../game/flow.h"
#include "../game/sim_amiga.h"
#include "../host.h"
#include "../platform/gfx.h"
#include "../platform/input.h"
#include "../platform/res.h"
#include "../scenery.h"
#include "../td2_cars.h"
#include "../own_cars.h"

#define W 320
#define H 200
#define SPLIT 103
#define FRAME_NS 80000000ull                         /* 4 vertical blanks and the drawing */

static const char *const COURSE[5] = { "", "sc1", "rock", "euro", "ger" };
static const char SIGN[7][5] = { "bruc", "brad", "john", "tres", "rand", "tony", "kevn" };
/* the pictures of the driver (guy) and the policewoman (gal), '.' = none */
static const char WINK[2][19]   = { "123455556777777777", ".................S" };
static const char ARREST[2][44] = { "123455556777777777777765555555555555554321.",
                                    ".................12345556789999998888888888" };
static const char SENTENCE[] = "License revoked and a 30\nday jail sentence for the\nfollowing infractions:\nExcessive speed.\n"
                               "Reckless driving.\nEvading highway patrol.";

static u32 scene[W * H], shown[W * H];
static bool changed;

static bool compose(u32 *xrgb)
{
    if (changed) memcpy(xrgb, shown, sizeof shown);
    bool c = changed;
    changed = false;
    return c;
}

/* ---- the pictures */

static u32 be32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }

static void read_cmap(const u8 *c, size_t n, u32 *pal)
{
    for (size_t i = 0; i < 32 && 3 * i + 2 < n; i++)
        pal[i] = (u32)(c[3 * i] >> 4) * 17 << 16 | (u32)(c[3 * i + 1] >> 4) * 17 << 8 | (u32)(c[3 * i + 2] >> 4) * 17;
}

/* An ILBM of 320 columns: colour numbers and palette */
static bool read_ilbm(const u8 *d, size_t n, u8 *ix, u32 *pal)
{
    if (n < 12 || memcmp(d, "FORM", 4) || memcmp(d + 8, "ILBM", 4)) return false;
    int w = 0, h = 0, planes = 0, packed = 0, masked = 0;
    bool body = false;
    memset(ix, 0, W * H);
    for (size_t p = 12; p + 8 <= n; ) {
        const u8 *c = d + p + 8;
        size_t len = be32(d + p + 4);
        if (len > n - p - 8) len = n - p - 8;
        if (!memcmp(d + p, "BMHD", 4) && len >= 20) {
            w = c[0] << 8 | c[1];
            h = c[2] << 8 | c[3];
            planes = c[8];
            masked = c[9] == 1;
            packed = c[10];
        } else if (!memcmp(d + p, "CMAP", 4)) {
            read_cmap(c, len, pal);
        } else if (!memcmp(d + p, "BODY", 4) && w == W && planes >= 1 && planes <= 8) {
            size_t i = 0;
            for (int y = 0; y < h && y < H; y++)
                for (int b = 0; b < planes + masked; b++) {
                    u8 row[W / 8] = { 0 };
                    for (int x = 0; x < W / 8 && i < len; ) {
                        int run = packed ? (s8)c[i++] : W / 8 - 1;
                        if (run == -128) continue;
                        if (run >= 0) {
                            for (; run >= 0 && i < len; run--, i++)
                                if (x < W / 8) row[x++] = c[i];
                        } else if (i < len) {
                            for (; run <= 0; run++)
                                if (x < W / 8) row[x++] = c[i];
                            i++;
                        }
                    }
                    for (int x = 0; b < planes && x < W; x++)
                        if (row[x >> 3] & (0x80 >> (x & 7))) ix[y * W + x] |= (u8)(1 << b);
                }
            body = true;
        }
        p += 8 + len + (len & 1);
    }
    return body;
}

/* What the course's end needs, read when it is first asked for */
static struct {
    int course;                                      /* 0 = not tried */
    bool ok;
    u8 station[W * H];
    u32 top[32], low[32];
    u8 *signs, *people;
    size_t signs_n, people_n;
} td2;

bool td2_ending_ready(void)
{
    if (DSW(DS_demo_mode) != 0 || !course_translated()) return false;
    int c = course_selected();
    if (td2.course == c) return td2.ok;
    free(td2.signs);
    free(td2.people);
    memset(&td2, 0, sizeof td2);
    td2.course = c;
    char name[48];
    size_t n = 0, m = 0;
    SDL_snprintf(name, sizeof name, "%s_gasstation", COURSE[c]);
    u8 *pic = scenery_file("scen", name, &n), *pal = scenery_file("cars", "f40.gas.p", &m);
    SDL_snprintf(name, sizeof name, "%s_gasstation.shp", COURSE[c]);
    td2.signs = scenery_file("scen", name, &td2.signs_n);
    td2.people = scenery_file("pics", "endgame.shp", &td2.people_n);
    if (pic && pal && td2.people && m >= 8 + 96 && !memcmp(pal, "CMAP", 4)) {
        read_cmap(pal + 8, 96, td2.low);
        td2.ok = read_ilbm(pic, n, td2.station, td2.top);
    }
    free(pic);
    free(pal);
    return td2.ok;
}

/* A shape at its own place, each half in its palette */
static void put(u32 *to, const u8 *arc, size_t n, const char *name)
{
    static u32 number[32];
    AmigaImage im;
    for (u32 i = 0; i < 32; i++) number[i] = i;
    if (!arc || !scenery_picture(arc, n, name, number, -1, &im)) return;
    for (int j = 0; j < im.h; j++)
        for (int i = 0; i < im.w; i++) {
            int x = im.x + i, y = im.y + j;
            u32 p = im.px[j * im.w + i];
            if (p >> 24 && x >= 0 && x < W && y >= 0 && y < H) to[y * W + x] = (y < SPLIT ? td2.top : td2.low)[p & 31];
        }
    free(im.px);
}

/* ---- the car */

#define CAR_TOP 95                                   /* the rows of its petrol station that it stands in */
static u32 car[W * H];
static bool is_car[W * H];

/* What the station shows around the car, `back`, is taken away from the edges inwards; then what is left of it. */
static void cut_out(const bool *back, int bottom)
{
    static bool seen[W * H], core[W * H], next[W * H];
    static int stack[W * H * 4 + W * 4];
    int n = 0;
    memset(seen, 0, sizeof seen);
    for (int y = CAR_TOP; y < bottom; y++) stack[n++] = y * W, stack[n++] = y * W + W - 1;
    for (int x = 0; x < W; x++) stack[n++] = CAR_TOP * W + x, stack[n++] = (bottom - 1) * W + x;
    while (n) {
        int p = stack[--n], x = p % W, y = p / W;
        if (seen[p] || !back[p]) continue;
        seen[p] = true;
        if (x > 0) stack[n++] = p - 1;
        if (x < W - 1) stack[n++] = p + 1;
        if (y > CAR_TOP) stack[n++] = p - W;
        if (y < bottom - 1) stack[n++] = p + W;
    }
    for (int p = 0; p < W * H; p++) is_car[p] = p >= CAR_TOP * W && p < bottom * W && !seen[p];

    /* the largest piece that 5 x 5 squares fill, and what lies close to it */
    memset(core, 0, sizeof core);
    for (int y = CAR_TOP; y + 5 <= bottom; y++)
        for (int x = 0; x + 5 <= W; x++) {
            bool full = true;
            for (int k = 0; k < 25 && full; k++) full = is_car[(y + k / 5) * W + x + k % 5];
            for (int k = 0; k < 25 && full; k++) core[(y + k / 5) * W + x + k % 5] = true;
        }
    static int piece[W * H];
    int best = 0, most = 0, pieces = 0;
    memset(piece, 0, sizeof piece);
    for (int s = CAR_TOP * W; s < bottom * W; s++) {
        if (!core[s] || piece[s]) continue;
        int size = 0;
        pieces++;
        stack[n++] = s;
        while (n) {
            int p = stack[--n], x = p % W;
            if (p < 0 || p >= W * H || !core[p] || piece[p]) continue;
            piece[p] = pieces;
            size++;
            if (x > 0) stack[n++] = p - 1;
            if (x < W - 1) stack[n++] = p + 1;
            stack[n++] = p - W;
            stack[n++] = p + W;
        }
        if (size > most) { most = size; best = pieces; }
    }
    for (int p = 0; p < W * H; p++) core[p] = best && piece[p] == best;
    for (int k = 0; k < 4; k++) {
        memcpy(next, core, sizeof next);
        for (int y = CAR_TOP; y < bottom; y++)
            for (int x = 0; x < W; x++)
                for (int d = 0; d < 9 && is_car[y * W + x] && !core[y * W + x]; d++) {
                    int u = x + d % 3 - 1, v = y + d / 3 - 1;
                    if (u >= 0 && u < W && core[v * W + u]) next[y * W + x] = true;
                }
        memcpy(core, next, sizeof core);
    }
    memcpy(is_car, core, sizeof is_car);
}

/* The EGA screen as it is now */
static void grab(u32 *to)
{
    for (int i = 0; i < W * H; i++) {
        int v = 0;
        for (int k = 0; k < 4; k++) v |= (gfx_ega_plane(k)[i / 8] >> (7 - i % 8) & 1) << k;
        to[i] = gfx_palette_rgb((u8)v) & 0xFFFFFF;
    }
}

/* The showroom has the same car on black, `show`: what has a colour there is the car, and of the rest only black, its
 * tyres and shadow, is not the station. The two pictures lie some rows and columns apart. */
static void compare_showroom(const u32 *show)
{
    int most = 0, all = 0, dx = 0, dy = 0;
    for (int p = 0; p < W * H; p++) all += show[p] != 0;
    for (int v = 40; v <= 120; v++)
        for (int u = -40; u <= 40; u++) {
            int same = 0;
            for (int y = 0; y < H - v; y += 3)
                for (int x = 0; x < W; x++)
                    if (show[y * W + x] && x + u >= 0 && x + u < W) same += car[(y + v) * W + x + u] == show[y * W + x];
            if (same > most) { most = same; dx = u; dy = v; }
        }
    if (most * 3 < all * 9 / 10) return;                   /* another picture */
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int p = y * W + x, i = x - dx, j = y - dy;
            u32 c = i >= 0 && i < W && j >= 0 ? show[j * W + i] : 0;
            is_car[p] = c || (is_car[p] && !car[p]);
            if (c) car[p] = c;
        }
}

/* The PC's station has a black hole behind the cars, which each of them fills. */
static void pc_car(const char *name)
{
    static u32 bare[W * H], show[W * H];
    static bool back[W * H], hole[W * H];
    char file[30], gas[5] = "gas ", gcar[5] = "gcar", gmsk[5] = "gmsk", side[5] = "car ";
    gfx_select_target(gfx_screen_desc());
    gfx_set_clip(gfx_screen_desc(), 0, 0x28, 0, H);
    gfx_clear_screen(0);
    blit_copy_own(res_find(load_archive("gas.pes", 2000), gas));
    grab(bare);
    snprintf(file, sizeof file, "%ssb.pes", name);
    FarPtr sb = load_archive(file, 0x109A);
    if (own_car_index(name) >= 0 || td2_car_index(name) >= 0) {      /* their masks say it: what looks the same on black and on white */
        for (int k = 0; k < 2; k++) {
            gfx_clear_screen(k ? 15 : 0);
            blit_and_own(res_find(sb, gmsk));
            blit_or_own(res_find(sb, gcar));
            grab(k ? car : bare);
        }
        for (int p = 0; p < W * H; p++) is_car[p] = car[p] == bare[p];
        gfx_clear_screen(0);
        return;
    }
    blit_copy_own(res_find(sb, gcar));
    grab(car);
    gfx_clear_screen(0);
    blit_copy_own(res_find(sb, side));
    grab(show);
    gfx_clear_screen(0);
    memset(hole, 0, sizeof hole);
    for (int y = 100; y < 172; y++)
        for (int x = 0; x + 8 <= W; x++) {
            bool black = true;
            for (int k = 0; k < 32 && black; k++) black = bare[(y + k / 8) * W + x + k % 8] == 0;
            for (int k = 0; k < 32 && black; k++) hole[(y + k / 8) * W + x + k % 8] = true;
        }
    for (int p = 0; p < W * H; p++) back[p] = car[p] == bare[p] && !hole[p];
    cut_out(back, 176);
    compare_showroom(show);
}

/* The largest piece of is_car, its corners touching: the name of the car above it goes. */
static void largest_piece(void)
{
    static int piece[W * H], todo[W * H];
    int best = 0, most = 0, pieces = 0;
    memset(piece, 0, sizeof piece);
    for (int s = 0; s < W * H; s++) {
        if (!is_car[s] || piece[s]) continue;
        int n = 0, size = 0;
        piece[s] = ++pieces;
        todo[n++] = s;
        while (n) {
            int p = todo[--n], x = p % W, y = p / W;
            size++;
            for (int d = 0; d < 9; d++) {
                int u = x + d % 3 - 1, v = y + d / 3 - 1, q = v * W + u;
                if (u < 0 || u >= W || v < 0 || v >= H || !is_car[q] || piece[q]) continue;
                piece[q] = pieces;
                todo[n++] = q;
            }
        }
        if (size > most) { most = size; best = pieces; }
    }
    for (int p = 0; p < W * H; p++) is_car[p] = best && piece[p] == best;
}

/* An added car has a picture of its own, on nothing. The others stand in the showroom as they do at their petrol
 * station, but in front of three plain blues, which are also all that the picture's sides show. */
static bool amiga_car(int number)
{
    const char *file = amiga_car_file(number);
    char name[48];
    bool added = own_car_index(file) >= 0 || td2_car_index(file) >= 0, back[32] = { added };
    SDL_snprintf(name, sizeof name, added ? "%sGasCar" : "%s.ST", file);
    const AmigaPicture *p = amiga_picture(name);
    if (!p || p->w != W || p->h != H) return false;
    int end = W * H;                                       /* the showroom's picture ends where only colour 0 follows */
    while (end > 0 && !p->index[end - 1]) end--;
    for (int i = 0; i < end && !added; i++) if (i % W < 4 || i % W >= W - 4) back[p->index[i] & 31] = true;
    for (int i = 0; i < W * H; i++) {
        is_car[i] = i < end && !back[p->index[i] & 31];
        car[i] = amiga_rgb(p->palette[p->index[i] & 31]) & 0xFFFFFF;
    }
    if (!added) largest_piece();
    return true;
}

static void draw_car(void)
{
    int number = -1, low = 0;
    const char *name = flow_car_name(DSS(DS_g_selectedCar));
    if ((amiga.menu || amiga.dashboards) && amiga_ready()) number = amiga_car_of_dos(DSS(DS_g_selectedCar));
    if (number < 0 || !amiga_car(number)) pc_car(name);
    for (int y = 0; y < H; y++) {
        int n = 0;
        for (int x = 0; x < W; x++) n += is_car[y * W + x];
        if (n > 24) low = y;
    }
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W && y + 179 - low < 183 && y + 179 - low >= 0; x++)
            if (is_car[y * W + x]) scene[(y + 179 - low) * W + x] = car[y * W + x];
}

/* ---- the texts */

static void text(const char *s, int x, int y, u32 c)
{
    for (; *s; s++, x += FONT8_W)
        for (int r = 0; r < FONT8_H; r++)
            for (int b = 0; b < FONT8_W; b++)
                if (font8_row((u8)*s, r) << b & 0x80 && x + b < W && y + r < H) shown[(y + r) * W + x + b] = c;
}

#define LINES 11
static void box(const char *what)                      /* white on black, up to LINES lines */
{
    char line[LINES][40] = { { 0 } };
    int n = 0, k = 0, wide = 0;
    for (const char *s = what; *s; s++) {
        if (*s == '\n') {
            if (++n == LINES) { n--; break; }
            k = 0;
            continue;
        }
        if (k < 38) line[n][k++] = *s;
        if (k > wide) wide = k;
    }
    int w = wide * 8 + 13, h = (n + 1) * 10 + 11, x0 = (W - w) / 2, y0 = 2;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            bool frame = (x == 3 || x == w - 4 || y == 3 || y == h - 4) && x >= 3 && x <= w - 4 && y >= 3 && y <= h - 4;
            shown[(y0 + y) * W + x0 + x] = frame ? 0xFFFFFF : 0;
        }
    for (int i = 0; i <= n; i++) text(line[i], x0 + 7, y0 + 7 + 10 * i, 0xFFFFFF);
}

/* ---- */

static bool pressed(void)
{
    u16 ax = input_poll_drive();
    return (u8)ax == 0xFF || (u8)(ax >> 8) == 0xFF || (ax & 0x10);
}

static bool wait_ns(uint64_t ns)                     /* true: a key */
{
    uint64_t until = host_time_ns() + ns;
    while (host_time_ns() < until) {
        if (pressed()) return true;
        host_pump();
    }
    return false;
}

static void show(void)
{
    changed = true;
    host_present_now();
}

static void lines_add(char *to, size_t size, const char *format, ...)
{
    size_t n = strlen(to);
    va_list ap;
    va_start(ap, format);
    SDL_vsnprintf(to + n, size - n, format, ap);
    va_end(ap);
}

static const char KEY[] = "Press SPACE or ENTER";

static void wait_key(void)
{
    text(KEY, (W - 8 * (int)strlen(KEY)) / 2, 188, 0xFFE040);
    show();
    while (pressed()) host_pump();
    while (!pressed()) host_pump();
}

/* The figures, in the words of the original */
static void figures(s32 score, int seconds, bool last)
{
    char s[400] = "";
    int secs = DSS(DS_g_stageTime), avg = DSS(DS_g_avgSpeed);
    int tenths = (course_stage_length() * 10 + 210) / 420;     /* 420 units are a mile */
    if (DSW(DS_g_tooSlow)) {                                  /* the PC's petrol station ends the game: its own words */
        int k = crt_rand() % 3;
        lines_add(s, sizeof s, "%s\n%s\n", DSTR(DSW(0x792 + k * 2)), DSTR(DSW(0x7B0 + k * 2)));
    }
    lines_add(s, sizeof s, "Section %d of %d: %d.%d miles\n", DSS(DS_g_stage) + 1, course_stage_count(), tenths / 10, tenths % 10);
    lines_add(s, sizeof s, "Your time:      %d:%02d\n", secs / 60, secs % 60);
    lines_add(s, sizeof s, "Your avg speed: %d mph\n", avg);
    lines_add(s, sizeof s, "Your score:     %ld points\n", (long)score);
    if (sim_gas != GAS_FINE) lines_add(s, sizeof s, "You ran out of gas once.\n");
    lines_add(s, sizeof s, "\n%s\n", last ? course_title(course_selected()) : "Overall Performance:");
    lines_add(s, sizeof s, "Your time:      %d:%02d\n", seconds / 60, seconds % 60);
    lines_add(s, sizeof s, "Your score:     %ld points", (long)(s32)DSL(DS_g_totalScore));
    if (!last && !DSW(DS_g_tooSlow)) lines_add(s, sizeof s, "\nYou have %d lives left.", DSS(DS_g_lives));
    box(s);
}

static void make_scene(void)
{
    for (int i = 0; i < W * H; i++) scene[i] = (i / W < SPLIT ? td2.top : td2.low)[td2.station[i] & 31];
    int stage = DSS(DS_g_stage);
    if (stage >= 0 && stage < 7) put(scene, td2.signs, td2.signs_n, SIGN[stage]);
    draw_car();
}

static void open_scene(void)
{
    memcpy(shown, scene, sizeof shown);
    host_save_frame_source();
    host_set_frame_source(compose, W, H);
    host_set_frame_sharp(true);
    show();
    flow_song_play(DS_g_songGas);
    while (input_poll_drive() & 0x10) host_pump();         /* the fire key may still be down from the drive */
}

static void close_scene(void)
{
    flow_song_stop();
    gfx_select_target(gfx_screen_desc());
    gfx_clear_screen(0);
    host_restore_frame_source();
    host_present_now();
}

bool td2_station(s32 score, int seconds)
{
    if (!td2_ending_ready()) return false;
    /* As before with either menu: only the PC's station sends a slow driver home. Both games give two lives. */
    if (!amiga.menu && DSS(DS_g_avgSpeed) < 50) DSW(DS_g_tooSlow) = 1;
    else DSS(DS_g_lives) = (s16)(DSS(DS_g_lives) + 2);
    make_scene();
    open_scene();
    wait_ns(1500000000ull);                                /* the station first; a key: straight to the figures */
    figures(score, seconds, false);
    wait_key();
    enh_keep_off();
    close_scene();
    return true;
}

void td2_ending(s32 score, int seconds)
{
    if (!td2_ending_ready()) return;
    const char *aid = getenv("TD_ENH_ARREST");             /* developer aid: 1 the arrest, 0 not */
    bool arrest = aid ? atoi(aid) != 0 : sim_police_evaded();
    char name[5];

    make_scene();
    put(scene, td2.people, td2.people_n, "guy0");
    put(scene, td2.people, td2.people_n, "gal0");
    open_scene();
    int n = (int)strlen(arrest ? ARREST[0] : WINK[0]);
    bool skip = wait_ns(1300000000ull);
    for (int i = 0; i < n; i++) {
        if (skip && i < n - 1) continue;                   /* a key: straight to the last picture */
        memcpy(shown, scene, sizeof shown);
        char guy = arrest ? ARREST[0][i] : WINK[0][i], gal = arrest ? ARREST[1][i] : WINK[1][i];
        SDL_snprintf(name, sizeof name, "guy%c", guy);
        if (guy != '.') put(shown, td2.people, td2.people_n, name);
        SDL_snprintf(name, sizeof name, "gal%c", gal);
        if (gal != '.') put(shown, td2.people, td2.people_n, name);
        show();
        skip = skip || wait_ns(FRAME_NS);
    }
    if (arrest) box(SENTENCE);
    wait_key();
    if (score >= 0) {
        make_scene();                                      /* without the two, whose heads the figures would hide */
        memcpy(shown, scene, sizeof shown);
        figures(score, seconds, true);
        wait_key();
    }

    close_scene();
}
