/*
 * ORRERY -- by Synth Centric
 * The engine.  See music.h for how the two contexts meet.
 */
#include "music.h"
#include "corrosion.h"

const char *const gen_names[ORR_GENS] = { "MOTE", "ORBIT", "DRIFT", "ECHO", "CHIME",
                                          "ROOT", "RAIN", "SILT", "SWELL" };

/*                                         WAVE DET SUB RES BRI ATK VIB GLIDE */
const uint8_t param_max[NPARAM]     = { 10, 10, 10, 10, 10, 10, 10, 20,
    10, 10,  10, 10, 10, 10, 10, 10, 10, 10, 10,     /* levels: live, rings, gens */
    10, 10, 10, 5, 10, 10, 10, 10,                   /* REV SPACE DLY TIME FB WOB TONE DRIVE */
    4, 4, 4, 4, 4, 4, 4, 4, 4,                       /* register, per generator */
    10, 10, 10, 10, 10, 10, 10, 10, 10,              /* note length */
    10, 3, 10, 10, 7, 4, 10, 10, 3,                  /* own: WANDER PATTERN ACID WAIT PULSES PATTERN GUSTS SPEED VOICES */
    2, 10, 10, 10, 10, 10,                           /* FILTER RELEASE EXPRESSION ENVELOPE LFO RATE LFO DEPTH */
    10, 10, 10 };                                    /* DRUMS: level, swing, tune */
const uint8_t param_default[NPARAM] = { 7, 2, 0, 4, 5, 0, 0, 0,
    7, 7,  7, 7, 7, 7, 7, 7, 7, 7, 7,
    5, 6, 5, 2, 5, 3, 10, 0,
    2, 2, 2, 2, 2, 2, 2, 2, 2,
    5, 5, 5, 5, 5, 5, 5, 5, 5,
    0, 0, 5, 5, 0, 0, 5, 5, 0,
    0, 0, 10, 0, 3, 0,
    7, 0, 5 };
const uint8_t synth_rows[SYNTH_ROWS] = {
    P_WAVE, P_DETUNE, P_SUB, P_ATTACK, P_RELEASE, P_GLIDE, P_VIBRATO,
    P_FTYPE, P_BRIGHT, P_RES, P_EXPR, P_FENV, P_LFO_RATE, P_LFO_DEPTH };

#define LIVE_ID   4
#define CMDQ      128
#define EVQ       64
#define BASE_MIDI 48            /* the root of octave 0: C3 + key          */

/* an expressive channel: the live voice or one ring's voice */
typedef struct {
    voice_t *v;
    int      deg, oct;
    float    energy;            /* gesture energy 0..1 of the current frame */
    float    level;             /* what the screen shows                    */
} chan_t;

typedef struct {
    uint8_t  used, bars, has_sample, authored, dubbing, dying;
    int      nframes, pos;
    float    momentum, detune, angle, tune;
    float    wander, wander_v;
    float    die;               /* frames left of the fade-out               */
    float    frac, slip;        /* the loop's true length less nframes; error so far */
    chan_t   ch;
    ring_frame_t f[ORR_MAX_RING_FRAMES];
    int16_t  sample[ORR_SAMPLE_LEN];
} ring_t;

typedef struct { uint8_t deg; int8_t oct; uint16_t at; } echo_note_t;

struct music {
    dsp_t     dsp;
    orr_rng_t rng;
    /* queues */
    cmd_t     q[CMDQ];
    volatile uint32_t qh, qt;
    note_ev_t ev[EVQ];
    volatile uint32_t eh, et;
    /* settings */
    int key, scale, bpm, octave;
    float mom_len_s, glide_s, osc_mix, tilt_x, tilt_y, dly_beats;
    /* the live voice */
    float crank_acc;
    int   layer, live_on, live_layer;
    float speed, energy, peak, decay_s;
    int   dir, last_dir, since_rev, note_deg, note_oct, sounding;
    chan_t live;
    /* recording */
    int   rec, rec_n;
    ring_frame_t rec_f[ORR_MAX_RING_FRAMES];
    /* rings */
    ring_t ring[ORR_RINGS];
    harm_chord_t chord;
    /* clocks */
    uint32_t frame;
    int   frame_left;           /* samples to the next control frame      */
    float s16_left;             /* samples to the next sixteenth           */
    uint32_t tick16;
    /* generators */
    uint8_t gen_on[ORR_GENS], gen_dens[ORR_GENS];
    int8_t  gen_oct[ORR_GENS];         /* register: octaves from as designed  */
    float   gen_len[ORR_GENS];         /* note length multiplier              */
    uint8_t gen_x[ORR_GENS];           /* each generator's own control        */
    int   mote_last;
    int   orbit_pat, orbit_idx, orbit_change;
    voice_t *orbit_v;
    pattern_t drift_p;
    gen_t drift_g;
    voice_t *drift_v;
    int   drift_step, drift_prev_slide;
    float drift_level;
    int   chime_k, chime_n, chime_rot;
    voice_t *root_v, *swell_v;
    int   root_midi;
    float rain_ph;
    int   silt_burst, silt_wait, silt_note;
    uint8_t pond[POND_H][POND_W], pond_flash[POND_H][POND_W];
    float rip_x[POND_RIPPLES], rip_y[POND_RIPPLES], rip_r[POND_RIPPLES];
    /* SYNTH */
    float detune_ratio, sub_lvl, res, bright, attack_s, vib, fb_base;
    float release_s, expr, fenv_amt, lfo_hz, lfo_oct, lfo_ph;
    float drum_lvl, drum_swing, drum_rate, drum_trim;
    int   drums_on, drum_step;
    uint8_t drums[DR_COUNT][DR_STEPS], drum_flash[DR_COUNT];
    int   ftype;
    /* echo */
    echo_note_t ph[16];
    int   ph_n, ph_start, ph_quiet, ph_answered;
    echo_note_t ans[16];
    int   ans_n, ans_i, ans_t, ans_wait;
    int   live_onset, call_onset, call_deg, call_oct;
    float call_e;
    voice_t *ans_v;
    /* album, scenes, endings */
    int   album, scene;
    float scene_t;
    int   idle;
    float end_fade;
    int   ended;
    int   stopped;
    uint8_t gen_mine[ORR_GENS], drums_mine, drums_saved;
    int   drift_evolved;          /* for the tests */   /* the player took these over from the scene */
    /* exchange */
    piece_t stage;
    volatile int stage_ready;
    int16_t mic_buf[ORR_SAMPLE_LEN];
    view_t view;
};

static music_t the_engine;
music_t *music_get(void) { return &the_engine; }

/* ---- queues ---------------------------------------------------------------- */
void music_post(music_t *m, const cmd_t *c)
{
    uint32_t h = m->qh;
    if (h - m->qt >= CMDQ) return;
    m->q[h % CMDQ] = *c;
    m->qh = h + 1;
}

static void ev_push(music_t *m, int gen, int ring, int pc, int vel)
{
    uint32_t h = m->eh;
    if (h - m->et >= EVQ) return;
    note_ev_t *e = &m->ev[h % EVQ];
    e->gen = (uint8_t)gen; e->ring = (int8_t)ring; e->pc = (uint8_t)pc; e->vel = (uint8_t)vel;
    m->eh = h + 1;
}

int music_event(music_t *m, note_ev_t *out)
{
    if (m->et == m->eh) return 0;
    *out = m->ev[m->et % EVQ];
    m->et++;
    return 1;
}

const view_t *music_view(const music_t *m) { return &m->view; }
piece_t *music_stage(music_t *m) { return &m->stage; }
int16_t *music_mic_buf(music_t *m) { return m->mic_buf; }
int music_stage_ready(music_t *m)
{
    if (!m->stage_ready) return 0;
    m->stage_ready = 0;
    return 1;
}

/* ---- channels ------------------------------------------------------------------ */
static int chan_ok(const chan_t *c, int id)
{
    return c->v && c->v->type == VT_DRONE && c->v->gen_id == 100 + id && !c->v->releasing;
}

static void chan_off(chan_t *c, int id, float secs)
{
    if (chan_ok(c, id)) dsp_release(c->v, secs);
    c->v = NULL;
    c->energy = 0;
    c->level = 0;
}

static float energy_gain(float e)
{
    if (e <= 0.0f) return 0.0f;
    float g = orr_db(-30.0f + 30.0f * e);
    return e < 0.125f ? g * e * 8.0f : g;
}

