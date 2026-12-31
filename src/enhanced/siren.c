/* ENH: the police car's siren. In the countries of the European Challenge (police.h) it is the one of the late 1980s:
 * mostly horns with two notes. Everywhere else it is an American electronic siren, "wail" (a slow rise and fall) while it follows,
 * "yelp" (a fast one) while it passes the player and brings them to a stop, silent once they have stopped. Its
 * volume follows the distance. It has an audio stream of its own, mixed by SDL with the game's; the samples are made
 * on SDL's audio thread, which only reads the atomics below. */
#include <SDL3/SDL.h>

#include <math.h>
#include <stdio.h>

#include "../game/game.h"
#include "police.h"
#include "siren.h"

#define RATE       44100
#define PEAK       13000.0                     /* of 32767, right beside the car */
#define LOW_HZ     650.0
#define HIGH_HZ    1450.0
#define WAIL_S     4.2                         /* seconds a sweep up and down takes */
#define YELP_S     0.34
#define STALE_MS   300                         /* silent if the game hasn't called for so long */

/* Two notes in turn, or, with low_s = 0, sweeps between them: wail_s seconds, yelp_s when it is close. */
typedef struct { double low, high, low_s, high_s, wail_s, yelp_s; bool high_first, horn; } Sound;
static const Sound SOUND[POLICE_COUNTRIES] = {
    [POLICE_US] = { .low = LOW_HZ, .high = HIGH_HZ, .wail_s = WAIL_S, .yelp_s = YELP_S },
    [POLICE_NL] = { 375, 500, 0.50, 0.50, 0, 0, true, true },
    [POLICE_DE] = { 435, 580, 0.72, 0.72, 0, 0, false, true },            /* the Martinshorn, a fourth: a' and d'' */
    [POLICE_CH] = { 415, 554, 0.62, 0.62, 0, 0, true, true },             /* a fourth as well, by law: g sharp and c sharp */
    [POLICE_IT] = { 392, 660, 0.36, 0.36, 0, 0, true, false },
    [POLICE_FR] = { 435, 732, 0.55, 0.55, 0, 0, false, false },           /* the Gendarmerie's; the Police had 435 and 580 */
    [POLICE_ES] = { .low = 520, .high = 1180, .wail_s = 2.6, .yelp_s = 0.42 },
};

bool siren_enabled = true;

static SDL_AudioStream *stream;
static bool tried;
static SDL_AtomicInt want_level;               /* 0..1000 */
static SDL_AtomicInt want_yelp;
static SDL_AtomicInt want_country;
static SDL_AtomicInt last_call_ms;

static void SDLCALL make_samples(void *user, SDL_AudioStream *s, int additional, int total)
{
    (void)user; (void)total;
    static double phase, sweep, level, note;
    const Sound *snd = &SOUND[SDL_GetAtomicInt(&want_country)];
    double target = SDL_GetAtomicInt(&want_level) / 1000.0;
    if ((int)SDL_GetTicks() - SDL_GetAtomicInt(&last_call_ms) > STALE_MS) target = 0;
    double sweep_step = 1.0 / (RATE * (snd->low_s > 0 ? snd->low_s + snd->high_s
                                                  : SDL_GetAtomicInt(&want_yelp) ? snd->yelp_s : snd->wail_s));
    Sint16 buf[512];
    for (int left = additional / (int)sizeof *buf; left > 0; ) {
        int n = left < (int)SDL_arraysize(buf) ? left : (int)SDL_arraysize(buf);
        for (int i = 0; i < n; i++) {
            level += (target - level) * (1.0 / (0.12 * RATE));                /* no clicks */
            if (target == 0 && level < 0.0005) { level = 0; sweep = 0; note = snd->high_first; buf[i] = 0; continue; }
            sweep += sweep_step;
            if (sweep >= 1) sweep -= 1;
            double up = sweep < 0.4 ? sweep / 0.4 : (1 - sweep) / 0.6;        /* rises faster than it falls */
            if (snd->low_s > 0) {                                             /* two notes: a short glide between them */
                double first = (snd->high_first ? snd->high_s : snd->low_s) / (snd->low_s + snd->high_s);
                double want = (sweep < first) == snd->high_first;
                note += (want - note) * (1.0 / (0.006 * RATE));
                up = note;
            }
            phase += snd->low * pow(snd->high / snd->low, up) / RATE;
            if (phase >= 1) phase -= 1;
            double w = 2 * SDL_PI_D * phase;                                  /* a horn: strong overtones */
            double v = sin(w) + 0.45 * sin(2 * w) + 0.35 * sin(3 * w) + 0.12 * sin(5 * w);
            if (snd->horn)                                                    /* a trumpet with compressed air: brassier */
                v = 0.8 * sin(w) + 0.7 * sin(2 * w) + 0.5 * sin(3 * w) + 0.32 * sin(4 * w) + 0.22 * sin(5 * w) + 0.12 * sin(7 * w);
            buf[i] = (Sint16)(v / (snd->horn ? 2.1 : 1.5) * PEAK * level);
        }
        SDL_PutAudioStreamData(s, buf, n * (int)sizeof *buf);
        left -= n;
    }
}

void siren_update(void)
{
    if (!siren_enabled) return;
    if (!tried) {                              /* here and not at the first chase, where it could hold up a frame */
        tried = true;
        SDL_AudioSpec spec = { SDL_AUDIO_S16, 1, RATE };
        stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, make_samples, NULL);
        if (stream) SDL_ResumeAudioStreamDevice(stream);
        else fprintf(stderr, "siren: no audio: %s\n", SDL_GetError());
    }
    if (!stream) return;
    int state = DSB(DS_cop_state), level = 0;
    /* 1 follows, 2 passes a car, 3 passes the player, 4 and 5 lead to a stop; the game's Ctrl-Q is bit 2 of the flags */
    if (state >= 1 && state <= 5 && (DSB(DS_snd_flags) & 4)) {
        int d = abs((s16)(u16)(DSW(DS_cop_pos) - DSW(DS_road_pos)));          /* road units: 20 or 10 at the start */
        level = (int)(1000 / (1 + d / 7.0));
    }
    SDL_SetAtomicInt(&want_country, police_country());
    SDL_SetAtomicInt(&want_yelp, state >= 3 && state <= 5);
    SDL_SetAtomicInt(&want_level, level);
    SDL_SetAtomicInt(&last_call_ms, (int)SDL_GetTicks());
}
