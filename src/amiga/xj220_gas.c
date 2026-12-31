/* The petrol station with the Jaguar XJ220. The disk has a whole picture for each of its cars; the station itself is
 * what most of those pictures have in common, and the XJ220 (assets/xj220/amiga/XJ220GasCar) stands in front of it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "abridge.h"

#define W 320
#define H 200

static void put32(u8 *p, u32 v) { p[0] = (u8)(v >> 24); p[1] = (u8)(v >> 16); p[2] = (u8)(v >> 8); p[3] = (u8)v; }

static int distance(u16 a, u16 b)
{
    int r = (a >> 8) - (b >> 8), g = (a >> 4 & 15) - (b >> 4 & 15), l = (a & 15) - (b & 15);
    return 3 * r * r + 5 * g * g + 2 * l * l;
}

static int nearest(u16 c, const u16 *pal, const bool *use)
{
    int best = 0, d = 1 << 30;
    for (int i = 0; i < 32; i++)
        if (use[i] && distance(c, pal[i]) < d) { d = distance(c, pal[i]); best = i; }
    return best;
}

/* The picture as an ILBM: ByteRun1 with literal runs only */
static u8 *write_ilbm(const u8 *ix, const u16 *pal, const u16 *pal2, int split, u32 *size)
{
    u32 body = H * 5 * 41, total = 12 + 28 + 8 + 96 + 8 + 100 + 8 + body;
    u8 *f = calloc(total, 1), *p = f;
    if (!f) return NULL;
    memcpy(p, "FORM", 4); put32(p + 4, total - 8); memcpy(p + 8, "ILBM", 4); p += 12;
    memcpy(p, "BMHD", 4); put32(p + 4, 20);
    p[8] = W >> 8; p[9] = W & 255; p[11] = H; p[16] = 5; p[18] = 1; p += 28;
    for (int k = 0; k < 2; k++) {
        const u16 *c = k ? pal2 : pal;
        memcpy(p, k ? "CMP2" : "CMAP", 4); put32(p + 4, k ? 100 : 96); p += 8;
        if (k) { p[1] = (u8)split; p += 4; }
        for (int i = 0; i < 32; i++, p += 3) {
            p[0] = (u8)(c[i] >> 8 << 4); p[1] = (u8)((c[i] >> 4 & 15) << 4); p[2] = (u8)((c[i] & 15) << 4);
        }
    }
    memcpy(p, "BODY", 4); put32(p + 4, body); p += 8;
    for (int y = 0; y < H; y++)
        for (int b = 0; b < 5; b++) {
            *p++ = 39;
            for (int x = 0; x < W; x++)
                if (ix[y * W + x] >> b & 1) p[x >> 3] |= (u8)(0x80 >> (x & 7));
            p += 40;
        }
    *size = total;
    return f;
}

/* Where the disk's cars stand, only the edges of the station are certain. Some of their pixels are alike by chance, so
 * of what most pictures agree on, only this is the station: on the wall what hangs together with the open part of the
 * picture, on the kerb and the ground the colours these have beside the cars. */
#define KERB_Y  139                                    /* its first row; bands from side to side */
#define GROUND_Y 149                                   /* asphalt, speckled in two greys */
#define GROUND_END 183                                 /* the texts */
#define OPEN_X  34                                     /* no car reaches further to the left */
#define SIDING_X 118                                   /* grey boards from here to the post */
#define POST_X  155                                    /* the post and the door up to the second pump */
#define PUMP_X  199                                    /* the second pump, like the first */
#define PUMP_W  39
#define PUMP_HOSE 9                                    /* so much of the first is behind its hose */
#define ICE_X   266                                    /* the letters on the wall */
#define ROOF_Y  109                                    /* the highest of the cars' roofs */
#define PUMPS   123                                    /* from the one to the other */
#define SIGN_X  89                                     /* on the first pump, with chequers: each picture has its own red */
#define SIGN_Y  108
#define SIGN_W  16
#define SIGN_H  22
#define SAME_RED 40
#define I_X     267                                    /* the first letter of ICE, whole only behind the Porsche */
#define I_W     8
#define I_Y     108
#define I_END   125

static bool beside(const u16 *col, int y0, int y1, u16 c)
{
    int n = 0;
    for (int y = y0; y < y1; y++)
        for (int x = 0; x < OPEN_X; x++) n += col[y * W + x] == c;
    return n * 20 >= (y1 - y0) * OPEN_X;
}

