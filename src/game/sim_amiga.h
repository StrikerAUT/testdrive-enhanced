#pragma once
/* AMIGA: the Amiga features of the simulation (sim_amiga.c). */
#include "../mem.h"

void   sim_amiga_stage_begin(void);       /* run_stage: a new stage, no sign passed yet */
void   sim_amiga_sign(void);              /* sim_advance_unit: a speed-limit sign was passed */
bool   sim_amiga_rules(void);             /* any feature that changes the simulation's numbers */

/* The right half-width at road unit pos as a multiple of the usual (1 without Amiga wide roads, up to 2). */
double amiga_road_width(u16 pos);
/* The extra right half at the car's unit, in car_x units (0 on a usual road). */
s16    sim_amiga_extra_right(void);

u16  sim_amiga_traffic_speed(u16 dos_speed, u16 type, bool samedir);
/* Amiga vehicles: the look of the car being spawned (type 0..9). Kept in the third word of its list
 * entry (at CAR_ART), which the DOS game doesn't use; it moves with the car. */
#define CAR_ART 4
enum { CAR_EGA, CAR_AMIGA, CAR_YELLOW, CAR_JEEP,     /* yellow: only the RX-7, the Amiga's picture in yellow;
                                                   * Jeep: only the van and the sedans */
       CAR_LOGS,                                  /* the game's own lorry with logs (course_own_logs, course_rare_logs) */
       CAR_AUDI,                                  /* its Audi 100 (course_audi) */
       CAR_OPEL,                                  /* its Opel GT, on every course: only the sedans and, on Test Drive II's, the RX-7 */
       CAR_TD2 };                                 /* from here on scenery_car(art - CAR_TD2) */
u16  sim_amiga_car_art(bool samedir, u16 type);
/* The same for the police car: a chase begins; the look of the police car of this chase. */
void sim_amiga_cop_begin(void);
u16  sim_amiga_cop_art(void);
u16  sim_amiga_trap_speed(u16 dos_trap);
u16  sim_amiga_cop_speed(void);
/* ENH: the fastest a police car gets after the car driven (mph): the Opel GT leaves it behind at its top speed. */
u16  sim_cop_most(void);
/* The speed the radar measured (both versions): first at the moment the trap goes off. */
void sim_radar_measure(bool first);
u16  sim_radar_mph(void);
bool sim_amiga_near_end(void);
/* ENH: Test Drive II's stations (sim.c): the car did not stop between the lines, or too far left for the pump. */
enum { GAS_FINE, GAS_MISSED, GAS_WRONG_LANE };
extern int sim_gas;                       /* run_stage begins with GAS_FINE */
