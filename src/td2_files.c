/* The Amiga files of Test Drive II: see td2_files.h. */
#include "td2_files.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

#include "adf.h"
#include "course.h"

#define MAX_DISKS 32
#define MAX_DEPTH 3                        /* <archive>/TestDrive2&DataDisks/data/scen */

const char *td2_whdload;
const char *td2_disks;

static u8 *load(const char *path, size_t *size)
{
    size_t n = 0;
    void *raw = SDL_LoadFile(path, &n);
    u8 *out = raw ? malloc(n + 1) : NULL;
    if (out) { memcpy(out, raw, n); *size = n; }
    SDL_free(raw);
    return out;
}

/* `name` in the folder `root` or in its folder `dir`. */
static u8 *load_in(const char *root, const char *dir, const char *name, size_t *size)
{
    u8 *f = NULL;
    for (int k = 0; k < 2 && !f; k++) {
        char *path = NULL;
        if (SDL_asprintf(&path, "%s/%s%s%s", root, k ? "" : dir, k ? "" : "/", name) < 0) return NULL;
        f = load(path, size);
        SDL_free(path);
    }
    return f;
}

/* ---- the folder */

static bool there(const char *dir, const char *name)
{
    char *path = NULL;
    if (SDL_asprintf(&path, "%s/%s", dir, name) < 0) return false;
    bool ok = SDL_GetPathInfo(path, NULL);
    SDL_free(path);
    return ok;
}

typedef struct { char *found; int depth; } Search;

static char *files_root(const char *dir, int depth);

static SDL_EnumerationResult SDLCALL look_in(void *ctx, const char *dirname, const char *fname)
{
    Search *s = ctx;
    char *path = NULL;
    SDL_PathInfo info;
    if (SDL_asprintf(&path, "%s%s", dirname, fname) < 0) return SDL_ENUM_FAILURE;
    if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY) s->found = files_root(path, s->depth + 1);
    SDL_free(path);
    return s->found ? SDL_ENUM_SUCCESS : SDL_ENUM_CONTINUE;
}

/* The folder in `dir`, or in one inside it, that has "scen" or the files of "scen" in it. */
static char *files_root(const char *dir, int depth)
{
    static const char *const MARK[] = { "scen", "sc1_gasstation", "rock_gasstation", "euro_gasstation", "ger_gasstation" };
    for (int k = 0; k < (int)SDL_arraysize(MARK); k++)
        if (there(dir, MARK[k])) return SDL_strdup(dir);
    Search s = { NULL, depth };
    if (depth < MAX_DEPTH) SDL_EnumerateDirectory(dir, look_in, &s);
    return s.found;
}

static u8 *from_whdload(const char *dir, const char *name, size_t *size)
{
    static char *root;
    static bool looked;
    if (!looked && td2_whdload && *td2_whdload) root = files_root(td2_whdload, 0);
    looked = true;
    return root ? load_in(root, dir, name, size) : NULL;
}

/* ---- the disks */

static Adf disk[MAX_DISKS];
static int disks;

static void load_disks(const char *folder)
{
    int count = 0;
    char **entry = SDL_GlobDirectory(folder, "*.adf", SDL_GLOB_CASEINSENSITIVE, &count);
    for (int i = 0; entry && i < count && disks < MAX_DISKS; i++) {
        char *path = NULL;
        size_t n = 0;
        if (SDL_asprintf(&path, "%s/%s", folder, entry[i]) < 0) break;
        void *data = SDL_LoadFile(path, &n);
        SDL_free(path);
        if (data && adf_open(&disk[disks], data, n)) disks++;      /* kept: Adf reads from it */
        else SDL_free(data);
    }
    SDL_free(entry);
}

static void open_disks(void)
{
    if (!td2_disks || !*td2_disks) {
        const char *base = SDL_GetBasePath();
        char *path = NULL;
        if (SDL_asprintf(&path, "%sGame TD2 ADF", base ? base : "") >= 0) load_disks(path);
        SDL_free(path);
        if (!disks) load_disks("Game TD2 ADF");
        return;
    }
    char *path = SDL_strdup(td2_disks);
    SDL_PathInfo info;
    if (path && SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE) {      /* one of them: the folder it is in */
        char *cut = path;
        for (char *c = path; *c; c++) if (*c == '/' || *c == '\\') cut = c;
        if (cut == path) SDL_strlcpy(path, ".", 2);
        else *cut = 0;
    }
    if (path) load_disks(path);
    SDL_free(path);
}

static u8 *from_disks(const char *dir, const char *name, size_t *size)
{
    static bool opened;
    if (!opened) open_disks();
    opened = true;
    char path[128];
    SDL_snprintf(path, sizeof path, "%s/%s", dir, name);
    for (int k = 0; k < disks; k++) {
        u32 n = 0;
        u8 *f = adf_read(&disk[k], path, &n);
        if (f) { *size = n; return f; }
    }
    return NULL;
}

/* ---- beside the PC's files */

static u8 *from_td2_dir(const char *dir, const char *name, size_t *size)
{
    const char *base = SDL_GetBasePath();
    u8 *f = NULL;
    for (int k = 0; k < (course_td2_dir ? 1 : 2) && !f; k++) {
        char *root = NULL;
        if (SDL_asprintf(&root, "%s%s/Amiga", course_td2_dir ? course_td2_dir : !k && base ? base : "",
                         course_td2_dir ? "" : "Game TD2") < 0) return NULL;
        f = load_in(root, dir, name, size);
        SDL_free(root);
    }
    return f;
}

u8 *td2_amiga_file(int place, const char *dir, const char *name, size_t *size)
{
    *size = 0;
    return place == 0 ? from_whdload(dir, name, size) : place == 1 ? from_disks(dir, name, size)
         : from_td2_dir(dir, name, size);
}
