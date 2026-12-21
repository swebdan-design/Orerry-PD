/*
 * ORRERY -- by Synth Centric -- for Playdate
 * The only file that touches the Playdate SDK.
 *
 * Two contexts on the one core:
 *   audio callback  music_render: commands, the control frame, the generators,
 *                   voices and the space.  Never allocates, draws or touches
 *                   the filesystem.
 *   update loop     30 frames a second: buttons, crank and accelerometer into
 *                   ui_frame, which posts commands and draws straight into the
 *                   display frame; files and the system menu.
 *
 * Every SDK call here is one ETCH CRANK already makes on the device.
 */
#include <stdint.h>
#include <string.h>
#include "pd_api.h"
#include "ui.h"
#include "music.h"
#include "harmony.h"
#include "gfx.h"

static PlaydateAPI *pd;

/* ---- audio ------------------------------------------------------------------- */
/* the load meter: milliseconds spent in the callback against the audio it
 * made.  The clock ticks in whole milliseconds, so over a second of
 * callbacks the sum is a fair estimate; the worst block is coarse. */
static uint32_t ld_ms, ld_samples, ld_worst;
static int audio_cb(void *ctx, int16_t *left, int16_t *right, int len)
{
    (void)ctx;
    uint32_t t0 = pd->system->getCurrentTimeMilliseconds();
    music_render(music_get(), left, right, len);
    uint32_t dt = pd->system->getCurrentTimeMilliseconds() - t0;
    ld_ms += dt;
    ld_samples += (uint32_t)len;
    if (len > 0) { uint32_t w = dt * 4410000u / ((uint32_t)len * 1000u); if (w > ld_worst) ld_worst = w; }
    if (ld_samples >= 44100u * 2u) {
        ui_audio_load = (int)(ld_ms * 100u * 44100u / (ld_samples * 1000u));
        ui_audio_worst = (int)ld_worst;
        ld_ms = ld_samples = ld_worst = 0;
    }
    return 1;
}

/* ---- microphone: 0.25 s into the engine's sample buffer -------------------- */
static volatile int mic_pos = -1;
static int mic_cb(void *ctx, int16_t *buf, int len)
{
    (void)ctx;
    int16_t *dst = music_mic_buf(music_get());
    if (mic_pos < 0 || mic_pos >= ORR_SAMPLE_LEN) return 1;
    for (int i = 0; i < len && mic_pos < ORR_SAMPLE_LEN; i++) dst[mic_pos++] = buf[i];
    return 1;
}
static void p_mic(int on)
{
    if (on) { mic_pos = 0; pd->sound->setMicCallback(mic_cb, NULL, kMicInputAutodetect); }
    else { pd->sound->setMicCallback(NULL, NULL, kMicInputAutodetect); mic_pos = -1; }
}
static int p_mic_done(void) { return mic_pos >= ORR_SAMPLE_LEN; }

/* ---- files: written to a .tmp and renamed, as ETCH CRANK does ------------------ */
static int p_write(const char *name, const void *buf, int len)
{
    char tmp[64];
    int ok;
    SDFile *f;
    if (strlen(name) > 50) return 0;
    strcpy(tmp, name); strcat(tmp, ".tmp");
    f = pd->file->open(tmp, kFileWrite);
    if (!f) return 0;
    ok = pd->file->write(f, buf, (unsigned)len) == len;
    ok = (pd->file->close(f) == 0) && ok;
    if (ok) {
        pd->file->unlink(name, 0);
        ok = pd->file->rename(tmp, name) == 0;
    }
    return ok;
}

static int p_read(const char *name, void *buf, int cap)
{
    SDFile *f = pd->file->open(name, kFileReadData);
    int n = 0, r;
    if (!f) return -1;
    while (n < cap && (r = pd->file->read(f, (uint8_t *)buf + n, (unsigned)(cap - n))) > 0) n += r;
    pd->file->close(f);
    return n;
}

static uint32_t p_now(void) { return pd->system->getSecondsSinceEpoch(NULL); }

static int accel_on;
static void p_accel(int on)
{
    accel_on = on;
    pd->system->setPeripheralsEnabled(on ? kAccelerometer : kNone);
}

static int headphones;
static void hp_changed(int hp, int mic) { (void)mic; headphones = hp; }
static int p_headphones(void) { return headphones; }

static const ui_platform_t plat = { p_write, p_read, p_now, p_accel, p_mic, p_mic_done, p_headphones };

