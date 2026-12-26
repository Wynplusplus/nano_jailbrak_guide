/* Doom for the iPod nano 7G as a NanoApps app.
 *
 * Held sideways with the Home button on the right: 432x240. Doom's 320x200 picture is
 * stretched to 320x240 (its real 4:3 shape), leaving a 56-pixel control strip each side.
 * Turning is analog, from the accelerometer (the nano has no gyroscope): tilt like a wheel. */
#include <setjmp.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "hb_raw_surface.h"
#include "hb_shared.h"
#include "hb_heap.h"
#include "hb_sdk.h"
#include "nano.h"
#include "doomtype.h"
#include "doomstat.h"
#include "doomkeys.h"
#include "d_event.h"
#include "d_main.h"
#include "i_system.h"
#include "i_timer.h"
#include "i_video.h"
#include "m_argv.h"
#include "m_controls.h"
#include "m_menu.h"
#include "p_saveg.h"
#include "tables.h"
#include "v_video.h"
#include "z_zone.h"

extern void D_DoomMain(void);
#define LW 432
#define LH 240
#define SIDE 56
char nano_game[16], nano_error[256];
uint8_t *nano_zone; int nano_zone_size;
static uint32_t *s_fb;
static jmp_buf s_fail; static int s_fail_armed;
static uint8_t s_stack[96 * 1024] __attribute__((aligned(16)));
extern void nano_on_stack(void (*fn)(void), void *top);
extern uint32_t nano_chunk_reads;

/* ---------------------------------------------------------------- drawing */
/* landscape (x right, y down) -> portrait framebuffer, top of the iPod to the left */
static inline uint32_t *px(int x, int y) { return s_fb + x * LH + (LH - 1 - y); }
static void rect(int x, int y, int w, int h, uint32_t c)
{ c |= 0xff000000u; for (int i = x; i < x + w; i++) for (int j = y; j < y + h; j++) if ((unsigned)i < LW && (unsigned)j < LH) *px(i, j) = c; }
static void frame_(int x, int y, int w, int h, uint32_t c) { rect(x, y, w, 1, c); rect(x, y + h - 1, w, 1, c); rect(x, y, 1, h, c); rect(x + w - 1, y, 1, h, c); }
static void text(int x, int y, const char *s, int k, uint32_t c)
{
    for (; *s; s++, x += 8 * k) { const uint8_t *g = hb_font8x8_glyph(*s); if (g)
        for (int r = 0; r < 8; r++) for (int b = 0; b < 8; b++) if (g[r] & (0x80 >> b)) rect(x + b * k, y + r * k, k, k, c); }
}
static void ctext(int x, int w, int y, const char *s, int k, uint32_t c) { text(x + (w - (int)strlen(s) * 8 * k) / 2, y, s, k, c); }

/* ---------------------------------------------------------------- settings */
typedef struct { uint32_t magic; int32_t tilt, sens; } settings_t;   /* tilt: 0 off, 1 on, 2 reversed */
#define SET_MAGIC 0x32444f4eu
static settings_t s_set; static uint8_t s_setbuf[8192] __attribute__((aligned(64)));
static void settings_load(void)
{
    uint32_t n = hb_fs_read(DATA "/settings.bin", s_setbuf, sizeof s_setbuf);
    if (n >= sizeof s_set) memcpy(&s_set, s_setbuf, sizeof s_set);
    if (n < sizeof s_set || s_set.magic != SET_MAGIC || s_set.tilt < 0 || s_set.tilt > 2 || s_set.sens < 1 || s_set.sens > 5)
        s_set = (settings_t){ SET_MAGIC, 1, 3 };
}
static void settings_save(void) { memset(s_setbuf, 0, 4096); memcpy(s_setbuf, &s_set, sizeof s_set); hb_fs_write(DATA "/settings.bin", s_setbuf, sizeof s_set); }

