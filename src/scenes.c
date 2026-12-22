/*
 * ORRERY -- by Synth Centric
 * The album: eight authored scenes and a bonus track.  First drafts by the build; Synth Centric
 * re-authors them here.  The format is described in docs/SCENES.md.
 *
 * A scene is not a seed.  It sets a key, a tempo, two to four pre-recorded
 * rings and an arc of generator densities over 6-10 minutes.  The generators
 * improvise freshly on every play, so a scene keeps its character but never
 * sounds the same twice.
 *
 * Notes: { start (sixteenths into the ring), length (sixteenths), degree 0..7,
 *          octave -2..2, velocity 0..255 }
 * Arc keys: { second, densities MOTE ORBIT DRIFT ECHO CHIME (-1 = off),
 *             push mask (bit per ring: +0.5 momentum at that second) }
 */
#include "music.h"

#define N(s, l, d, o, v) { s, l, d, o, v }

/* 1 ACCRETION: one ring, MOTE only; the opening */
static const scene_note_t sw_r0[] = {
    N(0, 28, 0, 0, 150), N(32, 24, 1, 0, 120), N(56, 8, 2, 0, 90)
};
static const scene_key_t sw_k[] = {
    { 0, { 2, -1, -1, -1, -1 }, 0 }, { 90, { 4, -1, -1, -1, -1 }, 1 },
    { 200, { 5, -1, -1, -1, -1 }, 1 }, { 320, { 3, -1, -1, -1, -1 }, 1 },
    { 420, { 0, -1, -1, -1, -1 }, 0 }
};

/* 2 PERIHELION: warm rings, CHIME at the edges */
static const scene_note_t ln_r0[] = {
    N(0, 14, 0, 0, 170), N(16, 12, 2, 0, 140), N(32, 14, 1, 0, 160), N(48, 12, 3, 0, 130)
};
static const scene_note_t ln_r1[] = {
    N(0, 30, 4, -1, 120), N(32, 30, 3, -1, 110)
};
static const scene_key_t ln_k[] = {
    { 0, { 2, -1, -1, 3, 2 }, 0 }, { 120, { 3, -1, -1, 4, 5 }, 3 },
    { 260, { 4, -1, -1, 5, 6 }, 3 }, { 380, { 2, -1, -1, 3, 4 }, 1 },
    { 480, { 0, -1, -1, 0, 1 }, 0 }
};

/* 3 TIDAL LOCK: ORBIT locked to two rings */
static const scene_note_t st_r0[] = {
    N(0, 30, 0, -1, 150), N(32, 30, 4, -1, 140)
};
static const scene_note_t st_r1[] = {
    N(0, 6, 2, 0, 130), N(8, 6, 3, 0, 110), N(16, 14, 4, 0, 130), N(40, 6, 5, 0, 110), N(48, 14, 4, 0, 120)
};
static const scene_key_t st_k[] = {
    { 0, { 1, 3, -1, 2, -1 }, 0 }, { 100, { 2, 6, -1, 3, 2 }, 3 },
    { 240, { 2, 8, -1, 4, 3 }, 3 }, { 360, { 1, 5, -1, 3, 2 }, 2 },
    { 470, { 0, 0, -1, 0, 0 }, 0 }
};

/* 4 REGOLITH: DRIFT's acid line under dark rings */
static const scene_note_t vg_r0[] = {
    N(0, 60, 0, -1, 140), N(64, 60, 1, -1, 120)
};
static const scene_note_t vg_r1[] = {
    N(8, 6, 2, -1, 120), N(24, 6, 1, -1, 110), N(40, 10, 4, -1, 120)
};
static const scene_key_t vg_k[] = {
    { 0, { -1, -1, 2, 2, -1 }, 0 }, { 80, { 1, -1, 5, 3, -1 }, 3 },
    { 220, { 2, -1, 7, 3, 1 }, 3 }, { 360, { 1, -1, 5, 2, 1 }, 1 },
    { 480, { 0, -1, 0, 0, 0 }, 0 }
};

/* 5 AXIAL TILT: bright, sparse, tilt-reactive */
static const scene_note_t mo_r0[] = {
    N(0, 10, 4, 1, 120), N(16, 10, 5, 1, 100), N(40, 14, 3, 1, 110)
};
static const scene_note_t mo_r1[] = {
    N(0, 62, 0, 0, 110)
};
static const scene_key_t mo_k[] = {
    { 0, { 3, -1, -1, 2, 2 }, 0 }, { 100, { 6, -1, -1, 3, 4 }, 3 },
    { 240, { 7, -1, -1, 3, 5 }, 3 }, { 340, { 4, -1, -1, 2, 3 }, 1 },
    { 420, { 0, -1, -1, 0, 0 }, 0 }
};

