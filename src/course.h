#pragma once
/* The courses to choose from: the game's own mountain road and, if its files are there, the sceneries of Test Drive
 * II (The Duel). They are driven in this engine: a stage of Test Drive II is translated into the road of this game when
 * it begins (course_stage_begin). Its files (<scenery>n.DAT) are read from the player's own copy of the PC version, in
 * the folder "Game TD2" beside the program or --td2-dir; none are shipped. */
#include "types.h"

enum { COURSE_MOUNTAIN, COURSE_MASTER, COURSE_CALIFORNIA, COURSE_EUROPE, COURSE_GERMANY, COURSES };

extern const char *course_td2_dir;         /* --td2-dir; NULL: the folder "Game TD2" */

const char *course_name(int c);            /* short, in capitals: for the menu */
const char *course_title(int c);           /* in full */
bool course_available(int c);              /* its files are there and can be read */
int  course_length(int c);                 /* the road units of all its stages, start to finish */
/* The outline of its road for the menu: up to `max` points, x and y in any unit; stage[i] is the stage of point i.
 * Returns their number. */
int  course_outline(int c, float *x, float *y, u8 *stage, int max);

void course_select(int c);                 /* the course of the next drives; the mountain road if it is not available */
int  course_selected(void);
int  course_stage_count(void);
bool course_is_last(int stage);

/* Puts the road of `stage` into the game's memory. */
void course_stage_begin(int stage);
u16  course_road_start(int stage);         /* DS offset; the car starts 0x2D units on */
u16  course_par_time(int stage);           /* seconds */
u16  course_time_limit(int stage);         /* as DS_STAGE_CONST_B */
u16  course_score_factor(int stage);

/* Test Drive II keeps the things on the road and its width apart from the shapes of the road, so that a record can be
 * used in many places. Both are asked for by the road unit, a DS offset. */
bool course_translated(void);              /* a stage of Test Drive II is loaded */
u8   course_object(u16 pos, u8 record_object);
bool course_tunnel(u16 pos);               /* the unit lies in a tunnel */
/* What lies beside the road at a unit, on the left (dir < 0) or the right: the mountain road has a drop on the left and
 * rock on the right everywhere. On open land the car may leave the road. */
enum { SIDE_OPEN, SIDE_ROCK, SIDE_DROP };
int  course_side(u16 pos, int dir);
#define ROCK_HIGH 1000.0f                  /* the rock goes on upwards out of view */
float course_rock(u16 pos, int dir);       /* its height in the road's Y units: it rises and falls at its ends */
u8   course_ground(int dir);               /* the colour of the open land: 2 green, 6 brown, 14 sand (EGA) */
bool course_has_drops(void);               /* the stage lies above a valley somewhere (bridges do not count) */
bool course_has_rock(void);
bool course_has_mountains(void);           /* in the distance */
double course_width(u16 pos); 
             /* the right half of the road, 1.0 = the usual width */
/* The high-score file of the course: `base` for the mountain road, else with an ending of its own. */
const char *course_file(const char *base);
