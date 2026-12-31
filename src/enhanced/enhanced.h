#pragma once
/* Enhanced renderer (see enhanced.c). The hooks are called from run_stage (game/flow_stage.c). */
#include "../mem.h"

void enh_init(void);              /* installs the screen overlay; call before the game starts */
extern bool enh_sprite_detail_max; /* --sprite-detail: true = max (the largest sprite scale everywhere) */

void enh_stage_begin(void);       /* after the stage buffers are set up */
void enh_stage_end(void);         /* overlay off (stage left, or a full-screen picture follows) */
/* The last picture of the drive stays in place of the EGA screen after enh_stage_end, for the change to the station: the
 * original's road below it is always the mountain road's. */
void enh_keep(void);              /* before enh_stage_end */
void enh_keep_dissolve(void);     /* from here on it goes where the EGA screen, now white, gets another colour */
void enh_keep_fade(void);         /* it fades to black by itself */
bool enh_keep_dark(void);         /* it has */
void enh_keep_off(void);
void enh_life_reset(void);        /* after reset_car_state(): snap smoothed values */
void enh_frame(void);             /* after present_road_buffer(): render the road window */
void enh_cars_stand(void);        /* the drive stands still (pause, crash): so do the tyres of the cars ahead */
void enh_gear_box(void);          /* draw_gear_box() with its frame-counted close delay kept at 8 Hz */
u32  enh_car_colour(int shade);  /* the driven car's body, dark 0 to light 6, as its bonnet */
void enh_crash_sequence(void);    /* replaces crash_windscreen_sequence() */
/* AMIGA vehicles in the mirror (draw_road_mirror): begin empties their layer; a car (type 0..9, its CAR_ART
 * look, one of the five traffic sizes) is drawn on it instead of the EGA sprite, false if it can't be; an EGA sprite drawn after it
 * takes its place there. (x, y) is the hot spot, clip_x in bytes. */
bool enh_traffic_pictures(void);     /* the traffic has such pictures: Amiga vehicles, or Test Drive II's own */
void enh_mirror_begin(void);
#define MIRROR_COP 10                /* the type of the Amiga police car, its lights as they are; + 1: flashing */
bool enh_cop_amiga(void);            /* the police car of this chase is the Amiga's */
bool enh_mirror_car(int type, int art, int size, s16 x, s16 y, u16 clip_x, u16 clip_y);
void enh_mirror_sprite(FarPtr and_mask, FarPtr or_image, s16 x, s16 y, u16 clip_x, u16 clip_y);
void enh_cover_sprite(FarPtr mask); /* keep the EGA image where this AND mask (own position) is opaque */
