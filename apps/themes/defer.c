/* Runs one function on the UI task, outside the drawing pass (same one-shot timer as My Videos). */
#include "hb_sdk.h"
#include "hb_shared.h"
#include "hb_silver_timer_addrs.h"
#define FN(t, a) ((t)(uintptr_t)((a) | 1u))
typedef void (*v1_f)(void *);
static uint8_t s_timer[128] __attribute__((aligned(8))); static uint8_t s_open; static uintptr_t *s_slot, s_orig; static void (*s_fn)(void);
static int on_msg(void *self, void *msg);
static void unhook(void) { if (s_slot && *s_slot == ((uintptr_t)on_msg | 1u)) *s_slot = s_orig; s_slot = 0; }
static void close_timer(void) { if (s_open) { FN(v1_f, A_TIMER_STOP)(s_timer); FN(v1_f, A_TIMER_DESTROY)(s_timer); s_open = 0; } }
static int on_msg(void *self, void *msg)
{
    if (!msg || ((uint32_t *)msg)[1] != 16u || ((void **)msg)[2] != (void *)s_timer) return ((int (*)(void *, void *))s_orig)(self, msg);
    if (s_slot) { unhook(); s_fn(); }
    return 1;
}
static int cleanup(void) { unhook(); close_timer(); return 1; }
void defer_init(void) { hb_shared->prepare_unload = cleanup; }
int defer_busy(void) { return s_slot != 0; }
int defer(void (*fn)(void))
{
    void *g; if (s_slot) return 0;
    close_timer(); g = FN(void *(*)(void), 0x083fb524u)(); if (!g) return 0;
    for (unsigned i = 0; i < sizeof s_timer; i++) s_timer[i] = 0;
    FN(void (*)(void *, void *, void *, void *), A_TIMER_CTOR)(s_timer, g, 0, 0); s_open = 1; s_fn = fn;
    s_slot = (uintptr_t *)*(uintptr_t *)g + 0x40u / 4u; s_orig = *s_slot; *s_slot = (uintptr_t)on_msg | 1u;
    FN(void (*)(void *, long long), A_TIMER_SET)(s_timer, 40); FN(v1_f, A_TIMER_START)(s_timer); return 1;
}
