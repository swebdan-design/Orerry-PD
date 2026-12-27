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
static float comb_buf[1][NCOMB][820];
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
    d->trim_rings = 1.0f; d->warm = 0.0f; d->trim_master = 1.0f;
    for (int g = 0; g < ORR_GENS; g++) d->trim_gen[g] = 1.0f;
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
    if (d->warm > 0.0f) switch (type) {           /* the album: slow and warm */
    case VT_BELL:   v->env_att = 1.0f - tc(0.18f); v->env_rel = tc(3.2f / 4.6f); v->send = 0.9f; break;
    case VT_PLUCK:  v->env_att = 1.0f - tc(0.012f); v->fenv_amt *= 0.4f; v->env_rel = tc(1.4f / 4.6f); v->send = 0.75f; break;
    case VT_ACID:   v->fenv_amt *= 0.55f; v->res = 0.45f; break;
    case VT_FMBELL: v->env_att = 1.0f - tc(0.03f); v->send = 0.9f; break;
    case VT_ECHO:   v->env_att = 1.0f - tc(0.15f); v->cut = v->cut_target = 700.0f; break;
    default: break;
    }
    return v;
}

/* one voice into L/R (dry) and SL/SR (send).  Three passes over the block,
 * so the voice type is decided once a block, not once a sample:
 *   1. pitch glide -> phase increment per sample
 *   2. the oscillator (and filter) for this voice type
 *   3. envelope, gain, pan and the sends */
