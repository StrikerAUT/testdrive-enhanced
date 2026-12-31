#pragma once
/* ENH: a file of the game, read-only: one on the disk (host_game_path), or one that is made in memory from the files of
 * Test Drive II (td2_cars.h). */
#include "types.h"

#include <stddef.h>

typedef struct GameFile GameFile;

GameFile *game_open(const char *name);                       /* NULL: there is none */
size_t    game_read(void *dst, size_t n, GameFile *f);
u8       *game_read_all(const char *name, size_t *size);     /* free() it; NULL: there is none */
void      game_close(GameFile *f);                           /* NULL is fine */
