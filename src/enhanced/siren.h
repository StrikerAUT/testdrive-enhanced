#pragma once
/* ENH: the police car's siren (--no-siren turns it off). Neither version of the game has one; the sound is made
 * here, not taken from a recording. */
#include "../types.h"

extern bool siren_enabled;
/* Once per frame while driving: the siren follows the police car (state and distance). It fades out by itself when
 * the calls stop (crash, pause, end of the stage). */
void siren_update(void);
