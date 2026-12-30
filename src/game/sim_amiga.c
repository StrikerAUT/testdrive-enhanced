/* AMIGA: the Amiga features of the simulation (--amiga traffic, cops, wide-roads, signs; ../amiga_opts.h), as
 * rules the DOS simulation (sim.c, marked AMIGA there) applies instead of its own. The Amiga's own simulation
 * (port/amiga/spec/drive_sim.md in test-drive-sdl3) keeps its cars in fixed slots with lanes written back by the
 * renderer; the DOS one keeps lists, so its rules are carried over, not its code. Not bound by the faithful-port
 * rules (ENGINE.md). Speeds here are in the DOS units: sub-units (1/90 of a road unit) per tick, which is about
 * mph (the speed's high byte is the player's step). */
#include "game.h"

#include "sim_amiga.h"
#include "../amiga_opts.h"
#include "../course.h"
#include "../host.h"

/* The limits the speed signs show: DOS 25 / 50 / 60, Amiga 30 / 55 / 65 (D:0D86). idx is the DOS
 * speed_limit_idx: 0, 2 or 4. */
static u16 posted_limit(u16 idx)
{
    static const u16 DOS[3] = { 25, 50, 60 }, AMIGA[3] = { 30, 55, 65 };
    idx = (u16)(idx / 2 > 2 ? 2 : idx / 2);
    return amiga.signs ? AMIGA[idx] : DOS[idx];
}

static bool sign_seen;                      /* a speed-limit sign was passed on this stage */

static bool next_art[2];                    /* the next oncoming / same-direction truck has the Amiga's picture */
static u8 next_car[2];                      /* the look of the next oncoming / same-direction van or sedan */
static u8 next_rx7;                         /* the next RX-7's look */

void sim_amiga_stage_begin(void)
{
    sign_seen = false;
    /* by the clock, not rand8(): the simulation's numbers stay as they are */
    u32 h = (u32)(host_time_ns() / 100) * 2654435761u;
    next_art[0] = h >> 31;
    next_art[1] = h >> 30 & 1;
    next_rx7 = (u8)((h >> 8 & 0xFFFF) % 3);
    next_car[0] = (u8)((h >> 4 & 0xFFFF) % 3);
    next_car[1] = (u8)((h >> 12 & 0xFFFF) % 3);
}
void sim_amiga_sign(void) { sign_seen = true; }

bool sim_amiga_rules(void) { return amiga.traffic || amiga.cops || amiga.signs || amiga.wide_roads; }

/* ---- wide roads: the record's first byte is the Amiga's width code (drive_scene.md §4.3 row_widths) */

double amiga_road_width(u16 pos)
{
    if (course_translated()) return course_width(pos);
    if (!amiga.wide_roads) return 1.0;
    for (int k = 0; k < 600; k++, pos--) {
        u8 b = DSB(pos);
        if (b == 0xFF && k > 0) break;                     /* the stage's end marker before it */
        if (b < 0x6E) {
            u8 w = DSB((u16)(DS_road_record_curve - 1 + (b << 2)));   /* byte 0 of the record */
            if (w != 0xFF) return (0x140 + 0x40 * (w & 15)) / (double)0x1C0;
        }
    }
    return 1.0;
}

/* The extra right half in car_x units (the road's half-width is 0x21C there: ROAD_HW 67.5 x 8). */
s16 sim_amiga_extra_right(void)
{
    double w = amiga_road_width(DSW(DS_road_pos));
    return (s16)((w - 1.0) * 0x21C);
}

/* ---- traffic */

/* The speed of a car of `type` (0..4; the 0x10.. / 0x18.. object codes) at the current limit. Amiga traffic
 * (drive_sim.md §4.8, §7): the limit; before the stage's first sign 42.7 / 50.7 / 58.7 / 38.7 / 30.7 mph by slot;
 * the same-direction slot 1 25 % faster; slot 0 at 3/4 of the limit on a wide road (road_edge_check). */
u16 sim_amiga_traffic_speed(u16 dos_speed, u16 type, bool samedir)
{
    if (!amiga.traffic) return amiga.signs ? posted_limit(DSW(DS_speed_limit_idx)) : dos_speed;
    static const u16 FIRST[5] = { 43, 51, 59, 39, 31 };
    u16 v = sign_seen ? posted_limit(DSW(DS_speed_limit_idx)) : FIRST[type < 5 ? type : 0];
    if (samedir && sign_seen && type == 1) v = (u16)(v + v / 4);
    if (samedir && type == 0 && amiga_road_width(DSW(DS_road_pos)) * 0x1C0 >= 0x258) v = (u16)(v - v / 4);
    return v;
}

/* Amiga and EGA cars take turns in each direction (a stage has only a few), starting with either; the RX-7
 * has a turn of its own through its three looks, and the van and the sedans take turns with the Jeep as well. */
u16 sim_amiga_car_art(bool samedir, u16 type)
{
    if (!amiga.vehicles) return CAR_EGA;
    if (type % 5 == 1) {
        next_rx7 = (u8)((next_rx7 + 1) % 3);
        return next_rx7;
    }
    if (type % 5 != 0) {
        static const u8 LOOKS[3] = { CAR_EGA, CAR_AMIGA, CAR_JEEP };
        next_car[samedir] = (u8)((next_car[samedir] + 1) % 3);
        return LOOKS[next_car[samedir]];
    }
    next_art[samedir] = !next_art[samedir];
    return next_art[samedir] ? CAR_EGA : CAR_AMIGA;
}

/* ---- police */

/* The two police cars take turns from chase to chase, over the stages too (chases are few), starting with either. */
static u16 cop_art;
void sim_amiga_cop_begin(void)
{
    static u8 turn;                                        /* 0: none yet */
    if (!amiga.vehicles) { cop_art = CAR_EGA; return; }
    if (turn == 0) turn = (u8)(1 + ((u32)(host_time_ns() / 100) * 2654435761u >> 31));
    else turn = (u8)(3 - turn);
    cop_art = turn == 1 ? CAR_AMIGA : CAR_EGA;
}
u16 sim_amiga_cop_art(void) { return cop_art; }

/* The speed (speed word, mph << 8) from which a radar trap arms. DOS: 35 / 65 / 75 (the limit + 10 / 15 / 15).
 * Amiga cops: more than 15 mph over the limit (radar_zone 0x1EC1A). */
u16 sim_amiga_trap_speed(u16 dos_trap)
{
    u16 idx = DSW(DS_speed_limit_idx), limit = posted_limit(idx);
    if (amiga.cops) return (u16)((limit + 16) << 8);
    if (amiga.signs) return (u16)((limit + (idx == 0 ? 10 : 15)) << 8);
    return dos_trap;
}

/* The fastest the car was in the radar trap (mph), for the ticket. */
static u16 radar_mph;
void sim_radar_measure(bool first)
{
    u16 v = DSW(DS_g_carSpeedFixed) >> 8;
    if (first || v > radar_mph) radar_mph = v;
}
u16 sim_radar_mph(void) { return radar_mph; }

/* The police car's speed when the chase starts: Amiga 108 + 4 mph per stage, constant (radar_zone). */
u16 sim_amiga_cop_speed(void) { return (u16)(108 + 4 * DSW(DS_g_stage)); }

/* True within 400 units of the stage's end, where the Amiga's police car never passes (traffic_update). */
bool sim_amiga_near_end(void)
{
    u16 p = DSW(DS_road_pos);
    for (int k = 0; k <= 0x190 + 0x28; k++)
        if (DSB((u16)(p + k)) == 0xFF) return true;
    return false;
}
