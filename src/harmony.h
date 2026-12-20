/*
 * ORRERY -- a Synth Centric release
 * Keys, scales and the ring chord.  Every note ORRERY plays passes through
 * here, so nothing is ever out of key.
 */
#ifndef ORR_HARMONY_H
#define ORR_HARMONY_H

#include "orr.h"

enum {
    SC_MINOR, SC_DORIAN, SC_PHRYGIAN, SC_MAJPENT, SC_MINPENT, SC_DRONE, SC_COUNT
};

extern const char *const harm_key_names[12];
extern const char *const harm_scale_names[SC_COUNT];       /* menu spelling */
extern const char *const harm_scale_short[SC_COUNT];       /* status line   */

/* MIDI note of scale degree deg (0..7, 7 = the octave; any int works and
 * wraps into further octaves) in key/scale, octave oct (-2..+2) around the
 * base register base_midi (the root's MIDI note at octave 0). */
int   harm_degree_midi(int key, int scale, int deg, int oct, int base_midi);

/* the pitch class (0..11) of a degree */
int   harm_degree_pc(int key, int scale, int deg);

/* 1 if MIDI note m is in the key/scale */
int   harm_in_scale(int key, int scale, int m);

/* nearest in-scale MIDI note to m (ties go down) */
int   harm_snap(int key, int scale, int m);

/* move m by n scale steps (n may be negative); m is snapped first */
int   harm_step(int key, int scale, int m, int n);

float harm_midi_hz(float m);

/* The ring chord: weights per pitch class, decayed and refreshed each beat. */
typedef struct {
    float w[12];
    uint8_t pcs[4];     /* the strongest pitch classes, strongest first */
    uint8_t npcs;       /* how many of pcs are valid (0 = silence)       */
} harm_chord_t;

void  harm_chord_decay(harm_chord_t *c, float k);
void  harm_chord_add(harm_chord_t *c, int pc, float w);
void  harm_chord_finish(harm_chord_t *c, int key, int scale);
int   harm_chord_has(const harm_chord_t *c, int pc);

#endif
