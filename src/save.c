/*
 * ORRERY -- by Synth Centric
 * The save-slot format.
 */
#include "save.h"

uint32_t save_fnv(const uint8_t *b, int n)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) { h ^= b[i]; h *= 16777619u; }
    return h;
}

typedef struct { uint8_t *b; int n, cap, bad; } wr_t;
static void w8(wr_t *w, int v) { if (w->n < w->cap) w->b[w->n++] = (uint8_t)v; else w->bad = 1; }
static void w16(wr_t *w, int v) { w8(w, v & 0xFF); w8(w, (v >> 8) & 0xFF); }
static void w32(wr_t *w, uint32_t v) { w16(w, (int)(v & 0xFFFF)); w16(w, (int)(v >> 16)); }
static void wf(wr_t *w, float f) { uint32_t u; memcpy(&u, &f, 4); w32(w, u); }

typedef struct { const uint8_t *b; int n, len, bad; } rd_t;
static int r8(rd_t *r) { if (r->n < r->len) return r->b[r->n++]; r->bad = 1; return 0; }
static int r16(rd_t *r) { int a = r8(r); return a | (r8(r) << 8); }
static uint32_t r32(rd_t *r) { uint32_t a = (uint32_t)r16(r); return a | ((uint32_t)r16(r) << 16); }
static float rf(rd_t *r) { uint32_t u = r32(r); float f; memcpy(&f, &u, 4); return f; }

int save_write(const piece_t *p, uint32_t date, uint8_t *buf, int cap)
{
    wr_t w = { buf, 0, cap, 0 };
    w8(&w, 'O'); w8(&w, 'R'); w8(&w, 'R'); w8(&w, 'Y');
    w16(&w, SAVE_VERSION);
    w32(&w, 0);                                  /* payload length, patched below */
    int start = w.n;
    w32(&w, date);
    w8(&w, p->key); w8(&w, p->scale); w8(&w, p->bpm); w8(&w, (uint8_t)p->octave);
    w8(&w, ORR_GENS);
    for (int g = 0; g < ORR_GENS; g++) { w8(&w, p->gen_on[g]); w8(&w, p->gen_dens[g]); }
    w8(&w, p->glide_ms); w8(&w, p->osc_mix);
    w8(&w, POND_W); w8(&w, POND_H);
    for (int y = 0; y < POND_H; y++) for (int x = 0; x < POND_W; x++) w8(&w, p->pond[y][x]);
    w8(&w, p->drums_on); w8(&w, DR_COUNT); w8(&w, DR_STEPS);
    for (int d = 0; d < DR_COUNT; d++) for (int i = 0; i < DR_STEPS; i++) w8(&w, p->drums[d][i]);
    for (int i = 0; i < ORR_RINGS; i++) {
        const piece_ring_t *r = &p->ring[i];
        int used = r->used && r->nframes > 0 && r->nframes <= ORR_MAX_RING_FRAMES;
        w8(&w, used);
        if (!used) continue;
        w8(&w, r->bars); w16(&w, r->nframes);
        wf(&w, r->momentum); wf(&w, r->detune);
        for (int f = 0; f < r->nframes; f++) {
            w8(&w, r->f[f].deg); w8(&w, (uint8_t)r->f[f].oct);
            w8(&w, r->f[f].energy); w8(&w, r->f[f].flags);
        }
        w8(&w, r->has_sample);
        if (r->has_sample) for (int s = 0; s < ORR_SAMPLE_LEN; s++) w16(&w, (uint16_t)r->sample[s]);
    }
    if (w.bad) return 0;
    int plen = w.n - start;
    uint32_t sum = save_fnv(buf + start, plen);
    w32(&w, sum);
    if (w.bad) return 0;
    buf[6] = (uint8_t)plen; buf[7] = (uint8_t)(plen >> 8);
    buf[8] = (uint8_t)(plen >> 16); buf[9] = (uint8_t)(plen >> 24);
    return w.n;
}

