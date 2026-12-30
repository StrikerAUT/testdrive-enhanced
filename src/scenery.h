/* ENH: what stands beside the road on the courses of Test Drive II, and their horizons: the pictures of its Amiga version
 * (the files of its folder "scen", in "Game TD2/Amiga"). Without them there is nothing here to draw. */
#pragma once
#include "types.h"
#include "amiga/abridge.h"

typedef struct {
    const AmigaImage *img;                 /* its hot spot stands on the ground */
    int dir;                               /* -1 left, 1 right of the road */
    double out;                            /* from the road's edge, in half-widths of the road (of one lane each way) */
    double size;                           /* a pixel of the picture in these half-widths */
    double solid;                          /* half the width that a car runs into, 0 = it drives over it */
    double solid_at;                       /* and its middle, from the hot spot to the right */
} Scenery;

/* A stage of Test Drive II is loaded: its unpacked file, the length in units and the road position of unit 0. */
void scenery_stage_begin(int course, int stage, const u8 *img, int units, u16 start);
void scenery_stage_none(void);
bool scenery_loaded(void);
const Scenery *scenery_at(u16 pos);        /* NULL: nothing */
/* The horizon: a ring of pictures that stands on it, and how much of it there is at a unit (0..1). NULL: none. */
const AmigaImage *scenery_horizon(void);
float scenery_horizon_at(u16 pos);
/* A file of Test Drive II's Amiga version, unpacked (free it), or NULL: `dir` is its folder there (scen, pics, cars). */
u8 *scenery_file(const char *dir, const char *name, size_t *n);
/* The picture `name` of a shape archive, only w, h, hx, hy, x, y and px (free it); colours 0 and `sky` are clear. */
bool scenery_picture(const u8 *archive, size_t n, const char *name, const u32 *pal, int sky, AmigaImage *im);
/* A car `x` to the right of the road's middle, in half-widths, runs into something. */
bool scenery_hit(u16 pos, double x, double road_right);
