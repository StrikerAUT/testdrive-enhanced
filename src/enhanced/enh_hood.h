#pragma once
/* The strip of the bonnet above the dashboard, and the dented bonnet when the car has hit something (enh_hood.c). */
#include "../types.h"

/* Makes the picture: car 0..4 (CARS.TXT: Countach, Lotus, Porsche, Testarossa, Corvette) in its colours of the
 * Amiga or the EGA version, folded up by `up` (0..1) above screen row `base` (the window's lower edge),
 * highest on the left or on the right. */
void hood_make(int car, bool amiga_colours, bool left, double up, int base);
void hood_clear(void);
/* A car's body colour: shade 0 (dark) to 6 (light). */
u32 hood_colour(int car, bool amiga_colours, int shade);
/* The bonnet while driving: a strip above screen row `base`, where the dashboard begins, filled down to `bottom`. The
 * dented one covers it while there is one. */
void hood_flat(int car, bool amiga_colours, int base, int bottom);
void hood_flat_off(void);
/* The 320 x 200 picture (0xFF......, 0 = nothing there), or NULL while there is none. */
const u32 *hood_layer(void);
