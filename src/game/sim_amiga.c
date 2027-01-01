/* AMIGA: the Amiga features of the simulation (--amiga traffic, cops, wide-roads, signs; ../amiga_opts.h), as
 * rules the DOS simulation (sim.c, marked AMIGA there) applies instead of its own. The Amiga's own simulation
 * (port/amiga/spec/drive_sim.md in test-drive-sdl3) keeps its cars in fixed slots with lanes written back by the
 * renderer; the DOS one keeps lists, so its rules are carried over, not its code. Not bound by the faithful-port
 * rules (ENGINE.md). Speeds here are in the DOS units: sub-units (1/90 of a road unit) per tick, which is about
 * mph (the speed's high byte is the player's step). */
#include <SDL3/SDL.h>
#include <string.h>

#include "game.h"

#include "flow.h"
#include "sim_amiga.h"
#include "../amiga_opts.h"
#include "../course.h"
#include "../host.h"
#include "../own_cars.h"
#include "../scenery.h"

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
static u8 last_car[2][2];                   /* the look of the last oncoming / same-direction sedan, van */
static u8 next_rx7;                         /* the next RX-7's look */
#define OPEL_SKIPS 5                         /* one of so many turns of the Opel GT goes to another car */
#define OPEL_BONUS 7                         /* and with this it comes 0.8 times as often there as the cars it takes turns with */
static int seen[SCENERY_CARS + 24], turn;   /* on Test Drive II's courses: when each look and model last came */
static int log_stage = -1;                  /* where the lorry with logs has come our way */

