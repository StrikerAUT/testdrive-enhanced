#pragma once
/* The Jaguar XJ220, a sixth car that the original game does not have. Its files are in the game's own formats, shipped
 * with the program (assets/xj220, made by tools/make_xj220.py); they are opened where the game's folder and the Amiga's
 * disk have no such file, and the car is added to the end of both lists. Neither the folder nor the disk is changed. */
#include "types.h"

#define XJ220_NAME       "xj220"            /* as in CARS.TXT */
#define XJ220_AMIGA_NAME "cars/XJ220"       /* as in Cars.Txt */

/* All of its files are there; without them the car is not offered. */
bool xj220_available(void);
bool xj220_is(const char *car);             /* a car's name, with or without "cars/" */
/* The path of a shipped file ("xj220sb.pes", "cars/XJ220Dash.Shp"), or NULL; free it with SDL_free. */
char *xj220_path(const char *name);

/* The time in ms that picture `n` of the window (0: closed) stays in the showroom, 0 for the game's own time: the
 * driver's greeting is one quick, smooth movement of the hand. */
int xj220_greeting_ms(int n);
