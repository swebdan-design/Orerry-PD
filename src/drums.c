/*
 * ORRERY -- by Synth Centric
 * DRUMS: six 808-style drums, synthesised at boot.
 *   KICK   a sine falling from about 170 Hz to 50 Hz, long decay
 *   SNARE  two detuned tones and filtered noise
 *   CLAP   three quick noise bursts, then a tail, band-limited
 *   HAT    six square waves at inharmonic ratios, high-passed, short
 *   OPEN   the same metal, long
 *   TOM    a low sine with a little pitch drop
 */
#include <math.h>
#include <string.h>
#include "drums.h"

const char *const drum_names[DR_COUNT] = { "KICK", "SNARE", "CLAP", "HAT", "OPEN", "TOM" };
const char *const drum_preset_names[DR_PRESETS] = { "EMPTY", "PULSE", "DRIFT", "BROKEN", "HALF TIME", "SPARSE" };

/* 0 off, 1 on, 2 accent */
const uint8_t drum_presets[DR_PRESETS][DR_COUNT][DR_STEPS] = {
    { { 0 } },
    {   /* PULSE: four on the floor, offbeat hats */
        { 2,0,0,0, 1,0,0,0, 2,0,0,0, 1,0,0,0 },
        { 0 },
        { 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0 },
        { 0,0,2,0, 0,0,2,0, 0,0,2,0, 0,0,2,0 },
        { 0 },
        { 0 } },
    {   /* DRIFT: a slow, swaying groove */
        { 2,0,0,0, 0,0,0,0, 0,0,1,0, 0,0,0,0 },
        { 0,0,0,0, 2,0,0,0, 0,0,0,0, 2,0,0,0 },
        { 0 },
        { 2,0,1,0, 2,0,1,0, 2,0,1,0, 2,0,1,1 },
        { 0 },
        { 0 } },
    {   /* BROKEN: kicks off the grid, clap on the backbeat */
        { 2,0,0,1, 0,0,0,0, 0,0,2,0, 0,0,0,0 },
        { 0,0,0,0, 2,0,0,0, 0,0,0,0, 2,0,0,1 },
        { 0,0,0,0, 0,0,0,0, 0,0,0,0, 2,0,0,0 },
        { 1,1,2,1, 1,1,2,1, 1,1,2,1, 1,1,0,0 },
        { 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,2,0 },
        { 0 } },
    {   /* HALF TIME: one snare a bar, toms to turn it round */
        { 2,0,0,0, 0,0,0,1, 0,0,0,0, 0,0,0,0 },
        { 0,0,0,0, 0,0,0,0, 2,0,0,0, 0,0,0,0 },
        { 0 },
        { 2,0,1,0, 1,0,1,0, 2,0,1,0, 1,0,0,0 },
        { 0 },
        { 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,2,1 } },
    {   /* SPARSE: a kick, a tom, an open hat now and then */
        { 2,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0 },
        { 0 },
        { 0 },
        { 0 },
        { 0,0,0,0, 1,0,0,0, 0,0,0,0, 2,0,0,0 },
        { 0,0,0,0, 0,0,1,0, 0,0,0,1, 0,0,0,0 } },
};

#define KICK_N  (ORR_SR * 6 / 10)
#define SNARE_N (ORR_SR * 3 / 10)
#define CLAP_N  (ORR_SR * 35 / 100)
#define HAT_N   (ORR_SR * 12 / 100)
#define OPEN_N  (ORR_SR * 6 / 10)
#define TOM_N   (ORR_SR * 5 / 10)
static int16_t s_kick[KICK_N], s_snare[SNARE_N], s_clap[CLAP_N], s_hat[HAT_N], s_open[OPEN_N], s_tom[TOM_N];
static int16_t *const smp[DR_COUNT] = { s_kick, s_snare, s_clap, s_hat, s_open, s_tom };
static const int smp_n[DR_COUNT] = { KICK_N, SNARE_N, CLAP_N, HAT_N, OPEN_N, TOM_N };
static const float dr_gain[DR_COUNT] = { 0.55f, 0.32f, 0.30f, 0.16f, 0.15f, 0.36f };
static const float dr_pan[DR_COUNT] = { 0.0f, 0.05f, -0.1f, 0.3f, 0.3f, -0.25f };
static const float dr_send[DR_COUNT] = { 0.05f, 0.25f, 0.35f, 0.1f, 0.15f, 0.2f };

static uint32_t nz = 0x1234567u;
static float noise(void) { nz = nz * 1664525u + 1013904223u; return (float)(int32_t)nz * (1.0f / 2147483648.0f); }
static int16_t to16(float x) { x = x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x; return (int16_t)(x * 32000.0f); }

