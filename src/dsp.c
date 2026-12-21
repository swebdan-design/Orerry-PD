/*
 * ORRERY -- by Synth Centric
 * Voices and the shared space.
 */
#include "dsp.h"

#define SINE_N 1024
static float sine_tab[SINE_N + 1];

static inline float sin01(float ph)          /* ph in 0..1 */
{
    float x = ph * SINE_N;
    int i = (int)x;
    float f = x - (float)i;
    i &= SINE_N - 1;
    return sine_tab[i] + (sine_tab[i + 1] - sine_tab[i]) * f;
}

static inline float blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

static inline float wrap01(float p) { return p - (float)(int)p; }

/* ---- the shared space: buffers ---------------------------------------- */
#define NCOMB 4
#define NAP   2
/* The reverb runs at the engine rate (22.05 kHz): lengths are half the
 * 44.1 kHz design so the room keeps its size and decay time, and the damping
 * coefficient is squared to keep its corner. */
static const int comb_len[NCOMB] = { 778, 808, 745, 711 };
static const int ap_len[NAP] = { 278, 220 };
#define SPREAD 11
static float comb_buf[2][NCOMB][820];
static float ap_buf[2][NAP][300];

static int   comb_pos[2][NCOMB], ap_pos[2][NAP];
static float comb_lp[2][NCOMB];

#define DLY_MAX (ORR_SR * 2)
static float dly_buf[2][DLY_MAX];
static int   dly_w;
static float dly_ph, dly_lp[2];

static float lim_g = 1.0f;
static float spk_lp[2], tone_lp[2];
static float dc_x[2], dc_y[2];

void dsp_init(dsp_t *d)
{
    memset(d, 0, sizeof *d);
    for (int i = 0; i <= SINE_N; i++) sine_tab[i] = sinf(ORR_TAU * (float)i / SINE_N);
    memset(comb_buf, 0, sizeof comb_buf);
    memset(ap_buf, 0, sizeof ap_buf);
    memset(comb_pos, 0, sizeof comb_pos);
    memset(ap_pos, 0, sizeof ap_pos);
    memset(comb_lp, 0, sizeof comb_lp);

    memset(dly_buf, 0, sizeof dly_buf);
    dly_w = 0; dly_ph = 0; dly_lp[0] = dly_lp[1] = 0;
    lim_g = 1.0f;
    spk_lp[0] = spk_lp[1] = 0;
    tone_lp[0] = tone_lp[1] = 0;
    dc_x[0] = dc_x[1] = dc_y[0] = dc_y[1] = 0;
    d->rev_fb = 0.972f;           /* about a 10 s tail                      */
    d->rev_damp = 0.45f;          /* darkened above ~5 kHz                  */
    d->dly_time_s = 0.625f;       /* dotted eighth at 72 BPM                */
    d->dly_fb = 0.35f;
    d->master = 2.4f;
    d->lvl_live = d->lvl_rings = 1.0f;
    for (int g = 0; g < ORR_GENS; g++) d->lvl_gen[g] = 1.0f;
    d->rev_mix = 1.0f; d->dly_send = 0.6f; d->wobble = 0.0015f; d->tone = 1.0f; d->drive = 0.0f;
}

voice_t *dsp_alloc(dsp_t *d, int is_gen)
{
    voice_t *best = NULL;
    for (int i = 0; i < ORR_VOICES; i++)
        if (d->v[i].type == VT_FREE) { best = &d->v[i]; break; }
    if (is_gen && dsp_active_gen(d) >= ORR_GEN_VOICES) {
        /* the generator budget is full: steal the quietest generator note
         * (so a fading raindrop goes before a bass note that is still sounding) */
        best = NULL;
        float bq = 1e9f;
        for (int i = 0; i < ORR_VOICES; i++) {
            voice_t *v = &d->v[i];
            if (v->type == VT_FREE || !v->is_gen) continue;
            float q = v->env * v->gain * (v->releasing == 1 ? 0.25f : 1.0f);
            if (q < bq) { bq = q; best = v; }
        }
    }
    if (!best) {
        /* pool full: steal the oldest releasing voice, else the oldest gen */
        for (int i = 0; i < ORR_VOICES; i++)
            if (d->v[i].releasing && (!best || d->v[i].age > best->age)) best = &d->v[i];
        if (!best)
            for (int i = 0; i < ORR_VOICES; i++)
                if (d->v[i].is_gen && (!best || d->v[i].age > best->age)) best = &d->v[i];
        if (!best) best = &d->v[0];
    }
    memset(best, 0, sizeof *best);
    best->is_gen = (uint8_t)is_gen;
    best->detune = 1.0f;
    best->mix = 0.7f;
    best->gain_k = 1.0f - expf(-1.0f / (0.005f * ORR_SR));   /* 5 ms smoothing */
    best->res = 0.4f;
    best->cut = best->cut_target = 1000.0f;
    best->send = 0.5f;
    best->env = 0.0f;
    best->level = 1.0f;
    return best;
}

