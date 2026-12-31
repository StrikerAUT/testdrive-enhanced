/* Amiga floppy disk images: see adf.h. */
#include "adf.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BSIZE   512
#define ROOT    880
#define ST_DIR  2
#define ST_FILE (-3)

static s32 blong(const Adf *a, u32 block, int i)
{
    if (block >= a->blocks) return 0;
    const u8 *p = a->data + (size_t)block * BSIZE + 4 * i;
    return (s32)((u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]);
}

static void bname(const Adf *a, u32 block, char out[32])
{
    const u8 *b = a->data + (size_t)block * BSIZE;
    size_t len = b[432] < 30 ? b[432] : 30;
    memcpy(out, b + 433, len);
    out[len] = '\0';
}

static bool same(const char *a, const char *b, size_t n)       /* a is n characters of a path, b a whole name */
{
    if (strlen(b) != n) return false;
    for (size_t i = 0; i < n; i++)
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return false;
    return true;
}

bool adf_open(Adf *a, const void *data, size_t size)
{
    memset(a, 0, sizeof *a);
    if (!data || size < (ROOT + 1) * BSIZE || memcmp(data, "DOS", 3) != 0) return false;
    a->data = data;
    a->blocks = (u32)(size / BSIZE);
    a->ffs = (a->data[3] & 1) != 0;
    return true;
}

/* The entry `name` (n characters) of the directory at `dir`, or 0. */
static u32 entry(const Adf *a, u32 dir, const char *name, size_t n)
{
    for (int i = 6; i < 78; i++) {
        int guard = 0;
        for (u32 h = (u32)blong(a, dir, i); h && h < a->blocks && guard++ < 1000; h = (u32)blong(a, h, 124)) {
            char found[32];
            bname(a, h, found);
            if (same(name, found, n)) return h;
        }
    }
    return 0;
}

u32 adf_find(const Adf *a, const char *path)
{
    if (!a->data) return 0;
    u32 b = ROOT;
    while (*path && b) {
        size_t n = strcspn(path, "/");
        if (n) b = entry(a, b, path, n);
        path += n;
        while (*path == '/') path++;
    }
    return b && blong(a, b, 127) == ST_FILE ? b : 0;
}

u8 *adf_read(const Adf *a, const char *path, u32 *size)
{
    u32 hdr = adf_find(a, path);
    if (!hdr) return NULL;
    u32 len = (u32)blong(a, hdr, 81), got = 0;
    if (len > a->blocks * BSIZE) return NULL;
    u8 *out = malloc(len ? len : 1);
    int guard = 0;
    for (u32 h = hdr; out && h && h < a->blocks && got < len && guard++ < 1000; h = (u32)blong(a, h, 126)) {
        s32 count = blong(a, h, 2);
        for (s32 i = 0; i < count && i < 72 && got < len; i++) {
            u32 b = (u32)blong(a, h, 77 - i);
            if (b >= a->blocks) break;
            const u8 *d = a->data + (size_t)b * BSIZE;
            u32 n = a->ffs ? BSIZE : (u32)blong(a, b, 3);
            if (n > (a->ffs ? BSIZE : BSIZE - 24)) n = 0;
            if (n > len - got) n = len - got;
            memcpy(out + got, d + (a->ffs ? 0 : 24), n);
            got += n;
        }
    }
    if (!out || got < len) { free(out); return NULL; }
    *size = len;
    return out;
}

static void walk(const Adf *a, u32 dir, const char *prefix, void (*fn)(const char *, void *), void *ctx, int depth)
{
    if (depth > 8) return;
    for (int i = 6; i < 78; i++) {
        int guard = 0;
        for (u32 h = (u32)blong(a, dir, i); h && h < a->blocks && guard++ < 1000; h = (u32)blong(a, h, 124)) {
            char n[32], path[512];
            bname(a, h, n);
            snprintf(path, sizeof path, "%.470s%s%s", prefix, *prefix ? "/" : "", n);
            if (blong(a, h, 127) == ST_DIR) walk(a, h, path, fn, ctx, depth + 1);
            else if (blong(a, h, 127) == ST_FILE) fn(path, ctx);
        }
    }
}

void adf_list(const Adf *a, void (*fn)(const char *path, void *ctx), void *ctx)
{
    if (a->data) walk(a, ROOT, "", fn, ctx, 0);
}
