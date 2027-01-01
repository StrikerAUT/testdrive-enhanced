#pragma once
/* ENH: the twelve cars of Test Drive II: those of The Duel, the Super Cars and the Muscle Cars. None of their files are
 * shipped: they are read from the player's own Test Drive II, the PC version's for the PC version ("Game TD2", --td2-dir)
 * and the Amiga version's for the Amiga's (td2_files.h), and turned in memory into files of this game's own formats, which
 * are found where the game's folder and the Amiga's disk have none. Neither is changed. The one never uses the other's
 * pictures; how a car drives comes from the PC version's files in both, since that is the simulation here. */
#include "types.h"

#include <stddef.h>

#define TD2_CARS 12

const char *td2_car_name(int k);                 /* "t2f40", as in CARS.TXT; on the Amiga "cars/t2f40" */
int  td2_car_index(const char *car);             /* the number of a car's name, with or without "cars/"; -1: not one */
/* All the files are there that the version being played needs; without them a car is not offered. */
bool td2_car_available(int k);
/* A made file ("t2f40sb.pes", "cars/t2f40Dash.Shp"), free() it; NULL: not one of a car of Test Drive II. */
u8  *td2_car_pc_file(const char *name, size_t *size);
u8  *td2_car_amiga_file(const char *name, u32 *size);

/* A driver for the Opel GT, who is not shipped either: the one of the Mustang, from the player's own Test Drive II, seen as the window goes down; without him it stays closed. `file` is
 * the car's list or archive of the showroom ("opelgt.ss", "opelgtsb.pes", "cars/opelgt.SS", "cars/opelgt.ST.Shp"); returns
 * it with the driver's pictures added (and frees the old one), or as it is. */
u8  *td2_driver(const char *name, u8 *file, size_t *size);
int  td2_car_ticks(int k);                       /* how long a picture of the showroom's animation stays, 1/100 s */
/* The PC version's dented bonnet on a screen of 320 x 200 pixels (0xFF......, 0: nothing there). */
bool td2_car_dent(int k, u32 *rgb);
int  td2_car_rpm(int k, bool red);               /* where the red begins; or where its autopilot changes up */
/* The mark on the steering wheel at a steering angle (DS_steer_angle, left is positive), on the PC's screen. */
void td2_car_marker(int k, int steer, int *x, int *y);
/* The readout in the car's roof: at[0] is the row of its digits, at[1..3] the places of the miles' (the first one is -1 in
 * the Amiga version, which leaves a leading 0 out), at[4..7] of the time's; the pictures begin a pixel before the digits. */
bool td2_car_readout(int k, bool amiga_version, int at[8]);
/* Where the Amiga's gear knob is, from where the PC's is. */
void td2_car_amiga_knob(int k, int *x, int *y);
bool td2_car_digits(int k);                      /* its speedometer is a number: the Corvette ZR1 */
