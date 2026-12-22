/*
 * ORRERY -- by Synth Centric
 * Host tests: make test
 */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "music.h"
#include "harmony.h"
#include "save.h"
#include "dsp.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int16_t L[ORR_FRAME_SAMPLES], R[ORR_FRAME_SAMPLES];
static void post(music_t *m, int cmd, int a, int b, int c, float f)
{
    cmd_t k = { (uint8_t)cmd, (int16_t)a, (int16_t)b, (int16_t)c, f, 0 };
    music_post(m, &k);
}
static void frame(music_t *m) { music_render(m, L, R, ORR_FRAME_SAMPLES); }
static void crank_frame(music_t *m, int layer, float deg)
{
    post(m, CMD_INPUT, layer, 0, 1, deg);
    frame(m);
}

static void test_degree_grid(void)
{
    /* every button x direction lands on eight different in-scale notes, rising */
    for (int sc = 0; sc < SC_COUNT; sc++)
        for (int key = 0; key < 12; key++) {
            int prev = -1;
            for (int d = 0; d < 8; d++) {
                int m = harm_degree_midi(key, sc, d, 0, 48);
                CHECK(harm_in_scale(key, sc, m), "degree %d not in scale %d key %d", d, sc, key);
                CHECK(m > prev, "degrees must rise: scale %d key %d degree %d", sc, key, d);
                prev = m;
            }
            CHECK(harm_degree_midi(key, sc, 0, 1, 48) - harm_degree_midi(key, sc, 0, 0, 48) == 12, "octave step");
        }
}

static void test_snap_step(void)
{
    for (int sc = 0; sc < SC_COUNT; sc++)
        for (int m = 30; m < 100; m++) {
            int s = harm_snap(5, sc, m);
            CHECK(harm_in_scale(5, sc, s) && abs(s - m) <= 6, "snap %d", m);
            int u = harm_step(5, sc, m, 1), d = harm_step(5, sc, m, -1);
            CHECK(u > s && d < s && harm_in_scale(5, sc, u) && harm_in_scale(5, sc, d), "step");
        }
}

/* the live voice: a turn makes sound, stopping spins down instead of cutting */
static void test_live_voice(void)
{
    music_t *m = music_get();
    music_init(m, 7);
    post(m, CMD_GEN_ON, GEN_MOTE, 0, 0, 0); post(m, CMD_GEN_ON, GEN_CHIME, 0, 0, 0); post(m, CMD_GEN_ON, GEN_ECHO, 0, 0, 0);
    for (int i = 0; i < 5; i++) crank_frame(m, 0, 0);
    CHECK(music_view(m)->live_level == 0, "silent before the crank");
    crank_frame(m, 0, 1.0f);
    CHECK(music_view(m)->live_level == 0, "dead zone: 1 degree a frame stays silent");
    for (int i = 0; i < 20; i++) crank_frame(m, 0, 20.0f);
    float on = music_view(m)->live_level;
    CHECK(on > 0.2f, "cranking sounds (%f)", on);
    int frames = 0;
    while (music_view(m)->live_level > 0.0f && frames < 400) { crank_frame(m, 0, 0); frames++; }
    CHECK(frames > 30 && frames < 160, "momentum release 1.5-4 s, got %d frames", frames);
}

/* rocking: quick reversals alternate the layer's two notes without new voices */
static void test_rock(void)
{
    music_t *m = music_get();
    music_init(m, 9);
    post(m, CMD_GEN_ON, GEN_MOTE, 0, 0, 0); post(m, CMD_GEN_ON, GEN_CHIME, 0, 0, 0); post(m, CMD_GEN_ON, GEN_ECHO, 0, 0, 0);
    for (int i = 0; i < 10; i++) crank_frame(m, 1, 15.0f);
    int v0 = music_view(m)->active_voices;
    for (int i = 0; i < 30; i++) crank_frame(m, 1, (i / 2) % 2 ? -15.0f : 15.0f);
    int v1 = music_view(m)->active_voices;
    CHECK(v1 <= v0 + 1, "a rock re-pitches one voice (%d -> %d)", v0, v1);
}

