/*
 * ORRERY -- by Synth Centric
 * Voices and the shared space (reverb, tape delay, limiter).
 * Floats throughout: the Playdate's Cortex-M7 has a single-precision FPU.
 * Nothing here allocates; every buffer is static.
 */
#ifndef ORR_DSP_H
#define ORR_DSP_H

#include "orr.h"

enum {
    VT_FREE = 0,
    VT_DRONE,   /* ring and live voices: two detuned oscillators, resonant LP,
                   gain and cutoff driven from outside every block          */
    VT_BELL,    /* MOTE: soft sine, 40 ms attack, 2 s release                */
    VT_PLUCK,   /* ORBIT: square through a fast-decay filter envelope        */
    VT_ACID,    /* DRIFT: saw, resonant LP, slow accent envelope, slides     */
    VT_ECHO,    /* ECHO: the drone timbre, darker, with its own envelope     */
    VT_FMBELL,  /* CHIME: two-operator FM bell, 3 s release                  */
    VT_BASS,    /* ROOT: sine and a little second harmonic, warm saturation  */
    VT_PIZZ,    /* RAIN: pizzicato, a bright pluck gone in a quarter second  */
    VT_BUBBLE,  /* SILT: sine that rises into its note, like a bubble        */
    VT_PAD      /* SWELL: detuned saws, slow attack, slow filter             */
};

typedef struct {
    uint8_t  type;
    uint8_t  is_gen;         /* belongs to the generator budget              */
    uint8_t  releasing;
    uint8_t  gen_id;
    uint32_t age;            /* blocks since start, for stealing            */

    float    freq, freq_target, glide;   /* Hz; glide coefficient per sample */
    float    ph1, ph2, phm;              /* oscillator phases (0..1)          */
    float    detune;                     /* ratio for oscillator 2           */
    float    mix;                        /* saw (1) .. square (0)            */

    float    gain, gain_target, gain_k;  /* smoothed linear gain             */
    float    env, env_att, env_rel;      /* AR envelope for one-shots        */
    float    cut, cut_target;            /* Hz                               */
    float    fenv, fenv_dec, fenv_amt;   /* filter envelope (pluck, acid)    */
    uint8_t  ftype;                      /* 0 low pass, 1 band pass, 2 high pass */
    float    res;                        /* 0..1                             */
    float    lp, bp;                     /* SVF state                        */
    float    pan;                        /* -1..1                            */
    float    send;                       /* reverb/delay send 0..1           */
    float    sub;                        /* drone: sub-oscillator level 0..1  */
    float    level;                      /* mixer gain for this voice        */

    const int16_t *sample;               /* mic sample as oscillator, or NULL */
    int      sample_len;
    float    sample_pos, sample_base_hz;
} voice_t;

typedef struct {
    voice_t v[ORR_VOICES];
    float   speaker;          /* 1 = speaker profile (low shelf cut)          */
    float   rev_fb, rev_damp; /* reverb feedback and damping                 */
    float   dly_time_s, dly_fb; /* delay time (seconds) and feedback         */
    float   master;           /* master gain                                  */
    /* the mixer: levels per part (0..1.5), read once per block per voice  */
    float   lvl_live, lvl_rings, lvl_gen[ORR_GENS];
    /* the album's own mix, under the player's mixer: 1 and 0 outside it */
    float   trim_rings, trim_gen[ORR_GENS];
    float   trim_master;        /* the album: each scene levelled to the others */
    float   warm;               /* 0..1: softer attacks, darker plucks, a warm top */
    /* FX */
    float   rev_mix;          /* reverb return 0..2 (1 = as designed)         */
    float   dly_send;         /* delay input 0..1.2                           */
    float   wobble;           /* tape wobble depth, seconds                   */
    float   tone;             /* master low-pass coefficient (1 = open)       */
    float   drive;            /* 0..1 soft saturation before the limiter      */
} dsp_t;

void     dsp_init(dsp_t *d);
voice_t *dsp_alloc(dsp_t *d, int is_gen);         /* never NULL              */
void     dsp_release(voice_t *v, float seconds);  /* fade out, then free     */
int      dsp_active(const dsp_t *d);
int      dsp_active_gen(const dsp_t *d);

/* start a one-shot generator note */
float   *dsp_send(int c);                   /* the reverb send of the block being rendered */
voice_t *dsp_note(dsp_t *d, int type, float hz, float vel, float pan, int gen_id);

/* render n samples (n <= ORR_BLOCK * k) into float stereo buffers (added) */
void     dsp_render(dsp_t *d, float *L, float *R, int n);

/* the shared space and the master stage: in-place on L/R, writes int16 out */
void     dsp_master(dsp_t *d, const float *L, const float *R,
                    int16_t *outL, int16_t *outR, int n);

#endif
