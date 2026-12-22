/*
 * ORRERY -- by Synth Centric
 * Screens and input.
 */
#include <stdio.h>
#include <math.h>
#include "ui.h"
#include "gfx.h"
#include "music.h"
#include "harmony.h"
#include "save.h"

const char *const ui_view_names[VIEW_COUNT] = { "Play", "Tank", "Synth", "Mixer", "Album", "Slots", "Settings" };

enum { S_BOOT, S_TITLE, S_INTRO, S_PLAY, S_TANK, S_ALBUM, S_SLOTS, S_SETTINGS, S_ABOUT, S_SYNTH, S_MIXER, S_GEN, S_DRUMS };

#define HOLD_F   15     /* 500 ms */
#define SHORT_F  12     /* 400 ms */
#define NPART    48
#define RING_R   28
#define LIVE_R   10

/* the two rings sit either side of the live note */
static int ring_px(int i) { return (i & 1) ? 308 : 92; }
static int ring_py(int i) { (void)i; return 125; }
#define LIVE_X 200
#define LIVE_Y 125

typedef struct {
    uint8_t bpm, momlen_10, tilt, mic, speaker, firstrun_done;
    uint8_t param[NPARAM];     /* SYNTH and MIXER */
} settings_t;

typedef struct { uint8_t used, key, scale, rings, bars[ORR_RINGS]; uint32_t date; } slot_meta_t;

typedef struct {
    uint8_t type, ring;
    float x, y, vx, vy, a, r, life, max;
} part_t;

static struct {
    const ui_platform_t *P;
    music_t *M;
    int screen, sframes;
    uint32_t frame;
    int focus;                 /* 0 = LIVE, 1..4 = ring                 */
    int octave;
    settings_t set;
    int dhold[4]; uint8_t dfired[4];
    int tank_sel, album_sel, slot_sel, slot_menu, slot_choice, set_sel;
    int synth_sel, mix_sel, mix_top, gen_sel;
    int pond_edit, pond_x, pond_y;   /* SILT: placing lilies */
    int drum_sel, drum_edit, drum_x, drum_y, drum_preset;
    float crank_menu;
    int pending_save;          /* slot + 1 while waiting for the stage   */
    slot_meta_t slot[4];
    part_t part[NPART];
    int menu_key, menu_scale, menu_view, menu_dirty;
    int resume_ok, intro_card;
    int mic_ring;              /* ring + 1 while sampling               */
    char toast[32]; int toast_f;
    float spin;                /* title ring                             */
    int accel_on;
    int pending_settings;      /* frames until the sound settings are saved */
} U;

#define GP_N   40
#define GROWS  6
typedef struct { float x, y, vx, vy, life, max; uint8_t pc; } gpart_t;
static gpart_t gp[GP_N];
static float gp_pulse;                       /* flashes when a note plays */

volatile int ui_audio_load = -1, ui_audio_worst = -1;
static uint8_t filebuf[SAVE_MAX_BYTES];
static piece_t tmp_piece;

static void post(int cmd, int a, int b, int c, float f, float g)
{
    cmd_t k; k.cmd = (uint8_t)cmd; k.a = (int16_t)a; k.b = (int16_t)b; k.c = (int16_t)c; k.f = f; k.g = g;
    music_post(U.M, &k);
}

static void toast(const char *s) { snprintf(U.toast, sizeof U.toast, "%s", s); U.toast_f = 50; }

static void go(int s) { U.screen = s; U.sframes = 0; U.crank_menu = 0; }

/* ---- settings ------------------------------------------------------------------ */
static void settings_defaults(settings_t *s)
{
    s->bpm = 72; s->momlen_10 = 15;
    s->tilt = 0; s->mic = 0; s->speaker = 0; s->firstrun_done = 0;
    memcpy(s->param, param_default, NPARAM);
}

static void settings_save(void)
{
    uint8_t b[4 + sizeof(settings_t)] = { 'O', 'R', 'S', '5' };
    memcpy(b + 4, &U.set, sizeof U.set);
    U.P->file_write("settings.bin", b, 4 + (int)sizeof U.set);
}

static void settings_load(void)
{
    uint8_t b[8 + sizeof(settings_t)];
    settings_defaults(&U.set);
    int n = U.P->file_read("settings.bin", b, sizeof b);
    if (n == 4 + (int)sizeof U.set && memcmp(b, "ORS5", 4) == 0) memcpy(&U.set, b + 4, sizeof U.set);
    else if (n == 4 + 6 + P_DRUM_LVL && memcmp(b, "ORS4", 4) == 0) memcpy(&U.set, b + 4, (size_t)(6 + P_DRUM_LVL));   /* before DRUMS */
    else if (n == 4 + 6 + P_FTYPE && memcmp(b, "ORS3", 4) == 0) memcpy(&U.set, b + 4, (size_t)(6 + P_FTYPE));   /* before the new SYNTH rows */
    else if (n == 4 + 6 + P_GEN_REG && memcmp(b, "ORS2", 4) == 0) memcpy(&U.set, b + 4, (size_t)(6 + P_GEN_REG));   /* before the generator pages */
    else if (n == 12 && memcmp(b, "ORS1", 4) == 0) {
        /* version 1: bpm, momentum, glide, osc mix, tilt, mic, speaker, first run */
        U.set.bpm = b[4]; U.set.momlen_10 = b[5];
        if (b[6] <= 20) U.set.param[P_GLIDE] = b[6];
        if (b[7] <= 10) U.set.param[P_WAVE] = b[7];
        U.set.tilt = b[8]; U.set.mic = b[9]; U.set.speaker = b[10]; U.set.firstrun_done = b[11];
    }
    if (U.set.bpm < 60 || U.set.bpm > 90) U.set.bpm = 72;
    if (U.set.momlen_10 < 12 || U.set.momlen_10 > 24) U.set.momlen_10 = 15;
    for (int p = 0; p < NPARAM; p++) if (U.set.param[p] > param_max[p]) U.set.param[p] = param_default[p];
}

static int speaker_active(void)
{
    if (U.set.speaker == 1) return 1;
    if (U.set.speaker == 2) return 0;
    return !(U.P->headphones && U.P->headphones());   /* AUTO: on unless headphones are in */
}

static void settings_apply(void)
{
    post(CMD_BPM, U.set.bpm, 0, 0, 0, 0);
    post(CMD_MOMLEN, U.set.momlen_10 * 10, 0, 0, 0, 0);
    for (int p = 0; p < NPARAM; p++) post(CMD_PARAM, p, U.set.param[p], 0, 0, 0);
    post(CMD_SPEAKER, speaker_active(), 0, 0, 0, 0);
}

/* ---- slots ------------------------------------------------------------------------ */
static const char *slot_file(int i)
{
    static char n[24];
    snprintf(n, sizeof n, "slot%d.orr", i + 1);
    return n;
}

static void slot_meta_load(void)
{
    for (int i = 0; i < 4; i++) {
        slot_meta_t *s = &U.slot[i];
        memset(s, 0, sizeof *s);
        int n = U.P->file_read(slot_file(i), filebuf, sizeof filebuf);
        uint32_t date = 0;
        if (n > 0 && save_read(&tmp_piece, &date, filebuf, n)) {
            s->used = 1; s->date = date; s->key = tmp_piece.key; s->scale = tmp_piece.scale;
            for (int r = 0; r < ORR_RINGS; r++)
                if (tmp_piece.ring[r].used) { s->rings |= (uint8_t)(1 << r); s->bars[r] = tmp_piece.ring[r].bars; }
        }
    }
}

static int piece_load_file(const char *name)
{
    int n = U.P->file_read(name, filebuf, sizeof filebuf);
    uint32_t date;
    if (n <= 0 || !save_read(music_stage(U.M), &date, filebuf, n)) return 0;
    U.octave = music_stage(U.M)->octave;
    post(CMD_STAGE_IN, 0, 0, 0, 0, 0);
    return 1;
}

static int piece_write_stage(const char *name)
{
    uint32_t now = U.P->now ? U.P->now() : 0;
    int n = save_write(music_stage(U.M), now, filebuf, sizeof filebuf);
    return n > 0 && U.P->file_write(name, filebuf, n);
}

static void date_str(uint32_t secs, char *out)
{
    /* days since 2000-01-01 to a civil date (Howard Hinnant's algorithm) */
    int32_t z = (int32_t)(secs / 86400u) + 10957 + 719468;
    int32_t era = z / 146097;
    int32_t doe = z - era * 146097;
    int32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int32_t y = yoe + era * 400;
    int32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int32_t mp = (5 * doy + 2) / 153;
    int32_t d = doy - (153 * mp + 2) / 5 + 1;
    int32_t mo = mp < 10 ? mp + 3 : mp - 9;
    if (mo <= 2) y++;
    snprintf(out, 16, "%04d-%02d-%02d", (int)y % 10000, (int)mo % 100, (int)d % 100);
}

/* ---- particles ----------------------------------------------------------------- */
static void part_spawn(const note_ev_t *e)
{
    part_t *p = NULL;
    for (int i = 0; i < NPART; i++) if (U.part[i].life <= 0) { p = &U.part[i]; break; }
    if (!p) return;
    int r = e->ring >= 0 && e->ring < ORR_RINGS ? e->ring : (int)(U.frame % ORR_RINGS);
    float a = (float)((U.frame * 37 + e->pc * 53) % 628) * 0.01f;
    p->type = e->gen; p->ring = (uint8_t)r; p->a = a;
    float cx = (float)ring_px(r), cy = (float)ring_py(r);
    switch (e->gen) {
    case GEN_MOTE:
        p->r = RING_R + 8.0f;
        p->x = cx + sinf(a) * p->r; p->y = cy - cosf(a) * p->r;
        p->vx = sinf(a) * 0.35f; p->vy = -cosf(a) * 0.35f;
        p->max = p->life = 45.0f + (float)(e->pc * 7 % 45); break;
    case GEN_ORBIT:
        p->r = RING_R + 11.0f; p->max = p->life = 45.0f; p->vx = 0.09f; break;
    case GEN_CHIME:
        p->r = RING_R + 5.0f; p->max = p->life = 18.0f; break;
    case GEN_RAIN:                       /* a drop falling past a ring */
        p->x = cx + (float)((int)(a * 100.0f) % 70 - 35); p->y = cy - RING_R - 14.0f;
        p->vx = 0; p->vy = 1.6f; p->max = p->life = 18.0f; break;
    case GEN_SILT:                       /* a bubble rising from below a ring */
        p->x = cx + (float)((int)(a * 100.0f) % 40 - 20); p->y = cy + RING_R + 8.0f;
        p->vx = 0; p->vy = -0.7f; p->max = p->life = 40.0f; break;
    case GEN_ROOT:                       /* a slow pulse out from the centre */
        p->x = LIVE_X; p->y = LIVE_Y; p->r = LIVE_R + 4.0f; p->max = p->life = 24.0f; break;
    case GEN_ECHO:
        p->x = LIVE_X; p->y = LIVE_Y;
        p->vx = (cx - LIVE_X) / 60.0f; p->vy = (cy - LIVE_Y) / 60.0f;
        p->max = p->life = 60.0f; break;
    default:
        p->life = 0; break;
    }
}