void dsp_release(voice_t *v, float seconds)
{
    if (v->type == VT_FREE) return;
    v->releasing = 1;
    v->gain_target = 0.0f;
    if (seconds < 0.002f) seconds = 0.002f;
    v->gain_k = 1.0f - expf(-1.0f / (seconds * 0.25f * ORR_SR));
    v->env_rel = expf(-1.0f / (seconds * 0.25f * ORR_SR));
}

int dsp_active(const dsp_t *d)
{
    int n = 0;
    for (int i = 0; i < ORR_VOICES; i++) n += d->v[i].type != VT_FREE;
    return n;
}

int dsp_active_gen(const dsp_t *d)
{
    int n = 0;
    for (int i = 0; i < ORR_VOICES; i++) n += d->v[i].type != VT_FREE && d->v[i].is_gen;
    return n;
}

static float tc(float seconds) { return expf(-1.0f / (seconds * ORR_SR)); }

voice_t *dsp_note(dsp_t *d, int type, float hz, float vel, float pan, int gen_id)
{
    voice_t *v = dsp_alloc(d, 1);
    v->type = (uint8_t)type;
    v->gen_id = (uint8_t)gen_id;
    v->freq = v->freq_target = hz;
    v->pan = pan;
    v->gain = v->gain_target = vel;
    v->env = 0.0f;
    v->glide = 1.0f;
    switch (type) {
    case VT_BELL:
        v->env_att = 1.0f - tc(0.040f); v->env_rel = tc(2.0f / 4.6f);
        v->send = 0.75f; break;
    case VT_PLUCK:
        v->env_att = 1.0f - tc(0.002f); v->env_rel = tc(0.9f / 4.6f);
        v->cut = v->cut_target = 400.0f; v->fenv = 1.0f; v->fenv_dec = tc(0.12f);
        v->fenv_amt = 3200.0f; v->res = 0.25f; v->mix = 0.0f; v->send = 0.6f; break;
    case VT_ACID:
        v->env_att = 1.0f - tc(0.004f); v->env_rel = tc(0.5f / 4.6f);
        v->cut = v->cut_target = 260.0f; v->fenv = 1.0f; v->fenv_dec = tc(0.45f);
        v->fenv_amt = 1100.0f * vel; v->res = 0.62f; v->mix = 1.0f; v->send = 0.45f;
        v->glide = 1.0f - tc(0.06f); break;
    case VT_ECHO:
        v->env_att = 1.0f - tc(0.06f); v->env_rel = tc(1.4f / 4.6f);
        v->cut = v->cut_target = 900.0f; v->res = 0.35f; v->mix = 0.7f;
        v->detune = 1.0035f; v->send = 0.6f; break;
    case VT_FMBELL:
        v->env_att = 1.0f - tc(0.001f); v->env_rel = tc(3.0f / 4.6f);
        v->fenv = 1.0f; v->fenv_dec = tc(0.6f); v->send = 0.8f; break;
    case VT_BASS:
        v->env_att = 1.0f - tc(0.012f); v->env_rel = tc(1.8f / 4.6f);
        v->send = 0.15f; v->pan = 0.0f; break;
    case VT_PIZZ:
        v->env_att = 1.0f - tc(0.0015f); v->env_rel = tc(0.22f / 4.6f);
        v->cut = v->cut_target = 700.0f; v->fenv = 1.0f; v->fenv_dec = tc(0.05f);
        v->fenv_amt = 4200.0f; v->res = 0.2f; v->mix = 0.6f; v->send = 0.7f; break;
    case VT_BUBBLE:
        v->env_att = 1.0f - tc(0.003f); v->env_rel = tc(0.16f / 4.6f);
        v->freq = hz * 0.55f; v->glide = 1.0f - tc(0.035f); v->send = 0.65f; break;
    case VT_PAD:
        v->env_att = 1.0f - tc(0.5f); v->env_rel = tc(4.5f / 4.6f);
        v->cut = 250.0f; v->cut_target = 1400.0f; v->res = 0.15f; v->mix = 1.0f;
        v->detune = 1.006f; v->send = 0.85f; break;
    default: break;
    }
    return v;
}