static float vb_dt[ORR_BLOCK], vb_s[ORR_BLOCK];
static void voice_run(voice_t *v, float *L, float *R, float *SL, float *SR, int n)
{
    const float inv_sr = 1.0f / ORR_SR;
    float pl = 0.5f * (1.0f - v->pan), pr = 0.5f * (1.0f + v->pan);
    float lv = v->level;
    pl *= lv; pr *= lv;
    float sl = pl * v->send, sr = pr * v->send;
    int one_shot = v->type != VT_DRONE;
    float *dtb = vb_dt, *sb = vb_s;
    if (n > ORR_BLOCK) n = ORR_BLOCK;

    /* 1. pitch */
    {
        float f = v->freq, ft = v->freq_target, gl = v->glide;
        for (int i = 0; i < n; i++) { f += (ft - f) * gl; dtb[i] = f * inv_sr; }
        v->freq = f;
    }

    /* 2. the oscillator */
    switch (v->type) {
    case VT_BELL: {
        float ph = v->ph1;
        for (int i = 0; i < n; i++) {
            sb[i] = sin01(ph) * 0.8f + sin01(wrap01(ph * 2.0f)) * 0.12f;
            ph = wrap01(ph + dtb[i]);
        }
        v->ph1 = ph;
        break;
    }
    case VT_FMBELL: {
        float ph = v->ph1, phm = v->phm, fe = v->fenv, fd = v->fenv_dec;
        for (int i = 0; i < n; i++) {
            float idx = 2.2f * fe;
            fe *= fd;
            float m = sin01(phm) * idx;
            sb[i] = sin01(wrap01(ph + m * 0.159f + 4.0f)) * 0.7f;
            ph = wrap01(ph + dtb[i]);
            phm = wrap01(phm + dtb[i] * 3.5f);
        }
        v->ph1 = ph; v->phm = phm; v->fenv = fe;
        break;
    }
    case VT_BASS: {
        float ph = v->ph1;
        for (int i = 0; i < n; i++) {
            float a = sin01(ph) + 0.22f * sin01(wrap01(ph * 2.0f));
            float aa = fabsf(a);
            sb[i] = a * (1.0f - 0.35f * aa + 0.12f * aa * aa);   /* ~ a / (1 + 0.35|a|), no divide */
            ph = wrap01(ph + dtb[i]);
        }
        v->ph1 = ph;
        break;
    }
    case VT_BUBBLE: {
        float ph = v->ph1;
        for (int i = 0; i < n; i++) { sb[i] = sin01(ph) * 0.8f; ph = wrap01(ph + dtb[i]); }
        v->ph1 = ph;
        break;
    }
    default: {
        /* filter coefficients once a block: zero-delay-feedback SVF, g = tan(pi fc / sr) */
        float fc = orr_clampf(v->cut + v->fenv * v->fenv_amt, 30.0f, 0.42f * ORR_SR);
        float w = fc * inv_sr * 0.5f;
        float g = sin01(w) / sin01(w + 0.25f);
        float k = 2.0f * (1.0f - 0.92f * v->res);
        float a1 = 1.0f / (1.0f + g * (g + k));
        float a2 = g * a1, a3 = g * a2;
        float lp = v->lp, bp = v->bp;
        if (v->sample) {
            float pos = v->sample_pos, slen = (float)v->sample_len;
            float step = v->freq / v->sample_base_hz * ((float)ORR_MIC_SR / ORR_SR);
            for (int i = 0; i < n; i++) {
                int ip = (int)pos;
                float f = pos - (float)ip;
                int j = ip + 1 >= v->sample_len ? 0 : ip + 1;
                sb[i] = (v->sample[ip] + (v->sample[j] - v->sample[ip]) * f) * (1.0f / 32768.0f);
                pos += step;
                while (pos >= slen) pos -= slen;
            }
            v->sample_pos = pos;
        } else {
            /* square = the saw half a cycle on, minus the saw: three BLEPs per oscillator */
            float ma = 2.0f * v->mix - 1.0f, mb = 1.0f - v->mix, det = v->detune;
            float p1 = v->ph1, p2 = v->ph2;
            for (int i = 0; i < n; i++) {
                float dt = dtb[i], dt2 = dt * det;
                float h1 = wrap01(p1 + 0.5f), h2 = wrap01(p2 + 0.5f);
                float saw1 = 2.0f * p1 - 1.0f - blep(p1, dt);
                float sawh1 = 2.0f * h1 - 1.0f - blep(h1, dt);
                float saw2 = 2.0f * p2 - 1.0f - blep(p2, dt2);
                float sawh2 = 2.0f * h2 - 1.0f - blep(h2, dt2);
                sb[i] = ((saw1 + saw2) * ma + (sawh1 + sawh2) * mb) * 0.5f;
                p1 = wrap01(p1 + dt);
                p2 = wrap01(p2 + dt2);
            }
            v->ph1 = p1; v->ph2 = p2;
        }
        if (v->sub > 0.0f) {                     /* sub-oscillator, an octave down */
            float phm = v->phm, sa = v->sub * 0.6f;
            for (int i = 0; i < n; i++) { sb[i] += sin01(phm) * sa; phm = wrap01(phm + dtb[i] * 0.5f); }
            v->phm = phm;
        }
        /* state-variable filter: v2 is the low pass, v1 the band pass,
         * x - k v1 - v2 the high pass (SYNTH > FILTER); one loop per type */
        if (v->ftype == 1) {
            for (int i = 0; i < n; i++) {
                float v3 = sb[i] - bp;
                float v1 = a1 * lp + a2 * v3;
                float v2 = bp + a2 * lp + a3 * v3;
                lp = 2.0f * v1 - lp;
                bp = 2.0f * v2 - bp;
                sb[i] = v1 * 1.4f;
            }
        } else if (v->ftype == 2) {
            for (int i = 0; i < n; i++) {
                float x = sb[i];
                float v3 = x - bp;
                float v1 = a1 * lp + a2 * v3;
                float v2 = bp + a2 * lp + a3 * v3;
                lp = 2.0f * v1 - lp;
                bp = 2.0f * v2 - bp;
                sb[i] = x - k * v1 - v2;
            }
        } else {
            for (int i = 0; i < n; i++) {
                float v3 = sb[i] - bp;
                float v1 = a1 * lp + a2 * v3;
                float v2 = bp + a2 * lp + a3 * v3;
                lp = 2.0f * v1 - lp;
                bp = 2.0f * v2 - bp;
                sb[i] = v2;
            }
        }
        v->lp = lp; v->bp = bp;
        /* filter envelope and cutoff glide, per sample as before */
        if (v->fenv_amt > 0) { float fd = v->fenv_dec, fe = v->fenv; for (int i = 0; i < n; i++) fe *= fd; v->fenv = fe; }
        { float c = v->cut, ct = v->cut_target; for (int i = 0; i < n; i++) c += (ct - c) * 0.004f; v->cut = c; }
        break;
    }
    }

    /* 3. envelope, gain, mix */
    {
        float gain = v->gain, gt = v->gain_target, gk = v->gain_k;
        float env = v->env, ea = v->env_att, er = v->env_rel;
        int rel = v->releasing;
        for (int i = 0; i < n; i++) {
            gain += (gt - gain) * gk;
            float s = sb[i];
            if (one_shot) {
                if (!rel) {
                    env += (1.0f - env) * ea;
                    if (env > 0.995f) rel = 2;     /* attack done: decay */
                } else {
                    env *= er;
                }
                s *= env;
            }
            s *= gain;
            L[i] += s * pl; R[i] += s * pr;
            SL[i] += s * sl; SR[i] += s * sr;
        }
        v->gain = gain; v->env = env; v->releasing = rel;
    }
    v->age++;
    /* free a voice once it has faded out */
    if (one_shot) {
        if (v->releasing && v->env < 0.0008f) v->type = VT_FREE;
    } else if (v->releasing && v->gain < 0.0005f) {
        v->type = VT_FREE;
    }
}