static void part_step(float tilt)
{
    for (int i = 0; i < NPART; i++) {
        part_t *p = &U.part[i];
        if (p->life <= 0) continue;
        p->life -= 1.0f;
        if (p->type == GEN_MOTE) { p->x += p->vx + tilt * 0.4f; p->y += p->vy; }
        else if (p->type == GEN_ORBIT) p->a += p->vx;
        else if (p->type == GEN_ECHO || p->type == GEN_RAIN || p->type == GEN_SILT) {
            p->x += p->vx; p->y += p->vy;
            if (p->type == GEN_SILT) p->x += sinf(p->life * 0.4f) * 0.3f;
        }
    }
}

static void part_draw(void)
{
    for (int i = 0; i < NPART; i++) {
        part_t *p = &U.part[i];
        if (p->life <= 0) continue;
        int fade = p->life < p->max * 0.33f;
        if (fade && ((U.frame + (uint32_t)i) & 1)) continue;
        float cx = (float)ring_px(p->ring), cy = (float)ring_py(p->ring);
        switch (p->type) {
        case GEN_MOTE: gfx_fill((int)p->x, (int)p->y, 2, 2, C_LIGHT); break;
        case GEN_ORBIT: {
            int x = (int)(cx + sinf(p->a) * p->r), y = (int)(cy - cosf(p->a) * p->r);
            gfx_fill(x, y, 2, 2, C_LIGHT); break;
        }
        case GEN_CHIME: {
            float r0 = p->r + (1.0f - p->life / p->max) * 6.0f;
            gfx_line((int)(cx + sinf(p->a) * r0), (int)(cy - cosf(p->a) * r0),
                     (int)(cx + sinf(p->a) * (r0 + 5)), (int)(cy - cosf(p->a) * (r0 + 5)), C_LIGHT);
            break;
        }
        case GEN_RAIN: gfx_vline((int)p->x, (int)p->y, 3, C_LIGHT); break;
        case GEN_SILT: gfx_circle((int)p->x, (int)p->y, p->life > 20 ? 1 : 2, 1, 0, 0, C_LIGHT); break;
        case GEN_ROOT: {
            int rr = (int)(p->r + (1.0f - p->life / p->max) * 30.0f);
            gfx_circle(LIVE_X, LIVE_Y, rr, 1, 1, 6, C_LIGHT);
            break;
        }
        case GEN_ECHO:
            if (((int)p->life & 3) == 0) gfx_pixel((int)p->x, (int)p->y, C_LIGHT);
            gfx_pixel((int)p->x, (int)p->y, C_LIGHT);
            break;
        }
    }
}

/* ---- drawing pieces ------------------------------------------------------------ */
static void status_line(const char *mid, const char *right)
{
    const view_t *v = music_view(U.M);
    char l[40];
    snprintf(l, sizeof l, "%s %s  OCT %+d", harm_key_names[v->key], harm_scale_short[v->scale], U.octave);
    gfx_text(6, 4, F_MAIN, 1, C_LIGHT, l);
    if (mid) gfx_text_c(200, 4, F_MAIN, 1, C_LIGHT, mid);
    if (right) gfx_text_r(394, 4, F_MAIN, 1, C_LIGHT, right);
    gfx_hline(0, 14, GFX_W, C_LIGHT);
}

static void title_bar(const char *l, const char *m, const char *r)
{
    if (l) gfx_text(6, 4, F_MAIN, 1, C_LIGHT, l);
    if (m) gfx_text_c(200, 4, F_MAIN, 1, C_LIGHT, m);
    if (r) gfx_text_r(394, 4, F_MAIN, 1, C_LIGHT, r);
    gfx_hline(0, 14, GFX_W, C_LIGHT);
}

static void draw_ring(int i, const view_ring_t *r, int focused)
{
    int cx = ring_px(i), cy = ring_py(i);
    if (i >= ORR_REC_RINGS) return;
    if (!r->used) {
        gfx_circle(cx, cy, RING_R, 1, 1, 4, C_LIGHT);
        gfx_text_c(cx, cy - 2, F_SMALL, 1, C_LIGHT, "EMPTY");
    } else {
        float lvl = orr_clampf(r->level * 1.6f, 0, 1);
        int w = (int)(lvl * 14.0f + 0.5f);
        gfx_halo(cx, cy, RING_R + 3, w, lvl);
        gfx_disc(cx, cy, RING_R + 2, C_DARK);
        if (r->fading) gfx_circle(cx, cy, RING_R, 1, 5, 3, C_LIGHT);
        else gfx_circle(cx, cy, RING_R, 2, 0, 0, C_LIGHT);
        float a = r->angle;
        /* the rotating rim mark and the lit segment of what is sounding */
        gfx_thick_line(cx + (int)(sinf(a) * (RING_R - 1)), cy - (int)(cosf(a) * (RING_R - 1)),
                       cx + (int)(sinf(a) * (RING_R + 5)), cy - (int)(cosf(a) * (RING_R + 5)), 2, C_LIGHT);
        if (r->energy > 0.04f && r->momentum > 0.02f)
            gfx_arc(cx, cy, RING_R, 5, a, a + 0.25f + r->energy * 1.4f, C_LIGHT);
        if (r->dubbing) gfx_text_c(cx, cy - 3, F_SMALL, 1, C_LIGHT, "DUB");
        else if (r->has_sample) gfx_text_c(cx, cy - 3, F_SMALL, 1, C_LIGHT, "~");
    }
    if (focused) {
        int e = RING_R + 10, k = 7;
        gfx_hline(cx - e, cy - e, k, C_LIGHT); gfx_vline(cx - e, cy - e, k, C_LIGHT);
        gfx_hline(cx + e - k + 1, cy - e, k, C_LIGHT); gfx_vline(cx + e, cy - e, k, C_LIGHT);
        gfx_hline(cx - e, cy + e, k, C_LIGHT); gfx_vline(cx - e, cy + e - k + 1, k, C_LIGHT);
        gfx_hline(cx + e - k + 1, cy + e, k, C_LIGHT); gfx_vline(cx + e, cy + e - k + 1, k, C_LIGHT);
    }
}

static void draw_live(const view_t *v, int focused)
{
    float lvl = orr_clampf(v->live_level * 1.6f, 0, 1);
    if (lvl > 0.01f) {
        gfx_halo(LIVE_X, LIVE_Y, LIVE_R + 3, (int)(lvl * 12.0f), lvl);
        gfx_disc(LIVE_X, LIVE_Y, LIVE_R + 2, C_DARK);
        gfx_circle(LIVE_X, LIVE_Y, LIVE_R, 2, 0, 0, C_LIGHT);
        gfx_disc(LIVE_X, LIVE_Y, 2, C_LIGHT);
    } else if (focused) {
        gfx_circle(LIVE_X, LIVE_Y, LIVE_R, 1, 2, 3, C_LIGHT);
    }
    if (focused) {
        int e = LIVE_R + 7, k = 4;
        gfx_hline(LIVE_X - e, LIVE_Y - e, k, C_LIGHT); gfx_vline(LIVE_X - e, LIVE_Y - e, k, C_LIGHT);
        gfx_hline(LIVE_X + e - k + 1, LIVE_Y - e, k, C_LIGHT); gfx_vline(LIVE_X + e, LIVE_Y - e, k, C_LIGHT);
        gfx_hline(LIVE_X - e, LIVE_Y + e, k, C_LIGHT); gfx_vline(LIVE_X - e, LIVE_Y + e - k + 1, k, C_LIGHT);
        gfx_hline(LIVE_X + e - k + 1, LIVE_Y + e, k, C_LIGHT); gfx_vline(LIVE_X + e, LIVE_Y + e - k + 1, k, C_LIGHT);
    }
}

static void draw_drift(const view_t *v)
{
    if (!v->gen_on[GEN_DRIFT] || v->drift_level < 0.02f) return;
    float amp = 2.0f + v->drift_level * 6.0f;
    int py = 226;
    for (int x = 12; x < 388; x++) {
        int y = 226 + (int)(sinf((float)x * 0.08f + (float)U.frame * 0.05f) * amp);
        gfx_line(x - 1, py, x, y, C_LIGHT);
        py = y;
    }
}

static void draw_toast(void)
{
    if (U.toast_f <= 0) return;
    U.toast_f--;
    int w = gfx_text_w(F_MAIN, 1, U.toast) + 12;
    gfx_fill(200 - w / 2, 223, w, 14, C_DARK);
    gfx_frame(200 - w / 2, 223, w, 14, C_LIGHT);
    gfx_text_c(200, 227, F_MAIN, 1, C_LIGHT, U.toast);
}

/* ---- PLAY ------------------------------------------------------------------------ */
static int ring_used(int i) { return music_view(U.M)->ring[i].used; }

static void focus_step(int d)
{
    for (int k = 0; k < ORR_REC_RINGS + 1; k++) {
        U.focus = (U.focus + d + ORR_REC_RINGS + 1) % (ORR_REC_RINGS + 1);
        if (U.focus == 0 || ring_used(U.focus - 1)) return;
    }
    U.focus = 0;
}

/* d-pad short press / hold: returns 1 = short, 2 = hold, 0 = nothing (per button) */
static int dpad(const ui_input_t *in, int idx, uint32_t bit)
{
    int r = 0;
    /* pressed and let go between two frames (a slow frame): still a tap */
    if ((in->pushed & bit) && !(in->held & bit)) { U.dhold[idx] = 0; U.dfired[idx] = 0; return 1; }
    if (in->held & bit) {
        U.dhold[idx]++;
        if (U.dhold[idx] == HOLD_F && !U.dfired[idx]) { U.dfired[idx] = 1; r = 2; }
    } else {
        if (U.dhold[idx] > 0 && !U.dfired[idx] && U.dhold[idx] < SHORT_F) r = 1;
        U.dhold[idx] = 0; U.dfired[idx] = 0;
    }
    return r;
}

static void play_input(const ui_input_t *in)
{
    const view_t *v = music_view(U.M);
    if (U.focus > 0 && !ring_used(U.focus - 1)) U.focus = 0;
    int up = dpad(in, 0, BTN_UP), dn = dpad(in, 1, BTN_DOWN);
    int lf = dpad(in, 2, BTN_LEFT), rt = dpad(in, 3, BTN_RIGHT);
    if (up == 1 && U.octave < 2) U.octave++;
    if (dn == 1 && U.octave > -2) U.octave--;
    if (lf == 1) focus_step(-1);
    if (rt == 1) focus_step(1);
    if (dn == 2) {
        if (in->held & BTN_B) { go(S_TANK); return; }
        post(CMD_REC, 0, 0, 0, 0, 0);
        if (v->rec == 2) toast("LOOP CLOSED");
    }
    if (up == 2 && U.focus > 0) {
        post(CMD_DUB, U.focus - 1, 0, 0, 0, 0);
        toast(v->ring[U.focus - 1].dubbing ? "DUB OFF" : "OVERDUB");
    }
    if (lf == 2 && U.focus > 0) {
        if (U.set.mic && U.P->mic) { U.mic_ring = U.focus; U.P->mic(1); toast("SAMPLING"); }
        else toast("MIC IS OFF IN SETTINGS");
    }
    int layer = ((in->held & BTN_A) ? 1 : 0) + ((in->held & BTN_B) ? 2 : 0);
    int ring_focus = U.focus > 0;
    int dubbing = ring_focus && v->ring[U.focus - 1].dubbing;
    int live = !in->docked && (!ring_focus || dubbing);
    if (ring_focus && !dubbing && !in->docked && in->crank != 0.0f)
        post(CMD_PUSH, U.focus - 1, 0, 0, in->crank, 0);
    post(CMD_INPUT, layer, U.octave, live, live ? in->crank : 0.0f, 0);
}

