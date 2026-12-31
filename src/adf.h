#pragma once
/* An Amiga floppy disk image (.adf, AmigaDOS OFS or FFS) in memory, read only. Shared by the game and its launcher, so
 * it needs nothing but the C library. Paths are relative to the disk, with '/', and case does not matter. */
#include "types.h"

#include <stddef.h>

typedef struct {
    const u8 *data;             /* the caller's */
    u32 blocks;
    bool ffs;
} Adf;

#ifdef __cplusplus
extern "C" {
#endif

/* False if `data` is not an AmigaDOS disk. */
bool adf_open(Adf *a, const void *data, size_t size);

/* The header block of the file `path`, 0 if it is not there. */
u32 adf_find(const Adf *a, const char *path);

/* The contents of the file `path` (free() them) and their size; NULL if it is not there or damaged. */
u8 *adf_read(const Adf *a, const char *path, u32 *size);

/* Calls fn for every file. */
void adf_list(const Adf *a, void (*fn)(const char *path, void *ctx), void *ctx);

#ifdef __cplusplus
}
#endif
