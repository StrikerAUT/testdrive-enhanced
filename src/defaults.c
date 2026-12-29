/* The default high-score files: see defaults.h. */
#include "defaults.h"

#include <SDL3/SDL.h>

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