static void play_draw(const ui_input_t *in)
{
    const view_t *v = music_view(U.M);
    char mid[16], right[16];
    if (U.focus == 0) snprintf(mid, sizeof mid, "LIVE");
    else snprintf(mid, sizeof mid, "RING %d", U.focus);
    if (v->rec == 2) snprintf(right, sizeof right, "REC %dS", (int)v->rec_secs);
    else if (v->rec == 1) snprintf(right, sizeof right, "ARMED");
    else if (in->docked) snprintf(right, sizeof right, "ALBUM");
    else snprintf(right, sizeof right, "REC -");
    status_line(mid, right);
    for (int i = 0; i < ORR_RINGS; i++) draw_ring(i, &v->ring[i], U.focus == i + 1);
    draw_live(v, U.focus == 0);
    part_draw();
    draw_drift(v);
    if (v->rec == 2 && (U.frame / 8) % 2) gfx_disc(LIVE_X, LIVE_Y - 22, 2, C_LIGHT);
    if (v->ended) {
        gfx_fill(150, 116, 100, 16, C_DARK);
        gfx_text_c(200, 120, F_MAIN, 1, C_LIGHT, "- END -");
    }
    if (v->scene >= 0 && U.sframes < 90)
        gfx_text_c(200, 222, F_MAIN, 1, C_LIGHT, orr_scenes[v->scene].name);
}

/* ---- TANK ------------------------------------------------------------------------ */
static const char *const gen_desc[ORR_GENS] = {
    "SPARSE NOTES DRIFTING PAST", "ARPEGGIOS AT RING SPEED", "A SLOW, QUIET ACID LINE",
    "ANSWERS YOUR LAST PHRASE", "EUCLIDEAN BELLS AT THE EDGES",
    "THE RINGS' CHORD AS BASS", "PIZZICATO RAINFALL, IN GUSTS",
    "A LITTLE MUSIC POND: LILIES AND RIPPLES", "A SLOW PAD BREATHING IN"
};

static void glyph_gen(int g, int x, int y)
{
    switch (g) {
    case GEN_MOTE: gfx_fill(x, y + 6, 2, 2, C_LIGHT); gfx_fill(x + 7, y + 2, 2, 2, C_LIGHT);
                   gfx_fill(x + 13, y + 9, 2, 2, C_LIGHT); gfx_fill(x + 5, y + 11, 2, 2, C_LIGHT); break;
    case GEN_ORBIT: gfx_circle(x + 8, y + 7, 6, 1, 0, 0, C_LIGHT); gfx_fill(x + 14, y + 1, 2, 2, C_LIGHT); break;
    case GEN_DRIFT:
        for (int i = 0; i < 16; i++) gfx_pixel(x + i, y + 7 + (int)(sinf((float)i * 0.8f) * 3.0f), C_LIGHT);
        break;
    case GEN_ECHO: gfx_hline(x, y + 7, 5, C_LIGHT); gfx_hline(x + 7, y + 7, 4, C_LIGHT);
                   gfx_hline(x + 13, y + 7, 2, C_LIGHT); break;
    case GEN_CHIME: gfx_vline(x + 8, y, 4, C_LIGHT); gfx_vline(x + 8, y + 11, 4, C_LIGHT);
                    gfx_hline(x + 1, y + 7, 4, C_LIGHT); gfx_hline(x + 12, y + 7, 4, C_LIGHT); break;
    case GEN_ROOT: gfx_fill(x + 1, y + 10, 14, 3, C_LIGHT); gfx_fill(x + 6, y + 4, 4, 6, C_LIGHT); break;
    case GEN_RAIN: for (int i = 0; i < 4; i++) gfx_vline(x + 2 + i * 4, y + 1 + (i * 5) % 7, 4, C_LIGHT); break;
    case GEN_SILT: gfx_circle(x + 5, y + 9, 3, 1, 0, 0, C_LIGHT); gfx_circle(x + 11, y + 4, 2, 1, 0, 0, C_LIGHT);
                   gfx_hline(x, y + 14, 16, C_LIGHT); break;
    case GEN_SWELL:
        for (int i = 0; i < 16; i++) gfx_pixel(x + i, y + 12 - (int)(sinf((float)i * 0.2f) * 9.0f), C_LIGHT);
        break;
    }
}

#define TANK_ROWS (ORR_GENS + 1)          /* the generators, then DRUMS */
static void tank_input(const ui_input_t *in)
{
    const view_t *v = music_view(U.M);
    post(CMD_INPUT, 0, U.octave, 0, 0, 0);
    if (in->pushed & BTN_B) { go(S_PLAY); return; }
    if (in->pushed & BTN_UP) U.tank_sel = (U.tank_sel + TANK_ROWS - 1) % TANK_ROWS;
    if (in->pushed & BTN_DOWN) U.tank_sel = (U.tank_sel + 1) % TANK_ROWS;
    if (U.tank_sel == ORR_GENS) {                 /* DRUMS */
        if (in->pushed & BTN_A) { U.drum_sel = 0; U.drum_edit = 0; go(S_DRUMS); return; }
        if (in->pushed & BTN_LEFT) post(CMD_DRUMS_ON, 0, 0, 0, 0, 0);
        if (in->pushed & BTN_RIGHT) post(CMD_DRUMS_ON, 1, 0, 0, 0, 0);
        U.crank_menu = 0;
        return;
    }
    if (in->pushed & BTN_A) { memset(gp, 0, sizeof gp); U.gen_sel = 0; U.pond_edit = 0; go(S_GEN); return; }   /* its page */
    if (in->pushed & BTN_LEFT) post(CMD_GEN_ON, U.tank_sel, 0, 0, 0, 0);
    if (in->pushed & BTN_RIGHT) post(CMD_GEN_ON, U.tank_sel, 1, 0, 0, 0);
    U.crank_menu += in->crank;
    int d = v->gen_dens[U.tank_sel];
    while (U.crank_menu >= 36.0f) { U.crank_menu -= 36.0f; if (d < 10) d++; }   /* one turn, 0 to 10 */
    while (U.crank_menu <= -36.0f) { U.crank_menu += 36.0f; if (d > 0) d--; }
    if (d != v->gen_dens[U.tank_sel]) post(CMD_GEN_DENS, U.tank_sel, d, 0, 0, 0);
}

static void tank_draw(void)
{
    const view_t *v = music_view(U.M);
    title_bar("TANK", "A OPENS  < > OFF/ON", "B BACK");
    for (int g = 0; g < TANK_ROWS; g++) {
        int y = 17 + g * 22;
        if (g == U.tank_sel) gfx_frame(10, y, 380, 21, C_LIGHT);
        if (g == ORR_GENS) {
            for (int i = 0; i < 4; i++) gfx_fill(18 + i * 4, y + 6 + (i & 1) * 4, 3, 3, C_LIGHT);   /* steps */
            gfx_text(44, y + 3, F_MAIN, 1, C_LIGHT, "DRUMS");
            gfx_text(44, y + 13, F_SMALL, 1, C_LIGHT, "A LITTLE 808-STYLE STEP SEQUENCER");
            for (int i = 0; i < 16; i++) {
                int x = 238 + i * 6, on = v->drums[DR_KICK][i] || v->drums[DR_SNARE][i] || v->drums[DR_CLAP][i];
                if (v->drums_on && i == v->drum_step) gfx_fill(x, y + 4, 5, 13, C_LIGHT);
                else if (on) gfx_fill(x + 1, y + 8, 3, 5, C_LIGHT);
                else gfx_pixel(x + 2, y + 10, C_LIGHT);
            }
            gfx_text_r(380, y + 7, F_MAIN, 1, C_LIGHT, v->drums_on ? "ON" : "OFF");
            continue;
        }
        glyph_gen(g, 18, y + 3);
        gfx_text(44, y + 3, F_MAIN, 1, C_LIGHT, gen_names[g]);
        gfx_text(44, y + 13, F_SMALL, 1, C_LIGHT, gen_desc[g]);
        for (int b = 0; b < 10; b++) {
            int x = 238 + b * 10;
            gfx_frame(x, y + 4, 8, 13, C_LIGHT);
            if (v->gen_on[g] && b < v->gen_dens[g]) gfx_fill(x + 2, y + 6, 4, 9, C_LIGHT);
        }
        gfx_text_r(380, y + 7, F_MAIN, 1, C_LIGHT, v->gen_on[g] ? "ON" : "OFF");
    }
}

/* ---- ALBUM ----------------------------------------------------------------------- */
static void album_input(const ui_input_t *in)
{
    if (in->pushed & BTN_B) { go(S_PLAY); return; }
    if (in->pushed & BTN_UP) U.album_sel = (U.album_sel + ORR_SCENES - 1) % ORR_SCENES;
    if (in->pushed & BTN_DOWN) U.album_sel = (U.album_sel + 1) % ORR_SCENES;
    U.crank_menu += in->crank;
    while (U.crank_menu >= 40.0f) { U.crank_menu -= 40.0f; U.album_sel = (U.album_sel + 1) % ORR_SCENES; }
    while (U.crank_menu <= -40.0f) { U.crank_menu += 40.0f; U.album_sel = (U.album_sel + ORR_SCENES - 1) % ORR_SCENES; }
    if (in->pushed & BTN_A) {
        post(CMD_SCENE, U.album_sel, 0, 0, 0, 0);
        U.octave = 0; U.focus = 0;
        go(S_PLAY);
        return;
    }
    post(CMD_INPUT, 0, U.octave, 0, 0, 0);
}

