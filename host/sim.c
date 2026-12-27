/*
 * ORRERY -- by Synth Centric
 * The host simulator: runs the real ui.c and music.c with scripted input,
 * exactly as platform/main.c does on the Playdate, and writes what it sees
 * and hears.  No Playdate SDK needed.
 *
 *   sim tour  OUTDIR     every screen as a .pbm (tools/pbm2png.py makes PNGs)
 *   sim audio OUTDIR S   a performance of S seconds as a WAV, plus checks
 *   sim soak  MINUTES    all generators, four rings pushed: dropouts, voices, NaN
 *   sim launcher OUTDIR  the launcher card, icon and launch image as .pbm
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "ui.h"
#include "gfx.h"
#include "music.h"

static uint8_t fb[GFX_ROW * GFX_H];
static char datadir[512] = "/tmp/orrery_data";

static int f_write(const char *name, const void *buf, int len)
{
    char p[700]; snprintf(p, sizeof p, "%s/%s", datadir, name);
    FILE *f = fopen(p, "wb"); if (!f) return 0;
    int ok = fwrite(buf, 1, (size_t)len, f) == (size_t)len;
    fclose(f); return ok;
}
static int f_read(const char *name, void *buf, int cap)
{
    char p[700]; snprintf(p, sizeof p, "%s/%s", datadir, name);
    FILE *f = fopen(p, "rb"); if (!f) return -1;
    int n = (int)fread(buf, 1, (size_t)cap, f);
    fclose(f); return n;
}
static uint32_t f_now(void) { return (uint32_t)(time(NULL) - 946684800); }
static void f_accel(int on) { (void)on; }
static int mic_left;
static void f_mic(int on)
{
    if (!on) return;
    /* the host has no microphone: a breathy test tone stands in */
    int16_t *b = music_mic_buf(music_get());
    for (int i = 0; i < ORR_SAMPLE_LEN; i++)
        b[i] = (int16_t)(sinf((float)i * 0.0373f) * 9000.0f + (float)((rand() % 2000) - 1000));
    mic_left = 8;
}
static int f_mic_done(void) { return mic_left > 0 && --mic_left == 0; }
static const ui_platform_t plat = { f_write, f_read, f_now, f_accel, f_mic, f_mic_done, NULL };

static int16_t aL[ORR_FRAME_SAMPLES], aR[ORR_FRAME_SAMPLES];
static FILE *wav; static long wav_n;
static double peak, sumsq; static long nsamp; static int bad;

static void wav_open(const char *path)
{
    wav = fopen(path, "wb"); wav_n = 0;
    static const uint8_t z[44] = { 0 };
    fwrite(z, 1, 44, wav);
}
static void w32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
static void w16(FILE *f, uint16_t v) { fwrite(&v, 2, 1, f); }
static void wav_close(void)
{
    if (!wav) return;
    uint32_t bytes = (uint32_t)wav_n * 4;
    fseek(wav, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, wav); w32(wav, 36 + bytes); fwrite("WAVEfmt ", 1, 8, wav);
    w32(wav, 16); w16(wav, 1); w16(wav, 2); w32(wav, ORR_OUT_SR); w32(wav, ORR_OUT_SR * 4);
    w16(wav, 4); w16(wav, 16); fwrite("data", 1, 4, wav); w32(wav, bytes);
    fclose(wav); wav = NULL;
}

/* video capture: every frame, the screen plus a caption strip of the input */
static FILE *vid;
static char caption[64];
static uint8_t capfb[GFX_ROW * GFX_H];
#define CAP_H 22
static int vid_raw;          /* trailer: the bare screen, no caption strip */
static long vframes;
static void vid_frame(void)
{
    static uint8_t gray[GFX_W * (GFX_H + CAP_H)];
    vframes++;
    if (vid_raw) {
        for (int y = 0; y < GFX_H; y++)
            for (int x = 0; x < GFX_W; x++)
                gray[y * GFX_W + x] = (fb[y * GFX_ROW + (x >> 3)] & (0x80 >> (x & 7))) ? 255 : 0;
        fwrite(gray, 1, GFX_W * GFX_H, vid);
        return;
    }
    for (int y = 0; y < GFX_H; y++)
        for (int x = 0; x < GFX_W; x++)
            gray[y * GFX_W + x] = (fb[y * GFX_ROW + (x >> 3)] & (0x80 >> (x & 7))) ? 255 : 0;
    gfx_target(capfb);
    gfx_clear(C_LIGHT);
    gfx_text_c(200, 8, F_MAIN, 1, C_DARK, caption);
    gfx_target(fb);
    for (int y = 0; y < CAP_H; y++)
        for (int x = 0; x < GFX_W; x++)
            gray[(GFX_H + y) * GFX_W + x] = (capfb[y * GFX_ROW + (x >> 3)] & (0x80 >> (x & 7))) ? 128 : 0;
    fwrite(gray, 1, sizeof gray, vid);
}