/* drive a channel for one control frame */
static void chan_frame(music_t *m, chan_t *c, int id, int deg, int oct, float e, int legato,
                       float gain_mul, float cut_mul, float cents, const int16_t *sample)
{
    if (e < 0.002f) { chan_off(c, id, m->release_s); return; }
    float midi = (float)harm_degree_midi(m->key, m->scale, deg, oct, BASE_MIDI) + cents * 0.01f;
    float hz = harm_midi_hz(midi);
    int changed = deg != c->deg || oct != c->oct;
    if (!chan_ok(c, id) || (changed && !legato)) {
        if (chan_ok(c, id)) dsp_release(c->v, 0.02f);      /* 20 ms crossfade out */
        voice_t *v = dsp_alloc(&m->dsp, 0);
        v->type = VT_DRONE;
        v->gen_id = (uint8_t)(100 + id);
        v->freq = v->freq_target = hz;
        v->detune = m->detune_ratio;                       /* 6 cents by default */
        v->mix = m->osc_mix;
        v->res = m->res;
        v->sub = sample ? 0.0f : m->sub_lvl;
        v->gain = 0.0f;
        v->gain_k = 1.0f - expf(-1.0f / (m->attack_s * ORR_SR));
        v->glide = 1.0f;
        v->pan = id == LIVE_ID ? 0.0f : (id & 1 ? 0.35f : -0.35f);
        v->cut = 300.0f * powf(20.0f, 0.5f + (e - 0.5f) * m->expr) * cut_mul * m->bright;
        if (m->fenv_amt > 0.0f) {            /* ENVELOPE: the filter opens on each new note */
            v->fenv = 1.0f;
            v->fenv_amt = v->cut * 6.0f * m->fenv_amt;
            v->fenv_dec = expf(-1.0f / (0.18f * ORR_SR));
        }
        if (sample) {
            v->sample = sample; v->sample_len = ORR_SAMPLE_LEN;
            v->sample_base_hz = 261.63f;
        }
        c->v = v;
    }
    voice_t *v = c->v;
    /* legato (rocking) and the slow pitch wander glide; glide setting too */
    float gl = m->glide_s > 0.001f ? m->glide_s : 0.006f;
    if (m->vib > 0.0f) {                     /* VIBRATO: about 4.5 Hz, deeper as you push */
        if (gl < 0.03f) gl = 0.03f;
        hz *= 1.0f + m->vib * (0.3f + 0.7f * e) * sinf((float)m->frame * (ORR_TAU * 4.5f / ORR_FPS) + (float)id);
    }
    v->glide = 1.0f - expf(-1.0f / (gl * ORR_SR));
    v->freq_target = hz;
    v->gain_target = energy_gain(e) * gain_mul * 0.42f;
    /* the sound follows SYNTH live, on notes already sounding too */
    v->detune = m->detune_ratio;
    v->mix = m->osc_mix;
    v->res = m->res;
    v->sub = sample ? 0.0f : m->sub_lvl;
    v->ftype = (uint8_t)m->ftype;
    if (!v->releasing) v->gain_k = 1.0f - expf(-1.0f / (m->attack_s * ORR_SR));
    float cut = 300.0f * powf(20.0f, 0.5f + (e - 0.5f) * m->expr) * cut_mul * m->bright;   /* EXPRESSION */
    if (m->lfo_oct > 0.0f) cut *= powf(2.0f, m->lfo_oct * sinf(m->lfo_ph * ORR_TAU));          /* LFO */
    v->cut_target = cut;
    v->send = 0.35f + 0.45f * e * gain_mul;
    c->deg = deg; c->oct = oct; c->energy = e;
    c->level = e * gain_mul;
}

/* ---- rings ------------------------------------------------------------------------ */
static float mom_gain(float mo)
{
    if (mo <= 0.0f) return 0.0f;
    float db = -36.0f + 36.0f * orr_clampf((mo - 0.05f) / 0.95f, 0.0f, 1.0f);
    return orr_db(db);
}

static int ring_fpb(int bpm) { return 7200 / (bpm > 0 ? bpm : 72); }   /* frames per bar */

static void ring_clear(music_t *m, int i)
{
    chan_off(&m->ring[i].ch, i, 1.0f);
    m->ring[i].used = 0;
    m->ring[i].dubbing = 0;
    m->ring[i].dying = 0;
    m->ring[i].has_sample = 0;
}

static int ring_slot(music_t *m)
{
    for (int i = 0; i < ORR_REC_RINGS; i++) if (!m->ring[i].used) return i;
    int lo = 0;
    for (int i = 1; i < ORR_REC_RINGS; i++) if (m->ring[i].momentum < m->ring[lo].momentum) lo = i;
    chan_off(&m->ring[lo].ch, lo, 1.0f);       /* the replaced ring fades over 1 s */
    m->ring[lo].used = 0;
    return lo;
}

static void ring_from(music_t *m, int i, const ring_frame_t *f, int n, int bars, float mo)
{
    ring_t *r = &m->ring[i];
    memcpy(r->f, f, sizeof(ring_frame_t) * (size_t)n);
    r->nframes = n; r->bars = (uint8_t)bars; r->pos = 0;
    r->momentum = mo; r->detune = 0; r->angle = 0; r->tune = 0;
    r->wander = 0; r->wander_v = 0;
    /* a bar is 7200/bpm frames, rarely whole: the remainder is made up one
     * held frame at a time, so the ring stays on the beat without retiming */
    r->frac = (float)bars * 7200.0f / (float)(m->bpm > 0 ? m->bpm : 72) - (float)n;
    if (r->frac < 0.0f || r->frac >= (float)bars) r->frac = 0.0f;
    r->slip = r->frac; r->has_sample = 0;
    r->used = 1; r->dying = 0; r->dubbing = 0; r->authored = 0;
    r->ch.v = NULL; r->ch.deg = -1;
}

static void rec_close(music_t *m)
{
    int n = m->rec_n;
    m->rec = 0;
    if (n < 15) return;                         /* under half a second: dropped */
    int fpb = ring_fpb(m->bpm);
    static const int opts[4] = { 1, 2, 4, 8 };
    int best = 1, bd = 1 << 30;
    for (int k = 0; k < 4; k++) {
        int len = opts[k] * fpb;
        if (len > ORR_MAX_RING_FRAMES) break;
        int d = n > len ? n - len : len - n;
        if (d < bd) { bd = d; best = opts[k]; }
    }
    int len = best * fpb;
    for (int j = n; j < len; j++) memset(&m->rec_f[j], 0, sizeof(ring_frame_t));
    int slot = ring_slot(m);
    ring_from(m, slot, m->rec_f, len, best, 1.0f);
}

/* ---- the ring chord ------------------------------------------------------------- */
static void chord_frame(music_t *m)
{
    float k = expf(-1.0f / (float)ring_fpb(m->bpm));
    harm_chord_decay(&m->chord, k);
    for (int i = 0; i < ORR_RINGS; i++) {
        ring_t *r = &m->ring[i];
        if (!r->used || r->ch.energy <= 0) continue;
        harm_chord_add(&m->chord, harm_degree_pc(m->key, m->scale, r->ch.deg),
                       r->ch.energy * mom_gain(r->momentum));
    }
    if (m->live.energy > 0)
        harm_chord_add(&m->chord, harm_degree_pc(m->key, m->scale, m->live.deg), m->live.energy * 0.5f);
}

static float avg_momentum(const music_t *m)
{
    float s = 0; int n = 0;
    for (int i = 0; i < ORR_RINGS; i++) if (m->ring[i].used) { s += m->ring[i].momentum; n++; }
    return n ? s / (float)n : 0.0f;
}

static float eff_density(const music_t *m, int g)
{
    if (!m->gen_on[g]) return 0.0f;
    return (float)m->gen_dens[g] * (0.3f + 0.7f * avg_momentum(m)) * m->end_fade;
}

static int nearest_ring(music_t *m)
{
    int best = -1; float bl = -1;
    for (int i = 0; i < ORR_RINGS; i++)
        if (m->ring[i].used && m->ring[i].ch.level > bl) { bl = m->ring[i].ch.level; best = i; }
    if (best < 0) best = orr_randn(&m->rng, ORR_RINGS);
    return best;
}

/* a chord tone, or a scale note if the rings are silent */
static int chord_pc(music_t *m)
{
    if (m->chord.npcs && orr_randf(&m->rng) < 0.7f)
        return m->chord.pcs[orr_randn(&m->rng, m->chord.npcs)];
    return harm_degree_pc(m->key, m->scale, orr_randn(&m->rng, 7));
}

static float pan_rand(music_t *m) { return (orr_randf(&m->rng) - 0.5f) * 1.2f; }

/* ---- generators ---------------------------------------------------------------- */
/* a generator's note, with its register and note length applied */
static voice_t *gnote(music_t *m, int g, int type, int midi, float vel, float pan)
{
    midi += 12 * m->gen_oct[g];
    if (midi < 24) midi += 12;
    if (midi > 108) midi -= 12;
    voice_t *v = dsp_note(&m->dsp, type, harm_midi_hz((float)midi), vel, pan, g);
    float len = m->gen_len[g];
    if (len != 1.0f && v->env_rel > 0.0f && v->env_rel < 1.0f) v->env_rel = powf(v->env_rel, 1.0f / len);
    return v;
}

