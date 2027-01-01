/* AMIGA: the DOS game's flow with the Amiga features (--amiga, ../amiga_opts.h): the Amiga engine (../amiga) runs
 * the title sequence, the car selection and the play-again menu in place of the DOS ones, and plays its songs in
 * place of the speaker's. Not bound by the faithful-port rules (ENGINE.md), like src/enhanced. */
#include "flow.h"

#include <ctype.h>
#include <string.h>

#include "../amiga_opts.h"
#include "../course.h"
#include "../enhanced/engine_sound.h"
#include "../enhanced/enhanced.h"
#include "../amiga/abridge.h"
#include "../host.h"
#include "../platform/input.h"
#include "../platform/res.h"
#include "../platform/timer.h"

void flow_amiga_start(void)
{
    if (!amiga_any()) return;
    char err[512];
    if (!amiga_open(err, sizeof err))
        host_fatal("The Amiga features need the Amiga disk of Test Drive.\n\n%s", err);
}

/* The DOS car with the Amiga car's name: Cars.txt names "cars/P911t", CARS.TXT "p911t" (8.3: "counta" for
 * "Countach"). -1 if there is none. */
static int dos_car_of(int amiga_idx)
{
    const char *file = amiga_car_file(amiga_idx);
    const char *base = strrchr(file, '/');
    base = base ? base + 1 : file;
    for (int i = 0; i < DSS(DS_g_numCars); i++) {
        const char *dos = flow_car_name(i);
        size_t n = strlen(dos);
        size_t k = 0;
        while (k < n && base[k] && tolower((unsigned char)dos[k]) == tolower((unsigned char)base[k])) k++;
        if (n && k == n) return i;
    }
    return -1;
}

/* The Amiga car corresponding to a DOS car; -1 if there is no match. */
int amiga_car_of_dos(int dos_idx)
{
    const char *dos = flow_car_name(dos_idx);

    for (int i = 0; i < amiga_car_count(); i++) {
        const char *file = amiga_car_file(i);
        const char *base = strrchr(file, '/');
        base = base ? base + 1 : file;
        size_t n = strlen(dos);
        size_t k = 0;

        while (k < n && base[k] &&
               tolower((unsigned char)dos[k]) ==
               tolower((unsigned char)base[k]))
            k++;

        if (n && k == n) return i;
    }
    return -1;
}

/* The songs: the DOS one, or the Amiga one in its place (Amiga music). */
void flow_song_play(u16 ds_song)
{
    if (amiga.music) {
        int s = ds_song == DS_g_songIntro || ds_song == DS_g_songHiScore ? AMIGA_SONG_TESTDRIVE
              : ds_song == DS_g_songCarSel ? AMIGA_SONG_TEST2
              : ds_song == DS_g_songGas ? AMIGA_SONG_TESTGAS : -1;
        if (s >= 0) {
            amiga_song_play(s);
            return;
        }
    }
    snd_play_oneshot(far_rd(DGROUP, ds_song));
}

void flow_song_stop(void)
{
    if (amiga.music) amiga_song_stop();
    snd_stop_oneshot();
}

/* Every timer tick (100 Hz) of a drive with the Amiga's sounds. The tone follows the slewed rpm, as the speaker's
 * does; the rest goes by the simulation's steps, every 8th tick. */
static void drive_sound_tick(void)
{
    static u8 count, grind, held, from_gear;
    static s16 rpm;
    AmigaDriveSound s = {
        .frame = (++count & 7) == 0,
        .mute = DSB(DS_modal_pause) != 0 || !(DSB(DS_snd_flags) & 4),
        .rpm = DSS(DS_rpm_smooth), .mph = (s16)(DSW(DS_g_carSpeedFixed) >> 8), .gear = DSB(DS_gear),
        .pedal = DSC(DS_throttle_in), .skid = DSB(DS_skidding) == 1,
    };
    if (s.frame) {
        /* The Amiga's squeals: the clutch let in with high revs in first (long), and the change from first to
         * second when the revs drop by more than 1600 (short). The DOS game's grinding noise after a change down
         * at too high a speed has no Amiga counterpart: the short one too. */
        u8 g = DSB(DS_grind_timer), h = DSB(DS_fire_held);
        if (g > grind) s.chirp = g >= 0x10 ? AMIGA_CHIRP_LONG : AMIGA_CHIRP_SHORT;
        else if (held && !h && from_gear == 1 && s.gear == 2 && s.pedal >= 0 && rpm - DSS(DS_rpm) > 1600)
            s.chirp = AMIGA_CHIRP_SHORT;
        grind = g;
        held = h;
        if (!h) from_gear = (u8)s.gear;
        rpm = DSS(DS_rpm);
    }
    amiga_drive_sound_tick(&s);
}