static void station_only(u16 *col, bool *sure, int split)
{
    static bool seen[W * H];
    static int todo[W * H];
    int n = 0;
    memset(seen, 0, sizeof seen);
    for (int x = 0; x < W; x++) if (sure[split * W + x]) { seen[split * W + x] = true; todo[n++] = split * W + x; }
    while (n) {
        int k = todo[--n], x = k % W, y = k / W;
        const int next[4] = { x ? k - 1 : -1, x < W - 1 ? k + 1 : -1, y > split ? k - W : -1, y < KERB_Y - 1 ? k + W : -1 };
        for (int i = 0; i < 4; i++)
            if (next[i] >= 0 && sure[next[i]] && !seen[next[i]]) { seen[next[i]] = true; todo[n++] = next[i]; }
    }
    for (int y = split; y < GROUND_END; y++)
        for (int x = 0; x < W; x++) {
            int k = y * W + x;
            bool grey = (col[k] >> 8) - (col[k] & 15) < 3;
            if (y < KERB_Y) sure[k] = seen[k] && (grey || x < SIDING_X || x >= POST_X || y < ROOF_Y);        /* no mirrors */
            else if (x >= OPEN_X) sure[k] = sure[k] && (y < GROUND_Y ? beside(col, y, y + 1, col[k]) : beside(col, GROUND_Y, GROUND_END, col[k]));
        }
    for (int y = split; y < KERB_Y; y++)               /* what goes on downwards behind a low roof */
        for (int x = POST_X; x < ICE_X; x++) {         /* and the plain wall on the right */
            int k = y * W + x, from = x < PUMP_X + PUMP_HOSE ? k - W : x < PUMP_X + PUMP_W ? k - PUMPS : y * W + W - 2;
            if ((sure[k] && (y < ROOF_Y || x >= PUMP_X + PUMP_W)) || !sure[from]) continue;
            col[k] = col[from];
            sure[k] = true;
        }
    for (int y = GROUND_Y; y < GROUND_END; y++)        /* speckles like those beside it */
        for (int x = OPEN_X; x < W; x++) {
            if (sure[y * W + x]) continue;
            u32 r = (u32)x * 374761393u + (u32)y * 668265263u;
            r = (r ^ r >> 13) * 1274126177u;
            col[y * W + x] = col[y * W + (r >> 16) % OPEN_X];
            sure[y * W + x] = true;
        }
}

/* Most cars of Test Drive II are higher than the disk's: their roofs reach over the split, where the other palette
 * is. The colours that neither the station nor its sign has there become those the roof would miss most; each other
 * pixel has the nearest one. */
static void roof(u8 *ix, const AmigaPicture *car, u16 *pal, int split)
{
    static const char *const SIGNS[4] = { "don ", "john", "kevn", "tony" };
    bool use[32] = { false };
    int count[32] = { 0 };
    for (int k = 0; k < split * W; k++) {
        use[ix[k] & 31] = true;
        count[car->index[k] & 31]++;
    }
    for (int i = 0; i < 4; i++) {
        const AmigaImage *sign = amiga_image("pics/gas.shp", SIGNS[i], NULL);
        if (!sign) return;
        for (int k = 0; k < sign->w * sign->h; k++) use[sign->idx[k] & 31] = true;
    }
    for (int f = 1; f < 32; f++) {
        int worst = 0, most = 0;
        if (use[f]) continue;
        for (int c = 1; c < 32; c++) {
            int miss = count[c] ? count[c] * distance(car->palette[c], pal[nearest(car->palette[c], pal, use)]) : 0;
            if (miss > most) { most = miss; worst = c; }
        }
        if (!worst) break;
        pal[f] = car->palette[worst];
        use[f] = true;
    }
    for (int k = 0; k < split * W; k++)
        if (car->index[k]) ix[k] = (u8)nearest(car->palette[car->index[k] & 31], pal, use);
}