void sim_amiga_stage_begin(void)
{
    sign_seen = false;
    /* by the clock, not rand8(): the simulation's numbers stay as they are */
    u32 h = (u32)(host_time_ns() / 100) * 2654435761u;
    next_art[0] = h >> 31;
    next_art[1] = h >> 30 & 1;
    next_rx7 = (u8)((h >> 8 & 0xFFFF) % 3);
    for (int i = 0; i < 4; i++) last_car[i >> 1][i & 1] = (u8)(h >> (4 + 5 * i) & 3);
    memset(seen, 0, sizeof seen);
    log_stage = -1;
    turn = 100;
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

/* On Test Drive II's courses: the car of this type that has not come for the longest time, first by its model, then by its
 * colour, with some chance. The first lorry to overtake on a stage is the one with logs; in California, above all among its
 * giant trees, it is so more often, in both directions, but it never
 * comes where there are palms or cacti. With the Amiga's vehicles those drive there as well, but never the EGA ones.
 * In the PC version all are in the colours of the EGA: Test Drive II's cars from its PC version, the lorry with logs is our
 * own drawing, and the others are this game's. In Europe and Northern Germany a European lorry carries the logs; the cattle lorry is only in
 * Europe. An Audi 100 takes the place of the limousine there, in the PC version as well (course_audi). The Saab
 * is very rare in the Master Challenge and in California. The Opel GT drives everywhere, in either version, but a little less
 * often than the others: one of OPEL_SKIPS of its turns goes to another car. */
static u16 td2_car(bool samedir, int type)
{
    static const struct { int art, type, model; } OWN[] = { { CAR_AMIGA, 0, 0 }, { CAR_AMIGA, 1, 1 }, { CAR_YELLOW, 1, 1 },
        { CAR_AMIGA, 2, 2 }, { CAR_JEEP, 2, 3 }, { CAR_JEEP, 3, 3 }, { CAR_AMIGA, 4, 4 }, { CAR_JEEP, 4, 3 },
        { CAR_OPEL, 1, 5 }, { CAR_OPEL, 3, 5 }, { CAR_OPEL, 4, 5 },
        { CAR_AMIGA, 3, 4 } };                             /* the last one: only without the pictures of Test Drive II */
    int n = scenery_cars(), own_cars = (int)SDL_arraysize(OWN) - (n > 0);
    int best = -1, art = CAR_EGA, look = 0, model = 0;
    bool opel = n > 0 || amiga.vehicles || SDL_rand(2 * OPEL_SKIPS - 1) < OPEL_SKIPS - 1;    /* else it takes turns with the EGA car */
    turn++;
    int stage = course_selected() * 16 + DSS(DS_g_stage);
    bool none = course_no_logs(DSS(DS_g_stage));
    int more = course_giants(DSS(DS_g_stage)) ? 3 : course_selected() == COURSE_CALIFORNIA ? 2 : 0;       /* of 4 lorries */
    bool logs = type == 0 && ((samedir && stage != log_stage) || SDL_rand(4) < more);
    const bool europe = course_selected() == COURSE_EUROPE, euro_logs = course_euro_logs();
    const bool saab = (course_selected() != COURSE_CALIFORNIA && course_selected() != COURSE_MASTER) || SDL_rand(12) == 0;
    if (!saab && n > 0 && type == 4 && SDL_rand(3)) type = 3;                /* mostly a Beetle or a Mercedes instead */
    if (!amiga.vehicles && type == 0 && !euro_logs) {         /* the lorry with logs or this game's */
        if (none || (n == 0 && !course_own_logs()) || (!logs && SDL_rand(3))) return CAR_EGA;
        if (samedir) log_stage = stage;
        if (course_own_logs()) return CAR_LOGS;
    }
    if (euro_logs && type == 0 && !none && (logs || SDL_rand(3) == 0)) {
        if (samedir) log_stage = stage;
        return CAR_LOGS;
    }
pick:
    for (int i = 0; i < n + own_cars; i++) {
        bool own = i >= n, limousine = own && OWN[i - n].model == 4, gt = own && OWN[i - n].art == CAR_OPEL;
        if ((own ? OWN[i - n].type : scenery_car_type(i)) != type) continue;
        if (gt && !opel) continue;
        if (own && !gt && !amiga.vehicles && !(limousine && course_audi())) continue;
        if (!own && (none || euro_logs) && scenery_car_model(i) == SCENERY_LOG_TRUCK) continue;
        if (!own && !europe && scenery_car_model(i) == SCENERY_CATTLE_TRUCK) continue;
        if (!own && !saab && scenery_car_model(i) == SCENERY_SAAB) continue;
        int a = !own ? CAR_TD2 + i : limousine && course_audi() ? CAR_AUDI : OWN[i - n].art, m = SCENERY_CARS + (own ? 16 + OWN[i - n].model : scenery_car_model(i));
        int l = own ? m : i;
        int score = SDL_min(turn - seen[m], 12) * 3 + SDL_min(turn - seen[l], 40) + SDL_rand(14) + (gt ? OPEL_BONUS : 0);
        if (logs && !own && scenery_car_model(i) == SCENERY_LOG_TRUCK) { score = 1 << 20; if (samedir) log_stage = stage; }
        if (score > best) { best = score; art = a; look = l; model = m; }
    }
    if (best < 0) return CAR_EGA;
    seen[look] = seen[model] = turn;
    if (art == CAR_OPEL && (n > 0 || amiga.vehicles) && SDL_rand(OPEL_SKIPS) == 0) {
        opel = false;
        best = -1;
        art = CAR_EGA;
        goto pick;
    }
    return (u16)art;
}

/* One of Test Drive II's cars on the mountain road, its colours in turns; -1: no pictures. */
static int mountain_car(int model)
{
    static u8 colour[SCENERY_CARS];
    int first = 0, n = 0;
    for (int i = scenery_cars() - 1; i >= 0; i--)
        if (scenery_car_model(i) == model) { first = i; n++; }
    if (n == 0) return -1;
    colour[model] = (u8)((colour[model] + 1 + (n > 2 ? SDL_rand(n - 1) : 0)) % n);
    return CAR_TD2 + first + colour[model];
}

/* The mountain road: Amiga and EGA cars take turns in each direction (a stage has only a few), starting with either; the
 * RX-7 has a turn of its own through its three looks. The van and the sedans take turns with the Jeep as well, and in
 * either version with the van and the Mercedes of Test Drive II, if its pictures are there, and the sedans with the Opel GT. On the last two stages one of
 * RARE_LOGS lorries is the American one with logs, in either version. */
#define RARE_LOGS 16
u16 sim_amiga_car_art(bool samedir, u16 type)
{
    if (course_translated()) return td2_car(samedir, type % 5);
    if (type % 5 == 0 && course_rare_logs(DSS(DS_g_stage)) && SDL_rand(RARE_LOGS) == 0) {
        int td2 = amiga.vehicles ? mountain_car(SCENERY_LOG_TRUCK) : -1;
        return (u16)(td2 < 0 ? CAR_LOGS : td2);
    }
    if (type % 5 >= 2) {
        u16 look[5] = { CAR_EGA };
        int n = 1, td2 = mountain_car(type % 5 == 2 ? SCENERY_VAN : SCENERY_MERCEDES);
        if (amiga.vehicles) { look[n++] = CAR_AMIGA; look[n++] = CAR_JEEP; }
        if (td2 >= 0) look[n++] = (u16)td2;
        const int others = n;
        if (type % 5 > 2) look[n++] = CAR_OPEL;                /* the last one */
        u8 *l = &last_car[samedir][type % 5 == 2];             /* the van and the sedans each have their turns */
        const u8 last = (u8)(*l % n);
        *l = (u8)((last + 1 + (n > 2 ? SDL_rand(n - 1) : 0)) % n);          /* never the same twice running */
        if (n > others && *l == others && SDL_rand(OPEL_SKIPS) == 0)       /* another one, not the last one if there is a choice */
            *l = (u8)(others > 1 ? (last + 1 + (others > 2 ? SDL_rand(others - 1) : 0)) % others : 0);
        return look[*l];
    }
    if (!amiga.vehicles) return CAR_EGA;
    if (type % 5 == 1) {
        next_rx7 = (u8)((next_rx7 + 1) % 3);
        return next_rx7;
    }
    next_art[samedir] = !next_art[samedir];
    return next_art[samedir] ? CAR_EGA : CAR_AMIGA;
}

/* ---- police */

/* The two police cars take turns from chase to chase, over the stages too (chases are few), starting with either; on
 * Test Drive II's courses only the Amiga's comes. */
static u16 cop_art;
void sim_amiga_cop_begin(void)
{
    static u8 turn;                                        /* 0: none yet */
    if (!amiga.vehicles) { cop_art = CAR_EGA; return; }
    if (course_translated()) { cop_art = CAR_AMIGA; return; }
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
u16 sim_cop_most(void) { return own_car_index(flow_car_name(DSS(DS_g_selectedCar))) == OWN_OPEL_GT ? 110 : 0xFFFF; }
u16 sim_amiga_cop_speed(void)
{
    u16 v = (u16)(108 + 4 * DSW(DS_g_stage)), most = sim_cop_most();
    return v < most ? v : most;
}

/* True within 400 units of the stage's end, where the Amiga's police car never passes (traffic_update). */
bool sim_amiga_near_end(void)
{
    u16 p = DSW(DS_road_pos);
    if (course_translated()) return p + 0x190 >= course_stop_to();
    for (int k = 0; k <= 0x190 + 0x28; k++)
        if (DSB((u16)(p + k)) == 0xFF) return true;
    return false;
}
