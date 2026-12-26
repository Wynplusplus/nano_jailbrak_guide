/* Starts a library video in the iPod's own player. Mirrors what a tap in Apple's film and episode
 * lists does (RetailOS 1.1.2, 39A10023: 0x083df540). Runs from a one-shot OS timer, i.e. on the UI
 * task but outside the drawing pass, where opening another screen is not allowed. */
#include "hb_sdk.h"
#include "hb_shared.h"
#include "hb_silver_app.h"
#include "hb_silver_timer_addrs.h"
#include "cf_native_api.h"
#include "videos.h"
#define FN(t, a) ((t)CF_THUMB(a))
#define VT(o, off) ((*(uintptr_t *const *)(o))[(off) / 4u])
typedef void *(*get_f)(void); typedef void (*v1_f)(void *); typedef void (*v2_f)(void *, const void *); typedef void (*vi_f)(void *, int);
typedef void (*vpi_f)(void *, void *, int32_t); typedef uint32_t (*u1_f)(void *); typedef uint64_t (*pid_f)(const void *);
typedef void (*mask_f)(void *, uint32_t, uint32_t); typedef int (*msg_f)(void *, void *);
typedef int (*playq_f)(void *mp, void *err, int32_t idx, int start, int mode, int shuffle, void *lib);
#define A_GLOBAL_CNTLR 0x083fb524u
#define A_NP_MODEL     0x084056d0u   /* +0xea: 1 = playing from the video lists */
#define MSG_SLOT 0x40u

/* ---- log: rewritten at every step, so it survives a crash in the next one ---- */
static char s_log[4096]; static uint32_t s_len;
static void put(const char *s) { while (*s && s_len < sizeof s_log - 1) s_log[s_len++] = *s++; }
static void putx(uint32_t v) { char b[9]; for (int i = 7; i >= 0; i--, v >>= 4) b[i] = "0123456789abcdef"[v & 15]; b[8] = 0; put(b); put(" "); }
void vlog(const char *tag, uint32_t a, uint32_t b)
{
    if (s_len > sizeof s_log - 512) s_len = 0;
    put(tag); put(" "); putx(a); putx(b); put("\n"); hb_fs_write("/Data/Videos/log.txt", s_log, s_len);
}

/* ---- find + play ---- */
static int32_t scan(void *lib, uint64_t pid, uint32_t *count)
{
    uint32_t n = *count = ((u1_f)VT(lib, CF_LIB_VT_TRACK_COUNT))(lib);
    for (uint32_t i = 0; i < n && i < 5000; i++) {
        uint64_t t[12]; FN(vpi_f, CF_ADDR_LIB_GET_TRACK)(t, lib, (int32_t)i);
        uint64_t p = FN(pid_f, CF_ADDR_TRACK_GET_PID)(t); FN(v1_f, CF_ADDR_TRACK_DTOR)(t);
        if (p == pid) return (int32_t)i;
    }
    return -1;
}
static int play(uint64_t pid, int tv, void *top)
{
    void *mp = FN(get_f, CF_ADDR_MP_GET)(); vlog("player", (uint32_t)mp, (uint32_t)top); if (!mp) return 1;
    void *lib = FN(void *(*)(uint32_t), CF_ADDR_LIB_FOR_MODE)(3); vlog("library", (uint32_t)lib, 0); if (!lib) return 2;
    ((v1_f)VT(lib, CF_LIB_VT_CLEAR_PRIVATE))(lib);
    if (tv) ((mask_f)VT(lib, CF_LIB_VT_MEDIA_MASK))(lib, 0x20, 0); else ((mask_f)VT(lib, CF_LIB_VT_MEDIA_MASK))(lib, 0x202, 0x200084);
    uint32_t none[3] = { 0, 0, 0 }, album[3] = { 0, 0, 0 }, n = 0; int have = 0; int32_t idx = -1;
    FN(v1_f, CF_ADDR_FILTER_CTOR)(none); ((v2_f)VT(lib, CF_LIB_VT_SET_ALBUM))(lib, none);
    if (tv) {   /* inside its album the episodes are in episode order, which is what plays on afterwards */
        uint32_t na = ((u1_f)VT(lib, CF_LIB_VT_ALBUM_COUNT))(lib); vlog("albums", na, 0);
        for (uint32_t a = 0; a < na && a < 200 && idx < 0; a++) {
            ((vpi_f)VT(lib, CF_LIB_VT_GET_ALBUM))(album, lib, (int32_t)a); have = 1;
            ((v2_f)VT(lib, CF_LIB_VT_SET_ALBUM))(lib, album); idx = scan(lib, pid, &n);
            if (idx < 0) { ((v2_f)VT(lib, CF_LIB_VT_SET_ALBUM))(lib, none); FN(v1_f, CF_ADDR_FILTER_DTOR)(album); album[0] = album[1] = album[2] = 0; have = 0; }
        }
    }
    if (idx < 0) idx = scan(lib, pid, &n);
    vlog(have ? "found in album" : "found", (uint32_t)idx, n);
    int rc = 3;
    if (idx >= 0) {
        uint32_t err[4] = { 0, 0, 0, 0 }; FN(v1_f, CF_ADDR_OUTERR_CTOR)(err);
        int r = ((playq_f)VT(mp, CF_MP_VT_PLAY_QUEUE))(mp, err, idx, 1, 3, 0, lib); vlog("queued", (uint32_t)r, err[1]);
        ((vi_f)VT(mp, CF_MP_VT_POST_PLAY))(mp, 0);
        uint8_t *model = FN(get_f, A_NP_MODEL)(); if (model) model[0xea] = 1;
        rc = r ? 0 : 4;
    }
    ((v2_f)VT(lib, CF_LIB_VT_SET_ALBUM))(lib, none);
    if (have) FN(v1_f, CF_ADDR_FILTER_DTOR)(album);
    FN(v1_f, CF_ADDR_FILTER_DTOR)(none); ((v1_f)VT(lib, CF_LIB_VT_DTOR_DEL))(lib);
    if (rc) return rc;
    uint32_t ready = ((u1_f)VT(mp, 0x1c4))(mp); vlog("ready", ready, 0); if (!ready) return 5;
    void *np = hb_silver_create_now_playing(); vlog("screen", (uint32_t)np, 0); if (!np) return 6;
    hb_silver_slide_controller(top, np); vlog("opened", 0, 0);
    return 0;
}