/* ---- the system menu: key, scale, view -------------------------------------------- */
static PDMenuItem *mi_key, *mi_scale, *mi_view;
static const char *key_titles[12];
static const char *scale_titles[SC_COUNT];
static const char *view_titles[VIEW_COUNT];

static void menu_cb(void *ud)
{
    int which = (int)(intptr_t)ud;
    PDMenuItem *it = which == 0 ? mi_key : which == 1 ? mi_scale : mi_view;
    ui_menu(which, pd->system->getMenuItemValue(it));
}

/* ---- the update loop ------------------------------------------------------------------- */
static int update(void *ud)
{
    PDButtons cur, pushed, released;
    ui_input_t in;
    int k, s, v;
    (void)ud;
    pd->system->getButtonState(&cur, &pushed, &released);
    memset(&in, 0, sizeof in);
    in.held = (uint32_t)cur; in.pushed = (uint32_t)pushed; in.released = (uint32_t)released;
    in.crank = pd->system->getCrankChange();
    in.docked = pd->system->isCrankDocked();
    if (accel_on) {
        float z;
        pd->system->getAccelerometer(&in.ax, &in.ay, &z);
    }
    uint8_t *fb = pd->graphics->getFrame();
    gfx_target(fb);
    ui_frame(&in);
    if (ui_menu_sync(&k, &s, &v)) {
        pd->system->setMenuItemValue(mi_key, k);
        pd->system->setMenuItemValue(mi_scale, s);
        pd->system->setMenuItemValue(mi_view, v);
    }
    /* only rows that changed go to the display, as on ETCH CRANK */
    {
        static uint8_t prev[LCD_ROWS * LCD_ROWSIZE];
        static int full;
        int r0 = -1;
        if (++full >= ORR_FPS) { full = 0; memset(prev, 0x5A, sizeof prev); }   /* everything once a second */
        for (int r = 0; r <= LCD_ROWS; r++) {
            int ch = r < LCD_ROWS && memcmp(prev + r * LCD_ROWSIZE, fb + r * LCD_ROWSIZE, LCD_ROWSIZE) != 0;
            if (ch) { memcpy(prev + r * LCD_ROWSIZE, fb + r * LCD_ROWSIZE, LCD_ROWSIZE); if (r0 < 0) r0 = r; }
            else if (r0 >= 0) { pd->graphics->markUpdatedRows(r0, r - 1); r0 = -1; }
        }
    }
    return 1;
}

static void boot(void)
{
    unsigned int ms = 0;
    uint32_t secs = pd->system->getSecondsSinceEpoch(&ms);
    uint32_t seed = secs * 2654435761u ^ (uint32_t)ms * 40503u ^
                    (uint32_t)(pd->system->getCrankAngle() * 1000.0f);
    int hp = 0, mic = 0;

    pd->display->setRefreshRate(ORR_FPS);
    pd->sound->getHeadphoneState(&hp, &mic, hp_changed);
    headphones = hp;
    ui_init(&plat, pd->graphics->getFrame(), seed);

    for (int i = 0; i < 12; i++) key_titles[i] = harm_key_names[i];
    for (int i = 0; i < SC_COUNT; i++) scale_titles[i] = harm_scale_names[i];
    for (int i = 0; i < VIEW_COUNT; i++) view_titles[i] = ui_view_names[i];
    mi_key = pd->system->addOptionsMenuItem("key", key_titles, 12, menu_cb, (void *)(intptr_t)0);
    mi_scale = pd->system->addOptionsMenuItem("scale", scale_titles, SC_COUNT, menu_cb, (void *)(intptr_t)1);
    mi_view = pd->system->addOptionsMenuItem("view", view_titles, VIEW_COUNT, menu_cb, (void *)(intptr_t)2);
    {
        int k, s, v;
        ui_menu_sync(&k, &s, &v);
        pd->system->setMenuItemValue(mi_key, k);
        pd->system->setMenuItemValue(mi_scale, s);
        pd->system->setMenuItemValue(mi_view, v);
    }

    pd->sound->addSource(audio_cb, NULL, 1);
    pd->system->setUpdateCallback(update, NULL);
}

#ifdef _WINDLL
__declspec(dllexport)
#endif
int eventHandler(PlaydateAPI *playdate, PDSystemEvent event, uint32_t arg)
{
    (void)arg;
    if (event == kEventInit) {
        pd = playdate;
        boot();
    } else if (event == kEventPause || event == kEventLock || event == kEventTerminate) {
        ui_pause();
    }
    return 0;
}