/* one voice into L/R (dry) and SL/SR (send) */
static void voice_run(voice_t *v, float *L, float *R, float *SL, float *SR, int n)
{
    const float inv_sr = 1.0f / ORR_SR;
    float pl = 0.5f * (1.0f - v->pan), pr = 0.5f * (1.0f + v->pan);
    float lv = v->level;
    pl *= lv; pr *= lv;
    float sl = pl * v->send, sr = pr * v->send;
    int one_shot = v->type != VT_DRONE;
    /* filter coefficients once a block (32 samples, 0.7 ms): zero-delay-feedback
     * SVF, g = tan(pi fc / sr) */
    float fa1 = 0, fa2 = 0, fa3 = 0;
    if (v->type == VT_DRONE || v->type == VT_PLUCK || v->type == VT_ACID || v->type == VT_ECHO ||
        v->type == VT_PIZZ || v->type == VT_PAD) {
        float fc = orr_clampf(v->cut + v->fenv * v->fenv_amt, 30.0f, 0.42f * ORR_SR);
        float w = fc * inv_sr * 0.5f;
        float g = sin01(w) / sin01(w + 0.25f);
        float k = 2.0f * (1.0f - 0.92f * v->res);
        fa1 = 1.0f / (1.0f + g * (g + k));
        fa2 = g * fa1; fa3 = g * fa2;
    }
    for (int i = 0; i < n; i++) {
        v->freq += (v->freq_target - v->freq) * v->glide;
        v->gain += (v->gain_target - v->gain) * v->gain_k;
        float s;
        float dt = v->freq * inv_sr;
        switch (v->type) {
        case VT_BELL: {
            s = sin01(v->ph1) * 0.8f + sin01(wrap01(v->ph1 * 2.0f)) * 0.12f;
            v->ph1 = wrap01(v->ph1 + dt);
            break;
        }
        case VT_FMBELL: {
            float idx = 2.2f * v->fenv;
            v->fenv *= v->fenv_dec;
            float m = sin01(v->phm) * idx;
            float p = v->ph1 + m * 0.159f;
            s = sin01(wrap01(p + 4.0f)) * 0.7f;
            v->ph1 = wrap01(v->ph1 + dt);
            v->phm = wrap01(v->phm + dt * 3.5f);
            break;
        }
        case VT_BASS: {
            float a = sin01(v->ph1) + 0.22f * sin01(wrap01(v->ph1 * 2.0f));
            s = a / (1.0f + 0.35f * fabsf(a));
            v->ph1 = wrap01(v->ph1 + dt);
            break;
        }
        case VT_BUBBLE: {
            s = sin01(v->ph1) * 0.8f;
            v->ph1 = wrap01(v->ph1 + dt);
            break;
        }
        default: {
            float s1, s2;
            if (v->sample) {
                float pos = v->sample_pos;
                int ip = (int)pos;
                float f = pos - (float)ip;
                int j = ip + 1 >= v->sample_len ? 0 : ip + 1;
                s1 = (v->sample[ip] + (v->sample[j] - v->sample[ip]) * f) * (1.0f / 32768.0f);
                v->sample_pos += v->freq / v->sample_base_hz * ((float)ORR_MIC_SR / ORR_SR);
                while (v->sample_pos >= (float)v->sample_len) v->sample_pos -= (float)v->sample_len;
                s2 = s1;
            } else {
                /* square = the saw half a cycle on, minus the saw: the same
                 * band-limited wave with three BLEPs per oscillator, not four */
                float ma = 2.0f * v->mix - 1.0f, mb = 1.0f - v->mix;
                float h1 = wrap01(v->ph1 + 0.5f);
                float saw1 = 2.0f * v->ph1 - 1.0f - blep(v->ph1, dt);
                float sawh1 = 2.0f * h1 - 1.0f - blep(h1, dt);
                float dt2 = dt * v->detune;
                float h2 = wrap01(v->ph2 + 0.5f);
                float saw2 = 2.0f * v->ph2 - 1.0f - blep(v->ph2, dt2);
                float sawh2 = 2.0f * h2 - 1.0f - blep(h2, dt2);
                s1 = saw1 * ma + sawh1 * mb;
                s2 = saw2 * ma + sawh2 * mb;
                v->ph1 = wrap01(v->ph1 + dt);
                v->ph2 = wrap01(v->ph2 + dt2);
            }
            float x = (s1 + s2) * 0.5f;
            if (v->sub > 0.0f) {                     /* sub-oscillator, an octave down */
                x += sin01(v->phm) * v->sub * 0.6f;
                v->phm = wrap01(v->phm + dt * 0.5f);
            }
            /* state-variable low-pass (coefficients from the block start) */
            if (v->fenv_amt > 0) v->fenv *= v->fenv_dec;
            v->cut += (v->cut_target - v->cut) * 0.004f;
            float a1 = fa1, a2 = fa2, a3 = fa3;
            float v3 = x - v->bp;
            float v1 = a1 * v->lp + a2 * v3;
            float v2 = v->bp + a2 * v->lp + a3 * v3;
            v->lp = 2.0f * v1 - v->lp;
            v->bp = 2.0f * v2 - v->bp;
            s = v2;
            break;
        }
        }
        if (one_shot) {
            if (!v->releasing) {
                v->env += (1.0f - v->env) * v->env_att;
                if (v->env > 0.995f) v->releasing = 2;     /* attack done: decay */
            } else {
                v->env *= v->env_rel;
            }
            s *= v->env;
        }
        s *= v->gain;
        L[i] += s * pl; R[i] += s * pr;
        SL[i] += s * sl; SR[i] += s * sr;
    }
    v->age++;
    /* free a voice once it has faded out */
    if (one_shot) {
        if (v->releasing && v->env < 0.0008f) v->type = VT_FREE;
    } else if (v->releasing && v->gain < 0.0005f) {
        v->type = VT_FREE;
    }
}