static int record_ring(music_t *m, int frames, int layer)
{
    post(m, CMD_REC, 0, 0, 0, 0); frame(m);
    for (int i = 0; i < frames; i++) crank_frame(m, layer, 14.0f);
    post(m, CMD_REC, 0, 0, 0, 0); frame(m);
    int n = 0;
    for (int i = 0; i < ORR_RINGS; i++) n += music_view(m)->ring[i].used;
    return n;
}

static void test_record_snap(void)
{
    music_t *m = music_get();
    music_init(m, 11);
    /* 72 BPM: 100 frames a bar.  130 frames snaps to 1 bar; 380 to 4 bars */
    CHECK(record_ring(m, 130, 0) == 1, "first ring");
    CHECK(music_view(m)->ring[0].bars == 1, "130 frames -> 1 bar (got %d)", music_view(m)->ring[0].bars);
    record_ring(m, 380, 1);
    CHECK(music_view(m)->ring[1].bars == 4, "380 frames -> 4 bars (got %d)", music_view(m)->ring[1].bars);
    int before = 0; for (int i = 0; i < ORR_RINGS; i++) before += music_view(m)->ring[i].used;
    record_ring(m, 8, 0);   /* under half a second: dropped */
    int after = 0; for (int i = 0; i < ORR_RINGS; i++) after += music_view(m)->ring[i].used;
    CHECK(after == before, "short recordings are discarded");
    CHECK(record_ring(m, 120, 2) == ORR_REC_RINGS, "a third ring replaces one: still %d", ORR_REC_RINGS);
}

static void test_momentum(void)
{
    music_t *m = music_get();
    music_init(m, 13);
    post(m, CMD_MOMLEN, 120, 0, 0, 0);
    record_ring(m, 100, 0);
    for (int i = 0; i < 30 * 60; i++) { post(m, CMD_INPUT, 0, 0, 0, 0); frame(m); }
    float mo = music_view(m)->ring[0].momentum;
    CHECK(fabsf(mo - 0.5f) < 0.03f, "momentum after 60 s of 120 s is ~0.5 (%f)", mo);
    post(m, CMD_PUSH, 0, 0, 0, 100.0f); frame(m);
    CHECK(fabsf(music_view(m)->ring[0].momentum - (mo + 0.2f)) < 0.03f, "100 degrees of pushing adds 0.2");
    post(m, CMD_PUSH, 0, 0, 0, -50.0f); frame(m);
    CHECK(music_view(m)->ring[0].momentum < mo + 0.2f - 0.08f, "braking removes momentum");
    for (int i = 0; i < 30 * 150; i++) { post(m, CMD_INPUT, 0, 0, 0, 0); frame(m); }
    CHECK(!music_view(m)->ring[0].used, "a ring left alone stops and empties its slot");
}

