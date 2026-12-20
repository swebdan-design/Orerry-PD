/*
 * ORRERY -- a Synth Centric release
 * The 1-bit renderer.
 */
#include <math.h>
#include <stdlib.h>
#include "gfx.h"

extern const uint8_t font_small_w[64], font_small_rows[320];
extern const uint8_t font_main_w[64], font_main_rows[448];

static uint8_t *fb;
static const uint8_t bayer4[4][4] = {
    { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 }
};

void gfx_target(uint8_t *p) { fb = p; }
uint8_t *gfx_fb(void) { return fb; }

void gfx_clear(int c)
{
    for (int i = 0; i < GFX_ROW * GFX_H; i++) fb[i] = c ? 0xFF : 0x00;
}

void gfx_pixel(int x, int y, int c)
{
    if ((unsigned)x >= GFX_W || (unsigned)y >= GFX_H) return;
    uint8_t *b = &fb[y * GFX_ROW + (x >> 3)];
    uint8_t m = (uint8_t)(0x80 >> (x & 7));
    if (c == C_LIGHT) *b |= m;
    else if (c == C_DARK) *b &= (uint8_t)~m;
    else *b ^= m;
}

void gfx_hline(int x, int y, int w, int c) { for (int i = 0; i < w; i++) gfx_pixel(x + i, y, c); }
void gfx_vline(int x, int y, int h, int c) { for (int i = 0; i < h; i++) gfx_pixel(x, y + i, c); }

void gfx_fill(int x, int y, int w, int h, int c)
{
    for (int j = 0; j < h; j++) gfx_hline(x, y + j, w, c);
}

void gfx_frame(int x, int y, int w, int h, int c)
{
    gfx_hline(x, y, w, c); gfx_hline(x, y + h - 1, w, c);
    gfx_vline(x, y + 1, h - 2, c); gfx_vline(x + w - 1, y + 1, h - 2, c);
}

void gfx_line(int x0, int y0, int x1, int y1, int c)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        gfx_pixel(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void gfx_thick_line(int x0, int y0, int x1, int y1, int t, int c)
{
    for (int i = 0; i < t; i++)
        for (int j = 0; j < t; j++)
            gfx_line(x0 + i - t / 2, y0 + j - t / 2, x1 + i - t / 2, y1 + j - t / 2, c);
}

void gfx_circle(int cx, int cy, int r, int t, int dash, int gap, int c)
{
    float ro = (float)r + 0.5f, ri = (float)r + 0.5f - (float)t;
    float ro2 = ro * ro, ri2 = ri > 0 ? ri * ri : 0;
    int R = r + 1;
    for (int y = -R; y <= R; y++)
        for (int x = -R; x <= R; x++) {
            float d = (float)(x * x + y * y);
            if (d > ro2 || d <= ri2) continue;
            if (dash > 0) {
                float a = atan2f((float)x, (float)-y);
                if (a < 0) a += 6.2831853f;
                int s = (int)(a * (float)r) % (dash + gap);
                if (s >= dash) continue;
            }
            gfx_pixel(cx + x, cy + y, c);
        }
}

void gfx_disc(int cx, int cy, int r, int c)
{
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++)
            if (x * x + y * y <= r * r + r) gfx_pixel(cx + x, cy + y, c);
}

void gfx_arc(int cx, int cy, int r, int t, float a0, float a1, int c)
{
    const float TAU = 6.2831853f;
    while (a0 < 0) { a0 += TAU; a1 += TAU; }
    while (a0 >= TAU) { a0 -= TAU; a1 -= TAU; }
    if (a1 < a0) return;
    float ro = (float)r + 0.5f, ri = (float)r + 0.5f - (float)t;
    int R = r + 1;
    for (int y = -R; y <= R; y++)
        for (int x = -R; x <= R; x++) {
            float d = sqrtf((float)(x * x + y * y));
            if (d > ro || d <= ri) continue;
            float a = atan2f((float)x, (float)-y);
            if (a < 0) a += TAU;
            if ((a >= a0 && a <= a1) || (a + TAU >= a0 && a + TAU <= a1))
                gfx_pixel(cx + x, cy + y, c);
        }
}

void gfx_halo(int cx, int cy, int r0, int w, float level)
{
    if (w <= 0 || level <= 0.01f) return;
    int R = r0 + w;
    for (int y = -R; y <= R; y++) {
        int py = cy + y;
        if ((unsigned)py >= GFX_H) continue;
        for (int x = -R; x <= R; x++) {
            float d = sqrtf((float)(x * x + y * y));
            if (d < (float)r0 || d > (float)R) continue;
            float t = 1.0f - (d - (float)r0) / (float)w;
            float dens = t * t * level * 0.75f;
            int px = cx + x;
            if ((unsigned)px >= GFX_W) continue;
            if ((float)bayer4[py & 3][px & 3] < dens * 16.0f) gfx_pixel(px, py, C_LIGHT);
        }
    }
}

void gfx_dither(int x, int y, int w, int h, float density)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int px = x + i, py = y + j;
            if ((float)bayer4[py & 3][px & 3] < density * 16.0f) gfx_pixel(px, py, C_LIGHT);
        }
}

static int glyph(int font, char ch, const uint8_t **rows)
{
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    if (ch < 32 || ch > 95) ch = '?';
    int i = ch - 32;
    if (font == F_SMALL) { *rows = font_small_rows + i * 5; return font_small_w[i]; }
    *rows = font_main_rows + i * 7;
    return font_main_w[i];
}

int gfx_font_h(int font) { return font == F_SMALL ? 5 : 7; }

int gfx_text_w(int font, int scale, const char *s)
{
    const uint8_t *r;
    int w = 0;
    for (; *s; s++) w += (glyph(font, *s, &r) + 1) * scale;
    return w > 0 ? w - scale : 0;
}

int gfx_text(int x, int y, int font, int scale, int c, const char *s)
{
    int h = gfx_font_h(font);
    for (; *s; s++) {
        const uint8_t *rows;
        int w = glyph(font, *s, &rows);
        for (int j = 0; j < h; j++)
            for (int i = 0; i < w; i++)
                if (rows[j] & (0x80 >> i))
                    for (int a = 0; a < scale; a++)
                        for (int b = 0; b < scale; b++)
                            gfx_pixel(x + i * scale + b, y + j * scale + a, c);
        x += (w + 1) * scale;
    }
    return x;
}

void gfx_text_c(int cx, int y, int font, int scale, int c, const char *s)
{
    gfx_text(cx - gfx_text_w(font, scale, s) / 2, y, font, scale, c, s);
}

void gfx_text_r(int rx, int y, int font, int scale, int c, const char *s)
{
    gfx_text(rx - gfx_text_w(font, scale, s), y, font, scale, c, s);
}
