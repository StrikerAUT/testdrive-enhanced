/* The sound of an engine, reckoned firing by firing.
 *
 * Every firing sends a blast into its exhaust: a steep front and a fall that is shorter at high revs, with the hiss of the gas on
 * it. A V8 with a cross-plane crankshaft fires every 90 degrees, but not left and right in turn: each side gets its four blasts
 * after 90, 180, 270 and 180 degrees. Each side has an exhaust of its own here, a little longer on the right and further from the
 * listener, and that uneven beat is the burble. The Opel's four cylinders fire evenly into one thin pipe.
 *
 * What one hears is not the pressure in the pipe but its change at the open end: the lowest notes are weak there.
 *
 * A pipe throws part of every blast back, turned over, at its open end; the silencer takes the highs, more so off the gas. At idle
 * no two firings are alike and the revs hunt a little; off the gas at high revs some unburnt charge pops in the exhaust. */
#include "engine_voice.h"

#include <math.h>
#include <string.h>

typedef struct {
    int cylinders;
    const char *side;                 /* the exhaust of each firing in turn */
    float pipe_ms[2];                 /* there and back */
    float back;                       /* how much comes back */
    float fall_deg, fall_ms;          /* the blast's fall: so many degrees, at most so long */
    float open_hz, shut_hz;           /* the silencer with the pedal down and up */
    float body_hz[2], body;           /* the body's hum */
    float rough, hunt;                /* the unevenness at idle */
    float hiss, pops, drive, level;
    float far;                        /* how loud the right side is */
    float bass;                       /* how much of the pressure itself is heard */
    float deeper;                     /* so much lower than its revs make it, 0: as they do */
    float coast;                      /* the strength of a blast off the gas, of 1 */
} Engine;

static const Engine ENGINE[VOICES] = {
    /* Chevrolet 427: hard and loud */
    { 8, "LRRLRLLR", { 7.6f, 8.4f }, .62f, 75, 5.5f, 4200, 1500, { 92, 210 }, 1.6f, .30f, 28, .16f, .05f, 2.8f, .74f, .34f, .30f, 0, .30f },
    /* Plymouth and Dodge 426 Hemi: the deepest, with a wild idle */
    { 8, "LRRLRLLR", { 9.2f, 10.3f }, .66f, 85, 6.5f, 3400, 1300, { 78, 175 }, 2.2f, .42f, 45, .14f, .07f, 3.4f, .80f, .28f, .40f, 0, .30f },
    /* Pontiac 400: soft and round */
    { 8, "LRRLRLLR", { 8.6f, 9.1f }, .55f, 90, 6.5f, 2800, 1100, { 84, 190 }, 1.9f, .24f, 20, .10f, .03f, 3.2f, .84f, .44f, .36f, 0, .30f },
    /* Ford 428: its own firing order, and a dry bark */
    { 8, "RLRRLRLL", { 8.0f, 9.0f }, .64f, 70, 5.0f, 4600, 1600, { 98, 230 }, 1.6f, .32f, 30, .17f, .06f, 3.1f, .78f, .30f, .28f, 0, .30f },
    /* Corvette 427: short pipes along the sides */
    { 8, "LRRLRLLR", { 5.2f, 5.9f }, .58f, 65, 4.5f, 4800, 1900, { 105, 255 }, 1.5f, .34f, 32, .15f, .08f, 3.6f, .80f, .36f, .26f, 0, .30f },
    /* Opel 1.9 litres, four cylinders; lower than at its true pitch, which sounds thin beside the others */
    { 4, "LLLL", { 7.4f, 7.4f }, .54f, 95, 7.0f, 2900, 1700, { 82, 190 }, 1.5f, .18f, 14, .13f, .02f, 2.7f, .74f, 1, .34f, .20f, .66f },
};

static float noise(EngineVoice *v)                         /* -1..1 */
{
    v->seed = v->seed * 1664525u + 1013904223u;
    return (float)(int32_t)v->seed / 2147483648.0f;
}

void engine_voice_start(EngineVoice *v, int kind)
{
    memset(v, 0, sizeof *v);
    v->kind = kind;
    v->rpm = 800;
    v->seed = 20270101u + (uint32_t)kind * 7919u;
}

