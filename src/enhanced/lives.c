/* ENH: the box with the lives left after a crash; see lives.h. Drawn over the finished picture, so it is the
 * same in the PC and the Amiga version. */
#include "lives.h"
#include "enhanced.h"

#include <stdio.h>
#include <string.h>

#define font8_row am_font8_row                       /* its name in the program (amiga/anames.h) */
#include "../amiga/font8.h"
#include "../host.h"
#include "../game/game.h"
#include "../symbols.h"

#define DEAF_NS   700000000ull   /* presses this soon after the crash still belong to it */
#define MAX_CARS  13

enum { BOX_W = 196, BOX_H = 50, BOX_X = (320 - BOX_W) / 2, BOX_Y = 40 };

static int  shown;                                         /* lives */
static bool prompt;

/* a small car from the front: r body and h its lighter edge in the colours of the car driven, d tyres, w window, y lamp */
static const char CAR[7][12] = {
    "..hhhhhhh..",
    ".rwwwwwwwr.",
    "hhhhhhhhhhh",
    "ryyrrrrryyr",
    "rrrrrrrrrrr",
    "ddd.....ddd",
    "dd.......dd",
};

static u32 *pic;
static int  pw, ph;

/* a rectangle in 320 x 200 coordinates */
static void rect(int x, int y, int w, int h, u32 c)
{
    for (int j = y * ph / 200; j < (y + h) * ph / 200; j++)
        for (int i = x * pw / 320; i < (x + w) * pw / 320; i++) pic[j * pw + i] = c;
}

static void text(const char *s, int y, int size, u32 c)
{
    int x = 160 - (int)strlen(s) * FONT8_W * size / 2;
    for (; *s; s++, x += FONT8_W * size)
        for (int r = 0; r < FONT8_H; r++)
            for (int b = 0; b < FONT8_W; b++)
                if (font8_row((u8)*s, r) << b & 0x80) rect(x + b * size, y + r * size, size, size, c);
}

static void draw_box(u32 *xrgb, int w, int h)
{
    pic = xrgb;
    pw = w;
    ph = h;
    rect(BOX_X, BOX_Y, BOX_W, BOX_H, 0xFFFFFF);
    rect(BOX_X + 1, BOX_Y + 1, BOX_W - 2, BOX_H - 2, 0x101018);
    char s[24];
    snprintf(s, sizeof s, shown == 1 ? "%d life left" : "%d lives left", shown);
    text(s, BOX_Y + 6, 1, 0xFFFFFF);
    int n = shown < MAX_CARS ? shown : MAX_CARS;
    for (int k = 0; k < n; k++)
        for (int r = 0; r < 7; r++)
            for (int i = 0; i < 11; i++) {
                char p = CAR[r][i];
                if (p == '.') continue;
                rect(160 - (n * 14 - 3) / 2 + k * 14 + i, BOX_Y + 20 + r, 1, 1,
                     p == 'r' ? enh_car_colour(4) : p == 'h' ? enh_car_colour(5) : p == 'w' ? 0x80D0FF : p == 'y' ? 0xFFE040 : 0x808080);
            }
    if (prompt) text("Press SPACE or ENTER", BOX_Y + 35, 1, 0xFFE040);
}

bool lives_wait(int lives)
{
    if (DSW(DS_demo_mode) != 0) return true;
    shown = lives;
    prompt = false;
    if (lives > 0) host_set_overlay(draw_box);
    u64 t0 = host_time_ns();
    int k;
    for (;;) {
        host_pump();
        k = host_take_continue();
        if (k < 0) break;
        if (host_time_ns() - t0 < DEAF_NS) continue;
        if (k > 0 && prompt) break;
        if (!prompt) {
            prompt = true;
            host_set_overlay(lives > 0 ? draw_box : NULL); /* shows the picture again, now with the prompt */
        }
    }
    host_set_overlay(NULL);
    host_kbd_flush();
    return k > 0;
}