/* ---------------------------------------------------------------- touch + tilt */
#define FINGERS 8
typedef struct { int down, x, y; } finger;
static finger s_f[FINGERS];
static void read_fingers(void)
{
    const hb_touch_snap_t *t = &hb_shared->touch_snap;
    for (int i = 0; i < FINGERS; i++) s_f[i].down = 0;
    if (t->magic == HB_TOUCH_SNAP_MAGIC) {
        for (int i = 0; i < FINGERS; i++) { int st = t->finger[i][1];
            if (st == 0 || st == 2) { s_f[i].down = 1; s_f[i].x = t->finger[i][3]; s_f[i].y = LH - 1 - t->finger[i][2]; } }
    } else { hb_spoint_t p; hb_surface_touch_read(&p); s_f[0].down = p.down; s_f[0].x = p.y; s_f[0].y = LH - 1 - p.x; }
}
/* -1000..1000, + = right. The Y axis runs along the picture when held sideways, so level is
 * zero however far the iPod leans back: no calibration needed. */
static int s_tilt_f;
static int tilt_now(void)
{
    int32_t a[3]; hb_accel_read_milli_g(a);
    int v = -a[1]; if (v > 1000) v = 1000; if (v < -1000) v = -1000;
    s_tilt_f += (v - s_tilt_f) / 2;
    return s_set.tilt == 2 ? -s_tilt_f : s_tilt_f;
}
static int turn_amount(void)       /* ev_mouse units per tic; 160 = Doom's fast turn */
{
    if (!s_set.tilt) return 0;
    int t = tilt_now(), m = t < 0 ? -t : t;
    if (m < 50) return 0;
    m -= 50; if (m > 450) m = 450;
    int full = 60 + 50 * s_set.sens;           /* 110..310 */
    int out = (m * full / 450) * (m + 150) / 600;   /* finer near the centre */
    return t < 0 ? -out : out;
}

/* ---------------------------------------------------------------- in-game controls */
enum { B_MENU, B_MAP, B_WPN, B_USE, B_FIRE, B_UP, B_DOWN, B_LEFT, B_RIGHT, B_N };
static uint8_t s_sent[B_N];                    /* the key each held button pressed */
static unsigned s_held, s_drawn = ~0u;
static struct { int on, x, y; } s_stick;
extern int messageToPrint; extern boolean messageNeedsInput; extern int saveStringEnter, saveSlot;
extern char savegamestrings[10][SAVESTRINGSIZE]; extern int joybspeed, key_nextweapon, screenblocks;
static const struct { int b, x, y, w, h; const char *t; } BTN[] = {
    { B_MENU, 0, 0, SIDE, 52, "MENU" }, { B_MAP, 0, 54, SIDE, 40, "MAP" },
    { B_WPN, LW - SIDE, 0, SIDE, 52, "WEAPN" }, { B_USE, LW - SIDE, 54, SIDE, 66, "USE" }, { B_FIRE, LW - SIDE, 122, SIDE, 118, "FIRE" } };

