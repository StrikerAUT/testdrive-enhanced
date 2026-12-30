/* The petrol station with the Jaguar XJ220. The disk has a whole picture for each of its cars; the station itself is
 * what most of those pictures have in common, and the XJ220 (assets/xj220/amiga/XJ220GasCar) stands in front of it. */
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

u8 *xj220_gas_picture(u32 *size)
{
    static const char *const CARS[5] = { "cars/RossaGas", "cars/P911tGas", "cars/LotusGas", "cars/CountachGas", "cars/VetteGas" };
    const AmigaPicture *pic[5], *car = amiga_picture("cars/XJ220GasCar");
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
    u8 *f = write_ilbm(ix, pic[0]->palette, pal2, split, size);
    free(ix);
    return f;
}
