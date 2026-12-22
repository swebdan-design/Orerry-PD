/*
 * ORRERY -- by Synth Centric
 * The engine: the live voice, two rings, nine generators, the drums,
 * album scenes and endings.  It runs entirely inside the audio callback (host:
 * inside the render loop), driven by a control frame every 735 engine samples
 * (30 a second) and a sixteenth-note clock for the generators.
 *
 * The update loop talks to it only through:
 *   music_post()   a lock-free queue of commands (update loop -> audio)
 *   music_view()   a snapshot of what the screen needs (audio -> update loop)
 *   music_event()  a queue of note events for particles (audio -> update loop)
 */
#ifndef ORR_MUSIC_H
#define ORR_MUSIC_H

#include "orr.h"
#include "drums.h"
#include "dsp.h"
#include "harmony.h"

enum { GEN_MOTE, GEN_ORBIT, GEN_DRIFT, GEN_ECHO, GEN_CHIME,
       GEN_ROOT, GEN_RAIN, GEN_SILT, GEN_SWELL };
extern const char *const gen_names[ORR_GENS];

/* sound parameters (SYNTH and MIXER screens): each 0..param_max[], set with
 * CMD_PARAM a = id, b = value.  Global, kept in settings, not in pieces. */
enum {
    P_WAVE, P_DETUNE, P_SUB, P_RES, P_BRIGHT, P_ATTACK, P_VIBRATO, P_GLIDE,
    P_LVL_LIVE, P_LVL_RINGS, P_LVL_GEN,                 /* + ORR_GENS levels */
    P_REVERB = P_LVL_GEN + ORR_GENS, P_SPACE, P_DELAY, P_TIME, P_FEEDBACK,
    P_WOBBLE, P_TONE, P_DRIVE,
    P_GEN_REG,                        /* + ORR_GENS: register, 0..4, 2 = as designed  */
    P_GEN_LEN = P_GEN_REG + ORR_GENS, /* + ORR_GENS: note length, 0..10, 5 = as designed */
    P_GEN_X = P_GEN_LEN + ORR_GENS,   /* + ORR_GENS: each generator's own control  */
    P_FTYPE = P_GEN_X + ORR_GENS,     /* SYNTH, added later: filter type, release, */
    P_RELEASE, P_EXPR, P_FENV,        /* expression, filter envelope, LFO        */
    P_LFO_RATE, P_LFO_DEPTH,
    P_DRUM_LVL, P_DRUM_SWING, P_DRUM_TUNE,   /* DRUMS */
    NPARAM
};
#define P_MIX_FIRST   P_LVL_LIVE
#define P_MIX_N       (P_DRIVE + 1 - P_LVL_LIVE)
extern const uint8_t param_max[NPARAM], param_default[NPARAM];
/* the SYNTH page, in order */
#define SYNTH_ROWS 14
extern const uint8_t synth_rows[SYNTH_ROWS];

typedef struct {
    uint8_t deg;        /* scale degree 0..7                       */
    int8_t  oct;        /* octave -2..+2                           */
    uint8_t energy;     /* 0..255                                  */
    uint8_t flags;      /* bit0: legato (rock) change              */
} ring_frame_t;

/* a whole piece: what a save slot holds, and the staging area for loads */
typedef struct {
    uint8_t  used, bars;
    uint16_t nframes;
    float    momentum, detune;
    uint8_t  has_sample;
    ring_frame_t f[ORR_MAX_RING_FRAMES];
    int16_t  sample[ORR_SAMPLE_LEN];
} piece_ring_t;

/* SILT's pond: lilies on a grid; two stones send ripples, and a lily plays
 * as a ripple reaches it */
#define POND_W 10
#define POND_H 5
#define POND_CW 40                  /* cell size in screen pixels        */
#define POND_CH 20
#define POND_RIPPLES 6
enum { LILY_NONE, LILY_BELL, LILY_PLUCK, LILY_BASS, LILY_CLICK, LILY_TYPES };
#define STONE_A_C 2
#define STONE_B_C 7
#define STONE_R   2
extern const uint8_t pond_garden[POND_H][POND_W];

typedef struct {
    uint8_t key, scale, bpm;
    int8_t  octave;
    uint8_t gen_on[ORR_GENS], gen_dens[ORR_GENS];
    uint8_t glide_ms, osc_mix;      /* 0..200, 0..100 (saw %)          */
    uint8_t pond[POND_H][POND_W];   /* LILY_*                          */
    uint8_t drums_on;
    uint8_t drums[DR_COUNT][DR_STEPS];   /* 0 off, 1 on, 2 accent       */
    piece_ring_t ring[ORR_RINGS];
} piece_t;

