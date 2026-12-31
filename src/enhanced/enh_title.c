/* ENH: ENHANCED under TEST DRIVE at the end of the title sequence (enh_title.h).
 *
 * The letters are made when they are needed, out of the logo on the screen: E and D are its own, N, H, A and C are
 * shapes drawn here that take their chrome from it, row by row: a stem looks like the I, a bar like the bar of the E.
 * So they fit the palette of either version, and nothing of the original is in this file. */
#include "enh_title.h"

#include <string.h>

#define ROWS 20
#define GAP  5                                          /* rows between the two lines */
#define MOVE_MS 1500

const TitleLogo title_logo_ega   = { 143, 25, 16, 302, 171, 31, 235, 6, 275, 28 };
const TitleLogo title_logo_amiga = { 160, 28, 7, 294, 162, 31, 226, 7, 266, 29 };

static u8 still[TITLE_H][TITLE_W], word[ROWS][TITLE_W];
static TitleLogo l;

static u8 logo(int r, int x) { return still[l.y + r][x]; }

/* Is (x, r) part of the letter c, w columns wide? s is the width of a stem. */
static bool inside(char c, int w, int s, int x, int r)
{
    int v = ROWS - 1 - r, end = r < v ? r : v;          /* rows to the nearer end */
    switch (c) {
    case 'H':
        return x < s || x >= w - s || (r >= 8 && r <= 11);
    case 'N': {
        int a = (w - s - 4) * r / (ROWS - 1);           /* the slanting stroke */
        return x < s || x >= w - s || (x >= a && x < a + s + 4);
    }
    case 'A': {
        int a = (w / 2 - 5) * v / (ROWS - 1);           /* the outer edge: a V upside down */
        if (x < a || x >= w - a) return false;
        return x < a + s + 1 || x >= w - a - s - 1 || (r >= 11 && r <= 14);
    }
    default: {                                          /* C */
        static const int round[3] = { 3, 1, 1 };
        if (x < (end < 3 ? round[end] : 0)) return false;
        return r < 4 || r >= 16 || x < s + (r == 4 || r == 15);
    }
    }
}

/* The colour of column k of a stroke that is n wide. */
static u8 chrome(int r, int k, int n)
{
    if (n > l.i_w + 3 && logo(r, l.e + l.e_w / 2)) {    /* a bar */
        int x = k == n - 1 ? l.e_w - 1 : k < l.i_w ? k : l.i_w + (k - l.i_w) % (l.e_w - 1 - l.i_w);
        return logo(r, l.e + x);
    }
    return logo(r, l.i + (k == 0 ? 0 : k == n - 1 ? l.i_w - 1 : 1 + (k - 1) % (l.i_w - 2)));
}

void enh_title_begin(const u8 *pic, const TitleLogo *which)
{
    static const char text[] = "ENHANCED";
    l = *which;
    memcpy(still, pic, sizeof still);
    memset(word, 0, sizeof word);
    int width[8], all = 0;
    for (int i = 0; i < 8; i++) {
        char c = text[i];
        width[i] = c == 'D' ? l.d_w : c == 'A' ? l.e_w + 5 : c == 'N' || c == 'H' ? l.e_w + 2 : l.e_w;
        all += width[i] + (i ? 3 : 0);
    }
    int x = (l.x0 + l.x1 + 1 - all) / 2;
    for (int i = 0; i < 8; x += width[i++] + 3)
        for (int r = 0; r < ROWS; r++) {
            char c = text[i];
            if (c == 'E' || c == 'D') {
                memcpy(&word[r][x], &still[l.y + r][c == 'E' ? l.e : l.d], (size_t)width[i]);
                continue;
            }
            for (int a = 0, b; a < width[i]; a = b + 1) {
                for (b = a; b < width[i] && inside(c, width[i], l.i_w, b, r); b++) {}
                for (int k = a; k < b; k++) word[r][x + k] = chrome(r, k - a, b - a);
            }
        }
}

bool enh_title_frame(u8 *out, u32 ms)
{
    int end = l.y - l.up + ROWS + GAP, y = end;         /* where ENHANCED comes to rest */
    if (ms < MOVE_MS) {                                 /* slower and slower, a little too far and back */
        float t = 1 - (float)ms / MOVE_MS;
        y = end + (int)((float)(TITLE_H - end) * t * t * (2.1f * t - 1.1f) + 100.5f) - 100;
    }
    int up = y - GAP - ROWS;                            /* it pushes TEST DRIVE as soon as it touches it */
    if (up > l.y) up = l.y;
    memcpy(out, still, sizeof still);
    memset(out + l.y * TITLE_W, 0, ROWS * TITLE_W);
    memcpy(out + up * TITLE_W, still[l.y], ROWS * TITLE_W);
    for (int r = 0; r < ROWS && y + r < TITLE_H; r++) memcpy(out + (y + r) * TITLE_W, word[r], TITLE_W);
    return ms < MOVE_MS;
}
