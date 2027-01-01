/* ENH: what stands beside the road on the courses of Test Drive II, and their horizons: the pictures of its Amiga version
 * (the files of its folder "scen": td2_files.h). Without them there is nothing here to draw. */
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

/* A stage of Test Drive II is loaded: its unpacked file, the length in units, the finish and the road position of
 * unit 0. */
void scenery_stage_begin(int course, int stage, const u8 *img, int units, int finish, u16 start);
void scenery_stage_none(void);
bool scenery_loaded(void);
const Scenery *scenery_at(u16 pos);        /* NULL: nothing */
/* The traffic there: the cars of all its sceneries, some also in other colours; the largest picture of the front or the
 * back of each. `type` (0..4) is this game's car that it drives as, `model` the same for all colours of a car. */
#define SCENERY_CARS 32
/* The cars of Test Drive II: in the PC version those of its PC version, in the 16 colours of the EGA, with the Amiga's
 * vehicles those of its Amiga version, never one with the other. */
int  scenery_cars(void);                   /* how many there are; 0: no pictures */
const AmigaImage *scenery_car(int n, bool back);
int  scenery_car_type(int n);
int  scenery_car_model(int n);
void scenery_mountain_cars(void);          /* a stage of the mountain road: only its lorry with logs, van and Mercedes */
/* The policeman at Test Drive II's road blocks, the American one from the player's own copy; picture 0..3: his arm up, before
 * his face, his chest, down. NULL: none. */
#define OFFICER_PICS 4
const AmigaImage *scenery_officer(int i);
extern const u32 ega_rgb[16];              /* the colours of the EGA, 0xRRGGBB */
#define SCENERY_LOG_TRUCK 0                /* the model of the lorry with logs */
#define SCENERY_CATTLE_TRUCK 1             /* that of the cattle lorry, for the European Challenge only */
#define SCENERY_VAN 2
#define SCENERY_MERCEDES 4
#define SCENERY_SAAB 6                     /* that of the Saab, very rare in the Master Challenge and California */
/* The horizon: a ring of pictures that stands on it, and how much of it there is at a unit (0..1). NULL: none. */
const AmigaImage *scenery_horizon(void);
float scenery_horizon_at(u16 pos);
/* What is sprayed on the rocks there: 0 a smiley, 1 a heart, 2 "Sore heads". NULL: no picture. */
enum { GRAFFITI = 3 };
const AmigaImage *scenery_graffiti(int k);
/* A file of Test Drive II's Amiga version, unpacked (free it), or NULL: `dir` is its folder there (scen, pics, cars). */
u8 *scenery_file(const char *dir, const char *name, size_t *n);
/* The picture `name` of a shape archive, only w, h, hx, hy, x, y and px (free it); colours 0 and `sky` are clear. */
bool scenery_picture(const u8 *archive, size_t n, const char *name, const u32 *pal, int sky, AmigaImage *im);
/* A car `x` to the right of the road's middle, in half-widths, runs into something. */
bool scenery_hit(u16 pos, double x, double road_right);
