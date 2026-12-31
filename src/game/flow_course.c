/* ENH: the choice of the course, between the title sequence and the car selection (../course.h). The original has none.
 * Not bound by the faithful-port rules (ENGINE.md). */
#include <stdio.h>
#include <string.h>

#include "flow.h"
#include "../amiga/abridge.h"
#include "../amiga_opts.h"
#include "../course.h"
#include "../host.h"
#include "../platform/gfx.h"
#include "../platform/input.h"
#include "../platform/timer.h"

#define LIST_X 16
#define LIST_Y 40
#define LIST_STEP 18
#define MAP_X0 150
#define MAP_Y0 30
#define MAP_X1 311
#define MAP_Y1 142
#define POINTS 700

/* the numbers of the game's palette (DS:00CC) */
enum { BLACK, GREY = 6, YELLOW = 7, DARK = 9, GREEN = 11, RED = 13, BLUE = 14, WHITE };

static void centred(const char *s, s16 x0, s16 x1, s16 y)
{
    gfx_draw_text(s, (s16)((x0 + x1 + 1 - (int)strlen(s) * 8) / 2), y);
}

/* The way of the road, its stages in turns of two colours, a mark where each ends. */
static void draw_map(int c)
{
    static float x[POINTS], y[POINTS];
    static u8 stage[POINTS];
    gfx_fill_rect(MAP_X0, MAP_Y0, MAP_X1 - MAP_X0 + 1, MAP_Y1 - MAP_Y0 + 1, BLACK);
    draw_rect_outline(MAP_X0, MAP_Y0, MAP_X1, MAP_Y1, DARK);
    int n = course_outline(c, x, y, stage, POINTS);
    if (n < 2) {
        gfx_set_text_colours(GREY, BLACK);
        centred("Needs the files of", MAP_X0, MAP_X1, 62);
        centred("Test Drive II (PC)", MAP_X0, MAP_X1, 74);
        centred("in the folder", MAP_X0, MAP_X1, 86);
        centred("\"Game TD2\"", MAP_X0, MAP_X1, 98);
        return;
    }
    float lx = x[0], hx = x[0], ly = y[0], hy = y[0];
    for (int i = 1; i < n; i++) {
        if (x[i] < lx) lx = x[i];
        if (x[i] > hx) hx = x[i];
        if (y[i] < ly) ly = y[i];
        if (y[i] > hy) hy = y[i];
    }
    const float w = MAP_X1 - MAP_X0 - 16, h = MAP_Y1 - MAP_Y0 - 16;
    float sx = w / (hx - lx + 0.01f), sy = h / (hy - ly + 0.01f), s = sx < sy ? sx : sy;
    float ox = MAP_X0 + 8 + (w - (hx - lx) * s) / 2, oy = MAP_Y0 + 8 + (h - (hy - ly) * s) / 2;
    s16 px = 0, py = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < n; i++) {
            s16 qx = (s16)(ox + (x[i] - lx) * s + 0.5f), qy = (s16)(oy + (y[i] - ly) * s + 0.5f);
            bool first = i == 0, last = i == n - 1, station = !first && stage[i] != stage[i - 1];
            if (pass == 0 && !first) gfx_draw_line(px, py, qx, qy, stage[i] & 1 ? YELLOW : WHITE);
            if (pass == 1 && (first || last || station))
                gfx_fill_rect((s16)(qx - 1), (s16)(qy - 1), 3, 3, first ? GREEN : last ? RED : BLUE);
            px = qx;
            py = qy;
        }
}

static void draw_entry(int c, bool on)
{
    s16 y = (s16)(LIST_Y + c * LIST_STEP);
    gfx_fill_rect(LIST_X - 8, (s16)(y - 3), 128, 14, on ? WHITE : BLACK);
    gfx_set_text_colours(on ? BLACK : course_available(c) ? WHITE : DARK, on ? WHITE : BLACK);
    gfx_draw_text(course_name(c), LIST_X, y);
}

/* Test Drive II's level: how much traffic there is. The mountain road has none. */
static void draw_level(int c)
{
    char s[24];
    bool on = c != COURSE_MOUNTAIN && course_available(c);
    gfx_fill_rect(LIST_X - 8, 129, 128, 14, BLACK);
    gfx_fill_rect(0, 181, 320, 8, BLACK);
    if (!on) return;
    snprintf(s, sizeof s, "LEVEL %d of %d", course_level, COURSE_LEVELS);
    gfx_set_text_colours(GREEN, BLACK);
    gfx_draw_text(s, LIST_X, 132);
    gfx_set_text_colours(DARK, BLACK);
    draw_text_centered("Left, Right: the level (traffic)", 181);
}

static void draw_details(int c)
{
    char s[64] = "", best[64] = "", name[24];
    const char *by = course_author(c);
    s32 score;
    draw_map(c);
    gfx_fill_rect(0, 146, 320, 37, BLACK);
    gfx_set_text_colours(YELLOW, BLACK);
    draw_text_centered(course_title(c), 147);
    if (by) snprintf(s, sizeof s, "by %s", by);
    if (course_available(c)) {
        int now = course_selected();
        course_select(c);
        snprintf(s, sizeof s, "%s%s%s%d stages, %d miles", by ? "by " : "", by ? by : "", by ? " - " : "", course_stage_count(), (course_length(c) + 210) / 420);
        if (amiga.menu ? amiga_best_score(name, sizeof name, &score) : scores_best(name, sizeof name, &score))
            snprintf(best, sizeof best, "Best: %ld  %s", (long)score, name);
        course_select(now);
    }
    gfx_set_text_colours(GREY, BLACK);
    draw_text_centered(s, 157);
    draw_text_centered(best, 167);
}

/* As car_select: 0 chosen, -1 the timeout (attract mode), 1 Esc (back to DOS?). */
int course_menu(void)
{
    static int sel;
    int shown = -1, r;
    gfx_select_target(gfx_screen_desc());
    gfx_set_clip(gfx_screen_desc(), 0, 0x28, 0, 200);
    gfx_clear_screen(BLACK);
    gfx_set_text_colours(RED, BLACK);
    draw_text_centered("CHOOSE YOUR ROAD", 10);
    gfx_set_text_colours(DARK, BLACK);
    draw_text_centered("Up, Down: the course    Enter: drive", 190);
    for (int c = 0; c < COURSES; c++) draw_entry(c, false);
    kbd_flush();
    flow_song_play(DS_g_songCarSel);
    for (;;) {
        if (shown != sel) {
            if (shown >= 0) draw_entry(shown, false);
            draw_entry(sel, true);
            draw_details(sel);
            draw_level(sel);
            shown = sel;
        }
        set_deadline(12000);
        int k = menu_key();
        if (k == -1 || k == 1) { r = k; break; }
        if (k == 0x4800) sel = (sel + COURSES - 1) % COURSES;
        else if (k == 0x5000) sel = (sel + 1) % COURSES;
        else if ((k == 0x4B00 || k == 0x4D00) && sel != COURSE_MOUNTAIN) {
            course_level += k == 0x4D00 ? 1 : -1;
            course_level = course_level < 1 ? 1 : course_level > COURSE_LEVELS ? COURSE_LEVELS : course_level;
            draw_level(sel);
        }
        else if ((k == 0x0D || k == ' ') && course_available(sel)) {
            course_select(sel);
            r = 0;
            break;
        }
    }
    flow_song_stop();
    gfx_clear_screen(BLACK);
    host_present_now();
    return r;
}