static void key(int down, int k) { event_t e; e.type = down ? ev_keydown : ev_keyup; e.data1 = k; e.data2 = down && k < 128 ? k : 0; e.data3 = 0; e.data4 = 0; D_PostEvent(&e); }
static int key_for(int b)
{
    int ask = messageToPrint && messageNeedsInput;
    switch (b) {
    case B_MENU: return ask ? 'n' : KEY_ESCAPE;
    case B_MAP: return key_map_toggle;
    case B_WPN: return key_nextweapon;
    case B_USE: return key_use;
    case B_FIRE: return ask ? 'y' : (menuactive || gamestate != GS_LEVEL || demoplayback) ? KEY_ENTER : key_fire;
    case B_UP: return KEY_UPARROW;
    case B_DOWN: return KEY_DOWNARROW;
    case B_LEFT: return menuactive ? KEY_LEFTARROW : key_strafeleft;
    default: return menuactive ? KEY_RIGHTARROW : key_straferight;
    }
}
void nano_events(void)
{
    unsigned now = 0; int stick = -1;
    read_fingers();
    for (int i = 0; i < FINGERS; i++) if (s_f[i].down) {
        int x = s_f[i].x, y = s_f[i].y, hit = -1;
        for (unsigned k = 0; k < sizeof BTN / sizeof *BTN; k++)
            if (x >= BTN[k].x - (BTN[k].x ? 40 : 0) && x < BTN[k].x + BTN[k].w && y >= BTN[k].y && y < BTN[k].y + BTN[k].h + 2) hit = BTN[k].b;
        if (s_stick.on == i + 1) { stick = i; continue; }     /* a drag keeps the stick wherever it goes */
        if (hit >= 0) now |= 1u << hit;
        else if (x < 190 && stick < 0 && !s_stick.on) { stick = i; s_stick.x = x; s_stick.y = y; }
    }
    s_stick.on = stick < 0 ? 0 : stick + 1;
    if (stick >= 0) {
        int dx = s_f[stick].x - s_stick.x, dy = s_f[stick].y - s_stick.y, r = menuactive ? 22 : 12;
        if (dy < -r) now |= 1u << B_UP;
        if (dy > r) now |= 1u << B_DOWN;
        if (dx < -r - 4) now |= 1u << B_LEFT;
        if (dx > r + 4) now |= 1u << B_RIGHT;
        /* let the centre follow a long drag, so reversing direction is quick */
        if (dy < -40) s_stick.y = s_f[stick].y + 40;
        if (dy > 40) s_stick.y = s_f[stick].y - 40;
        if (dx < -44) s_stick.x = s_f[stick].x + 44;
        if (dx > 44) s_stick.x = s_f[stick].x - 44;
    }
    unsigned ch = now ^ s_held; s_held = now;
    for (int b = 0; b < B_N; b++) if (ch & (1u << b)) {
        if (now & (1u << b)) {
            if (b == B_FIRE && saveStringEnter && saveSlot >= 0 && saveSlot < 10 && !savegamestrings[saveSlot][0]) {
                char n[12]; snprintf(n, sizeof n, "SAVE %d", saveSlot + 1);      /* there is no keyboard */
                for (char *c = n; *c; c++) { key(1, *c); key(0, *c); }
            }
            s_sent[b] = (uint8_t)key_for(b); key(1, s_sent[b]);
        } else key(0, s_sent[b]);
    }
    if (gamestate == GS_LEVEL && !menuactive && !paused && !demoplayback) {
        int t = turn_amount();
        if (t) { event_t e; memset(&e, 0, sizeof e); e.type = ev_mouse; e.data2 = t; D_PostEvent(&e); }
    }
}
static void draw_controls(void)
{
    if (s_held == s_drawn) return;
    s_drawn = s_held;
    rect(0, 0, SIDE, LH, 0x141414); rect(LW - SIDE, 0, SIDE, LH, 0x141414);
    for (unsigned k = 0; k < sizeof BTN / sizeof *BTN; k++) {
        int on = (s_held >> BTN[k].b) & 1;
        rect(BTN[k].x + 2, BTN[k].y + 2, BTN[k].w - 4, BTN[k].h - 4, on ? 0x8a1c10 : 0x2c2420);
        frame_(BTN[k].x + 2, BTN[k].y + 2, BTN[k].w - 4, BTN[k].h - 4, 0x6a5040);
        ctext(BTN[k].x, BTN[k].w, BTN[k].y + BTN[k].h / 2 - 4, BTN[k].t, 1, 0xe8d8b8);
    }
    frame_(2, 98, SIDE - 4, 140, 0x40342c);
    ctext(0, SIDE, 128, "^", 2, s_held & (1u << B_UP) ? 0xff5030 : 0x8a7a68);
    ctext(0, SIDE, 162, "MOVE", 1, 0x8a7a68);
    ctext(0, SIDE, 192, "v", 2, s_held & (1u << B_DOWN) ? 0xff5030 : 0x8a7a68);
}

