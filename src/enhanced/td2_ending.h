#pragma once
/* ENH: the petrol stations of Test Drive II: between the stages of its courses, and at their end with the driver and the
 * policewoman (td2_ending.c). */
#include "../types.h"

/* The course driven is one of Test Drive II's and the pictures of its Amiga version are there. */
bool td2_ending_ready(void);
/* The station after a stage, with the time, speed and points of the stage and of the course so far (`seconds`), until a key.
 * False if it isn't ready: then this game's own station is to be shown. */
bool td2_station(s32 score, int seconds);
/* Shows the end until a key, then the same figures; nothing if it isn't ready: then the dealership is to be shown.
 * score < 0: without the figures. */
void td2_ending(s32 score, int seconds);
