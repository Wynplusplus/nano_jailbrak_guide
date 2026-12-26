/* The small part of libc Doom needs, on top of the NanoApps file calls. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "hb_sdk.h"
#include "hb_heap.h"
#include "nano.h"

/* ---- formatted output ---- */
int nano_vsnprintf(char *out, size_t cap, const char *f, va_list ap)
{
    size_t n = 0;
#define PUT(c) do { char c_ = (char)(c); if (n + 1 < cap) out[n] = c_; n++; } while (0)
    for (; *f; f++) {
        int left = 0, zero = 0, width = 0, prec = -1, neg = 0, len = 0, base = 10, upper = 0;
        char tmp[16]; const char *s; unsigned v;
        if (*f != '%') { PUT(*f); continue; }
        f++;
        for (;; f++) { if (*f == '-') left = 1; else if (*f == '0') zero = 1; else if (*f != '+' && *f != ' ' && *f != '#') break; }
        if (*f == '*') { width = va_arg(ap, int); f++; } else while (*f >= '0' && *f <= '9') width = width * 10 + *f++ - '0';
        if (*f == '.') { prec = 0; f++; if (*f == '*') { prec = va_arg(ap, int); f++; } else while (*f >= '0' && *f <= '9') prec = prec * 10 + *f++ - '0'; }
        while (*f == 'l' || *f == 'h' || *f == 'z') f++;
        switch (*f) {
        case 0: goto done;
        case '%': PUT('%'); continue;
        case 'c': tmp[0] = (char)va_arg(ap, int); s = tmp; len = 1; break;
        case 's': s = va_arg(ap, const char *); if (!s) s = "(null)";
                  while (s[len] && (prec < 0 || len < prec)) len++;
                  zero = 0; break;
        case 'd': case 'i': { int d = va_arg(ap, int); neg = d < 0; v = neg ? 0u - (unsigned)d : (unsigned)d; goto num; }
        case 'X': upper = 1; /* fall through */
        case 'x': case 'p': base = 16; v = va_arg(ap, unsigned); goto num;
        case 'o': base = 8; v = va_arg(ap, unsigned); goto num;
        case 'u': v = va_arg(ap, unsigned);
        num: { char *e = tmp + sizeof tmp, *p = e; int digits;
               do { unsigned d = v % (unsigned)base; *--p = (char)(d < 10 ? '0' + d : (upper ? 'A' : 'a') + d - 10); v /= (unsigned)base; } while (v);
               digits = (int)(e - p); s = p; len = digits;
               if (prec >= 0) zero = 0;
               int pad0 = prec > digits ? prec - digits : 0;
               int total = digits + pad0 + neg;
               if (zero && !left && width > total) { pad0 += width - total; total = width; }
               if (!left) for (; width > total; width--) PUT(' ');
               if (neg) PUT('-');
               while (pad0--) PUT('0');
               for (int i = 0; i < digits; i++) PUT(s[i]);
               if (left) for (; width > total; width--) PUT(' ');
               continue; }
        default: PUT('%'); PUT(*f); continue;      /* floats are not used */
        }
        if (!left) for (; width > len; width--) PUT(' ');
        for (int i = 0; i < len; i++) PUT(s[i]);
        if (left) for (; width > len; width--) PUT(' ');
    }
done:
    if (cap) out[n < cap ? n : cap - 1] = 0;
    return (int)n;
#undef PUT
}
int vsnprintf(char *o, size_t n, const char *f, va_list a) { return nano_vsnprintf(o, n, f, a); }
int snprintf(char *o, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = nano_vsnprintf(o, n, f, a); va_end(a); return r; }
int sprintf(char *o, const char *f, ...) { va_list a; va_start(a, f); int r = nano_vsnprintf(o, 0x7fffffff, f, a); va_end(a); return r; }

/* ---- log: kept in RAM, written to disk only when something noteworthy happened ---- */
#define LOG_CAP 12288u
static char s_log[LOG_CAP + 4096] __attribute__((aligned(64)));
static uint32_t s_log_n;
static void log_v(const char *f, va_list a)
{
    if (s_log_n >= LOG_CAP) return;
    int r = nano_vsnprintf(s_log + s_log_n, LOG_CAP - s_log_n, f, a);
    s_log_n += (uint32_t)r; if (s_log_n > LOG_CAP) s_log_n = LOG_CAP;
}
void nano_log(const char *f, ...) { va_list a; va_start(a, f); log_v(f, a); va_end(a); }
void nano_log_flush(void) { hb_fs_write(DATA "/log.txt", s_log, s_log_n); }
int printf(const char *f, ...) { va_list a; va_start(a, f); log_v(f, a); va_end(a); return 0; }
int vprintf(const char *f, va_list a) { log_v(f, a); return 0; }
int puts(const char *s) { nano_log("%s\n", s); return 0; }
int putchar(int c) { nano_log("%c", c); return c; }