static void album_draw(const ui_input_t *in)
{
    title_bar("ALBUM", "8 SCENES + BONUS", in->docked ? "DOCKED" : "A LOAD");
    for (int s = 0; s < ORR_SCENES; s++) {
        int y = 19 + s * 23;
        const scene_t *sc = &orr_scenes[s];
        int sel = s == U.album_sel;
        if (sel) gfx_fill(8, y, 222, 21, C_LIGHT);
        int c = sel ? C_DARK : C_LIGHT;
        char n[4]; snprintf(n, sizeof n, "%d", s + 1);
        gfx_text(16, y + 7, F_MAIN, 1, c, n);
        gfx_text(32, y + 7, F_MAIN, 1, c, sc->name);
        char k[24]; snprintf(k, sizeof k, "%s %s", harm_key_names[sc->key], harm_scale_short[sc->scale]);
        gfx_text_r(224, y + 8, F_SMALL, 1, c, k);
    }
    gfx_vline(240, 22, 206, C_LIGHT);
    const scene_t *sc = &orr_scenes[U.album_sel];
    /* a small picture of the scene's rings */
    int nr = sc->nrings < ORR_REC_RINGS ? sc->nrings : ORR_REC_RINGS;
    for (int r = 0; r < nr; r++) {
        int cx = 282 + (r % 2) * 52, cy = 74;
        gfx_halo(cx, cy, 20, 8, sc->ring[r].momentum * 0.7f);
        gfx_disc(cx, cy, 19, C_DARK);
        gfx_circle(cx, cy, 17, 2, 0, 0, C_LIGHT);
        float a = (float)U.frame * 0.02f * (float)(r + 1);
        gfx_arc(cx, cy, 17, 4, a, a + 0.8f, C_LIGHT);
    }
    gfx_text(252, 150, F_MAIN, 1, C_LIGHT, sc->name);
    char b[48]; snprintf(b, sizeof b, "%d BPM  %d RING%s", sc->bpm, nr, nr == 1 ? "" : "S");
    gfx_text(252, 164, F_SMALL, 1, C_LIGHT, b);
    /* the note, wrapped */
    char line[40]; int lx = 0, ly = 178; const char *p = sc->note;
    while (*p) {
        int n = 0; while (p[n] && p[n] != ' ') n++;
        if (lx + n > 30) { line[lx] = 0; gfx_text(252, ly, F_SMALL, 1, C_LIGHT, line); ly += 8; lx = 0; }
        memcpy(line + lx, p, (size_t)n); lx += n;
        p += n; if (*p == ' ') { line[lx++] = ' '; p++; }
    }
    line[lx] = 0; gfx_text(252, ly, F_SMALL, 1, C_LIGHT, line);
    gfx_text(252, 214, F_SMALL, 1, C_LIGHT, "UNDOCK THE CRANK TO TAKE OVER");
}

/* ---- SLOTS ------------------------------------------------------------------------- */
static void slots_input(const ui_input_t *in)
{
    post(CMD_INPUT, 0, U.octave, 0, 0, 0);
    if (U.pending_save) {
        if (music_stage_ready(U.M)) {
            int i = U.pending_save - 1;
            U.pending_save = 0;
            music_stage(U.M)->octave = (int8_t)U.octave;
            toast(piece_write_stage(slot_file(i)) ? "SAVED" : "COULD NOT SAVE");
            slot_meta_load();
        }
        return;
    }
    if (U.slot_menu) {
        if (in->pushed & BTN_B) { U.slot_menu = 0; return; }
        if (in->pushed & BTN_LEFT) U.slot_choice = (U.slot_choice + 2) % 3;
        if (in->pushed & BTN_RIGHT) U.slot_choice = (U.slot_choice + 1) % 3;
        if (in->pushed & BTN_A) {
            U.slot_menu = 0;
            if (U.slot_choice == 0) {
                if (piece_load_file(slot_file(U.slot_sel))) { toast("LOADED"); U.focus = 0; go(S_PLAY); }
                else toast("COULD NOT LOAD");
            } else if (U.slot_choice == 1) {
                U.pending_save = U.slot_sel + 1;
                post(CMD_STAGE_OUT, 0, 0, 0, 0, 0);
            }
        }
        return;
    }
    if (in->pushed & BTN_B) { go(S_PLAY); return; }
    if (in->pushed & BTN_UP) U.slot_sel = (U.slot_sel + 3) % 4;
    if (in->pushed & BTN_DOWN) U.slot_sel = (U.slot_sel + 1) % 4;
    if (in->pushed & BTN_A) {
        if (U.slot[U.slot_sel].used) { U.slot_menu = 1; U.slot_choice = 0; }
        else { U.pending_save = U.slot_sel + 1; post(CMD_STAGE_OUT, 0, 0, 0, 0, 0); }
    }
}

static void slots_draw(void)
{
    title_bar("SLOTS", "4 SLOTS", "B BACK");
    for (int i = 0; i < 4; i++) {
        int y = 24 + i * 50;
        slot_meta_t *s = &U.slot[i];
        if (i == U.slot_sel) gfx_frame(10, y, 380, 44, C_LIGHT);
        char n[8]; snprintf(n, sizeof n, "%d", i + 1);
        gfx_text(22, y + 15, F_MAIN, 2, C_LIGHT, n);
        /* thumbnail of the ring layout */
        for (int r = 0; r < ORR_RINGS; r++) {
            int cx = 58 + (r % 2) * 18, cy = y + 13 + (r / 2) * 18;
            if ((s->rings >> r) & 1) gfx_circle(cx, cy, 7, 2, 0, 0, C_LIGHT);
            else gfx_circle(cx, cy, 7, 1, 1, 3, C_LIGHT);
        }
        if (s->used) {
            char k[32]; snprintf(k, sizeof k, "%s %s", harm_key_names[s->key], harm_scale_short[s->scale % SC_COUNT]);
            gfx_text(100, y + 12, F_MAIN, 1, C_LIGHT, k);
            char d[16]; date_str(s->date, d);
            gfx_text(100, y + 26, F_SMALL, 1, C_LIGHT, d);
        } else {
            gfx_text(100, y + 18, F_MAIN, 1, C_LIGHT, "EMPTY  A SAVES HERE");
        }
    }
    if (U.slot_menu) {
        static const char *opts[3] = { "LOAD", "OVERWRITE", "CANCEL" };
        gfx_fill(90, 96, 220, 48, C_DARK);
        gfx_frame(90, 96, 220, 48, C_LIGHT);
        gfx_text_c(200, 104, F_MAIN, 1, C_LIGHT, "SLOT");
        for (int k = 0; k < 3; k++) {
            int x = 100 + k * 70;
            if (k == U.slot_choice) gfx_fill(x - 4, 120, 68, 15, C_LIGHT);
            gfx_text_c(x + 30, 124, F_MAIN, 1, k == U.slot_choice ? C_DARK : C_LIGHT, opts[k]);
        }
    }
    if (U.pending_save) gfx_text_c(200, 226, F_MAIN, 1, C_LIGHT, "SAVING...");
}

/* ---- SYNTH and MIXER: lists of sound parameters ------------------------------------------ */
static const char *param_name(int p)
{
    static const char *const n[NPARAM] = {
        "WAVE", "DETUNE", "SUB", "RESONANCE", "CUTOFF", "ATTACK", "VIBRATO", "GLIDE",
        "LIVE", "RINGS", 0, 0, 0, 0, 0, 0, 0, 0, 0,
        "REVERB", "SPACE", "DELAY", "DELAY TIME", "FEEDBACK", "WOBBLE", "TONE", "DRIVE"
    };
    if (p >= P_LVL_GEN && p < P_LVL_GEN + ORR_GENS) return gen_names[p - P_LVL_GEN];
    switch (p) {
    case P_FTYPE: return "FILTER";
    case P_RELEASE: return "RELEASE";
    case P_EXPR: return "EXPRESSION";
    case P_FENV: return "ENVELOPE";
    case P_LFO_RATE: return "LFO RATE";
    case P_LFO_DEPTH: return "LFO DEPTH";
    }
    return p <= P_DRIVE ? n[p] : "";
}

static const char *param_help(int p)
{
    switch (p) {
    case P_WAVE: return "SQUARE TO SAW";
    case P_DETUNE: return "THE SECOND OSCILLATOR, 0-30 CENTS";
    case P_SUB: return "A SINE AN OCTAVE BELOW";
    case P_RES: return "THE FILTER'S PEAK";
    case P_BRIGHT: return "WHERE THE FILTER SITS; 5 AS DESIGNED";
    case P_FTYPE: return "LOW PASS, BAND PASS OR HIGH PASS";
    case P_RELEASE: return "HOW LONG A NOTE FADES WHEN IT STOPS";
    case P_EXPR: return "HOW FAR CRANK SPEED OPENS THE FILTER";
    case P_FENV: return "THE FILTER OPENS ON EACH NEW NOTE";
    case P_LFO_RATE: return "THE FILTER SWEEP'S SPEED";
    case P_LFO_DEPTH: return "HOW FAR THE FILTER SWEEPS";
    case P_ATTACK: return "HOW SOFTLY NOTES SWELL IN";
    case P_VIBRATO: return "GENTLE PITCH WAVER, DEEPER AS YOU PUSH";
    case P_GLIDE: return "SLIDE BETWEEN NOTES";
    case P_REVERB: return "HOW MUCH OF THE ROOM YOU HEAR";
    case P_SPACE: return "HOW LONG THE ROOM RINGS";
    case P_DELAY: return "HOW MUCH GOES INTO THE TAPE DELAY";
    case P_TIME: return "IN BEATS, IN TIME WITH THE TEMPO";
    case P_FEEDBACK: return "HOW MANY REPEATS";
    case P_WOBBLE: return "TAPE WOW ON THE REPEATS";
    case P_TONE: return "DARKENS EVERYTHING; 10 IS OPEN";
    case P_DRIVE: return "WARM SATURATION";
    default: return "LEVEL; 7 IS AS DESIGNED";
    }
}

static void param_value(int p, char *out, int n)
{
    int v = U.set.param[p];
    static const char *const beats[6] = { "1/4", "1/2", "3/4", "1", "1 1/2", "2" };
    switch (p) {
    case P_WAVE: snprintf(out, (size_t)n, "SAW %d%%", v * 10); return;
    case P_GLIDE: snprintf(out, (size_t)n, "%d MS", v * 10); return;
    case P_DETUNE: snprintf(out, (size_t)n, "%d CENTS", v * 3); return;
    case P_TIME: snprintf(out, (size_t)n, "%s BEAT", beats[v % 6]); return;
    case P_FTYPE: { static const char *const ft[3] = { "LOW PASS", "BAND PASS", "HIGH PASS" }; snprintf(out, (size_t)n, "%s", ft[v % 3]); return; }
    case P_RELEASE: { int ms = 60 + v * v * 30; if (ms < 1000) snprintf(out, (size_t)n, "%d MS", ms); else snprintf(out, (size_t)n, "%d.%d S", ms / 1000, ms / 100 % 10); return; }
    case P_LFO_RATE: { static const char *const hz[11] = { "0.05", "0.08", "0.12", "0.19", "0.3", "0.5", "0.7", "1.1", "1.8", "2.8", "4.5" };
        snprintf(out, (size_t)n, "%s HZ", hz[v % 11]); return; }
    default: break;
    }
    if (p >= P_LVL_GEN && p < P_LVL_GEN + ORR_GENS && !music_view(U.M)->gen_on[p - P_LVL_GEN])
        snprintf(out, (size_t)n, "%d  (OFF)", v);
    else snprintf(out, (size_t)n, "%d", v);
}

static void param_change(int p, int d)
{
    int v = (int)U.set.param[p] + d;
    if (v < 0) v = 0;
    if (v > param_max[p]) v = param_max[p];
    if (v == U.set.param[p]) return;
    U.set.param[p] = (uint8_t)v;
    post(CMD_PARAM, p, v, 0, 0, 0);
    U.pending_settings = 1;                  /* saved when the game pauses (menu, lock, exit): a file write while playing can stall the audio */
}

static int prow(int first, const uint8_t *rows, int i) { return rows ? rows[i] : first + i; }

