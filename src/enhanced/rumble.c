/* ENH: a quiet "dug-dug-dug" from the tyres when the car is on the gravel beside the road, as a warning just before it
 * hits the rock face or goes over the edge; and a thump per axle for the small things on the road. Like the siren it has an audio stream of its own, mixed by SDL with the
 * game's; the samples are made on SDL's audio thread, which only reads the atomics below. */
#include <SDL3/SDL.h>

#include <math.h>
#include <stdio.h>

#include "../game/game.h"
#include "../game/sim_amiga.h"
#include "rumble.h"

#define RATE       44100
#define PEAK       9000.0                      /* of 32767, right at the edge */
#define EDGE_LEFT  0x264                       /* car_x where sim.c ends the drive: over the drop, */
#define EDGE_RIGHT 0x236                       /* and into the rock (further out on the Amiga's wide roads) */
#define GRAVEL     130                         /* car_x units before that: the wheels leave the tarmac */
#define STALE_MS   300                         /* silent if the game hasn't called for so long */

/* The things on the road: where they pass under the car, in X units (car_x / 8, about 19 to a metre) from the driver's
 * eye, which is left of the car's middle; half the width of the thing is included. */
#define UNDER_LEFT  (-15.0)
#define UNDER_RIGHT 29.0
#define ROAD_HW     67.5                       /* as in enhanced.c */
#define WHEELBASE   2.6                        /* m */
#define THUMP_PEAK  15000.0

bool rumble_enabled = true;

static SDL_AudioStream *stream;
static bool tried;
static SDL_AtomicInt want_level;               /* 0..1000 */
static SDL_AtomicInt want_beats;               /* thumps per 100 s */
static SDL_AtomicInt last_call_ms;
static SDL_AtomicInt thumps;                   /* how many so far: a change starts one */
static SDL_AtomicInt thump_force;              /* 0..1000 */
static SDL_AtomicInt thump_hz;
static SDL_AtomicInt thump_gap_ms;             /* from the front to the rear axle */

static double noise(void)                      /* -1..1; the game's own random numbers are left alone */
{
    static Uint32 x = 0x2545F491;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return x / 2147483648.0 - 1;
}

/* The next sample of the thump, about -1..1. */
static double thump(void)
{
    static int seen;
    static double at = 1, force, hz, gap, phase, low;
    int now = SDL_GetAtomicInt(&thumps);
    if (now != seen) {
        seen = now;
        at = phase = 0;
        force = SDL_GetAtomicInt(&thump_force) / 1000.0;
        hz = SDL_GetAtomicInt(&thump_hz);
        gap = SDL_GetAtomicInt(&thump_gap_ms) / 1000.0;
    }
    if (at >= 1) return 0;
    double t = at, f = force;
    if (t >= gap) {                                                           /* the rear axle, a little weaker */
        if (t - gap < 1.0 / RATE) phase = 0;
        t -= gap;
        f *= 0.75;
    }
    at += 1.0 / RATE;
    phase += hz * (1 + 0.9 * exp(-t / 0.02)) / RATE;
    double w = 2 * SDL_PI_D * phase;
    low += (noise() - low) * 0.06;                                            /* a dull knock with it */
    double v = sin(w) + 0.5 * sin(2 * w) + 0.22 * sin(3 * w) + 3.0 * low * exp(-t / 0.02);
    return f * v / (1 + 0.35 * fabs(v)) * (1 - exp(-t / 0.002)) * exp(-t / 0.055);
}