static float sendL[ORR_BLOCK * 64], sendR[ORR_BLOCK * 64];

void dsp_render(dsp_t *d, float *L, float *R, int n)
{
    memset(sendL, 0, sizeof(float) * n);
    memset(sendR, 0, sizeof(float) * n);
    for (int i = 0; i < ORR_VOICES; i++) {
        voice_t *v = &d->v[i];
        if (v->type == VT_FREE) continue;
        /* the mixer: generators by id; drones are rings (100..103) or live (104) */
        v->level = v->gen_id < ORR_GENS ? d->lvl_gen[v->gen_id] :
                   v->gen_id == 104 ? d->lvl_live : d->lvl_rings;
        voice_run(v, L, R, sendL, sendR, n);
    }
}

/* the reverb for a whole block, one comb or allpass at a time, so each
 * delay line's position and state stay in registers */
static void rev_block(int c, const float *x, float *out, int n, float fb, float damp)
{
    for (int i = 0; i < n; i++) out[i] = 0.0f;
    for (int k = 0; k < NCOMB; k++) {
        int len = comb_len[k] + (c ? SPREAD : 0);
        float *b = comb_buf[c][k];
        int p = comb_pos[c][k];
        float lp = comb_lp[c][k];
        for (int i = 0; i < n; i++) {
            float y = b[p];
            lp = y * (1.0f - damp) + lp * damp;
            b[p] = x[i] + lp * fb;
            if (++p >= len) p = 0;
            out[i] += y;
        }
        comb_pos[c][k] = p; comb_lp[c][k] = lp;
    }
    for (int k = 0; k < NAP; k++) {
        int len = ap_len[k] + (c ? SPREAD : 0);
        float *b = ap_buf[c][k];
        int p = ap_pos[c][k];
        for (int i = 0; i < n; i++) {
            float bo = b[p];
            float a = out[i];
            b[p] = a + bo * 0.5f;
            out[i] = bo - a;
            if (++p >= len) p = 0;
        }
        ap_pos[c][k] = p;
    }
}

