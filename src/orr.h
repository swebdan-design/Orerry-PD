/*
 * ORRERY -- by Synth Centric -- for Playdate
 * Shared constants and small helpers.  Portable C99: everything under src/
 * builds and runs on a host machine (tests/, host/) as well as the device.
 */
#ifndef ORR_H
#define ORR_H

#include <stdint.h>
#include <string.h>
#include <math.h>

#define ORR_NAME        "ORRERY"
#define ORR_VERSION     "1.0"
#define ORR_MAKER       "Synth Centric"

/* The engine renders at 22.05 kHz and is upsampled 2x to the Playdate's
 * 44.1 kHz on output: half the work per second (see docs/ARCHITECTURE.md). */
#define ORR_SR          22050                  /* engine rate             */
#define ORR_OUT_SR      44100                  /* output rate             */
#define ORR_MIC_SR      44100                  /* microphone rate         */
#define ORR_FPS         30
#define ORR_FRAME_SAMPLES (ORR_OUT_SR / ORR_FPS) /* 1470 output samples a frame */
#define ORR_ENG_FRAME   (ORR_SR / ORR_FPS)     /* 735 engine samples a frame */
#define ORR_BLOCK       128                    /* samples per DSP block   */

#define ORR_RINGS       4
#define ORR_REC_RINGS   2          /* rings you can record: two, for the CPU (album scenes may use four) */
#define ORR_GENS        9
#define ORR_SCENE_GENS  5          /* album scenes script the first five    */
#define ORR_VOICES      14
#define ORR_GEN_VOICES  6

#define ORR_MAX_RING_FRAMES 960    /* 8 bars at 60 BPM, 30 frames a second */
#define ORR_SAMPLE_LEN  11025      /* 0.25 s of microphone                */

#define ORR_PI          3.14159265358979f
#define ORR_TAU         6.28318530717959f

static inline float orr_clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float orr_db(float db) { return powf(10.0f, db * 0.05f); }

/* xorshift32: the only randomness in ORRERY.  Seeded from the clock and the
 * crank at boot, never shown, never saved. */
typedef struct { uint32_t s; } orr_rng_t;

static inline uint32_t orr_rand(orr_rng_t *r)
{
    uint32_t x = r->s ? r->s : 0x9E3779B9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    r->s = x;
    return x;
}
static inline float orr_randf(orr_rng_t *r) { return (orr_rand(r) >> 8) * (1.0f / 16777216.0f); }
static inline int orr_randn(orr_rng_t *r, int n) { return n > 0 ? (int)(orr_rand(r) % (uint32_t)n) : 0; }

#endif