static void gen_mote(music_t *m)
{
    float eff = eff_density(m, GEN_MOTE);
    if (eff <= 0) return;
    if (orr_randf(&m->rng) >= eff * 0.6f / 16.0f) return;
    int reg = 72 + (int)(m->tilt_x * 12.0f);
    if (m->mote_last < reg - 12 || m->mote_last > reg + 12) m->mote_last = harm_snap(m->key, m->scale, reg);
    /* first-order Markov step: seconds and thirds most likely */
    static const int8_t steps[8] = { -2, -1, -1, 1, 1, 2, 2, 3 };
    int st = steps[orr_randn(&m->rng, 8)];
    if (orr_randf(&m->rng) < (float)m->gen_x[GEN_MOTE] * 0.07f) st *= 2 + orr_randn(&m->rng, 2);   /* WANDER: leaps */
    int cand = harm_step(m->key, m->scale, m->mote_last, st);
    if (m->chord.npcs && !harm_chord_has(&m->chord, cand) && orr_randf(&m->rng) < 0.7f) {
        int up = harm_step(m->key, m->scale, cand, 1), dn = harm_step(m->key, m->scale, cand, -1);
        if (harm_chord_has(&m->chord, up)) cand = up;
        else if (harm_chord_has(&m->chord, dn)) cand = dn;
    }
    int span = 14 + 2 * m->gen_x[GEN_MOTE];
    if (cand < reg - span) cand = harm_step(m->key, m->scale, cand, 3);
    if (cand > reg + span) cand = harm_step(m->key, m->scale, cand, -3);
    m->mote_last = cand;
    gnote(m, GEN_MOTE, VT_BELL, cand, 0.16f, pan_rand(m));
    ev_push(m, GEN_MOTE, nearest_ring(m), cand % 12, 120);
}

static void gen_orbit(music_t *m, float avgm)
{
    float eff = eff_density(m, GEN_ORBIT);
    if (eff <= 0 || !m->chord.npcs) return;
    int every = avgm >= 0.6f ? 2 : (avgm >= 0.3f ? 4 : 8);
    if (m->tick16 % (uint32_t)every) return;
    if (m->tick16 % 16 == 0 && --m->orbit_change <= 0) {
        m->orbit_pat = orr_randn(&m->rng, 3);
        m->orbit_change = 16 + orr_randn(&m->rng, 17);
    }
    /* the chord's tones in order, across two octaves */
    int notes[8], nn = 0;
    int pcs[4]; int np = m->chord.npcs;
    for (int i = 0; i < np; i++) pcs[i] = m->chord.pcs[i];
    for (int i = 0; i < np; i++) for (int j = i + 1; j < np; j++)
        if (pcs[j] < pcs[i]) { int t = pcs[i]; pcs[i] = pcs[j]; pcs[j] = t; }
    for (int o = 0; o < 2; o++) for (int i = 0; i < np; i++) notes[nn++] = 60 + 12 * o + pcs[i];
    int idx, pat = m->gen_x[GEN_ORBIT] ? m->gen_x[GEN_ORBIT] - 1 : m->orbit_pat;   /* PATTERN: AUTO, UP, DOWN, RANDOM */
    if (pat == 0) idx = m->orbit_idx % nn;
    else if (pat == 1) idx = nn - 1 - (m->orbit_idx % nn);
    else idx = orr_randn(&m->rng, nn);
    m->orbit_idx++;
    if (orr_randf(&m->rng) > 0.35f + eff * 0.065f) return;
    gnote(m, GEN_ORBIT, VT_PLUCK, notes[idx], 0.13f, pan_rand(m) * 0.6f);
    ev_push(m, GEN_ORBIT, nearest_ring(m), notes[idx] % 12, 90);
}

static int corr_scale_for(int scale)
{
    switch (scale) {
    case SC_DORIAN: return SCALE_DORIAN;
    case SC_PHRYGIAN: return SCALE_PHRYGIAN;
    case SC_MAJPENT: return SCALE_MAJOR;
    case SC_MINPENT: return SCALE_MINPENT;
    default: return SCALE_MINOR;
    }
}

static void drift_compose(music_t *m)
{
    gen_t *g = &m->drift_g;
    memset(g, 0, sizeof *g);
    g->key = (uint8_t)m->key;
    g->scale = (uint8_t)corr_scale_for(m->scale);
    g->style = orr_randn(&m->rng, 2) ? STYLE_SPARSE : STYLE_MINIMAL;
    g->density = 5;
    g->sync = 4; g->accent = 6; g->slide = 9; g->octave = 0;
    g->mutation = 4; g->mode = EVO_DRIFT;
    g->seed = (uint16_t)(orr_rand(&m->rng) | 1);     /* reseeded internally, never shown */
    corr_generate(&m->drift_p, g, GEN_BASS);
}

static void gen_drift(music_t *m)
{
    float eff = eff_density(m, GEN_DRIFT);
    if (m->tick16 % 2) return;                      /* half tempo: one step an eighth */
    if (eff <= 0) {
        if (m->drift_v && m->drift_v->type == VT_ACID && m->drift_v->gen_id == GEN_DRIFT)
            dsp_release(m->drift_v, 0.2f);
        m->drift_v = NULL;
        return;
    }
    int step = (int)((m->tick16 / 2) % NUM_STEPS);     /* on the bar, whenever DRIFT came on */
    m->drift_step = (step + 1) % NUM_STEPS;
    if (step == 0 && m->tick16 % 128 == 0) {        /* every eight bars: DRIFT evolves */
        pattern_t nxt;
        corr_mutate(&nxt, &m->drift_p, NULL, &m->drift_g, EVO_DRIFT, 4, (uint16_t)orr_rand(&m->rng));
        m->drift_p = nxt;
        m->drift_evolved++;
    }
    uint8_t fl = m->drift_p.flags[step];
    int type = fl & STEP_TYPE_MASK;
    int alive = m->drift_v && m->drift_v->type == VT_ACID && m->drift_v->gen_id == GEN_DRIFT;
    if (type == STEP_REST) {
        if (alive) dsp_release(m->drift_v, 0.25f);
        m->drift_v = NULL; m->drift_prev_slide = 0; m->drift_level *= 0.5f;
        return;
    }
    if (type == STEP_TIE) return;
    /* thin the line by density: fewer notes when DRIFT is low */
    float keep = 0.25f + eff * 0.075f;
    int prob = (m->drift_p.prob[step] & 0x0F) + 1;
    if (orr_randf(&m->rng) > keep * (float)prob / 8.0f) return;
    int midi = harm_snap(m->key, m->scale, 24 + m->drift_p.note[step] % 24 + 12);
    float vel = fl & STEP_ACCENT ? 0.2f : 0.14f;
    if (alive && m->drift_prev_slide) {
        m->drift_v->freq_target = harm_midi_hz((float)(midi + 12 * m->gen_oct[GEN_DRIFT]));   /* slide into it */
    } else {
        if (alive) dsp_release(m->drift_v, 0.03f);
        m->drift_v = gnote(m, GEN_DRIFT, VT_ACID, midi, vel, -0.15f);
        m->drift_v->fenv_amt *= (float)m->gen_x[GEN_DRIFT] / 5.0f;   /* ACID */
    }
    m->drift_prev_slide = (fl & STEP_SLIDE) != 0;
    m->drift_level = vel * 5.0f;
    ev_push(m, GEN_DRIFT, -1, midi % 12, (int)(vel * 600));
}

static int euclid_hit(int k, int n, int i)
{
    return ((i * k) % n) < k;
}

static void gen_chime(music_t *m)
{
    float eff = eff_density(m, GEN_CHIME);
    if (eff <= 0) return;
    if (m->tick16 % 128 == 0 && m->tick16) m->chime_rot = (m->chime_rot + 1) % m->chime_n;
    int i = (int)((m->tick16 + (uint32_t)m->chime_rot) % (uint32_t)m->chime_n);
    int k = m->gen_x[GEN_CHIME] ? m->gen_x[GEN_CHIME] : m->chime_k;   /* PULSES: 0 = as composed */
    if (k > m->chime_n) k = m->chime_n;
    if (!euclid_hit(k, m->chime_n, i)) return;
    if (orr_randf(&m->rng) > 0.2f + eff * 0.08f) return;
    int pc = chord_pc(m);
    int midi = harm_snap(m->key, m->scale, 84 + ((pc - 84 % 12) + 12) % 12);
    gnote(m, GEN_CHIME, VT_FMBELL, midi, 0.055f, pan_rand(m));
    ev_push(m, GEN_CHIME, nearest_ring(m), pc, 100);
}

/* ROOT: the rings' chord becomes the bass.  The strongest pitch class of the
 * ring chord, low, on the bar; more often (and with its fifth) as it rises. */
