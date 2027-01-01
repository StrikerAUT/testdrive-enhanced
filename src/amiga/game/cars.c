/* Cars.txt — port of td 0x10346 load_cars_txt and 0x10402 skip_line (port/amiga/spec/game_flow.md §4), plus two
 * small C-runtime helpers the game code needs on strings in amem[]. */
#include "game.h"

#include <stdio.h>
#include <string.h>

#include "../aport.h"
#include "../asymbols.h"
#include "../platform/platform.h"
#include "../../td2_cars.h"
#include "../../own_cars.h"

/* ENH: the original's table D:2E66 ends after ten names, where the showroom's first ViewPort begins */
static APTR names[AMIGA_MAX_CARS];

APTR amiga_car_name(s16 idx) { return idx >= 0 && idx < AMIGA_MAX_CARS ? names[idx] : 0; }

/* An added car at the end of the list; its name stays in memory. */
static void add_car(const char *name)
{
    static struct { char name[24]; APTR at; } kept[ADDED_CARS];
    s16 k = DS16(D_g_numCars);
    if (k >= AMIGA_MAX_CARS) return;
    for (int i = 0; i < ADDED_CARS; i++) {
        if (kept[i].at && strcmp(kept[i].name, name)) continue;
        u32 size = (u32)strlen(name) + 1;
        if (!kept[i].at && !(kept[i].at = alloc_public(size))) return;      /* free_mem(-1) at exit */
        snprintf(kept[i].name, sizeof kept[i].name, "%s", name);
        amem_put(kept[i].at, name, size);
        names[k] = kept[i].at;
        SETD16(D_g_numCars, k + 1);
        return;
    }
}

/* 0x10402: advance *pp past the next '\n' (stops on the NUL); returns the new *pp. */
APTR skip_line(APTR *pp)
{
    while (rd8(*pp) != 0 && rd8(*pp) != '\n') (*pp)++;
    if (rd8(*pp) != 0) (*pp)++;
    return *pp;
}

/* 0x10346. load = 0 only clears the count. The previous buffer is never freed (D:0352 is always 0), as in the
 * original: it is dropped here and freed by free_mem(-1) at exit. */
void load_cars_txt(s16 load)
{
    if (D16(D_g_carsKeepBuf) == 0) SETD32(D_g_carsTxtPtr, 0);
    SETD16(D_g_numCars, 0);
    if (D32(D_g_carsTxtPtr)) free_mem(D32(D_g_carsTxtPtr));   /* dead code, see above */
    if (!load) return;
    SETD32(D_g_carsTxtPtr, load_file("Cars.Txt"));
    if (!D32(D_g_carsTxtPtr)) {
        SETD32(D_g_carsTxtPtr, 0);
        SETD16(D_g_fatalInit, 1);
        return;
    }
    s16 n = 0;                                          /* the original's is uninitialised without a number */
    amem_scan_ints(D32(D_g_carsTxtPtr), &n, 1);
    APTR p = D32(D_g_carsTxtPtr);
    if (n > 0 && n < 0x1E) {                            /* the count line is skipped only for 1..29 */
        skip_line(&p);
        SETD32(D_g_carsTxtPtr, p);
    }
    for (s16 i = 0; i < n && i < AMIGA_MAX_CARS; i++) {     /* the original does not clamp n (the shipped file has 5) */
        s16 k = DS16(D_g_numCars);
        SETD16(D_g_numCars, k + 1);
        names[k] = p;
        APTR next = skip_line(&p);
        SETD32(D_g_carsTxtPtr, p);
        /* Bug 11 (README): the original always zeroes next[-1], which is the last character of a last line
         * without '\n' (skip_line stopped on the NUL). Fixed: only a '\n' is zeroed. */
        if (g_original_bugs || rd8(next - 1) == '\n') wr8(next - 1, 0);
    }
    /* ENH: at the end the added cars, unless the disk has them */
    s16 k = DS16(D_g_numCars);
    for (int a = 0; a < ADDED_CARS; a++) {
        const char *car = added_car_name(a);
        int c = car ? own_car_index(car) : -1;
        bool listed = !car;
        char name[32];
        for (s16 i = 0; c >= 0 && i < k && !listed; i++) {
            amem_cstr(names[i], name, sizeof name);
            listed = own_car_index(name) == c;
        }
        if (listed) continue;
        snprintf(name, sizeof name, "cars/%s", car);
        /* "cars/XJ220", as the disk's names and those of the score tables so far */
        for (char *s = name + 5; c >= 0 && *s; s++) if (*s >= 'a' && *s <= 'z') *s -= 32;
        add_car(name);
    }
}

/* Aztec sscanf with "%d" conversions separated by white space: skip white space, optional sign, decimal digits
 * (16-bit int). Stops at the first conversion that finds no digit. */
int amem_scan_ints(APTR s, s16 *vals, int n)
{
    if (!s) return 0;
    int done = 0;
    while (done < n) {
        u8 c = rd8(s);
        while (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v') c = rd8(++s);
        bool neg = false;
        if (c == '-' || c == '+') {
            neg = c == '-';
            c = rd8(++s);
        }
        if (c < '0' || c > '9') break;
        s16 v = 0;
        while (c >= '0' && c <= '9') {
            v = (s16)(v * 10 + (c - '0'));
            c = rd8(++s);
        }
        vals[done++] = neg ? (s16)-v : v;
    }
    return done;
}

void amem_cstr(APTR s, char *dst, size_t n)
{
    size_t i = 0;
    if (n == 0) return;
    if (s)
        for (; i + 1 < n; i++) {
            u8 c = rd8(s + (u32)i);
            if (!c) break;
            dst[i] = (char)c;
        }
    dst[i] = 0;
}