/* ---------------------------------------------------------------- Doom's video/system layer */
byte *I_VideoBuffer; boolean screensaver_mode = false, screenvisible = true;
float mouse_acceleration = 1.0f; int mouse_threshold = 32000; int usegamma = 1; int usemouse = 1;
static uint32_t s_pal[256]; int vanilla_keyboard_mapping = 1;
void I_InitGraphics(void) { I_VideoBuffer = Z_Malloc(SCREENWIDTH * SCREENHEIGHT, PU_STATIC, NULL); memset(I_VideoBuffer, 0, SCREENWIDTH * SCREENHEIGHT); }
void I_ShutdownGraphics(void) { }
void I_StartFrame(void) { }
void I_StartTic(void) { nano_events(); }
void I_UpdateNoBlit(void) { }
void I_ReadScreen(byte *s) { memcpy(s, I_VideoBuffer, SCREENWIDTH * SCREENHEIGHT); }
void I_SetPalette(byte *p) { for (int i = 0; i < 256; i++, p += 3) s_pal[i] = 0xff000000u | (uint32_t)gammatable[usegamma][p[0]] << 16 | (uint32_t)gammatable[usegamma][p[1]] << 8 | gammatable[usegamma][p[2]]; }
int I_GetPaletteIndex(int r, int g, int b) { int best = 0, bd = 1 << 30; for (int i = 0; i < 256; i++) { int dr = r - (int)(s_pal[i] >> 16 & 255), dg = g - (int)(s_pal[i] >> 8 & 255), db = b - (int)(s_pal[i] & 255), d = dr * dr + dg * dg + db * db; if (d < bd) { bd = d; best = i; } } return best; }
void I_BeginRead(void) { } void I_EndRead(void) { } void I_SetWindowTitle(char *t) { (void)t; } void I_GraphicsCheckCommandLine(void) { }
void I_SetGrabMouseCallback(grabmouse_callback_t f) { (void)f; } void I_EnableLoadingDisk(void) { } void I_BindVideoVariables(void) { }
void I_DisplayFPSDots(boolean d) { (void)d; } void I_CheckIsScreensaver(void) { }
void I_FinishUpdate(void)
{
    /* Each picture column is one framebuffer row, written bottom to top; 5 lines become 6. */
    for (int x = 0; x < SCREENWIDTH; x += 8)
        for (int k = 0; k < 8; k++) {
            uint32_t *d = px(SIDE + x + k, 0); const byte *s = I_VideoBuffer + x + k;
            for (int y = 0; y < SCREENHEIGHT; y += 5) {
                d[0] = d[-1] = s_pal[s[0]]; d[-2] = s_pal[s[SCREENWIDTH]]; d[-3] = s_pal[s[SCREENWIDTH * 2]];
                d[-4] = s_pal[s[SCREENWIDTH * 3]]; d[-5] = s_pal[s[SCREENWIDTH * 4]];
                d -= 6; s += SCREENWIDTH * 5;
            }
        }
    draw_controls();
}
uint32_t DG_GetTicksMs(void) { return hb_time_uptime_ms(); }
void DG_SleepMs(uint32_t ms) { uint32_t t = hb_time_uptime_us(); while (hb_time_uptime_us() - t < ms * 1000u) { } }
void I_AtExit(atexit_func_t f, boolean r) { (void)f; (void)r; }
void I_Tactile(int a, int b, int c) { (void)a; (void)b; (void)c; }
byte *I_ZoneBase(int *size) { *size = nano_zone_size; return nano_zone; }
void I_PrintBanner(char *m) { puts(m); } void I_PrintDivider(void) { } void I_PrintStartupBanner(char *g) { puts(g); }
boolean I_ConsoleStdout(void) { return false; }
boolean I_GetMemoryValue(unsigned int o, void *v, int s) { (void)o; memset(v, 0, (size_t)s); return true; }
void nano_fail(void) { if (s_fail_armed) longjmp(s_fail, 1); for (;;) { } }
void I_Error(char *f, ...) { va_list a; va_start(a, f); nano_vsnprintf(nano_error, sizeof nano_error, f, a); va_end(a); nano_log("ERROR: %s\n", nano_error); nano_fail(); }
static int s_quit;
void I_Quit(void) { s_quit = 1; nano_fail(); }