/* 6 BINARY: four rings, a detuned phasing pair */
static const scene_note_t ut_r0[] = { N(0, 62, 0, -1, 150) };
static const scene_note_t ut_r1[] = { N(0, 62, 0, -1, 140) };       /* the phasing twin */
static const scene_note_t ut_r2[] = { N(0, 30, 2, 0, 120), N(32, 30, 4, 0, 110) };
static const scene_note_t ut_r3[] = { N(8, 8, 6, 0, 100), N(40, 8, 5, 0, 100) };
static const scene_key_t ut_k[] = {
    { 0, { 1, -1, -1, 2, -1 }, 0 }, { 120, { 2, 2, -1, 3, 1 }, 15 },
    { 280, { 3, 3, 2, 3, 2 }, 15 }, { 420, { 1, 1, 1, 2, 1 }, 5 },
    { 540, { 0, 0, 0, 0, 0 }, 0 }
};

/* 7 CONJUNCTION: ECHO answering pre-recorded phrases */
static const scene_note_t cl_r0[] = {
    N(0, 3, 0, 0, 170), N(4, 3, 2, 0, 160), N(8, 6, 4, 0, 170), N(20, 3, 3, 0, 150), N(24, 8, 1, 0, 160)
};
static const scene_note_t cl_r1[] = { N(0, 126, 0, -1, 120) };
static const scene_key_t cl_k[] = {
    { 0, { 1, -1, -1, 6, -1 }, 0 }, { 120, { 2, -1, -1, 8, 2 }, 3 },
    { 260, { 3, -1, -1, 9, 3 }, 3 }, { 380, { 2, -1, -1, 6, 2 }, 1 },
    { 480, { 0, -1, -1, 0, 0 }, 0 }
};

/* 8 APHELION: everything on, then a long spin-down to silence */
static const scene_note_t ll_r0[] = { N(0, 30, 0, -1, 160), N(32, 30, 5, -1, 140) };
static const scene_note_t ll_r1[] = { N(0, 14, 2, 0, 140), N(16, 14, 4, 0, 130), N(32, 28, 3, 0, 130) };
static const scene_note_t ll_r2[] = { N(4, 4, 7, 0, 110), N(36, 4, 6, 0, 110) };
static const scene_key_t ll_k[] = {
    { 0, { 3, 4, 3, 4, 3 }, 0 }, { 120, { 5, 6, 4, 5, 5 }, 7 },
    { 220, { 5, 7, 5, 5, 6 }, 7 }, { 300, { 3, 4, 3, 3, 4 }, 7 },
    { 540, { 0, 0, 0, 0, 0 }, 0 }
};

/* 9 SYZYGY (bonus): three bodies in a line.  An 808 groove under a low ring
 * and a four-bar figure; the drums come in after the first minute, carry the
 * middle and drop out for the spin-down */
static const scene_note_t sy_r0[] = { N(0, 30, 0, -1, 160), N(32, 14, 0, -1, 150), N(48, 12, 4, -2, 140) };
static const scene_note_t sy_r1[] = {
    N(0, 6, 2, 0, 140), N(8, 6, 4, 0, 130), N(16, 10, 3, 0, 140), N(32, 6, 2, 0, 130),
    N(40, 6, 5, 0, 120), N(48, 14, 4, 0, 130)
};
static const scene_key_t sy_k[] = {
    { 0, { 2, -1, 2, 2, -1 }, 0 }, { 70, { 3, 3, 4, 2, 1 }, 3 },
    { 190, { 3, 5, 6, 3, 2 }, 3 }, { 320, { 2, 3, 4, 2, 1 }, 1 },
    { 420, { 0, 0, 0, 0, 0 }, 0 }
};
static const uint8_t sy_drums[DR_COUNT][DR_STEPS] = {
    { 2,0,0,0, 0,0,1,0, 2,0,0,0, 0,0,0,1 },   /* KICK  */
    { 0 },                                     /* SNARE */
    { 0,0,0,0, 2,0,0,0, 0,0,0,0, 2,0,0,0 },   /* CLAP  */
    { 1,0,2,0, 1,0,2,0, 1,0,2,0, 1,1,0,0 },   /* HAT   */
    { 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,1,0 },   /* OPEN  */
    { 0,0,0,0, 0,0,0,0, 0,0,0,1, 0,0,0,0 },   /* TOM   */
};

#define R(arr, bars, mo) { bars, mo, (uint8_t)(sizeof arr / sizeof arr[0]), arr }
#define K(arr) (uint8_t)(sizeof arr / sizeof arr[0]), arr