void dsp_master(dsp_t *d, const float *L, const float *R,
                int16_t *outL, int16_t *outR, int n)
{
    static float rx[2][ORR_BLOCK], rw[2][ORR_BLOCK], dl[2][ORR_BLOCK];
    float fb = d->rev_fb, damp = d->rev_damp * d->rev_damp;   /* 22.05 kHz */
    int dly_len = (int)(orr_clampf(d->dly_time_s, 0.05f, 1.95f) * ORR_SR);
    float dsend = d->dly_send, dfb = d->dly_fb, wobd = d->wobble * ORR_SR;
    if (n > ORR_BLOCK) n = ORR_BLOCK;
    /* 1. the tape delay, and the reverb's input */
    for (int i = 0; i < n; i++) {
        dly_ph += 0.3f / ORR_SR; if (dly_ph >= 1.0f) dly_ph -= 1.0f;
        float rd = (float)dly_w - (float)dly_len - wobd * sin01(dly_ph);
        if (rd < 0) rd += DLY_MAX;
        if (rd < 0) rd += DLY_MAX;
        int r0 = (int)rd; float rf = rd - (float)r0;
        int r1 = r0 + 1 >= DLY_MAX ? 0 : r0 + 1;
        float y0 = dly_buf[0][r0] + (dly_buf[0][r1] - dly_buf[0][r0]) * rf;
        float y1 = dly_buf[1][r0] + (dly_buf[1][r1] - dly_buf[1][r0]) * rf;
        dly_lp[0] += (y0 - dly_lp[0]) * 0.58f;      /* tape darkening (0.35 at 44.1 kHz) */
        dly_lp[1] += (y1 - dly_lp[1]) * 0.58f;
        dly_buf[0][dly_w] = sendL[i] * dsend + dly_lp[1] * dfb;   /* ping-pong */
        dly_buf[1][dly_w] = sendR[i] * dsend + dly_lp[0] * dfb;
        if (++dly_w >= DLY_MAX) dly_w = 0;
        dl[0][i] = dly_lp[0]; dl[1][i] = dly_lp[1];
        rx[0][i] = (sendL[i] + dly_lp[0] * 0.7f) * 0.18f;
        rx[1][i] = (sendR[i] + dly_lp[1] * 0.7f) * 0.18f;
    }
    /* 2. the reverb, a block at a time */
    rev_block(0, rx[0], rw[0], n, fb, damp);
    rev_block(1, rx[1], rw[1], n, fb, damp);
    /* 3. the master stage */
    float spk_k = 1.0f - expf(-ORR_TAU * 120.0f / ORR_SR);
    float spk = 0.7f * d->speaker, mas = d->master, tone = d->tone, drive = d->drive, rmix = d->rev_mix;
    float dk = 1.0f + 3.0f * drive, dg = 1.0f + 0.5f * drive;
    for (int i = 0; i < n; i++) {
        float o[2] = { L[i] + rw[0][i] * rmix + dl[0][i] * 0.35f, R[i] + rw[1][i] * rmix + dl[1][i] * 0.35f };
        for (int c = 0; c < 2; c++) {
            float y = o[c] - dc_x[c] + 0.999f * dc_y[c];          /* DC blocker */
            dc_x[c] = o[c]; dc_y[c] = y;
            spk_lp[c] += (y - spk_lp[c]) * spk_k;                 /* speaker: less below ~120 Hz */
            y = (y - spk_lp[c] * spk) * mas;
            if (tone < 1.0f) { tone_lp[c] += (y - tone_lp[c]) * tone; y = tone_lp[c]; }   /* TONE */
            if (drive > 0.0f) y = y * dk / (1.0f + fabsf(y) * dk) * dg;                  /* DRIVE */
            o[c] = y;
        }
        /* soft limiter: fast attack, slow release, then a gentle clip */
        float a0 = fabsf(o[0]), a1 = fabsf(o[1]);
        float pk = a0 > a1 ? a0 : a1;
        if (pk * lim_g > 0.8f) lim_g = 0.8f / pk;
        else lim_g += (1.0f - lim_g) * 0.00006f;
        for (int c = 0; c < 2; c++) {
            float x = o[c] * lim_g;
            x = x / (1.0f + fabsf(x) * 0.25f) * 1.25f;   /* soft knee, ~unity small */
            x = orr_clampf(x, -1.0f, 1.0f);
            int16_t s = (int16_t)(x * 28500.0f);   /* -1 dB: room for the 2x upsampler's overshoot */
            if (c == 0) outL[i] = s; else if (outR) outR[i] = s;
        }
    }
}