/* generators only ever play in key: tap the DSP to read every note's pitch */
static void test_generators_in_key(void)
{
    music_t *m = music_get();
    for (int sc = 0; sc < SC_COUNT; sc++) {
        music_init(m, 100 + (uint32_t)sc);
        post(m, CMD_KEY, 3, 0, 0, 0); post(m, CMD_SCALE, sc, 0, 0, 0);
        for (int g = 0; g < ORR_GENS; g++) { post(m, CMD_GEN_ON, g, 1, 0, 0); post(m, CMD_GEN_DENS, g, 10, 0, 0); }
        record_ring(m, 120, 0); record_ring(m, 140, 2);
        /* a phrase for ECHO, then quiet */
        for (int i = 0; i < 40; i++) crank_frame(m, i / 10 % 4, (i / 3) % 2 ? -14.0f : 14.0f);
        int notes = 0, bad = 0;
        dsp_t *d = (dsp_t *)m;          /* the DSP is the engine's first member */
        float seen[ORR_VOICES] = { 0 };
        for (int f = 0; f < 30 * 120; f++) {
            post(m, CMD_INPUT, 0, 0, 0, 0); frame(m);
            for (int i = 0; i < ORR_VOICES; i++) {
                voice_t *v = &d->v[i];
                if (v->type == VT_FREE || !v->is_gen) { seen[i] = 0; continue; }
                if (v->freq_target == seen[i]) continue;
                seen[i] = v->freq_target;
                float midi = 69.0f + 12.0f * log2f(v->freq_target / 440.0f);
                int mi = (int)lrintf(midi);
                notes++;
                if (fabsf(midi - (float)mi) > 0.05f || !harm_in_scale(3, sc, mi)) bad++;
            }
            CHECK(dsp_active_gen(d) <= ORR_GEN_VOICES, "generator voice budget");
            CHECK(dsp_active(d) <= ORR_VOICES, "voice pool");
        }
        CHECK(notes > 40, "scale %d: generators played (%d notes)", sc, notes);
        CHECK(bad == 0, "scale %d: %d of %d generator notes out of key", sc, bad, notes);
    }
}

static void test_save_roundtrip(void)
{
    static piece_t a, b;
    static uint8_t buf[SAVE_MAX_BYTES], buf2[SAVE_MAX_BYTES];
    music_t *m = music_get();
    music_init(m, 21);
    record_ring(m, 150, 1); record_ring(m, 300, 2);
    post(m, CMD_STAGE_OUT, 0, 0, 0, 0); frame(m);
    CHECK(music_stage_ready(m), "stage ready");
    a = *music_stage(m);
    a.ring[1].has_sample = 1;
    for (int i = 0; i < ORR_SAMPLE_LEN; i++) a.ring[1].sample[i] = (int16_t)(i * 7);
    int n = save_write(&a, 12345, buf, sizeof buf);
    CHECK(n > 0, "save writes");
    uint32_t date = 0;
    CHECK(save_read(&b, &date, buf, n), "save reads back");
    CHECK(date == 12345, "date");
    int n2 = save_write(&b, 12345, buf2, sizeof buf2);
    CHECK(n2 == n && memcmp(buf, buf2, (size_t)n) == 0, "byte-for-byte round trip");
    buf[n / 2] ^= 0x40;
    CHECK(!save_read(&b, &date, buf, n), "a corrupted save is refused");
    CHECK(!save_read(&b, &date, buf, 10), "a truncated save is refused");
    /* loading restores the rings */
    buf[n / 2] ^= 0x40;
    save_read(music_stage(m), &date, buf, n);
    post(m, CMD_CLEAR, 0, 0, 0, 0); frame(m);
    post(m, CMD_STAGE_IN, 0, 0, 0, 0); frame(m);
    int used = 0; for (int i = 0; i < ORR_RINGS; i++) used += music_view(m)->ring[i].used;
    CHECK(used == 2, "load restores two rings (%d)", used);
    CHECK(music_view(m)->ring[1].has_sample, "the mic sample came back");
}

static void test_scenes(void)
{
    static piece_t p;
    for (int s = 0; s < ORR_SCENES; s++) {
        const scene_t *sc = &orr_scenes[s];
        scene_to_piece(sc, &p);
        for (int r = 0; r < sc->nrings; r++) {
            CHECK(p.ring[r].nframes > 0 && p.ring[r].nframes <= ORR_MAX_RING_FRAMES, "scene %d ring %d length", s, r);
            int loud = 0;
            for (int f = 0; f < p.ring[r].nframes; f++) loud += p.ring[r].f[f].energy > 20;
            CHECK(loud > 10, "scene %d ring %d sounds", s, r);
        }
        CHECK(sc->keys[sc->nkeys - 1].sec >= 360 && sc->keys[sc->nkeys - 1].sec <= 600, "scene %d arc 6-10 min", s);
    }
    /* APHELION, docked: it plays and ends in silence by itself */
    music_t *m = music_get();
    music_init(m, 31);
    post(m, CMD_SCENE, 7, 0, 0, 0);
    post(m, CMD_ALBUM, 1, 0, 0, 0);
    float loud = 0; int ended_at = -1;
    for (int f = 0; f < 30 * 60 * 16; f++) {
        post(m, CMD_INPUT, 0, 0, 0, 0); frame(m);
        if (f > 30 * 30 && f < 30 * 40) for (int i = 0; i < ORR_FRAME_SAMPLES; i++) loud += fabsf((float)L[i]);
        if (music_view(m)->ended) { ended_at = f / 30; break; }
    }
    CHECK(loud > 1e6f, "the scene is audible");
    CHECK(ended_at > 400, "APHELION ends in silence on its own (at %d s)", ended_at);
}