/* the 808's metal: six square waves at inharmonic frequencies */
static float metal(float t)
{
    static const float f[6] = { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
    float s = 0.0f;
    for (int i = 0; i < 6; i++) { float ph = t * f[i] * 2.0f; s += (ph - floorf(ph)) < 0.5f ? 1.0f : -1.0f; }
    return s * (1.0f / 6.0f);
}

void drums_init(void)
{
    static int done;
    if (done) return;
    done = 1;
    const float dt = 1.0f / ORR_SR;
    float ph = 0.0f;
    for (int i = 0; i < KICK_N; i++) {
        float t = i * dt;
        float f = 50.0f + 120.0f * expf(-t / 0.03f);
        ph += f * dt;
        float x = sinf(ph * 6.2831853f) * expf(-t / 0.32f);
        x += noise() * 0.15f * expf(-t / 0.002f);                /* the click */
        s_kick[i] = to16(x * 0.95f);
    }
    float lp = 0.0f, hp = 0.0f;
    for (int i = 0; i < SNARE_N; i++) {
        float t = i * dt;
        float tone = (sinf(t * 185.0f * 6.2831853f) + 0.6f * sinf(t * 330.0f * 6.2831853f)) * expf(-t / 0.06f);
        float n = noise();
        lp += (n - lp) * 0.6f; hp = n - lp * 0.5f;
        s_snare[i] = to16(tone * 0.45f + hp * 0.6f * expf(-t / 0.09f));
    }
    lp = 0.0f;
    float lp2 = 0.0f;
    for (int i = 0; i < CLAP_N; i++) {
        float t = i * dt;
        float env = 0.0f;
        for (int b = 0; b < 3; b++) { float tb = t - 0.011f * b; if (tb >= 0.0f) env += expf(-tb / 0.004f) * (tb < 0.011f || b == 2 ? 1.0f : 0.0f); }
        env += 0.5f * expf(-(t - 0.022f > 0 ? t - 0.022f : 0) / 0.12f) * (t > 0.022f);
        float n = noise();
        lp += (n - lp) * 0.45f; lp2 += (lp - lp2) * 0.2f;      /* band: lp - slower lp */
        s_clap[i] = to16((lp - lp2) * 2.2f * env);
    }
    hp = 0.0f; lp = 0.0f;
    float prev = 0.0f;
    for (int i = 0; i < OPEN_N; i++) {
        float t = i * dt;
        float m = metal(t);
        hp = 0.7f * (hp + m - prev); prev = m;                 /* high-passed metal */
        lp += (hp - lp) * 0.7f;
        if (i < HAT_N) s_hat[i] = to16(lp * 0.9f * expf(-t / 0.025f));
        s_open[i] = to16(lp * 0.8f * expf(-t / 0.22f));
    }
    ph = 0.0f;
    for (int i = 0; i < TOM_N; i++) {
        float t = i * dt;
        float f = 95.0f + 25.0f * expf(-t / 0.05f);
        ph += f * dt;
        s_tom[i] = to16(sinf(ph * 6.2831853f) * expf(-t / 0.22f) * 0.9f);
    }
}

/* one hit per drum at a time (a new hit restarts it); HAT chokes OPEN */
typedef struct { float pos, rate, gain; int delay, on; } hit_t;
static hit_t hit[DR_COUNT];

void drums_reset(void) { memset(hit, 0, sizeof hit); }

void drums_hit(int d, float vel, float rate, int delay)
{
    if (d < 0 || d >= DR_COUNT) return;
    hit_t *h = &hit[d];
    h->pos = 0.0f; h->rate = rate; h->gain = vel * dr_gain[d]; h->delay = delay; h->on = 1;
    if (d == DR_HAT) hit[DR_OPEN].on = 0;
}

void drums_render(float *L, float *R, float *SL, float *SR, int n, float level)
{
    for (int d = 0; d < DR_COUNT; d++) {
        hit_t *h = &hit[d];
        if (!h->on) continue;
        const int16_t *s = smp[d];
        int len = smp_n[d] - 1;
        float g = h->gain * level * (1.0f / 32000.0f);
        float gl = g * (1.0f - dr_pan[d]), gr = g * (1.0f + dr_pan[d]);
        float sl = gl * dr_send[d], sr = gr * dr_send[d];
        float pos = h->pos, rate = h->rate;
        int i = 0;
        if (h->delay > 0) { int k = h->delay < n ? h->delay : n; h->delay -= k; i = k; }
        for (; i < n; i++) {
            int ip = (int)pos;
            if (ip >= len) { h->on = 0; break; }
            float f = pos - (float)ip;
            float x = (float)s[ip] + (float)(s[ip + 1] - s[ip]) * f;
            L[i] += x * gl; R[i] += x * gr;
            SL[i] += x * sl; SR[i] += x * sr;
            pos += rate;
        }
        h->pos = pos;
    }
}