const scene_t orr_scenes[ORR_SCENES] = {
    { "ACCRETION", "One ring, MOTE only; the opening.", 2, SC_DRONE, 66,
      1, { R(sw_r0, 4, 1.0f) }, K(sw_k), 0, -1, 0, NULL, 0, 0 },
    { "PERIHELION", "Warm rings with CHIME at the edges.", 9, SC_MINPENT, 72,
      2, { R(ln_r0, 4, 1.0f), R(ln_r1, 4, 0.9f) }, K(ln_k), 0, -1, 0, NULL, 0, 0 },
    { "TIDAL LOCK", "ORBIT locked to two rings.", 4, SC_DORIAN, 70,
      2, { R(st_r0, 4, 1.0f), R(st_r1, 4, 0.9f) }, K(st_k), 0, -1, 0, NULL, 0, 0 },
    { "REGOLITH", "DRIFT's acid line under dark rings.", 0, SC_PHRYGIAN, 68,
      2, { R(vg_r0, 8, 1.0f), R(vg_r1, 4, 0.8f) }, K(vg_k), 0, -1, 0, NULL, 0, 0 },
    { "AXIAL TILT", "Bright, sparse, tilt-reactive.", 7, SC_MAJPENT, 80,
      2, { R(mo_r0, 4, 0.9f), R(mo_r1, 4, 1.0f) }, K(mo_k), 1, -1, 0, NULL, 0, 0 },
    { "BINARY", "Four rings and a detuned phasing pair.", 5, SC_MINOR, 64,
      4, { R(ut_r0, 4, 1.0f), R(ut_r1, 4, 1.0f), R(ut_r2, 4, 0.9f), R(ut_r3, 4, 0.8f) }, K(ut_k), 0, -1, -14, NULL, 0, 0 },
    { "CONJUNCTION", "ECHO answering pre-recorded phrases.", 10, SC_DORIAN, 72,
      2, { R(cl_r0, 4, 1.0f), R(cl_r1, 8, 0.9f) }, K(cl_k), 0, 0, 0, NULL, 0, 0 },
    { "APHELION", "Everything on, then a long spin-down.", 2, SC_MINOR, 72,
      3, { R(ll_r0, 4, 1.0f), R(ll_r1, 4, 1.0f), R(ll_r2, 4, 0.9f) }, K(ll_k), 0, -1, 0, NULL, 0, 0 },
    { "SYZYGY", "Bonus: an 808 groove under two rings.", 9, SC_MINOR, 84,
      2, { R(sy_r0, 4, 1.0f), R(sy_r1, 4, 0.9f) }, K(sy_k), 0, -1, 0, sy_drums, 60, 330 },
};

/* render the authored notes into ring frames, the way a player's cranking
 * would have recorded them: a short swell into each note, then the spin-down */
void scene_to_piece(const scene_t *s, piece_t *p)
{
    memset(p, 0, sizeof *p);
    memcpy(p->pond, pond_garden, sizeof p->pond);
    memcpy(p->drums, drum_presets[1], sizeof p->drums);
    p->key = s->key; p->scale = s->scale; p->bpm = s->bpm;
    int fpb = 7200 / s->bpm;
    for (int r = 0; r < s->nrings && r < ORR_RINGS; r++) {
        const scene_ring_t *sr = &s->ring[r];
        piece_ring_t *pr = &p->ring[r];
        int n = sr->bars * fpb;
        if (n > ORR_MAX_RING_FRAMES) n = ORR_MAX_RING_FRAMES;
        pr->used = 1; pr->bars = sr->bars; pr->nframes = (uint16_t)n;
        pr->momentum = sr->momentum;
        float e = 0; int deg = sr->notes[0].deg, oct = sr->notes[0].oct;
        float decay = expf(-4.6f / (ORR_FPS * 2.5f));
        /* two passes so a note's tail wraps round into the loop's start */
        for (int pass = 0; pass < 2; pass++) {
            for (int f = 0; f < n; f++) {
                int playing = 0;
                for (int k = 0; k < sr->nnotes; k++) {
                    const scene_note_t *nt = &sr->notes[k];
                    int a = nt->beat16 * fpb / 16, b = (nt->beat16 + nt->len16) * fpb / 16;
                    if (f >= a && f < b) {
                        float target = nt->vel / 255.0f;
                        if (deg != nt->deg || oct != nt->oct || e < 0.02f) {
                            if (f == a) { deg = nt->deg; oct = nt->oct; }
                        }
                        e += (target - e) * 0.18f;
                        if (e < 0.05f) e = 0.05f;
                        playing = 1;
                        break;
                    }
                }
                if (!playing) { e *= decay; if (e < 0.002f) e = 0; }
                if (pass == 1) {
                    pr->f[f].deg = (uint8_t)deg; pr->f[f].oct = (int8_t)oct;
                    pr->f[f].energy = (uint8_t)(e * 255.0f + 0.5f);
                    pr->f[f].flags = 0;
                }
            }
        }
    }
}
