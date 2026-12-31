/* The sound of a crash: see crash_sound.h. */
#include "crash_sound.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "course.h"
#include "td2_files.h"

#define MAX_SECONDS 30                     /* of the player's own */

const char *crash_sound_file;

typedef struct {
    SDL_AudioSpec spec;
    u8 *data;                              /* SDL_free() */
    int bytes;
    bool tried;
} Sound;

static Sound own, mountain, td2;

/* ---- the Amiga's samples: u32 length, u16 rate, signed bytes */

typedef struct { u8 *file; const s8 *pcm; int n, rate; } Sample;

static Sample sample_of(u8 *file, size_t size)
{
    Sample s = { file, NULL, 0, 0 };
    if (!file || size < 8) return s;
    u32 n = (u32)file[0] << 24 | (u32)file[1] << 16 | (u32)file[2] << 8 | file[3];
    s.rate = file[4] << 8 | file[5];
    if (n > size - 6) n = (u32)(size - 6);
    if (s.rate < 1000) return s;
    s.pcm = (const s8 *)file + 6;
    s.n = (int)n;
    return s;
}

static bool load_td2(Sound *out)
{
    for (int place = 0; place < TD2_PLACES && !out->data; place++) {
        size_t size = 0;
        u8 *file = td2_amiga_file(place, "sfx", "crash", &size);
        Sample s = sample_of(file, size);
        if (s.n > 0 && (out->data = SDL_malloc((size_t)s.n))) {
            memcpy(out->data, s.pcm, (size_t)s.n);
            out->bytes = s.n;
            out->spec = (SDL_AudioSpec){ SDL_AUDIO_S8, 1, s.rate };
        }
        free(s.file);
    }
    return out->data != NULL;
}

/* ---- a crash of our own */

#define MIX_RATE 22050
#define MIX_LEN  (2 * MIX_RATE)

static u32 dice;
static double chance(void)                 /* 0..1, the same ones every time */
{
    dice ^= dice << 13;
    dice ^= dice >> 17;
    dice ^= dice << 5;
    return dice / 4294967296.0;
}

typedef struct { double b0, a1, a2, x1, x2, y1, y2; } Band;      /* a band-pass filter */

static Band band(double hz, double q)
{
    double w = 2 * SDL_PI_D * hz / MIX_RATE, al = SDL_sin(w) / (2 * q), a0 = 1 + al;
    return (Band){ al / a0, -2 * SDL_cos(w) / a0, (1 - al) / a0, 0, 0, 0, 0 };
}

static double filter(Band *b, double x)
{
    double y = b->b0 * (x - b->x2) - b->a1 * b->y1 - b->a2 * b->y2;
    b->x2 = b->x1; b->x1 = x;
    b->y2 = b->y1; b->y1 = y;
    return y;
}

/* A tone that dies away. */
static void ring(float *mix, double at, double hz, double fall, double seconds, double volume)
{
    double phase = 0;
    for (int i = (int)(at * MIX_RATE), k = 0; i < MIX_LEN && k < 7 * seconds * MIX_RATE; i++, k++) {
        double t = (double)k / MIX_RATE;
        phase += 2 * SDL_PI_D * hz * SDL_exp(-fall * t) / MIX_RATE;
        mix[i] += (float)(volume * SDL_sin(phase) * SDL_exp(-t / seconds) * SDL_min(1.0, k / 20.0));
    }
}