/* one frame: input to the UI, then a frame of audio, exactly the device's order */
static uint32_t held_prev;
static void step(uint32_t held, float crank, int docked)
{
    ui_input_t in;
    memset(&in, 0, sizeof in);
    in.held = held; in.pushed = held & ~held_prev; in.released = held_prev & ~held;
    in.crank = crank; in.docked = docked;
    held_prev = held;
    ui_frame(&in);
    music_render(music_get(), aL, aR, ORR_FRAME_SAMPLES);
    for (int i = 0; i < ORR_FRAME_SAMPLES; i++) {
        double a = fabs((double)aL[i]) / 32768.0;
        if (a > peak) peak = a;
        sumsq += a * a; nsamp++;
    }
    if (vid) vid_frame();
    if (wav) { for (int i = 0; i < ORR_FRAME_SAMPLES; i++) { w16(wav, (uint16_t)aL[i]); w16(wav, (uint16_t)aR[i]); } wav_n += ORR_FRAME_SAMPLES; }
}
static void idle(int frames, int docked) { for (int i = 0; i < frames; i++) step(0, 0, docked); }
static void tap(uint32_t b) { step(b, 0, 0); step(0, 0, 0); }
static void hold(uint32_t b, int frames) { for (int i = 0; i < frames; i++) step(b, 0, 0); step(0, 0, 0); }

/* crank a phrase: n frames turning, flipping direction every flip frames */
static void crank(uint32_t held, int frames, float speed, int flip)
{
    for (int i = 0; i < frames; i++) {
        float d = flip > 0 && (i / flip) % 2 ? -speed : speed;
        step(held, d, 0);
    }
}

static void snap(const char *dir, const char *name)
{
    char p[700]; snprintf(p, sizeof p, "%s/%s.pbm", dir, name);
    FILE *f = fopen(p, "wb");
    fprintf(f, "P4\n%d %d\n", GFX_W, GFX_H);
    /* PBM: 1 = black; the Playdate's 1 = light, so invert */
    for (int i = 0; i < GFX_ROW * GFX_H; i++) {
        int x = (i % GFX_ROW) * 8;
        if (x >= GFX_W) continue;
        fputc((uint8_t)~fb[i], f);
    }
    fclose(f);
}

static void boot(uint32_t seed)
{
    char cmd[600]; snprintf(cmd, sizeof cmd, "mkdir -p %s", datadir);
    if (system(cmd)) {}
    ui_init(&plat, fb, seed);
    held_prev = 0;
}

static void perform(void)
{
    /* through the title and first-run cards */
    idle(50, 0); tap(BTN_A); for (int k = 0; k < 3; k++) tap(BTN_A);
    /* ring 1: record a phrase */
    hold(BTN_DOWN, 16);
    crank(0, 70, 14.0f, 0); crank(BTN_A, 60, 10.0f, 0); crank(0, 40, 18.0f, 8);
    idle(20, 0);
    hold(BTN_DOWN, 16);
    /* ring 2: B layer, rocking */
    hold(BTN_DOWN, 16);
    crank(BTN_B, 90, 12.0f, 3); crank(BTN_A | BTN_B, 60, 9.0f, 0);
    idle(10, 0);
    hold(BTN_DOWN, 16);
    idle(60, 0);
}

