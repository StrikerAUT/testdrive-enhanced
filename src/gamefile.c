/* The game's files: see gamefile.h. */
#include "gamefile.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"
#include "td2_cars.h"

struct GameFile { u8 *data; size_t size, pos; };

static u8 *read_disk(const char *name, size_t *size)
{
    char *path = host_game_path(name, false);
    FILE *f = path ? fopen(path, "rb") : NULL;
    host_free(path);
    if (!f) return NULL;
    u8 *data = NULL;
    size_t n = 0, cap = 0;
    for (;;) {
        if (n == cap) {
            u8 *more = realloc(data, cap = cap ? cap * 2 : 0x8000);
            if (!more) { free(data); fclose(f); return NULL; }
            data = more;
        }
        size_t got = fread(data + n, 1, cap - n, f);
        if (!got) break;
        n += got;
    }
    fclose(f);
    *size = n;
    return data;
}

u8 *game_read_all(const char *name, size_t *size)
{
    *size = 0;
    u8 *data = td2_car_pc_file(name, size);
    return data ? data : td2_driver(name, read_disk(name, size), size);
}

GameFile *game_open(const char *name)
{
    GameFile *f = calloc(1, sizeof *f);
    if (f && !(f->data = game_read_all(name, &f->size))) { free(f); f = NULL; }
    return f;
}

size_t game_read(void *dst, size_t n, GameFile *f)
{
    if (n > f->size - f->pos) n = f->size - f->pos;
    memcpy(dst, f->data + f->pos, n);
    f->pos += n;
    return n;
}

void game_close(GameFile *f)
{
    if (f) free(f->data);
    free(f);
}