/* ---- commands ---------------------------------------------------------- */
enum {
    CMD_INPUT = 1,  /* f = crank degrees since last frame, a = layer 0..3,
                       b = octave (signed), c = live input on            */
    CMD_PUSH,       /* a = ring, f = crank degrees (+ pushes, - brakes)  */
    CMD_REC,        /* arm / close / cancel a recording                  */
    CMD_DUB,        /* a = ring: overdub on/off                          */
    CMD_KEY, CMD_SCALE, CMD_BPM, CMD_MOMLEN, CMD_GLIDE, CMD_MIX,  /* a    */
    CMD_SPEAKER,    /* a = 0/1                                           */
    CMD_TILT,       /* f = x (-1..1), g = y (-1..1)                      */
    CMD_GEN_ON,     /* a = gen, b = on                                   */
    CMD_GEN_DENS,   /* a = gen, b = density 0..10                        */
    CMD_SCENE,      /* a = scene index, b = 1 to start in album mode     */
    CMD_ALBUM,      /* a = 1 crank docked                                */
    CMD_TOUCH,      /* any input: holds off the ending                   */
    CMD_TRANSPORT,  /* a = 0 stop, 1 start from the top                  */
    CMD_SAMPLE,     /* a = ring: take mic_buf as its waveform            */
    CMD_STAGE_OUT,  /* copy the piece into stage, then set stage_ready   */
    CMD_STAGE_IN,   /* replace the piece with stage                      */
    CMD_CLEAR,      /* empty the piece                                   */
    CMD_PARAM,      /* a = P_..., b = value                              */
    CMD_POND,       /* a = column, b = row, c = LILY_*                   */
    CMD_DRUM,       /* a = drum, b = step, c = 0 off / 1 on / 2 accent   */
    CMD_DRUMS_ON,   /* a = 0/1                                           */
    CMD_DRUM_PRESET /* a = preset: replaces the steps                    */
};

typedef struct { uint8_t cmd; int16_t a, b, c; float f, g; } cmd_t;

/* ---- what the screen sees ---------------------------------------------- */
typedef struct {
    uint8_t used, fading, dubbing, has_sample;
    float   momentum, angle, level, energy;
    uint8_t bars;
} view_ring_t;

typedef struct {
    view_ring_t ring[ORR_RINGS];
    float   live_level;
    uint8_t live_on;
    uint8_t rec;            /* 0 idle, 1 armed, 2 recording             */
    float   rec_secs;
    uint8_t key, scale, bpm;
    uint8_t gen_on[ORR_GENS], gen_dens[ORR_GENS];
    float   avg_mom, end_fade;
    uint8_t ended;
    uint8_t stopped;        /* STOP in SETTINGS: time stands still, tails ring out */
    int8_t  scene;          /* -1 none                                  */
    float   scene_secs;
    uint8_t album;
    float   drift_level;
    uint8_t active_voices;
    uint32_t frame;
    uint8_t pond[POND_H][POND_W];
    uint8_t pond_flash[POND_H][POND_W];   /* frames left of a lily's glow */
    float   ripple_x[POND_RIPPLES], ripple_y[POND_RIPPLES], ripple_r[POND_RIPPLES];   /* r < 0: none */
    uint8_t drums_on, drum_step;
    uint8_t drums[DR_COUNT][DR_STEPS];
    uint8_t drum_flash[DR_COUNT];
} view_t;

/* a note event for the screen's particles */
typedef struct { uint8_t gen; int8_t ring; uint8_t pc; uint8_t vel; } note_ev_t;

/* ---- scenes -------------------------------------------------------------- */
typedef struct { uint8_t beat16, len16; uint8_t deg; int8_t oct; uint8_t vel; } scene_note_t;
typedef struct {
    uint8_t bars;
    float   momentum;
    uint8_t nnotes;
    const scene_note_t *notes;
} scene_ring_t;
typedef struct { uint16_t sec; int8_t dens[ORR_GENS]; uint8_t push; } scene_key_t;
typedef struct {
    const char *name, *note;
    uint8_t key, scale, bpm;
    uint8_t nrings;
    scene_ring_t ring[ORR_RINGS];
    uint8_t nkeys;
    const scene_key_t *keys;
    uint8_t tilt;           /* scene reacts to tilt (AXIAL TILT)               */
    int8_t  echo_ring;      /* ECHO also answers this ring (CONJUNCTION), or -1 */
    int8_t  twin_cents;     /* ring 2 held this far off pitch (BINARY) */
    const uint8_t (*drums)[DR_STEPS];   /* DRUMS pattern (SYZYGY), or NULL      */
    uint16_t drums_in, drums_out;       /* seconds: the drums play between      */
} scene_t;

#define ORR_SCENES 9
extern const scene_t orr_scenes[ORR_SCENES];

/* ---- the engine ------------------------------------------------------------ */
typedef struct music music_t;

music_t *music_get(void);                     /* the one static engine      */
void     music_init(music_t *m, uint32_t seed);
void     music_post(music_t *m, const cmd_t *c);   /* drops if full         */
void     music_render(music_t *m, int16_t *L, int16_t *R, int n);
const view_t *music_view(const music_t *m);
int      music_event(music_t *m, note_ev_t *out);  /* 1 if one was taken     */

/* staging for save/load (the update loop owns it between commands) */
piece_t *music_stage(music_t *m);
int      music_stage_ready(music_t *m);       /* 1 once, after CMD_STAGE_OUT */
int16_t *music_mic_buf(music_t *m);
void     music_snapshot_now(music_t *m);  /* stage the piece from the update loop (pause/exit) */

/* render a scene's ring gestures into a piece (used by the engine and tests) */
void     scene_to_piece(const scene_t *s, piece_t *p);

int music_debug(const music_t *m, int what, int i);   /* host tests only */

#endif