static int root_alive(music_t *m) { return m->root_v && m->root_v->type == VT_BASS && m->root_v->gen_id == GEN_ROOT; }
static void gen_root(music_t *m)
{
    float eff = eff_density(m, GEN_ROOT);
    if (eff <= 0 || !m->chord.npcs) {
        if (root_alive(m) && !m->root_v->releasing) dsp_release(m->root_v, 1.2f);
        if (eff <= 0) m->root_v = NULL;
        return;
    }
    int t = (int)(m->tick16 % 16);
    int play, rp = m->gen_x[GEN_ROOT];   /* PATTERN: AUTO, BAR, HALF BAR, BEAT, EIGHTHS */
    if (rp == 1) play = t == 0;
    else if (rp == 2) play = t % 8 == 0;
    else if (rp == 3) play = t % 4 == 0;
    else if (rp == 4) play = t % 2 == 0;
    else play = t == 0 || (eff >= 3.0f && t == 8) || (eff >= 6.0f && t % 4 == 0);
    int fifth = eff >= 8.0f && (t == 6 || t == 14) && orr_randf(&m->rng) < 0.5f;
    if (!play && !fifth) return;
    int pc = m->chord.pcs[0];
    int midi = harm_snap(m->key, m->scale, 36 + ((pc - 36 % 12) + 12) % 12);
    if (fifth) midi = harm_snap(m->key, m->scale, midi + 7);
    else if (t != 0 && midi == m->root_midi && orr_randf(&m->rng) < 0.3f)
        midi = harm_snap(m->key, m->scale, midi + 12);   /* an octave lift now and then */
    if (root_alive(m)) dsp_release(m->root_v, 0.06f);
    float vel = 0.2f + orr_randf(&m->rng) * 0.05f;
    m->root_v = gnote(m, GEN_ROOT, VT_BASS, midi, vel, 0.0f);
    if (!fifth) m->root_midi = midi;
    ev_push(m, GEN_ROOT, -1, midi % 12, 100);
}

/* RAIN: pizzicato rainfall, off the grid, in gusts.  Runs on the control frame. */
static void gen_rain(music_t *m)
{
    float eff = eff_density(m, GEN_RAIN);
    if (eff <= 0) return;
    m->rain_ph += 1.0f / (ORR_FPS * 23.0f);              /* a gust every ~23 s */
    if (m->rain_ph >= 1.0f) m->rain_ph -= 1.0f;
    float gd = (float)m->gen_x[GEN_RAIN] * 0.09f;          /* GUSTS: 0 steady, 10 squalls */
    float gust = 1.0f - gd + gd * sinf(m->rain_ph * ORR_TAU);
    if (orr_randf(&m->rng) >= eff * 0.045f * gust) return;
    int pc = chord_pc(m);
    int oct = 6 + orr_randn(&m->rng, 2);
    int midi = harm_snap(m->key, m->scale, 12 * oct + pc);
    float vel = 0.09f + orr_randf(&m->rng) * 0.13f;
    float pan = (orr_randf(&m->rng) - 0.5f) * 1.8f;
    gnote(m, GEN_RAIN, VT_PIZZ, midi, vel, pan);
    ev_push(m, GEN_RAIN, orr_randn(&m->rng, ORR_RINGS), midi % 12, (int)(vel * 900));
}

/* SILT: a little music pond.  Lilies sit on a grid; stones A and B drop a
 * ripple in time with the tempo (how often: DENSITY), and each lily plays
 * its note as the ripple's edge reaches it.  A lily's pitch rises to the
 * right and up the pond; its type is its sound. */
const uint8_t pond_garden[POND_H][POND_W] = {
    { 1, 0, 0, 0, 1, 0, 0, 0, 0, 1 },
    { 0, 0, 0, 2, 0, 0, 0, 0, 2, 0 },
    { 0, 0, 0, 0, 0, 2, 0, 0, 0, 0 },
    { 2, 0, 0, 0, 4, 0, 2, 0, 0, 0 },
    { 0, 3, 0, 0, 0, 3, 0, 0, 0, 4 },
};

static float pond_px(int c) { return (float)(POND_CW / 2 + c * POND_CW); }
static float pond_py(int r) { return (float)(POND_CH / 2 + r * POND_CH); }

static void pond_drop(music_t *m, int c, int r)
{
    int k = 0;
    for (int i = 1; i < POND_RIPPLES; i++) if (m->rip_r[i] < 0 || m->rip_r[i] > m->rip_r[k]) { k = i; if (m->rip_r[i] < 0) break; }
    m->rip_x[k] = pond_px(c); m->rip_y[k] = pond_py(r); m->rip_r[k] = 0.0f;
}

static void pond_lily(music_t *m, int c, int r)
{
    static const int base[LILY_TYPES] = { 0, 72, 60, 36, 84 };
    static const int type[LILY_TYPES] = { 0, VT_BELL, VT_PLUCK, VT_BASS, VT_PIZZ };
    static const float vel[LILY_TYPES] = { 0, 0.11f, 0.10f, 0.17f, 0.06f };
    int t = m->pond[r][c];
    if (!t) return;
    int midi = harm_step(m->key, m->scale, harm_snap(m->key, m->scale, base[t]),
                         c / 2 + (POND_H - 1 - r));
    float pan = ((float)c / (POND_W - 1) - 0.5f) * 1.2f;
    voice_t *v = gnote(m, GEN_SILT, type[t], midi, vel[t], pan);
    if (t == LILY_CLICK) v->env_rel = powf(v->env_rel, 4.0f);     /* a tick, not a note */
    m->pond_flash[r][c] = 12;
    ev_push(m, GEN_SILT, -1, midi % 12, 80);
}

/* on the sixteenth: the stones drop their ripples */
static void silt_sixteenth(music_t *m)
{
    if (!m->gen_on[GEN_SILT] || m->gen_dens[GEN_SILT] == 0 || m->end_fade <= 0.0f) return;
    static const uint8_t period[11] = { 0, 64, 48, 32, 32, 24, 16, 16, 12, 8, 8 };
    int per = period[m->gen_dens[GEN_SILT]];
    int t = (int)(m->tick16 % (uint32_t)per);
    if (t == 0) pond_drop(m, STONE_A_C, STONE_R);
    else if (t == per / 2) pond_drop(m, STONE_B_C, STONE_R);
}

/* on the control frame: the ripples spread */
static void gen_silt(music_t *m)
{
    float speed = 1.5f + 0.5f * (float)m->gen_x[GEN_SILT];     /* SPEED: pixels a frame */
    for (int r = 0; r < POND_H; r++) for (int c = 0; c < POND_W; c++) if (m->pond_flash[r][c]) m->pond_flash[r][c]--;
    for (int i = 0; i < POND_RIPPLES; i++) {
        if (m->rip_r[i] < 0) continue;
        float r0 = m->rip_r[i], r1 = r0 + speed;
        m->rip_r[i] = r1;
        for (int r = 0; r < POND_H; r++) for (int c = 0; c < POND_W; c++) {
            if (!m->pond[r][c]) continue;
            float dx = pond_px(c) - m->rip_x[i], dy = pond_py(r) - m->rip_y[i];
            float d2 = dx * dx + dy * dy;
            if (d2 > r0 * r0 && d2 <= r1 * r1) pond_lily(m, c, r);
        }
        if (r1 > 420.0f) m->rip_r[i] = -1.0f;
    }
}

/* SWELL: a slow pad that breathes in a chord tone every two bars */
static void gen_swell(music_t *m)
{
    float eff = eff_density(m, GEN_SWELL);
    if (eff <= 0) return;
    if (m->tick16 % 32 != 0) return;
    if (orr_randf(&m->rng) >= 0.3f + eff * 0.07f) return;
    if (m->swell_v && m->swell_v->type == VT_PAD && m->swell_v->gen_id == GEN_SWELL)
        dsp_release(m->swell_v, 3.0f);
    int pc = chord_pc(m);
    int midi = harm_snap(m->key, m->scale, 55 + ((pc - 55 % 12) + 12) % 12);
    m->swell_v = gnote(m, GEN_SWELL, VT_PAD, midi, 0.075f, -0.3f);
    ev_push(m, GEN_SWELL, -1, midi % 12, 60);
    int nv = m->gen_x[GEN_SWELL] ? m->gen_x[GEN_SWELL] : (eff >= 6.0f ? 2 : 1);   /* VOICES: 0 = by density */
    if (nv >= 3) {
        int up2 = harm_step(m->key, m->scale, midi, 4);
        gnote(m, GEN_SWELL, VT_PAD, up2, 0.045f, 0.0f);
    }
    if (nv >= 2) {
        int up = harm_step(m->key, m->scale, midi, 2);
        gnote(m, GEN_SWELL, VT_PAD, up, 0.055f, 0.3f);
    }
}

/* ECHO listens on the control frame */
static void echo_listen(music_t *m, int onset, int deg, int oct, float e)
{
    if (onset && m->ph_n < 16) {
        if (m->ph_n == 0) { m->ph_start = (int)m->frame; m->ph_answered = 0; }
        echo_note_t *n = &m->ph[m->ph_n++];
        n->deg = (uint8_t)deg; n->oct = (int8_t)oct;
        n->at = (uint16_t)((int)m->frame - m->ph_start);
    }
    if (e > 0.01f) { m->ph_quiet = 0; return; }
    if (m->ph_n == 0) return;
    if (++m->ph_quiet < 45) return;                 /* 1.5 s of quiet ends a phrase */
    float eff = eff_density(m, GEN_ECHO);
    if (!m->ph_answered && m->ph_n >= 2 && eff > 0 && m->ans_n == 0 &&
        orr_randf(&m->rng) < 0.25f + eff * 0.075f) {
        memcpy(m->ans, m->ph, sizeof m->ans);
        m->ans_n = m->ph_n;
        int swaps = 1 + orr_randn(&m->rng, 3);
        for (int s = 0; s < swaps; s++) {
            int j = orr_randn(&m->rng, m->ans_n);
            /* swap for a chord tone: the degree whose pitch class is in the chord */
            for (int d = 0; d < 7; d++) {
                int dd = (m->ans[j].deg + d) % 8;
                if (harm_chord_has(&m->chord, harm_degree_pc(m->key, m->scale, dd))) {
                    m->ans[j].deg = (uint8_t)dd; break;
                }
            }
        }
        if (orr_randf(&m->rng) < 0.4f) {
            int t = orr_randn(&m->rng, 2) ? 2 : -2;
            for (int j = 0; j < m->ans_n; j++) {
                int d = m->ans[j].deg + t;
                int o = m->ans[j].oct;
                if (d < 0) { d += 7; o--; } else if (d > 7) { d -= 7; o++; }
                m->ans[j].deg = (uint8_t)d; m->ans[j].oct = (int8_t)orr_clampf((float)o, -2, 2);
            }
        }
        m->ans_i = 0; m->ans_t = 0;
        m->ans_wait = 30 + orr_randn(&m->rng, 61);  /* answers within 1-3 s */
        m->ans_wait = (int)((float)m->ans_wait * (0.2f + 0.16f * (float)m->gen_x[GEN_ECHO]));   /* WAIT */
    }
    m->ph_answered = 1;
    m->ph_n = 0;
}

