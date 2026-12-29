#pragma once
/* ENH: the tyres on the gravel at the edge of the road, and a dull thump when the car runs over one of the small things
 * lying on it (--no-rumble turns both off). The sounds are made here, not taken from a recording. */
#include "../types.h"

extern bool rumble_enabled;
/* Once per frame while driving: louder the closer the car is to the rock face or the drop, faster with its speed. It
 * fades out by itself when the calls stop (crash, pause, end of the stage). */
void rumble_update(void);
