#pragma once
/* The sound of a four-stroke engine, reckoned from its firings, at any revs: the V8s of the Muscle Cars and the four
 * cylinders of the Opel GT. Nothing is recorded; see engine_voice.c. */
#include <stdint.h>

#define VOICE_RATE 44100

enum { VOICE_CAMARO, VOICE_DAYTONA, VOICE_GTO, VOICE_GT500, VOICE_STINGRAY, VOICE_OPEL, VOICES };

typedef struct {
    int kind;
    double angle;                     /* of the crankshaft, 0..720 degrees */
    float rpm, load, hunt;            /* smoothed: what the revs and the pedal are on their way to */
    int next;                         /* the firing to come */
    uint32_t seed;
    float slow[2], fast[2], low[2], muffled[2], hiss, dc_in, dc_out, edge;
    float body[2][2];                 /* two resonances of the car's body */
    float pipe[2][1024];
    int at;
} EngineVoice;

void engine_voice_start(EngineVoice *v, int kind);
/* n samples at these revs; load: 0 off the gas .. 1 full throttle. Out: -1..1. */
void engine_voice_render(EngineVoice *v, float rpm, float load, float *out, int n);