/* ---------------------------------------------------------------- launcher */
static const struct { const char *id, *name; } GAMES[4] = { { "doom", "THE ULTIMATE DOOM" }, { "doom2", "DOOM II" }, { "tnt", "TNT: EVILUTION" }, { "plutonia", "PLUTONIA" } };
static uint8_t s_have[4]; static int s_state, s_was, s_wait;   /* 0 menu, 1 loading, 2 playing, 3 stopped */
static void menu_draw(void)
{
    static const char *TM[3] = { "OFF", "ON", "REVERSED" }; char b[40]; int any = 0;
    rect(0, 0, LW, LH, 0x180806); ctext(0, LW, 10, "DOOM", 4, 0xd03818);
    for (int i = 0; i < 4; i++) { any |= s_have[i]; rect(12, 56 + i * 44, 236, 38, s_have[i] ? 0x4a1810 : 0x201614); frame_(12, 56 + i * 44, 236, 38, 0x6a5040); text(24, 71 + i * 44, GAMES[i].name, 1, s_have[i] ? 0xffe0b0 : 0x605048); }
    rect(262, 56, 158, 38, 0x30241c); frame_(262, 56, 158, 38, 0x6a5040); snprintf(b, sizeof b, "TILT: %s", TM[s_set.tilt]); ctext(262, 158, 71, b, 1, 0xe8d8b8);
    rect(262, 100, 158, 38, 0x30241c); frame_(262, 100, 158, 38, 0x6a5040); snprintf(b, sizeof b, "TURN SPEED: %d", (int)s_set.sens); ctext(262, 158, 115, b, 1, 0xe8d8b8);
    ctext(262, 158, 150, "TILT TEST", 1, 0x8a7a68);
    if (!any) ctext(0, LW, 226, "NO GAME DATA IN /Data/Doom", 1, 0xff8060);
}
static void menu_frame(void)
{
    read_fingers(); int down = s_f[0].down, x = s_f[0].x, y = s_f[0].y; static int lx, ly;
    int t = tilt_now(); rect(262, 164, 158, 14, 0x100c0a); rect(340, 160, 2, 22, 0x6a5040); int p = 341 + t * 72 / 500; if (p < 268) p = 268; if (p > 414) p = 414; rect(p - 6, 165, 12, 12, 0xff6030);
    ctext(262, 158, 188, "LEFT       RIGHT", 1, 0x8a7a68);
    if (down) { lx = x; ly = y; }
    if (!down && s_was) {
        int row = ly >= 56 ? (ly - 56) / 44 : -1;
        if (lx < 250 && row >= 0 && row < 4 && s_have[row]) { snprintf(nano_game, sizeof nano_game, "%s", GAMES[row].id); s_state = 1; s_wait = 0;
            rect(0, 0, LW, LH, 0); ctext(0, LW, 90, GAMES[row].name, 2, 0xd03818); ctext(0, LW, 130, "LOADING...", 1, 0xe8d8b8); ctext(0, LW, 200, "TILT TO TURN - DRAG LEFT SIDE TO MOVE", 1, 0x8a7a68); }
        else if (lx >= 262 && row == 0) { s_set.tilt = (s_set.tilt + 1) % 3; settings_save(); menu_draw(); }
        else if (lx >= 262 && row == 1) { s_set.sens = s_set.sens % 5 + 1; settings_save(); menu_draw(); }
    }
    s_was = down;
}
static int start_game(void)
{
    static char iwad[24]; static char *argv[] = { "doom", "-iwad", iwad, NULL };
    const uint32_t pool = 192u * 1024u, keep = 1536u * 1024u;       /* leave the OS this much */
    if (HB_APP_AUX_BLOCK) { hb_os_free(HB_APP_AUX_BLOCK); HB_APP_AUX_BLOCK = 0; }
    uint32_t fr = hb_os_heap_free(), lg = hb_os_heap_largest(), size = 7u * 1024u * 1024u; uint8_t *m = 0;
    if (fr < keep + size) size = fr > keep ? fr - keep : 0;
    if (size > lg) size = lg;
    size &= ~0xffffu;
    while (size >= 3u * 1024u * 1024u && !(m = hb_os_alloc(size))) size -= 0x40000u;
    nano_log("heap free %u, largest %u, block %u\n", fr, lg, m ? size : 0);
    if (!m) { snprintf(nano_error, sizeof nano_error, "Not enough free memory (%u KB). Restart the iPod.", (unsigned)(fr / 1024)); return 0; }
    HB_APP_AUX_BLOCK = m;                       /* the resident frees it when the app is unloaded */
    uint8_t *p = (uint8_t *)(((uintptr_t)m + 63u) & ~(uintptr_t)63u), *end = m + size;
    nano_cache_init(p); p += NANO_CACHE_BYTES; nano_pool_init(p, pool); p += pool;
    nano_zone = p; nano_zone_size = (int)((uint32_t)(end - p) & ~63u);
    snprintf(iwad, sizeof iwad, "%s.wad", nano_game);
    myargc = 3; myargv = argv;
    uint32_t t = hb_time_uptime_us();
    D_DoomMain();
    joybspeed = 29;                              /* always run */
    key_nextweapon = ']';
    nano_log("started in %u ms, %u WAD reads, zone %d KB\n", (unsigned)((hb_time_uptime_us() - t) / 1000u), (unsigned)nano_chunk_reads, nano_zone_size / 1024);
    nano_log_flush();
    return 1;
}
static void keep_awake(void)                    /* the same call the tested game ports make */
{
    static uint32_t last; uint32_t now = hb_time_uptime_ms(); if (last && now - last < 10000u) return; last = now;
    void *m = ((void *(*)(void))(0x0842ae80u | 1u))(); if (m) ((void (*)(void *, int))(0x084069d8u | 1u))(m, 4);
}
extern void doomgeneric_Tick(void);
static void on_stack(void)
{
    s_fail_armed = 1;
    if (setjmp(s_fail)) {
        s_fail_armed = 0; nano_log_flush();
        if (s_quit) { s_quit = 0; s_state = 4; return; }
        s_state = 3; rect(0, 0, LW, LH, 0x100000); ctext(0, LW, 30, "DOOM STOPPED", 2, 0xff5030);
        for (unsigned i = 0, n = (unsigned)strlen(nano_error); i < n; i += 50) { char l[51]; snprintf(l, sizeof l, "%s", nano_error + i); text(16, 80 + (int)(i / 50) * 14, l, 1, 0xe8d8b8); }
        ctext(0, LW, 210, "PRESS HOME TO LEAVE", 1, 0x8a7a68);
        return;
    }
    if (s_state == 0) menu_frame();
    else if (s_state == 1) { if (++s_wait > 4) { if (start_game()) s_state = 2; else nano_fail(); } }
    else if (s_state == 2) {
        static int last = -1; int now = I_GetTime(); if (now == last) { s_fail_armed = 0; return; } last = now;
        doomgeneric_Tick();
        static uint32_t frames, t0, rep; if (!frames++) t0 = hb_time_uptime_ms();
        uint32_t el = hb_time_uptime_ms() - t0;
        if (rep < 3 && el > (rep == 0 ? 20000u : rep == 1 ? 60000u : 300000u)) {
            uint32_t i = 0; while (i < sizeof s_stack && !s_stack[i]) i++; rep++;
            nano_log("%u s: %u.%u fps, stack %u of %u, heap free %u, WAD reads %u\n", el / 1000, frames * 1000 / el, frames * 10000 / el % 10, (unsigned)(sizeof s_stack - i), (unsigned)sizeof s_stack, hb_os_heap_free(), nano_chunk_reads);
            nano_log_flush();
        }
    }
    s_fail_armed = 0;
}
void hb_raw_init(int w, int h)
{
    s_fb = hb_raw_fb(); s_held = 0; s_drawn = ~0u;
    if (w != LH || h != LW) { s_state = 9; hb_raw_fill(0x400000); return; }
    hb_fs_mkdir("/Data"); hb_fs_mkdir(DATA); settings_load();
    for (int i = 0; i < 4; i++) s_have[i] = nano_wad_size(GAMES[i].id) != 0;
    menu_draw();
}
/* ---- relaunch: the image can stay loaded, so put .data back as it was the first time ---- */
#define DATA_MAX (80u * 1024u)
static uint32_t s_saved __attribute__((section(".noinit"))); static uint8_t s_copy[DATA_MAX] __attribute__((section(".noinit"), aligned(8)));
extern uint8_t __data_start[], _edata[];
void *raw_entry(int op, void *fb, int w, int h, hb_shared_t *sh);
__attribute__((section(".text.entry"), used, noinline)) void *payload_entry(int op, void *fb, int w, int h, hb_shared_t *sh)
{
    uint32_t n = (uint32_t)(_edata - __data_start); if (n > DATA_MAX) return 0;
    if (s_saved != 0x444f4f4du) { memcpy(s_copy, __data_start, n); s_saved = 0x444f4f4du; } else memcpy(__data_start, s_copy, n);
    return raw_entry(op, fb, w, h, sh);
}
void hb_raw_frame(const hb_spoint_t *t)
{
    (void)t; if (s_state == 9) return;
    keep_awake();
    if (s_state == 4) {                          /* Quit Game: a clean start from the launcher */
        uint32_t *fb = s_fb; hb_shared_t *sh = hb_shared; if (HB_APP_AUX_BLOCK) { hb_os_free(HB_APP_AUX_BLOCK); HB_APP_AUX_BLOCK = 0; }
        payload_entry(0, fb, LH, LW, sh); return;
    }
    nano_on_stack(on_stack, s_stack + sizeof s_stack);
}
