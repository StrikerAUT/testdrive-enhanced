#pragma once
/* Cars that the original game does not have and that are shipped with the program: the Jaguar XJ220 and the Opel GT. Their
 * files are in the game's own formats (assets/xj220, assets/opelgt, made by tools/make_xj220.py and make_opel_gt_car.py);
 * they are opened where the game's folder and the Amiga's disk have no such file, and the cars are added to the end of both
 * lists. Neither the folder nor the disk is changed. */
#include "td2_cars.h"
#include "types.h"

enum { OWN_XJ220, OWN_OPEL_GT, OWN_CARS };

/* Which of them a car's name means, with or without "cars/", or -1. */
int own_car_index(const char *car);
bool xj220_is(const char *car);
const char *own_car_name(int i);            /* as in CARS.TXT; in the Amiga's Cars.Txt with "cars/" before it */
/* All of its files are there; without them the car is not offered. */
bool own_car_available(int i);
/* The path of a shipped file ("xj220sb.pes", "cars/XJ220Dash.Shp"), or NULL; free it with SDL_free. */
char *own_car_path(const char *name);

/* All cars after the game's own in the order of the car selection: Test Drive II's (td2_cars.h) with the XJ220 after the
 * Porsche 959 and the Opel GT as the last of the Muscle Cars. NULL: its files are not there. */
#define ADDED_CARS (OWN_CARS + TD2_CARS)
const char *added_car_name(int i);

/* The time in ms that picture `n` of the moving part (0: at rest) stays in the showroom, 0 for the game's own time: the
 * XJ220's driver greets in one quick, smooth movement of the hand, the Opel GT's headlamps turn out at once. */
int own_car_picture_ms(const char *car, int n);