static void echo_play(music_t *m)
{
    if (!m->ans_n) return;
    if (m->ans_wait > 0) { m->ans_wait--; return; }
    while (m->ans_i < m->ans_n && m->ans[m->ans_i].at <= m->ans_t) {
        echo_note_t *n = &m->ans[m->ans_i++];
        if (m->ans_v && m->ans_v->type == VT_ECHO && m->ans_v->gen_id == GEN_ECHO)
            dsp_release(m->ans_v, 0.15f);
        int midi = harm_degree_midi(m->key, m->scale, n->deg, n->oct, BASE_MIDI);
        m->ans_v = gnote(m, GEN_ECHO, VT_ECHO, midi, 0.2f, 0.25f);
        m->ans_v->mix = m->osc_mix;
        ev_push(m, GEN_ECHO, nearest_ring(m), midi % 12, 110);
    }
    m->ans_t++;
    if (m->ans_i >= m->ans_n && m->ans_t > m->ans[m->ans_n - 1].at + 40) {
        if (m->ans_v && m->ans_v->type == VT_ECHO && m->ans_v->gen_id == GEN_ECHO)
            dsp_release(m->ans_v, 0.6f);
        m->ans_v = NULL;
        m->ans_n = 0;
    }
}

static void piece_new(music_t *m)
{
    m->chime_k = 3 + orr_randn(&m->rng, 5);
    m->chime_n = 8 + orr_randn(&m->rng, 9);
    if (m->chime_k > m->chime_n) m->chime_k = m->chime_n;
    m->chime_rot = 0;
    m->orbit_pat = orr_randn(&m->rng, 3);
    m->orbit_change = 16 + orr_randn(&m->rng, 17);
    drift_compose(m);
    m->drift_step = 0;
}

/* ---- the live voice: one control frame ------------------------------------------ */
static void live_frame(music_t *m)
{
    float acc = m->crank_acc;
    m->crank_acc = 0;
    float raw = fabsf(acc);
    m->speed += (raw - m->speed) * 0.34f;            /* about 80 ms smoothing */
    m->since_rev++;
    int onset = 0, legato = 0;
    if (raw > 0.5f) {
        int d = acc > 0 ? 1 : -1;
        if (d != m->dir) {
            if (m->dir != 0 && m->since_rev <= 4) legato = 1;   /* a rock: 120 ms */
            m->since_rev = 0;
            m->dir = d;
        }
    }
    int deg = m->layer * 2 + (m->dir < 0 ? 1 : 0);
    if (m->live_on && m->speed > 2.0f) {
        float target = orr_clampf((m->speed - 2.0f) / 38.0f, 0.0f, 1.0f);
        if (!m->sounding) { m->peak = 0; m->sounding = 1; onset = 1; }
        m->energy += (target - m->energy) * 0.5f;
        if (m->energy < 0.04f) m->energy = 0.04f;
        if (m->energy > m->peak) m->peak = m->energy;
        m->decay_s = 1.5f + 2.5f * m->peak;
    } else if (m->sounding) {
        m->energy *= expf(-4.6f / (ORR_FPS * m->decay_s));
        if (m->energy < 0.002f) { m->energy = 0; m->sounding = 0; }
    }
    if (m->sounding && (deg != m->note_deg || m->octave != m->note_oct || m->layer != m->live_layer)) {
        if (m->layer != m->live_layer) legato = 0;
        if (!legato) onset = 1;
        m->note_deg = deg; m->note_oct = m->octave; m->live_layer = m->layer;
    }
    if (onset) { m->note_deg = deg; m->note_oct = m->octave; }
    chan_frame(m, &m->live, LIVE_ID, m->note_deg, m->note_oct, m->energy, legato, 1.0f, 1.0f, 0.0f, NULL);
    if (m->energy > 0) m->idle = 0;
    m->live_onset = onset && m->energy > 0;

    ring_frame_t lf;
    lf.deg = (uint8_t)m->note_deg; lf.oct = (int8_t)m->note_oct;
    lf.energy = (uint8_t)(m->energy * 255.0f + 0.5f);
    lf.flags = (uint8_t)legato;
    if (m->rec == 1 && m->energy > 0.01f) { m->rec = 2; m->rec_n = 0; }
    if (m->rec == 2) {
        if (m->rec_n < ORR_MAX_RING_FRAMES) m->rec_f[m->rec_n++] = lf;
        else rec_close(m);
    }
    for (int i = 0; i < ORR_RINGS; i++) {
        ring_t *r = &m->ring[i];
        if (r->used && r->dubbing && lf.energy) {
            ring_frame_t *t = &r->f[r->pos];
            if (lf.energy > t->energy) *t = lf;     /* heard on the next pass */
        }
    }
}

/* ---- rings: one control frame ---------------------------------------------------- */
static void rings_frame(music_t *m)
{
    float dec = 1.0f / (m->mom_len_s * ORR_FPS);
    for (int i = 0; i < ORR_RINGS; i++) {
        ring_t *r = &m->ring[i];
        if (!r->used) continue;
        if (r->dying) {
            if (--r->die <= 0) ring_clear(m, i);
            continue;
        }
        r->momentum -= dec;
        if (r->dubbing) r->momentum = 1.0f;
        if (r->momentum <= 0.0f) {
            r->momentum = 0.0f;
            chan_off(&r->ch, i, 2.0f);              /* fades out over 2 s */
            r->dying = 1; r->die = 60;
            continue;
        }
        /* the detune from braking relaxes over about 10 s */
        r->detune *= expf(-1.0f / (10.0f * ORR_FPS));
        /* slow random pitch wander that grows as momentum falls */
        r->wander_v += (orr_randf(&m->rng) - 0.5f) * 0.02f - r->wander * 0.01f;
        r->wander_v *= 0.97f;
        r->wander = orr_clampf(r->wander + r->wander_v, -1.0f, 1.0f);
        ring_frame_t *fr = &r->f[r->pos];
        float e = fr->energy * (1.0f / 255.0f);
        if (m->scene >= 0 && orr_scenes[m->scene].echo_ring == i) {
            int on = e > 0.05f && (r->ch.energy < 0.02f || (fr->deg != r->ch.deg && !(fr->flags & 1)));
            m->call_onset = on; m->call_deg = fr->deg; m->call_oct = fr->oct;
            m->call_e = e * mom_gain(r->momentum);
        }
        float cents = r->tune + r->detune + r->wander * 8.0f * (1.0f - r->momentum);
        chan_frame(m, &r->ch, i, fr->deg, fr->oct, e, fr->flags & 1,
                   mom_gain(r->momentum), 0.25f + 0.75f * r->momentum, cents,
                   r->has_sample ? r->sample : NULL);
        if (r->pos == r->nframes - 1 && r->slip >= 1.0f) r->slip -= 1.0f;   /* hold the last frame till caught up */
        else if (++r->pos >= r->nframes) { r->pos = 0; r->slip += r->frac; }
        r->angle += ORR_TAU * r->momentum / (float)r->nframes;
        if (r->angle > ORR_TAU) r->angle -= ORR_TAU;
    }
}

/* ---- album scenes ---------------------------------------------------------------------- */
/* the album's mix, under the player's own mixer: the rings forward, MOTE's
 * bells and the drums well back, everything slower and warmer */
static void album_mix(music_t *m, int on)
{
    /* each scene's level, so the album plays at one volume (dB, measured) */
    static const float lev_db[ORR_SCENES] = { 1.4f, 3.2f, -1.5f, 4.5f, -1.3f, 4.0f, 1.3f, -1.6f, -2.2f };
    m->dsp.trim_master = on && m->scene >= 0 ? powf(10.0f, lev_db[m->scene] / 20.0f) : 1.0f;
    static const float tg[ORR_GENS] = { 0.30f, 0.50f, 0.60f, 1.60f, 0.55f, 1.0f, 1.0f, 1.0f, 1.0f };
    m->dsp.trim_rings = on ? 3.2f : 1.0f;
    for (int g = 0; g < ORR_GENS; g++) m->dsp.trim_gen[g] = on ? tg[g] : 1.0f;
    m->dsp.warm = on ? 1.0f : 0.0f;
    m->drum_trim = on ? 0.17f : 1.0f;
}