/* ---- malloc: a small first-fit pool (the zone is Doom's real allocator) ---- */
typedef struct blk { uint32_t size, used; struct blk *next; uint32_t pad; } blk;
static blk *s_pool;
void nano_pool_init(void *base, uint32_t size) { s_pool = base; s_pool->size = size - sizeof(blk); s_pool->used = 0; s_pool->next = 0; }
void *malloc(size_t n)
{
    n = (n + 15u) & ~15u; if (!n) n = 16;
    for (blk *b = s_pool; b; b = b->next) {
        while (!b->used && b->next && !b->next->used) { b->size += b->next->size + sizeof(blk); b->next = b->next->next; }
        if (b->used || b->size < n) continue;
        if (b->size >= n + sizeof(blk) + 32) {
            blk *t = (blk *)((uint8_t *)(b + 1) + n);
            t->size = b->size - n - sizeof(blk); t->used = 0; t->next = b->next; b->next = t; b->size = n;
        }
        b->used = 1; return b + 1;
    }
    nano_log("malloc: no room for %u\n", (unsigned)n);
    return NULL;
}
void free(void *p) { if (p) ((blk *)p - 1)->used = 0; }
void *calloc(size_t a, size_t b) { void *p = malloc(a * b); if (p) memset(p, 0, a * b); return p; }
void *realloc(void *p, size_t n)
{
    if (!p) return malloc(n);
    uint32_t old = ((blk *)p - 1)->size; if (old >= n) return p;
    void *q = malloc(n); if (q) { memcpy(q, p, old); free(p); } return q;
}
char *strdup(const char *s) { size_t n = strlen(s) + 1; char *p = malloc(n); if (p) memcpy(p, s, n); return p; }

/* ---- files: whole-file buffers, since the OS calls only read from the start ----
 * Only save games go through here. The WADs have their own reader (nano_wad.c). */
