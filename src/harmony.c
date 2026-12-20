/*
 * ORRERY -- a Synth Centric release
 * Keys, scales and the ring chord.
 */
#include "harmony.h"

const char *const harm_key_names[12] = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};
const char *const harm_scale_names[SC_COUNT] = {
    "Minor", "Dorian", "Phrygian", "Major pent", "Minor pent", "Drone"
};
const char *const harm_scale_short[SC_COUNT] = {
    "MINOR", "DORIAN", "PHRYGIAN", "MAJ PENT", "MIN PENT", "DRONE"
};

/* semitone offsets of the eight degrees; the eighth is the octave.  The
 * pentatonic scales have five notes, so their sixth degree is the octave and
 * the grid continues upward; the drone scale is root, fifth, octave. */
static const int8_t deg_tab[SC_COUNT][8] = {
    { 0, 2, 3, 5, 7, 8, 10, 12 },   /* minor (aeolian)        */
    { 0, 2, 3, 5, 7, 9, 10, 12 },   /* dorian                 */
    { 0, 1, 3, 5, 7, 8, 10, 12 },   /* phrygian               */
    { 0, 2, 4, 7, 9, 12, 14, 16 },  /* major pentatonic       */
    { 0, 3, 5, 7, 10, 12, 15, 17 }, /* minor pentatonic       */
    { 0, 7, 12, 19, 24, 31, 36, 43 }/* drone: root, 5th, octave, repeated */
};

/* the notes each scale owns, as a 12-bit pitch-class mask */
static const uint16_t sc_mask[SC_COUNT] = {
    0x5AD,  /* 0 2 3 5 7 8 10      */
    0x6AD,  /* 0 2 3 5 7 9 10      */
    0x5AB,  /* 0 1 3 5 7 8 10      */
    0x295,  /* 0 2 4 7 9           */
    0x4A9,  /* 0 3 5 7 10          */
    0x081   /* 0 7                 */
};

int harm_degree_midi(int key, int scale, int deg, int oct, int base_midi)
{
    if (scale < 0 || scale >= SC_COUNT) scale = 0;
    int wrap = 0;
    /* degrees beyond 0..7 continue with the octave-equivalent pattern */
    int cyc = (scale == SC_MAJPENT || scale == SC_MINPENT) ? 5 :
              (scale == SC_DRONE ? 2 : 7);
    while (deg < 0)  { deg += cyc; wrap -= 1; }
    int semis;
    if (deg < 8) semis = deg_tab[scale][deg];
    else {
        int q = deg / cyc, r = deg % cyc;
        semis = deg_tab[scale][r] + 12 * q;
    }
    return base_midi + key + semis + 12 * (oct + wrap);
}

int harm_degree_pc(int key, int scale, int deg)
{
    int m = harm_degree_midi(key, scale, deg, 0, 60);
    return ((m % 12) + 12) % 12;
}

int harm_in_scale(int key, int scale, int m)
{
    int pc = ((m - key) % 12 + 12) % 12;
    return (sc_mask[scale] >> pc) & 1;
}

int harm_snap(int key, int scale, int m)
{
    for (int d = 0; d < 12; d++) {
        if (harm_in_scale(key, scale, m - d)) return m - d;
        if (harm_in_scale(key, scale, m + d)) return m + d;
    }
    return m;
}

int harm_step(int key, int scale, int m, int n)
{
    m = harm_snap(key, scale, m);
    while (n > 0) { do m++; while (!harm_in_scale(key, scale, m)); n--; }
    while (n < 0) { do m--; while (!harm_in_scale(key, scale, m)); n++; }
    return m;
}

float harm_midi_hz(float m)
{
    return 440.0f * powf(2.0f, (m - 69.0f) * (1.0f / 12.0f));
}

void harm_chord_decay(harm_chord_t *c, float k)
{
    for (int i = 0; i < 12; i++) c->w[i] *= k;
}

void harm_chord_add(harm_chord_t *c, int pc, float w)
{
    c->w[((pc % 12) + 12) % 12] += w;
}

void harm_chord_finish(harm_chord_t *c, int key, int scale)
{
    float tot = 0;
    for (int i = 0; i < 12; i++) tot += c->w[i];
    c->npcs = 0;
    uint16_t used = 0;
    for (int n = 0; n < 4; n++) {
        int best = -1; float bw = tot * 0.04f + 1e-4f;
        for (int i = 0; i < 12; i++) {
            if (used & (1 << i)) continue;
            if (!harm_in_scale(key, scale, i)) continue;
            if (c->w[i] > bw) { bw = c->w[i]; best = i; }
        }
        if (best < 0) break;
        used |= (uint16_t)(1 << best);
        c->pcs[c->npcs++] = (uint8_t)best;
    }
}

int harm_chord_has(const harm_chord_t *c, int pc)
{
    pc = ((pc % 12) + 12) % 12;
    for (int i = 0; i < c->npcs; i++) if (c->pcs[i] == pc) return 1;
    return 0;
}