int save_read(piece_t *p, uint32_t *date, const uint8_t *buf, int len)
{
    if (len < 14 || memcmp(buf, "ORRY", 4) != 0) return 0;
    rd_t r = { buf, 4, len, 0 };
    int ver = r16(&r);
    if (ver < 1 || ver > SAVE_VERSION) return 0;
    uint32_t plen = r32(&r);
    int start = r.n;
    if (plen > (uint32_t)(len - start - 4)) return 0;
    uint32_t sum = save_fnv(buf + start, (int)plen);
    rd_t c = { buf + start + plen, 0, 4, 0 };
    if (r32(&c) != sum) return 0;
    r.len = start + (int)plen;
    memset(p, 0, sizeof *p);
    uint32_t d = r32(&r);
    if (date) *date = d;
    p->key = (uint8_t)(r8(&r) % 12); p->scale = (uint8_t)r8(&r); p->bpm = (uint8_t)r8(&r);
    p->octave = (int8_t)r8(&r);
    int ng = ver == 1 ? 5 : r8(&r);
    for (int g = 0; g < ng; g++) {
        int on = r8(&r), dn = r8(&r);
        if (g < ORR_GENS) { p->gen_on[g] = (uint8_t)(on != 0); p->gen_dens[g] = (uint8_t)(dn > 10 ? 10 : dn); }
    }
    if (ver == 1) for (int g = 5; g < ORR_GENS; g++) p->gen_dens[g] = 4;   /* older pieces: new generators off */
    p->glide_ms = (uint8_t)r8(&r); p->osc_mix = (uint8_t)r8(&r);
    memcpy(p->pond, pond_garden, sizeof p->pond);       /* older pieces: the first garden */
    if (ver >= 3) {
        int pw = r8(&r), ph = r8(&r);
        for (int y = 0; y < ph; y++) for (int x = 0; x < pw; x++) {
            int t = r8(&r);
            if (y < POND_H && x < POND_W) p->pond[y][x] = (uint8_t)(t < LILY_TYPES ? t : 0);
        }
    }
    memcpy(p->drums, drum_presets[1], sizeof p->drums);   /* older pieces: drums off, PULSE ready */
    if (ver >= 4) {
        p->drums_on = (uint8_t)(r8(&r) != 0);
        int nd = r8(&r), ns = r8(&r);
        for (int dr = 0; dr < nd; dr++) for (int i = 0; i < ns; i++) {
            int t = r8(&r);
            if (dr < DR_COUNT && i < DR_STEPS) p->drums[dr][i] = (uint8_t)(t <= 2 ? t : 0);
        }
    }
    for (int i = 0; i < ORR_RINGS; i++) {
        piece_ring_t *pr = &p->ring[i];
        pr->used = (uint8_t)r8(&r);
        if (!pr->used) continue;
        pr->bars = (uint8_t)r8(&r); pr->nframes = (uint16_t)r16(&r);
        if (pr->nframes == 0 || pr->nframes > ORR_MAX_RING_FRAMES) return 0;
        pr->momentum = orr_clampf(rf(&r), 0, 1); pr->detune = orr_clampf(rf(&r), -20, 20);
        for (int f = 0; f < pr->nframes; f++) {
            pr->f[f].deg = (uint8_t)(r8(&r) & 7); pr->f[f].oct = (int8_t)r8(&r);
            pr->f[f].energy = (uint8_t)r8(&r); pr->f[f].flags = (uint8_t)r8(&r);
        }
        pr->has_sample = (uint8_t)r8(&r);
        if (pr->has_sample) for (int s = 0; s < ORR_SAMPLE_LEN; s++) pr->sample[s] = (int16_t)r16(&r);
    }
    if (r.bad) return 0;
    if (p->scale >= SC_COUNT) p->scale = 0;
    return 1;
}
