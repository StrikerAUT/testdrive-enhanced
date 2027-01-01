/* The files of the cars shipped with the program: see own_cars.h. */
#include "own_cars.h"

#include <SDL3/SDL.h>
#include <string.h>

/* a car's files: its name and one of these */
static const char *const PC_FILES[] = { ".BIN", ".PES", ".SS", "LL.PES", "SB.PES", "SL.PES" };
static const char *const AMIGA_FILES[] = {
    ".B", ".SB", ".SS", ".ST", ".ST.Shp", "Dash", "Dash.Shp", "GasCar", "Logo", "Logo.Pal", "Logo.Shp",
};
static const struct { const char *name, *file, *folder; } CAR[OWN_CARS] = {
    { "xj220", "XJ220", "xj220" },
    { "opelgt", "OPELGT", "opelgt" },
};

static const char *base_name(const char *name) { return SDL_strncasecmp(name, "cars/", 5) ? name : name + 5; }

const char *own_car_name(int i) { return CAR[i].name; }

int own_car_index(const char *car)
{
    car = base_name(car);
    for (int i = 0; i < OWN_CARS; i++) {
        size_t n = strlen(CAR[i].name);
        /* names from the PC's score table are padded with blanks */
        if (SDL_strncasecmp(car, CAR[i].name, n) == 0 && (car[n] == 0 || car[n] == ' ')) return i;
    }
    return -1;
}

bool xj220_is(const char *car) { return own_car_index(car) == OWN_XJ220; }

char *own_car_path(const char *name)
{
    const char *file = base_name(name);
    bool amiga = file != name;
    const char *const *list = amiga ? AMIGA_FILES : PC_FILES;
    size_t n = amiga ? SDL_arraysize(AMIGA_FILES) : SDL_arraysize(PC_FILES);
    for (int c = 0; c < OWN_CARS; c++) {
        size_t len = strlen(CAR[c].name);
        if (SDL_strncasecmp(file, CAR[c].name, len) != 0) continue;
        for (size_t i = 0; i < n; i++) {
            if (SDL_strcasecmp(list[i], file + len) != 0) continue;
            const char *dirs[2] = { SDL_GetBasePath(), "" };   /* beside the program, or the current folder */
            for (int d = 0; d < 2; d++) {
                char *path = NULL;
                if (!dirs[d]) continue;
                SDL_asprintf(&path, "%sassets/%s/%s/%s%s", dirs[d], CAR[c].folder, amiga ? "amiga" : "pc", CAR[c].file, list[i]);
                if (path && SDL_GetPathInfo(path, NULL)) return path;
                SDL_free(path);
            }
        }
    }
    return NULL;
}

bool own_car_available(int i)
{
    static bool asked[OWN_CARS], all[OWN_CARS];
    if (asked[i]) return all[i];
    asked[i] = all[i] = true;
    for (size_t k = 0; k < SDL_arraysize(PC_FILES) + SDL_arraysize(AMIGA_FILES); k++) {
        char name[40];
        bool amiga = k >= SDL_arraysize(PC_FILES);
        SDL_snprintf(name, sizeof name, "%s%s%s", amiga ? "cars/" : "", CAR[i].name,
                     amiga ? AMIGA_FILES[k - SDL_arraysize(PC_FILES)] : PC_FILES[k]);
        char *path = own_car_path(name);
        if (!path) all[i] = false;
        SDL_free(path);
    }
    return all[i];
}

const char *added_car_name(int i)
{
    enum { XJ220_AT = 2 };                                     /* after the F40 and the 959 */
    int own = i == XJ220_AT ? OWN_XJ220 : i == ADDED_CARS - 1 ? OWN_OPEL_GT : -1;
    if (own >= 0) return own_car_available(own) ? own_car_name(own) : NULL;
    if (i > XJ220_AT) i--;
    return td2_car_available(i) ? td2_car_name(i) : NULL;
}

int own_car_picture_ms(const char *car, int n)
{
    switch (own_car_index(car)) {
    case OWN_XJ220:
        if (n < 9) return 0;                                   /* the window goes down */
        return n == 11 ? 700 : 80;                             /* the hand is up; on its way */
    case OWN_OPEL_GT:
        if (n < 8) return n == 0 ? 0 : n < 5 ? 90 : 300;       /* the headlamps turn out; they are lit */
        if (n < 15) return n == 8 ? 400 : n == 14 ? 300 : 110; /* his shadow on the window (td2_driver); it goes down */
        return n == 15 ? 600 : 160;                            /* he smiles, he looks ahead */
    default:
        return 0;
    }
}