static void SDLCALL make_samples(void *user, SDL_AudioStream *s, int additional, int total)
{
    (void)user; (void)total;
    static double level, beat = 1, step, phase, t, strength, low;
    static bool second;
    double target = SDL_GetAtomicInt(&want_level) / 1000.0;
    if ((int)SDL_GetTicks() - SDL_GetAtomicInt(&last_call_ms) > STALE_MS) target = 0;
    double beats = SDL_GetAtomicInt(&want_beats) / 100.0;
    Sint16 buf[512];
    for (int left = additional / (int)sizeof *buf; left > 0; ) {
        int n = left < (int)SDL_arraysize(buf) ? left : (int)SDL_arraysize(buf);
        for (int i = 0; i < n; i++) {
            double hit1 = thump() * THUMP_PEAK;
            level += (target - level) * (1.0 / (0.05 * RATE));                /* no clicks */
            if (target == 0 && level < 0.0005) { level = 0; beat = 1; buf[i] = (Sint16)hit1; continue; }
            if (beat >= 1) {                                                  /* the next stone: uneven in time and weight */
                beat = 0;
                second = !second;
                strength = (second ? 0.7 : 1.0) * (1 + 0.18 * noise());
                step = beats / RATE * (1 + 0.12 * noise());
                phase = t = 0;
            }
            beat += step;
            t += 1.0 / RATE;
            phase += (80 + 80 * exp(-t / 0.018)) / RATE;                      /* a dull thump that drops in pitch */
            double w = 2 * SDL_PI_D * phase, hit = (1 - exp(-t / 0.0015)) * exp(-t / 0.026) * strength;
            low += (noise() - low) * 0.09;                                    /* and the gravel, about 650 Hz and below */
            double v = hit * (sin(w) + 0.6 * sin(2 * w) + 0.3 * sin(3 * w)) + low * (0.25 + 1.3 * hit);
            v = v / (1 + 0.35 * fabs(v));
            buf[i] = (Sint16)SDL_clamp(v * PEAK * level + hit1, -32000, 32000);
        }
        SDL_PutAudioStreamData(s, buf, n * (int)sizeof *buf);
        left -= n;
    }
}

/* One of the small things on the road goes under the car? The simulation keeps one at a time (sim.c, 0x476D). */
static void thing_update(int mph, bool heard)
{
    static const struct { int force, hz; } KIND[4] = { { 1000, 78 }, { 850, 92 }, { 700, 70 }, { 800, 62 } };
    static u16 pos, what, done;                /* the simulation may have dropped it by the frame it is reached */
    if (DSW(DS_hazard) == 0) {
        done = 0;
    } else if (DSW(DS_hazard) != done) {       /* or keep it a little longer: once is enough */
        pos = DSW(DS_hazard);
        what = DSW(DS_hazard + 6);             /* kind * 16, the quarter of the right half in the high byte */
    }
    if (pos == 0) return;
    int past = (s16)(u16)(DSW(DS_road_pos) + 1 - pos);                        /* the front wheels are a unit ahead */
    if (past < 0) return;
    done = pos;
    pos = 0;
    if (past > 40 || !heard || mph == 0) return;                              /* another stage or life */
    double x = DSS(DS_car_x) / 8.0 + ROAD_HW / 4 * (0.5 + (what >> 8));
    if (x < UNDER_LEFT || x > UNDER_RIGHT) return;
    int k = what >> 4 & 3, gap = (int)(WHEELBASE * 1000 / (mph * 0.447));
    SDL_SetAtomicInt(&thump_force, KIND[k].force * (mph >= 60 ? 100 : 55 + mph * 3 / 4) / 100);
    SDL_SetAtomicInt(&thump_hz, KIND[k].hz);
    SDL_SetAtomicInt(&thump_gap_ms, SDL_clamp(gap, 45, 400));
    SDL_AddAtomicInt(&thumps, 1);
}

void rumble_update(void)
{
    if (!rumble_enabled) return;
    if (!tried) {                              /* here and not at the first gravel, where it could hold up a frame */
        tried = true;
        SDL_AudioSpec spec = { SDL_AUDIO_S16, 1, RATE };
        stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, make_samples, NULL);
        if (stream) SDL_ResumeAudioStreamDevice(stream);
        else fprintf(stderr, "rumble: no audio: %s\n", SDL_GetError());
    }
    if (!stream) return;
    int x = DSS(DS_car_x), mph = DSW(DS_g_carSpeedFixed) >> 8, level = 0;
    int room = x > 0 ? EDGE_LEFT - x : EDGE_RIGHT + sim_amiga_extra_right() + x;
    bool heard = DSB(DS_g_stageEvent) == 0 && (DSB(DS_snd_flags) & 4);
    thing_update(mph, heard);
    /* not standing, not after a crash or in the stage's end; the game's Ctrl-Q is bit 2 of the flags */
    if (room < GRAVEL && mph > 0 && heard) {
        int in = room < 0 ? GRAVEL : GRAVEL - room;
        level = 300 + 700 * in / GRAVEL;
        if (mph < 20) level = level * mph / 20;
    }
    int beats = 500 + 8 * mph;                                                /* 60 mph: 9.8 a second */
    SDL_SetAtomicInt(&want_beats, beats > 1300 ? 1300 : beats);
    SDL_SetAtomicInt(&want_level, level);
    SDL_SetAtomicInt(&last_call_ms, (int)SDL_GetTicks());
}
