/*
 * ORRERY -- by Synth Centric
 * Screens and input.  Runs in the update loop at 30 frames a second, talks to
 * the engine only through music_post / music_view / music_event, and reaches
 * the machine only through the hooks in ui_platform_t, so the host tools can
 * drive it exactly as the Playdate does.
 */
#ifndef ORR_UI_H
#define ORR_UI_H

#include <stdint.h>

/* the Playdate's button bits */
#define BTN_LEFT  1
#define BTN_RIGHT 2
#define BTN_UP    4
#define BTN_DOWN  8
#define BTN_B     16
#define BTN_A     32

typedef struct {
    int      (*file_write)(const char *name, const void *buf, int len);  /* 1 = ok   */
    int      (*file_read)(const char *name, void *buf, int cap);         /* bytes, or -1 */
    uint32_t (*now)(void);            /* seconds since 2000-01-01 (the Playdate epoch) */
    void     (*accel)(int on);
    void     (*mic)(int on);          /* start/stop filling music_mic_buf()  */
    int      (*mic_done)(void);       /* 1 once the buffer is full           */
    int      (*headphones)(void);     /* 1 if headphones are in (may be NULL) */
} ui_platform_t;

typedef struct {
    uint32_t held, pushed, released;
    float    crank;                   /* degrees since last frame            */
    int      docked;
    float    ax, ay;                  /* accelerometer, when enabled         */
} ui_input_t;

enum { VIEW_PLAY, VIEW_TANK, VIEW_SYNTH, VIEW_MIXER, VIEW_ALBUM, VIEW_SLOTS, VIEW_SETTINGS, VIEW_COUNT };
extern const char *const ui_view_names[VIEW_COUNT];

void ui_init(const ui_platform_t *p, uint8_t *framebuffer, uint32_t seed);
void ui_frame(const ui_input_t *in);
void ui_menu(int item, int value);    /* 0 key, 1 scale, 2 view              */
int  ui_menu_sync(int *key, int *scale, int *view);   /* 1 if the menu must show new values */
void ui_pause(void);                  /* autosave the piece                  */
int  ui_skip_boot(void);              /* host tools: jump past the boot card */
void ui_tour_tank(int row);           /* host tools: TANK with this row selected */
/* the sound engine's share of the core, % (-1 unknown), and audio gaps since boot: written by the platform */
extern volatile int ui_audio_load, ui_audio_worst;

#endif