static float sendL[ORR_BLOCK], sendR[ORR_BLOCK];

float *dsp_send(int c) { return c ? sendR : sendL; }

void dsp_render(dsp_t *d, float *L, float *R, int n)
{
    memset(sendL, 0, sizeof(float) * n);
    memset(sendR, 0, sizeof(float) * n);
    for (int i = 0; i < ORR_VOICES; i++) {
        voice_t *v = &d->v[i];
        if (v->type == VT_FREE) continue;
        /* the mixer: generators by id; drones are rings (100..103) or live (104) */
        v->level = v->gen_id < ORR_GENS ? d->lvl_gen[v->gen_id] * d->trim_gen[v->gen_id] :
                   v->gen_id == 104 ? d->lvl_live : d->lvl_rings * d->trim_rings;
        voice_run(v, L, R, sendL, sendR, n);
    }
}

/* the reverb for a whole block: one set of combs for both sides (the
 * send is summed to mono), then each side its own allpass chain, fed a
 * different mix of the combs, for width.  Half the cost of two networks. */
static void rev_block(const float *x, float *outL, float *outR, int n, float fb, float damp)
{
    for (int i = 0; i < n; i++) { outL[i] = 0.0f; outR[i] = 0.0f; }
    for (int k = 0; k < NCOMB; k++) {
        int len = comb_len[k];
        float *b = comb_buf[0][k];
        int p = comb_pos[0][k];
        float lp = comb_lp[0][k];
        float sg = (k & 1) ? -1.0f : 1.0f;
        for (int i = 0; i < n; i++) {
            float y = b[p];
            lp = y * (1.0f - damp) + lp * damp;
            b[p] = x[i] + lp * fb;
            if (++p >= len) p = 0;
            outL[i] += y;
            outR[i] += y * sg;
        }
        comb_pos[0][k] = p; comb_lp[0][k] = lp;
    }
    for (int c = 0; c < 2; c++) {
        float *out = c ? outR : outL;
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
}

void dsp_master(dsp_t *d, const float *L, const float *R,
                int16_t *outL, int16_t *outR, int n)
{
    /* every state variable is held in a local for the block: globals cost an
     * address load each time on the device build */
    static float rx[2][ORR_BLOCK], rw[2][ORR_BLOCK], dl[2][ORR_BLOCK];
    float fb = d->rev_fb, damp = d->rev_damp * d->rev_damp;   /* 22.05 kHz */
    int dly_len = (int)(orr_clampf(d->dly_time_s, 0.05f, 1.95f) * ORR_SR);
    float dsend = d->dly_send, dfb = d->dly_fb, wobd = d->wobble * ORR_SR;
    if (n > ORR_BLOCK) n = ORR_BLOCK;
    /* 1. the tape delay, and the reverb's input; the wobble (0.3 Hz) once a
     *    block, interpolated across it */
    float wob0 = wobd * sin01(dly_ph);
    dly_ph += 0.3f * (float)n / ORR_SR; if (dly_ph >= 1.0f) dly_ph -= 1.0f;
    float wstep = (wobd * sin01(dly_ph) - wob0) / (float)n;
    {
        float *b0 = dly_buf[0], *b1 = dly_buf[1];
        const float *sl = sendL, *sr = sendR;
        float lp0 = dly_lp[0], lp1 = dly_lp[1];
        int w = dly_w;
        float *rx0 = rx[0], *dl0 = dl[0], *dl1 = dl[1];
        for (int i = 0; i < n; i++) {
            float rd = (float)w - (float)dly_len - (wob0 + wstep * (float)i);
            if (rd < 0) rd += DLY_MAX;
            if (rd < 0) rd += DLY_MAX;
            int r0 = (int)rd; float rf = rd - (float)r0;
            if (r0 >= DLY_MAX) r0 -= DLY_MAX;            /* rd just under 0 rounds up to DLY_MAX */
            int r1 = r0 + 1 >= DLY_MAX ? 0 : r0 + 1;
            float y0 = b0[r0] + (b0[r1] - b0[r0]) * rf;
            float y1 = b1[r0] + (b1[r1] - b1[r0]) * rf;
            lp0 += (y0 - lp0) * 0.58f;                   /* tape darkening (0.35 at 44.1 kHz) */
            lp1 += (y1 - lp1) * 0.58f;
            b0[w] = sl[i] * dsend + lp1 * dfb;            /* ping-pong */
            b1[w] = sr[i] * dsend + lp0 * dfb;
            if (++w >= DLY_MAX) w = 0;
            dl0[i] = lp0; dl1[i] = lp1;
            rx0[i] = (sl[i] + sr[i] + (lp0 + lp1) * 0.7f) * (0.18f * 0.7f);   /* the reverb's mono send */
        }
        dly_lp[0] = lp0; dly_lp[1] = lp1; dly_w = w;
    }
    /* 2. the reverb, a block at a time */
    rev_block(rx[0], rw[0], rw[1], n, fb, damp);
    /* 3. the master stage */
    static float spk_k;
    if (spk_k == 0.0f) spk_k = 1.0f - expf(-ORR_TAU * 120.0f / ORR_SR);
    float spk = 0.7f * d->speaker, mas = d->master * d->trim_master, tone = d->tone, drive = d->drive, rmix = d->rev_mix;
    if (d->warm > 0.0f) { tone *= 0.55f; rmix *= 1.35f; }   /* the album: a warm top (~2.8 kHz), more room */
    float dk = 1.0f + 3.0f * drive, dg = 1.0f + 0.5f * drive;
    float dcx0 = dc_x[0], dcx1 = dc_x[1], dcy0 = dc_y[0], dcy1 = dc_y[1];
    float sp0 = spk_lp[0], sp1 = spk_lp[1], tl0 = tone_lp[0], tl1 = tone_lp[1], lg = lim_g;
    const float *rw0 = rw[0], *rw1 = rw[1], *dl0 = dl[0], *dl1 = dl[1];
    for (int i = 0; i < n; i++) {
        float o0 = L[i] + rw0[i] * rmix + dl0[i] * 0.35f;
        float o1 = R[i] + rw1[i] * rmix + dl1[i] * 0.35f;
        float y0 = o0 - dcx0 + 0.999f * dcy0; dcx0 = o0; dcy0 = y0;      /* DC blocker */
        float y1 = o1 - dcx1 + 0.999f * dcy1; dcx1 = o1; dcy1 = y1;
        if (spk > 0.0f) {                                                 /* speaker: less below ~120 Hz */
            sp0 += (y0 - sp0) * spk_k; y0 -= sp0 * spk;
            sp1 += (y1 - sp1) * spk_k; y1 -= sp1 * spk;
        }
        y0 *= mas; y1 *= mas;
        if (tone < 1.0f) { tl0 += (y0 - tl0) * tone; y0 = tl0; tl1 += (y1 - tl1) * tone; y1 = tl1; }   /* TONE */
        if (drive > 0.0f) {                                               /* DRIVE */
            y0 = y0 * dk / (1.0f + fabsf(y0) * dk) * dg;
            y1 = y1 * dk / (1.0f + fabsf(y1) * dk) * dg;
        }
        /* soft limiter: fast attack, slow release, then a gentle clip */
        float a0 = fabsf(y0), a1 = fabsf(y1);
        float pk = a0 > a1 ? a0 : a1;
        if (pk * lg > 0.8f) lg = 0.8f / pk;
        else lg += (1.0f - lg) * 0.00006f;
        float x0 = orr_clampf(y0 * lg, -1.5f, 1.5f), x1 = orr_clampf(y1 * lg, -1.5f, 1.5f);
        x0 = x0 - 0.148148f * x0 * x0 * x0;          /* soft knee, no divide: unity small, 1.0 at 1.5 */
        x1 = x1 - 0.148148f * x1 * x1 * x1;
        outL[i] = (int16_t)(x0 * 28500.0f);          /* -1 dB: room for the 2x upsampler's overshoot */
        if (outR) outR[i] = (int16_t)(x1 * 28500.0f);
    }
    dc_x[0] = dcx0; dc_x[1] = dcx1; dc_y[0] = dcy0; dc_y[1] = dcy1;
    spk_lp[0] = sp0; spk_lp[1] = sp1; tone_lp[0] = tl0; tone_lp[1] = tl1; lim_g = lg;
}