static void test_echo_answers(void)
{
    music_t *m = music_get();
    music_init(m, 41);
    post(m, CMD_GEN_ON, GEN_MOTE, 0, 0, 0); post(m, CMD_GEN_ON, GEN_CHIME, 0, 0, 0);
    post(m, CMD_GEN_DENS, GEN_ECHO, 10, 0, 0);
    int answers = 0;
    for (int trial = 0; trial < 6; trial++) {
        for (int i = 0; i < 45; i++) crank_frame(m, (i / 15) % 4, 14.0f);
        int got = 0;
        dsp_t *d = (dsp_t *)m;
        for (int f = 0; f < 30 * 8; f++) {
            crank_frame(m, 0, 0);
            for (int i = 0; i < ORR_VOICES; i++) if (d->v[i].type == VT_ECHO) got = 1;
        }
        answers += got;
    }
    CHECK(answers >= 3, "ECHO answers most phrases at full density (%d of 6)", answers);
}

/* the expansion: CHIME starts off, every generator speaks on its own, the
 * sound parameters stay in range, and version-1 saves still load */
static void test_expansion(void)
{
    music_t *m = music_get();
    music_init(m, 77);
    frame(m);
    CHECK(!music_view(m)->gen_on[GEN_CHIME], "CHIME is off at the start");
    CHECK(music_view(m)->gen_on[GEN_ROOT], "ROOT is on at the start");
    dsp_t *d = (dsp_t *)m;
    static const int types[ORR_GENS] = { VT_BELL, VT_PLUCK, VT_ACID, VT_ECHO, VT_FMBELL,
                                         VT_BASS, VT_PIZZ, VT_BUBBLE, VT_PAD };
    for (int g = 0; g < ORR_GENS; g++) {
        if (g == GEN_ECHO) continue;                    /* answers phrases: tested below */
        music_init(m, 300 + (uint32_t)g);
        for (int h = 0; h < ORR_GENS; h++) post(m, CMD_GEN_ON, h, h == g, 0, 0);
        post(m, CMD_GEN_DENS, g, 8, 0, 0);
        record_ring(m, 120, 0);
        int seen = 0;
        for (int f = 0; f < 30 * 30 && !seen; f++) {
            post(m, CMD_INPUT, 0, 0, 0, 0); frame(m);
            for (int i = 0; i < ORR_VOICES; i++) if ((g == GEN_SILT || d->v[i].type == types[g]) && d->v[i].gen_id == g) seen = 1;   /* SILT: any lily */
        }
        CHECK(seen, "%s plays on its own", gen_names[g]);
    }
    /* parameters: extremes never blow up the output */
    music_init(m, 78);
    for (int p = 0; p < NPARAM; p++) post(m, CMD_PARAM, p, 99, 0, 0);
    for (int g = 0; g < ORR_GENS; g++) { post(m, CMD_GEN_ON, g, 1, 0, 0); post(m, CMD_GEN_DENS, g, 10, 0, 0); }
    record_ring(m, 120, 1);
    int finite = 1;
    for (int f = 0; f < 30 * 20; f++) {
        crank_frame(m, f / 30 % 4, (f / 7) % 2 ? -20.0f : 20.0f);
        for (int i = 0; i < ORR_FRAME_SAMPLES; i++) if (L[i] == 32767 || L[i] == -32768) finite = 0;
    }
    CHECK(finite, "every parameter at maximum stays inside full scale");
    for (int p = 0; p < NPARAM; p++) {
        CHECK(param_default[p] <= param_max[p], "parameter %d default in range", p);
        post(m, CMD_PARAM, p, 0, 0, 0);
    }
    for (int f = 0; f < 30 * 5; f++) crank_frame(m, 0, 15.0f);
    CHECK(1, "every parameter at zero runs");
    /* a version-1 save (five generators) still loads, new generators off */
    static piece_t a, b;
    static uint8_t buf[SAVE_MAX_BYTES];
    memset(&a, 0, sizeof a);
    a.key = 4; a.scale = 1; a.bpm = 70;
    for (int g = 0; g < ORR_GENS; g++) { a.gen_on[g] = 1; a.gen_dens[g] = 6; }
    int n = save_write(&a, 1, buf, sizeof buf);
    /* rewrite as version 1: drop the generator count and the last four pairs */
    int gs = 10 + 4 + 4;                         /* header, date, key/scale/bpm/oct */
    memmove(buf + gs, buf + gs + 1, (size_t)(n - gs - 1)); n -= 1;
    memmove(buf + gs + 10, buf + gs + 18, (size_t)(n - gs - 18)); n -= 8;
    int pond = 2 + POND_W * POND_H + 3 + DR_COUNT * DR_STEPS;   /* and the pond (3) and drums (4) */
    memmove(buf + gs + 12, buf + gs + 12 + pond, (size_t)(n - gs - 12 - pond)); n -= pond;
    buf[4] = 1; buf[5] = 0;
    uint32_t plen = (uint32_t)(n - 10 - 4);
    buf[6] = (uint8_t)plen; buf[7] = (uint8_t)(plen >> 8); buf[8] = (uint8_t)(plen >> 16); buf[9] = (uint8_t)(plen >> 24);
    uint32_t sum = save_fnv(buf + 10, (int)plen);
    memcpy(buf + 10 + plen, &sum, 4);
    CHECK(save_read(&b, NULL, buf, n), "a version-1 save loads");
    CHECK(b.key == 4 && b.gen_on[GEN_CHIME] && b.gen_dens[GEN_MOTE] == 6, "version-1 fields");
    CHECK(!b.gen_on[GEN_ROOT] && !b.gen_on[GEN_SWELL], "version-1 pieces leave the new generators off");
    CHECK(memcmp(b.pond, pond_garden, sizeof b.pond) == 0, "older pieces get the first garden");
    /* the pond round-trips, and a lily placed by command plays */
    memcpy(a.pond, pond_garden, sizeof a.pond); a.pond[0][1] = LILY_BASS;
    n = save_write(&a, 1, buf, sizeof buf);
    CHECK(save_read(&b, NULL, buf, n) && b.pond[0][1] == LILY_BASS, "the pond saves and loads");
    music_init(m, 79);
    for (int h = 0; h < ORR_GENS; h++) post(m, CMD_GEN_ON, h, h == GEN_SILT, 0, 0);
    post(m, CMD_POND, STONE_A_C, STONE_R, LILY_BELL, 0);
    frame(m);
    CHECK(music_view(m)->pond[STONE_R][STONE_A_C] == 0, "no lily on a stone");
    int lit = 0;
    for (int f = 0; f < 30 * 10; f++) { frame(m); for (int y = 0; y < POND_H; y++) for (int x = 0; x < POND_W; x++) if (music_view(m)->pond_flash[y][x]) lit = 1; }
    CHECK(lit, "a ripple reaches a lily");
    /* SYNTH reaches a ring that is already playing */
    music_init(m, 80);
    record_ring(m, 120, 0);
    for (int f = 0; f < 30; f++) { post(m, CMD_INPUT, 0, 0, 0, 0); frame(m); }
    post(m, CMD_PARAM, P_FTYPE, 2, 0, 0); post(m, CMD_PARAM, P_WAVE, 0, 0, 0);
    int changed = 0, drones = 0;
    for (int f = 0; f < 60; f++) {
        post(m, CMD_INPUT, 0, 0, 0, 0); frame(m);
        for (int i = 0; i < ORR_VOICES; i++) if (d->v[i].type == VT_DRONE && !d->v[i].releasing) {
            drones++; if (d->v[i].ftype == 2 && d->v[i].mix == 0.0f) changed++;
        }
    }
    /* DRUMS: on, a pattern plays, and it saves */
    music_init(m, 81);
    post(m, CMD_DRUMS_ON, 1, 0, 0, 0);
    post(m, CMD_DRUM_PRESET, 3, 0, 0, 0);
    post(m, CMD_PARAM, P_DRUM_SWING, 10, 0, 0);
    int dpk = 0;
    for (int f = 0; f < 60; f++) { frame(m); for (int i = 0; i < ORR_FRAME_SAMPLES; i++) if (abs(L[i]) > dpk) dpk = abs(L[i]); }
    CHECK(dpk > 3000 && dpk < 32767, "DRUMS play, inside full scale (peak %d)", dpk);
    CHECK(music_view(m)->drums[DR_KICK][3] == 1, "a preset loads");
    memset(&a, 0, sizeof a); a.drums_on = 1; a.drums[DR_CLAP][5] = 2;
    n = save_write(&a, 1, buf, sizeof buf);
    CHECK(save_read(&b, NULL, buf, n) && b.drums_on && b.drums[DR_CLAP][5] == 2, "drums save and load");
    CHECK(drones > 0 && changed == drones, "SYNTH changes a sounding ring (%d of %d)", changed, drones);
}

