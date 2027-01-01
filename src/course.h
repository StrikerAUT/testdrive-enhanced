#pragma once
/* The courses to choose from: the game's own mountain road and, if its files are there, the sceneries of Test Drive
 * II (The Duel). They are driven in this engine: a stage of Test Drive II is translated into the road of this game when
 * it begins (course_stage_begin). Its files (<scenery>n.DAT) are read from the player's own copy of the PC version, in
 * the folder "Game TD2" beside the program or --td2-dir; none are shipped. */
#include "types.h"

enum { COURSE_MOUNTAIN, COURSE_MASTER, COURSE_CALIFORNIA, COURSE_EUROPE, COURSE_GERMANY, COURSES };

/* The level of Test Drive II, 1 to 12: the higher, the more of its cars are on the road. */
#define COURSE_LEVELS 12
extern int course_level;
extern const char *course_td2_dir;         /* --td2-dir; NULL: the folder "Game TD2" */
#define ROAD_BLOCK_AHEAD  60
#define OBJECT_ROAD_BLOCK 0x17             /* course_object: so many units further the police stand (sim.c); not one of the game's own */
u8 *course_td2_file(const char *file, size_t *size);         /* a file of that folder, unpacked (SDL_free it), or NULL */
u8 *course_td2_raw(const char *file, size_t *size);          /* the same as it is */

const char *course_name(int c);            /* short, in capitals: for the menu */
const char *course_title(int c);           /* in full */
const char *course_author(int c);          /* of a course by a fan; else NULL */
int  course_by_key(const char *key);       /* "mountain", "master", "california", "europe", "germany"; -1: none */
bool course_available(int c);              /* its files are there and can be read */
int  course_length(int c);                 /* the road units of all its stages, start to finish */
/* The outline of its road for the menu: up to `max` points, x and y in any unit; stage[i] is the stage of point i.
 * Returns their number. */
int  course_outline(int c, float *x, float *y, u8 *stage, int max);

void course_select(int c);                 /* the course of the next drives; the mountain road if it is not available */
int  course_selected(void);
bool course_giants(int stage);             /* giant trees beside the road: most stages of California */
bool course_own_logs(void);                /* a lorry with logs of this game's own, not Test Drive II's */
bool course_euro_logs(void);               /* it is the European one, the Mercedes-Benz 1320 */
bool course_audi(void);                    /* the Audi 100 drives instead of the limousine */
bool course_no_logs(int stage);              /* palms or cacti beside the road: no American lorry with logs there */
bool course_rare_logs(int stage);           /* the last two stages of the mountain road: the American one comes there, rarely */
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
enum { SIDE_OPEN, SIDE_ROCK, SIDE_DROP, SIDE_RAIL };   /* SIDE_RAIL: on a bridge over water */
int  course_side(u16 pos, int dir);
#define ROCK_HIGH 1000.0f                  /* the rock goes on upwards out of view */
float course_rock(u16 pos, int dir);       /* its height in the road's Y units: it rises and falls at its ends */
u8   course_ground(int dir);               /* the colour of the open land: 2 green, 6 brown, 14 sand (EGA) */
bool course_has_rock(void);
/* The sea on the right: how far from the shoulder it begins, in half-widths of the road; NO_SEA: there is none. */
#define NO_SEA 1000.0f
float course_shore(u16 pos);
float course_height(u16 pos);              /* 0: on level land, 1: high above a valley */
bool course_has_mountains(void);           /* in the distance */
double course_width(u16 pos); 
             /* the right half of the road, 1.0 = the usual width */
/* The high-score file of the course: `base` for the mountain road, else with an ending of its own. */
const char *course_file(const char *base);
const char *course_file_of(int c, const char *base);
/* For the title of the high scores; NULL if there is only the mountain road. */
const char *course_score_name(void);
#define SCORES_TURN 8                      /* seconds: attract mode shows the tables of all courses in turn */
/* The station (the finish on the last stage) of Test Drive II: two lines across the road, at these road units, between
 * which the car has to stop, and where the tank is empty. 0 on the mountain road, where the car pulls in by itself. */
u16  course_stop_from(void);
u16  course_stop_to(void);
u16  course_dry_at(void);
int  course_stage_length(void);            /* the road units of the stage of Test Drive II that is loaded */