/* The car hits, folds up, hits a second time and comes to rest in its splinters. */
static bool load_mountain(Sound *out)
{
    static const struct { double at, hold, fade, volume; } HIT[] = {   /* seconds */
        { 0.00, 0.26, 0.20, 1.00 }, { 0.28, 0.10, 0.09, 0.62 }, { 0.44, 0.10, 0.09, 0.72 },
        { 0.70, 0.10, 0.20, 1.00 }, { 1.02, 0.12, 0.13, 0.62 }, { 1.20, 0.05, 0.17, 0.40 },
        { 1.62, 0.02, 0.05, 0.16 }, { 1.86, 0.01, 0.04, 0.12 },
    };
    static const struct { double hz, q, volume; } CRUNCH[] = {         /* sheet metal and what breaks in it */
        { 170, 1.3, 1.0 }, { 360, 1.5, 3.1 }, { 720, 1.5, 2.1 }, { 1450, 1.5, 1.05 }, { 2650, 1.7, 1.8 },
    };
    static const double METAL[] = { 283, 447, 611, 905, 1370, 2210 };
    float *mix = calloc(MIX_LEN, sizeof *mix);
    s16 *pcm = mix ? SDL_malloc(MIX_LEN * sizeof *pcm) : NULL;
    if (!pcm) { free(mix); return false; }
    dice = 0x7D1988u;

    for (int b = 0; b < (int)SDL_arraysize(CRUNCH); b++) {
        Band f = band(CRUNCH[b].hz, CRUNCH[b].q);
        double fold = 0.6, to = 0.6;                       /* the metal gives way in jerks */
        int next = 0;
        for (int i = 0; i < MIX_LEN; i++) {
            double t = (double)i / MIX_RATE, loud = 0;
            for (int h = 0; h < (int)SDL_arraysize(HIT); h++) {
                double d = t - HIT[h].at;
                if (d < 0) continue;
                double v = HIT[h].volume * SDL_min(1.0, d / 0.004) * (d < HIT[h].hold ? 1 : SDL_exp(-(d - HIT[h].hold) / HIT[h].fade));
                loud = SDL_max(loud, v);
            }
            if (i >= next) {
                to = 0.25 + 1.1 * chance() * chance() + 0.25 * chance();
                next = i + (int)(MIX_RATE * (0.006 + 0.028 * chance()));
            }
            fold += (to - fold) * 0.02;
            mix[i] += (float)(CRUNCH[b].volume * loud * fold * filter(&f, 2 * chance() - 1));
        }
    }
    for (int h = 0; h < 6; h++) {
        ring(mix, HIT[h].at, 115, 6, 0.05, 0.22 * HIT[h].volume);                          /* the blow itself */
        for (int m = 0; m < (int)SDL_arraysize(METAL); m++)
            ring(mix, HIT[h].at + 0.012 * chance(), METAL[m] * (0.94 + 0.12 * chance()), 0.25, 0.05 + 0.09 * chance(),
                 HIT[h].volume * (0.05 + 0.09 * chance()));
    }
    for (int g = 0; g < 90; g++) {                         /* glass */
        double t = 0.03 + 1.85 * SDL_pow(chance(), 1.3);
        ring(mix, t, 1700 + 2200 * chance(), 0, 0.008 + 0.03 * chance(), (0.03 + 0.09 * chance()) * (t < 1.2 ? 1 : 0.45));
    }
    double dull[3] = { 0, 0, 0 };                          /* little above 4 kHz, as in a sample of its time */
    for (int i = 0; i < MIX_LEN; i++) {
        double in = mix[i];
        for (int k = 0; k < 3; k++) in = dull[k] += 0.66 * (in - dull[k]);
        double v = 1.35 * in, end = SDL_min(1.0, (MIX_LEN - i) / (0.05 * MIX_RATE));
        pcm[i] = (s16)(31000 * end * v / SDL_sqrt(1 + v * v));        /* bent, not cut off */
    }
    free(mix);
    out->data = (u8 *)pcm;
    out->bytes = MIX_LEN * (int)sizeof *pcm;
    out->spec = (SDL_AudioSpec){ SDL_AUDIO_S16, 1, MIX_RATE };
    return true;
}

/* ---- the player's own */