static int tour(const char *dir)
{
    boot(1234);
    step(0, 0, 0); snap(dir, "01_boot");
    idle(48, 0); idle(40, 0); snap(dir, "02_title");
    tap(BTN_A); snap(dir, "03_intro");
    for (int k = 0; k < 3; k++) tap(BTN_A);
    hold(BTN_DOWN, 16);
    crank(0, 70, 14.0f, 0); crank(BTN_A, 60, 10.0f, 0); crank(0, 40, 18.0f, 8);
    hold(BTN_DOWN, 16);
    hold(BTN_DOWN, 16);
    crank(BTN_B, 90, 12.0f, 3); crank(BTN_A | BTN_B, 40, 9.0f, 0);
    hold(BTN_DOWN, 16);
    hold(BTN_DOWN, 16);
    crank(BTN_A, 60, 20.0f, 0);
    hold(BTN_DOWN, 16);
    idle(30, 0);
    tap(BTN_RIGHT); tap(BTN_RIGHT);
    crank(0, 10, 24.0f, 0);
    idle(2, 0);
    for (int i = 0; i < 6; i++) { tap(BTN_LEFT); }
    tap(BTN_LEFT); tap(BTN_LEFT); tap(BTN_LEFT); tap(BTN_LEFT); tap(BTN_RIGHT); tap(BTN_RIGHT);
    crank(BTN_A, 20, 16.0f, 0);
    snap(dir, "04_play");
    /* TANK */
    ui_menu(2, VIEW_TANK); step(0, 0, 0); tap(BTN_DOWN); tap(BTN_RIGHT); crank(0, 4, 40.0f, 0);
    snap(dir, "05_tank");
    /* generator pages: RAIN, then SILT */
    for (int i = 0; i < 5; i++) tap(BTN_DOWN);
    tap(BTN_A); tap(BTN_RIGHT); tap(BTN_DOWN); crank(0, 6, 40.0f, 0); idle(150, 0);
    snap(dir, "13_gen_rain");
    tap(BTN_B); tap(BTN_DOWN); tap(BTN_A); tap(BTN_RIGHT);
    for (int i = 0; i < 5; i++) tap(BTN_UP);
    crank(0, 3, 30.0f, 0); idle(240, 0);
    snap(dir, "14_gen_silt");
    tap(BTN_B); tap(BTN_A); tap(BTN_UP); tap(BTN_A);      /* POND: place a lily */
    tap(BTN_RIGHT); tap(BTN_DOWN); tap(BTN_A); tap(BTN_A); idle(20, 0);
    snap(dir, "15_gen_silt_pond");
    tap(BTN_B); tap(BTN_B); tap(BTN_B);
    /* every generator's page, each switched on at density 8 */
    {
        static const char *const nm[ORR_GENS] = { "mote", "orbit", "drift", "echo", "chime", "root", "rain", "silt", "swell" };
        ui_menu(2, VIEW_TANK); step(0, 0, 0);
        for (int i = 0; i < ORR_GENS + 1; i++) tap(BTN_UP);        /* round the ten rows, back where it was */
        for (int g = 0; g < ORR_GENS; g++) {
            tap(BTN_A); tap(BTN_RIGHT); tap(BTN_DOWN);
            for (int k = 0; k < 10; k++) tap(BTN_LEFT);
            for (int k = 0; k < 8; k++) tap(BTN_RIGHT);
            if (g == GEN_ECHO) { tap(BTN_B); tap(BTN_B); crank(0, 60, 14.0f, 0); idle(60, 0); ui_menu(2, VIEW_TANK); step(0, 0, 0); tap(BTN_A); }
            idle(200, 0);
            char n[32]; snprintf(n, sizeof n, "20_gen_%d_%s", g + 1, nm[g]);
            snap(dir, n);
            tap(BTN_B); tap(BTN_DOWN);
        }
        snap(dir, "19_tank_all_on");
        /* DRUMS: on, BROKEN, an edit */
        ui_tour_tank(ORR_GENS); step(0, 0, 0);
        tap(BTN_A); tap(BTN_RIGHT);
        for (int k = 0; k < 4; k++) tap(BTN_DOWN);
        for (int k = 0; k < 3; k++) tap(BTN_RIGHT);
        tap(BTN_A); tap(BTN_DOWN); tap(BTN_A); tap(BTN_RIGHT); tap(BTN_DOWN); tap(BTN_A);
        idle(70, 0);
        snap(dir, "21_drums");
    }
    /* SYNTH and MIXER */
    ui_menu(2, VIEW_SYNTH); step(0, 0, 0); tap(BTN_DOWN); tap(BTN_DOWN); tap(BTN_RIGHT);
    snap(dir, "11_synth");
    ui_menu(2, VIEW_MIXER); step(0, 0, 0);
    for (int i = 0; i < 11; i++) tap(BTN_DOWN);
    snap(dir, "12_mixer");
    tap(BTN_LEFT);
    /* ALBUM */
    ui_menu(2, VIEW_ALBUM); step(0, 0, 0); tap(BTN_DOWN); idle(10, 0);
    snap(dir, "06_album");
    /* SLOTS: save into slot 1 */
    ui_menu(2, VIEW_SLOTS); step(0, 0, 0); tap(BTN_A); idle(4, 0); tap(BTN_DOWN);
    snap(dir, "07_slots");
    ui_menu(2, VIEW_SETTINGS); step(0, 0, 0); tap(BTN_DOWN); tap(BTN_DOWN);
    snap(dir, "08_settings");
    for (int i = 0; i < 3; i++) tap(BTN_DOWN);
    tap(BTN_A); snap(dir, "09_about");
    /* a scene from the album, played docked */
    ui_menu(2, VIEW_ALBUM); step(0, 0, 0); tap(BTN_DOWN); tap(BTN_DOWN); tap(BTN_DOWN); tap(BTN_DOWN);
    tap(BTN_A); idle(300, 1);
    snap(dir, "10_scene_binary");
    printf("tour: 15 screens in %s\n", dir);
    return 0;
}