/* The start of a drive or of the next life; without the Amiga's samples the speaker keeps playing. */
void flow_drive_sound_start(void)
{
    bool own = engine_voice_drive(flow_car_name(DSS(DS_g_selectedCar)));             /* ENH: the Opel GT's engine */
    timer_set_engine_sound(own ? engine_voice_tick : NULL);
    if (!amiga.engine) return;
    int car = amiga_car_of_dos(DSS(DS_g_selectedCar));
    if (amiga_drive_sound_start(car, own)) timer_set_drive_sound(drive_sound_tick);
}

void flow_drive_sound_stop(void)
{
    timer_set_engine_sound(NULL);                         /* ENH */
    engine_voice_end();
    if (!amiga.engine) return;
    timer_set_drive_sound(NULL);
    amiga_drive_sound_stop();
}

void flow_radar_beep(void)
{
    static u64 last;                                      /* called every frame while the lamp is lit: beep once */
    u64 now = host_time_ns();
    if (now - last > 200000000u) amiga_drive_sound_radar();
    last = now;
}

void flow_ending_song(bool on)
{
    if (!amiga.music) return;
    if (on) amiga_song_play(AMIGA_SONG_ENDSUCCESS);
    else amiga_song_stop();
}

/* run_intro's results: -1 ran to the end (attract: the scores next), 1 Esc (back to DOS?), else a key. */
int flow_amiga_intro(void)
{
    flow_song_play(DS_g_songIntro);
    int r = amiga_intro();
    flow_song_stop();
    kbd_flush();
    return r;
}

/* car_select's results: 0 chosen, -1 the timeout (attract mode, a car is picked), 1 Esc. */
int flow_amiga_car_select(void)
{
    flow_song_play(DS_g_songCarSel);
    int r = amiga_car_select(DSW(DS_demo_mode) != 0);
    flow_song_stop();
    kbd_flush();
    if (r == -2) return 1;                                /* Esc, or the Amiga's Ctrl-R */
    int car = r >= 0 ? dos_car_of(r) : -1;
    if (car < 0) {                                        /* attract mode, or a car the DOS game hasn't */
        car = DSS(DS_g_numCars) > 0 ? crt_rand() % DSS(DS_g_numCars) : 0;
        DSS(DS_g_selectedCar) = (s16)car;
        DSW(DS_g_carAutoSelected) = 1;
        return -1;
    }
    DSS(DS_g_selectedCar) = (s16)car;
    DSW(DS_g_carAutoSelected) = 0;
    return 0;
}

/* play_again_menu's results: 0 the same car, 1 a new one. */
int flow_amiga_play_again(void)
{
    int r = amiga_play_again();
    kbd_flush();
    return r == 1 ? 0 : 1;
}

/* high_scores' results: 0 fire, -1 the timeout (attract mode next). The TestDrive song plays all the while. */
int flow_amiga_high_scores(s32 score)
{
    bool first = DSS(DS_g_selectedCar) < 0 || DSW(DS_demo_mode) != 0;
    int car = first ? 0 : amiga_car_of_dos(DSS(DS_g_selectedCar));
    if (car < 0) return high_scores(score);              /* a car the Amiga game hasn't */
    int now = course_selected();
    if (first) course_select(COURSE_MOUNTAIN);           /* ENH: the tables of all courses, this one first */
    flow_song_play(DS_g_songHiScore);
    int r = amiga_high_scores(first ? 0 : score, car, first);
    course_select(now);
    flow_song_stop();
    kbd_flush();
    return r;
}

int flow_amiga_stage_results(s32 score)
{
    if (!amiga.menu || !amiga_ready())
        return 0;

    int car = amiga_car_of_dos(DSS(DS_g_selectedCar));
    if (car < 0)
        return 0;

    /* The drive fades out while the Amiga's files are loaded; its own picture of the stage would be the start of the
     * mountain road. */
    s16 stage = (s16)(course_translated() ? DSS(DS_g_stage) & 3 : DSS(DS_g_stage));      /* the Amiga has five */
    enh_keep_fade();
    host_present_now();
    amiga_stage_prepare((s16)car, stage);
    while (!enh_keep_dark()) host_pump();
    amiga_stage_results(
        (s16)car,
        DSS(DS_g_avgSpeed),
        DSS(DS_g_stageTime),
        score
    );
    return 1;
}