typedef struct { uint8_t *data; uint32_t size, cap, pos; char path[80]; uint8_t live, write, temp, probe; } nfile;
static nfile s_files[3];
static nfile s_temp;                       /* a finished temp.dsg waiting for its rename */
static void map_path(char *out, const char *p)
{
    const char *b = p; for (const char *c = p; *c; c++) if (*c == '/') b = c + 1;
    snprintf(out, 80, DATA "/saves/%s-%s", nano_game, b);
}
static int ends(const char *s, const char *e) { size_t a = strlen(s), b = strlen(e); return a >= b && !strcasecmp(s + a - b, e); }
static void *big(uint32_t n) { return hb_os_alloc(n); }
FILE *fopen(const char *p, const char *m)
{
    nfile *f = 0;
    for (unsigned i = 0; i < 3; i++) if (!s_files[i].live) { f = &s_files[i]; break; }
    if (!f) return NULL;
    memset(f, 0, sizeof *f);
    if (ends(p, ".wad")) {                 /* only an existence check */
        if (*m != 'r' || !nano_wad_size(nano_game)) return NULL;
        f->live = f->probe = 1; return (FILE *)f;
    }
    if (!ends(p, ".dsg")) return NULL;     /* no config file, response file or text dumps */
    map_path(f->path, p);
    f->write = *m == 'w'; f->temp = ends(p, "temp.dsg");
    if (f->write) f->cap = 65536;
    else {
        f->size = hb_fs_size(f->path);
        if (!f->size || f->size > 1024u * 1024u) return NULL;
        f->cap = ((f->size + 4096u) & ~4095u) + 4096u;
    }
    if (!(f->data = big(f->cap))) { nano_log("save: no memory for %u\n", f->cap); return NULL; }
    if (!f->write && hb_fs_read(f->path, f->data, f->cap) != f->size) { hb_os_free(f->data); f->data = 0; return NULL; }
    f->live = 1; return (FILE *)f;
}
size_t fread(void *d, size_t s, size_t n, FILE *fp)
{
    nfile *f = (nfile *)fp; uint32_t want = (uint32_t)(s * n), have = f->size - f->pos;
    if (want > have) want = have;
    if (want == 1) *(uint8_t *)d = f->data[f->pos]; else memcpy(d, f->data + f->pos, want);
    f->pos += want; return s ? want / s : 0;
}
size_t fwrite(const void *d, size_t s, size_t n, FILE *fp)
{
    nfile *f = (nfile *)fp; uint32_t want = (uint32_t)(s * n);
    if (!f->write) return 0;
    if (f->pos + want > f->cap) {
        uint32_t cap = f->cap * 2; while (cap < f->pos + want) cap *= 2;
        uint8_t *q = big(cap); if (!q) { nano_log("save: no memory for %u\n", cap); return 0; }
        memcpy(q, f->data, f->size); hb_os_free(f->data); f->data = q; f->cap = cap;
    }
    if (want == 1) f->data[f->pos] = *(const uint8_t *)d; else memcpy(f->data + f->pos, d, want);
    f->pos += want; if (f->pos > f->size) f->size = f->pos; return n;
}
int fseek(FILE *fp, long o, int w) { nfile *f = (nfile *)fp; f->pos = (uint32_t)((w == SEEK_SET ? 0 : w == SEEK_CUR ? (long)f->pos : (long)f->size) + o); return 0; }
long ftell(FILE *fp) { return (long)((nfile *)fp)->pos; }
int fflush(FILE *f) { (void)f; return 0; }
int fprintf(FILE *fp, const char *f, ...) { (void)fp; va_list a; va_start(a, f); log_v(f, a); va_end(a); return 0; }
int vfprintf(FILE *fp, const char *f, va_list a) { (void)fp; log_v(f, a); return 0; }
int fclose(FILE *fp)
{
    nfile *f = (nfile *)fp; f->live = 0;
    if (f->write && f->temp) { if (s_temp.data) hb_os_free(s_temp.data); s_temp = *f; f->data = 0; return 0; }
    if (f->write && !hb_fs_write(f->path, f->data, f->size)) nano_log("save: writing %s failed\n", f->path);
    if (f->data) hb_os_free(f->data);
    f->data = 0; return 0;
}
int remove(const char *p) { char q[80]; if (!ends(p, ".dsg")) return -1; map_path(q, p); return hb_fs_exists(q) && !hb_fs_remove(q) ? -1 : 0; }
int rename(const char *a, const char *b)
{
    char q[80]; (void)a;
    if (!s_temp.data) return -1;
    map_path(q, b); hb_fs_mkdir(DATA); hb_fs_mkdir(DATA "/saves");
    int ok = hb_fs_write(q, s_temp.data, s_temp.size);
    nano_log("save: %s, %u bytes, %s\n", q, s_temp.size, ok ? "ok" : "FAILED");
    hb_os_free(s_temp.data); s_temp.data = 0;
    nano_log_flush();                      /* the newest file is the one at risk if power goes: let it be this one */
    return ok ? 0 : -1;
}
int mkdir(const char *p, mode_t m) { (void)p; (void)m; return 0; }
char *getenv(const char *n) { (void)n; return NULL; }
int system(const char *c) { (void)c; return -1; }
void exit(int c) { nano_log("exit(%d)\n", c); if (!nano_error[0]) snprintf(nano_error, sizeof nano_error, "Doom stopped (code %d)", c); nano_fail(); }
int sscanf(const char *s, const char *f, ...) { (void)s; (void)f; return 0; }
int fscanf(FILE *s, const char *f, ...) { (void)s; (void)f; return 0; }
/* Keep newlib's own stdio out: these are the only objects that would pull it in. */
#include <reent.h>
static struct _reent s_reent;
struct _reent *_impure_ptr = &s_reent;
__FILE __sf[3];
double fabs(double x) { return x < 0 ? -x : x; }
double atof(const char *s) { (void)s; return 0; }                     /* only used for config files */
int atoi(const char *s) { int n = 0, g = 0; while (*s == ' ') s++; if (*s == '-') { g = 1; s++; } while (*s >= '0' && *s <= '9') n = n * 10 + *s++ - '0'; return g ? -n : n; }
static int s_errno; int *__errno(void) { return &s_errno; }
void __aeabi_unwind_cpp_pr0(void) { } void __aeabi_unwind_cpp_pr1(void) { }   /* no exceptions, no unwinder */