static int audio(const char *dir, int secs)
{
    char p[700]; snprintf(p, sizeof p, "%s/orrery_performance.wav", dir);
    boot(4242);
    wav_open(p);
    perform();
    int frames = secs * ORR_FPS;
    int done = (int)(nsamp / ORR_FRAME_SAMPLES);
    /* push ring 1 now and then, the way a player would */
    for (int f = done; f < frames; f++) {
        if (f % 900 == 0) { tap(BTN_RIGHT); crank(0, 20, 20.0f, 0); tap(BTN_LEFT); f += 22; }
        else step(0, 0, 0);
    }
    wav_close();
    double rms = sqrt(sumsq / (double)nsamp);
    printf("audio: %d s  peak %.1f dBFS  rms %.1f dBFS -> %s\n", secs, 20 * log10(peak + 1e-9), 20 * log10(rms + 1e-9), p);
    return 0;
}

/* the album: each scene played docked, as album mode does, until it ends
 * (its rings run down, then the 15 s fade), one WAV per scene and one of all */
static int album(const char *dir)
{
    static int16_t aL[ORR_FRAME_SAMPLES], aR[ORR_FRAME_SAMPLES];
    char all[700]; snprintf(all, sizeof all, "%s/ORRERY_album.raw", dir);
    FILE *fa = fopen(all, "wb");
    for (int sc = 0; sc < ORR_SCENES; sc++) {
        music_t *m = music_get();
        music_init(m, 1000 + (uint32_t)sc);
        cmd_t k = { CMD_SCENE, (int16_t)sc, 1, 0, 0, 0 }; music_post(m, &k);
        char p[700]; snprintf(p, sizeof p, "%s/%02d_%s.raw", dir, sc + 1, orr_scenes[sc].name);
        for (char *q = p + strlen(dir) + 1; *q; q++) if (*q == ' ') *q = '_';
        FILE *f = fopen(p, "wb");
        int frames = 0;
        for (; frames < 15 * 60 * ORR_FPS; frames++) {
            cmd_t a = { CMD_ALBUM, 1, 0, 0, 0, 0 }; music_post(m, &a);
            cmd_t in = { CMD_INPUT, 0, 0, 0, 0, 0 }; music_post(m, &in);
            music_render(m, aL, aR, ORR_FRAME_SAMPLES);
            for (int i = 0; i < ORR_FRAME_SAMPLES; i++) { fwrite(&aL[i], 2, 1, f); fwrite(&aR[i], 2, 1, f); fwrite(&aL[i], 2, 1, fa); fwrite(&aR[i], 2, 1, fa); }
            if (music_view(m)->ended) break;
        }
        static const int16_t z[2] = { 0, 0 };
        for (int i = 0; i < ORR_OUT_SR * 2; i++) fwrite(z, 2, 2, fa);    /* two seconds between tracks */
        fclose(f);
        printf("%d %s: %d:%02d\n", sc + 1, orr_scenes[sc].name, frames / ORR_FPS / 60, frames / ORR_FPS % 60);
    }
    fclose(fa);
    return 0;
}