static void scene_load(music_t *m, int idx, int keep_mine)
{
    if (idx < 0 || idx >= ORR_SCENES) return;
    const scene_t *s = &orr_scenes[idx];
    for (int i = 0; i < ORR_RINGS; i++) ring_clear(m, i);
    m->drums_on = 0;                                /* only SYZYGY has drums, from drums_in */
    if (!keep_mine) { memset(m->gen_mine, 0, sizeof m->gen_mine); m->drums_mine = 0; }
    else if (m->drums_mine) m->drums_on = m->drums_saved;
    if (s->drums) memcpy(m->drums, s->drums, sizeof m->drums);
    m->key = s->key; m->scale = s->scale; m->bpm = s->bpm;
    m->dsp.dly_time_s = m->dly_beats * 60.0f / (float)m->bpm;
    static piece_t sp;                       /* not the stage: the update loop may own it */
    scene_to_piece(s, &sp);
    for (int i = 0; i < s->nrings && i < ORR_REC_RINGS; i++) {   /* two rings, album included */
        piece_ring_t *pr = &sp.ring[i];
        ring_from(m, i, pr->f, pr->nframes, pr->bars, pr->momentum);
        m->ring[i].authored = 1;
    }
    if (s->twin_cents && s->nrings > 1) m->ring[1].tune = s->twin_cents;
    m->scene = (int8_t)idx;
    album_mix(m, 1);
    m->scene_t = 0;
    m->tick16 = 0; m->s16_left = 0;                 /* the rings start on the bar */
    memset(&m->chord, 0, sizeof m->chord);
    piece_new(m);
    m->end_fade = 1.0f; m->ended = 0; m->idle = 0;
}

static void scene_frame(music_t *m)
{
    if (m->scene < 0) return;
    const scene_t *s = &orr_scenes[m->scene];
    float prev = m->scene_t;
    m->scene_t += 1.0f / ORR_FPS;
    if (s->drums && !m->drums_mine) m->drums_on = m->scene_t >= (float)s->drums_in && m->scene_t < (float)s->drums_out;
    if (!s->nkeys) return;
    /* densities follow the arc, interpolated between keyframes */
    int k = 0;
    while (k + 1 < s->nkeys && s->keys[k + 1].sec <= m->scene_t) k++;
    const scene_key_t *a = &s->keys[k];
    const scene_key_t *b = k + 1 < s->nkeys ? &s->keys[k + 1] : a;
    float t = b->sec > a->sec ? (m->scene_t - a->sec) / (float)(b->sec - a->sec) : 0.0f;
    t = orr_clampf(t, 0, 1);
    for (int g = 0; g < ORR_GENS; g++) {
        if (m->gen_mine[g]) continue;                      /* the player's, from TANK */
        if (g >= ORR_SCENE_GENS) { m->gen_on[g] = 0; continue; }   /* scenes script the first five */
        if (a->dens[g] < 0 && b->dens[g] < 0) { m->gen_on[g] = 0; continue; }
        float da = a->dens[g] < 0 ? 0 : a->dens[g], db = b->dens[g] < 0 ? 0 : b->dens[g];
        m->gen_on[g] = 1;
        m->gen_dens[g] = (uint8_t)(da + (db - da) * t + 0.5f);
    }
    /* pushes at keyframes, only on rings the player has not taken over */
    for (int j = 0; j < s->nkeys; j++) {
        if (s->keys[j].sec > prev && s->keys[j].sec <= m->scene_t && s->keys[j].push) {
            for (int i = 0; i < ORR_RINGS; i++)
                if ((s->keys[j].push >> i) & 1 && m->ring[i].used && m->ring[i].authored && !m->ring[i].dying)
                    m->ring[i].momentum = orr_clampf(m->ring[i].momentum + 0.5f, 0, 1);
        }
    }
}

/* ---- staging -------------------------------------------------------------------------- */
static void stage_out(music_t *m)
{
    piece_t *p = &m->stage;
    p->key = (uint8_t)m->key; p->scale = (uint8_t)m->scale; p->bpm = (uint8_t)m->bpm;
    p->octave = (int8_t)m->octave;
    memcpy(p->gen_on, m->gen_on, ORR_GENS);
    memcpy(p->gen_dens, m->gen_dens, ORR_GENS);
    p->glide_ms = (uint8_t)(m->glide_s * 1000.0f + 0.5f);
    p->osc_mix = (uint8_t)(m->osc_mix * 100.0f + 0.5f);
    memcpy(p->pond, m->pond, sizeof p->pond);
    p->drums_on = (uint8_t)m->drums_on;
    memcpy(p->drums, m->drums, sizeof p->drums);
    for (int i = 0; i < ORR_RINGS; i++) {
        ring_t *r = &m->ring[i];
        piece_ring_t *pr = &p->ring[i];
        pr->used = r->used && !r->dying;
        if (!pr->used) { pr->nframes = 0; pr->has_sample = 0; continue; }
        pr->bars = r->bars; pr->nframes = (uint16_t)r->nframes;
        pr->momentum = r->momentum; pr->detune = r->detune;
        memcpy(pr->f, r->f, sizeof(ring_frame_t) * (size_t)r->nframes);
        pr->has_sample = r->has_sample;
        if (r->has_sample) memcpy(pr->sample, r->sample, sizeof pr->sample);
    }
    m->stage_ready = 1;
}

static void stage_in(music_t *m)
{
    piece_t *p = &m->stage;
    for (int i = 0; i < ORR_RINGS; i++) ring_clear(m, i);
    m->key = p->key % 12; m->scale = p->scale % SC_COUNT;
    m->bpm = p->bpm >= 60 && p->bpm <= 90 ? p->bpm : 72;
    m->octave = p->octave;
    memcpy(m->gen_on, p->gen_on, ORR_GENS);
    memcpy(m->gen_dens, p->gen_dens, ORR_GENS);
    memcpy(m->pond, p->pond, sizeof m->pond);
    m->drums_on = p->drums_on;
    memcpy(m->drums, p->drums, sizeof m->drums);
    m->dsp.dly_time_s = m->dly_beats * 60.0f / (float)m->bpm;
    for (int i = 0; i < ORR_REC_RINGS; i++) {           /* older pieces: their first two rings */
        piece_ring_t *pr = &p->ring[i];
        if (!pr->used || pr->nframes == 0 || pr->nframes > ORR_MAX_RING_FRAMES) continue;
        ring_from(m, i, pr->f, pr->nframes, pr->bars, pr->momentum);
        m->ring[i].detune = pr->detune;
        m->ring[i].has_sample = pr->has_sample;
        if (pr->has_sample) memcpy(m->ring[i].sample, pr->sample, sizeof pr->sample);
    }
    m->scene = -1; album_mix(m, 0);
    memset(&m->chord, 0, sizeof m->chord);
    piece_new(m);
    m->end_fade = 1.0f; m->ended = 0; m->idle = 0;
}

void music_snapshot_now(music_t *m) { stage_out(m); m->stage_ready = 0; }

/* ---- sound parameters ----------------------------------------------------------------- */
static void param_set(music_t *m, int id, int val)
{
    if (id < 0 || id >= NPARAM) return;
    float v = orr_clampf((float)val, 0, (float)param_max[id]);
    dsp_t *d = &m->dsp;
    static const float beats[6] = { 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f };
    switch (id) {
    case P_WAVE: m->osc_mix = v * 0.1f; break;
    case P_DETUNE: m->detune_ratio = powf(2.0f, v * 3.0f / 1200.0f); break;
    case P_SUB: m->sub_lvl = v * 0.1f; break;
    case P_RES: m->res = v * 0.09f; break;
    case P_BRIGHT: m->bright = powf(2.0f, (v - 5.0f) / 2.5f); break;
    case P_ATTACK: m->attack_s = 0.03f + v * v * 0.008f; break;
    case P_VIBRATO: m->vib = v * 0.0012f; break;
    case P_GLIDE: m->glide_s = v * 0.01f; break;
    case P_LVL_LIVE: d->lvl_live = v / 7.0f; break;
    case P_LVL_RINGS: d->lvl_rings = v / 7.0f; break;
    case P_REVERB: d->rev_mix = v / 5.0f; break;
    case P_SPACE: d->rev_fb = 0.90f + v * 0.012f; break;
    case P_DELAY: d->dly_send = v * 0.12f; break;
    case P_TIME: m->dly_beats = beats[(int)v]; d->dly_time_s = m->dly_beats * 60.0f / (float)m->bpm; break;
    case P_FEEDBACK: m->fb_base = v * 0.07f; d->dly_fb = m->fb_base; break;
    case P_WOBBLE: d->wobble = v * 0.0005f; break;
    case P_TONE: d->tone = v >= 10.0f ? 1.0f : 1.0f - expf(-ORR_TAU * 700.0f * powf(16.0f, v / 10.0f) / ORR_SR); break;
    case P_DRIVE: d->drive = v * 0.1f; break;
    case P_FTYPE: m->ftype = (int)v; break;
    case P_DRUM_LVL: m->drum_lvl = v / 7.0f; break;
    case P_DRUM_SWING: m->drum_swing = v * 0.033f; break;               /* up to a third of a sixteenth */
    case P_DRUM_TUNE: m->drum_rate = powf(2.0f, (v - 5.0f) / 10.0f); break;   /* +-half an octave */
    case P_RELEASE: m->release_s = 0.06f + v * v * 0.03f; break;          /* 60 ms .. 3 s */
    case P_EXPR: m->expr = v * 0.1f; break;
    case P_FENV: m->fenv_amt = v * 0.1f; break;
    case P_LFO_RATE: m->lfo_hz = 0.05f * powf(2.0f, v * 0.65f); break;    /* 0.05 .. 4.5 Hz */
    case P_LFO_DEPTH: m->lfo_oct = v * 0.2f; break;                       /* up to 2 octaves */
    default:
        if (id >= P_LVL_GEN && id < P_LVL_GEN + ORR_GENS) d->lvl_gen[id - P_LVL_GEN] = v / 7.0f;
        else if (id >= P_GEN_REG && id < P_GEN_REG + ORR_GENS) m->gen_oct[id - P_GEN_REG] = (int8_t)((int)v - 2);
        else if (id >= P_GEN_LEN && id < P_GEN_LEN + ORR_GENS) m->gen_len[id - P_GEN_LEN] = powf(2.0f, (v - 5.0f) / 2.5f);
        else if (id >= P_GEN_X && id < P_GEN_X + ORR_GENS) m->gen_x[id - P_GEN_X] = (uint8_t)v;
        break;
    }
}

