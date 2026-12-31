#pragma once
/* AMIGA dashboards: the Amiga cockpit as a layer over the enhanced view (enh_amiga_dash.c). */
#include "../amiga/abridge.h"
#include "../mem.h"

/* At stage start: the cockpit of the car being driven. False if the Amiga disk lacks it (then the DOS one). */
bool amiga_dash_begin(void);
void amiga_dash_end(void);
bool amiga_dash_active(void);
/* A car of Test Drive II: its dented bonnet instead of the whole one, until it is put back. */
void amiga_dash_dent(bool on);
/* The cockpit over rows 0..199, ARGB (alpha 0 = the road view shows), recomposed from the game's state. */
const u32 *amiga_dash_layer(void);
/* The windscreen of car `car` (numbered as for hood_make) ends here: the roof, the post, the mirror with its holder or
 * the dash is in front of the glass at (x, y). The bonnet and the wipers are behind it. After amiga_dash_layer(). */
bool amiga_dash_covers(int car, int x, int y);

/* For the ending (enh_amiga_ending.c), while active: the palette of the dash and the parts drawn over the window
 * (hood, roof, post, mirror frame, in drawing order; NULL if the car has none). */
#define AMIGA_DASH_TOP   117                 /* the first row of the dash (the palette split) */
#define AMIGA_DASH_PARTS 4
const u16 *amiga_dash_palette(void);
const AmigaImage *amiga_dash_part(int i);
