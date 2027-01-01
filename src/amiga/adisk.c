/* The game disk: see adisk.h. */
#include "adisk.h"
#include "abridge.h"
#include "../adf.h"
#include "../td2_cars.h"
#include "../own_cars.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *image;             /* the disk image, or NULL in folder mode */
static Adf adf;
static char *folder;            /* folder mode: the folder with the extracted files */
static char *saves;             /* .adf mode: the folder beside the image where saved files go */
static char *source;

const char *adisk_source(void) { return source ? source : ""; }

/* ---------------------------------------------------------------- folder */

static char *find_in_dir(const char *dir, const char *name)
{
    char *direct = NULL;
    SDL_asprintf(&direct, "%s/%s", dir, name);
    if (SDL_GetPathInfo(direct, NULL)) return direct;
    SDL_free(direct);
    int count = 0;
    char **entries = SDL_GlobDirectory(dir, NULL, 0, &count);
    char *found = NULL;
    for (int i = 0; entries && i < count; i++)
        if (SDL_strcasecmp(entries[i], name) == 0) {
            SDL_asprintf(&found, "%s/%s", dir, entries[i]);
            break;
        }
    SDL_free(entries);
    return found;
}

/* Splits an AmigaDOS path into components ("df0:" and ":" mean the disk root). */
static int split(const char *name, char parts[][32], int max)
{
    const char *colon = SDL_strchr(name, ':');
    if (colon) name = colon + 1;
    int n = 0;
    while (*name && n < max) {
        while (*name == '/') name++;
        if (!*name) break;
        size_t len = strcspn(name, "/");
        size_t k = len < 31 ? len : 31;
        memcpy(parts[n], name, k);
        parts[n][k] = '\0';
        n++;
        name += len;
    }
    return n;
}

/* ---------------------------------------------------------------- open, read */

static bool load_adf(const char *path, char *err, size_t errlen)
{
    size_t len = 0;
    void *data = SDL_LoadFile(path, &len);
    if (!data) { snprintf(err, errlen, "Cannot read the disk image %s.", path); return false; }
    if (!adf_open(&adf, data, len)) {
        SDL_free(data);
        snprintf(err, errlen, "%s is not an AmigaDOS disk image.", path);
        return false;
    }
    image = data;
    return true;
}

/* "<image>.adf" -> the folder "<image> files" beside it, for what the game saves. */
static void set_saves_folder(const char *adf_path)
{
    char *stem = SDL_strdup(adf_path);
    char *dot = SDL_strrchr(stem, '.');
    const char sep = 92;                 /* the other path separator on Windows */
    if (dot && !SDL_strchr(dot, '/') && !SDL_strchr(dot, sep)) *dot = 0;
    SDL_free(saves);
    SDL_asprintf(&saves, "%s files", stem);
    SDL_free(stem);
}

bool adisk_open(const char *path, char *err, size_t errlen)
{
    adisk_close();
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path, &info)) {
        snprintf(err, errlen, "The game folder %s does not exist.", path);
        return false;
    }
    if (info.type == SDL_PATHTYPE_FILE) {
        if (!load_adf(path, err, errlen)) return false;
        source = SDL_strdup(path);
        set_saves_folder(path);
        return true;
    }
    char *td = find_in_dir(path, "td");
    if (td) {
        SDL_free(td);
        folder = SDL_strdup(path);
        source = SDL_strdup(path);
        return true;
    }
    int count = 0;
    char **entries = SDL_GlobDirectory(path, "*.adf", SDL_GLOB_CASEINSENSITIVE, &count);
    bool ok = false;
    for (int i = 0; entries && i < count && !ok; i++) {
        char *file = NULL;
        SDL_asprintf(&file, "%s/%s", path, entries[i]);
        char why[256];
        if (load_adf(file, why, sizeof why)) {
            source = file;
            set_saves_folder(file);
            ok = true;
        } else {
            SDL_free(file);
        }
    }
    SDL_free(entries);
    if (!ok)
        snprintf(err, errlen, "%s has neither the Amiga disk image (.adf) nor the files from the disk (td, Cars, "
                 "Pics, ...).", path);
    return ok;
}

void adisk_close(void)
{
    SDL_free(image);
    SDL_free(folder);
    SDL_free(saves);
    SDL_free(source);
    image = NULL;
    memset(&adf, 0, sizeof adf);
    folder = NULL;
    saves = NULL;
    source = NULL;
}

