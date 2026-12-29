#pragma once
/* The dented bonnet that comes into view when the car has hit something (enh_hood.c). */
#include "../types.h"

/* Makes the picture: car 0..4 (CARS.TXT: Countach, Lotus, Porsche, Testarossa, Corvette) in its colours of the
 * Amiga or the EGA version, folded up by `up` (0..1) above screen row `base` (the window's lower edge),
 * highest on the left or on the right. */
void hood_make(int car, bool amiga_colours, bool left, double up, int base);
void hood_clear(void);
/* The 320 x 200 picture (0xFF......, 0 = nothing there), or NULL while there is none. */
const u32 *hood_layer(void);