static void params_input(const ui_input_t *in, int first, const uint8_t *rows, int n, int *sel)
{
    post(CMD_INPUT, 0, U.octave, 0, 0, 0);
    if (in->pushed & BTN_B) { go(S_PLAY); return; }
    if (in->pushed & BTN_UP) *sel = (*sel + n - 1) % n;
    if (in->pushed & BTN_DOWN) *sel = (*sel + 1) % n;
    int p = prow(first, rows, *sel);
    if (in->pushed & BTN_LEFT) param_change(p, -1);
    if (in->pushed & BTN_RIGHT) param_change(p, 1);
    if (in->pushed & BTN_A) param_change(p, U.set.param[p] >= param_max[p] ? -param_max[p] : 1);
    U.crank_menu += in->crank;
    float step = 360.0f / (float)param_max[p];          /* one turn covers the whole range */
    if (step > 90.0f) step = 90.0f;
    while (U.crank_menu >= step) { U.crank_menu -= step; param_change(p, 1); }
    while (U.crank_menu <= -step) { U.crank_menu += step; param_change(p, -1); }
}

#define PROWS 9
static void params_draw(const char *title, const char *mid, int first, const uint8_t *rows, int n, int sel)
{
    title_bar(title, mid, "B BACK");
    int top = sel - PROWS / 2;
    if (top > n - PROWS) top = n - PROWS;
    if (top < 0) top = 0;
    for (int r = 0; r < PROWS && top + r < n; r++) {
        int i = top + r, p = prow(first, rows, i);
        int y = 20 + r * 21;
        int s = i == sel, c = s ? C_DARK : C_LIGHT;
        if (s) gfx_fill(10, y, 380, 18, C_LIGHT);
        /* a heading where the FX start */
        if ((p == P_REVERB || p == P_FTYPE) && !s && r > 0) gfx_hline(10, y - 2, 380, C_LIGHT);
        gfx_text(20, y + 5, F_MAIN, 1, c, param_name(p));
        int mx = param_max[p], v = U.set.param[p];
        int w = 120, bx = 150;
        gfx_frame(bx, y + 5, w, 8, c);
        gfx_fill(bx + 2, y + 7, (w - 4) * v / mx, 4, c);
        char t[24]; param_value(p, t, sizeof t);
        gfx_text_r(380, y + 5, F_MAIN, 1, c, t);
    }
    if (top > 0) gfx_text_c(200, 16, F_SMALL, 1, C_LIGHT, "^");
    if (top + PROWS < n) gfx_text_c(200, 208, F_SMALL, 1, C_LIGHT, "v");
    gfx_hline(0, 214, GFX_W, C_LIGHT);
    gfx_text_c(200, 222, F_SMALL, 1, C_LIGHT, param_help(prow(first, rows, sel)));
}

/* ---- a generator's page: A on a TANK row ---------------------------------------- *
 * Its own little world at the top, drawn from the notes it plays, and its
 * settings below: on, density, level, register, note length and one of its own. */

static const char *const gen_own[ORR_GENS] = {
    "WANDER", "PATTERN", "ACID", "WAIT", "PULSES", "PATTERN", "GUSTS", "SPEED", "VOICES"
};
static const char *const gen_own_help[ORR_GENS] = {
    "BIGGER LEAPS, A WIDER SKY", "THE ORDER OF THE ARPEGGIO", "HOW HARD THE FILTER SNAPS",
    "HOW LONG BEFORE IT ANSWERS", "BELLS IN EACH CYCLE; AUTO AS COMPOSED", "WHEN THE BASS PLAYS",
    "0 STEADY RAIN, 10 SQUALLS", "HOW FAST THE RIPPLES SPREAD", "NOTES IN EACH BREATH"
};

static void gp_spawn(const note_ev_t *e)
{
    gpart_t *p = NULL;
    for (int i = 0; i < GP_N; i++) if (gp[i].life <= 0) { p = &gp[i]; break; }
    gp_pulse = 1.0f;
    if (!p) return;
    float r = (float)((U.frame * 73 + (uint32_t)e->pc * 151) % 1000) * 0.001f;   /* 0..1 */
    memset(p, 0, sizeof *p);
    p->pc = e->pc;
    switch (U.tank_sel) {
    case GEN_RAIN:  p->x = 20 + r * 360; p->y = 30; p->vy = 3.2f; p->max = p->life = 26; break;   /* falls to the water */
    case GEN_SILT: {                         /* a burst rises from one spot in the silt */
        static float sx; static uint32_t sf;
        if (U.frame - sf > 24) sx = 40 + r * 320;
        sf = U.frame;
        p->x = sx + (r - 0.5f) * 12; p->y = 106; p->vy = -0.9f; p->max = p->life = 80; break; /* rises to the surface */
    }
    case GEN_MOTE:  p->x = 40 + r * 320; p->y = 30 + (float)(e->pc % 12) * 6; p->vx = 0.3f; p->vy = -0.1f; p->max = p->life = 90; break;
    case GEN_ECHO:  p->x = 360; p->y = 70; p->vx = -2.5f; p->max = p->life = 120; break;
    case GEN_DRIFT: p->x = 380; p->y = 100 - (float)(e->pc % 12) * 5; p->vx = -2.0f; p->max = p->life = 180; break;
    default:        p->max = p->life = 30; p->x = (float)(e->pc % 12); break;
    }
}

static void gp_step(void)
{
    gp_pulse *= 0.85f;
    for (int i = 0; i < GP_N; i++) {
        gpart_t *p = &gp[i];
        if (p->life <= 0) continue;
        p->life -= 1.0f;
        p->x += p->vx; p->y += p->vy;
        if (U.tank_sel == GEN_RAIN && p->vy > 0 && p->y >= 104) { p->vy = 0; p->y = 104; p->life = p->max = 14; p->vx = 0.001f; }  /* splash */
        if (U.tank_sel == GEN_SILT) {
            p->x += sinf(p->life * 0.3f) * 0.4f;
            if (p->vy < 0 && p->y <= 30) { p->vy = 0; p->y = 30; p->life = p->max = 16; p->vx = 0.001f; }   /* ripple */
        }
    }
}

/* SILT's pond: the grid, its lilies, the stones and the ripples */
#define POND_Y 17
static void pond_ring(float cx, float cy, float r)
{
    int n = (int)(r * 1.2f) + 8;
    for (int i = 0; i < n; i++) {
        float a = (float)i * ORR_TAU / (float)n;
        int x = (int)(cx + sinf(a) * r), y = (int)(cy - cosf(a) * r) + POND_Y;
        if (x >= 1 && x < GFX_W - 1 && y > POND_Y && y < POND_Y + POND_H * POND_CH) gfx_pixel(x, y, C_LIGHT);
    }
}

static void lily_draw(int t, int x, int y)
{
    gfx_hline(x - 4, y - 3, 9, C_LIGHT);
    gfx_fill(x - 7, y - 2, 15, 4, C_LIGHT);
    gfx_hline(x - 4, y + 2, 9, C_LIGHT);
    switch (t) {
    case LILY_BELL:  gfx_fill(x - 1, y - 6, 3, 3, C_LIGHT); gfx_pixel(x, y - 1, C_DARK); break;   /* a flower */
    case LILY_PLUCK: gfx_line(x - 3, y + 1, x + 3, y - 1, C_DARK); break;                       /* a string */
    case LILY_BASS:  gfx_fill(x - 2, y - 1, 5, 3, C_DARK); break;                                 /* a hollow */
    case LILY_CLICK: gfx_vline(x - 2, y - 1, 3, C_DARK); gfx_vline(x + 2, y - 1, 3, C_DARK); break;
    }
}

static void pond_draw(void)
{
    const view_t *v = music_view(U.M);
    for (int r = 0; r <= POND_H; r++) for (int x = 4; x < GFX_W; x += 8) gfx_pixel(x, POND_Y + r * POND_CH, C_LIGHT);
    for (int i = 0; i < POND_RIPPLES; i++)
        if (v->ripple_r[i] >= 0) pond_ring(v->ripple_x[i], v->ripple_y[i], v->ripple_r[i]);
    for (int r = 0; r < POND_H; r++) for (int c = 0; c < POND_W; c++) {
        int x = POND_CW / 2 + c * POND_CW, y = POND_Y + POND_CH / 2 + r * POND_CH;
        if (r == STONE_R && (c == STONE_A_C || c == STONE_B_C)) {
            gfx_fill(x - 8, y - 6, 17, 12, C_LIGHT);
            gfx_text_c(x + 1, y - 3, F_MAIN, 1, C_DARK, c == STONE_A_C ? "A" : "B");
            continue;
        }
        if (v->pond[r][c]) lily_draw(v->pond[r][c], x, y);
        if (v->pond_flash[r][c]) gfx_circle(x, y, 9 + (12 - v->pond_flash[r][c]) / 2, 1, 0, 0, C_LIGHT);
    }
    if (U.pond_edit && (U.frame / 8) % 4) {
        int x = U.pond_x * POND_CW, y = POND_Y + U.pond_y * POND_CH;
        gfx_frame(x + 1, y + 1, POND_CW - 2, POND_CH - 1, C_LIGHT);
    }
}

static void gp_world(int g, int on)
{
    const int y0 = 16, y1 = 116;
    float t = (float)U.frame;
    switch (g) {
    case GEN_RAIN:
        gfx_dither(0, y0 + 1, GFX_W, 9, on ? 0.5f : 0.25f);               /* cloud */
        for (int x = 0; x < GFX_W; x += 4)                                 /* water */
            gfx_pixel(x + (int)(U.frame / 3 % 4), 106 + (int)(sinf((float)x * 0.05f + t * 0.05f) * 1.5f), C_LIGHT);
        for (int i = 0; i < GP_N; i++) {
            gpart_t *p = &gp[i];
            if (p->life <= 0) continue;
            if (p->vx == 0) gfx_vline((int)p->x, (int)p->y, 5, C_LIGHT);
            else { int r = (int)((1.0f - p->life / p->max) * 14.0f) + 1; gfx_hline((int)p->x - r, (int)p->y + 2, 2 * r, C_LIGHT);
                   if (r < 8) { gfx_pixel((int)p->x - r / 2, (int)p->y - r / 2, C_LIGHT); gfx_pixel((int)p->x + r / 2, (int)p->y - r / 2, C_LIGHT); } }
        }
        break;
    case GEN_SILT: pond_draw(); break;
    case GEN_MOTE:
        for (int i = 0; i < 20; i++) gfx_pixel((i * 53 + (int)(t * 0.1f)) % GFX_W, y0 + 6 + (i * 37) % 90, C_LIGHT);
        for (int i = 0; i < GP_N; i++) if (gp[i].life > 0) {
            int s = gp[i].life > gp[i].max - 10 ? 4 : 2;
            gfx_fill((int)gp[i].x, (int)gp[i].y, s, s, C_LIGHT);
        }
        break;
    case GEN_ORBIT: {
        gfx_circle(200, 66, 40, 1, 0, 0, C_LIGHT);
        gfx_disc(200, 66, 6 + (int)(gp_pulse * 4), C_LIGHT);
        float a = t * 0.06f;
        gfx_disc(200 + (int)(sinf(a) * 40), 66 - (int)(cosf(a) * 40), 4, C_LIGHT);
        gfx_circle(200, 66, 46 + (int)(gp_pulse * 6), 1, 2, 4, C_LIGHT);
        break;
    }
    case GEN_DRIFT:
        for (int x = 0; x < GFX_W; x++) gfx_pixel(x, 66 + (int)(sinf((float)x * 0.03f + t * 0.04f) * (6 + gp_pulse * 14)), C_LIGHT);
        for (int i = 0; i < GP_N; i++) if (gp[i].life > 0) gfx_fill((int)gp[i].x, (int)gp[i].y, 6, 2, C_LIGHT);
        break;
    case GEN_ECHO:
        gfx_disc(40, 70, 6, C_LIGHT);
        gfx_circle(360, 70, 6, 1, 0, 0, C_LIGHT);
        for (int i = 0; i < GP_N; i++) if (gp[i].life > 0) {
            int r = (int)((1.0f - gp[i].life / gp[i].max) * 60.0f);
            gfx_arc(360, 70, r + 8, 1, 3.6f, 5.8f, C_LIGHT);
        }
        break;
    case GEN_CHIME:
        for (int i = 0; i < 12; i++) {
            float a = (float)i * ORR_TAU / 12.0f;
            int x = 200 + (int)(sinf(a) * 40), y = 66 - (int)(cosf(a) * 40);
            int lit = 0;
            for (int k = 0; k < GP_N; k++) if (gp[k].life > 0 && (int)gp[k].x == i) lit = 1;
            if (lit) gfx_disc(x, y, 5, C_LIGHT); else gfx_circle(x, y, 3, 1, 0, 0, C_LIGHT);
        }
        break;
    case GEN_ROOT:
        gfx_fill(160, 104, 80, 6, C_LIGHT);
        for (int i = 0; i < GP_N; i++) if (gp[i].life > 0) {
            int r = (int)((1.0f - gp[i].life / gp[i].max) * 80.0f) + 8;
            gfx_arc(200, 108, r, 1, -1.4f, 1.4f, C_LIGHT);
        }
        break;
    case GEN_SWELL: {
        int r = 18 + (int)((sinf(t * 0.025f) * 0.5f + 0.5f) * 22.0f) + (int)(gp_pulse * 6);
        gfx_halo(200, 66, r, 12, on ? 0.5f : 0.25f);
        gfx_circle(200, 66, r, 1, 0, 0, C_LIGHT);
        break;
    }
    }
    if (!on) gfx_text_c(200, 60, F_MAIN, 1, C_LIGHT, "OFF  -  A TO SWITCH ON");
    gfx_hline(0, y1 + 2, GFX_W, C_LIGHT);
}