static bool load_wav(Sound *out, const char *path)
{
    Uint32 bytes = 0;
    if (!SDL_LoadWAV(path, &out->spec, &out->data, &bytes)) return false;
    int frame = SDL_AUDIO_FRAMESIZE(out->spec), most = MAX_SECONDS * out->spec.freq * frame;
    out->bytes = bytes > (Uint32)most ? most : (int)bytes;
    return true;
}

#ifdef _WIN32
/* Media Foundation, a part of Windows, reads MP3 (and what else Windows knows). Loaded when it is needed: the "N"
 * editions of Windows don't have it. */
#define COBJMACROS
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>

static bool load_mp3(Sound *out, const char *path)
{
    typedef HRESULT(WINAPI * Startup)(ULONG, DWORD);
    typedef HRESULT(WINAPI * Shutdown)(void);
    typedef HRESULT(WINAPI * MakeType)(IMFMediaType **);
    typedef HRESULT(WINAPI * MakeReader)(LPCWSTR, IMFAttributes *, IMFSourceReader **);
    HMODULE plat = LoadLibraryW(L"mfplat.dll"), rw = LoadLibraryW(L"mfreadwrite.dll");
    Startup startup = plat ? (Startup)(void *)GetProcAddress(plat, "MFStartup") : NULL;
    Shutdown shut = plat ? (Shutdown)(void *)GetProcAddress(plat, "MFShutdown") : NULL;
    MakeType make_type = plat ? (MakeType)(void *)GetProcAddress(plat, "MFCreateMediaType") : NULL;
    MakeReader make_reader = rw ? (MakeReader)(void *)GetProcAddress(rw, "MFCreateSourceReaderFromURL") : NULL;
    if (!startup || !shut || !make_type || !make_reader) return SDL_SetError("this Windows has no Media Foundation");

    const DWORD AUDIO = (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, ALL = (DWORD)MF_SOURCE_READER_ALL_STREAMS;
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    IMFSourceReader *reader = NULL;
    IMFMediaType *want = NULL, *got = NULL;
    UINT32 rate = 0, channels = 0;
    size_t used = 0, room = 0, most = 0;
    WCHAR *wide = (WCHAR *)SDL_iconv_string("UTF-16LE", "UTF-8", path, strlen(path) + 1);
    HRESULT r = startup(MF_VERSION, MFSTARTUP_LITE);
    bool started = SUCCEEDED(r);
    if (SUCCEEDED(r)) r = wide ? make_reader(wide, NULL, &reader) : E_FAIL;
    if (SUCCEEDED(r)) r = make_type(&want);
    if (SUCCEEDED(r)) r = IMFMediaType_SetGUID(want, &MF_MT_MAJOR_TYPE, &MFMediaType_Audio);
    if (SUCCEEDED(r)) r = IMFMediaType_SetGUID(want, &MF_MT_SUBTYPE, &MFAudioFormat_PCM);
    if (SUCCEEDED(r)) r = IMFMediaType_SetUINT32(want, &MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
    if (SUCCEEDED(r)) r = IMFSourceReader_SetStreamSelection(reader, ALL, FALSE);
    if (SUCCEEDED(r)) r = IMFSourceReader_SetStreamSelection(reader, AUDIO, TRUE);
    if (SUCCEEDED(r)) r = IMFSourceReader_SetCurrentMediaType(reader, AUDIO, NULL, want);
    if (SUCCEEDED(r)) r = IMFSourceReader_GetCurrentMediaType(reader, AUDIO, &got);
    if (SUCCEEDED(r)) r = IMFMediaType_GetUINT32(got, &MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate);
    if (SUCCEEDED(r)) r = IMFMediaType_GetUINT32(got, &MF_MT_AUDIO_NUM_CHANNELS, &channels);
    if (SUCCEEDED(r)) most = (size_t)MAX_SECONDS * rate * channels * 2;
    while (SUCCEEDED(r) && used < most) {
        IMFSample *sample = NULL;
        IMFMediaBuffer *buffer = NULL;
        DWORD flags = 0, n = 0;
        BYTE *p = NULL;
        r = IMFSourceReader_ReadSample(reader, AUDIO, 0, NULL, &flags, NULL, &sample);
        if (SUCCEEDED(r) && sample && SUCCEEDED(r = IMFSample_ConvertToContiguousBuffer(sample, &buffer)) &&
            SUCCEEDED(r = IMFMediaBuffer_Lock(buffer, &p, NULL, &n))) {
            if (n > most - used) n = (DWORD)(most - used);
            if (used + n > room) {
                size_t bigger = 2 * room + n;
                u8 *more = SDL_realloc(out->data, bigger);
                if (more) { out->data = more; room = bigger; } else { r = E_OUTOFMEMORY; n = 0; }
            }
            if (n) memcpy(out->data + used, p, n);
            used += n;
            IMFMediaBuffer_Unlock(buffer);
        }
        if (buffer) IMFMediaBuffer_Release(buffer);
        if (sample) IMFSample_Release(sample);
        if (flags & (MF_SOURCE_READERF_ENDOFSTREAM | MF_SOURCE_READERF_ERROR)) break;
    }
    if (got) IMFMediaType_Release(got);
    if (want) IMFMediaType_Release(want);
    if (reader) IMFSourceReader_Release(reader);
    if (started) shut();
    if (SUCCEEDED(com)) CoUninitialize();
    SDL_free(wide);
    if (FAILED(r) || !used) {
        SDL_free(out->data);
        out->data = NULL;
        return SDL_SetError("Windows can't read it (0x%08lX)", (unsigned long)r);
    }
    out->bytes = (int)used;
    out->spec = (SDL_AudioSpec){ SDL_AUDIO_S16LE, (int)channels, (int)rate };
    return true;
}
#else
static bool load_mp3(Sound *out, const char *path)
{
    (void)out;
    (void)path;
    return SDL_SetError("only WAV files can be read here");
}
#endif

/* The path in UTF-8, as SDL wants it: on Windows the command line is in the code page of the system. */
static char *own_path(void)
{
#ifdef _WIN32
    WCHAR wide[1024];
    char utf8[3072];
    if (!SDL_GetPathInfo(crash_sound_file, NULL) && MultiByteToWideChar(CP_ACP, 0, crash_sound_file, -1, wide, 1024) &&
        WideCharToMultiByte(CP_UTF8, 0, wide, -1, utf8, sizeof utf8, NULL, NULL)) return SDL_strdup(utf8);
#endif
    return SDL_strdup(crash_sound_file);
}

static bool load_own(Sound *out)
{
    char *path = own_path();
    bool ok = path && (load_wav(out, path) || load_mp3(out, path));
    if (!ok) fprintf(stderr, "crash sound %s: %s\n", crash_sound_file, SDL_GetError());
    SDL_free(path);
    return ok;
}

/* ---- */

static const Sound *ready(Sound *s, bool (*load)(Sound *))
{
    if (!s->tried) load(s);
    s->tried = true;
    return s->data ? s : NULL;
}

static const Sound *sound(void)
{
    const Sound *s = crash_sound_file && *crash_sound_file ? ready(&own, load_own) : NULL;
    if (!s && course_translated()) s = ready(&td2, load_td2);
    return s ? s : ready(&mountain, load_mountain);
}

void crash_sound_prepare(void) { sound(); }

void crash_sound_play(void)
{
    static SDL_AudioStream *stream;
    const Sound *s = sound();
    if (!s) return;
    if (!stream) {
        stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &s->spec, NULL, NULL);
        if (!stream) { fprintf(stderr, "crash sound: no audio: %s\n", SDL_GetError()); return; }
        SDL_ResumeAudioStreamDevice(stream);
    }
    SDL_ClearAudioStream(stream);
    SDL_SetAudioStreamFormat(stream, &s->spec, NULL);
    SDL_PutAudioStreamData(stream, s->data, s->bytes);
    SDL_FlushAudioStream(stream);
}