/* footage for the trailer: the bare screen, with shot markers on stdout */
#define SHOT(s) printf("SHOT %s %ld\n", s, vframes)
static int trailer(const char *dir)
{
    char p[700];
    snprintf(p, sizeof p, "%s/trailer.gray", dir); vid = fopen(p, "wb");
    snprintf(p, sizeof p, "%s/trailer.wav", dir); wav_open(p);   /* the sound of every frame, in step */
    vid_raw = 1;
    boot(2026);
    idle(46, 0); SHOT("title"); idle(160, 0);
    tap(BTN_A); idle(20, 0); tap(BTN_A); idle(20, 0); tap(BTN_A); idle(20, 0); tap(BTN_A);
    SHOT("live"); crank(0, 70, 9.0f, 0); crank(BTN_A, 60, 12.0f, 0); crank(BTN_B, 60, 11.0f, 3); idle(40, 0);
    hold(BTN_DOWN, 16);
    SHOT("record"); crank(0, 70, 14.0f, 0); crank(BTN_A, 60, 10.0f, 0); crank(0, 40, 18.0f, 8);
    hold(BTN_DOWN, 16);
    SHOT("ring1"); idle(120, 0);
    hold(BTN_DOWN, 16); crank(BTN_B, 90, 12.0f, 3); crank(BTN_A | BTN_B, 60, 9.0f, 0); hold(BTN_DOWN, 16);
    SHOT("tworings"); idle(160, 0);
    tap(BTN_RIGHT); idle(10, 0);
    SHOT("push"); crank(0, 50, 22.0f, 0); idle(60, 0); tap(BTN_LEFT);
    ui_menu(2, VIEW_TANK); step(0, 0, 0);
    for (int g = 0; g < 5; g++) { tap(BTN_RIGHT); idle(4, 0); tap(BTN_DOWN); }
    for (int g = 0; g < 5; g++) tap(BTN_UP);
    SHOT("tank"); idle(130, 0);
    ui_tour_tank(GEN_RAIN); step(0, 0, 0); tap(BTN_A); tap(BTN_RIGHT); tap(BTN_DOWN); for (int k = 0; k < 8; k++) tap(BTN_RIGHT);
    SHOT("rain"); idle(160, 0); tap(BTN_B);
    ui_tour_tank(GEN_SILT); step(0, 0, 0); tap(BTN_A); tap(BTN_RIGHT); tap(BTN_DOWN); for (int k = 0; k < 8; k++) tap(BTN_RIGHT);
    SHOT("silt"); idle(200, 0); tap(BTN_B);
    ui_tour_tank(ORR_GENS); step(0, 0, 0); tap(BTN_A); tap(BTN_RIGHT);
    for (int k = 0; k < 4; k++) tap(BTN_DOWN);
    for (int k = 0; k < 2; k++) tap(BTN_RIGHT);
    tap(BTN_A);
    SHOT("drums"); idle(160, 0); tap(BTN_B); tap(BTN_B);
    ui_menu(2, VIEW_SYNTH); step(0, 0, 0);
    SHOT("synth"); for (int k = 0; k < 6; k++) { tap(BTN_DOWN); crank(0, 6, 20.0f, 0); idle(8, 0); }
    ui_menu(2, VIEW_MIXER); step(0, 0, 0);
    SHOT("mixer"); crank(0, 30, 10.0f, 0); tap(BTN_DOWN); crank(0, 30, -10.0f, 0); idle(40, 0);
    ui_menu(2, VIEW_ALBUM); step(0, 0, 0);
    SHOT("album"); for (int i = 0; i < 7; i++) { tap(BTN_DOWN); idle(14, 0); }
    tap(BTN_A);
    SHOT("albumplay"); idle(600, 1);
    SHOT("end");
    fclose(vid); vid = NULL;
    wav_close();
    return 0;
}