static int gen_rows(void) { return U.tank_sel == GEN_SILT ? GROWS + 1 : GROWS; }   /* SILT: + POND */

static int gen_row_param(int row)
{
    int g = U.tank_sel;
    return row == 2 ? P_LVL_GEN + g : row == 3 ? P_GEN_REG + g : row == 4 ? P_GEN_LEN + g : P_GEN_X + g;
}

static void gen_own_value(int g, int v, char *out, int n)
{
    static const char *const orbit[4] = { "AUTO", "UP", "DOWN", "RANDOM" };
    static const char *const root[5] = { "AUTO", "BAR", "HALF BAR", "BEAT", "EIGHTHS" };
    switch (g) {
    case GEN_ORBIT: snprintf(out, (size_t)n, "%s", orbit[v & 3]); return;
    case GEN_ROOT: snprintf(out, (size_t)n, "%s", root[v % 5]); return;
    case GEN_CHIME: case GEN_SWELL:
        if (v == 0) snprintf(out, (size_t)n, "AUTO"); else snprintf(out, (size_t)n, "%d", v); return;
    case GEN_ECHO: { int t = 4 + (16 * v) / 5; snprintf(out, (size_t)n, "ABOUT %d.%d S", t / 10, t % 10); return; }
    default: snprintf(out, (size_t)n, "%d", v); return;
    }
}

static void gen_input(const ui_input_t *in)
{
    const view_t *v = music_view(U.M);
    int g = U.tank_sel;
    post(CMD_INPUT, 0, U.octave, 0, 0, 0);
    if (U.pond_edit) {                       /* SILT: placing lilies */
        if (in->pushed & BTN_B) { U.pond_edit = 0; return; }
        if (in->pushed & BTN_LEFT) U.pond_x = (U.pond_x + POND_W - 1) % POND_W;
        if (in->pushed & BTN_RIGHT) U.pond_x = (U.pond_x + 1) % POND_W;
        if (in->pushed & BTN_UP) U.pond_y = (U.pond_y + POND_H - 1) % POND_H;
        if (in->pushed & BTN_DOWN) U.pond_y = (U.pond_y + 1) % POND_H;
        int t = v->pond[U.pond_y][U.pond_x], nt = t;
        if (in->pushed & BTN_A) nt = (t + 1) % LILY_TYPES;
        U.crank_menu += in->crank;
        while (U.crank_menu >= 30.0f) { U.crank_menu -= 30.0f; nt = (nt + 1) % LILY_TYPES; }
        while (U.crank_menu <= -30.0f) { U.crank_menu += 30.0f; nt = (nt + LILY_TYPES - 1) % LILY_TYPES; }
        if (nt != t) post(CMD_POND, U.pond_x, U.pond_y, nt, 0, 0);
        return;
    }
    int nrows = gen_rows();
    if (in->pushed & BTN_B) { go(S_TANK); return; }
    if (in->pushed & BTN_UP) U.gen_sel = (U.gen_sel + nrows - 1) % nrows;
    if (in->pushed & BTN_DOWN) U.gen_sel = (U.gen_sel + 1) % nrows;
    if (U.gen_sel == GROWS) {                /* SILT: POND */
        if (in->pushed & (BTN_A | BTN_RIGHT)) { U.pond_edit = 1; U.crank_menu = 0; }
        return;
    }
    int d = 0;
    if (in->pushed & BTN_LEFT) d = -1;
    if (in->pushed & BTN_RIGHT) d = 1;
    U.crank_menu += in->crank;
    float step = U.gen_sel <= 1 ? 36.0f : 360.0f / (float)param_max[gen_row_param(U.gen_sel)];
    if (step > 90.0f) step = 90.0f;
    while (U.crank_menu >= step) { U.crank_menu -= step; d++; }
    while (U.crank_menu <= -step) { U.crank_menu += step; d--; }
    if (U.gen_sel == 0) {
        if ((in->pushed & BTN_A) || d) post(CMD_GEN_ON, g, d ? d > 0 : !v->gen_on[g], 0, 0, 0);
    } else if (U.gen_sel == 1) {
        int dn = (int)v->gen_dens[g] + d;
        if (in->pushed & BTN_A) dn = v->gen_dens[g] >= 10 ? 0 : dn + 1;
        dn = dn < 0 ? 0 : dn > 10 ? 10 : dn;
        if (dn != v->gen_dens[g]) post(CMD_GEN_DENS, g, dn, 0, 0, 0);
        if (dn > 0 && !v->gen_on[g] && d > 0) post(CMD_GEN_ON, g, 1, 0, 0, 0);
    } else {
        int p = gen_row_param(U.gen_sel);
        if (d) param_change(p, d);
        if (in->pushed & BTN_A) param_change(p, U.set.param[p] >= param_max[p] ? -param_max[p] : 1);
    }
}

static void gen_draw(void)
{
    const view_t *v = music_view(U.M);
    int g = U.tank_sel;
    title_bar("< TANK", gen_names[g], "B BACK");
    gp_world(g, v->gen_on[g]);
    static const char *const rowname[GROWS] = { "ON", "DENSITY", "LEVEL", "REGISTER", "NOTE LENGTH", 0 };
    static const char *const rowhelp[GROWS - 1] = { "A SWITCHES IT ON OR OFF", "HOW OFTEN IT PLAYS",
        "ITS VOLUME; 7 IS AS DESIGNED", "OCTAVES UP OR DOWN", "SHORTER OR LONGER NOTES; 5 AS DESIGNED" };
    int nrows = gen_rows(), rh = nrows > GROWS ? 14 : 15;
    for (int r = 0; r < nrows; r++) {
        int y = 121 + r * rh;
        int s = r == U.gen_sel && !U.pond_edit, c = s ? C_DARK : C_LIGHT;
        if (s) gfx_fill(10, y, 380, rh - 1, C_LIGHT);
        if (r == GROWS) {
            int nl = 0;
            for (int yy = 0; yy < POND_H; yy++) for (int xx = 0; xx < POND_W; xx++) nl += v->pond[yy][xx] != 0;
            char t[24]; snprintf(t, sizeof t, "%d LILIES  A EDIT", nl);
            gfx_text(20, y + 3, F_MAIN, 1, c, "POND");
            gfx_text_r(380, y + 3, F_MAIN, 1, c, t);
            continue;
        }
        gfx_text(20, y + 3, F_MAIN, 1, c, r == 5 ? gen_own[g] : rowname[r]);
        int val, mx;
        char t[24];
        if (r == 0) { val = v->gen_on[g]; mx = 1; snprintf(t, sizeof t, "%s", val ? "ON" : "OFF"); }
        else if (r == 1) { val = v->gen_dens[g]; mx = 10; snprintf(t, sizeof t, "%d", val); }
        else {
            int p = gen_row_param(r);
            val = U.set.param[p]; mx = param_max[p];
            if (r == 3) { int o = val - 2; if (o) snprintf(t, sizeof t, "%+d OCT", o); else snprintf(t, sizeof t, "AS DESIGNED"); }
            else if (r == 5) gen_own_value(g, val, t, sizeof t);
            else snprintf(t, sizeof t, "%d", val);
        }
        if (r > 0) {
            int w = 120, bx = 150;
            gfx_frame(bx, y + 3, w, 8, c);
            gfx_fill(bx + 2, y + 5, (w - 4) * val / mx, 4, c);
        }
        gfx_text_r(380, y + 3, F_MAIN, 1, c, t);
    }
    static const char *const lily[LILY_TYPES] = { "EMPTY", "BELL", "PLUCK", "BASS", "CLICK" };
    char h[64];
    if (U.pond_edit) {
        snprintf(h, sizeof h, "%s   D-PAD MOVE  A/CRANK LILY  B DONE", lily[v->pond[U.pond_y][U.pond_x]]);
        gfx_text_c(200, 230, F_SMALL, 1, C_LIGHT, h);
    } else if (U.gen_sel == GROWS) gfx_text_c(200, 230, F_SMALL, 1, C_LIGHT, "PLACE LILIES; THE STONES SEND RIPPLES");
    else gfx_text_c(200, 230, F_SMALL, 1, C_LIGHT, U.gen_sel == 5 ? gen_own_help[g] : rowhelp[U.gen_sel]);
}

/* ---- DRUMS: the tenth TANK row, a 16-step grid -------------------------------------- */
#define DRUM_ROWS 6
static const char *const drum_short[DR_COUNT] = { "KICK", "SNARE", "CLAP", "HAT", "OPEN", "TOM" };

