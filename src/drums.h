/*
 * ORRERY -- by Synth Centric
 * DRUMS: a little 808-style step sequencer's sounds.  Six drums synthesised
 * once at boot into short samples; a hit is a sample read, so it costs a few
 * instructions a sample, not a voice.
 */
#ifndef ORR_DRUMS_H
#define ORR_DRUMS_H
#include "orr.h"

enum { DR_KICK, DR_SNARE, DR_CLAP, DR_HAT, DR_OPEN, DR_TOM, DR_COUNT };
#define DR_STEPS 16
#define DR_PRESETS 6
extern const char *const drum_names[DR_COUNT];
extern const char *const drum_preset_names[DR_PRESETS];
extern const uint8_t drum_presets[DR_PRESETS][DR_COUNT][DR_STEPS];

void drums_init(void);                               /* once; renders the samples */
void drums_reset(void);                              /* silence every hit         */
/* a hit: vel 0..1, rate (tune) about 1, delay in engine samples (swing) */
void drums_hit(int drum, float vel, float rate, int delay);
/* add n engine samples into dry L/R and the reverb send SL/SR */
void drums_render(float *L, float *R, float *SL, float *SR, int n, float level);
#endif
