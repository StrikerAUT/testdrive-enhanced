/* The Jaguar XJ220's files: see xj220.h. */
#include "xj220.h"

#include <SDL3/SDL.h>
#include <string.h>

static const char *const PC_FILES[] = { "XJ220.BIN", "XJ220.PES", "XJ220.SS", "XJ220LL.PES", "XJ220SB.PES", "XJ220SL.PES" };
static const char *const AMIGA_FILES[] = {
    "XJ220.B", "XJ220.SB", "XJ220.SS", "XJ220.ST", "XJ220.ST.Shp", "XJ220Dash", "XJ220Dash.Shp", "XJ220GasCar",
    "XJ220Logo", "XJ220Logo.Pal", "XJ220Logo.Shp",
};

static const char *base_name(const char *name) { return SDL_strncasecmp(name, "cars/", 5) ? name : name + 5; }

bool xj220_is(const char *car)
{
    /* names from the PC's score table are padded with blanks */
    car = base_name(car);
    return SDL_strncasecmp(car, XJ220_NAME, 5) == 0 && (car[5] == 0 || car[5] == ' ');
}

char *xj220_path(const char *name)
{
    const char *file = base_name(name);
    bool amiga = file != name;
    if (SDL_strncasecmp(file, XJ220_NAME, 5) != 0) return NULL;
    const char *const *list = amiga ? AMIGA_FILES : PC_FILES;
    size_t n = amiga ? SDL_arraysize(AMIGA_FILES) : SDL_arraysize(PC_FILES);
    for (size_t i = 0; i < n; i++) {
        if (SDL_strcasecmp(list[i], file) != 0) continue;
        const char *dirs[2] = { SDL_GetBasePath(), "" };       /* beside the program, or the current folder */
        for (int d = 0; d < 2; d++) {
            char *path = NULL;
            if (!dirs[d]) continue;
            SDL_asprintf(&path, "%sassets/xj220/%s/%s", dirs[d], amiga ? "amiga" : "pc", list[i]);
            if (path && SDL_GetPathInfo(path, NULL)) return path;
            SDL_free(path);
        }
    }
    return NULL;
}

bool xj220_available(void)
{
    static int known = -1;
    if (known >= 0) return known != 0;
    known = 1;
    for (size_t i = 0; i < SDL_arraysize(PC_FILES) + SDL_arraysize(AMIGA_FILES); i++) {
        char name[40];
        bool amiga = i >= SDL_arraysize(PC_FILES);
        SDL_snprintf(name, sizeof name, "%s%s", amiga ? "cars/" : "", amiga ? AMIGA_FILES[i - SDL_arraysize(PC_FILES)] : PC_FILES[i]);
        char *path = xj220_path(name);
        if (!path) known = 0;
        SDL_free(path);
    }
    return known != 0;
}

int xj220_greeting_ms(int n)
{
    if (n < 9) return 0;                                       /* the window goes down */
    return n == 11 ? 700 : 80;                                 /* the hand is up; on its way */
}