void engine_voice_render(EngineVoice *v, float rpm, float load, float *out, int n)
{
    const Engine *e = &ENGINE[v->kind];
    const float dt = 1.0f / VOICE_RATE, step = 720.0f / e->cylinders;
    if (rpm < 400) rpm = 400;
    load = load < 0 ? 0 : load > 1 ? 1 : load;

    /* what hardly changes from sample to sample is reckoned once for each 64 */
    for (int done = 0; done < n; done += 64) {
        int part = n - done < 64 ? n - done : 64;
        v->rpm += (rpm - v->rpm) * (1 - expf(-part * dt / .030f));
        v->load += (load - v->load) * (1 - expf(-part * dt / .045f));
        float idle = v->rpm < 900 ? 1 : v->rpm > 2200 ? 0 : (2200 - v->rpm) / 1300;
        v->hunt += (noise(v) * 6 - v->hunt) * part * dt * 7;
        float turns = v->rpm + e->hunt * idle * v->hunt * 2;
        float deg = turns * (1 - e->deeper) * 6 * dt, revs = v->rpm / 6000;
        float fall = e->fall_deg / (turns * 6) * 1000;
        if (fall > e->fall_ms) fall = e->fall_ms;
        float slow = expf(-dt * 1000 / fall), fast = expf(-dt * 1000 / (fall * .07f));
        float blast = e->coast + (1 - e->coast) * v->load + .12f * idle;
        float hz = e->shut_hz + (e->open_hz - e->shut_hz) * v->load + 900 * revs;
        float edge = 1 - expf(-6.2832f * 210 * dt);
        float soft = 1 - expf(-6.2832f * hz * dt);
        float r = .9965f, c[2], b[2];
        for (int k = 0; k < 2; k++) c[k] = 2 * r * cosf(6.2832f * e->body_hz[k] * dt), b[k] = (1 - r) * 2 * sinf(6.2832f * e->body_hz[k] * dt) * e->body;
        int back[2] = { (int)(e->pipe_ms[0] * VOICE_RATE / 1000), (int)(e->pipe_ms[1] * VOICE_RATE / 1000) };
        float quiet = .458f + .54f * e->coast;                       /* .62 for a coast of .30 */
        float level = e->level * (quiet + (1 - quiet) * v->load) * (.80f + .30f * revs);

        for (int i = 0; i < part; i++) {
            v->angle += deg;
            while (v->angle >= (v->next + 1) * step) {
                int side = e->side[v->next] == 'R';
                float a = blast * (1 + (e->rough * (.25f + .75f * idle)) * noise(v)) * (1 + .05f * (float)((v->next * 5) % 4 - 1.5f));
                if (v->load < .15f && v->rpm > 2400 && noise(v) > 1 - 2 * e->pops) a += 1.1f + .5f * noise(v);
                v->slow[side] += a;
                v->fast[side] += a;
                if (++v->next == e->cylinders) { v->next = 0; v->angle -= 720; }
            }
            float sum = 0;
            for (int s = 0; s < 2; s++) {
                v->slow[s] *= slow;
                v->fast[s] *= fast;
                float p = v->slow[s] - v->fast[s];
                v->hiss += (noise(v) - v->hiss) * .45f;
                p *= 1 + e->hiss * v->hiss * 2;
                float came = v->pipe[s][(v->at - back[s]) & 1023];
                v->low[s] += (came - v->low[s]) * .35f;
                p -= e->back * v->low[s];
                v->pipe[s][v->at] = p;
                v->muffled[s] += (p - v->muffled[s]) * soft;
                sum += v->muffled[s] * (s ? e->far : 1);
            }
            v->at = (v->at + 1) & 1023;
            float flat = sum - v->dc_in + .9955f * v->dc_out;      /* the mean pressure is no sound */
            v->dc_in = sum;
            v->dc_out = flat;
            v->edge += (flat - v->edge) * edge;                     /* the change: what is above some 200 Hz */
            flat = (flat - v->edge) * 1.7f + e->bass * flat;
            float hum = 0;
            for (int k = 0; k < 2; k++) {
                float y = b[k] * flat + c[k] * v->body[k][0] - r * r * v->body[k][1];
                v->body[k][1] = v->body[k][0];
                v->body[k][0] = y;
                hum += y * (k ? .6f : 1);
            }
            out[done + i] = tanhf((flat + hum) * e->drive * .5f) * level;
        }
    }
}