static int scene_index(const char *name)
{
    for (int i = 0; i < ORR_SCENES; i++) if (!strcmp(orr_scenes[i].name, name)) return i;
    return 0;
}

/* review fixes, build 14 */
static void test_review_fixes(void)
{
    music_t *m = music_get();
    /* 1. a ring stays on the sixteenth clock, at any tempo: after 5.5 min its
     *    loop starts within a frame of a bar line */
    const char *names[] = { "SYZYGY", "REGOLITH", "TIDAL LOCK", "BINARY", "ACCRETION" };
    for (int k = 0; k < 5; k++) {
        music_init(m, 7);
        int sc = scene_index(names[k]);
        post(m, CMD_SCENE, sc, 0, 0, 0);
        int bpm = orr_scenes[sc].bpm, bars = orr_scenes[sc].ring[0].bars;
        int worst = 0;
        for (int f = 1; f < 330 * ORR_FPS; f++) {
            post(m, CMD_ALBUM, 1, 0, 0, 0); post(m, CMD_INPUT, 0, 0, 0, 0);
            frame(m);
            if (music_view(m)->ring[0].used && !music_view(m)->ring[0].fading && music_debug(m, 0, 0) == 0) {   /* a wrap: how far from the loop's true start? */
                double loop = (double)bars * 7200.0 / bpm, ph = fmod((double)f, loop);
                int off = (int)(ph < loop / 2 ? ph : loop - ph);
                if (f > ORR_FPS * 10 && off > worst) worst = off;
            }
        }
        CHECK(worst <= 2, "%s ring 0 drifts %d frames from the bar", names[k], worst);
    }
    /* 1b. the scene starts on the bar */
    music_init(m, 7); for (int i = 0; i < 37; i++) frame(m);
    post(m, CMD_SCENE, 2, 0, 0, 0); frame(m);
    CHECK(music_debug(m, 2, 0) <= 2, "scene starts on the bar (tick %d)", music_debug(m, 2, 0));
    /* 2. DRIFT evolves in REGOLITH, whenever it is loaded */
    for (int lead = 0; lead < 3; lead++) {
        music_init(m, 11 + (uint32_t)lead);
        for (int i = 0; i < lead * 23; i++) frame(m);
        post(m, CMD_SCENE, scene_index("REGOLITH"), 0, 0, 0);
        for (int f = 0; f < 300 * ORR_FPS; f++) { post(m, CMD_ALBUM, 1, 0, 0, 0); post(m, CMD_INPUT, 0, 0, 0, 0); frame(m); }
        CHECK(music_debug(m, 1, 0) >= 4, "DRIFT evolved %d times in 5 min", music_debug(m, 1, 0));
    }
    /* 3. TANK edits survive the scene's arc; START keeps them, a new scene clears them */
    music_init(m, 3);
    post(m, CMD_SCENE, scene_index("ACCRETION"), 0, 0, 0); frame(m);
    post(m, CMD_GEN_ON, GEN_RAIN, 1, 0, 0); post(m, CMD_GEN_DENS, GEN_MOTE, 10, 0, 0);
    for (int f = 0; f < 120 * ORR_FPS; f++) frame(m);
    CHECK(music_view(m)->gen_on[GEN_RAIN] && music_view(m)->gen_dens[GEN_MOTE] == 10, "TANK edits kept in a scene");
    post(m, CMD_TRANSPORT, 1, 0, 0, 0); for (int f = 0; f < 60; f++) frame(m);
    CHECK(music_view(m)->gen_on[GEN_RAIN], "START keeps TANK edits");
    post(m, CMD_SCENE, scene_index("ACCRETION"), 0, 0, 0); for (int f = 0; f < 60; f++) frame(m);
    CHECK(!music_view(m)->gen_on[GEN_RAIN], "loading a scene clears TANK edits");
    music_init(m, 3);
    post(m, CMD_SCENE, scene_index("SYZYGY"), 0, 0, 0); frame(m);
    post(m, CMD_DRUMS_ON, 1, 0, 0, 0);
    for (int f = 0; f < 20 * ORR_FPS; f++) frame(m);
    CHECK(music_view(m)->drums_on, "DRUMS on kept in SYZYGY before 1:00");
    /* 3b. STOP freezes the clock; START plays again */
    post(m, CMD_TRANSPORT, 0, 0, 0, 0); frame(m);
    int t0 = music_debug(m, 2, 0);
    for (int f = 0; f < 90; f++) frame(m);
    CHECK(music_debug(m, 2, 0) == t0 && music_view(m)->stopped, "STOP stops the clock");
    post(m, CMD_TRANSPORT, 1, 0, 0, 0); for (int f = 0; f < 30; f++) frame(m);
    CHECK(music_debug(m, 2, 0) > 0 && !music_view(m)->stopped, "START plays");
    /* 5. a new recording does not inherit the replaced ring's mic sample */
    music_init(m, 5);
    piece_t *p = music_stage(m);
    memset(p, 0, sizeof *p);
    p->key = 2; p->scale = 0; p->bpm = 72;
    for (int r = 0; r < 2; r++) {
        p->ring[r].used = 1; p->ring[r].bars = 1; p->ring[r].nframes = 100; p->ring[r].momentum = 0.5f;
        for (int i = 0; i < 100; i++) p->ring[r].f[i].energy = 200;
        p->ring[r].has_sample = 1;
    }
    post(m, CMD_STAGE_IN, 0, 0, 0, 0); frame(m);
    CHECK(music_debug(m, 3, 0) && music_debug(m, 3, 1), "loaded samples kept");
    record_ring(m, 130, 0);                         /* replaces one of the two */
    int nsamp = music_debug(m, 3, 0) + music_debug(m, 3, 1);
    CHECK(nsamp == 1, "a new recording has no old sample (%d rings with one)", nsamp);
}

int main(void)
{
    test_degree_grid();
    test_snap_step();
    test_live_voice();
    test_rock();
    test_record_snap();
    test_momentum();
    test_generators_in_key();
    test_save_roundtrip();
    test_expansion();
    test_scenes();
    test_echo_answers();
    test_review_fixes();
    printf("%d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