static int soak(int minutes)
{
    boot(99);
    perform();
    hold(BTN_DOWN, 16); crank(BTN_A, 80, 15.0f, 0); hold(BTN_DOWN, 16);
    hold(BTN_DOWN, 16); crank(0, 80, 11.0f, 4); hold(BTN_DOWN, 16);
    for (int g = 0; g < ORR_GENS; g++) { cmd_t c = { CMD_GEN_ON, (int16_t)g, 1, 0, 0, 0 }; music_post(music_get(), &c);
                                         cmd_t d = { CMD_GEN_DENS, (int16_t)g, 10, 0, 0, 0 }; music_post(music_get(), &d); }
    int maxv = 0, maxg = 0;
    clock_t t0 = clock();
    long frames = (long)minutes * 60 * ORR_FPS;
    for (long f = 0; f < frames; f++) {
        int r = (int)((f / 600) % 4);
        if (f % 600 < 30) {                     /* push a ring for a second every 20 s */
            if (f % 600 == 0) { for (int k = 0; k < 6; k++) tap(BTN_LEFT); for (int k = 0; k <= r; k++) tap(BTN_RIGHT); }
            step(0, 18.0f, 0);
        } else if (f % 1800 == 900) {
            for (int k = 0; k < 6; k++) tap(BTN_LEFT);
            crank(BTN_B, 60, 13.0f, 3);           /* play a phrase for ECHO */
        } else step(0, 0, 0);
        const view_t *v = music_view(music_get());
        if (v->active_voices > maxv) maxv = v->active_voices;
        int g = 0;
        (void)g;
        if (v->active_voices > ORR_VOICES) bad = 1;
        if (v->live_level != v->live_level || v->avg_mom != v->avg_mom) bad = 1;   /* NaN */
        if (f % (60 * ORR_FPS * 10) == 0)
            printf("  %3ld min  voices %d  avg momentum %.2f\n", f / (60 * ORR_FPS), v->active_voices, v->avg_mom);
    }
    double secs = (double)(clock() - t0) / CLOCKS_PER_SEC;
    double rms = sqrt(sumsq / (double)nsamp);
    printf("soak: %d min of music in %.1f s on this host (%.0fx realtime), max voices %d (limit %d), peak %.1f dBFS, rms %.1f dBFS, %s\n",
           minutes, secs, minutes * 60.0 / secs, maxv, ORR_VOICES, 20 * log10(peak + 1e-9), 20 * log10(rms + 1e-9),
           bad ? "PROBLEMS" : "clean");
    (void)maxg;
    return bad;
}

#define CAP(s) snprintf(caption, sizeof caption, "%s", s)
static int video(const char *dir)
{
    char p[700];
    snprintf(p, sizeof p, "%s/video.wav", dir); wav_open(p);
    snprintf(p, sizeof p, "%s/video.gray", dir); vid = fopen(p, "wb");
    boot(2026);
    CAP("BOOT"); idle(46, 0);
    CAP("TITLE"); idle(70, 0);
    CAP("A"); tap(BTN_A);
    CAP("FIRST-RUN CARDS  A"); idle(30, 0); tap(BTN_A); idle(30, 0); tap(BTN_A); idle(30, 0); tap(BTN_A);
    CAP("PLAY: CRANK CLOCKWISE"); crank(0, 60, 9.0f, 0);
    CAP("CRANK ANTICLOCKWISE"); crank(0, 45, -12.0f, 0);
    CAP("STOP: THE NOTE SPINS DOWN"); idle(60, 0);
    CAP("HOLD A + CRANK"); crank(BTN_A, 50, 14.0f, 0);
    CAP("ROCK THE CRANK: TRILL"); crank(BTN_B, 60, 12.0f, 3);
    idle(30, 0);
    CAP("HOLD DOWN: ARM RECORDING"); hold(BTN_DOWN, 16);
    CAP("RECORDING A PHRASE"); crank(0, 70, 14.0f, 0); crank(BTN_A, 60, 10.0f, 0); crank(0, 40, 18.0f, 8);
    CAP("HOLD DOWN: CLOSE THE LOOP"); hold(BTN_DOWN, 16);
    CAP("RING 1 SPINS ON ITS OWN"); idle(90, 0);
    CAP("RECORD RING 2"); hold(BTN_DOWN, 16);
    crank(BTN_B, 90, 12.0f, 3); crank(BTN_A | BTN_B, 60, 9.0f, 0);
    hold(BTN_DOWN, 16);
    CAP("TWO RINGS + GENERATORS"); idle(150, 0);
    CAP("RIGHT: FOCUS RING 1"); tap(BTN_RIGHT); idle(20, 0);
    CAP("CRANK: PUSH THE RING"); crank(0, 45, 20.0f, 0);
    CAP("CRANK BACK: BRAKE IT FLAT"); crank(0, 8, -12.0f, 0);
    idle(60, 0);
    CAP("LEFT: BACK TO LIVE"); tap(BTN_LEFT); idle(20, 0);
    CAP("B + HOLD DOWN: TANK"); for (int i = 0; i < 16; i++) step(BTN_B | BTN_DOWN, 0, 0); step(0, 0, 0);
    idle(30, 0);
    CAP("DOWN, A: ORBIT ON"); tap(BTN_DOWN); idle(10, 0); tap(BTN_A); idle(20, 0);
    CAP("CRANK: DENSITY"); crank(0, 30, 8.0f, 0); idle(30, 0);
    CAP("B: BACK TO PLAY"); tap(BTN_B); idle(150, 0);
    CAP("MENU > VIEW > ALBUM"); ui_menu(2, VIEW_ALBUM); idle(40, 0);
    CAP("DOWN"); for (int i = 0; i < 5; i++) { tap(BTN_DOWN); idle(12, 0); }
    CAP("A: LOAD BINARY"); tap(BTN_A);
    CAP("CRANK DOCKED: ALBUM MODE"); idle(420, 1);
    CAP("MENU > VIEW > SLOTS: A SAVES"); ui_menu(2, VIEW_SLOTS); idle(30, 1); step(BTN_A, 0, 1); idle(60, 1);
    CAP("ORRERY - BY SYNTH CENTRIC"); ui_menu(2, VIEW_PLAY); idle(120, 1);
    fclose(vid); vid = NULL;
    wav_close();
    printf("video: %ld frames\n", wav_n / ORR_FRAME_SAMPLES);
    return 0;
}

