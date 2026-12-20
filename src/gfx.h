/*
 * ORRERY -- a Synth Centric release
 * A tiny 1-bit renderer straight into the Playdate's frame layout:
 * 400 x 240, 52 bytes a row, most significant bit leftmost, 1 = light.
 * Portable: the host tools draw the same frames into PNGs.
 */
#ifndef ORR_GFX_H
#define ORR_GFX_H

#include <stdint.h>

#define GFX_W 400
#define GFX_H 240
#define GFX_ROW 52

enum { C_DARK = 0, C_LIGHT = 1, C_XOR = 2 };
enum { F_SMALL = 0, F_MAIN = 1 };

void gfx_target(uint8_t *fb);       /* where to draw (52 x 240 bytes)       */
uint8_t *gfx_fb(void);

void gfx_clear(int c);
void gfx_pixel(int x, int y, int c);
void gfx_hline(int x, int y, int w, int c);
void gfx_vline(int x, int y, int h, int c);
void gfx_fill(int x, int y, int w, int h, int c);
void gfx_frame(int x, int y, int w, int h, int c);
void gfx_line(int x0, int y0, int x1, int y1, int c);
void gfx_thick_line(int x0, int y0, int x1, int y1, int t, int c);

/* circle outline of thickness t; dash/gap in pixels along the rim (0 = solid) */
void gfx_circle(int cx, int cy, int r, int t, int dash, int gap, int c);
void gfx_disc(int cx, int cy, int r, int c);
/* arc of thickness t from angle a0 to a1 (radians, 0 = 12 o'clock, clockwise) */
void gfx_arc(int cx, int cy, int r, int t, float a0, float a1, int c);
/* the dithered halo: an annulus r0..r0+w whose density falls off outward */
void gfx_halo(int cx, int cy, int r0, int w, float level);
/* an ordered-dither fill of a rectangle at density 0..1 */
void gfx_dither(int x, int y, int w, int h, float density);

int  gfx_font_h(int font);
int  gfx_text_w(int font, int scale, const char *s);
int  gfx_text(int x, int y, int font, int scale, int c, const char *s);
void gfx_text_c(int cx, int y, int font, int scale, int c, const char *s);   /* centred */
void gfx_text_r(int rx, int y, int font, int scale, int c, const char *s);   /* right   */

#endif
