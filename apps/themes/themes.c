/* Themes: accent colour + wallpaper pattern + light/dark in one tap. Uses the iPod's own artwork and settings:
 *   colour     hb_devcolor_set now; /Library/devcolor makes the resident re-apply it at every start
 *   wallpaper  General.Wallpaper (0 plain, 1 rays, 2 mesh, 3 circles, 4 neutral: black or grey)
 *   light/dark /Data/Settings/theme, read by the homebrew apps */
#include "ui.h"
#include "art.h"
void defer_init(void); int defer(void (*fn)(void)); int defer_busy(void);
static const struct { const char *name; uint8_t col, wall, dark; } T[] = {
    { "Midnight", 0, 4, 1 }, { "Graphite", 0, 1, 1 }, { "Silver", 1, 2, 0 }, { "Ocean", 2, 3, 1 }, { "Meadow", 3, 3, 0 }, { "Citrus", 4, 1, 0 },
    { "Coral", 5, 3, 0 }, { "Lavender", 6, 2, 0 }, { "Crimson", 7, 1, 1 }, { "Sand", 9, 3, 0 }, { "Berry", 10, 2, 1 }, { "Sky", 11, 1, 0 } };
#define NT ((int)(sizeof T / sizeof *T))
static const char *const CN[12] = { "Space Grey", "Silver", "Teal", "Green", "Yellow", "Coral", "Purple", "Red", "Grey", "Gold", "Pink", "Blue" };
static const char *const WN[5] = { "Plain", "Rays", "Mesh", "Circles", "Neutral" };
static int s_col, s_wall, s_view, s_y, s_vel, s_down, s_sx, s_sy, s_ly, s_moved, s_dirty, s_err;
static int s_ocol, s_owall, s_omode;                 /* as it was before the first change */
static int n_col, n_wall, n_mode;                    /* wanted: -1 = leave alone; colour 100 = original */
#define CW 104
#define CH 142
#define ROW 150
#define TOP 62
static uint32_t tone(int w, int c, int hi) { return w < 4 ? TONE[w][c][hi] : c == 0 || c == 8 ? 0x000000 : c == 1 ? 0x3c3c3c : 0xacaca4; }
static void paper(int x, int y, int w, int h, int k, int c)
{
    static const unsigned char *const P[4] = { PAT0, PAT1, PAT2, PAT3 }; uint32_t pal[16], *fb = hb_raw_fb();
    if (k == 4 || k == 0) { box(x, y, w, h, tone(k, c, 0)); return; }
    for (unsigned i = 0; i < 16; i++) pal[i] = 0xff000000u | mix(tone(k, c, 0), tone(k, c, 1), i);
    for (int j = 0; j < h; j++) { int py = y + j; if (py < s_c0 || py >= s_c1) continue; for (int i = 0; i < w; i++) { int q = (j % PH) * PW + i % PW; fb[py * W + x + i] = pal[(P[k][q >> 1] >> ((q & 1) * 4)) & 15]; } }
}
static void corners(int x, int y, int w, int h, uint32_t c) { static const uint8_t R[6] = { 5, 3, 2, 1, 1, 0 }; for (int j = 0; j < 6; j++) { int r = R[j]; box(x, y + j, r, 1, c); box(x + w - r, y + j, r, 1, c); box(x, y + h - 1 - j, r, 1, c); box(x + w - r, y + h - 1 - j, r, 1, c); } }
static uint32_t accent(int c) { return c == 0 || c == 8 ? 0x8a9098 : TONE[0][c][0]; }
static void mini(int x, int y, int w, int h, int col, int wall, int dark)   /* wallpaper with a little app on it */
{
    int ay = y + h * 11 / 20; uint32_t p = dark ? 0x0e1016 : 0xffffff, l = dark ? 0x4a4e5a : 0xc8c8d0;
    paper(x, y, w, h, wall, col);
    for (int i = 0; i < 3; i++) rbox(x + 10 + i * (w - 20 - 20) / 2, y + 16, 20, 20, 5, i == 1 ? 0x30343e : i ? 0xe0e0e8 : 0xffffff);
    box(x + 8, ay, w - 16, y + h - ay, p); box(x + 8, ay, w - 16, 9, accent(col)); for (int i = 0; i < 2; i++) box(x + 14, ay + 16 + i * 9, w - 34 - i * 14, 3, l);
    corners(x, y, w, h, BG);
}
static void ring(int x, int y, int w, int h, uint32_t c) { box(x, y, w, 2, c); box(x, y + h - 2, w, 2, c); box(x, y, 2, h, c); box(x + w - 2, y, 2, h, c); }
static int is_theme(int i) { return s_col == T[i].col && s_wall == T[i].wall && ui_mode == T[i].dark; }
static int is_orig(void) { return s_col == s_ocol && s_wall == s_owall && ui_mode == s_omode; }
static int content(void) { return s_view ? 420 : TOP + ((NT + 1) / 2) * ROW + 62; }
static int maxy(void) { int m = content() - (H - HEAD); return m > 0 ? m : 0; }
static void row(int y, const char *t, const char *sub, int on) { text(&BODY, 14, y + 8, t, 99, on ? BLUE : INK); one(&SMALL, 14, y + 30, sub, W - 46, GREY); }
static void draw(void)
{
    char b[48]; int o = HEAD - s_y; s_c0 = HEAD; s_c1 = H; box(0, HEAD, W, H - HEAD, BG);
    if (!s_view) {
        cat(cat(cat(b, CN[s_col]), ", "), WN[s_wall]); row(o, "Make your own", b, 0); chevron(W - 14, o + 28, 1, GREY); box(14, o + 55, W - 14, 1, LINE);
        for (int i = 0; i < NT; i++) {
            int x = i & 1 ? 126 : 10, y = o + TOP + i / 2 * ROW; if (y > H || y + ROW < HEAD) continue;
            mini(x, y, CW, CH - 26, T[i].col, T[i].wall, T[i].dark); if (is_theme(i)) ring(x - 4, y - 4, CW + 8, CH - 18, BLUE);
            ctext(&SMALL, x, CW, y + CH - 20, T[i].name, is_theme(i) ? BLUE : INK);
        }
        int y = o + TOP + (NT + 1) / 2 * ROW; box(14, y, W - 14, 1, LINE); row(y + 2, "Original look", is_orig() ? "In use" : "Back to how it was before", is_orig());
    } else {
        text(&SMALL, 14, o + 10, "COLOUR", 99, GREY); text(&SMALL, 72, o + 10, CN[s_col], 99, BLUE);
        for (int i = 0; i < 12; i++) { int x = 14 + i % 4 * 56, y = o + 34 + i / 4 * 46; if (i == s_col) rbox(x - 3, y - 3, 42, 42, 21, BLUE), rbox(x - 1, y - 1, 38, 38, 19, BG); rbox(x + 2, y + 2, 32, 32, 16, TONE[0][i][0]); }
        text(&SMALL, 14, o + 178, "WALLPAPER", 99, GREY); text(&SMALL, 98, o + 178, WN[s_wall], 99, BLUE);
        for (int i = 0; i < 5; i++) { int x = 10 + i * 45; paper(x, o + 202, 40, 66, i, s_col); if (i == s_wall) ring(x - 3, o + 199, 46, 72, BLUE); }
        text(&SMALL, 14, o + 288, "APPS", 99, GREY);
        for (int i = 0; i < 3; i++) { static const char *const M[3] = { "Light", "Dark", "Auto" }; int x = 14 + i * 71, on = ui_mode == i; rbox(x, o + 310, 68, 36, 8, on ? BLUE : PRESS); ctext(&BODY, x, 68, o + 317, M[i], on ? 0xffffff : INK); }
        text(&SMALL, 14, o + 358, "Auto: dark from 6 pm to 6 am.", 99, GREY); text(&SMALL, 14, o + 378, "Apps update when next opened.", 99, GREY);
    }
    int m = maxy(); if (m) { int h = (H - HEAD) * (H - HEAD) / content(); box(W - 3, HEAD + s_y * (H - HEAD - h) / m, 2, h, GREY); }
    s_c0 = 0; box(0, 0, W, HEAD, BAR); box(0, HEAD - 1, W, 1, LINE); if (s_view) { chevron(14, 23, -1, BLUE); chevron(15, 23, -1, BLUE); }
    ctext(&TITLE, 0, W, 10, s_err ? "Not saved" : s_view ? "Your own" : "Themes", s_err ? 0xe04040 : INK);
}
static int rd(const char *p) { int v = 0; while (*p >= '0' && *p <= '9') v = v * 10 + *p++ - '0'; return v; }
static void read_now(void) { ui_theme(); s_col = hb_devcolor_get(); if (s_col < 0 || s_col > 11) s_col = 0; s_wall = hb_settings_get_int("General.Wallpaper", 0); if (s_wall < 0 || s_wall > 4) s_wall = 0; }
static void apply(void)
{
    static uint8_t b[64] __attribute__((aligned(64))); int bad = 0;
    if (n_col >= 0) {
        int orig = n_col == 100, c = orig ? s_ocol : n_col; *num((char *)b, c) = 0; hb_devcolor_set(c);
        if (orig) { if (hb_fs_exists("/Library/devcolor")) bad |= !hb_fs_remove("/Library/devcolor"); } else bad |= !hb_fs_write("/Library/devcolor", b, (uint32_t)len((char *)b));
    }
    if (n_mode >= -1) { static const char *const M[3] = { "light", "dark", "auto" }; if (n_mode < 0) { if (hb_fs_exists("/Data/Settings/theme")) bad |= !hb_fs_remove("/Data/Settings/theme"); } else { cat((char *)b, M[n_mode]); bad |= !hb_fs_write("/Data/Settings/theme", b, (uint32_t)len(M[n_mode])); } }
    if (n_wall >= 0) hb_settings_set_int("General.Wallpaper", n_wall);
    s_err = bad; read_now(); s_dirty = 1;
}
static void want(int col, int wall, int mode) { if (defer_busy()) return; n_col = col; n_wall = wall; n_mode = mode; defer(apply); }
static void tap(int x, int y)
{
    y += s_y - HEAD;
    if (!s_view) {
        if (y < 56) { s_view = 1; s_y = 0; s_dirty = 1; return; }
        int r = (y - TOP) / ROW, i = r * 2 + (x >= W / 2); if (y >= TOP && i < NT) want(T[i].col, T[i].wall, T[i].dark); else if (y >= TOP + (NT + 1) / 2 * ROW) want(100, s_owall, s_omode);
    } else if (y >= 30 && y < 172) { int i = (y - 30) / 47 * 4 + (x - 5) / 57; if (i >= 0 && i < 12) want(i, -1, -2); }
    else if (y >= 198 && y < 274) { int i = (x - 8) / 45; if (i >= 0 && i < 5) want(-1, i, -2); }
    else if (y >= 306 && y < 350) { int i = (x - 12) / 71; if (i >= 0 && i < 3) want(-1, -1, i); }
}
void hb_raw_init(int w, int h)
{
    static uint8_t b[64] __attribute__((aligned(64))); (void)w; (void)h;
    hb_fs_mkdir("/Data"); hb_fs_mkdir("/Data/Settings"); hb_fs_mkdir("/Data/Themes"); hb_fs_mkdir("/Library"); defer_init(); read_now();
    uint32_t n = hb_fs_exists("/Data/Themes/original.txt") ? hb_fs_read("/Data/Themes/original.txt", b, sizeof b - 1) : 0;
    if (n >= 6) { b[n] = 0; s_ocol = rd((char *)b); s_owall = b[3] - '0'; s_omode = b[5] == '-' ? -1 : b[5] - '0'; }
    else { s_ocol = s_col; s_owall = s_wall; s_omode = ui_mode; b[0] = (uint8_t)('0' + s_col / 10); b[1] = (uint8_t)('0' + s_col % 10); b[2] = b[4] = ' '; b[3] = (uint8_t)('0' + s_wall); b[5] = ui_mode < 0 ? '-' : (uint8_t)('0' + ui_mode); b[6] = '\n'; hb_fs_write("/Data/Themes/original.txt", b, 7); }
    draw();
}
void hb_raw_frame(const hb_spoint_t *t)
{
    static uint32_t last; uint32_t now = hb_time_uptime_ms(); int gap = now - last > 1500; last = now; if (gap) { s_down = 2; s_vel = 0; s_dirty = 1; }
    if (s_down == 2) { if (!t->down) s_down = 0; }
    else if (t->down && !s_down) { s_down = 1; s_sx = t->x; s_sy = s_ly = t->y; s_moved = s_vel != 0; s_vel = 0; }
    else if (t->down) {
        int dy = t->y - s_sy, dx = t->x - s_sx; if (!s_moved && (dy > 9 || dy < -9 || dx > 14 || dx < -14)) { s_moved = 1; s_ly = t->y; }
        if (s_moved && s_sy >= HEAD) { int d = s_ly - t->y; if (d) { s_y += d; s_dirty = 1; } s_vel = (s_vel * 2 + d * 256) / 3; s_ly = t->y; }
    } else if (s_down) {
        s_down = 0; if (s_moved) { int dx = t->x - s_sx, dy = t->y - s_sy; if (s_view && dx > 70 && dy < 40 && dy > -40) { s_view = 0; s_y = s_vel = 0; s_dirty = 1; } }
        else if (s_sy < HEAD) { if (s_view && s_sx < 90) { s_view = 0; s_y = 0; s_dirty = 1; } } else tap(s_sx, s_sy);
    } else if (s_vel) { s_y += s_vel / 256; s_vel = s_vel * 243 / 256; if (s_vel < 200 && s_vel > -200) s_vel = 0; s_dirty = 1; }
    if (s_y > maxy()) { s_y = maxy(); if (!s_down) s_vel = 0; } if (s_y < 0) { s_y = 0; if (!s_down) s_vel = 0; }
    if (s_dirty) { s_dirty = 0; draw(); }
}