/* launcher art: drawn with the game's own renderer */
static void launcher(const char *dir)
{
    uint8_t big[GFX_ROW * GFX_H];
    gfx_target(big);
    /* card 350x155: drawn into the top-left of a frame, cropped by pbm2png */
    gfx_clear(C_DARK);
    gfx_halo(90, 77, 41, 14, 0.85f);
    gfx_disc(90, 77, 40, C_DARK);
    gfx_circle(90, 77, 38, 3, 0, 0, C_LIGHT);
    gfx_arc(90, 77, 38, 6, 0.3f, 1.4f, C_LIGHT);
    gfx_thick_line(90 + 26, 77 - 37, 90 + 31, 77 - 44, 3, C_LIGHT);
    gfx_text(158, 58, F_MAIN, 3, C_LIGHT, "ORRERY");
    gfx_text(160, 92, F_SMALL, 1, C_LIGHT, "MUSIC YOU KEEP ALIVE");
    gfx_text(160, 100, F_SMALL, 1, C_LIGHT, "BY TURNING IT");
    gfx_text(160, 128, F_SMALL, 1, C_LIGHT, "SYNTH CENTRIC");
    char p[700];
    memcpy(fb, big, sizeof fb);
    snap(dir, "card_full");
    /* icon 32x32 */
    gfx_clear(C_DARK);
    gfx_circle(16, 16, 11, 2, 0, 0, C_LIGHT);
    gfx_arc(16, 16, 11, 4, 0.2f, 1.3f, C_LIGHT);
    gfx_halo(16, 16, 13, 3, 0.9f);
    memcpy(fb, big, sizeof fb);
    snap(dir, "icon_full");
    /* launch image 400x240 */
    gfx_clear(C_DARK);
    gfx_text_c(200, 112, F_MAIN, 3, C_LIGHT, "SYNTH CENTRIC");
    memcpy(fb, big, sizeof fb);
    snap(dir, "launch_full");
    (void)p;
    gfx_target(fb);
    printf("launcher art in %s\n", dir);
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "sim tour|audio|soak|launcher ...\n"); return 2; }
    const char *e = getenv("ORRERY_DATA");
    if (e) snprintf(datadir, sizeof datadir, "%s", e);
    if (!strcmp(argv[1], "tour") && argc > 2) return tour(argv[2]);
    if (!strcmp(argv[1], "audio") && argc > 3) return audio(argv[2], atoi(argv[3]));
    if (!strcmp(argv[1], "album") && argc > 2) return album(argv[2]);
    if (!strcmp(argv[1], "soak") && argc > 2) return soak(atoi(argv[2]));
    if (!strcmp(argv[1], "video") && argc > 2) return video(argv[2]);
    if (!strcmp(argv[1], "trailer") && argc > 2) return trailer(argv[2]);
    if (!strcmp(argv[1], "launcher") && argc > 2) { launcher(argv[2]); return 0; }
    fprintf(stderr, "bad arguments\n");
    return 2;
}
