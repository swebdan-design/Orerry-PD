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
/* Audio is rendered ahead into a FIFO, about 46 ms deep, topped up at the
 * start of every update frame; the callback only copies out of it.  An
 * occasional slow block (the device's caches, the OS) is then absorbed by
 * the buffer instead of reaching the speaker as a gap.  If the FIFO runs
 * low (the system menu stops the update loop) the callback renders the
 * shortfall itself, as before.  One core: the callback preempts the update
 * loop, so the engine never runs in both at once while `busy` is honoured.
 *
 * The meter: milliseconds spent rendering against the audio made, and the
 * number of gaps (callbacks the FIFO could not fill). */
#define FIFO_N   8192                    /* power of two                      */
#define FIFO_LEAD 2048                   /* samples kept ahead (46 ms)        */
static int16_t fifo_l[FIFO_N], fifo_r[FIFO_N];
static volatile uint32_t fifo_w, fifo_r_pos;
static volatile int fifo_busy;
static uint32_t ld_ms, ld_samples, ld_gaps;

static void fifo_fill(uint32_t lead)
{
    while (fifo_w - fifo_r_pos < lead) {
        uint32_t idx = fifo_w & (FIFO_N - 1);
        uint32_t n = 256;
        if (n > FIFO_N - idx) n = FIFO_N - idx;
        uint32_t t0 = pd->system->getCurrentTimeMilliseconds();
        music_render(music_get(), fifo_l + idx, fifo_r + idx, (int)n);
        ld_ms += pd->system->getCurrentTimeMilliseconds() - t0;
        ld_samples += n;
        fifo_w += n;
    }
    if (ld_samples >= 44100u * 2u) {
        ui_audio_load = (int)(ld_ms * 100u * 44100u / (ld_samples * 1000u));
        ui_audio_worst = (int)ld_gaps;
        ld_ms = ld_samples = 0;
    }
}

static int audio_cb(void *ctx, int16_t *left, int16_t *right, int len)
{
    (void)ctx;
    if (fifo_w - fifo_r_pos < (uint32_t)len && !fifo_busy) fifo_fill((uint32_t)len);
    uint32_t avail = fifo_w - fifo_r_pos;
    int n = (uint32_t)len < avail ? len : (int)avail;
    for (int i = 0; i < n; i++) {
        uint32_t idx = (fifo_r_pos + (uint32_t)i) & (FIFO_N - 1);
        left[i] = fifo_l[idx];
        if (right) right[i] = fifo_r[idx];
    }
    fifo_r_pos += (uint32_t)n;
    if (n < len) {                       /* a gap: should not happen */
        ld_gaps++;
        for (int i = n; i < len; i++) { left[i] = 0; if (right) right[i] = 0; }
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
/* before a file operation: fill the FIFO nearly full (about 180 ms), so the
 * write can hold up the CPU without the audio running dry */
static int audio_started;
static void fifo_brace(void)
{
#if TARGET_PLAYDATE
    if (!audio_started) return;              /* boot: settings are read before the engine is set up */
    fifo_busy = 1;
    fifo_fill(FIFO_N - 512);
    fifo_busy = 0;
#endif
}

static int p_write(const char *name, const void *buf, int len)
{
    char tmp[64];
    fifo_brace();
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
    fifo_brace();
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
#if TARGET_PLAYDATE
    /* the device: one core, so the engine runs here and the callback only
     * copies.  The Simulator calls back from its own audio thread, so there
     * the callback keeps rendering for itself. */
    fifo_busy = 1;
    fifo_fill(FIFO_LEAD);
    fifo_busy = 0;
#endif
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
    audio_started = 1;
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
    } else if (event == kEventLock || event == kEventTerminate) {
        /* the piece and settings are written on lock and exit only: writing
         * them when the system menu opens (kEventPause) held up the audio */
        ui_pause();
    }
    return 0;
}
