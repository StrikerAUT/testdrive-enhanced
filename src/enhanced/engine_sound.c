/* ENH: the sound of the Opel GT while driving (engine_voice.c). It follows the revs the speaker's tone follows and the gas
 * pedal. Like the siren it has an audio stream of its own, mixed by SDL with the game's; the samples are made on SDL's audio
 * thread, which only reads the atomics below. */
#include <SDL3/SDL.h>

#include <stdio.h>

#include "../game/game.h"
#include "../own_cars.h"
#include "engine_sound.h"
#include "engine_voice.h"

#define PEAK       17000.0f                    /* of 32767 */
#define IDLE_RPM   800
#define STALE_MS   300                         /* silent if the game hasn't called for so long */

bool engine_sound_enabled = true;

static SDL_AudioStream *stream;
static bool tried, on;
static SDL_AtomicInt want_on, want_rpm, want_gas, last_call_ms;

static void SDLCALL make_samples(void *user, SDL_AudioStream *s, int additional, int total)
{
    (void)user; (void)total;
    static EngineVoice voice;
    static float level;
    float out[256];
    Sint16 buf[256];
    bool stale = (int)SDL_GetTicks() - SDL_GetAtomicInt(&last_call_ms) > STALE_MS;
    float target = SDL_GetAtomicInt(&want_on) && !stale ? 1 : 0;
    for (int left = additional / (int)sizeof *buf; left > 0; ) {
        int n = left < (int)SDL_arraysize(buf) ? left : (int)SDL_arraysize(buf);
        if (target == 0 && level < .001f) {
            level = 0;
            SDL_memset(buf, 0, sizeof buf);
        } else {
            if (level == 0) engine_voice_start(&voice, VOICE_OPEL);
            engine_voice_render(&voice, (float)SDL_GetAtomicInt(&want_rpm), (float)SDL_GetAtomicInt(&want_gas), out, n);
            for (int i = 0; i < n; i++) {
                level += (target - level) * (1.0f / (.05f * VOICE_RATE));          /* no clicks */
                buf[i] = (Sint16)(out[i] * level * PEAK);
            }
        }
        SDL_PutAudioStreamData(s, buf, n * (int)sizeof *buf);
        left -= n;
    }
}

bool engine_voice_drive(const char *car)
{
    on = false;
    if (!engine_sound_enabled || !car || own_car_index(car) != OWN_OPEL_GT) return false;
    if (!tried) {
        tried = true;
        SDL_AudioSpec spec = { SDL_AUDIO_S16, 1, VOICE_RATE };
        stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, make_samples, NULL);
        if (stream) SDL_ResumeAudioStreamDevice(stream);
        else fprintf(stderr, "engine sound: no audio: %s\n", SDL_GetError());
    }
    return on = stream != NULL;
}

void engine_voice_tick(void)
{
    if (!on) return;
    int rpm = DSS(DS_rpm_smooth);
    SDL_SetAtomicInt(&want_rpm, rpm < IDLE_RPM ? IDLE_RPM : rpm);
    SDL_SetAtomicInt(&want_gas, DSC(DS_throttle_in) > 0);
    SDL_SetAtomicInt(&want_on, DSB(DS_modal_pause) == 0 && (DSB(DS_snd_flags) & 4) != 0);      /* the pause and Ctrl-Q */
    SDL_SetAtomicInt(&last_call_ms, (int)SDL_GetTicks());
}

void engine_voice_end(void)
{
    on = false;
    SDL_SetAtomicInt(&want_on, 0);
}