/* ---- commands ------------------------------------------------------------------------ */
static void do_cmd(music_t *m, const cmd_t *c)
{
    if (c->cmd == CMD_DRUM) {
        if (c->a >= 0 && c->a < DR_COUNT && c->b >= 0 && c->b < DR_STEPS && c->c >= 0 && c->c <= 2)
            m->drums[c->a][c->b] = (uint8_t)c->c;
        return;
    }
    if (c->cmd == CMD_DRUMS_ON) { m->drums_on = c->a != 0; m->drums_mine = 1; return; }
    if (c->cmd == CMD_DRUM_PRESET) {
        if (c->a >= 0 && c->a < DR_PRESETS) memcpy(m->drums, drum_presets[c->a], sizeof m->drums);
        return;
    }
    if (c->cmd == CMD_POND) {
        if (c->a >= 0 && c->a < POND_W && c->b >= 0 && c->b < POND_H && c->c >= 0 && c->c < LILY_TYPES &&
            !(c->b == STONE_R && (c->a == STONE_A_C || c->a == STONE_B_C)))
            m->pond[c->b][c->a] = (uint8_t)c->c;
        return;
    }
    switch (c->cmd) {
    case CMD_INPUT:
        m->crank_acc += c->f;
        m->layer = c->a & 3;
        m->octave = c->b;
        m->live_on = c->c;
        break;
    case CMD_PUSH: {
        if (c->a < 0 || c->a >= ORR_RINGS) break;
        ring_t *r = &m->ring[c->a];
        if (!r->used || r->dying) break;
        r->authored = 0;
        float amt = c->f / 10.0f * 0.02f;
        r->momentum = orr_clampf(r->momentum + amt, 0.0f, 1.0f);
        if (c->f < 0) r->detune = orr_clampf(r->detune + c->f * 0.5f, -20.0f, 0.0f);
        m->idle = 0;
        break;
    }
    case CMD_REC:
        if (m->rec == 0) { m->rec = 1; m->rec_n = 0; }
        else if (m->rec == 1) m->rec = 0;           /* armed, nothing played: cancel */
        else rec_close(m);
        break;
    case CMD_DUB:
        if (c->a >= 0 && c->a < ORR_RINGS && m->ring[c->a].used) {
            ring_t *r = &m->ring[c->a];
            r->dubbing = !r->dubbing;
            r->authored = 0;
            if (r->dubbing) r->momentum = 1.0f;
        }
        break;
    case CMD_KEY: m->key = ((c->a % 12) + 12) % 12; break;
    case CMD_SCALE: m->scale = ((c->a % SC_COUNT) + SC_COUNT) % SC_COUNT; drift_compose(m); break;
    case CMD_BPM:
        m->bpm = (int)orr_clampf((float)c->a, 60, 90);
        m->dsp.dly_time_s = m->dly_beats * 60.0f / (float)m->bpm;
        break;
    case CMD_MOMLEN: m->mom_len_s = orr_clampf((float)c->a, 120, 240); break;
    case CMD_GLIDE: m->glide_s = orr_clampf((float)c->a, 0, 200) * 0.001f; break;
    case CMD_MIX: m->osc_mix = orr_clampf((float)c->a, 0, 100) * 0.01f; break;
    case CMD_SPEAKER: m->dsp.speaker = c->a ? 1.0f : 0.0f; break;
    case CMD_TILT:
        m->tilt_x = orr_clampf(c->f, -1, 1); m->tilt_y = orr_clampf(c->g, -1, 1);
        m->dsp.dly_fb = orr_clampf(m->fb_base + 0.1f * m->tilt_y, 0.0f, 0.8f);
        break;
    case CMD_GEN_ON: if (c->a >= 0 && c->a < ORR_GENS) { m->gen_on[c->a] = (uint8_t)(c->b != 0); m->gen_mine[c->a] = 1; } break;
    case CMD_GEN_DENS: if (c->a >= 0 && c->a < ORR_GENS) { m->gen_dens[c->a] = (uint8_t)orr_clampf((float)c->b, 0, 10); m->gen_mine[c->a] = 1; } break;
    case CMD_SCENE: m->stopped = 0; scene_load(m, c->a, 0); break;
    case CMD_TRANSPORT:
        if (!c->a) {                                 /* stop: every voice rings out */
            m->stopped = 1;
            for (int i = 0; i < ORR_VOICES; i++) dsp_release(&m->dsp.v[i], 1.5f);
            m->drums_on = 0;
        } else {                                     /* start from the top, mix kept */
            m->stopped = 0;
            if (m->scene >= 0) { m->drums_saved = (uint8_t)m->drums_on; scene_load(m, m->scene, 1); }   /* TANK takeovers kept */
            else for (int i = 0; i < ORR_RINGS; i++) m->ring[i].pos = 0;
            m->end_fade = 1.0f; m->ended = 0; m->idle = 0;
        }
        break;
    case CMD_ALBUM: m->album = c->a != 0; break;
    case CMD_TOUCH: m->idle = 0; if (m->ended || m->end_fade < 1.0f) { m->ended = 0; m->end_fade = 1.0f; } break;
    case CMD_SAMPLE:
        if (c->a >= 0 && c->a < ORR_RINGS && m->ring[c->a].used) {
            memcpy(m->ring[c->a].sample, m->mic_buf, sizeof m->mic_buf);
            m->ring[c->a].has_sample = 1;
            chan_off(&m->ring[c->a].ch, c->a, 0.05f);   /* restart on the new waveform */
        }
        break;
    case CMD_STAGE_OUT: stage_out(m); break;
    case CMD_STAGE_IN: stage_in(m); break;
    case CMD_CLEAR:
        for (int i = 0; i < ORR_RINGS; i++) ring_clear(m, i);
        m->scene = -1; album_mix(m, 0); break;
    case CMD_PARAM: param_set(m, c->a, c->b); break;
    default: break;
    }
}