/* ---- the one-shot timer, delivered to the global controller ---- */
static uint8_t s_timer[128] __attribute__((aligned(8)));
static uint8_t s_open; static uintptr_t *s_slot, s_orig; static void *s_top; static uint64_t s_pid; static int s_tv, s_tries; static volatile int s_result;
static int on_msg(void *self, void *msg);
static void unhook(void) { if (s_slot && *s_slot == CF_THUMB((uintptr_t)on_msg)) *s_slot = s_orig; s_slot = 0; }
static void arm(int ms) { FN(void (*)(void *, long long), A_TIMER_SET)(s_timer, (long long)ms); FN(v1_f, A_TIMER_START)(s_timer); }
static void close_timer(void) { if (s_open) { FN(v1_f, A_TIMER_STOP)(s_timer); FN(v1_f, A_TIMER_DESTROY)(s_timer); s_open = 0; } }
static int on_msg(void *self, void *msg)
{
    uintptr_t orig = s_orig;
    if (!msg || ((uint32_t *)msg)[1] != 16u || ((void **)msg)[2] != (void *)s_timer) return ((msg_f)orig)(self, msg);
    if (!s_slot) return 1;
    void *top = hb_silver_history_settled_top();
    if (!top && ++s_tries < 40) { arm(50); return 1; }
    unhook();
    if (!top || top != s_top) { vlog("screen changed", (uint32_t)top, (uint32_t)s_top); s_result = 7; return 1; }
    s_result = play(s_pid, s_tv, top); vlog("result", (uint32_t)s_result, 0);
    return 1;
}
static int cleanup(void) { unhook(); close_timer(); return 1; }
int player_busy(void) { return s_slot != 0; }
int player_result(void) { int r = s_result; s_result = -1; return r; }
void player_init(void) { s_result = -1; hb_shared->prepare_unload = cleanup; }
int player_start(uint64_t pid, int tv)
{
    if (s_slot) return 0;
    close_timer(); s_pid = pid; s_tv = tv; s_tries = 0; s_result = -1; s_top = hb_silver_history_top();
    void *g = FN(get_f, A_GLOBAL_CNTLR)(); vlog("start", (uint32_t)(pid >> 32), (uint32_t)pid); if (!g || !s_top) return 8;
    for (unsigned i = 0; i < sizeof s_timer; i++) s_timer[i] = 0;
    FN(void (*)(void *, void *, void *, void *), A_TIMER_CTOR)(s_timer, g, 0, 0); s_open = 1;
    s_slot = (uintptr_t *)*(uintptr_t *)g + MSG_SLOT / 4u; s_orig = *s_slot; *s_slot = CF_THUMB((uintptr_t)on_msg);
    arm(60); return 0;
}
