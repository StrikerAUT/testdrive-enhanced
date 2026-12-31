/* The default high-score files: see defaults.h. */
#include "defaults.h"

#include <SDL3/SDL.h>

#include "course.h"

/* What a drive of so many stages brings, from very good to leisurely. */
static const FirstScore FIRST[COURSES][FIRST_SCORES] = {
    [COURSE_MOUNTAIN] = {
        { "StrikerAUT", 24310, "p911t", "cars/P911t" },
        { "Reini", 22875, "vette", "cars/Vette" },
        { "Turbo Toni", 20140, "counta", "cars/Countach" },
        { "Franky_Lauda", 18159, "lotus", "cars/Lotus" },
        { "Amiga Andi", 16420, "lotus", "cars/Lotus" },
        { "Pixel Peter", 14980, "rossa", "cars/Rossa" },
        { "Joystick Joe", 11250, "vette", "cars/Vette" },
        { "Sunday Driver", 7630, "lotus", "cars/Lotus" },
    },
    [COURSE_MASTER] = {
        { "Disk Swapper", 29150, "rossa", "cars/Rossa" },
        { "StrikerAUT", 27480, "counta", "cars/Countach" },
        { "Guru Meditation", 24620, "rossa", "cars/Rossa" },
        { "Blitter Bert", 21930, "p911t", "cars/P911t" },
        { "Turbo Button", 19340, "vette", "cars/Vette" },
        { "Bobby V12", 16710, "counta", "cars/Countach" },
        { "Scanline Susi", 12880, "lotus", "cars/Lotus" },
        { "Sunday Driver", 8460, "vette", "cars/Vette" },
    },
    [COURSE_CALIFORNIA] = {
        { "Joystick Killer", 33920, "vette", "cars/Vette" },
        { "Bobby Bobcat", 31260, "counta", "cars/Countach" },
        { "Copper Carl", 28540, "rossa", "cars/Rossa" },
        { "EGA Egon", 25170, "vette", "cars/Vette" },
        { "Reini", 22080, "p911t", "cars/P911t" },
        { "Himem Heidi", 18650, "counta", "cars/Countach" },
        { "Read Error Rudi", 14390, "lotus", "cars/Lotus" },
        { "LOAD\"*\",8,1", 9720, "rossa", "cars/Rossa" },
    },
    [COURSE_EUROPE] = {
        { "Kickstart Kurt", 29640, "rossa", "cars/Rossa" },
        { "Franky_Lauda", 27110, "p911t", "cars/P911t" },
        { "Floppy Flo", 25030, "counta", "cars/Countach" },
        { "Cheat Charly", 22470, "lotus", "cars/Lotus" },
        { "Adlib Alfi", 19280, "rossa", "cars/Rossa" },
        { "Turbo Toni", 16050, "p911t", "cars/P911t" },
        { "Sprite Sepp", 12310, "lotus", "cars/Lotus" },
        { "Insert Disk 2", 8190, "vette", "cars/Vette" },
    },
    [COURSE_GERMANY] = {
        { "Autobahn Andi", 34280, "p911t", "cars/P911t" },
        { "Turbo Bobby", 31740, "counta", "cars/Countach" },
        { "Dongle Dieter", 28190, "p911t", "cars/P911t" },
        { "Pixel Peter", 25460, "rossa", "cars/Rossa" },
        { "Autoexec Axel", 21870, "rossa", "cars/Rossa" },
        { "Wackel Dackel", 18220, "lotus", "cars/Lotus" },
        { "Quickshot Quax", 13960, "vette", "cars/Vette" },
        { "Press Fire", 9340, "lotus", "cars/Lotus" },
    },
};

const FirstScore *first_scores(int course) { return FIRST[course]; }

void keep_default(const char *path)
{
    char *copy = NULL;
    if (SDL_asprintf(&copy, "%s.default", path) < 0) return;
    if (!SDL_GetPathInfo(copy, NULL) && SDL_GetPathInfo(path, NULL)) SDL_CopyFile(path, copy);
    SDL_free(copy);
}

int restore_default(const char *path)
{
    char *copy = NULL;
    if (SDL_asprintf(&copy, "%s.default", path) < 0) return -1;
    int r = !SDL_GetPathInfo(copy, NULL) ? 0 : SDL_CopyFile(copy, path) ? 1 : -1;
    SDL_free(copy);
    return r;
}
