/* small shared UI kit: clipped boxes, anti-aliased text, theme palette (My Videos + Themes) */
#ifndef UI_H
#define UI_H
#include "hb_sdk.h"
#include "hb_raw_surface.h"
#include "hb_shared.h"
#include "hb_sysfx.h"
#include "font.h"
#define W 240
#define H 432
#define HEAD 46
static uint32_t BG, INK, GREY, LINE, BLUE, PRESS, BAR; static int ui_dark, ui_mode; /* mode: -1 no file, 0 light, 1 dark, 2 auto */
static uint8_t ui_buf[64] __attribute__((aligned(64)));
static void ui_theme(void)
{
    uint32_t n = hb_fs_exists("/Data/Settings/theme") ? hb_fs_read("/Data/Settings/theme", ui_buf, sizeof ui_buf) : 0; int c = n ? ui_buf[0] | 32 : 0; ui_mode = !n ? -1 : c == 'l' ? 0 : c == 'd' ? 1 : 2;
    ui_dark = ui_mode == 1; if (ui_mode == 2) { hb_rtc_time_t t; hb_rtc_read(&t); ui_dark = t.hours >= 18 || t.hours < 6; }
    BLUE = ui_mode < 0 ? 0x0a7aff : hb_devcolor_tint(); if (ui_dark && BLUE == 0x6e7277) BLUE = 0xb4bac2;
    if (ui_dark) { BG = 0x0e1016; INK = 0xf4f4f8; GREY = 0x9096a2; LINE = 0x2a2d36; PRESS = 0x242834; BAR = 0x181b22; }
    else { BG = 0xffffff; INK = 0x111114; GREY = 0x85858c; LINE = 0xdcdce0; PRESS = 0xe4e9f2; BAR = 0xf6f6f8; }
}
static int s_c0, s_c1;
static void box(int x, int y, int w, int h, uint32_t c) { if (y < s_c0) { h -= s_c0 - y; y = s_c0; } if (y + h > s_c1) h = s_c1 - y; if (h > 0) hb_raw_fill_rect(x, y, w, h, c); }
static uint32_t mix(uint32_t a, uint32_t b, unsigned t) { uint32_t o = 0; for (int m = 16; m >= 0; m -= 8) o = o << 8 | (((b >> m & 255) * t + (a >> m & 255) * (15 - t)) / 15); return o; }
static void rbox(int x, int y, int w, int h, int r, uint32_t c) __attribute__((unused));
static void rbox(int x, int y, int w, int h, int r, uint32_t c) /* rounded, 4x4 supersampled corners */
{
    uint32_t *fb = hb_raw_fb(); box(x + r, y, w - 2 * r, h, c); box(x, y + r, r, h - 2 * r, c); box(x + w - r, y + r, r, h - 2 * r, c);
    for (int j = 0; j < r; j++) for (int i = 0; i < r; i++) {
        int k = 0; for (int q = 0; q < 16; q++) { int dx = 8 * (r - i) - 2 * (q & 3) - 1, dy = 8 * (r - j) - 2 * (q >> 2) - 1; if (dx * dx + dy * dy <= 64 * r * r) k++; }
        if (!k) continue;
        unsigned t = k > 15 ? 15 : (unsigned)k; int X[2] = { x + i, x + w - 1 - i }, Y[2] = { y + j, y + h - 1 - j };
        for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) if (Y[b] >= s_c0 && Y[b] < s_c1 && X[a] >= 0 && X[a] < W) { uint32_t *p = &fb[Y[b] * W + X[a]]; *p = 0xff000000u | mix(*p, c, t); }
    }
}
typedef struct { const glyph_t *g; const unsigned char *b; int h; } font_t;
static const font_t SMALL = { G_small, B_small, H_small }, BODY = { G_body, B_body, H_body }, TITLE = { G_title, B_title, H_title };
static int gi(char c) { return c < 32 || c > 126 ? '?' - 32 : c - 32; }
static int width(const font_t *f, const char *s, int n) { int w = 0; for (int i = 0; i < n && s[i]; i++) w += f->g[gi(s[i])].adv; return w; }
static int len(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void text(const font_t *f, int x, int y, const char *s, int n, uint32_t c)
{
    uint32_t *fb = hb_raw_fb();
    for (int i = 0; i < n && s[i]; i++) {
        const glyph_t *g = &f->g[gi(s[i])]; const unsigned char *b = f->b + g->off;
        for (int r = 0, k = 0; r < f->h; r++) for (int q = 0; q < g->w; q++, k++) {
            unsigned a = (b[k >> 1] >> ((k & 1) * 4)) & 15; int px = x + q, py = y + r;
            if (!a || px < 0 || px >= W || py < s_c0 || py >= s_c1) continue;
            fb[py * W + px] = 0xff000000u | mix(fb[py * W + px], c, a);
        }
        x += g->adv;
    }
}
static void one(const font_t *f, int x, int y, const char *s, int w, uint32_t c) __attribute__((unused));
static void one(const font_t *f, int x, int y, const char *s, int w, uint32_t c)
{ int n = len(s); if (width(f, s, n) > w) { while (n > 0 && width(f, s, n) > w - width(f, "...", 3)) n--; text(f, x, y, s, n, c); text(f, x + width(f, s, n), y, "...", 3, c); } else text(f, x, y, s, n, c); }
static void ctext(const font_t *f, int x, int w, int y, const char *s, uint32_t c) __attribute__((unused));
static void ctext(const font_t *f, int x, int w, int y, const char *s, uint32_t c) { text(f, x + (w - width(f, s, 99)) / 2, y, s, 99, c); }
static void chevron(int x, int y, int dir, uint32_t c) { for (int i = -6; i <= 6; i++) { int o = i < 0 ? -i : i; box(dir > 0 ? x - o : x + o, y + i, 2, 1, c); } }
static char *num(char *p, int v) { char t[12]; int n = 0; do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v); while (n) *p++ = t[--n]; *p = 0; return p; }
static char *cat(char *p, const char *s) __attribute__((unused));
static char *cat(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
#endif