static void drums_grid_draw(void)
{
    const view_t *v = music_view(U.M);
    const int x0 = 50, cw = 21, y0 = 19, ch = 15;
    if (v->drums_on) gfx_dither(x0 + v->drum_step * cw, y0, cw - 1, ch * DR_COUNT, 0.25f);   /* the playhead */
    for (int d = 0; d < DR_COUNT; d++) {
        int y = y0 + d * ch;
        gfx_text(6, y + 4, F_SMALL, 1, C_LIGHT, drum_short[d]);
        if (v->drum_flash[d]) gfx_fill(40, y + 4, 4, 6, C_LIGHT);
        for (int i = 0; i < DR_STEPS; i++) {
            int x = x0 + i * cw;
            int st = v->drums[d][i];
            if (st == 2) gfx_fill(x + 3, y + 3, cw - 7, ch - 6, C_LIGHT);
            else if (st == 1) { gfx_frame(x + 3, y + 3, cw - 7, ch - 6, C_LIGHT); gfx_fill(x + 6, y + 6, cw - 13, ch - 12, C_LIGHT); }
            else gfx_pixel(x + cw / 2 - 1, y + ch / 2, C_LIGHT);
        }
    }
    for (int b = 1; b < 4; b++) gfx_vline(x0 + b * 4 * cw - 1, y0, ch * DR_COUNT, C_LIGHT);   /* beats */
    if (U.drum_edit && (U.frame / 6) % 4) gfx_frame(x0 + U.drum_x * cw + 1, y0 + U.drum_y * ch + 1, cw - 3, ch - 2, C_LIGHT);
    gfx_hline(0, y0 + ch * DR_COUNT + 2, GFX_W, C_LIGHT);
}

static void drums_input(const ui_input_t *in)
{
    const view_t *v = music_view(U.M);
    post(CMD_INPUT, 0, U.octave, 0, 0, 0);
    if (U.drum_edit) {
        if (in->pushed & BTN_B) { U.drum_edit = 0; return; }
        if (in->pushed & BTN_LEFT) U.drum_x = (U.drum_x + DR_STEPS - 1) % DR_STEPS;
        if (in->pushed & BTN_RIGHT) U.drum_x = (U.drum_x + 1) % DR_STEPS;
        if (in->pushed & BTN_UP) U.drum_y = (U.drum_y + DR_COUNT - 1) % DR_COUNT;
        if (in->pushed & BTN_DOWN) U.drum_y = (U.drum_y + 1) % DR_COUNT;
        int st = v->drums[U.drum_y][U.drum_x], ns = st;
        if (in->pushed & BTN_A) ns = (st + 1) % 3;
        U.crank_menu += in->crank;
        while (U.crank_menu >= 36.0f) { U.crank_menu -= 36.0f; ns = (ns + 1) % 3; }
        while (U.crank_menu <= -36.0f) { U.crank_menu += 36.0f; ns = (ns + 2) % 3; }
        if (ns != st) post(CMD_DRUM, U.drum_y, U.drum_x, ns, 0, 0);
        return;
    }
    if (in->pushed & BTN_B) { go(S_TANK); return; }
    if (in->pushed & BTN_UP) U.drum_sel = (U.drum_sel + DRUM_ROWS - 1) % DRUM_ROWS;
    if (in->pushed & BTN_DOWN) U.drum_sel = (U.drum_sel + 1) % DRUM_ROWS;
    int d = 0;
    if (in->pushed & BTN_LEFT) d = -1;
    if (in->pushed & BTN_RIGHT) d = 1;
    U.crank_menu += in->crank;
    float step = U.drum_sel == 4 ? 60.0f : 36.0f;
    while (U.crank_menu >= step) { U.crank_menu -= step; d++; }
    while (U.crank_menu <= -step) { U.crank_menu += step; d--; }
    switch (U.drum_sel) {
    case 0: if ((in->pushed & BTN_A) || d) post(CMD_DRUMS_ON, d ? d > 0 : !v->drums_on, 0, 0, 0, 0); break;
    case 1: case 2: case 3: {
        int p = P_DRUM_LVL + U.drum_sel - 1;
        if (d) param_change(p, d);
        if (in->pushed & BTN_A) param_change(p, U.set.param[p] >= param_max[p] ? -param_max[p] : 1);
        break;
    }
    case 4:
        if (d) U.drum_preset = (U.drum_preset + DR_PRESETS + (d > 0 ? 1 : -1)) % DR_PRESETS;
        if (in->pushed & BTN_A) { post(CMD_DRUM_PRESET, U.drum_preset, 0, 0, 0, 0); toast("PATTERN LOADED"); }
        break;
    case 5:
        if (in->pushed & (BTN_A | BTN_RIGHT)) { U.drum_edit = 1; U.crank_menu = 0; }
        break;
    }
}

static void drums_draw(void)
{
    const view_t *v = music_view(U.M);
    title_bar("< TANK", "DRUMS", "B BACK");
    drums_grid_draw();
    static const char *const rown[DRUM_ROWS] = { "ON", "LEVEL", "SWING", "TUNE", "PATTERN", "STEPS" };
    static const char *const rowh[DRUM_ROWS] = { "A SWITCHES THE DRUMS ON OR OFF", "THEIR VOLUME; 7 IS AS DESIGNED",
        "THE OFF-BEAT SIXTEENTHS PLAY LATE", "ALL THE DRUMS UP OR DOWN, 5 AS DESIGNED",
        "PICK ONE, A LOADS IT (REPLACES THE STEPS)", "EDIT THE GRID" };
    for (int r = 0; r < DRUM_ROWS; r++) {
        int y = 114 + r * 17;
        int s = r == U.drum_sel && !U.drum_edit, c = s ? C_DARK : C_LIGHT;
        if (s) gfx_fill(10, y, 380, 16, C_LIGHT);
        gfx_text(20, y + 4, F_MAIN, 1, c, rown[r]);
        char t[32] = "";
        if (r == 0) snprintf(t, sizeof t, "%s", v->drums_on ? "ON" : "OFF");
        else if (r <= 3) {
            int p = P_DRUM_LVL + r - 1, val = U.set.param[p];
            gfx_frame(150, y + 4, 120, 8, c);
            gfx_fill(152, y + 6, 116 * val / param_max[p], 4, c);
            snprintf(t, sizeof t, "%d", val);
        } else if (r == 4) snprintf(t, sizeof t, "< %s >", drum_preset_names[U.drum_preset]);
        else snprintf(t, sizeof t, "A EDIT");
        gfx_text_r(380, y + 4, F_MAIN, 1, c, t);
    }
    static const char *const stn[3] = { "OFF", "ON", "ACCENT" };
    char h[64];
    if (U.drum_edit) {
        snprintf(h, sizeof h, "%s STEP %d: %s   A/CRANK CHANGE  B DONE", drum_names[U.drum_y], U.drum_x + 1,
                 stn[v->drums[U.drum_y][U.drum_x] % 3]);
        gfx_text_c(200, 222 + 9, F_SMALL, 1, C_LIGHT, h);
    } else gfx_text_c(200, 231, F_SMALL, 1, C_LIGHT, rowh[U.drum_sel]);
}

/* ---- SETTINGS / ABOUT ------------------------------------------------------------------ */
#define NSET 8
#define SET_ABOUT 7
#define SET_START 0
#define SET_STOP 1
static void set_change(int row, int d)
{
    settings_t *s = &U.set;
    row -= 2;
    switch (row) {
    case 0: s->bpm = (uint8_t)orr_clampf((float)(music_view(U.M)->bpm + d), 60, 90); break;   /* from what is playing */
    case 1: s->momlen_10 = (uint8_t)orr_clampf((float)(s->momlen_10 + d), 12, 24); break;
    case 2: s->tilt = !s->tilt; break;
    case 3: s->mic = !s->mic; break;
    case 4: s->speaker = (uint8_t)((s->speaker + 3 + d) % 3); break;
    default: return;
    }
    switch (row) {                                   /* only what changed: the rest stays put */
    case 0: post(CMD_BPM, s->bpm, 0, 0, 0, 0); break;
    case 1: post(CMD_MOMLEN, s->momlen_10 * 10, 0, 0, 0, 0); break;
    case 4: post(CMD_SPEAKER, speaker_active(), 0, 0, 0, 0); break;
    default: break;
    }
    U.pending_settings = 1;
}

static void settings_input(const ui_input_t *in)
{
    post(CMD_INPUT, 0, U.octave, 0, 0, 0);
    if (in->pushed & BTN_B) { go(S_PLAY); return; }
    if (in->pushed & BTN_UP) U.set_sel = (U.set_sel + NSET - 1) % NSET;
    if (in->pushed & BTN_DOWN) U.set_sel = (U.set_sel + 1) % NSET;
    if (in->pushed & BTN_LEFT) set_change(U.set_sel, -1);
    if (in->pushed & BTN_RIGHT) set_change(U.set_sel, 1);
    if (in->pushed & BTN_A) {
        if (U.set_sel == SET_ABOUT) go(S_ABOUT);
        else if (U.set_sel == SET_START) { post(CMD_TRANSPORT, 1, 0, 0, 0, 0); go(S_PLAY); }
        else if (U.set_sel == SET_STOP) post(CMD_TRANSPORT, 0, 0, 0, 0, 0);
        else set_change(U.set_sel, 1);
    }
    U.crank_menu += in->crank;
    int cr = U.set_sel == 2 || U.set_sel == 3;       /* TEMPO and MOMENTUM take the crank */
    while (U.crank_menu >= 30.0f) { U.crank_menu -= 30.0f; if (cr) set_change(U.set_sel, 1); }
    while (U.crank_menu <= -30.0f) { U.crank_menu += 30.0f; if (cr) set_change(U.set_sel, -1); }
}

static void settings_draw(void)
{
    static const char *names[NSET] = { "START", "STOP", "TEMPO", "MOMENTUM", "TILT", "MIC", "SPEAKER", "ABOUT" };
    const view_t *vw = music_view(U.M);
    static const char *spk[3] = { "AUTO", "ON", "OFF" };
    title_bar("SETTINGS", NULL, "B BACK");
    for (int i = 0; i < NSET; i++) {
        int y = 22 + i * 22;
        char v[32] = "";
        switch (i) {
        case 0: snprintf(v, sizeof v, "%s", vw->scene >= 0 ? "A: SCENE FROM THE TOP" : "A: FROM THE TOP"); break;
        case 1: snprintf(v, sizeof v, "%s", vw->stopped ? "STOPPED" : "A"); break;
        case 2: snprintf(v, sizeof v, "%d BPM", vw->bpm); break;
        case 3: snprintf(v, sizeof v, "%d S", U.set.momlen_10 * 10); break;
        case 4: snprintf(v, sizeof v, "%s", U.set.tilt ? "ON" : "OFF"); break;
        case 5: snprintf(v, sizeof v, "%s", U.set.mic ? "ON" : "OFF"); break;
        case 6: snprintf(v, sizeof v, "%s", spk[U.set.speaker % 3]); break;
        case 7: snprintf(v, sizeof v, "A"); break;
        }
        int sel = i == U.set_sel;
        if (sel) gfx_fill(10, y, 380, 20, C_LIGHT);
        int c = sel ? C_DARK : C_LIGHT;
        gfx_text(22, y + 6, F_MAIN, 1, c, names[i]);
        gfx_text_r(378, y + 6, F_MAIN, 1, c, v);
    }
    /* how hard the sound engine is working (the device's millisecond clock) */
    char a[48];
    if (ui_audio_load >= 0) snprintf(a, sizeof a, "AUDIO LOAD %d%%   GAPS %d", ui_audio_load, ui_audio_worst);
    else snprintf(a, sizeof a, "AUDIO LOAD: ON THE PLAYDATE ONLY");
    gfx_text_c(200, 204, F_MAIN, 1, C_LIGHT, a);
}