/* ---- the control frame ------------------------------------------------------------- */
static void control_frame(music_t *m)
{
    m->frame++;
    if (m->stopped) goto snapshot;                  /* STOP: time stands still, the screen doesn't */
    m->lfo_ph += m->lfo_hz / ORR_FPS; if (m->lfo_ph >= 1.0f) m->lfo_ph -= 1.0f;
    live_frame(m);
    rings_frame(m);
    scene_frame(m);
    chord_frame(m);
    if (m->energy > 0 || m->scene < 0 || orr_scenes[m->scene].echo_ring < 0)
        echo_listen(m, m->live_onset, m->note_deg, m->note_oct, m->energy);
    else
        echo_listen(m, m->call_onset, m->call_deg, m->call_oct, m->call_e);
    m->call_onset = 0; m->call_e = 0;
    echo_play(m);
    gen_rain(m);
    gen_silt(m);

    /* endings: no ring moving and no input for 20 s */
    int any = 0;
    for (int i = 0; i < ORR_RINGS; i++) any |= m->ring[i].used;
    if (any || m->energy > 0) m->idle = 0;
    else m->idle++;
    if (m->idle > 20 * ORR_FPS) {
        m->end_fade -= 1.0f / (15.0f * ORR_FPS);
        if (m->end_fade <= 0) {
            m->end_fade = 0;
            if (dsp_active(&m->dsp) == 0) m->ended = 1;
        }
    }

    /* the screen's snapshot */
snapshot:;
    view_t *v = &m->view;
    for (int i = 0; i < ORR_RINGS; i++) {
        ring_t *r = &m->ring[i];
        view_ring_t *vr = &v->ring[i];
        vr->used = r->used;
        vr->fading = r->used && (r->momentum < 0.35f || r->dying);
        vr->dubbing = r->dubbing;
        vr->has_sample = r->has_sample;
        vr->momentum = r->momentum;
        vr->angle = r->angle;
        vr->energy = r->ch.energy;
        vr->level = r->ch.level;
        vr->bars = r->bars;
    }
    v->live_level = m->live.level;
    v->live_on = (uint8_t)m->live_on;
    v->rec = (uint8_t)m->rec;
    v->rec_secs = m->rec == 2 ? m->rec_n / (float)ORR_FPS : 0;
    v->key = (uint8_t)m->key; v->scale = (uint8_t)m->scale; v->bpm = (uint8_t)m->bpm;
    memcpy(v->gen_on, m->gen_on, ORR_GENS);
    memcpy(v->gen_dens, m->gen_dens, ORR_GENS);
    v->avg_mom = avg_momentum(m);
    v->end_fade = m->end_fade;
    v->ended = (uint8_t)m->ended; v->stopped = (uint8_t)m->stopped;
    v->scene = (int8_t)m->scene;
    v->scene_secs = m->scene_t;
    v->album = (uint8_t)m->album;
    memcpy(v->pond, m->pond, sizeof v->pond);
    memcpy(v->pond_flash, m->pond_flash, sizeof v->pond_flash);
    v->drums_on = (uint8_t)m->drums_on; v->drum_step = (uint8_t)m->drum_step;
    memcpy(v->drums, m->drums, sizeof v->drums);
    for (int d = 0; d < DR_COUNT; d++) { if (m->drum_flash[d]) m->drum_flash[d]--; v->drum_flash[d] = m->drum_flash[d]; }
    for (int i = 0; i < POND_RIPPLES; i++) { v->ripple_x[i] = m->rip_x[i]; v->ripple_y[i] = m->rip_y[i]; v->ripple_r[i] = m->rip_r[i]; }
    m->drift_level *= 0.9f;
    v->drift_level = m->drift_level;
    v->active_voices = (uint8_t)dsp_active(&m->dsp);
    v->frame = m->frame;
}

static void sixteenth(music_t *m)
{
    if (m->tick16 % 4 == 0) harm_chord_finish(&m->chord, m->key, m->scale);   /* each beat */
    float avgm = avg_momentum(m);
    gen_mote(m);
    gen_orbit(m, avgm);
    gen_drift(m);
    gen_chime(m);
    gen_root(m);
    gen_swell(m);
    silt_sixteenth(m);
    /* DRUMS: one step a sixteenth; the off-beat sixteenths late by SWING */
    m->drum_step = (int)(m->tick16 % DR_STEPS);
    if (m->drums_on && m->end_fade > 0.0f) {
        int delay = (m->drum_step & 1) ? (int)(m->drum_swing * (float)ORR_SR * 60.0f / ((float)m->bpm * 4.0f)) : 0;
        for (int d = 0; d < DR_COUNT; d++) {
            int st = m->drums[d][m->drum_step];
            if (!st) continue;
            drums_hit(d, (st == 2 ? 1.0f : 0.6f) * m->end_fade, m->drum_rate, delay);
            m->drum_flash[d] = 6;
        }
    }
    m->tick16++;
}

void music_init(music_t *m, uint32_t seed)
{
    memset(m, 0, sizeof *m);
    dsp_init(&m->dsp);
    m->rng.s = seed ? seed : 0x5EEDu;
    m->key = 2; m->scale = SC_DORIAN; m->bpm = 72; m->octave = 0;
    m->mom_len_s = 150.0f;
    m->dly_beats = 0.75f;
    for (int p = 0; p < NPARAM; p++) param_set(m, p, param_default[p]);
    m->gen_on[GEN_MOTE] = 1;  m->gen_dens[GEN_MOTE] = 4;
    m->gen_on[GEN_CHIME] = 0; m->gen_dens[GEN_CHIME] = 3;   /* off at the start */
    m->gen_on[GEN_ROOT] = 1;  m->gen_dens[GEN_ROOT] = 4;    /* the rings' chord as bass */
    m->gen_on[GEN_RAIN] = 0;  m->gen_dens[GEN_RAIN] = 4;
    m->gen_on[GEN_SILT] = 0;  m->gen_dens[GEN_SILT] = 4;
    m->gen_on[GEN_SWELL] = 0; m->gen_dens[GEN_SWELL] = 4;
    m->gen_on[GEN_ORBIT] = 0; m->gen_dens[GEN_ORBIT] = 5;
    m->gen_on[GEN_DRIFT] = 0; m->gen_dens[GEN_DRIFT] = 3;
    m->gen_on[GEN_ECHO] = 1;  m->gen_dens[GEN_ECHO] = 5;
    memcpy(m->pond, pond_garden, sizeof m->pond);
    for (int i = 0; i < POND_RIPPLES; i++) m->rip_r[i] = -1.0f;
    drums_init(); drums_reset();
    memcpy(m->drums, drum_presets[1], sizeof m->drums);      /* PULSE, ready when DRUMS goes on */
    m->live.deg = -1;
    m->note_deg = 0;
    m->live_layer = 0;
    m->scene = -1;
    m->drum_trim = 1.0f;
    m->end_fade = 1.0f;
    m->frame_left = ORR_ENG_FRAME;
    m->s16_left = 0;
    m->dsp.dly_time_s = m->dly_beats * 60.0f / (float)m->bpm;
    for (int i = 0; i < ORR_RINGS; i++) m->ring[i].ch.deg = -1;
    piece_new(m);
    m->mote_last = 72;
}

static float bufL[ORR_BLOCK], bufR[ORR_BLOCK];
static int16_t engL[ORR_BLOCK], engR[ORR_BLOCK];

/* the engine at ORR_SR, n engine samples into int16 L/R */
static void engine_render(music_t *m, int16_t *L, int16_t *R, int n)
{
    int done = 0;
    while (done < n) {
        int len = n - done;
        if (len > ORR_BLOCK) len = ORR_BLOCK;
        if (len > m->frame_left) len = m->frame_left;
        int s16 = (int)ceilf(m->s16_left);
        if (s16 <= 0) {
            if (!m->stopped) sixteenth(m);
            m->s16_left += (float)ORR_SR * 60.0f / ((float)m->bpm * 4.0f);
            s16 = (int)ceilf(m->s16_left);
        }
        if (len > s16) len = s16;
        if (len < 1) len = 1;
        memset(bufL, 0, sizeof(float) * (size_t)len);
        memset(bufR, 0, sizeof(float) * (size_t)len);
        dsp_render(&m->dsp, bufL, bufR, len);
        drums_render(bufL, bufR, dsp_send(0), dsp_send(1), len, m->drum_lvl * m->drum_trim);
        dsp_master(&m->dsp, bufL, bufR, L + done, R + done, len);
        done += len;
        m->frame_left -= len;
        m->s16_left -= (float)len;
        if (m->frame_left <= 0) { m->frame_left += ORR_ENG_FRAME; control_frame(m); }
    }
}

/* 2x upsampling to 44.1 kHz: even outputs are engine samples, odd ones a
 * four-point (-1, 9, 9, -1)/16 interpolation, two engine samples late. */
static float up_h[2][4];
static int   up_pend;
static int16_t up_odd[2];

static int16_t clip16(float x) { return (int16_t)(x > 32767.0f ? 32767 : (x < -32768.0f ? -32768 : (int)x)); }

void music_render(music_t *m, int16_t *L, int16_t *R, int n)
{
    while (m->qt != m->qh) { do_cmd(m, &m->q[m->qt % CMDQ]); m->qt++; }
    int done = 0;
    if (up_pend && n > 0) {
        L[0] = up_odd[0]; if (R) R[0] = up_odd[1];
        up_pend = 0; done = 1;
    }
    while (done < n) {
        int k = (n - done + 1) / 2;
        if (k > ORR_BLOCK) k = ORR_BLOCK;
        engine_render(m, engL, engR, k);
        for (int i = 0; i < k; i++) {
            int16_t ev[2], od[2];
            for (int c = 0; c < 2; c++) {
                float *h = up_h[c];
                h[0] = h[1]; h[1] = h[2]; h[2] = h[3];
                h[3] = (float)(c ? engR[i] : engL[i]);
                ev[c] = (int16_t)h[1];
                od[c] = clip16((9.0f * (h[1] + h[2]) - h[0] - h[3]) * 0.0625f);
            }
            L[done] = ev[0]; if (R) R[done] = ev[1];
            done++;
            if (done < n) { L[done] = od[0]; if (R) R[done] = od[1]; done++; }
            else { up_odd[0] = od[0]; up_odd[1] = od[1]; up_pend = 1; }
        }
    }
}

/* for the host tests: what the view does not show */
int music_debug(const music_t *m, int what, int i)
{
    switch (what) {
    case 0: return m->ring[i].pos;
    case 1: return m->drift_evolved;
    case 2: return (int)m->tick16;
    case 3: return m->ring[i].has_sample;
    case 4: return m->ring[i].nframes;
    default: return 0;
    }
}
