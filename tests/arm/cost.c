/*
 * ORRERY -- by Synth Centric
 * The audio engine under load, for tools/arm_cost.py: built with the
 * Playdate's device flags and run under qemu-arm.  argv: scenario seconds.
 *   idle   defaults, no rings (MOTE, ECHO, ROOT on)
 *   two    two rings spinning
 *   full   four rings, all nine generators at 10, the crank turning
 */
#include <stdlib.h>
#include <string.h>
#include "music.h"

static int16_t L[ORR_FRAME_SAMPLES], R[ORR_FRAME_SAMPLES];
static void post(music_t *m, int c, int a, int b, int cc, float f)
{
    cmd_t k = { (uint8_t)c, (int16_t)a, (int16_t)b, (int16_t)cc, f, 0 };
    music_post(m, &k);
}
static void fr(music_t *m) { music_render(m, L, R, ORR_FRAME_SAMPLES); }
static void ring(music_t *m, int layer)
{
    post(m, CMD_REC, 0, 0, 0, 0);
    for (int i = 0; i < 120; i++) { post(m, CMD_INPUT, (layer + i / 30) % 4, 0, 1, (i / 15) % 2 ? -14.0f : 14.0f); fr(m); }
    post(m, CMD_REC, 0, 0, 0, 0);
    for (int i = 0; i < 10; i++) { post(m, CMD_INPUT, 0, 0, 0, 0); fr(m); }
}
int main(int argc, char **argv)
{
    const char *sc = argc > 1 ? argv[1] : "full";
    float secs = argc > 2 ? (float)atof(argv[2]) : 1.0f;
    music_t *m = music_get();
    music_init(m, 1234);
    int nr = !strcmp(sc, "idle") ? 0 : !strcmp(sc, "two") ? 2 : 4;
    int full = !strcmp(sc, "full");
    if (full) for (int g = 0; g < ORR_GENS; g++) { post(m, CMD_GEN_ON, g, 1, 0, 0); post(m, CMD_GEN_DENS, g, 10, 0, 0); }
    for (int r = 0; r < nr; r++) ring(m, r);
    /* warm-up: three seconds so every generator is sounding */
    for (int i = 0; i < 90; i++) { post(m, CMD_INPUT, i / 20 % 4, 0, full, full ? ((i / 9) % 2 ? -16.0f : 16.0f) : 0); fr(m); }
    int n = (int)(secs * ORR_FPS);
    for (int i = 0; i < n; i++) { post(m, CMD_INPUT, i / 20 % 4, 0, full, full ? ((i / 9) % 2 ? -16.0f : 16.0f) : 0); fr(m); }
    return 0;
}