/* A host file in a malloc'd buffer, or NULL. */
static u8 *load_host_file(const char *path, u32 *size)
{
    size_t len = 0;
    u8 *data = SDL_LoadFile(path, &len);
    if (!data) return NULL;
    u8 *out = malloc(len ? len : 1);
    memcpy(out, data, len);
    SDL_free(data);
    *size = (u32)len;
    return out;
}

/* The host path a saved file would have, or NULL when there is nowhere to save. */
static char *save_path(const char *name)
{
    const char *base = SDL_strrchr(name, '/');
    base = base ? base + 1 : name;
    char *path = NULL;
    if (folder) {
        SDL_asprintf(&path, "%s/%s.saved", folder, base);
    } else if (saves) {
        SDL_asprintf(&path, "%s/%s", saves, base);
    }
    return path;
}

bool adisk_write(const char *name, const void *data, u32 size)
{
    if (saves) SDL_CreateDirectory(saves);
    char *path = save_path(name);
    if (!path) return false;
    bool ok = SDL_SaveFile(path, data, size);
    SDL_free(path);
    return ok;
}

bool adisk_saved(const char *name)
{
    char *path = save_path(name);
    bool there = path && SDL_GetPathInfo(path, NULL);
    SDL_free(path);
    return there;
}

/* The disk's own file, whatever was saved. */
static u8 *read_original(const char *name, u32 *size)
{
    char parts[8][32];
    int n = split(name, parts, 8);
    if (n == 0) return NULL;
    if (image) {
        char path[8 * 32] = "";
        for (int i = 0; i < n; i++) {
            if (i) SDL_strlcat(path, "/", sizeof path);
            SDL_strlcat(path, parts[i], sizeof path);
        }
        return adf_read(&adf, path, size);
    }
    if (!folder) return NULL;
    char *path = SDL_strdup(folder);
    for (int i = 0; i < n && path; i++) {
        char *next = find_in_dir(path, parts[i]);
        SDL_free(path);
        path = next;
    }
    u8 *out = path ? load_host_file(path, size) : NULL;
    SDL_free(path);
    return out;
}

u8 *adisk_read(const char *name, u32 *size)
{
    char *path = save_path(name);                              /* a file saved earlier wins over the disk's */
    u8 *saved = path ? load_host_file(path, size) : NULL;
    SDL_free(path);
    if (saved) return saved;
    u8 *data = read_original(name, size);
    if (data) return data;
    if (!strncmp(name, "df0:", 4)) name += 4;
    size_t len = strlen(name);
    if (len > 3 && !SDL_strcasecmp(name + len - 3, "gas")) {    /* ENH: an added car at the petrol station */
        char car[40];
        SDL_snprintf(car, sizeof car, "%.*s", (int)(len - 3), name);
        if (own_car_index(car) >= 0 || td2_car_index(car) >= 0) return xj220_gas_picture(car, size);
    }
    if ((data = td2_car_amiga_file(name, size)) != NULL) return data;   /* ENH: a car of Test Drive II */
    path = own_car_path(name);                                 /* ENH: a car shipped with the program */
    data = path ? load_host_file(path, size) : NULL;
    SDL_free(path);
    size_t n = *size;
    data = td2_driver(name, data, &n);
    *size = (u32)n;
    return data;
}

int adisk_reset(const char *name)
{
    char *path = save_path(name);
    if (!path) return -1;
    int r = !SDL_GetPathInfo(path, NULL) ? 0 : SDL_RemovePath(path) ? 1 : -1;
    SDL_free(path);
    return r;
}

void adisk_list(void (*fn)(const char *, void *), void *ctx)
{
    if (image) {
        adf_list(&adf, fn, ctx);
        return;
    }
    if (!folder) return;
    int count = 0;
    char **entries = SDL_GlobDirectory(folder, NULL, 0, &count);
    for (int i = 0; entries && i < count; i++) {
        char *full = NULL;
        SDL_asprintf(&full, "%s/%s", folder, entries[i]);
        SDL_PathInfo info;
        bool file = SDL_GetPathInfo(full, &info) && info.type == SDL_PATHTYPE_FILE;
        SDL_free(full);
        if (!file) continue;
        char p[512];
        SDL_strlcpy(p, entries[i], sizeof p);
        for (char *c = p; *c; c++) if (*c == '\\') *c = '/';
        fn(p, ctx);
    }
    SDL_free(entries);
}
