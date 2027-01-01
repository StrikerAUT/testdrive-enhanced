#pragma once
/* ENH: the European Challenge of Test Drive II has the police cars of its six countries, one a stage, in place of the
 * American one, and the Northern Germany Challenge the German one. The PC version has them in the 16 colours of the EGA.
 * The siren sounds as it did there in the late 1980s. */
#include "../types.h"
#include "../amiga/abridge.h"

enum { POLICE_US, POLICE_NL, POLICE_DE, POLICE_CH, POLICE_IT, POLICE_FR, POLICE_ES, POLICE_COUNTRIES };

#define POLICE_PICS   6                    /* the back, + 1: the other light on, + 2: braking; 4, 5: the front */
#define POLICE_DETAIL (134 * 6 / 92.0)     /* their pixels per pixel of the DOS game's, whose car is 92 wide */

/* Loads the cars of this stage (assets/police beside the program; its folder ega for the PC version). Returns
 * the country, POLICE_US if there are none. */
int  police_stage_begin(void);
int  police_country(void);
/* The policeman at the roadside in this country's uniform (tools/make_police_officers.py), OFFICER_PICS of scenery.h. */
const AmigaImage *police_officer(int i);
const AmigaImage *police_picture(int i);   /* 0..POLICE_PICS - 1; NULL with POLICE_US */
