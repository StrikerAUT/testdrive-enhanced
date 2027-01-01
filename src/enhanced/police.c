#include "police.h"

#include <SDL3/SDL.h>
#include <stdlib.h>

#include "../amiga_opts.h"
#include "../course.h"
#include "../game/game.h"
#include "../scenery.h"

/* The pictures' pixels are square: each becomes 6 x 5 here, so that they aren't stretched by the 320 x 200 screen's. */
#define PX 6
#define PY 5
#define OFFICER_MIDDLE 54                   /* the column of his middle */

static const char *const NAME[POLICE_COUNTRIES] = { NULL, "netherlands", "germany", "switzerland", "italy", "france", "spain" };
static AmigaImage pic[POLICE_PICS], officer[OFFICER_PICS];
static int country;

static void drop(void)
{
    for (int i = 0; i < POLICE_PICS; i++) {
        free(pic[i].px);
        pic[i] = (AmigaImage){ 0 };
    }
    for (int i = 0; i < OFFICER_PICS; i++) {
        free(officer[i].px);
        officer[i] = (AmigaImage){ 0 };
    }
    country = POLICE_US;
}

static SDL_Surface *load(const char *folder, const char *name)
{
    const char *dirs[2] = { SDL_GetBasePath(), "" };       /* beside the program, or the current folder */
    SDL_Surface *s = NULL;
    for (int i = 0; i < 2 && !s; i++) {
        char *path = NULL;
        if (!dirs[i] || SDL_asprintf(&path, "%sassets/police/%s%s%s.bmp", dirs[i], amiga.vehicles ? "" : "ega/", folder, name) < 0) continue;
        s = SDL_LoadBMP(path);
        SDL_free(path);
    }
    if (!s) return NULL;
    SDL_Surface *argb = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888);
    SDL_DestroySurface(s);
    return argb;
}

/* One of the pictures side by side, with premultiplied alpha as the renderer wants it. */
static bool take(const SDL_Surface *s, int i, int pics, AmigaImage *to)
{
    int w = s->w / pics, h = s->h;
    u32 *px = malloc((size_t)w * PX * h * PY * sizeof *px);
    if (!px) return false;
    for (int y = 0; y < h * PY; y++) {
        const u32 *row = (const u32 *)((const u8 *)s->pixels + (size_t)(y / PY) * s->pitch) + i * w;
        for (int x = 0; x < w * PX; x++) {
            u32 c = row[x / PX], a = c >> 24;
            px[y * w * PX + x] = a << 24 | (c >> 16 & 255) * a / 255 << 16 | (c >> 8 & 255) * a / 255 << 8 | (c & 255) * a / 255;
        }
    }
    *to = (AmigaImage){ .w = w * PX, .h = h * PY, .hx = w * PX / 2, .hy = (int)(h * PY - POLICE_DETAIL), .px = px };
    return true;
}

int police_stage_begin(void)
{
    drop();
    if (!course_translated()) return country;
    int want;
    if (course_selected() == COURSE_EUROPE) want = POLICE_NL + DSW(DS_g_stage);        /* a country a stage, in this order */
    else if (course_selected() == COURSE_GERMANY) want = POLICE_DE;
    else return country;
    if (want >= POLICE_COUNTRIES) return country;
    SDL_Surface *s = load("", NAME[want]);
    bool ok = s && s->w >= POLICE_PICS && s->w % POLICE_PICS == 0 && s->w <= 4096 && s->h > 8 && s->h <= 1024;
    for (int i = 0; ok && i < POLICE_PICS; i++) ok = take(s, i, POLICE_PICS, &pic[i]);
    SDL_DestroySurface(s);
    if (!ok) { drop(); return country; }
    country = want;
    s = load("officer/", NAME[want]);
    ok = s && s->w >= OFFICER_PICS && s->w % OFFICER_PICS == 0 && s->w <= 4096 && s->h > 8 && s->h <= 1024;
    for (int i = 0; ok && i < OFFICER_PICS; i++) {
        ok = take(s, i, OFFICER_PICS, &officer[i]);
        officer[i].hx = OFFICER_MIDDLE * PX;
    }
    SDL_DestroySurface(s);
    return country;
}

const AmigaImage *police_officer(int i) { return officer[i].px ? &officer[i] : NULL; }
int police_country(void) { return country; }
const AmigaImage *police_picture(int i) { return pic[i].px ? &pic[i] : NULL; }
