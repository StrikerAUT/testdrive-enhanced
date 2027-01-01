#pragma once
/* ENH: the Opel GT's engine has a sound of its own, reckoned by engine_voice.c, in the PC and the Amiga version. */
#include <stdbool.h>

extern bool engine_sound_enabled;      /* --no-gt-sound: false, it sounds like the game's own cars */

/* A drive or the next life begins with this car (flow_car_name). False: the car sounds as always. */
bool engine_voice_drive(const char *car);
/* Every timer tick of the drive (100 Hz). */
void engine_voice_tick(void);
void engine_voice_end(void);
