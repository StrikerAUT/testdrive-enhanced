/* The Amiga's driving sounds for the DOS game's drive: see abridge.h. The sounds are the engine's own
 * (platform/audio_drive.c); the DOS simulation's state is put where the Amiga's simulation keeps its own. */
#include "abridge.h"

#include <stdio.h>
#include <stdlib.h>

#include "amem.h"
#include "aport.h"
#include "asymbols.h"
#include "paula.h"
#include "platform/audio.h"
#include "platform/audio_drive.h"
#include "../own_cars.h"

#define D_car_sound_flag  0x192A      /* car record +006: 1 = the turbo cars (P911T, Lotus); 2 = the XJ220 */
#define FADE_S            2.4         /* engine_sound_fade_out: 144 vertical blanks */

/* The variables the sounds read; the Amiga's screens use them too, so they are put back after the drive. */
static const u16 STATE[] = { D_rpm, D_speed, D_pedal, D_gear, D_car_sound_flag, D_sfx_enabled, D_lane_hold };
#define NSTATE (sizeof STATE / sizeof STATE[0])
static u16 saved[NSTATE];

static bool loaded, on, silent;

bool amiga_drive_sound_start(int car, bool own_engine)
{
    if (!amiga_ready()) return false;
    if (!loaded) sfx_load_drive();
    loaded = true;
    sfx_drive_car(amiga_car_file(car));
    if (!D32(D_sfx_engine) || !D32(D_sfx_turbo) || !D32(D_sfx_squeal)) return false;
    if (!on) for (size_t i = 0; i < NSTATE; i++) saved[i] = D16(STATE[i]);
    on = true;
    silent = false;

    char name[40];
    snprintf(name, sizeof name, "%s.b", amiga_car_file(car));
    u32 size = 0;
    u8 *rec = amiga_file(name, &size);
    SETD16(D_car_sound_flag, rec && size >= 8 ? rec[6] << 8 | rec[7] : 0);
    free(rec);
    if (xj220_is(amiga_car_file(car))) SETD16(D_car_sound_flag, 2);

    SETD16(D_rpm, 800);
    SETD16(D_speed, 0);
    SETD16(D_pedal, 0);
    SETD16(D_gear, 0);
    SETD16(D_lane_hold, 0);
    SETD16(D_sfx_enabled, 1);         /* the DOS game's Ctrl-Q / Ctrl-S decide, through `mute` */
    paula_set_mix(1, 0.05);
    paula_set_gain(1);
    engine_sound_elsewhere = own_engine;
    engine_sound_start_loops();
    return true;
}

void amiga_drive_sound_tick(const AmigaDriveSound *s)
{
    if (!on) return;
    silent = s->mute;
    paula_set_gain(silent ? 0 : 1);
    if (silent) return;
    SETD16(D_rpm, s->rpm);
    SETD16(D_speed, s->mph);
    SETD16(D_pedal, s->pedal);
    SETD16(D_gear, s->gear);
    if (!s->frame) {
        engine_sound_tone();
        return;
    }
    /* The Amiga's squeal is as loud as the grip is exceeded; the DOS simulation only knows whether it is. */
    s16 skid = (s16)(DS16(D_skid_amount) + (s->skid ? 0x10 : -0x10));
    SETD16(D_skid_amount, skid < 0 ? 0 : skid > 0x40 ? 0x40 : skid);
    if (s->chirp == AMIGA_CHIRP_LONG) SETD16(D_squeal_env, 0);
    if (s->chirp == AMIGA_CHIRP_SHORT) SETD16(D_squeal_env, 0xB);
    engine_sound_update();
}

void amiga_drive_sound_radar(void)
{
    if (on && !silent) radar_beep();
}

void amiga_drive_sound_stop(void)
{
    if (!on) return;
    on = false;
    if (silent) snd_stop_all();       /* the sound was off: no fade to hear */
    else engine_sound_fade_out();
    paula_set_gain(1);
    paula_set_mix(0, FADE_S);
    for (size_t i = 0; i < NSTATE; i++) SETD16(STATE[i], saved[i]);
}