static void about_draw(void)
{
    title_bar("ABOUT", NULL, "B BACK");
    gfx_text_c(200, 26, F_MAIN, 3, C_LIGHT, ORR_NAME);
    char v[48]; snprintf(v, sizeof v, "VERSION %s  BUILT %s", ORR_VERSION, __DATE__);
    gfx_text_c(200, 54, F_SMALL, 1, C_LIGHT, v);
    gfx_text_c(200, 66, F_MAIN, 1, C_LIGHT, "BY SYNTH CENTRIC");
    static const char *bio[] = {
        "DAN SCHWEBEL, KNOWN AS SYNTH CENTRIC, IS AN AUSTRALIAN",
        "BEAT MAKER, MUSIC PRODUCER, WRITER AND EDUCATOR.",
        "",
        "ORRERY IS THE AMBIENT COUNTERPART TO HIS ETCH SERIES:",
        "MUSIC YOU KEEP ALIVE BY TURNING IT.",
        "",
        "CONCEPT, SOUND AND DESIGN: SYNTH CENTRIC.",
        "BUILT WITH CLAUDE CODE.",
        "WITH ADMIRATION FOR TOSHIO IWAI'S ELECTROPLANKTON.",
        "",
        "CODE MIT. NAME, SCENES, SOUNDS, ART AND FONTS RESERVED",
        "BY SYNTH CENTRIC. CORROSION FROM ETCH (MIT)."
    };
    for (int i = 0; i < (int)(sizeof bio / sizeof bio[0]); i++)
        gfx_text_c(200, 84 + i * 11, F_SMALL, 1, C_LIGHT, bio[i]);
}

/* ---- boot, title, first run ------------------------------------------------------------ */
static void boot_draw(void)
{
    gfx_text_c(200, 112, F_MAIN, 3, C_LIGHT, "SYNTH CENTRIC");
}

static void title_draw(void)
{
    U.spin += 0.03f + orr_clampf((float)U.sframes / 90.0f, 0, 1) * 0.05f;
    float lvl = orr_clampf((float)U.sframes / 60.0f, 0, 1) * 0.8f;
    gfx_halo(200, 96, 39, (int)(lvl * 14), lvl);
    gfx_disc(200, 96, 38, C_DARK);
    gfx_circle(200, 96, 36, 2, 0, 0, C_LIGHT);
    gfx_thick_line(200 + (int)(sinf(U.spin) * 35), 96 - (int)(cosf(U.spin) * 35),
                   200 + (int)(sinf(U.spin) * 42), 96 - (int)(cosf(U.spin) * 42), 2, C_LIGHT);
    gfx_arc(200, 96, 36, 5, U.spin, U.spin + 0.9f, C_LIGHT);
    gfx_text_c(200, 150, F_MAIN, 3, C_LIGHT, ORR_NAME);
    gfx_text_c(200, 176, F_MAIN, 1, C_LIGHT, "MUSIC YOU KEEP ALIVE BY TURNING IT");
    if (U.resume_ok) gfx_text_c(200, 206, F_MAIN, 1, C_LIGHT, "RESUME LAST PIECE?   A YES   B NEW");
    else if ((U.frame / 20) % 2) gfx_text_c(200, 206, F_MAIN, 1, C_LIGHT, "PRESS A");
    gfx_text_c(200, 226, F_SMALL, 1, C_LIGHT, "BY SYNTH CENTRIC");
}

static void intro_draw(void)
{
    static const char *t[3][2] = {
        { "CRANK TO PLAY", "HOLD A, B OR BOTH FOR HIGHER NOTES" },
        { "HOLD DOWN TO RECORD", "A PHRASE BECOMES A SPINNING RING" },
        { "DOCK THE CRANK", "AND IT PLAYS BY ITSELF" }
    };
    gfx_text_c(200, 96, F_MAIN, 2, C_LIGHT, t[U.intro_card][0]);
    gfx_text_c(200, 120, F_MAIN, 1, C_LIGHT, t[U.intro_card][1]);
    char n[24]; snprintf(n, sizeof n, "%d / 3   A", U.intro_card + 1);
    gfx_text_c(200, 210, F_SMALL, 1, C_LIGHT, n);
}

static void start_playing(void)
{
    if (!U.set.firstrun_done) { U.intro_card = 0; go(S_INTRO); }
    else go(S_PLAY);
}

/* ---- the frame -------------------------------------------------------------------------- */
void ui_init(const ui_platform_t *p, uint8_t *fbp, uint32_t seed)
{
    memset(&U, 0, sizeof U);
    U.P = p;
    U.M = music_get();
    music_init(U.M, seed);
    gfx_target(fbp);
    settings_load();
    settings_apply();
    U.resume_ok = U.P->file_read("last.orr", filebuf, 16) > 10;
    U.menu_key = -1; U.menu_scale = -1; U.menu_view = 0;
    go(S_BOOT);
}

void ui_tour_tank(int row) { U.tank_sel = row; go(S_TANK); }
int ui_skip_boot(void) { if (U.screen == S_BOOT) go(S_TITLE); return 1; }

void ui_menu(int item, int value)
{
    if (item == 0) { post(CMD_KEY, value, 0, 0, 0, 0); U.menu_key = value; }
    else if (item == 1) { post(CMD_SCALE, value, 0, 0, 0, 0); U.menu_scale = value; }
    else if (item == 2) {
        U.menu_view = value;
        if (U.screen < S_PLAY) return;
        static const int map[VIEW_COUNT] = { S_PLAY, S_TANK, S_SYNTH, S_MIXER, S_ALBUM, S_SLOTS, S_SETTINGS };
        if (value >= 0 && value < VIEW_COUNT) {
            if (map[value] == S_SLOTS) slot_meta_load();
            go(map[value]);
        }
    }
}

int ui_menu_sync(int *key, int *scale, int *view)
{
    const view_t *v = music_view(U.M);
    int vv = (U.screen == S_TANK || U.screen == S_GEN || U.screen == S_DRUMS) ? VIEW_TANK : U.screen == S_ALBUM ? VIEW_ALBUM :
             U.screen == S_SYNTH ? VIEW_SYNTH : U.screen == S_MIXER ? VIEW_MIXER :
             U.screen == S_SLOTS ? VIEW_SLOTS : (U.screen == S_SETTINGS || U.screen == S_ABOUT) ? VIEW_SETTINGS : VIEW_PLAY;
    int ch = v->key != U.menu_key || v->scale != U.menu_scale || vv != U.menu_view;
    U.menu_key = v->key; U.menu_scale = v->scale; U.menu_view = vv;
    *key = v->key; *scale = v->scale; *view = vv;
    return ch;
}

void ui_pause(void)
{
    if (U.pending_settings) { U.pending_settings = 0; settings_save(); }
    if (U.screen < S_PLAY || U.pending_save) return;
    /* immediately: on exit there may be no next frame.  The audio callback may
     * touch a ring meanwhile; at worst one frame of a gesture is torn. */
    music_snapshot_now(U.M);
    music_stage(U.M)->octave = (int8_t)U.octave;
    piece_write_stage("last.orr");
}

void ui_frame(const ui_input_t *in)
{
    U.frame++;
    U.sframes++;
    const view_t *v = music_view(U.M);

    if (in->pushed || fabsf(in->crank) > 2.0f) post(CMD_TOUCH, 0, 0, 0, 0, 0);
    if (U.frame % 30 == 0) post(CMD_SPEAKER, speaker_active(), 0, 0, 0, 0);
    post(CMD_ALBUM, in->docked, 0, 0, 0, 0);

    /* the accelerometer runs only when tilt is on, or for AXIAL TILT */
    int want_accel = U.set.tilt || (v->scene >= 0 && orr_scenes[v->scene].tilt);
    if (want_accel != U.accel_on && U.P->accel) { U.P->accel(want_accel); U.accel_on = want_accel; }
    if (U.accel_on) post(CMD_TILT, 0, 0, 0, in->ax, in->ay);

    /* microphone sampling into the focused ring */
    if (U.mic_ring && U.P->mic_done && U.P->mic_done()) {
        U.P->mic(0);
        post(CMD_SAMPLE, U.mic_ring - 1, 0, 0, 0, 0);
        toast("SAMPLED");
        U.mic_ring = 0;
    }

    note_ev_t e;
    while (music_event(U.M, &e)) {
        if (U.screen == S_PLAY) part_spawn(&e);
        else if (U.screen == S_GEN && e.gen == U.tank_sel) gp_spawn(&e);
    }
    part_step(U.accel_on ? in->ax : 0.0f);
    if (U.screen == S_GEN) gp_step();

    gfx_clear(C_DARK);
    switch (U.screen) {
    case S_BOOT:
        boot_draw();
        post(CMD_INPUT, 0, 0, 0, 0, 0);
        if (U.sframes > 45 || in->pushed) go(S_TITLE);
        break;
    case S_TITLE:
        title_draw();
        post(CMD_INPUT, 0, 0, 0, 0, 0);
        if (U.resume_ok) {
            if (in->pushed & BTN_A) { piece_load_file("last.orr"); start_playing(); }
            else if (in->pushed & BTN_B) start_playing();
        } else if (in->pushed & BTN_A) start_playing();
        break;
    case S_INTRO:
        intro_draw();
        post(CMD_INPUT, 0, 0, 0, 0, 0);
        if (in->pushed & (BTN_A | BTN_B)) {
            if (++U.intro_card >= 3) { U.set.firstrun_done = 1; settings_save(); go(S_PLAY); }
        }
        break;
    case S_PLAY:
        play_input(in);
        if (U.screen == S_PLAY) play_draw(in);
        break;
    case S_TANK: tank_input(in); if (U.screen == S_TANK) tank_draw(); break;
    case S_GEN: gen_input(in); if (U.screen == S_GEN) gen_draw(); break;
    case S_DRUMS: drums_input(in); if (U.screen == S_DRUMS) drums_draw(); break;
    case S_ALBUM: album_input(in); if (U.screen == S_ALBUM) album_draw(in); break;
    case S_SLOTS: slots_input(in); if (U.screen == S_SLOTS) slots_draw(); break;
    case S_SETTINGS: settings_input(in); if (U.screen == S_SETTINGS) settings_draw(); break;
    case S_SYNTH: params_input(in, 0, synth_rows, SYNTH_ROWS, &U.synth_sel); if (U.screen == S_SYNTH) params_draw("SYNTH", "LIVE AND RINGS", 0, synth_rows, SYNTH_ROWS, U.synth_sel); break;
    case S_MIXER: params_input(in, P_MIX_FIRST, NULL, P_MIX_N, &U.mix_sel); if (U.screen == S_MIXER) params_draw("MIXER", "LEVELS AND FX", P_MIX_FIRST, NULL, P_MIX_N, U.mix_sel); break;
    case S_ABOUT:
        post(CMD_INPUT, 0, U.octave, 0, 0, 0);
        about_draw();
        if (in->pushed & (BTN_A | BTN_B)) go(S_SETTINGS);
        break;
    }
    draw_toast();
}