u8 *xj220_gas_picture(const char *name, u32 *size)
{
    char own[48];
    snprintf(own, sizeof own, "%sGasCar", name);
    static const char *const CARS[5] = { "cars/RossaGas", "cars/P911tGas", "cars/LotusGas", "cars/CountachGas", "cars/VetteGas" };
    const AmigaPicture *pic[5], *car = amiga_picture(own);
    int n = 0;
    for (int i = 0; i < 5; i++) {
        const AmigaPicture *p = amiga_picture(CARS[i]);
        if (p && p->w == W && p->h == H && p->split > 0 && (!n || p->split == pic[0]->split)) pic[n++] = p;
    }
    if (!n || !car || car->w != W || car->h != H) return NULL;
    int split = pic[0]->split;
    u8 *ix = malloc(W * H);
    if (!ix) return NULL;
    memcpy(ix, pic[0]->index, W * H);

    /* the colour most pictures have; where the cars differ, the ground's or wall's at the nearest agreed place */
    static u16 col[W * H];
    static bool sure[W * H];
    for (int k = split * W; k < W * H; k++) {
        int best = 0, votes = 0;
        for (int i = 0; i < n; i++) {
            int v = 0;
            for (int j = 0; j < n; j++) v += pic[j]->palette2[pic[j]->index[k]] == pic[i]->palette2[pic[i]->index[k]];
            if (v > votes) { votes = v; best = i; }
        }
        col[k] = pic[best]->palette2[pic[best]->index[k]];
        /* two are enough for a light place, like the letters of ICE: only tyres and shadows are alike by chance */
        sure[k] = votes >= 3 || n < 3 || (votes == 2 && (col[k] >> 8) + (col[k] >> 4 & 15) + (col[k] & 15) >= 15);
    }
    for (int k = (split - 1) * W; k < split * W; k++) {   /* the row above has the other palette and no car */
        col[k] = pic[0]->palette[pic[0]->index[k]];
        sure[k] = true;
    }
    for (int k = split * W; k < (SIGN_Y + SIGN_H) * W; k++) {
        int x = k % W, y = k / W;
        const AmigaPicture *porsche = amiga_picture(CARS[1]);
        if (x >= SIGN_X && x < SIGN_X + SIGN_W && y >= SIGN_Y && y < SIGN_Y + SIGN_H) {
            int votes = 0;
            for (int j = 0; j < n; j++) votes += distance(pic[j]->palette2[pic[j]->index[k]], col[k]) <= SAME_RED;
            sure[k] |= votes >= 3;
        } else if (x >= I_X && x < I_X + I_W && y >= I_Y && y < I_END && porsche && porsche->w == W && porsche->h == H) {
            col[k] = porsche->palette2[porsche->index[k]];
            sure[k] = true;
        }
    }
    if (split < KERB_Y) station_only(col, sure, split);
    for (int y = split; y < H; y++)
        for (int x = 0; x < W; x++) {
            int k = y * W + x;
            if (sure[k] || car->index[k]) continue;
            for (int d = 1; d < W; d++) {
                int l = x - d >= 0 && sure[k - d] ? k - d : -1, r = x + d < W && sure[k + d] ? k + d : -1;
                if (l < 0 && r < 0) continue;
                col[k] = col[l >= 0 ? l : r];
                break;
            }
        }

    /* the palette below the split: the first picture's colours as far as the station has them, the rest for the car */
    u16 pal2[32];
    bool use[32] = { false }, carcol[32] = { false }, all[32];
    memcpy(pal2, pic[0]->palette2, sizeof pal2);
    memset(all, 1, sizeof all);
    int count[32] = { 0 };
    for (int k = split * W; k < W * H; k++)
        if (car->index[k]) carcol[car->index[k]] = true;
        else {
            int c = nearest(col[k], pal2, all);
            ix[k] = (u8)c;
            count[c]++;
        }
    int need = 0;
    for (int i = 0; i < 32; i++) need += carcol[i];
    use[0] = use[1] = true;                               /* the ground of the texts and their colour */
    for (int kept = 2; kept < 32 - need; kept++) {        /* the colours the station uses most */
        int b = -1;
        for (int i = 0; i < 32; i++)
            if (!use[i] && count[i] > 0 && (b < 0 || count[i] > count[b])) b = i;
        if (b < 0) break;
        use[b] = true;
    }
    u8 to[32] = { 0 };
    bool taken[32];
    memcpy(taken, use, sizeof taken);
    for (int c = 0; c < 32; c++) {
        if (!carcol[c]) continue;
        int f = 0;
        while (f < 32 && taken[f]) f++;
        if (f == 32) { to[c] = (u8)nearest(car->palette[c], pal2, use); continue; }
        taken[f] = true;
        pal2[f] = car->palette[c];
        to[c] = (u8)f;
    }
    for (int k = split * W; k < W * H; k++)
        ix[k] = car->index[k] ? to[car->index[k]] : use[ix[k]] ? ix[k] : (u8)nearest(pic[0]->palette2[ix[k]], pal2, taken);
    u16 pal[32];
    memcpy(pal, pic[0]->palette, sizeof pal);
    roof(ix, car, pal, split);
    u8 *f = write_ilbm(ix, pal, pal2, split, size);
    free(ix);
    return f;
}
